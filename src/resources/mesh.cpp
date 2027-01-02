#include "rig.h"
#include "shapes.h"
#include <algorithm>
namespace gf {
static uint32_t typeSize(uint8_t t) { switch (t) { case 0: return 4; case 1: case 4: case 6: case 7: return 2; case 2: case 3: return 4; case 8: case 10: return 1; default: throw ParseError("unknown vertex data type " + std::to_string(t)); } }
static float half(uint16_t h) { uint32_t s = uint32_t(h & 0x8000) << 16, e = h >> 10 & 31, m = h & 1023, r; if (e == 31) r = s | 0x7F800000 | m << 13; else if (e) r = s | (e + 112) << 23 | m << 13; else { float f = float(m) / 16777216.f; return s ? -f : f; } float f; memcpy(&f, &r, 4); return f; }
/// Part record shared by character meshes and static level meshes.
SubMesh decodePart(View d, size_t b) {
    SubMesh s; for (int i = 0; i < 4; ++i) s.partDistances[i] = d.at<float>(b + 4 * i);
    V3 ext = d.at<V3>(b + 0x10), org = d.at<V3>(b + 0x1C); s.quantScale = ext * 2; s.quantBias = org - ext; s.material = d.at<uint32_t>(b + 0x28); s.streamHash = d.at<uint64_t>(b + 0x5C); s.draw = d.at<uint16_t>(b + 0x64);
    size_t ao = b + d.at<uint32_t>(b + 0x54); uint8_t ac = d.at<uint8_t>(ao - 5); for (uint8_t i = 0; i < ac; ++i) { View a = d.sub(ao + 8ull * i, 8); s.attributes.push_back({a.p[0], a.p[1], a.p[2], a.p[3], a.p[4]}); }
    return s;
}
Mesh decodeMeshDefinition(View d) {
    Mesh m; uint32_t n = d.at<uint16_t>(0x38); m.groupCount = n;
    for (uint32_t g = 0; g < n; ++g) {
        size_t go = d.at<uint32_t>(0x4C + 4ull * g); uint16_t bone = d.at<uint16_t>(go); uint8_t lods = d.at<uint8_t>(go + 2);
        for (uint32_t l = 0; l < lods; ++l) {
            size_t lo = go + d.at<uint32_t>(go + 0x3C + 4ull * l); uint32_t pc = d.at<uint32_t>(lo); if (pc > 65536) throw ParseError("implausible part count"); size_t po = lo + 12;
            for (uint32_t c = 0; c < pc; ++c) {
                size_t b = po + 4ull * c + d.at<uint32_t>(po + 4ull * c); SubMesh s = decodePart(d, b); s.group = int(g); s.lod = int(l); s.part = int(c); s.bone = bone;
                m.parts.push_back(std::move(s)); // vertex/index offsets are re-read in decodeSubMeshVertices
            }
        }
    }
    return m;
}
static size_t partBase(View d, const SubMesh& s) { size_t go = d.at<uint32_t>(0x4C + 4ull * s.group), po = go + d.at<uint32_t>(go + 0x3C + 4ull * s.lod) + 12 + 4ull * s.part; return po + d.at<uint32_t>(po); }
void decodeSubMeshAt(SubMesh& s, View d, View data, size_t b);
void decodeSubMeshVertices(SubMesh& s, View d, View data) { decodeSubMeshAt(s, d, data, partBase(d, s)); }
void decodeSubMeshAt(SubMesh& s, View d, View data, size_t b) {
    uint32_t io = d.at<uint32_t>(b + 0x30), vo = d.at<uint32_t>(b + 0x38), vc = d.at<uint32_t>(b + 0x40), ic = d.at<uint32_t>(b + 0x44); (void)vo; size_t ao = b + d.at<uint32_t>(b + 0x54), bo = b + d.at<uint32_t>(b + 0x58); uint8_t bc = d.at<uint8_t>(ao - 8);
    if (vc > 4000000 || ic > 30000000) throw ParseError("implausible vertex/index count");
    std::vector<uint32_t> off(bc), stride(bc, 0); for (uint8_t i = 0; i < bc; ++i) off[i] = d.at<uint32_t>(bo + 4ull * i);
    for (auto& a : s.attributes) if (a.buffer < bc) stride[a.buffer] = std::max<uint32_t>(stride[a.buffer], a.offset + a.count * typeSize(a.type)); for (auto& x : stride) x = (x + 3) & ~3u;
    bool seen[32] = {};
    for (auto& a : s.attributes) {
        if (a.buffer >= bc || a.semantic >= 32) continue; if (a.buffer == 15 || seen[a.semantic]) continue; seen[a.semantic] = true; uint32_t st = stride[a.buffer]; View vb = data.sub(off[a.buffer], size_t(st) * vc); uint32_t ts = typeSize(a.type); int comps = a.type == 3 || a.type == 2 ? (a.type == 3 ? 4 : a.count) : a.count; std::vector<V4> out(vc);
        for (uint32_t v = 0; v < vc; ++v) { size_t o = size_t(st) * v + a.offset; float f[4] = {0, 0, 0, a.semantic == 0 ? 1.f : 0.f};
            for (int k = 0; k < std::min(comps, 4); ++k) switch (a.type) {
                case 0: f[k] = vb.at<float>(o + 4 * k); break; case 1: f[k] = half(vb.at<uint16_t>(o + ts * k)); break; case 2: f[k] = float(vb.at<uint32_t>(o + 4 * k)); break;
                case 3: { uint32_t q = vb.at<uint32_t>(o); f[k] = k < 3 ? float(q >> (10 * k) & 1023) / 1023.f : float(q >> 30) / 3.f; } break;
                case 4: f[k] = float(vb.at<uint16_t>(o + ts * k)); break; case 6: f[k] = float(vb.at<uint16_t>(o + ts * k)) / 65535.f; break; case 7: f[k] = std::max(-1.f, float(vb.at<int16_t>(o + ts * k)) / 32767.f); break; case 10: f[k] = float(vb.at<uint8_t>(o + k)) / 255.f; break; case 8: f[k] = a.semantic == 9 ? float(vb.at<uint8_t>(o + k)) : float(vb.at<uint8_t>(o + k)) / 255.f; break; }
            out[v] = {f[0], f[1], f[2], f[3]}; }
        switch (a.semantic) {
        case 0: s.pos.resize(vc); for (uint32_t v = 0; v < vc; ++v) s.pos[v] = a.type == 0 ? V3{out[v].x, out[v].y, out[v].z} : V3{out[v].x * s.quantScale.x + s.quantBias.x, out[v].y * s.quantScale.y + s.quantBias.y, out[v].z * s.quantScale.z + s.quantBias.z}; break;
        case 1: s.nrm.resize(vc); for (uint32_t v = 0; v < vc; ++v) s.nrm[v] = norm({out[v].x * 2 - 1, out[v].y * 2 - 1, out[v].z * 2 - 1}); break;
        case 2: s.tan.resize(vc); for (uint32_t v = 0; v < vc; ++v) { V3 t = norm({out[v].x * 2 - 1, out[v].y * 2 - 1, out[v].z * 2 - 1}); s.tan[v] = {t.x, t.y, t.z, out[v].w * 2 - 1 < 0 ? -1.f : 1.f}; } break;
        case 3: case 4: case 5: { auto& u = s.uv[a.semantic - 3]; u.resize(vc); for (uint32_t v = 0; v < vc; ++v) u[v] = {out[v].x, out[v].y}; } break;
        case 9: s.joints.resize(vc); for (uint32_t v = 0; v < vc; ++v) s.joints[v] = {uint16_t(out[v].x), uint16_t(out[v].y), uint16_t(out[v].z), uint16_t(out[v].w)}; break;
        case 10: s.weights.resize(vc); for (uint32_t v = 0; v < vc; ++v) s.weights[v] = {out[v].x, out[v].y, out[v].z, 1 - (out[v].x + out[v].y + out[v].z)}; break; // original VS: w3 = 1 - (w0+w1+w2)
        case 7: if (a.type == 10) s.tint = std::move(out); break; // vertex color, COLOR0 of the original vertex shaders
        case 15: if (a.type == 2) { s.secondFrame.resize(vc); for (uint32_t v = 0; v < vc; ++v) s.secondFrame[v] = uint8_t(out[v].x); } break; // the original vertex shader unpacks the low byte
        case 11: s.color = std::move(out); break; // painted layer blend; the original vertex shader passes it on as TEXCOORD5
        case 13: if (!seen[14] && a.count == 1) { s.leaf.resize(vc); for (uint32_t v = 0; v < vc; ++v) s.leaf[v] = {0, 0, 0, out[v].x}; } break; // TEXCOORD6 of the original vertex shaders that bend trunks: only how far, no point to turn about
        case 14: s.leaf = std::move(out); break; // TEXCOORD7 of the original vertex shaders that bend plants
        default: break; } // other semantics stay described in `attributes`; raw bytes remain in the source resource
    }
    if (!s.joints.empty() && s.weights.empty()) s.weights.assign(vc, {1, 0, 0, 0});
    View ib = data.sub(io, size_t(ic) * 2); s.indices.resize(ic); for (uint32_t i = 0; i < ic; ++i) { uint16_t x = ib.at<uint16_t>(2ull * i); if (x >= vc) throw ParseError("index out of range"); s.indices[i] = x; }
}
Mesh loadMesh(const Game& g, const Wad& w, size_t mg, bool verts) {
    auto& e = w.entries().at(mg); View d = w.data(e); Mesh m = decodeMeshDefinition(d); m.name = e.name; if (!verts) return m; int gpu = -1; auto& E = w.entries();
    for (int k = int(mg) - 1; k >= 0 && k >= int(mg) - 8; --k) if (E[k].type == 0x8198 && E[k].name == e.name + "_gpu") { gpu = k; break; }
    if (gpu < 0) for (size_t k = 0; k < E.size(); ++k) if (E[k].type == 0x8198 && E[k].name == e.name + "_gpu") { gpu = int(k); break; }
    for (auto& s : m.parts) try { if (s.streamHash) { std::string pk; if (auto v = g.streamedMesh(s.streamHash, &pk)) { s.dataSource = pk + ".lodpack"; decodeSubMeshVertices(s, d, *v); continue; } } if (gpu < 0) throw ParseError("vertex data not found"); s.dataSource = w.name() + ".wad"; decodeSubMeshVertices(s, d, w.data(size_t(gpu))); } catch (const std::exception& x) { s.error = x.what(); s.pos.clear(); s.indices.clear(); }
    if (const uint32_t at = d.at<uint32_t>(0x40); at && gpu >= 0) try { m.shapes = std::make_shared<ShapeSet>(decodeShapes(d.sub(at, d.n - at), w.data(size_t(gpu)))); } catch (const std::exception& x) { m.shapeError = x.what(); }
    return m;
}
int Skeleton::find(std::string_view n) const { for (size_t i = 0; i < bones.size(); ++i) if (bones[i].name == n) return int(i); return -1; }
void Skeleton::updateWorld() { for (auto& b : bones) b.world = b.parent < 0 ? b.local : mul(b.local, bones[b.parent].world); }
Skeleton decodeSkeleton(View d, std::string name) {
    Skeleton s; s.name = std::move(name); uint32_t n = d.at<uint16_t>(0x0C); if (!n) return s; size_t names = d.at<uint32_t>(0x18), mats = d.at<uint32_t>(0x1C); if (names < n * 0x38ull) throw ParseError("skeleton name table"); names -= n * 0x38ull;
    uint32_t c = d.at<uint32_t>(mats), ci = d.at<uint32_t>(mats + 4), ib = d.at<uint32_t>(mats + 8); if (c != n) throw ParseError("skeleton matrix count mismatch"); s.sourcePath = d.str(0x28 + 8ull * n, 256); s.bones.resize(n);
    for (uint32_t i = 0; i < n; ++i) { auto& b = s.bones[i]; size_t r = 0x28 + 8ull * i; b.flags = d.at<uint16_t>(r); b.firstChild = d.at<uint16_t>(r + 2); b.nextSibling = d.at<uint16_t>(r + 4); b.parent = d.at<int16_t>(r + 6); if (b.parent >= int(i)) throw ParseError("skeleton parent order"); b.name = d.str(names + 0x38ull * i, 0x38); b.local = d.at<M44>(mats + 0x50 + 64ull * i); b.local.m[0][3] = b.local.m[1][3] = b.local.m[2][3] = 0; b.local.m[3][3] = 1; if (ci == n) { b.invBind = d.at<M44>(mats + ib + 64ull * i); b.hasInvBind = true; } }
    if (const uint32_t m = d.at<uint16_t>(0x12)) { const size_t t = d.at<uint32_t>(0x24); for (uint32_t i = 0; i < m; ++i) s.values.push_back({d.str(t + 60ull * i, 56), d.at<uint32_t>(t + 60ull * i + 56)}); }
    s.updateWorld(); if (ci != n) for (auto& b : s.bones) b.invBind = M44{}; /* rigid-only rigs: parts are authored in joint space */ return s;
}
std::vector<ModelDef> listModels(const Wad& w) {
    std::vector<ModelDef> r; auto& E = w.entries(); std::map<std::string, int> seen;
    for (size_t i = 0; i < E.size(); ++i) if (E[i].is(ResType::Model) && E[i].size) { ModelDef m; m.wad = w.name(); m.mdl = int(i); m.name = E[i].name.substr(E[i].name.rfind("MDL_", 0) == 0 ? 4 : 0);
        for (auto k : w.children(i)) { auto& c = E[k]; if (c.name.rfind("MAT_", 0) == 0) m.materials.push_back(c.name); else if (c.name.rfind("MG_", 0) == 0) { m.mg = w.findGuid(c.guid, ResType::Mesh); if (m.mg < 0) m.mg = w.find(c.name, ResType::Mesh); } }
        m.go = w.find("goProto" + m.name, ResType::Object); if (m.go < 0) for (size_t k = i + 1; k < E.size() && k < i + 6000; ++k) if (E[k].is(ResType::Object) && lower(E[k].name) == "goproto" + lower(m.name)) { m.go = int(k); break; }
        if (m.go < 0) for (size_t k = 0; k < E.size(); ++k) if (E[k].is(ResType::Object) && lower(E[k].name) == "goproto" + lower(m.name)) { m.go = int(k); break; }
        if (seen[m.name]++ == 0) r.push_back(std::move(m)); }
    return r;
}
Model loadModel(const Game& g, const std::string& wn, const std::string& n) {
    auto w = g.wad(wn); for (auto& d : listModels(*w)) if (lower(d.name) == lower(n)) { Model m; m.def = d; if (d.mg < 0) throw std::runtime_error("model has no mesh group: " + n); m.mesh = loadMesh(g, *w, size_t(d.mg)); if (d.go >= 0) { m.skeleton = decodeSkeleton(w->data(size_t(d.go)), d.name); m.rig = loadRig(*w, size_t(d.go), m.skeleton); if (m.rig && m.mesh.shapes) { auto s = std::make_shared<ShapeSet>(*m.mesh.shapes); s->connect(*m.rig); m.mesh.shapes = std::move(s); } } return m; }
    throw std::runtime_error("model '" + n + "' not found in " + wn);
}
}
