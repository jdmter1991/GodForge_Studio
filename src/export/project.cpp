#include "export/project.h"
#include <algorithm>
#include <windows.h>
#include <fstream>
#include <set>
namespace gf {
using json = nlohmann::json;
fs::path path8(const std::string& s) { return fs::path(std::u8string(reinterpret_cast<const char8_t*>(s.c_str()))); }
json readJson(const fs::path& p) { std::ifstream f(p); if (!f) throw std::runtime_error("cannot open " + utf8(p)); return json::parse(f); }
json readProject(const fs::path& p) {
    auto j = readJson(p); if (!j.is_object()) throw std::runtime_error("This is not a GodForge project file"); if (auto t = j.find("textures"); t != j.end() && t->is_array()) for (auto& o : *t) for (auto k : {"color", "normal", "roughness"}) if (o.is_object() && o.contains(k) && o[k].is_string()) if (auto f = path8(o[k].get<std::string>()); !f.empty() && f.is_relative()) o[k] = utf8((fs::absolute(p).parent_path() / f).lexically_normal()); return j;
}
json saveProject(const Scene& sc) {
    json j{{"schema", "godforge.project/1"}}; auto& d = sc.def; j["character"] = {{"id", d.id}, {"label", d.label}, {"wad", d.wad}, {"model", d.model}}; { auto& p = sc.physics; j["physics"] = {{"cloth", p.cloth}, {"replaceOriginal", p.replaceOriginal}, {"hair", p.hair}, {"gravity", p.gravity}, {"stiffness", p.stiffness}, {"damping", p.damping}, {"wind", {p.wind.x, p.wind.y, p.wind.z}}}; } for (auto& i : sc.items) { json g = json::object(); for (auto& s : i.gear.slots) g[s.id] = s.selected < 0 ? "none" : s.options[size_t(s.selected)].id; j["items"][i.id] = {{"shown", i.shown}, {"gear", g}, {"state", i.state}, {"stateTime", i.stateTime}}; }
    { auto name = [&](int h) { return h >= 0 && h < int(sc.handPoses().size()) ? sc.handPoses()[size_t(h)] : std::string(h == Scene::HandClip ? "clip" : "auto"); }; j["hands"] = {name(sc.hands[0]), name(sc.hands[1])}; }
    j["textures"] = json::array(); std::set<std::string> done; for (auto& i : sc.items) for (auto& m : i.model->materials) if (m && m->replaced && done.insert(m->mat.name).second) { auto& o = *m->replaced; j["textures"].push_back({{"wad", i.model->model.def.wad}, {"material", m->mat.name}, {"color", utf8(o.color)}, {"normal", utf8(o.normal)}, {"roughness", utf8(o.roughness)}, {"roughnessValue", o.roughnessValue}, {"metalness", o.metalness}, {"alphaCutoff", o.alphaCutoff}, {"useOriginalNormal", o.useOriginalNormal}}); } return j;
}
CharacterDef projectCharacter(const json& j) { if (!j.is_object() || j.value("schema", std::string()) != "godforge.project/1") throw std::runtime_error("This is not a GodForge project file"); auto& c = j.at("character"); auto id = c.at("id").get<std::string>(); if (auto* d = findPreset(id)) return *d; return {id, c.value("label", id), c.at("wad").get<std::string>(), c.at("model").get<std::string>(), {}, ""}; }
std::vector<std::string> applyTextures(const json& j, Renderer& r) {
    std::vector<std::string> bad;
    if (j.contains("textures")) for (auto& t : j["textures"]) try { MaterialOverride o; auto s = [&](const char* k) { return path8(t.value(k, std::string())); }; o.color = s("color"); o.normal = s("normal"); o.roughness = s("roughness"); o.roughnessValue = t.value("roughnessValue", o.roughnessValue); o.metalness = t.value("metalness", o.metalness); o.alphaCutoff = t.value("alphaCutoff", o.alphaCutoff); o.useOriginalNormal = t.value("useOriginalNormal", o.useOriginalNormal); r.overrideMaterial(t.at("wad").get<std::string>(), t.at("material").get<std::string>(), o); } catch (const std::exception& e) { bad.push_back(e.what()); }
    return bad;
}
std::vector<std::string> applyProject(const json& j, Scene& sc, Renderer& r) {
    std::vector<std::string> bad; if (auto h = j.find("hands"); h != j.end() && h->is_array() && h->size() == 2) for (int s = 0; s < 2; ++s) { auto k = (*h)[size_t(s)].get<std::string>(); auto& n = sc.handPoses(); auto q = std::find(n.begin(), n.end(), k); sc.hands[s] = k == "clip" ? Scene::HandClip : q != n.end() ? int(q - n.begin()) : Scene::HandAuto; }
    if (j.contains("physics")) { auto& q = j["physics"]; PhysicsSettings p; p.cloth = q.value("cloth", true); p.replaceOriginal = q.value("replaceOriginal", false); p.hair = q.value("hair", true); p.gravity = std::clamp(q.value("gravity", 1.f), 0.f, 4.f); p.stiffness = std::clamp(q.value("stiffness", 1.f), .05f, 4.f); p.damping = std::clamp(q.value("damping", 1.f), 0.f, 4.f); if (q.contains("wind") && q["wind"].size() == 3) p.wind = {q["wind"][0].get<float>(), q["wind"][1].get<float>(), q["wind"][2].get<float>()}; sc.physics = p; } if (j.contains("items")) for (auto& [id, v] : j["items"].items()) if (auto* i = sc.item(id)) { i->shown = v.value("shown", true); if (v.contains("gear")) for (auto& [s, o] : v["gear"].items()) if (!i->gear.select(s, o.get<std::string>())) bad.push_back(id + ": no " + s + " called " + o.get<std::string>()); i->applyGear(); if (auto st = v.value("state", std::string()); !st.empty()) sc.setState(id, st, v.value("stateTime", 0.f)); }
    for (auto& e : applyTextures(j, r)) bad.push_back(e);
    sc.prepareMaterials(); return bad;
}
fs::path findBlender() {
    std::error_code ec; if (const wchar_t* e = _wgetenv(L"BLENDER"); e && fs::exists(e, ec)) return e; auto reg = [](const wchar_t* k) { wchar_t b[1024]; DWORD n = sizeof b; return RegGetValueW(HKEY_CLASSES_ROOT, k, nullptr, RRF_RT_REG_SZ, nullptr, b, &n) ? std::wstring() : std::wstring(b); };
    if (auto id = reg(L".blend"); !id.empty()) if (auto c = reg((id + L"\\shell\\open\\command").c_str()); !c.empty()) { fs::path p = c[0] == L'"' ? c.substr(1, c.find(L'"', 1) - 1) : c.substr(0, c.find(L" \"")); if (p.filename() == L"blender-launcher.exe") p.replace_filename(L"blender.exe"); if (fs::exists(p, ec)) return p; }
    std::vector<fs::path> v; for (auto& d : fs::directory_iterator("C:/Program Files/Blender Foundation", ec)) if (fs::exists(d.path() / "blender.exe", ec)) v.push_back(d.path() / "blender.exe"); std::sort(v.begin(), v.end()); return v.empty() ? fs::path() : v.back();
}
}
