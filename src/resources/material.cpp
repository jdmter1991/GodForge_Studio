#include <algorithm>
#include "resources.h"
#include <d3dcompiler.h>
#include <d3d11shader.h>
#include <wrl/client.h>
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "dxguid.lib")
using Microsoft::WRL::ComPtr;
namespace gf {
Material decodeMaterial(const Wad& w, size_t i) {
    auto& e = w.entries().at(i); View d = w.data(e); Material m; m.name = e.name; m.guid = e.guid; m.wad = w.name(); m.entry = i; m.raw = d.copy(); m.flags = d.at<uint32_t>(0x28); m.id = d.at<uint64_t>(0x20);
    uint32_t po = d.at<uint32_t>(0xC0), pn = d.at<uint32_t>(0xC4), to = d.at<uint32_t>(0xC8), tn = d.at<uint32_t>(0xCC), co = d.at<uint32_t>(0xE0), cs = d.at<uint32_t>(0xE4);
    for (uint32_t k = 0; k < pn; ++k) { size_t o = po + 24ull * k; m.params.push_back({d.at<uint64_t>(o), d.at<uint64_t>(o + 8), d.at<uint8_t>(o + 16), d.at<uint8_t>(o + 17), d.at<uint16_t>(o + 18), d.at<float>(o + 20)}); }
    for (uint32_t k = 0; k < tn; ++k) { size_t o = to + 12ull * k; uint16_t s = d.at<uint16_t>(o); m.textures.push_back({uint16_t(s >> 3), d.at<uint8_t>(o + 2), d.at<uint32_t>(o + 4), d.at<float>(o + 8), uint8_t(s & 7)}); }
    for (size_t k = 0; k < 8; ++k) m.maps[k] = d.at<Guid>(0x30 + 16 * k); m.target = d.at<Guid>(0xB0);
    if (cs) m.constants = d.sub(co, cs).copy();
    for (auto k : w.children(i)) { auto& c = w.entries()[k]; if (!memcmp(c.guid.data(), "TXET\0ERU", 8)) m.textureNames.push_back(c.name); else if (c.name.rfind("MAT_", 0) == 0) m.subMaterials.push_back(c.name);
        else if (c.name.find("_vs_") != c.name.npos || c.name.find("_ps_") != c.name.npos || c.name.find("_cs_") != c.name.npos) m.shaders.push_back({c.name, c.guid, w.findGuid(c.guid, ResType::Shader), w.name()}); }
    uint32_t vo = d.at<uint32_t>(0xD8), vn = d.at<uint32_t>(0xDC); for (uint32_t k = 0; k < vn; ++k) { size_t o = vo + 16ull * k; uint16_t sub = d.at<uint16_t>(o + 8); MaterialVariant v; v.name = d.at<uint64_t>(o); for (int c = 0; c < 6; ++c) if (char x = char(d.at<uint8_t>(o + 10 + c))) v.tag += x; else break; if (sub < m.subMaterials.size()) v.material = m.subMaterials[sub]; m.variants.push_back(std::move(v)); }
    return m;
}
LiveMap decodeLiveMap(View d, std::string name) {
    if (d.at<uint16_t>(0) != 10 || d.at<uint16_t>(2) != 3) throw ParseError("not a live map"); LiveMap m; m.name = std::move(name);
    for (size_t k = 0; k < 4; ++k) { m.clear[k] = d.at<float>(k < 3 ? 0x90 + 4 * k : 0xA0); if (!std::isfinite(m.clear[k])) throw ParseError("live map color"); } m.w = d.at<uint16_t>(0x184); m.h = d.at<uint16_t>(0x186); m.area = {d.at<float>(0x188), d.at<float>(0x18C), d.at<float>(0x190)};
    if (!m.w || !m.h || m.w > 8192 || m.h > 8192 || !(m.area.x > 0 && m.area.x < 1e5f) || !(m.area.z > 0 && m.area.z < 1e5f)) throw ParseError("live map size");
    std::string hex; for (size_t k = 0; k < 36; ++k) { const char c = char(d.at<uint8_t>(0x1A0 + k)); if (c == '-') continue; if (!std::isxdigit(static_cast<unsigned char>(c))) throw ParseError("live map id"); hex += c; } if (hex.size() != 32) throw ParseError("live map id");
    for (size_t k = 0; k < 4; ++k) { const uint32_t v = uint32_t(std::stoul(hex.substr(8 * k, 8), nullptr, 16)); memcpy(m.id.data() + 4 * k, &v, 4); } return m;
}
std::vector<LiveMap> liveMaps(const Wad& w) { std::vector<LiveMap> o; for (auto& e : w.entries()) if (e.type == 1 && e.size >= 0x1C4 && e.name.rfind("MTL_", 0) == 0) try { o.push_back(decodeLiveMap(w.data(e), e.name.substr(4))); } catch (const ParseError&) {} return o; }
View shaderBytecode(View r) { for (size_t o = 0; o + 28 <= r.n && o <= 64; o += 4) if (!memcmp(r.p + o, "DXBC", 4)) return r.sub(o, r.at<uint32_t>(o + 24)); throw ParseError("no DXBC container"); }
ShaderInfo reflectShader(View b) {
    ComPtr<ID3D11ShaderReflection> r; if (FAILED(D3DReflect(b.p, b.n, IID_PPV_ARGS(&r)))) throw ParseError("D3DReflect failed"); ShaderInfo s; D3D11_SHADER_DESC d; r->GetDesc(&d); static const char* st[] = {"ps", "vs", "gs", "hs", "ds", "cs"}; UINT v = D3D11_SHVER_GET_TYPE(d.Version); s.stage = v < 6 ? st[v] : "?"; s.instructions = d.InstructionCount;
    for (UINT i = 0; i < d.BoundResources; ++i) { D3D11_SHADER_INPUT_BIND_DESC x; r->GetResourceBindingDesc(i, &x); s.bindings.push_back({x.Name, uint32_t(x.Type), x.BindPoint, x.BindCount, uint32_t(x.Dimension)}); }
    auto sig = [](const D3D11_SIGNATURE_PARAMETER_DESC& p) { return ShaderSig{p.SemanticName, p.SemanticIndex, p.Register, uint32_t(p.SystemValueType), uint32_t(p.ComponentType), p.Mask, p.ReadWriteMask}; };
    for (UINT i = 0; i < d.InputParameters; ++i) { D3D11_SIGNATURE_PARAMETER_DESC p; r->GetInputParameterDesc(i, &p); s.inputs.push_back(sig(p)); } for (UINT i = 0; i < d.OutputParameters; ++i) { D3D11_SIGNATURE_PARAMETER_DESC p; r->GetOutputParameterDesc(i, &p); s.outputs.push_back(sig(p)); }
    for (UINT i = 0; i < d.ConstantBuffers; ++i) { auto* cb = r->GetConstantBufferByIndex(i); D3D11_SHADER_BUFFER_DESC bd; if (FAILED(cb->GetDesc(&bd)) || bd.Type != D3D_CT_CBUFFER) continue; auto& L = s.cbuffers[bd.Name];
        for (UINT k = 0; k < bd.Variables; ++k) { auto* va = cb->GetVariableByIndex(k); D3D11_SHADER_VARIABLE_DESC vd; va->GetDesc(&vd); if (vd.StartTexture != ~0u && vd.TextureSize) s.cbTextureBase[bd.Name] = vd.StartTexture; auto* ty = va->GetType(); D3D11_SHADER_TYPE_DESC td; ty->GetDesc(&td);
            if (td.Class == D3D_SVC_STRUCT) for (UINT m = 0; m < td.Members; ++m) { auto* mt = ty->GetMemberTypeByIndex(m); D3D11_SHADER_TYPE_DESC md; mt->GetDesc(&md); static const char* bt[] = {"void", "bool", "int", "float"}; uint32_t off = vd.StartOffset + md.Offset; L.push_back({ty->GetMemberTypeName(m), md.Type < 4 ? bt[md.Type] : md.Type == D3D_SVT_UINT ? "uint" : "other", off, md.Rows * md.Columns * 4, md.Rows, md.Columns, md.Elements}); }
            else L.push_back({vd.Name, "raw", vd.StartOffset, vd.Size, td.Rows, td.Columns, td.Elements}); } }
    return s;
}
bool shaderReads(View b, const ShaderInfo& info, std::string_view name) {
    uint32_t slot = ~0u, at = 0; for (auto& [cb, vars] : info.cbuffers) for (auto& v : vars) if (v.name == name) for (auto& q : info.bindings) if (q.kind == D3D_SIT_CBUFFER && q.name == cb) { slot = q.slot; at = v.offset; } if (slot == ~0u) return false; const uint32_t reg = at / 16, comp = at / 4 % 4;
    const uint32_t chunks = b.at<uint32_t>(28); for (uint32_t i = 0; i < chunks; ++i) { const size_t o = b.at<uint32_t>(32 + 4 * size_t(i)); const uint32_t tag = b.at<uint32_t>(o); if (tag != 0x58454853 && tag != 0x52444853) continue; View c = b.sub(o + 8, b.at<uint32_t>(o + 4)); const size_t n = c.n / 4; auto T = [&](size_t k) { return c.at<uint32_t>(4 * k); };
        for (size_t k = 2; k + 2 < n; ++k) { const uint32_t t = T(k); if ((t >> 12 & 0xFF) != 8 || (t >> 20 & 3) != 2 || (t >> 22 & 0x1FF & 0x3F) != 0) continue; const size_t x = k + 1 + (t >> 31); /* negated or absolute values carry one more word */ if (x + 1 >= n || T(x) != slot || T(x + 1) != reg) continue; const uint32_t mode = t >> 2 & 3; if (mode == 2 ? (t >> 4 & 3) == comp : mode == 1 && ((t >> 4 & 3) == comp || (t >> 6 & 3) == comp || (t >> 8 & 3) == comp || (t >> 10 & 3) == comp)) return true; } }
    return false;
}
std::string disassembleShader(View b) { ComPtr<ID3DBlob> o; if (FAILED(D3DDisassemble(b.p, b.n, 0, nullptr, &o))) throw ParseError("D3DDisassemble failed"); return {static_cast<const char*>(o->GetBufferPointer()), o->GetBufferSize() ? o->GetBufferSize() - 1 : 0}; }
// The compiler only reports StartTexture on constant buffers it kept. Order of evidence: materialData; viewData (its three textures precede the
// material's); otherwise the engine's three table layouts, which start the material at register 11, 27 or 41 (verified on every shader that reports one).
uint32_t materialTextureBase(const ShaderInfo& s) {
    for (auto& b : s.bindings) if (b.name == "resourceTables__passData.systemData") return 58; // particles
    if (auto it = s.cbTextureBase.find("ConstBuf__materialData"); it != s.cbTextureBase.end()) return it->second;
    if (auto it = s.cbTextureBase.find("ConstBuf__viewData"); it != s.cbTextureBase.end()) return it->second + 3;
    if (s.outputs.size() >= 3) return 11; // solid surfaces and decals: every shader that states its base says 11
    uint32_t lowest = ~0u; for (auto& b : s.bindings) if (b.kind == D3D_SIT_TEXTURE && b.name.rfind("resourceTables__materialData.", 0) == 0) lowest = std::min(lowest, b.slot);
    if (lowest == ~0u) return ~0u; for (uint32_t base : {41u, 27u, 11u}) if (lowest >= base) return base; return ~0u;
}
std::map<uint32_t, std::string> materialSlotNames(const ShaderInfo& s) { std::map<uint32_t, std::string> r; uint32_t base = materialTextureBase(s); static const std::string pre = "resourceTables__materialData."; for (auto& b : s.bindings) if (b.kind == D3D_SIT_TEXTURE && b.name.rfind(pre, 0) == 0 && b.slot >= base) r[b.slot - base] = b.name.substr(pre.size()); return r; }
}
