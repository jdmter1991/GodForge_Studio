#include "export/project.h"
#include <fstream>
#include <set>
namespace gf {
using json = nlohmann::json;
fs::path path8(const std::string& s) { return fs::path(std::u8string(reinterpret_cast<const char8_t*>(s.c_str()))); }
json readJson(const fs::path& p) { std::ifstream f(p); if (!f) throw std::runtime_error("cannot open " + utf8(p)); return json::parse(f); }
json saveProject(const Scene& sc) {
    json j{{"schema", "godforge.project/1"}}; auto& d = sc.def; j["character"] = {{"id", d.id}, {"label", d.label}, {"wad", d.wad}, {"model", d.model}}; for (auto& i : sc.items) { json g = json::object(); for (auto& s : i.gear.slots) g[s.id] = s.selected < 0 ? "none" : s.options[size_t(s.selected)].id; j["items"][i.id] = {{"shown", i.shown}, {"gear", g}, {"state", i.state}, {"stateTime", i.stateTime}}; }
    j["textures"] = json::array(); std::set<std::string> done; for (auto& i : sc.items) for (auto& m : i.model->materials) if (m && m->replaced && done.insert(m->mat.name).second) { auto& o = *m->replaced; j["textures"].push_back({{"wad", i.model->model.def.wad}, {"material", m->mat.name}, {"color", utf8(o.color)}, {"normal", utf8(o.normal)}, {"roughness", utf8(o.roughness)}, {"roughnessValue", o.roughnessValue}, {"metalness", o.metalness}, {"alphaCutoff", o.alphaCutoff}, {"useOriginalNormal", o.useOriginalNormal}}); } return j;
}
CharacterDef projectCharacter(const json& j) { if (!j.is_object() || j.value("schema", std::string()) != "godforge.project/1") throw std::runtime_error("This is not a GodForge project file"); auto& c = j.at("character"); auto id = c.at("id").get<std::string>(); if (auto* d = findPreset(id)) return *d; return {id, c.value("label", id), c.at("wad").get<std::string>(), c.at("model").get<std::string>(), {}, ""}; }
std::vector<std::string> applyProject(const json& j, Scene& sc, Renderer& r) {
    std::vector<std::string> bad; if (j.contains("items")) for (auto& [id, v] : j["items"].items()) if (auto* i = sc.item(id)) { i->shown = v.value("shown", true); if (v.contains("gear")) for (auto& [s, o] : v["gear"].items()) if (!i->gear.select(s, o.get<std::string>())) bad.push_back(id + ": no " + s + " called " + o.get<std::string>()); i->applyGear(); if (auto st = v.value("state", std::string()); !st.empty()) sc.setState(id, st, v.value("stateTime", 0.f)); }
    if (j.contains("textures")) for (auto& t : j["textures"]) try { MaterialOverride o; auto s = [&](const char* k) { return path8(t.value(k, std::string())); }; o.color = s("color"); o.normal = s("normal"); o.roughness = s("roughness"); o.roughnessValue = t.value("roughnessValue", o.roughnessValue); o.metalness = t.value("metalness", o.metalness); o.alphaCutoff = t.value("alphaCutoff", o.alphaCutoff); o.useOriginalNormal = t.value("useOriginalNormal", o.useOriginalNormal); r.overrideMaterial(t.at("wad").get<std::string>(), t.at("material").get<std::string>(), o); } catch (const std::exception& e) { bad.push_back(e.what()); }
    sc.prepareMaterials(); return bad;
}
}
