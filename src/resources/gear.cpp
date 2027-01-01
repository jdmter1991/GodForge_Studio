#include "resources/gear.h"
#include <algorithm>
#include <regex>
namespace gf {
int GearSlot::find(std::string_view v) const { for (size_t i = 0; i < options.size(); ++i) if (options[i].id == v) return int(i); for (size_t i = 0; i < options.size(); ++i) if (!options[i].item.empty() && (options[i].label == v || options[i].item == v)) return int(i); return -1; }
GearSlot* Gear::slot(std::string_view v) { for (auto& s : slots) if (s.id == v) return &s; return nullptr; }
bool Gear::select(std::string_view s, std::string_view o) { auto* p = slot(s); if (!p) { auto* a = s == "chains" ? slot("arms") : nullptr; return a && !a->options.empty() && !a->options[0].item.empty() && (o == "none" || a->find(o) >= 0); /* older projects: the arm piece brings its chains */ }  if (o == "none") { if (!p->optional) return false; p->selected = -1; return true; } int i = p->find(o); if (i < 0) return false; p->selected = i; return true; }
std::set<int> Gear::visible() const { std::set<int> v = base; for (auto& s : slots) if (s.selected >= 0) for (int g : s.options[size_t(s.selected)].groups) v.insert(g); return v; }
std::vector<uint32_t> Gear::materials() const { auto v = rest; for (auto& s : slots) if (s.selected >= 0) for (auto& [part, mat] : s.options[size_t(s.selected)].looks) if (part < v.size()) v[part] = mat; return v; }
std::string partLabel(const Model& m, const SubMesh& p) { return p.bone < m.skeleton.bones.size() ? m.skeleton.bones[p.bone].name : std::string(); }
namespace {
std::string pretty(std::string s) { for (auto& c : s) if (c == '_') c = ' '; bool up = true; std::string o; for (size_t i = 0; i < s.size(); ++i) { char c = s[i]; if (i && std::isdigit((unsigned char)c) && std::isalpha((unsigned char)s[i - 1])) o += ' '; o += up ? char(std::toupper((unsigned char)c)) : c; up = c == ' '; } return o; }
std::string two(int n) { return (n < 10 ? "0" : "") + std::to_string(n); }
struct Build {
    Gear g; GearSlot& slot(const std::string& id, const std::string& label, bool optional) { if (auto* s = g.slot(id)) return *s; g.slots.push_back({id, label, optional, -1, {}}); return g.slots.back(); }
    void add(const std::string& s, const std::string& label, bool optional, const std::string& o, const std::string& ol, int group) { auto& sl = slot(s, label, optional); int i = sl.find(o); if (i < 0) { sl.options.push_back({o, ol, {}}); i = int(sl.options.size()) - 1; } auto& v = sl.options[size_t(i)].groups; if (std::find(v.begin(), v.end(), group) == v.end()) v.push_back(group); }
};
}
Gear buildGear(const Model& m, const Wad* w) {
    std::map<uint32_t, bool> fx; auto effectOnly = [&](uint32_t mi) { if (!w || mi >= m.def.materials.size()) return false; auto [it, fresh] = fx.emplace(mi, false); if (!fresh) return it->second; int e = w->find(m.def.materials[mi], ResType::Material); if (e < 0) return false;
        bool anyPs = false, all = true; for (auto& s : decodeMaterial(*w, size_t(e)).shaders) if (auto k = s.name.find("_ps_"); k != std::string::npos) { anyPs = true; if (s.name.size() < 3 || s.name.compare(s.name.size() - 3, 3, "a06") != 0) all = false; } return it->second = anyPs && all; };
    Build b; std::map<int, std::string> label; for (auto& p : m.mesh.parts) label.emplace(p.group, partLabel(m, p)); std::map<int, bool> only; for (auto& p : m.mesh.parts) { bool f = effectOnly(p.material); auto [it, fresh] = only.emplace(p.group, f); if (!fresh) it->second = it->second && f; }
    const std::regex armour(R"(^(defense|offense|speed|huldra|valkyrie|elemental|traveler|tyr|try)((?:_?\d+)*)_(waist|arms_chains|chains|arms|shoulders)\d*$)"), son(R"(^(defense|offense|speed|base)(\d+)(?:_.*)?$)"), axe(R"(^axe_blade_lvl(\d+)$)"), ice(R"(^blade(ice|frost)_(\d+)$)"), pommel(R"(^axe_component_(.+)$)"), gem(R"(^(blue|yellow|red)gem(square|triangle|circle)_(\d+)_stream$)"), var(R"(^_(\d+)_(.+)$)"), bstring(R"(^bowstring(\d+)_stream$)"), num(R"(\d+)"), chaos(R"(^blade(\d+)_stream$)"), hilt(R"(^handle(.+)_stream$)"), knife(R"(^(kratosknife|knife)(\d+)stream$)");
    std::map<std::string, std::string> armourName{{"shoulders", "Chest and shoulders"}, {"arms", "Arms"}, {"waist", "Waist"}, {"chains", "Arm chains"}};
    // Limb-joint labels carry wound overlays and stowed props; head, jaw and eye joints carry the face itself.
    const std::regex face(R"((head|jaw|eye))"); const std::string root = m.skeleton.bones.empty() ? "" : lower(m.def.name);
    for (auto& [g, raw] : label) { std::string n = lower(raw); std::smatch k; if (only[g]) { b.g.overlays.insert(g); continue; }
        if (std::regex_match(n, k, armour)) { std::string fam = k[1] == "try" ? "tyr" : k[1].str(), nums = k[2], s = k[3]; if (s == "arms_chains") s = "chains"; bool any = false;
            for (std::sregex_iterator it(nums.begin(), nums.end(), num), e; it != e; ++it) { int v = std::max(1, std::stoi(it->str())); b.add(s, armourName[s], true, fam + two(v), pretty(fam + two(v)), g); any = true; } if (!any) b.add(s, armourName[s], true, fam, pretty(fam), g); }
        else if (std::regex_match(n, k, son)) b.add("tunic", "Armor", true, k[1].str() + k[2].str(), pretty(k[1].str() + k[2].str()), g);
        else if (std::regex_match(n, k, axe)) b.add("blade", "Blade rank", false, "level" + std::to_string(std::stoi(k[1])), "Level " + std::to_string(std::stoi(k[1])), g);
        else if (std::regex_match(n, k, chaos)) b.add("blade", "Blade rank", false, "level" + std::to_string(std::stoi(k[1]) + 1), "Level " + std::to_string(std::stoi(k[1]) + 1), g);
        else if (std::regex_match(n, k, hilt)) b.add("pommel", "Handle", false, k[1], pretty(k[1]), g);
        else if (std::regex_match(n, k, knife)) b.add("body", "Knife", false, k[1], k[1] == "knife" ? "Atreus' knife" : "Kratos' knife", g);
        else if (std::regex_match(n, k, ice)) b.add("frost", "Frost charge", true, k[1].str() + k[2].str(), k[1] == "ice" ? "Ice, level " + k[2].str() : "Frost, level " + k[2].str(), g);
        else if (std::regex_match(n, k, pommel)) b.add("pommel", "Pommel", true, k[1], pretty(k[1]), g);
        else if (std::regex_match(n, k, gem)) { std::string s = "gem_" + k[2].str(); b.add(s, k[2] == "square" ? "Runic gem (square)" : k[2] == "triangle" ? "Runic gem (triangle)" : "Runic gem", true, k[3], "Gem " + k[3].str(), g); }
        else if (std::regex_match(n, k, var)) { std::string what = k[2]; if (what.find("variant") != std::string::npos || what.find("bowmesh") != std::string::npos) b.add("body", "Bow rank", false, k[1], "Rank " + std::to_string(std::stoi(k[1])), g); else { std::string s = what.find("quiverbody") != std::string::npos ? "body" : what; b.add(s, s == "body" ? "Quiver rank" : pretty(what), s != "body", k[1], (s == "body" ? "Rank " : "Set ") + std::to_string(std::stoi(k[1])), g); } }
        else if (std::regex_match(n, k, bstring)) b.add("string", "Bowstring", true, k[1], "String " + k[1].str(), g);
        else if (n.find("bowstring_stream") != std::string::npos) b.add("string", "Bowstring", true, "bifrost", "Bifrost", g);
        else if (n == root || std::regex_search(n, face) || n == "armwraps" || n == "legsmesh1" || (m.skeleton.bones.size() < 200)) b.g.base.insert(g);
        else b.g.loose[g] = raw; }
    for (auto& s : b.g.slots) { std::stable_sort(s.options.begin(), s.options.end(), [](auto& x, auto& y) { return x.id < y.id; }); for (auto& o : s.options) std::sort(o.groups.begin(), o.groups.end()); }
    auto def = [&](const char* s, const char* o) { b.g.select(s, o); };
    for (auto s : {"shoulders", "arms", "waist", "chains"}) def(s, "defense01"); def("tunic", "base00"); def("blade", "level1"); def("pommel", "01"); def("pommel", "00"); def("body", "00"); def("body", "knife"); def("string", "1");
    static const std::vector<std::string> order{"blade", "body", "tunic", "shoulders", "arms", "chains", "waist", "pommel", "string"}; auto rank = [&](const GearSlot& s) { return std::find(order.begin(), order.end(), s.id) - order.begin(); };
    std::stable_sort(b.g.slots.begin(), b.g.slots.end(), [&](auto& x, auto& y) { return rank(x) < rank(y); });
    for (auto& s : b.g.slots) if (!s.optional && s.selected < 0 && !s.options.empty()) s.selected = 0;
    return b.g;
}
}
