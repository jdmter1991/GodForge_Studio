#pragma once
namespace gf {
// Shared vertex transform; reproduces the game's skinning maths (w3 = 1-(w0+w1+w2), unorm normals already expanded on load).
inline const char* kVsCommon = R"(
struct VIn { float3 p:POSITION; float3 n:NORMAL; float4 t:TANGENT; float2 uv0:TEXCOORD0; float2 uv1:TEXCOORD1; uint4 j:BLENDINDICES; float4 w:BLENDWEIGHT; float4 c:COLOR0; uint id:SV_VertexID; uint inst:SV_InstanceID; };
cbuffer Frame : register(b0) { float4x4 gViewProj; float4x4 gPlace; float4 gShift; int4 gMode; };
// Explicit rows: matrix packing flags are not applied to a bare StructuredBuffer<float4x4>.
struct BoneRows { float4 r0, r1, r2, r3; };
StructuredBuffer<BoneRows> gBones : register(t0); StructuredBuffer<BoneRows> gInstances : register(t1);
float4x4 boneM(uint j) { BoneRows b = gBones[j]; return float4x4(b.r0, b.r1, b.r2, b.r3); }
float4x4 skinM(VIn i) { float4x4 m = boneM(i.j.x)*i.w.x + boneM(i.j.y)*i.w.y + boneM(i.j.z)*i.w.z + boneM(i.j.w)*i.w.w; if (gMode.y) { BoneRows b = gInstances[i.inst]; m = mul(m, float4x4(b.r0, b.r1, b.r2, b.r3)); } return m; }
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
inline const char* kResolvePs = R"(
Texture2D A0:register(t0); Texture2D N0:register(t1); Texture2D G0:register(t2); Texture2D E0:register(t3); Texture2D V0:register(t4); Texture2D<float> D0:register(t5); Texture2D A1:register(t6); Texture2D<float> Sh:register(t7); Texture2D<float> D1:register(t8); SamplerComparisonState sc:register(s0);
cbuffer C:register(b0){float4x4 invVP; float4x4 shadowVP; float4 eye; float4 keyDir; float4 fillDir; float4 rimDir; float4 inten; float4 bg; int4 mode; float4 misc;};
static const float PI=3.14159265;
float D(float a,float nh){float a2=a*a;float d=nh*nh*(a2-1)+1;return a2/(PI*d*d+1e-7);} float V(float a,float nv,float nl){float a2=a*a;return .5/(nl*sqrt(nv*nv*(1-a2)+a2)+nv*sqrt(nl*nl*(1-a2)+a2)+1e-5);} float3 F(float3 f0,float vh){return f0+(max(saturate(50*f0.g),f0)-f0)*pow(1-vh,5);}
float3 env(float3 d,float r){float up=d.y*.5+.5;float3 sky=lerp(float3(.16,.15,.14),float3(.62,.68,.78),smoothstep(0,1,up)); float k=lerp(28,2.5,r); float3 sb=0; sb+=float3(1.15,1.08,1)*5*pow(saturate(dot(d,normalize(float3(-.65,.5,.6)))),k); sb+=float3(.8,.9,1.1)*2.6*pow(saturate(dot(d,normalize(float3(.8,.25,.35)))),k); sb+=float3(1,1,1.1)*3*pow(saturate(dot(d,normalize(float3(.2,.55,-.85)))),k); return sky+sb*lerp(1,.32,r);}
float2 envBrdf(float r,float nv){float4 c0=float4(-1,-.0275,-.572,.022),c1=float4(1,.0425,1.04,-.04);float4 q=r*c0+c1;float a=min(q.x*q.x,exp2(-9.28*nv))*q.x+q.y;return float2(-1.04,1.04)*a+q.zw;}
float3 aces(float3 x){return saturate((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14));} float3 toS(float3 c){return c<.0031308?c*12.92:1.055*pow(max(c,1e-6),1/2.4)-.055;}
float3 hash3(uint n){n=(n<<13)^n;uint3 k=uint3(n,n*16807,n*48271);k=(k*(k*k*15731+789221)+1376312589)&0x7fffffff;return float3(k)/2147483648.0*.75+.25;}
float shadow(float3 w,float nl){if(!mode.y)return 1;float4 p=mul(float4(w,1),shadowVP);float2 u=p.xy*float2(.5,-.5)+.5;float s=0;for(int y=-2;y<=2;y++)for(int x=-2;x<=2;x++)s+=Sh.SampleCmpLevelZero(sc,u+float2(x,y)*1.25/2048,p.z-.0012-.002*(1-nl));return s/25;}
float3 light(float3 L,float3 c,float3 N,float3 Vv,float3 T,float3 alb,float3 f0,float r,int sm,float sss,float sh){float nl=dot(N,L);float3 H=normalize(L+Vv);float a=max(r*r,.002);float nv=saturate(dot(N,Vv))+1e-4,nh=saturate(dot(N,H)),vh=saturate(dot(Vv,H));
 // Strands: normalised longitudinal lobes after Marschner et al. 2003 (width 1/sqrt(n), a quarter of the Fresnel term around the strand). The second lobe passed through the fibre, so it carries the hair's own colour.
 if(sm>=5){float tl=dot(T,L);float wrap=saturate(nl*.5+.5);float dif=sqrt(saturate(1-tl*tl))*wrap;float n1=lerp(120,5,r),n2=max(n1*.25,2);float th=dot(T,H);float s1=.1*sqrt(n1)*pow(saturate(1-th*th),n1*.5);float th2=dot(normalize(T+N*.12),H);float s2=.1*sqrt(n2)*pow(saturate(1-th2*th2),n2*.5);return c*sh*(alb/PI*dif*.75+(f0*s1+alb*.12*s2)*saturate(nl+.15));}
 float3 sp=D(a,nh)*V(a,nv,saturate(nl))*F(f0,vh)*saturate(nl); float3 dif=saturate(nl)*sh; if(sm==1&&misc.y>0){float3 w=float3(.42,.16,.09)*saturate(sss*1.6+.25);dif=saturate((nl+w)/((1+w)*(1+w)))*lerp(float3(1,1,1)*sh,pow(max(sh,.001),float3(.55,.85,1)),.8);} return c*(alb/PI*dif+sp*sh);}
float4 main(float4 pos:SV_POSITION,float2 uv:TEXCOORD0):SV_Target{int3 p=int3(pos.xy,0);float d=D0.Load(p);if(d>=1){float v=saturate(1-length(uv-.5)*.75);return float4(toS(bg.rgb*lerp(.55,1.15,v)),bg.a);}
 float4 a=A0.Load(p),b=A1.Load(p+int3(1,0,0)),n4=N0.Load(p),g=G0.Load(p),e=E0.Load(p);bool k=((uint(p.x)^uint(p.y))&1)!=0;
 // Dithered surfaces can differ between the two passes: take the missing chroma from whichever candidate lies closest in depth.
 float d1=D1.Load(p+int3(1,0,0)),oc=d1<1?b.y:.498039,bd=d1<1?abs(d1-d):1e9;const int2 nb[4]={int2(1,0),int2(-1,0),int2(0,1),int2(0,-1)};if(bd>2e-5)for(int ni=0;ni<4;ni++){int3 q2=p+int3(nb[ni],0);float dd=D0.Load(q2);if(dd<1&&abs(dd-d)<bd){bd=abs(dd-d);oc=A0.Load(q2).y;}}
 float Co=(k?a.y:oc)-.498039,Cg=(k?oc:a.y)-.498039,Y=a.x; float3 q=float3(Y+Co-Cg,Y+Cg,Y-Co-Cg);float3 alb=saturate(q);alb*=alb;
 float3 N=normalize(n4.xyz*2-1);float r=saturate(1-g.z);float ao=g.x;float metal=saturate(a.z);uint fl=uint(round(g.w*255));int sm=fl>>5;bool em=(fl&2)!=0;float f=.16*saturate(a.w)*saturate(a.w);float3 f0=lerp(f.xxx,max(alb,f),metal);float3 T=normalize(e.xyz*2-1+1e-5);float sss=sm==1?e.x:0;float3 emi=em?e.rgb*misc.x:0;
 if(mode.x==1)return float4(toS(alb),1);if(mode.x==2)return float4(N*.5+.5,1);if(mode.x==3)return float4(r.xxx,1);if(mode.x==4)return float4(toS(f0),1);if(mode.x==5)return float4(metal.xxx,1);if(mode.x==6)return float4(ao.xxx,1);if(mode.x==7)return float4(toS(aces(emi)),1);if(mode.x==8)return float4(sss.xxx,1);if(mode.x==9)return float4(hash3(sm*7+3),1);
 if(mode.x>=10)return float4(e.rgb*(saturate(dot(N,normalize(eye.xyz)))*.6+.4),1);
 float4 h=mul(float4(uv*float2(2,-2)+float2(-1,1),d,1),invVP);float3 w=h.xyz/h.w;float3 Vv=normalize(eye.xyz-w);if(eye.w>0)Vv=normalize(rimDir.w>0?float3(0,0,1):Vv);float sh=shadow(w,saturate(dot(N,keyDir.xyz)));float3 dalb=alb*(1-metal);
 float3 c=0;c+=light(keyDir.xyz,float3(1,.96,.9)*inten.x*PI*.55,N,Vv,T,dalb,f0,r,sm,sss,sh);c+=light(fillDir.xyz,float3(.75,.85,1)*inten.y*PI*.55,N,Vv,T,dalb,f0,r,sm,sss,1);c+=light(rimDir.xyz,float3(.9,.95,1)*inten.z*PI*.55,N,Vv,T,dalb,f0,r,sm,sss,1);
 float nv=saturate(dot(N,Vv));float3 R=reflect(-Vv,N);float2 br=envBrdf(r,nv);float so=saturate(pow(nv+ao,exp2(-16*r-1))-1+ao);float3 irr=env(N,1)*.62;c+=inten.w*(dalb*irr*ao+(sm>=5?.35:1)*env(R,r)*(f0*br.x+br.y*saturate(50*f0.g))*so);c+=emi;return float4(toS(aces(c*misc.z)),1);}
)";
}
