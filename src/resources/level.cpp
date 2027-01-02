#include "level.h"
#include <algorithm>
namespace gf {
void decodeSubMeshAt(SubMesh&, View def, View data, size_t base); SubMesh decodePart(View d, size_t b);
StaticMesh decodeStaticMesh(View d) {
    StaticMesh s; struct A { size_t o; uint32_t n; } a[12]; for (size_t k = 0; k < 12; ++k) { size_t o = 0x28 + 8 * k; a[k] = {o + d.at<uint32_t>(o), d.at<uint32_t>(o + 4)}; d.check(a[k].o, 0); if (a[k].n > 2000000) throw ParseError("static mesh count"); }
    auto slot = [&](int k, size_t i) { size_t o = a[k].o + 4 * i; return o + d.at<uint32_t>(o); }; d.check(a[0].o, 48ull * a[0].n);
    for (size_t i = 0; i < a[0].n; ++i) { M44 m; for (size_t r = 0; r < 4; ++r) for (size_t c = 0; c < 3; ++c) m.m[r][c] = d.at<float>(a[0].o + 48 * i + 12 * r + 4 * c); s.boxes.push_back(m); }
    for (size_t i = 0; i < a[3].n; ++i) { size_t b = slot(3, i); StaticCluster c; c.world = d.at<M44>(b); c.center = d.at<V3>(b + 0x40); c.radius = d.at<float>(b + 0x4C); c.attach = d.at<uint64_t>(b + 0x50); c.joint = d.at<int32_t>(b + 0x58); uint32_t n = d.at<uint32_t>(b + 0x6C); size_t q = b + 0x68 + d.at<uint32_t>(b + 0x68); if (n > 64) throw ParseError("static mesh detail levels"); for (uint32_t k = 0; k < n; ++k) { LodRange l{d.at<float>(q + 12ull * k), d.at<float>(q + 12ull * k + 4), d.at<uint16_t>(q + 12ull * k + 8), d.at<uint16_t>(q + 12ull * k + 10)}; if (l.begin > l.end || l.end > a[2].n) throw ParseError("static mesh detail range"); c.lods.push_back(l); }
        s.clusters.push_back(std::move(c)); }
    uint32_t n = a[2].n; if (a[4].n != n || a[5].n != n || a[7].n != n || a[9].n != n) throw ParseError("static mesh draw arrays differ"); d.check(a[5].o, 24ull * n);
    for (size_t i = 0; i < n; ++i) { StaticDraw r{d.at<uint16_t>(a[2].o + 2 * i), d.at<uint16_t>(a[4].o + 2 * i), d.at<uint16_t>(a[7].o + 2 * i), d.at<uint16_t>(a[9].o + 2 * i), d.at<uint32_t>(a[5].o + 24 * i)}; if (r.box >= a[0].n || r.cluster >= a[3].n || r.part >= a[6].n || r.object >= a[8].n) throw ParseError("static mesh draw index"); s.draws.push_back(r); }
    for (size_t i = 0; i < a[6].n; ++i) { s.mesh.parts.push_back(decodePart(d, slot(6, i))); s.mesh.parts.back().part = int(i); s.partOffsets.push_back(slot(6, i)); }
    for (size_t i = 0; i < a[8].n; ++i) { size_t b = slot(8, i); StaticObject o; o.id = d.at<uint64_t>(b); uint32_t c = d.at<uint32_t>(b + 0x2C); if (c > 64) throw ParseError("static mesh object path"); for (uint32_t k = 0; k < c; ++k) o.path.push_back(d.at<Guid>(b + 0x30 + 16ull * k)); s.objects.push_back(std::move(o)); }
    return s;
}
/// The data follows its header; an alignment pad (group 25) may stand between them. 0 = none.
static size_t staticDataEntry(const Wad& w, size_t e) { auto& E = w.entries(); size_t k = e + 1; while (k < E.size() && E[k].group == 25) ++k; return k < E.size() && E[k].name == E[e].name + "_data" ? k : 0; }
StaticMesh loadStaticMesh(const Game& g, const Wad& w, size_t e, bool verts) {
    auto& E = w.entries(); auto& h = E.at(e); size_t at = staticDataEntry(w, e); if (!at) throw ParseError("static mesh data missing: " + h.name); View d = w.data(at); StaticMesh s = decodeStaticMesh(d); s.entry = e; s.name = s.mesh.name = h.name.substr(0, h.name.size() - 5);
    for (size_t i = e + 2; i < E.size() && E[i].group == 1; ++i) if (E[i].name.rfind("MAT_", 0) == 0) s.materials.push_back(E[i].name);
    if (!verts) return s; int gpu = -1; std::string want = "MG_" + s.name + "_gpu"; for (size_t k = e; k-- > 0;) { if (E[k].type == 0x8198 && E[k].name == want) { gpu = int(k); break; } if (e - k > 400) break; }
    for (size_t i = 0; i < s.mesh.parts.size(); ++i) { auto& p = s.mesh.parts[i]; try { std::string pk; std::optional<View> v; if (p.streamHash) v = g.streamedMesh(p.streamHash, &pk); if (!v && gpu < 0) throw ParseError("vertex data not found"); p.dataSource = v ? pk + ".lodpack" : w.name() + ".wad"; decodeSubMeshAt(p, d, v ? *v : w.data(size_t(gpu)), s.partOffsets[i]); } catch (const std::exception& x) { p.error = x.what(); p.pos.clear(); p.indices.clear(); } }
    return s;
}
std::vector<int> LevelScene::chain(const StaticObject& o) const {
    std::vector<int> r; for (auto& g : o.path) { auto [a, b] = byKey.equal_range(g); int best = -1; for (auto it = a; it != b; ++it) { int n = it->second; if (r.empty()) { best = n; break; } int u = nodes[size_t(n)].parent; while (u >= 0 && u != r.back()) u = nodes[size_t(u)].parent; if (u >= 0) { best = n; break; } } if (best >= 0) r.push_back(best); } return r;
}
PlantWind decodePlantWind(View d) {
    if (d.n < 0x58) throw ParseError("plant wind record too short"); PlantWind p; auto f = [&](size_t o) { const float v = d.at<float>(o); if (!std::isfinite(v)) throw ParseError("plant wind value"); return v; };
    p.highSpeed = f(0x24); p.lowSpeedDensity = f(0x1C); p.highSpeedDensity = f(0x20); p.weightScale = f(0x28); p.bend = f(0x2C); p.rotation = d.at<uint32_t>(0x30); p.stretch = f(0x34); p.windAtPivot = f(0x38); p.spring = f(0x3C); p.damping = f(0x40); p.tree = d.at<uint32_t>(0x44); p.treeBend = f(0x48); p.treeWeight = f(0x4C); p.treeHeight = f(0x50); p.treeLag = f(0x54); return p;
}
size_t LevelScene::windOf(int n, bool* several) const { if (several) *several = false; for (; n >= 0; n = nodes[size_t(n)].parent) if (auto it = winds.find(nodes[size_t(n)].prototype); it != winds.end()) { if (several) *several = it->second.size() > 1; return it->second.front(); } return 0; }
LevelScene loadLevelScene(const Wad& w) {
    LevelScene s; s.wad = w.name(); auto& E = w.entries(); const Guid zero{}; std::vector<size_t> insts; std::unordered_map<Guid, std::vector<size_t>, GuidHash> byParent; std::unordered_map<Guid, size_t, GuidHash> models, lights, bodies, winds;
    auto kind = [&](size_t i) { return w.data(i).at<uint16_t>(2); };
    for (size_t i = 0; i < E.size(); ++i) { auto& e = E[i]; if (e.group != 1 || !e.size) continue; if (e.is(ResType::Object)) { int k = kind(i); if (k == 1) s.protoByGuid.emplace(e.guid, i); else if (k == 2) { byParent[w.data(i).at<Guid>(0x54)].push_back(i); insts.push_back(i); } } else if (e.is(ResType::Model)) models.emplace(e.guid, i); else if (e.type == 0x35) lights.emplace(e.guid, i); else if (e.type == 0x23) bodies.emplace(e.guid, i); else if (e.type == 7 && e.size >= 0x58 && e.name.rfind("WLP_", 0) == 0) winds.emplace(e.guid, i); else if (e.is(ResType::Shader) && e.name.size() > 5 && e.name.compare(e.name.size() - 5, 5, "_smsh") == 0) s.meshes.push_back(i); }
    std::unordered_map<size_t, Skeleton> rigs; auto rig = [&](size_t p) -> const Skeleton& { auto [it, fresh] = rigs.try_emplace(p); if (fresh) try { it->second = decodeSkeleton(w.data(p), E[p].name); } catch (const ParseError&) {} return it->second; };
    struct Todo { size_t inst; int parent, depth; }; std::vector<Todo> todo; if (auto it = byParent.find(zero); it != byParent.end()) for (auto i : it->second) if (E[i].name.size() < 5 || E[i].name.compare(E[i].name.size() - 5, 5, "_smsh")) todo.push_back({i, -1, 0});
    while (!todo.empty()) { auto t = std::move(todo.back()); todo.pop_back(); if (s.nodes.size() > 500000) throw ParseError("level scene too large"); View d = w.data(t.inst); LevelNode n; n.name = E[t.inst].name; n.parent = t.parent; n.instance = t.inst; n.joint = d.at<int16_t>(0xA2); M44 l; for (size_t r = 0; r < 4; ++r) for (size_t c = 0; c < 3; ++c) l.m[r][c] = d.at<float>(0x68 + 12 * r + 4 * c);
        if (t.parent >= 0) { auto& p = s.nodes[size_t(t.parent)]; auto& sk = rig(p.prototype); if (n.joint >= 0 && size_t(n.joint) < sk.bones.size()) l = mul(l, sk.bones[size_t(n.joint)].world); l = mul(l, p.world); } n.world = l;
        auto it = s.protoByGuid.find(d.at<Guid>(0x0C)); if (it == s.protoByGuid.end()) { ++s.unresolved; continue; } n.prototype = it->second; n.proto = E[it->second].name; Guid g = E[t.inst].guid; g[12] = uint8_t(g[12] - 1); /* the resource format counts instance IDs one lower */ int id = int(s.nodes.size()); s.byKey.emplace(g, id); s.rigSize[n.prototype] = int(rig(n.prototype).bones.size()); s.nodes.push_back(n);
        if (!s.winds.count(n.prototype)) for (auto k : w.children(n.prototype)) if (auto q = winds.find(E[k].guid); q != winds.end()) s.winds[n.prototype].push_back(q->second);
        for (auto k : w.children(n.prototype)) { if (auto m = models.find(E[k].guid); m != models.end()) s.models.push_back({E[m->second].name.substr(E[m->second].name.rfind("MDL_", 0) == 0 ? 4 : 0), id}); else if (auto q = lights.find(E[k].guid); q != lights.end()) s.lights.push_back({id, q->second}); else if (auto b = bodies.find(E[k].guid); b != bodies.end()) { View f = w.data(b->second); const size_t j = f.n > 0x12 ? f.at<uint16_t>(0x10) : 0; auto& sk = rig(n.prototype); s.bodies.push_back({id, b->second, j < sk.bones.size() ? mul(sk.bones[j].world, n.world) : n.world}); } }
        bool loop = false; for (int q = t.parent; q >= 0 && !loop; q = s.nodes[size_t(q)].parent) loop = s.nodes[size_t(q)].prototype == n.prototype; // an object that contains itself is placed once
        if (!loop && t.depth < 48) if (auto c = byParent.find(E[n.prototype].guid); c != byParent.end()) for (auto i : c->second) todo.push_back({i, id, t.depth + 1}); }
    return s;
}
LevelGeometry loadLevel(const Game& g, const std::string& wad, bool verts, const std::function<void(const std::string&)>& progress) {
    auto w = g.wad(wad); LevelGeometry L; L.scene = loadLevelScene(*w); auto& E = w->entries(); size_t done = 0;
    for (auto e : L.scene.meshes) { if (progress && done++ % 16 == 0) progress("Static geometry " + std::to_string(done) + " of " + std::to_string(L.scene.meshes.size())); if (!staticDataEntry(*w, e)) { ++L.empty; continue; } try { L.meshes.push_back(loadStaticMesh(g, *w, e, verts)); } catch (const std::exception& x) { L.errors.push_back(E[e].name + ": " + x.what()); } }
    // The owner of an attach ID: the object with that very ID, otherwise the deepest node shared by everything attached to it that has the joint.
    std::map<uint64_t, std::vector<int>> common; std::map<uint64_t, int> joint; for (auto& m : L.meshes) { std::vector<std::vector<int>> ch(m.objects.size()); for (size_t i = 0; i < ch.size(); ++i) ch[i] = L.scene.chain(m.objects[i]); for (auto& d : m.draws) { auto& c = m.clusters[d.cluster]; if (!c.attach) continue; auto& p = ch[d.object]; auto [it, fresh] = common.try_emplace(c.attach, p); if (!fresh) { size_t k = 0; while (k < p.size() && k < it->second.size() && p[k] == it->second[k]) ++k; it->second.resize(k); } joint[c.attach] = std::max(joint[c.attach], c.joint); } }
    // The path often stops at a wrapper; the object with the joints is then its nearest descendant with a large enough rig.
    auto& N = L.scene.nodes; std::vector<std::vector<int>> kids(N.size()); for (size_t i = 0; i < N.size(); ++i) if (N[i].parent >= 0) kids[size_t(N[i].parent)].push_back(int(i));
    for (auto& [a, p] : common) { int own = -1; bool unsure = false; for (size_t k = p.size(); k-- > 0 && own < 0;) { std::vector<int> level{p[k]}; for (int depth = 0; depth < 4 && own < 0 && !level.empty(); ++depth) { std::vector<int> next; int hits = 0; for (int n : level) { if (L.scene.rigSize[N[size_t(n)].prototype] > joint[a]) { ++hits; if (own < 0 || L.scene.rigSize[N[size_t(n)].prototype] < L.scene.rigSize[N[size_t(own)].prototype]) own = n; } next.insert(next.end(), kids[size_t(n)].begin(), kids[size_t(n)].end()); } unsure = hits > 1; level = std::move(next); } } L.owners[a] = own; if (unsure) ++L.unsure; }
    // Attached placements are relative to their joint. Debris that a clip moves away from its authored spot is stored in the world already.
    std::map<size_t, Skeleton> rigs; for (auto& m : L.meshes) for (auto& c : m.clusters) { if (!c.attach) continue; auto o = L.owners.find(c.attach); if (o == L.owners.end() || o->second < 0) { ++L.unplaced; continue; } auto& node = N[size_t(o->second)]; auto [it, fresh] = rigs.try_emplace(node.prototype); if (fresh) it->second = decodeSkeleton(w->data(node.prototype), node.proto);
        M44 j = c.joint >= 0 && size_t(c.joint) < it->second.bones.size() ? it->second.bones[size_t(c.joint)].world : M44{}; if (len(c.center) > 60 && len(V3{j.m[3][0], j.m[3][1], j.m[3][2]}) > 60) j = {}; j = mul(j, node.world); c.world = mul(c.world, j); c.center = xformPoint(j, c.center); float k = 0; for (int r = 0; r < 3; ++r) k = std::max(k, len(V3{j.m[r][0], j.m[r][1], j.m[r][2]})); c.radius *= k; }
    return L;
}
}
