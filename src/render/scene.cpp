#include "render/scene.h"
#include <algorithm>
#include <atomic>
#include <thread>
namespace gf {
const std::vector<CharacterDef>& characterPresets() {
    static const std::vector<CharacterDef> p{
        {"kratos", "Kratos", "r_heroa00", "heroa00", {{"axe", "Leviathan Axe", "r_heroa00", "axe00", {"JOMeleeWeapon1"}, true}, {"blades", "Blades of Chaos", "r_heroa00", "explosive00", {"JORightBladeWeapon1", "JOLeftBladeWeapon1"}, true}, {"shield", "Guardian Shield", "r_heroa00", "kratosshield00", {"JOshieldWeapon1"}, true}, {"mimir", "Mimir", "r_heroa00", "mimirhead00", {"JOMimirWeapon1"}, false}}, ""},
        {"atreus", "Atreus", "r_son00", "son00", {{"bow", "Talon Bow", "r_son00", "bow00", {"JOBowWeapon1"}, true}, {"quiver", "Quiver", "r_son00", "quiver00", {"JOQuiverWeapon1"}, true}, {"knife", "Knife", "r_son00", "knife00", {"JOKnifeWeapon1"}, true}}, ""},
        {"thor", "Thor", "for200_house", "thor00_luachar", {}, ""},
        {"zeus", "Zeus (Helheim)", "helr300_helship", "zeus00", {}, "The game ships this vision without a color texture; only smoke, flow and normal maps exist."},
        {"youngkratos", "Young Kratos (Helheim)", "helr300_helship", "youngkratos00", {}, "The game ships this vision without a color texture; only smoke and normal maps exist."}};
    return p;
}
const CharacterDef* findPreset(std::string_view id) { for (auto& c : characterPresets()) if (c.id == id) return &c; return nullptr; }
void SceneItem::applyGear() { auto v = gear.visible(); for (auto& p : model->parts) p.visible = p.lod == 0 && v.count(p.group) != 0; for (auto& i : instances) for (size_t k = 0; k < i->parts.size(); ++k) i->parts[k].visible = model->parts[k].visible; }
SceneItem Scene::make(const std::string& wad, const std::string& model) { SceneItem i; i.model = r_.upload(gf::loadModel(game_, wad, model)); auto w = game_.wad(wad); i.gear = buildGear(i.model->model, w.get()); i.applyGear(); return i; }
void Scene::loadModel(const std::string& wad, const std::string& model) { load({model, model, wad, model, {}, ""}); }
void Scene::load(const CharacterDef& d, const std::function<void(const std::string&)>& progress) {
    auto say = [&](const std::string& s) { if (progress) progress(s); }; std::vector<SceneItem> next; say("Loading " + d.label); next.push_back(make(d.wad, d.model)); next[0].id = "body"; next[0].label = d.label;
    for (auto& w : d.weapons) { std::vector<int> js; for (auto& j : w.joints) if (int k = next[0].model->model.skeleton.find(j); k >= 0) js.push_back(k); if (js.empty()) continue; say("Loading " + w.label); auto i = make(w.wad, w.model); i.id = w.id; i.label = w.label; i.def = w; i.shown = w.shown; i.joints = js; for (size_t k = 0; k < js.size(); ++k) i.instances.push_back(std::make_shared<RenderModel>(*i.model)); next.push_back(std::move(i)); }
    items = std::move(next); def = d; anims.reset(); animError.clear(); say("Reading animations"); try { std::string n = d.model; if (auto k = n.find("_luachar"); k != n.npos) n.resize(k); auto w = game_.wad(d.wad); std::string pick; for (auto& a : AnimPackage::list(*w)) { auto l = lower(a); if (l == "anm_" + lower(d.model)) { pick = a; break; } if (l == "anm_" + lower(n)) pick = a; } if (pick.empty()) animError = "This archive has no animation package for the model."; else anims = std::make_unique<AnimPackage>(game_, d.wad, pick, items[0].model->model.skeleton); } catch (const std::exception& e) { animError = e.what(); }
    for (auto& i : items) if (!i.instances.empty()) try { auto w = game_.wad(i.def.wad); std::string n = "ANM_" + i.def.model; if (w->find(n, ResType::Anim) >= 0) { i.anims = std::make_shared<AnimPackage>(game_, i.def.wad, n, i.model->model.skeleton); for (auto& a : i.anims->acts()) if (!a.streamed) for (auto& c : a.clips) if (c.hasSkin) i.states.push_back(c.name); setState(i.id, "default", 0); } } catch (const std::exception&) { i.anims.reset(); }
    say("Preparing materials"); prepareMaterials(); for (auto& i : items) for (auto& x : i.instances) x->materials = i.model->materials;
    bindPose();
}
int primaryClip(const Act& a) { for (size_t i = 0; i < a.clips.size(); ++i) if (a.clips[i].hasSkin && a.clips[i].duration > 0) return int(i); for (size_t i = 0; i < a.clips.size(); ++i) if (a.clips[i].hasSkin) return int(i); return -1; }
bool Scene::setState(std::string_view id, const std::string& clip, float t) { auto* i = item(id); if (!i || !i->anims) return false; for (auto& a : i->anims->acts()) for (auto& c : a.clips) if (c.name == clip && c.hasSkin) { auto s = i->anims->clip(a, c); AnimPose p; s->sample(std::clamp(t * s->fps(), 0.f, float(s->frames() - 1)), i->anims->rig(), p); r_.updateSkin(*i->model, poseWorld(i->model->model.skeleton, i->anims->rig(), p)); i->state = clip; i->stateTime = t; return true; } return false; }
void Scene::prepareMaterials() { // shader and texture creation is free-threaded; three workers keep the disk queue short
    struct Job { std::shared_ptr<GpuMaterial>* slot; std::string wad, name; }; std::vector<Job> jobs; std::set<void*> seen; for (auto& i : items) for (auto& p : i.model->parts) if (p.visible && p.material < i.model->materials.size()) { auto& m = i.model->materials[p.material]; if (!m && seen.insert(&m).second) jobs.push_back({&m, i.model->model.def.wad, i.model->model.def.materials[p.material]}); }
    std::atomic<size_t> next{0}; std::vector<std::thread> t; std::exception_ptr err; std::mutex el; for (int k = 0; k < 3; ++k) t.emplace_back([&] { for (size_t j; (j = next++) < jobs.size();) try { *jobs[j].slot = r_.material(jobs[j].wad, jobs[j].name); } catch (...) { std::lock_guard g(el); err = std::current_exception(); } }); for (auto& x : t) x.join(); if (err) std::rethrow_exception(err);
}
SceneItem* Scene::item(std::string_view id) { for (auto& i : items) if (i.id == id) return &i; return nullptr; }
bool Scene::select(std::string_view it, std::string_view slot, std::string_view option) { auto* i = item(it); if (!i || !i->gear.select(slot, option)) return false; i->applyGear(); return true; }
void Scene::bindPose() { std::vector<M44> w; if (!items.empty()) for (auto& b : items[0].model->model.skeleton.bones) w.push_back(b.world); pose(w); }
void Scene::pose(const std::vector<M44>& w) { world_ = w; if (items.empty()) return; r_.updateSkin(*items[0].model, w); for (auto& i : items) for (size_t k = 0; k < i.instances.size(); ++k) if (size_t(i.joints[k]) < w.size()) i.instances[k]->placement = w[size_t(i.joints[k])]; }
void Scene::pose(const SkinClip& c, float t, bool inPlace) { if (!anims) return; AnimPose p; c.sample(std::clamp(t * c.fps(), 0.f, float(c.frames() - 1)), anims->rig(), p); auto w = poseWorld(items[0].model->model.skeleton, anims->rig(), p); if (inPlace) { int j = items[0].model->model.skeleton.find("JOPelvis1"); if (j >= 0) { float x = w[size_t(j)].m[3][0], z = w[size_t(j)].m[3][2]; for (auto& m : w) { m.m[3][0] -= x; m.m[3][2] -= z; } } } pose(w); }
std::vector<std::shared_ptr<RenderModel>> Scene::drawList() const { std::vector<std::shared_ptr<RenderModel>> v; for (auto& i : items) if (i.shown) { if (i.instances.empty()) v.push_back(i.model); else for (auto& x : i.instances) v.push_back(x); } return v; }
void Scene::bounds(V3& lo, V3& hi) const { lo = {1e9f, 1e9f, 1e9f}; hi = {-1e9f, -1e9f, -1e9f}; if (items.empty()) return; auto& m = *items[0].model; for (size_t i = 0; i < m.parts.size(); ++i) if (m.parts[i].visible) { size_t k = 0; for (auto& s : m.model.mesh.parts) if (s.group == m.parts[i].group && s.lod == m.parts[i].lod && s.part == m.parts[i].part) { for (; k < s.pos.size(); k += 7) { size_t b = s.skinned() ? s.joints[k][0] : s.bone; V3 v = b < m.skin.size() ? xformPoint(m.skin[b], s.pos[k]) : s.pos[k]; lo = {std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z)}; hi = {std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z)}; } break; } } }
}
namespace gf {
Image uvTemplate(const Model& m, uint32_t mat, uint32_t size) {
    Image im{size, size, std::vector<float>(size_t(size) * size * 4)}; auto line = [&](V2 a, V2 b) { float dx = (b.x - a.x) * float(size), dy = (b.y - a.y) * float(size); int n = std::min(int(std::max(std::fabs(dx), std::fabs(dy))) + 1, 20000); for (int i = 0; i <= n; ++i) { float t = float(i) / float(n), u = a.x + (b.x - a.x) * t, v = a.y + (b.y - a.y) * t; u -= std::floor(u); v -= std::floor(v); size_t x = std::min(size_t(u * float(size)), size_t(size - 1)), y = std::min(size_t(v * float(size)), size_t(size - 1)); for (int c = 0; c < 4; ++c) im.rgba[(y * size + x) * 4 + size_t(c)] = 1; } };
    for (auto& p : m.mesh.parts) if (!p.lod && p.material == mat && !p.uv[0].empty()) for (size_t i = 0; i + 2 < p.indices.size(); i += 3) { V2 a = p.uv[0][p.indices[i]], b = p.uv[0][p.indices[i + 1]], c = p.uv[0][p.indices[i + 2]]; line(a, b); line(b, c); line(c, a); } return im;
}
}
