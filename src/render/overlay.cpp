// See-through triangles with outlines drawn over the finished picture, hidden where something stands in front: the game's collision in the level view.
#include "render/renderer.h"
#include <d3dcompiler.h>
namespace gf {
static const char* kOverlay = R"(
cbuffer C:register(b0){row_major float4x4 vp;float4 d;} Texture2D<float> Z:register(t0);
struct O{float4 p:SV_POSITION;float w:TEXCOORD0;float3 e:TEXCOORD1;nointerpolation float4 c:COLOR;};
O vs(float3 p:POSITION,float4 c:COLOR,uint i:SV_VertexID){O o;o.p=mul(float4(p,1),vp);o.w=o.p.w;uint k=i%3;o.e=float3(k==0,k==1,k==2);o.c=c;return o;}
float4 ps(O i):SV_TARGET{float z=Z.Load(int3(i.p.xy,0));float seen=z>=1?1e9:d.y/(z-d.x);/* metres to the picture's own surface */
 clip(seen*1.004+.06-i.w);float3 w=fwidth(i.e);float3 a=smoothstep(w*.4,w*1.5,i.e);float line_=1-min(a.x,min(a.y,a.z));return float4(i.c.rgb,lerp(.20,.85,line_)*saturate(1.3-i.w/d.z));})";
ID3D11ShaderResourceView* Renderer::overlay(const std::vector<V3>& corners, const std::vector<uint32_t>& colors, uint64_t stamp, const Camera& cam, float reach) {
    if (!out_.tex) return nullptr; D3D11_TEXTURE2D_DESC od{}, d{}; out_.tex->GetDesc(&od); if (over_.tex) over_.tex->GetDesc(&d); if (d.Width != od.Width || d.Height != od.Height) over_ = makeTarget(od.Width, od.Height, DXGI_FORMAT_R16G16B16A16_FLOAT);
    ctx_->OMSetRenderTargets(0, nullptr, nullptr); ctx_->CopyResource(over_.tex.Get(), out_.tex.Get()); overShown_ = true; auto& g = gb_[0]; const M44 view = cam.view(), proj = cam.proj(float(od.Width) / float(od.Height)); if (corners.size() < 3 || colors.size() != corners.size() / 3 || !g.depthSrv || g.w != od.Width || g.h != od.Height || proj.m[2][3] == 0) return over_.srv.Get();
    auto ok = [](HRESULT h, const char* w) { if (FAILED(h)) throw std::runtime_error(std::string("overlay: ") + w); };
    if (!overVs_) {
        auto make = [&](const char* entry, const char* model) { Com<ID3DBlob> b, e; if (FAILED(D3DCompile(kOverlay, strlen(kOverlay), nullptr, nullptr, nullptr, entry, model, 0, 0, &b, &e))) throw std::runtime_error(std::string("overlay: ") + (e ? static_cast<const char*>(e->GetBufferPointer()) : "compile")); return b; };
        auto v = make("vs", "vs_5_0"), p = make("ps", "ps_5_0"); ok(dev_->CreatePixelShader(p->GetBufferPointer(), p->GetBufferSize(), nullptr, &overPs_), "shader"); const D3D11_INPUT_ELEMENT_DESC il[] = {{"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0}, {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0}}; ok(dev_->CreateInputLayout(il, 2, v->GetBufferPointer(), v->GetBufferSize(), &overIl_), "layout");
        D3D11_BLEND_DESC bd{}; auto& t = bd.RenderTarget[0]; t.BlendEnable = TRUE; t.SrcBlend = D3D11_BLEND_SRC_ALPHA; t.DestBlend = D3D11_BLEND_INV_SRC_ALPHA; t.SrcBlendAlpha = D3D11_BLEND_ONE; t.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA; t.BlendOp = t.BlendOpAlpha = D3D11_BLEND_OP_ADD; t.RenderTargetWriteMask = 15; ok(dev_->CreateBlendState(&bd, &overBlend_), "blending"); ok(dev_->CreateVertexShader(v->GetBufferPointer(), v->GetBufferSize(), nullptr, &overVs_), "shader");
    }
    if (!overVb_ || stamp != overStamp_) { struct Vert { V3 p; uint32_t c; }; std::vector<Vert> v(corners.size()); for (size_t i = 0; i < v.size(); ++i) v[i] = {corners[i], colors[std::min(i / 3, colors.size() - 1)]}; D3D11_BUFFER_DESC bd{UINT(v.size() * sizeof(Vert)), D3D11_USAGE_IMMUTABLE, D3D11_BIND_VERTEX_BUFFER, 0, 0, 0}; D3D11_SUBRESOURCE_DATA sd{v.data(), 0, 0}; overVb_.Reset(); ok(dev_->CreateBuffer(&bd, &sd, &overVb_), "buffer"); overCount_ = uint32_t(v.size()); overStamp_ = stamp; }
    // depth = x + y / distance for this projection
    struct { M44 vp; float d[4]; } c{mul(view, proj), {proj.m[2][2] / proj.m[2][3], proj.m[3][2], std::max(reach, 1.f), 0}}; auto cb = cbuffer(&c, sizeof c);
    const UINT stride = 16, off = 0; ID3D11RenderTargetView* rt = over_.rtv.Get(); ctx_->OMSetRenderTargets(1, &rt, nullptr); D3D11_VIEWPORT vp{0, 0, float(od.Width), float(od.Height), 0, 1}; ctx_->RSSetViewports(1, &vp); ctx_->RSSetState(rs_.Get()); ctx_->OMSetBlendState(overBlend_.Get(), nullptr, ~0u); ctx_->IASetInputLayout(overIl_.Get()); ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); ctx_->IASetVertexBuffers(0, 1, overVb_.GetAddressOf(), &stride, &off); ctx_->VSSetShader(overVs_.Get(), nullptr, 0); ctx_->PSSetShader(overPs_.Get(), nullptr, 0); ctx_->VSSetConstantBuffers(0, 1, cb.GetAddressOf()); ctx_->PSSetConstantBuffers(0, 1, cb.GetAddressOf()); ctx_->PSSetShaderResources(0, 1, g.depthSrv.GetAddressOf()); ctx_->Draw(overCount_, 0);
    ID3D11ShaderResourceView* none = nullptr; ctx_->PSSetShaderResources(0, 1, &none); ctx_->OMSetRenderTargets(0, nullptr, nullptr); ctx_->OMSetBlendState(nullptr, nullptr, ~0u); return over_.srv.Get();
}
}
