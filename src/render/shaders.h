#pragma once
namespace gf {
// Shared vertex transform; reproduces the game's skinning maths (w3 = 1-(w0+w1+w2), unorm normals already expanded on load).
inline const char* kVsCommon = R"(
struct VIn { float3 p:POSITION; float3 n:NORMAL; float4 t:TANGENT; float2 uv0:TEXCOORD0; float2 uv1:TEXCOORD1; uint4 j:BLENDINDICES; float4 w:BLENDWEIGHT; float4 c:COLOR0; float4 tint:COLOR1; uint frame2:TEXCOORD2; float4 leaf:TEXCOORD3; uint id:SV_VertexID; uint inst:SV_InstanceID; };
cbuffer Frame : register(b0) { float4x4 gViewProj; float4x4 gPlace; float4 gShift; int4 gMode; };
// Explicit rows: matrix packing flags are not applied to a bare StructuredBuffer<float4x4>.
struct BoneRows { float4 r0, r1, r2, r3; };
StructuredBuffer<BoneRows> gBones : register(t0); StructuredBuffer<BoneRows> gInstances : register(t1);
float4x4 boneM(uint j) { BoneRows b = gBones[j]; return float4x4(b.r0, b.r1, b.r2, b.r3); }
// How one plant leans right now, as the game's windleaves shader writes it; the names are the original ones.
struct Plant { float3 leafSwayLag; float bend; float3 offsetA; float useWindAtPivot; float3 offsetB; float phaseLerp; float3 densityLevel; float stretchiness; float3 densityLevelBlend; float treeBend; float3 rotationPivotMask; float treeHeight; float3 treeSway; float treeWeightScale; float3 leafSway; float leafWiggleScale; float4 adjust, spare; };
StructuredBuffer<Plant> gPlants : register(t2); Texture3D<float4> gAir : register(t3); SamplerState gAirS : register(s0);
// How far down bodies have pressed the plants, seen from above: R lowest height, A a height that climbs back 0.4 m a second since. See Renderer::pushPlants.
Texture2D<float4> gPush : register(t4); SamplerState gPushS : register(s1); cbuffer Push : register(b1) { float4 gPushU, gPushV, gPushBase; };
float4 pushAt(float3 p) { return gPush.SampleLevel(gPushS, float2(dot(float4(p, 1), gPushU), dot(float4(p, 1), gPushV)), 0) + gPushBase.x; }
float3 pushed(float3 at, float2 k) {
  if (!(gPushBase.y > 0) || !(k.x > 0)) return 0; float2 h = pushAt(at).xw; float3 g = float3(pushAt(at + float3(.15, 0, 0)).x - h.x, 0, pushAt(at + float3(0, 0, .15)).x - h.x)/.15; g.y = length(g.xz) + 1e-4;
  float low = min(h.x, h.y), t = (h.y - low)*2.5; return normalize(g)*float3(1, 0, 1)*(saturate((at.y + k.x - low)/k.x)*k.x*cos(t*k.y*10)/(1 + t*t*t)); }
float3 airAt(float3 p, float3 o, float3 b) { float3 r = (b*.5+.5)*(gAir.SampleLevel(gAirS, p+o, 0).xyz*2-1); r += b*.5*(gAir.SampleLevel(gAirS, p*2+o, 0).xyz*2-1); r += (1-b*.5)*(gAir.SampleLevel(gAirS, p*.5+o, 0).xyz*2-1); r += (.5-b*.5)*(gAir.SampleLevel(gAirS, p*.25+o, 0).xyz*2-1); return r*.5; }
float3 sway(float3 wp, float3 p, float4x4 m, float4 leaf, float plant, bool gives) {
  Plant P = gPlants[uint(plant+.5)]; if (!(P.treeHeight > 0)) return wp; float3 k = P.rotationPivotMask, root = m[3].xyz, pivot = mul(float4(k*(leaf.xyz*min(k.x, min(k.y, k.z)) + p), 1), m).xyz;
  float w = leaf.w > 0 ? pow(leaf.w, P.bend) : 0, tree = pow(max(length(p), 1e-6)/P.treeHeight, P.treeBend)*P.treeWeightScale, arm = length(wp-pivot);
  float3 q = wp + (P.leafSway - tree*P.leafSwayLag)*w, at = lerp(q, pivot, P.useWindAtPivot)*P.densityLevel; if (gives) q += w*pushed(pivot, P.adjust.xy); q += w*P.leafWiggleScale*lerp(airAt(at, P.offsetA, P.densityLevelBlend), airAt(at, P.offsetB, P.densityLevelBlend), P.phaseLerp);
  if (max(k.x, max(k.y, k.z)) > -.1) { float3 d = q-pivot; q = lerp(pivot + d*rsqrt(max(dot(d, d), 1e-12))*arm, q, P.stretchiness); }
  float3 t = q + tree*P.treeSway - root; return root + t*rsqrt(max(dot(t, t), 1e-12))*length(q-root); }
// leaf.w below zero: hair. Its swing comes on top of the original weights.
float4x4 skinM(VIn i, out float plant) { plant = 0; float4x4 m = boneM(i.j.x)*i.w.x + boneM(i.j.y)*i.w.y + boneM(i.j.z)*i.w.z + boneM(i.j.w)*i.w.w; if (i.leaf.w < 0) m = m*(1 + i.leaf.w) - mul(m, boneM(uint(i.leaf.x+.5))*i.leaf.z + boneM(uint(i.leaf.y+.5))*(1 - i.leaf.z))*i.leaf.w; if (gMode.y) { BoneRows b = gInstances[i.inst]; plant = b.r0.w; m = mul(m, float4x4(float4(b.r0.xyz, 0), b.r1, b.r2, b.r3)); } return m; }
// Tangent and bitangent of the second texture set in the frame of the first: 6 bits cosine, bit 6 sine below zero, bit 7 mirrored.
float4 frame2Of(uint k){float c=(float(k&63)-31)/31,s=sqrt(max(1-c*c,0))*((k&64)?-1:1);return (k&128)?float4(c,s,s,-c):float4(c,-s,s,c);}
float4 clipPos(float3 wp, VIn i, bool bake) {
  if (bake) { float2 uv = (gMode.x ? i.uv1 : i.uv0) - gPlace[0].xy; return float4((uv.x*gShift.z + gShift.x)/gShift.y*2-1, 1-(uv.y*gShift.z)/gShift.w*2, 0.5, 1); }
  float4 c = mul(float4(wp,1), gViewProj); c.xy += gShift.xy * c.w; return c; }
)";
// GodForge's own material: user-supplied color/normal/roughness images, or a mid-grey (18%) stand-in when a material has no original shader.
inline const char* kFallbackPs = R"(
Texture2D gDiffuse : register(t0); Texture2D gNormal : register(t1); Texture2D gRough : register(t2); SamplerState s : register(s1); cbuffer Custom : register(b0) { float4 gParam; int4 gHas; };
struct PIn { float4 p:SV_POSITION; float4 id:VERT_ID; float4 uv:TEXCOORD0; float4 uv1:TEXCOORD1; float4 n:NORMAL; float4 t:TANGENT; float4 b:BINORMAL; float4 m:TEXCOORD8; };
struct POut { float4 a:SV_Target0; float4 n:SV_Target1; float4 g:SV_Target2; float4 e:SV_Target3; float4 v:SV_Target4; };
POut main(PIn i) { POut o; float4 d = gHas.z ? gDiffuse.Sample(s, i.uv.xy) : float4(.18,.18,.18,1); clip(d.a - gParam.z); float3 N = normalize(i.n.xyz); if (gHas.x) { float3 m; m.xy = gNormal.Sample(s, i.uv.xy).xy*2-1; m.z = sqrt(saturate(1-dot(m.xy,m.xy))); N = normalize(m.x*i.t.xyz + m.y*i.b.xyz + m.z*N); } float rough = gHas.y ? gRough.Sample(s, i.uv.xy).r : gParam.x; float3 c = sqrt(saturate(d.rgb)); float Y = dot(c, float3(.25,.5,.25)), Co = .5*c.r-.5*c.b, Cg = -.25*c.r+.5*c.g-.25*c.b; uint2 q = uint2(i.p.xy); bool k = ((q.x^q.y)&1)!=0; o.a = float4(Y, (k?Co:Cg)+.498039, gParam.y, .5); o.n = float4(N*.5+.5, 0); o.g = float4(1,0,1-rough,24./255); o.e = 0; o.v = 0; return o; }
)";
inline const char* kDebugPs = R"(
cbuffer Dbg : register(b0) { int4 gDbg; };
struct PIn { float4 p:SV_POSITION; float4 id:VERT_ID; float4 uv:TEXCOORD0; float4 uv1:TEXCOORD1; float4 n:NORMAL; float4 t:TANGENT; float4 b:BINORMAL; float4 m:TEXCOORD8; };
struct POut { float4 a:SV_Target0; float4 n:SV_Target1; float4 g:SV_Target2; float4 e:SV_Target3; float4 v:SV_Target4; };
float3 hash3(uint n){n=(n<<13)^n;uint3 k=uint3(n,n*16807,n*48271);k=(k*(k*k*15731+789221)+1376312589)&0x7fffffff;return float3(k)/2147483648.0*.75+.25;}
POut main(PIn i) { POut o; float2 c = floor(i.uv.xy*16); float k = fmod(abs(c.x+c.y),2); float3 col = gDbg.x==12 ? lerp(float3(frac(i.uv.xy),.25),1,k*.45) : hash3(gDbg.y*3+11); o.a=0; o.n=float4(normalize(i.n.xyz)*.5+.5,0); o.g=float4(1,0,.35,24./255); o.e=float4(col,1); o.v=0; return o; }
)";
inline const char* kFullscreenVs = R"(struct O{float4 p:SV_POSITION;float2 uv:TEXCOORD0;}; O main(uint i:SV_VertexID){O o;o.uv=float2((i<<1)&2,i&2);o.p=float4(o.uv*float2(2,-2)+float2(-1,1),0,1);return o;})";
// Decodes the original G-buffer (see docs/SHADER_RESEARCH.md) and applies GodForge studio lighting.
inline const char* kResolveHead = R"(
Texture2D A0:register(t0); Texture2D N0:register(t1); Texture2D G0:register(t2); Texture2D E0:register(t3); Texture2D V0:register(t4); Texture2D<float> D0:register(t5); Texture2D A1:register(t6); Texture2D<float> Sh:register(t7); Texture2D<float> D1:register(t8); SamplerComparisonState sc:register(s0);
cbuffer C:register(b0){float4x4 invVP; float4x4 shadowVP; float4 eye; float4 keyDir; float4 fillDir; float4 rimDir; float4 inten; float4 bg; int4 mode; float4 misc;};
static const float PI=3.14159265;
float D(float a,float nh){float a2=a*a;float d=nh*nh*(a2-1)+1;return a2/(PI*d*d+1e-7);} float V(float a,float nv,float nl){float a2=a*a;return .5/(nl*sqrt(nv*nv*(1-a2)+a2)+nv*sqrt(nl*nl*(1-a2)+a2)+1e-5);} float3 F(float3 f0,float vh){return f0+(max(saturate(50*f0.g),f0)-f0)*pow(1-vh,5);}
// Studio surroundings with a picture of each of the three lights; seen: how much of each one reaches the point.
float3 env(float3 d,float r,float3 seen){float up=d.y*.5+.5;float3 sky=lerp(float3(.16,.15,.14),float3(.62,.68,.78),smoothstep(0,1,up)); float k=lerp(28,2.5,r); float3 sb=0; sb+=float3(1.15,1.08,1)*5*seen.x*pow(saturate(dot(d,keyDir.xyz)),k); sb+=float3(.8,.9,1.1)*2.6*seen.y*pow(saturate(dot(d,fillDir.xyz)),k); sb+=float3(1,1,1.1)*3*seen.z*pow(saturate(dot(d,rimDir.xyz)),k); return sky+sb*lerp(1,.32,r);}
float2 envBrdf(float r,float nv){float4 c0=float4(-1,-.0275,-.572,.022),c1=float4(1,.0425,1.04,-.04);float4 q=r*c0+c1;float a=min(q.x*q.x,exp2(-9.28*nv))*q.x+q.y;return float2(-1.04,1.04)*a+q.zw;}
float3 tone(float3 x){float m=max(max(x.r,max(x.g,x.b)),1e-6);return x*1.45/pow(1+pow(1.45*m,2.5),.4);}/* like the game's curve: dark values pass, only bright ones bend, by the strongest channel. A film curve per channel made dark hair too black and redder than its texture */ float3 toS(float3 c){return c<.0031308?c*12.92:1.055*pow(max(c,1e-6),1/2.4)-.055;}
float3 hash3(uint n){n=(n<<13)^n;uint3 k=uint3(n,n*16807,n*48271);k=(k*(k*k*15731+789221)+1376312589)&0x7fffffff;return float3(k)/2147483648.0*.75+.25;}
float shadowIn(Texture2D<float> t,float4x4 m,float3 w,float nl){if(!mode.y)return 1;float4 p=mul(float4(w,1),m);float2 u=p.xy*float2(.5,-.5)+.5;float s=0;for(int y=-2;y<=2;y++)for(int x=-2;x<=2;x++)s+=t.SampleCmpLevelZero(sc,u+float2(x,y)*1.25/2048,p.z-.0012-.002*(1-nl));return s/25;}
float shadow(float3 w,float nl){return shadowIn(Sh,shadowVP,w,nl);}
// Metres between the surface nearest to the light and the point.
float thick(Texture2D<float> t,float4x4 m,float3 w){float4 p=mul(float4(w,1),m);int2 c=int2((p.xy*float2(.5,-.5)+.5)*2048);float s=0;for(int i=0;i<9;i++)s+=max(p.z-t.Load(int3(clamp(c+int2(i%3-1,i/3-1),0,2047),0)),0);return s/9/length(float3(m[0].z,m[1].z,m[2].z));}
float through(float3 w){return mode.y?thick(Sh,shadowVP,w):0;}
// Screen-space ambient shadowing after the game's own pass (ssao_ao_cs, ground-truth AO) with the settings its program starts with: radius .33 m, kept
// between 15% and 50% of the picture's height, four steps per direction. The game spreads directions over frames and pixels and blurs; here they are averaged.
float3 posAt(float2 u,float d){float4 h=mul(float4(u*float2(2,-2)+float2(-1,1),d,1),invVP);return h.xyz/h.w;}
// open_: where most of the free space lies, bent four times as far as its middle (the program's setting at 0x1411892D4).
float ssao(int3 p,float2 uv,float d,float3 N,float3 V,out float3 open_){open_=0;uint W,H;D0.GetDimensions(W,H);float3 P=posAt(uv,d),X=posAt(uv+float2(.05,0),d)-P,Y=posAt(uv-float2(0,.05),d)-P;float tall=length(Y)*20,asp=length(Y)/length(X);X=normalize(X);Y=normalize(Y);
 float R=clamp(.33/tall,.15,.5),inv=1/(R*tall);P+=V*.002*length(eye.xyz-P)*(eye.w>0?0:1);float nz=(((p.x+p.y)&3)*4+(p.x&3))/16.+frac(misc.w*.618034),jt=frac(((p.y-p.x)&3)*.25+frac(misc.w*.754878));float occ=0;
 for(int k=0;k<2;k++){float a=(frac(nz)+k)*.5*PI;float3 b=X*cos(a)+Y*sin(a),S=normalize(cross(V,b)),T=cross(S,V),Q=N-S*dot(S,N);float g=acos(clamp(dot(V,Q)/max(length(Q),1e-4),-1,1))*(dot(T,N)<0?-1:1);float2 h0=float2(cos(g+PI/2),cos(g-PI/2)),h=h0,s2=float2(dot(T,X)*asp,-dot(T,Y))*R;
  for(int i=0;i<4;i++){float t=pow((i+jt)*.25,1.5)+.005;for(int q=0;q<2;q++){float2 u=uv+(q?-s2:s2)*t;if(any(u<=0)||any(u>=1))continue;int2 c=int2(u*float2(W,H));float dd=D0.Load(int3(c,0));if(dd>=1)continue;float3 v=posAt((c+.5)/float2(W,H),dd)-P;float l=length(v);float w=saturate(l*inv);w=1-w*w;float s0=q?h0.y:h0.x,e=lerp(s0,max(s0,dot(V,v)/max(l,1e-6)),w)-(q?h.y:h.x);e=e<0?e*w*.01:e;h+=q?float2(0,e):float2(e,0);}}
  occ+=(h.x+h.y)*.25;float2 a2=acos(clamp(h,-1,1));float th=clamp(((a2.x-a2.y)*.5-g)*4,-PI/2,PI/2)+g;open_+=(V*cos(th)+T*sin(th))*length(Q)+S*dot(S,N);}
 open_=normalize(open_+N*1e-4);return saturate(1-occ);}
// Light bouncing inside a shadowed hollow takes on the surface's color (reflection_cs).
float3 bounce(float v,float3 a){return saturate(max(v,((v*(2.0404*a-.3324)-4.7951*a+.6417)*v+2.7552*a+.6903)*v));}
// What one light adds, after the game's own deferred light shader (forwardplusdeferred_ps, see docs/SHADER_RESEARCH.md): a light edge softened by how much
// the normal map was filtered, Burley's diffuse in its normalised form, GGX with an optional direction (q below 1 stretches it along T), a second lobe for
// skin and hair, and the cloth lobe for fuzzy surfaces. wide: half angle of the light / pi.
struct Lit{float3 df,sp;};/* light on the surface before its color, and everything else */
// What the light pass hands on: .col everything but that light, .irr the light with the distance (negative: not skin), .alb the color with the width of the skin blur.
struct LitOut{float4 col:SV_Target0;float4 irr:SV_Target1;float4 alb:SV_Target2;};
float viewZ(float2 uv,float d){return 1/mul(float4(uv*float2(2,-2)+float2(-1,1),d,1),invVP).w;}
LitOut litOut(Lit l,float3 more,float3 alb,int sm,float4 e,float z){LitOut o;float w=sm==3||sm==5||sm==6||misc.y<=0?0:saturate(e.w);o.col=float4(l.sp+more,1);o.irr=float4(l.df,w>.0039?z:-z);o.alb=float4(alb,w*w*w);return o;}
LitOut plain(float4 c){LitOut o;o.col=c;o.irr=0;o.alb=0;return o;}
struct Surf{float3 N,V,T,alb,f0;float f90,gloss,fuzz,edge,q,occ;int sm;bool two;float4 e;};
// Second highlights: smoothness offset and share, from the game's program (0x1404D3090).
static const float2 kSkinLobe=float2(.4,.2),kHairLobe=float2(.2,.15);
bool scatters(int sm){return sm>=1&&sm<=4;}
// How open a surface is to light mirrored towards the eye, from its occlusion.
float openSpec(float nv,float ao,float gloss){float x=saturate(pow(max(nv+ao,1e-5),gloss)-1+ao),k=1-nv;return x+k*k*k*(1-x);}
float ggx(float a,float q,float nh,float th,float bh,float nl,float nv){float a2=max(a*a,1e-6);float v=.5/(nl*sqrt(nv*nv*(1-a2)+a2)+nv*sqrt(nl*nl*(1-a2)+a2));float x=q<1?bh*bh/max(q*a2,.001)+nh*nh+th*th*q/a2:0;float y=nh*nh*(a2-1)+1;return v*(q<1?1/(a2*x*x):a2/(y*y));}
// depth: metres of material between the light and the point (forwardplusshadowsresolve_cs); only scattering surfaces use it, in place of sh.
void light(inout Lit o_,float3 L,float3 c,Surf s,float wide,float sh,float depth){bool sc=scatters(s.sm);if(sc)sh=saturate(1-50*depth);
 float g1=s.two?saturate(s.gloss-kSkinLobe.x*.5):s.gloss,a=max((1-g1)*(1-g1),.001),aw=min(a+wide,1),nl0=dot(s.N,L);
 float e=max(min(sqrt(saturate(1-(aw-a)*(aw-a))),s.edge),.95),t=sqrt(1-e),k=nl0*.373837,m=.66874*t;float nl=e*(t>0&&abs(k)<=m?(k+m)*(k+m)/t:saturate(nl0));
 float nv=abs(dot(s.N,s.V))+.001;float3 sp=0;float nd=min(nl,1);float3 df=nd;float3 H=normalize(L+s.V);
 if(nl>0){float nh=dot(s.N,H),vh=saturate(dot(s.V,H)),r=1-g1,g=r*.5+2*vh*vh*r-1;df=nd*(1+g*pow(1-nd,5))*(1+g*pow(saturate(1-nv),5))*(1-.337748*r);
  float3 B=normalize(cross(s.N,s.T)+1e-6);float th=dot(s.T,H),bh=dot(B,H);float3 F=s.f0+(s.f90-s.f0)*pow(1-vh,5);float v=ggx(aw,s.q,nh,th,bh,nl,nv);
  if(s.fuzz>0){float sn=max(1-nh*nh,1e-4),gg=saturate(saturate(g1-wide)+1e-4);v=lerp(v,(4*exp(-nh*nh/sn/gg)/(sn*sn)+.25)/(4*(nl+nv-nl*nv)*(2*saturate(g1-wide)+.124748)),s.fuzz);}
  sp=F*v;if(s.two||s.sm==6){float2 l2=s.two?kSkinLobe:kHairLobe;float g2=saturate(g1+l2.x),a2=max((1-g2)*(1-g2),.001);sp=lerp(sp,F.y*ggx(min(a2+wide*PI,1),s.q,nh,th,bh,nl,nv),l2.y);}}
 df*=sh;sp*=nd;
 // Light passing through skin, leaves and the like: absorbed by color over the depth, leaving mostly straight on (Henyey-Greenstein).
 if(sc&&misc.y>0){float w=max(s.e.r,max(s.e.g,s.e.b)),g=s.sm==1?.5:s.sm==4?.9:.3,bend=s.sm==3?.05:s.sm==4?.333:0;float3 o=normalize(2*bend*(s.V-s.N*dot(s.N,s.V))-s.V);
  float ph=(1-g*g)*.25*pow(max(1+g*g-2*g*dot(o,L),1e-4),-1.5);float3 tr=saturate(exp2((min(depth,4)+.01)*(log2(max(s.e.rgb,1e-5))-1.5))-.07)*1.075269;df=lerp(df,tr*ph,w);}
 // The painted glint of eyes: a direction stored with the surface.
 if(!sc&&s.sm!=5&&s.sm!=6&&s.e.w<0&&nl0>=.1){float3 v=float3(8*s.e.x-4,8*s.e.y-4,4-8*s.e.z);float l=length(v);if(l>1e-4)sp+=l*PI*pow(saturate(dot(v/l,H)),128);}
 o_.df+=c/PI*df;o_.sp+=c/PI*sp*min(sh,s.occ);}
// Short shadows found in the picture itself, for every light that throws shadows (forwardplusshadowsresolve_cs): eight steps of two pixels towards the
// light, which wanders in a narrow cone. Something up to 10 cm in front of the ray covers the point. This is what lets strands of hair shade each other.
// Surface flag 8 receives these shadows; flag 16 throws them (inferred: the game keeps that in the lowest bit of its depth, which brows and the bow lack).
float contact(int3 p,float2 uv,float d,float3 N,float3 L,float4x4 vp){float nl=dot(N,L);if(!mode.w||(uint(round(G0.Load(p).w*255))&8)==0||nl<=.01)return 1;float2 size;D0.GetDimensions(size.x,size.y);float z=viewZ(uv,d);if(z<.1||z>75||any(uv<.002)||any(uv>.998))return 1;
 float n0=frac(52.9829189*frac(dot(p.xy+5.588238*misc.w,float2(.06711056,.00583715)))),n1=frac(n0*7.31+misc.w*.5698403),k=saturate(8*nl)*.15;float3 T=normalize(cross(abs(L.y)<.99?float3(0,1,0):float3(1,0,0),L)),B=cross(L,T);L=normalize(L*(1-k)+(T*cos(6.2831853*n0)+B*sin(6.2831853*n0))*k*n1);
 float4 q=mul(float4(L,0),vp);float2 c=uv*float2(2,-2)+float2(-1,1);float3 v=float3((q.xy-c*q.w)*float2(.5,-.5),-q.w/z)/z;v/=max(max(abs(v.x)*size.x,abs(v.y)*size.y),1e-9);float3 o=float3(uv,1/z)+v*(1+2*n0);float2 e=abs(uv-.5);float rim=1-saturate((1-2*(max(e.x,e.y)+.002))*250);
 for(int i=0;i<8;i++){float3 a=o+v*2*i;int3 t=int3(clamp(a.xy*size,0,size-1),0);float s=D0.Load(t);if(s>=1||(uint(round(G0.Load(t).w*255))&16)==0)continue;float r=viewZ((t.xy+.5)/size,s)*a.z,w=1-.1*a.z;if(r>=min(w,.999)&&r<=max(w,.999))return rim;}return 1;}
// A covered point of skin counts as lying deep inside.
float covered(float depth,float c){return max(depth,4*(1-c)*(1-c));}
// Light from all around (reflection_cs). flat.x scales the even part of the light and flat.y the part with a direction, by roughness and angle; n bends towards the eye.
float2 around(inout float3 n,float3 v,float r){float x=1-saturate(dot(n,v));n=normalize(lerp(n,v,max(x*.3775+.1372*r-.2988,0)));x=max(x,.5637);float e=(.6502-1.0803*r)*x+.3067*r+.0913+x*x*(1.0632*r-.5993);return float2(e,e*1.1564);}
float3 mirrorDir(float3 n,float3 v,float r){return normalize(lerp(reflect(-v,n),n,r*max(r*r,.001)));}
// The cloth lobe's share in mirrored surroundings.
float fuzzAround(float fuzz,float nv,float gloss){if(fuzz<=0)return 1;float sn=max(1-nv*nv,1e-4);return lerp(1,(4*exp(-nv*nv/sn/saturate(gloss+1e-4))/(sn*sn)+.25)/(2*gloss+.124748),fuzz);}
)";
/// Unpacks the G-buffer into alb, N, r, ao, metal, f0, T, sm, sss, emi for pixel p of depth d.
inline const char* kReadSurface = R"( float4 a=A0.Load(p),b=A1.Load(p+int3(1,0,0)),n4=N0.Load(p),g=G0.Load(p),e=E0.Load(p);bool k=((uint(p.x)^uint(p.y))&1)!=0;
 // Dithered surfaces can differ between the two passes: take the missing chroma from whichever candidate lies closest in depth.
 float d1=D1.Load(p+int3(1,0,0)),oc=d1<1?b.y:.498039,bd=d1<1?abs(d1-d):1e9;const int2 nb[4]={int2(1,0),int2(-1,0),int2(0,1),int2(0,-1)};if(bd>2e-5)for(int ni=0;ni<4;ni++){int3 q2=p+int3(nb[ni],0);float dd=D0.Load(q2);if(dd<1&&abs(dd-d)<bd){bd=abs(dd-d);oc=A0.Load(q2).y;}}
 float Co=(k?a.y:oc)-.498039,Cg=(k?oc:a.y)-.498039,Y=a.x; float3 q=float3(Y+Co-Cg,Y+Cg,Y-Co-Cg);float3 alb=saturate(q);alb*=alb;
 float3 N=normalize(n4.xyz*2-1);float r=saturate(1-g.z);float ao=g.x;float metal=saturate(a.z);uint fl=uint(round(g.w*255));int sm=fl>>5;bool em=(fl&2)!=0;float f=.16*saturate(a.w)*saturate(a.w);float f90=saturate(50*f);float3 f0=lerp(f.xxx,alb*f90,metal);if(sm==6){float3 h=alb*(1-metal);f0*=h/max(max(h.r,max(h.g,h.b)),1e-5);}if(sm==7)f0*=e.rgb;float3 T=normalize(e.xyz*2-1+1e-5);float sss=scatters(sm)?max(e.r,max(e.g,e.b)):0;float3 emi=em?e.rgb*misc.x:0;
)";
// Every studio light throws a shadow. Without one it would shine through the head and light the wet inside of a mouth.
inline const char* kResolveMain = R"(Texture2D<float> ShFill:register(t11);Texture2D<float> ShRim:register(t12);cbuffer Studio:register(b3){float4x4 fillVP,rimVP,seenVP;};
LitOut main(float4 pos:SV_POSITION,float2 uv:TEXCOORD0){int3 p=int3(pos.xy,0);float d=D0.Load(p);if(d>=1){float v=saturate(1-length(uv-.5)*.75);return plain(float4(toS(bg.rgb*lerp(.55,1.15,v)),bg.a));}
@SURFACE@ if(mode.x==1)return plain(float4(toS(alb),1));if(mode.x==2)return plain(float4(N*.5+.5,1));if(mode.x==3)return plain(float4(r.xxx,1));if(mode.x==4)return plain(float4(toS(f0),1));if(mode.x==5)return plain(float4(metal.xxx,1));if(mode.x==6)return plain(float4(ao.xxx,1));if(mode.x==7)return plain(float4(toS(tone(emi)),1));if(mode.x==8)return plain(float4(sss.xxx,1));if(mode.x==9)return plain(float4(hash3(sm*7+3),1));
 if(mode.x>=10)return plain(float4(e.rgb*(saturate(dot(N,normalize(eye.xyz)))*.6+.4),1));
 float4 h=mul(float4(uv*float2(2,-2)+float2(-1,1),d,1),invVP);float3 w=h.xyz/h.w;float3 Vv=normalize(eye.xyz-w);if(eye.w>0)Vv=normalize(rimDir.w>0?float3(0,0,1):Vv);float ao0=ao;float3 open_;if(mode.z)ao=min(ao,ssao(p,uv,d,N,Vv,open_));float sh=shadow(w,saturate(dot(N,keyDir.xyz)));float3 dalb=alb*(1-metal);float nv=saturate(dot(N,Vv)),so=openSpec(nv,ao0,1-r),sa=openSpec(nv,ao,1-r);
 Surf S={N,Vv,T,dalb,f0,f90,1-r,g.y,.95+.05*saturate(n4.w),sm==5||sm==6?1-.99*saturate(e.w):1,so,sm,(fl&4)!=0,e};
 float3 ct=float3(contact(p,uv,d,N,keyDir.xyz,seenVP),contact(p,uv,d,N,fillDir.xyz,seenVP),contact(p,uv,d,N,rimDir.xyz,seenVP));bool deep=scatters(sm)&&mode.y;
 Lit l=(Lit)0;light(l,keyDir.xyz,float3(1,.96,.9)*inten.x*PI*.55,S,0,sh*ct.x,deep?covered(through(w),ct.x):0);
 bool thin=scatters(sm)&&mode.y;float3 seen=float3(sh,shadowIn(ShFill,fillVP,w,saturate(dot(N,fillDir.xyz))),shadowIn(ShRim,rimVP,w,saturate(dot(N,rimDir.xyz))));light(l,fillDir.xyz,float3(.75,.85,1)*inten.y*PI*.55,S,0,seen.y*ct.y,thin?covered(thick(ShFill,fillVP,w),ct.y):0);light(l,rimDir.xyz,float3(.9,.95,1)*inten.z*PI*.55,S,0,seen.z*ct.z,thin?covered(thick(ShRim,rimVP,w),ct.z):0);
 float3 R=mirrorDir(N,Vv,r),Nd=N;float2 br=envBrdf(r,nv),fl2=around(Nd,Vv,r);float3 irr=env(Nd,1,1)*.62*fl2.x/.282095;l.df+=inten.w*irr*bounce(ao,dalb);l.sp+=inten.w*env(R,r,seen)*(f0*br.x+br.y*f90)*fuzzAround(g.y,nv,1-r)*sa;return litOut(l,emi,dalb,sm,e,viewZ(uv,d));}
)";

/// Level lighting: the game's lights, zones and probe volumes. Falloff, cone, haze and probe lookup follow the original forward shaders (docs/LEVELS.md);
/// exposure, white balance and tone curve use the game's settings with formulas of our own.
inline const char* kSceneHead = R"(
struct SL{float3 color;uint type;float3 pos;float r2;float3 dir;float falloff;float outer;float rcp;int shadow;float cull;float cullFade;float filter;float bias;uint mapSize;};
struct SM{float4 r[4];float4 tile;/* scale, offset in the shared picture */float4 k;/* filter radius, bias in metres, depth to metres */};
struct GV{float4x4 inv;float4 ind;float4 atlas;float4 lo[3];float4 ra[3];float4 tint;};
cbuffer Lv:register(b1){float4x4 casc[3];float4 split;float4 sunC;float4 sunD;float4 fogC;float4 fogL;float4 fogD;float4 fogP;float4 volA;float4 volP;float4 envT;float4 envR;float4 envSH[4];int4 cnt;GV gv[3];};
StructuredBuffer<SL> Ls:register(t9);TextureCube Env:register(t10);Texture2D<float> Sh1:register(t11);Texture2D<float> Sh2:register(t12);Texture3D G3[15]:register(t13);Texture2D<float> Far:register(t28);StructuredBuffer<SM> Lsh:register(t29);Texture2D<float> LampD:register(t30);SamplerState ls:register(s1);
float3 envDir(float3 d){return float3(d.x*envR.x-d.z*envR.y,d.y,d.x*envR.y+d.z*envR.x);}
float4 basis(float3 n,float blur){return float4(.282095,n.y*.488603*blur,n.z*.488603*blur,n.x*.488603*blur);}
float3 envEval(float3 n,float blur){float4 b=basis(envDir(n),blur);return max(b.x*envSH[0].rgb+b.y*envSH[1].rgb+b.z*envSH[2].rgb+b.w*envSH[3].rgb,0);}
// Light from the probe volumes around w: rgb with four coefficients each, and the visible part of the sky. Returns false outside every volume.
// As in the game the point moves away from its own surface (by one probe step: inferred), volumes come by priority, and the
// direction-dependent part turns with a rotated volume. Cells of size 0 hold no probes; the next volume covers them.
#define GIV(I) {float3 q=mul(float4(w+n*gv[I].atlas.w,1),gv[I].inv).xzy;bool ok=all(abs(q)<.5);if(ok){q+=.5;if(gv[I].ind.w>0){float3 t=q*gv[I].ind.xyz;float4 b=round(G3[I*5+4].Load(int4(t,0))*255);ok=b.w>0;float lb=fmod(b.z,4);q=float3(b.x*4+lb,b.y,floor(b.z/4))+frac(t)*b.w+.5;q/=gv[I].atlas.xyz;}}if(ok){float4 k=float4(gv[I].tint.rgb,1);c0=G3[I*5].SampleLevel(ls,q,0)*k;float4 y=(G3[I*5+1].SampleLevel(ls,q,0)*gv[I].ra[0]+gv[I].lo[0])*k,z=(G3[I*5+2].SampleLevel(ls,q,0)*gv[I].ra[1]+gv[I].lo[1])*k,x=(G3[I*5+3].SampleLevel(ls,q,0)*gv[I].ra[2]+gv[I].lo[2])*k;float3x3 m=(float3x3)gv[I].inv;float3 sc=1/sqrt(max(m[0]*m[0]+m[1]*m[1]+m[2]*m[2],1e-12));m[0]*=sc;m[1]*=sc;m[2]*=sc;c1=x*m[1].x+y*m[1].y+z*m[1].z;c2=x*m[2].x+y*m[2].y+z*m[2].z;c3=x*m[0].x+y*m[0].y+z*m[0].z;return true;}}
bool probes(float3 w,float3 n,out float4 c0,out float4 c1,out float4 c2,out float4 c3){if(cnt.y>0)GIV(0) if(cnt.y>1)GIV(1) if(cnt.y>2)GIV(2) c0=c1=c2=c3=0;return false;}
float pcf(Texture2D<float> t,float4x4 m,float3 w,float bias,out bool inside){float4 p=mul(float4(w,1),m);inside=all(abs(p.xy)<.97)&&p.z>0&&p.z<1;float2 u=p.xy*float2(.5,-.5)+.5;float s=0;for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++)s+=t.SampleCmpLevelZero(sc,u+float2(x,y)*1.2/2048,p.z-bias);return s/9;}
float sunShadow(float3 w,float3 n){if(!mode.y)return 1;bool in_;float s=pcf(Sh,casc[0],w+n*.03,.0004,in_);if(in_)return s;s=pcf(Sh1,casc[1],w+n*.1,.0004,in_);if(in_)return s;s=pcf(Sh2,casc[2],w+n*.3,.0004,in_);return in_?s:1;}
float sunThrough(float3 w){if(!mode.y)return 0;if(all(abs(mul(float4(w,1),casc[0]).xy)<.97))return thick(Sh,casc[0],w);if(all(abs(mul(float4(w,1),casc[1]).xy)<.97))return thick(Sh1,casc[1],w);return all(abs(mul(float4(w,1),casc[2]).xy)<.97)?thick(Sh2,casc[2],w):0;}
// Shadow of a lamp (forwardplusshadowsresolve_cs): eight comparisons on a disc turned differently in every pixel. y: metres of material in front
// of the point, for surfaces that let light through; there the game reads plain depth on both sides of the point.
static const float2 kDisc[8]={float2(.495261,-.550706),float2(-.131719,.924530),float2(.862155,.389093),float2(-.714494,-.182296),float2(.191591,-.006435),float2(-.168339,-.432008),float2(-.343997,.382709),float2(-.029449,-.956976)};
float2 lampShadow(int i,float3 w,float2 px,bool through_){SM m=Lsh[i];float4 p=w.x*m.r[0]+w.y*m.r[1]+w.z*m.r[2]+m.r[3];if(p.w<=0||any(abs(p.xy)>p.w))return float2(1,0);
 float2 u=(p.xy/p.w)*float2(.5,-.5)+.5,c,o,lo=m.tile.zw+.5/4096,hi=m.tile.zw+m.tile.xy-.5/4096;u=u*m.tile.xy+m.tile.zw;sincos(6.283185*frac(52.9829189*frac(dot(px+5.588238*misc.w,float2(.06711056,.00583715)))),o.y,o.x);
 if(through_){float d=0;for(int j=-1;j<2;j+=2){float z=LampD.SampleLevel(ls,clamp(u+o*j*2*m.k.x,lo,hi),0);d+=max(p.w-m.k.w/(z+m.k.z),0);}return float2(1,d*.5);}
 float z=saturate(m.k.w/max(p.w-m.k.y,.001)-m.k.z),s=0;for(int j=0;j<8;j++)s+=LampD.SampleCmpLevelZero(sc,clamp(u+(kDisc[j].x*o+kDisc[j].y*float2(-o.y,o.x))*m.k.x,lo,hi),z);return float2(s*.125,0);}
int lampFace(SL l,float3 v){if(l.type!=1)return l.shadow;float3 a=abs(v);/* v: towards the lamp */return l.shadow+(a.x>=a.y&&a.x>=a.z?(v.x<0?0:1):a.y>=a.z?(v.y<0?2:3):(v.z<0?4:5));}
// Light of the sky through the part of it a probe sees: the product of both, as the game forms it.
float3 skyAround(float4 o,float3 n,float2 k){float4 s[3];for(int i=0;i<3;i++)s[i]=float4(envSH[0][i],envSH[1][i],envSH[2][i]*envR.x-envSH[3][i]*envR.y,envSH[3][i]*envR.x+envSH[2][i]*envR.y);
 float3 c;float4 b=float4(k.x,n.yzx*k.y);for(int j=0;j<3;j++)c[j]=.282095*(b.x*dot(o,s[j])+dot(b.yzw,o.x*s[j].yzw+o.yzw*s[j].x));return max(c,0)*envT.rgb;}
Texture2D Mir:register(t31);cbuffer Sr:register(b2){float4x4 vpM,pastM;float4 sr;/* strength, lowest gloss, border, thickness */float4 sr2;/* steps, pixels per step */};
// What a probe sees of the sky times the cone left open by what the picture shows nearby (reflection_cs with g_enableSSDO_AO, which the program switches on
// with ambient shadows). Roots of hair lose the sky this way as well, besides their plain occlusion.
float4 skySeen(float4 o,float3 b,float a){if(!mode.z)return o;float k=(1-a)*1.5-.5;float4 c=float4(1.772454*(1-k),b.yzx*(.767495*(1-k*k)));return .282095*float4(dot(c,o),c.yzw*o.x+c.x*o.yzw);}
float3 worldAt(float2 uv,float d){float4 h=mul(float4(uv*float2(2,-2)+float2(-1,1),d,1),invVP);return h.xyz/h.w;}
)";
inline const char* kSceneMain = R"(
LitOut main(float4 pos:SV_POSITION,float2 uv:TEXCOORD0){int3 p=int3(pos.xy,0);float d=D0.Load(p);if(d>=1)return plain(float4(cnt.w?envEval(normalize(worldAt(uv,.5)-eye.xyz),1)*envT.rgb:bg.rgb,1));
@SURFACE@
 float3 w=worldAt(uv,d),Vv=normalize(eye.xyz-w),dalb=alb*(1-metal),R=mirrorDir(N,Vv,r);Lit q3=(Lit)0;float ao0=ao,far=1;float3 open_=N;if(mode.z){far=ssao(p,uv,d,N,Vv,open_);ao=min(ao,far);}float nv=saturate(dot(N,Vv)),so=openSpec(nv,ao0,1-r),sa=so;if(mode.z){float t=1-saturate((1-far-saturate(dot(R,open_)))*2);sa=min(so,lerp(t,far,r*max(r*r,.001)));}
 Surf S={N,Vv,T,dalb,f0,f90,1-r,g.y,.95+.05*saturate(n4.w),sm==5||sm==6?1-.99*saturate(e.w):1,so,sm,(fl&4)!=0,e};
 if(sunC.w>0){float s=dot(N,sunD.xyz)>-.4?sunShadow(w,N):0;float ct=s>.01?contact(p,uv,d,N,sunD.xyz,vpM):1;light(q3,sunD.xyz,sunC.rgb,S,0,s*ct,scatters(sm)?covered(sunThrough(w),ct):0);}
 float3 fill=1;for(int i=0;i<cnt.x;i++){SL l=Ls[i];float3 v=l.pos-w;float d2=dot(v,v);if(l.type==3){fill*=lerp(l.color,1,saturate(sqrt(d2)*l.falloff));continue;}
  float win=saturate(1-d2*d2*l.falloff);if(win<=0)continue;v*=rsqrt(max(d2,1e-8));float t=1;if(l.type==0){t=saturate((saturate(dot(l.dir,v))-l.outer)*l.rcp);t*=t*(3-2*t);if(t<=0)continue;}
  float solid=6.283185*(1-1/sqrt(l.r2/max(d2-l.r2,.001)+1));float2 sh=l.shadow>=0?lampShadow(lampFace(l,v),w,pos.xy,scatters(sm)):float2(1,0);if(l.shadow>=0&&sh.x>.01&&(sm<2||sm>4)){float ct=contact(p,uv,d,N,v,vpM);sh.x*=ct;if(sm==1)sh.y=covered(sh.y,ct);}light(q3,v,l.color*(solid*win*win*t),S,acos(saturate(1-solid*.159155))/PI,sh.x,sh.y);}
 float4 c0,c1,c2,c3,sky;float3 irr,rad,Nd=N;float2 fl2=around(Nd,Vv,r);float3 skyR=envEval(R,1)*envT.rgb;
 if(Far.Load(p)!=d&&probes(w,(fl&1)?0:N,c0,c1,c2,c3)){float4 b=float4(fl2.x,Nd.yzx*fl2.y),q2=basis(R,1);sky=skySeen(float4(c0.a,c1.a,c2.a,c3.a),open_,far);irr=max(b.x*c0.rgb+b.y*c1.rgb+b.z*c2.rgb+b.w*c3.rgb,0)+skyAround(sky,Nd,fl2);rad=max(q2.x*c0.rgb+q2.y*c1.rgb+q2.z*c2.rgb+q2.w*c3.rgb,0)+skyR*saturate(dot(q2,sky));}
 else{float2 o=envR.z*lerp(1,float2(N.y,R.y)*.5+.5,envR.w);sky=skySeen(float4(3.544908,0,0,0),open_,far);irr=skyAround(sky,Nd,fl2)*o.x;rad=skyR*o.y*saturate(dot(basis(R,1),sky));}
 float2 br=envBrdf(r,nv);float3 spec=cnt.w?Env.SampleLevel(ls,envDir(R),r*max(envT.w-3,0)).rgb/max(envEval(R,1),.02):1;
 float3 around_=min(spec,16)*rad*sa;
 if(sr.x>0){float4 m=Mir.Load(p);float2 e2=abs(uv*2-1);float b=sr.z,k=b*(b-1),edge=max(e2.x,e2.y);k=k==0?-1e5:1/k;edge=smoothstep(0,1,saturate(edge*k+(b*b-1)*k));/* nearer to the rim than the border fades out */
  around_=lerp(around_,m.rgb/max(m.a,1e-4),saturate(2*m.a-.25)*edge*saturate((1-r-sr.y)*20)*sr.x);}
 q3.df+=irr*bounce(ao,dalb);q3.sp+=around_*(f0*br.x+br.y*f90)*fuzzAround(g.y,nv,1-r);q3.df=min(max(q3.df*fill,0),60000);q3.sp=min(max(q3.sp*fill,0),60000);return litOut(q3,emi*fill,dalb,sm,e,viewZ(uv,d));}
)";
/// Reflections of what the picture itself shows, after ssao_ao_cs and ssreflections_cs: rays spread like the gloss of the surface walk over the picture until
/// something lies between 1% and the set thickness in front of them, and bring back the color the last picture had there. rgb: sum of the hits, a: their share.
/// The game walks a picture of half the size, 1.5 pixels at a time, with one ray per pixel smoothed over neighbours and time; here the rays of one pixel are averaged.
inline const char* kMirrorPs = R"(
Texture2D<float> Lin:register(t32);
float4 main(float4 pos:SV_POSITION,float2 uv:TEXCOORD0):SV_Target{int3 p=int3(pos.xy,0);float d=D0.Load(p),gl=G0.Load(p).z;if(d>=1||gl<=sr.y)return 0;float2 size;Lin.GetDimensions(size.x,size.y);
 float3 w=worldAt(uv,d),V=normalize(eye.xyz-w),N=normalize(N0.Load(p).xyz*2-1);float a=max((1-gl)*(1-gl),.001),z=Lin.Load(p);float3 X=normalize(cross(abs(N.y)<.99?float3(0,1,0):float3(1,0,0),N)),Y=cross(N,X);float4 sum=0;float n0=frac(52.9829189*frac(dot(pos.xy,float2(.06711056,.00583715))));
 [loop]for(int i=0;i<4;i++){float k=misc.w*4+i;float2 x=frac(float2(n0,frac(n0*7.31))+float2(.7548777,.5698403)*(k+1));x.y*=.7;float c=sqrt((1-x.y)/(1+(a*a-1)*x.y)),s=sqrt(1-c*c),ph=6.2831853*x.x;float3 H=X*(s*cos(ph))+Y*(s*sin(ph))+N*c,R=reflect(-V,H);if(dot(R,N)<=0)continue;
  float4 q=mul(float4(R,0),vpM);float2 ndc=uv*float2(2,-2)+float2(-1,1);float3 v=float3((q.xy-ndc*q.w)*float2(.5,-.5),-q.w/z)/z;/* how place and 1/depth change along the ray */float m=max(abs(v.x)*size.x,abs(v.y)*size.y);if(m<1e-9)continue;v*=sr2.y/m;
  float3 at=float3(uv,1/z)+v*(.5+frac(n0+k*.618034));bool hit=false;[loop]for(int j=0;j<int(sr2.x);j++){if(any(at.xy<0)||any(at.xy>=1)||at.z<.01||at.z>10)break;float o=Lin.Load(int3(at.xy*size,0))*at.z;if(o<=.99&&o>=(sr.w>2.5?-1:1-sr.w*at.z)){hit=true;break;}at+=v;}
  if(!hit&&at.z>1/96.)continue;float2 h=saturate(at.xy);float3 wd=eye.xyz+(worldAt(h,.5)-eye.xyz);float4 g=mul(float4(worldAt(h,.5)-eye.xyz,0),vpM);wd=eye.xyz+(worldAt(h,.5)-eye.xyz)*(1/max(at.z,1e-4)/max(g.w,1e-6));
  float4 b=mul(float4(wd,1),pastM);if(b.w<=0)continue;float2 u=b.xy/b.w*float2(.5,-.5)+.5;if(any(u<0)||any(u>1))continue;sum+=float4(min(Mir.SampleLevel(ls,u,0).rgb,60000),1);}
 return sum/4;}
)";
/// Light spreading under the skin (ssss_cs): blurs the light on the surface along one of two crossed directions that turn with the pixel.
inline const char* kSkinPs = R"(Texture2D I:register(t0);Texture2D A:register(t1);SamplerState s:register(s1);cbuffer C:register(b0){float4 tap[8];/* share, place */float4 k;/* uv per unit, pass, strongest step */};
float4 main(float4 p:SV_POSITION,float2 uv:TEXCOORD0):SV_Target{int3 q=int3(p.xy,0);float4 c=I.Load(q);float w=A.Load(q).w,z=abs(c.w);if(w<=0||z<=0)return c;float a=frac(((q.y&3)*4+(q.x&3))*1.6180340)*1.5707964;float2 d=k.z>0?float2(sin(a),cos(a)):float2(cos(a),-sin(a));
 d*=k.xy*w*min(1/z,2);d=clamp(d,-k.w,k.w);float3 o=c.rgb*tap[0].rgb;for(int i=1;i<8;i++){float4 v=I.SampleLevel(s,uv+d*tap[i].w,0);o+=tap[i].rgb*lerp(v.rgb,c.rgb,saturate(abs(v.w/z-1)*18));}return float4(o,c.w);}
)";
/// Puts light, color and the rest together; the studio view also leaves for the screen here.
inline const char* kJoinPs = R"(Texture2D K:register(t0);Texture2D I:register(t1);Texture2D A:register(t2);cbuffer C:register(b0){float4 k;};
float3 tone(float3 x){float m=max(max(x.r,max(x.g,x.b)),1e-6);return x*1.45/pow(1+pow(1.45*m,2.5),.4);}/* like the game's curve: dark values pass, only bright ones bend, by the strongest channel. A film curve per channel made dark hair too black and redder than its texture */ float3 toS(float3 c){return c<.0031308?c*12.92:1.055*pow(max(c,1e-6),1/2.4)-.055;}
float4 main(float4 p:SV_POSITION,float2 uv:TEXCOORD0):SV_Target{int3 q=int3(p.xy,0);float4 c=K.Load(q),i=I.Load(q);if(i.w==0)return c;c.rgb+=i.rgb*A.Load(q).rgb;if(k.y>0)c.rgb=toS(tone(c.rgb*k.x));return c;}
)";
/// The mist as the game computes it (volumetric_fog_density_cs, _lighting_cs, _integrate_cs): cells in front of the camera, deeper with the distance.
/// Every cell gathers the sun, the lamps and the probes evenly from all sides; then each row is summed from front to back. Densities count in halvings.
inline const char* kFogCs = R"(
cbuffer Fv:register(b2){float4x4 invV;float4 ray;/* half width, half height, metres per unit, absorption */float4 jit;float4 grid;/* middle of the particle grid, in use */};
Texture3D<float> PcS:register(t31);Texture3D<float> PcD:register(t32);RWTexture3D<float4> Fog:register(u0);RWTexture3D<float4> Lit3:register(u1);RWTexture3D<float4> Dir3:register(u2);
static const float3 kN=float3(240,135,128);
float zAt(float s){return (exp2(5*s/kN.z)-1)*ray.z;}
float pg(Texture3D<float> t,int3 i){return all(i>=0)&&all(i<128)?t.Load(int4(i,0)):0;}
float added(Texture3D<float> t,float3 w){float3 p=(w-grid.xyz)/32;p=abs(p)<.25?p:.5*p+.125*sign(p);p=p*(127/256.)+.5;if(any(abs(p-.5)>.5))return 0;p=p*128-.5;int3 i=floor(p);p-=i;
 float a=lerp(lerp(lerp(pg(t,i),pg(t,i+int3(1,0,0)),p.x),lerp(pg(t,i+int3(0,1,0)),pg(t,i+int3(1,1,0)),p.x),p.y),lerp(lerp(pg(t,i+int3(0,0,1)),pg(t,i+int3(1,0,1)),p.x),lerp(pg(t,i+int3(0,1,1)),pg(t,i+1),p.x),p.y),p.z);return saturate(a-1)*2048;}
float one(Texture2D<float> t,float4x4 m,float3 w,out bool inside){float4 p=mul(float4(w,1),m);inside=all(abs(p.xy)<.97)&&p.z>0&&p.z<1;return t.SampleCmpLevelZero(sc,p.xy*float2(.5,-.5)+.5,p.z-.0004);}
float sunAt(float3 w){if(!mode.y)return 1;bool q;float s=one(Sh,casc[0],w,q);if(q)return s;s=one(Sh1,casc[1],w,q);if(q)return s;s=one(Sh2,casc[2],w,q);return q?s:1;}
float lampAt(int i,float3 w){SM m=Lsh[i];float4 p=w.x*m.r[0]+w.y*m.r[1]+w.z*m.r[2]+m.r[3];if(p.w<=0||any(abs(p.xy)>p.w))return 1;float2 u=clamp(((p.xy/p.w)*float2(.5,-.5)+.5)*m.tile.xy+m.tile.zw,m.tile.zw+.5/4096,m.tile.zw+m.tile.xy-.5/4096);return LampD.SampleCmpLevelZero(sc,u,saturate(m.k.w/max(p.w-m.k.y,.001)-m.k.z));}
[numthreads(8,8,1)]void fog(uint3 id:SV_DispatchThreadID){if(any(id.xy>=uint2(240,135)))return;float2 n=(id.xy+jit.xy)/kN.xy*float2(2,-2)+float2(-1,1);float3 v=float3(n*ray.xy,-1);float vl=length(v);float3 wd=mul(v,(float3x3)invV);
 uint near_[32];uint cnt_=0;[loop]for(int a=0;a<cnt.x&&cnt_<32;a++){SL l=Ls[a];if(l.type==3||l.falloff<=0)continue;float3 q=l.pos-eye.xyz;float t=max(dot(q,wd)/(vl*vl),0),rg=pow(l.falloff,-.25);q-=wd*t;if(dot(q,q)<rg*rg)near_[cnt_++]=a;}
 float3 sum=0,sky=envSH[0].rgb*.282095*envT.rgb;float depth=0,z0=0;
 [loop]for(uint k=0;k<128;k++){float z1=zAt(k+1),z=zAt(k+jit.z);float3 w=eye.xyz+wd*z;
  float m=volA.w*min(1,exp(volP.x*(volP.w-w.y))),f=saturate(z*vl/max(volP.y,1e-3)-1);float s=m*f*1.442695,ab=ray.w*min(1,exp(volP.x*(volP.w-w.y)))*f*1.442695;if(grid.w>0){s+=added(PcS,w);ab+=added(PcD,w);}
  float4 c0,c1,c2,c3;float3 L=sky*envR.z;if(probes(w,0,c0,c1,c2,c3))L=max(c0.rgb,0)*.282095+sky*saturate(c0.a*.282095);float3 D=0;const float3 lum=float3(.299,.587,.114);
  if(sunC.w>0){float3 c=sunC.rgb*(sunAt(w)*.0795775);L+=c;D+=sunD.xyz*dot(c,lum);}
  [loop]for(uint j=0;j<cnt_;j++){SL l=Ls[near_[j]];float3 q=l.pos-w;float d2=dot(q,q),win=saturate(1-d2*d2*l.falloff);if(win<=0)continue;q*=rsqrt(max(d2,1e-8));float t=1;if(l.type==0){t=saturate((saturate(dot(l.dir,q))-l.outer)*l.rcp);t*=t*(3-2*t);if(t<=0)continue;}
   float3 c=l.color*(6.283185*(1-1/sqrt(l.r2/max(d2-l.r2,.001)+1))*win*win*t*.0795775);if(l.shadow>=0)c*=lampAt(lampFace(l,q),w);L+=c;D+=q*dot(c,lum);}
  float dz=z1-z0,od=(s+ab)*dz;sum+=exp2(-depth)*L*volA.rgb*(s/max(s+ab,1e-6)*(1-exp2(-od)));depth+=od;z0=z1;
  Fog[uint3(id.xy,k)]=float4(min(sum,60000),min(depth,1000));Lit3[uint3(id.xy,k)]=float4(min(L,60000),1);Dir3[uint3(id.xy,k)]=float4(D/max(dot(L,lum),1e-6),1);}}
)";
/// Haze between the eye and the surface, over surfaces and sky alike: rgb added, alpha is what stays of the light behind.
inline const char* kSceneFogPs = R"(
Texture3D FogV:register(t31);static const float3 kCells=float3(240,135,128);
float rise(float x){return abs(x)>.01?(1-exp(-x))/x:1;}
float4 main(float4 pos:SV_POSITION,float2 uv:TEXCOORD0):SV_Target{float d=D0.Load(int3(pos.xy,0));float3 v=worldAt(uv,min(d,.99999))-eye.xyz;float len=d>=1?fogP.z:length(v);v=normalize(v);
 float3 add=0;float T=1;
 /* the mist cells, looked up where this pixel's surface is */ float vz=d>=1?1e5:viewZ(uv,d);float4 m=FogV.SampleLevel(ls,float3(uv,saturate(.2*log2(1+abs(vz)*31/volP.z)))*((kCells-1)/kCells)+.5/kCells,0);if(volP.z>0){add=m.rgb;T=min(exp2(-m.a),1);}
 if(fogP.y>0){float k=rise(v.y*len*fogC.w)*fogD.w*fogP.y*max(len-fogP.x,0),t=min(exp2(-k),1);add+=T*(fogC.rgb+fogL.rgb*pow(saturate(dot(v,fogD.xyz)),max(fogL.w,1e-3)))*(1-t);T*=t;}
 return float4(add,T);}
)";
inline const char* kLumaPs = R"(Texture2D H:register(t0);SamplerState s:register(s1);float main(float4 p:SV_POSITION,float2 uv:TEXCOORD0):SV_Target{return log2(max(dot(H.SampleLevel(s,uv,0).rgb,float3(.2126,.7152,.0722)),1e-4));})";
// Water drops and heat bend the picture behind them (the InputRefraction part of posteffectscombined_fullres): offsets and depths are summed per pixel,
// z counts the drops as -1 on every other pixel. The longest of four bends that does not fetch something in front of the drop is used. The game shifts
// the four steps by a noise picture over time; here sixteen even shifts are averaged.
inline const char* kBendPs = R"(Texture2D H:register(t0);Texture2D B:register(t1);Texture2D<float> Z:register(t2);SamplerState s:register(s1);
bool behind(float2 uv,float d){uint w,h;Z.GetDimensions(w,h);int2 p=clamp(int2(uv*float2(w,h)),0,int2(w,h)-1);return Z.Load(int3(p,0))>=d;}
float4 main(float4 p:SV_POSITION,float2 uv:TEXCOORD0):SV_Target{float4 b=B.Load(int3(p.xy,0));float2 o=b.xy*float2(1,-1);if(dot(o,o)==0)return float4(H.Load(int3(p.xy,0)).rgb,1);
 int2 q=int2(p.xy);uint w,h;B.GetDimensions(w,h);float n=0;for(int k=0;k<4;++k)n=min(n,B.Load(int3(min(q+int2(k&1,k>>1),int2(w,h)-1),0)).z);float d=b.w/max(-n,1);float3 c=0;
 for(int j=0;j<16;++j){float r=(j+.5)/64,a=0;for(int i=3;i>=0;--i){float f=i*.25+r;if(behind(uv+o*f,d)){a=f;break;}}c+=H.SampleLevel(s,uv+o*a,0).rgb/16;}return float4(c,1);})";
// The game's bloom (posteffectscombined_halfres, bloom_cs and 0x1404135D0, which fills their constants). Bright places are picked from
// the exposed picture at a quarter of its size, each group of four weighted by 1/(1+brightest) so that single sparks do not flicker; a narrow
// blur runs at that size, a wide one at half of it. The blur radii are in pixels of a 1920x1080 picture.
inline const char* kBloomPs = R"(Texture2D H:register(t0);Texture2D<float> Lm:register(t1);Texture2D W:register(t2);SamplerState s:register(s1);
cbuffer C:register(b0){float4 ex;float4 lum;/* start, full, falloff, most */float4 sc;/* most falloff, scale, step */float4 px;/* one pixel, stage */};
float peak(float3 c){return max(c.r,max(c.g,c.b));}
float3 bright(float3 c){float l=dot(c,float3(.299,.587,.114)),r=1/max(lum.y-lum.x,1e-7),ramp=pow(saturate(l*r-lum.x*r),lum.z);float k=lum.y-1/max(sc.x,1e-9);float most=saturate(sc.x-1/max(l-k,1e-9))*max(lum.w-lum.y,0)+lum.y;return c*saturate(most/max(l,1e-9))*ramp;}
float3 blur(float2 uv,float2 d,int n,float sigma){float3 a=0;float t=0;for(int i=-n;i<=n;++i){float w=exp(-i*i/(2*sigma*sigma));a+=H.SampleLevel(s,uv+d*i,0).rgb*w;t+=w;}return a/t;}
float4 main(float4 p:SV_POSITION,float2 uv:TEXCOORD0):SV_Target{float3 c=0;
 if(px.z==0){float want=-2.473931-Lm.SampleLevel(s,float2(.5,.5),16)+ex.z,ev=clamp(want,ex.x-ex.y*.5,ex.x+ex.y*.5);
  for(int q=0;q<4;++q){float2 o=uv+(float2(q&1,q>>1)-.5)*px.xy*.5;float3 a=0;for(int k=0;k<4;++k)a+=H.SampleLevel(s,o+(float2(k&1,k>>1)-.5)*px.xy*.25,0).rgb*.25;a=bright(max(a,0)*exp2(ev+ex.w));c+=a/(1+peak(a))*.25;}
  return float4(clamp(c/max(1-peak(c),1e-4),0,20),1);}
 if(px.z==1)return float4(H.SampleLevel(s,uv,0).rgb,1);
 c=blur(uv,px.xy*sc.zw,px.z>3?18:12,lum.x)*lum.y;if(px.z==3)c+=W.SampleLevel(s,uv,0).rgb;return float4(c,1);}
)";
inline const char* kGradePs = R"(Texture2D H:register(t0);Texture2D<float> Lm:register(t1);Texture3D Lut:register(t2);Texture2D Bl:register(t3);SamplerState s:register(s1);
cbuffer C:register(b0){float4 ex;/* fixed EV, range, bias, extra */float4 tone;/* contrast, shoulder, crosstalk, has LUT */float4 wb[3];float4 vc;/* vignette color, brightness */float4 vf;/* falloff, scale */};
float3 toS(float3 c){return c<.0031308?c*12.92:1.055*pow(max(c,1e-6),1/2.4)-.055;}
// The order and the formulas are the game's (posteffectscombined_fullres and the code that fills its constants): exposure, bloom, white balance, vignette,
// color table addressed in ARRI LogC, then the power curve of T. Lottes (GDC 2016) with middle grey .18 and white 16; values up to middle grey stay as they are.
float3 toLog(float3 x){return x>.010591?.247190*log10(5.555556*x+.052272)+.385537:5.367655*x+.092809;}
float3 toLin(float3 y){return y>.149658?(pow(10,(y-.385537)/.247190)-.052272)*.18:(y-.092809)*.186301;}
float3 curve(float3 x){float a=tone.x,s=tone.y,hi=16,mid=.18;float ma=pow(mid,a),ms=pow(mid,s),ha=pow(hi,a),hs=pow(hi,s);float c=(hs*ma-ha*ms*mid)/((hs-ms)*mid),b=(ma-mid*c)/(ms*mid);float3 y=min(max(x,1e-9),hi);return x>mid?pow(y,a)/(pow(y,s)*b+c):x;}
float4 main(float4 p:SV_POSITION,float2 uv:TEXCOORD0):SV_Target{float3 c=H.Load(int3(p.xy,0)).rgb;float want=-2.473931-Lm.SampleLevel(s,float2(.5,.5),16)+ex.z,ev=clamp(want,ex.x-ex.y*.5,ex.x+ex.y*.5);c*=exp2(ev+ex.w);c+=Bl.SampleLevel(s,uv,0).rgb;c=max(float3(dot(wb[0].xyz,c),dot(wb[1].xyz,c),dot(wb[2].xyz,c)),0);
 float vg=saturate(pow(max(uv.x*vf.y*uv.y*(1-uv.x)*(1-uv.y),1e-9),vf.x)*(1-vc.w)+vc.w);c*=lerp(vc.rgb,1,vg);
 if(tone.w>0)c=max(toLin(Lut.SampleLevel(s,toLog(c)*31./32+.5/32,0).rgb),0);
 float pk=max(max(c.r,max(c.g,c.b)),1e-6);float3 each=curve(c),whole=c/pk*curve(pk).x;return float4(toS(saturate(lerp(whole,each,tone.z))),1);}
)";
}
