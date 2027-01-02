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
/// Enemies and other characters keep every variant, its cut and killed versions and its distant versions in one model, as branches below the root joint.
/// Which branch shows is up to the game's scripts; the sorting by branch name is ours.
struct Branches {
    const Model& m; Build& b; std::set<std::string> names; std::string own;
    Branches(const Model& mo, Build& bu) : m(mo), b(bu) { for (auto& x : m.skeleton.bones) names.insert(lower(x.name)); own = lower(m.def.name); if (auto k = own.find("_luachar"); k != own.npos) own.resize(k); }
    static bool distant(const std::string& n, const std::set<std::string>& all) { static const std::regex lod(R"(^(.*?)_?lod_?([1-9])(mesh\d*|_.*)?$)"); std::smatch k; if (!std::regex_match(n, k, lod)) return false; std::string a = k[1], t = k[3]; return all.count(a) || all.count(a + t) || all.count(a + "_lod0") || all.count(a + "_lod0" + t); }
    static bool spoilt(const std::string& n) { static const std::regex r(R"(decap(?!.*hide$)|cskill|_cut|cutmesh|^cut|explod|damaged|damagestate|wound|blood|facecut|broken|impale|wingrip|wingend|wingcut|wingtear|splatter|shadowproxy|materialanim|materialswap|nulljoin|tra_piece|necksplit|chunks|sonstab|^arrow|stonemasonfight|reflect|decal)"); return std::regex_search(n, r); }
    void sort(int g, const SubMesh& p, const std::string& raw) {
        auto& B = m.skeleton.bones; std::vector<std::string> path; bool limb = false; int last = -1; for (int i = int(p.bone), left = int(B.size()); i >= 0 && size_t(i) < B.size() && left-- > 0; last = i, i = B[size_t(i)].parent) { auto n = lower(B[size_t(i)].name); limb |= n == "zerojoint"; path.push_back(n); } (void)last;
        if (path.size() > 1) path.pop_back(); else { b.g.base.insert(g); return; } /* the root itself: always part of it */
        static const std::regex face(R"((head|jaw|eye|lid))"); if (limb) { if (std::regex_search(path[0], face) && !spoilt(path[0])) b.g.base.insert(g); else b.g.loose[g] = raw; return; }
        for (auto& n : path) if (spoilt(n) || distant(n, names)) { b.g.loose[g] = raw; return; }
        struct Rule { std::regex r; const char *slot, *label; bool optional; }; static const std::vector<Rule> rules{
            {std::regex(R"(^variant(\d+)_(?:hard|veryhard|ram)$)"), "extras", "Mask and extras", true}, {std::regex(R"(^(?:variant|traveler|troll|config|bandit_|helwalker_|brawler_|jotunn)(\d+)(?:_stream|_headadditions)?$)"), "variant", "Variant", false}, {std::regex(R"(^d?projection(\d+)(?:_.*)?$)"), "variant", "Variant", false},
            {std::regex(R"(^(queen|bear|stag|raven|eagle|owl|ram|boar|vulture)stream$)"), "variant", "Variant", false}, {std::regex(R"(^(gazelle|deer)\d+_stream$)"), "variant", "Variant", false}, {std::regex(R"(^(hard|normal)_stream$)"), "variant", "Variant", false}, {std::regex(R"(^(helwalker|fanatic)$)"), "variant", "Variant", false}, {std::regex(R"(^(seidrdifficulty|difficulty)variant$)"), "variant", "Variant", false},
            {std::regex(R"(^seidrspikes(\d+)$)"), "extras", "Spikes", true}, {std::regex(R"(^(icespikes|seidrhorns)$)"), "extras", "Spikes", true}};
        for (auto it = path.rbegin(); it != path.rend(); ++it) { std::smatch k; static const std::regex weight(R"(^(heavy|medium|light)_(.*)stream(\d?)$)"), crawl(R"(^crawler(normal|spitter|01|00|)_(?:.*)$)");
            if (std::regex_match(*it, k, weight)) { const std::string w = k[1], no = k[3]; const char* slot = k[2].str().find("helmet") != std::string::npos ? "helmet" : k[2].str().find("shield") != std::string::npos ? "armshield" : "variant"; for (std::string q : {"1", "2"}) if (no.empty() || no == q) { if (slot[0] == 'v') b.add("variant", "Variant", false, w + q, pretty(w) + " " + q, g); else if (q == "1") b.add(slot, slot[0] == 'h' ? "Helmet" : "Arm shield", true, w, pretty(w), g); } return; }
            if (own.rfind("crawler", 0) == 0 && std::regex_match(*it, k, crawl)) { const bool spit = k[1] == "spitter" || k[1] == "00"; b.add("variant", "Variant", false, spit ? "spitter" : "normal", spit ? "Spitter" : "Normal", g); return; }
            for (auto& r : rules) if (std::regex_match(*it, k, r.r)) { std::string o = k[1]; if (std::string(r.slot) == "extras") { o = *it; if (o.rfind("variant", 0) == 0) o = o.substr(7); } b.add(r.slot, r.label, r.optional, o, pretty(o), g); return; } }
        b.g.base.insert(g);
    }
    /// The variant that carries the model's own number ("troll20", "golem10" for 01), otherwise the first.
    void choose() { auto* s = b.g.slot("variant"); if (!s || own.size() < 2) return; auto no = own.substr(own.size() - 2); if (!b.g.select("variant", no)) b.g.select("variant", std::string("0") + no[0]); }
};
}
Gear buildGear(const Model& m, const Wad* w) {
    std::map<uint32_t, bool> fx; auto effectOnly = [&](uint32_t mi) { if (!w || mi >= m.def.materials.size()) return false; auto [it, fresh] = fx.emplace(mi, false); if (!fresh) return it->second; int e = w->find(m.def.materials[mi], ResType::Material); if (e < 0) return false;
        bool anyPs = false, all = true; for (auto& s : decodeMaterial(*w, size_t(e)).shaders) if (auto k = s.name.find("_ps_"); k != std::string::npos) { anyPs = true; if (s.name.size() < 3 || s.name.compare(s.name.size() - 3, 3, "a06") != 0) all = false; } return it->second = anyPs && all; };
    Build b; std::map<int, std::string> label; for (auto& p : m.mesh.parts) label.emplace(p.group, partLabel(m, p)); std::map<int, bool> only; for (auto& p : m.mesh.parts) { bool f = effectOnly(p.material); auto [it, fresh] = only.emplace(p.group, f); if (!fresh) it->second = it->second && f; }
    const std::regex armour(R"(^(defense|offense|speed|huldra|valkyrie|elemental|traveler|tyr|try)((?:_?\d+)*)_(waist|arms_chains|chains|arms|shoulders)\d*$)"), son(R"(^(defense|offense|speed|base)(\d+)(?:_.*)?$)"), axe(R"(^axe_blade_lvl(\d+)$)"), ice(R"(^blade(ice|frost)_(\d+)$)"), pommel(R"(^axe_component_(.+)$)"), gem(R"(^(blue|yellow|red)gem(square|triangle|circle)_(\d+)_stream$)"), var(R"(^_(\d+)_(.+)$)"), bstring(R"(^bowstring(\d+)_stream$)"), num(R"(\d+)"), chaos(R"(^blade(\d+)_stream$)"), hilt(R"(^handle(.+)_stream$)"), knife(R"(^(kratosknife|knife)(\d+)stream$)");
    std::map<std::string, std::string> armourName{{"shoulders", "Chest and shoulders"}, {"arms", "Arms"}, {"waist", "Waist"}, {"chains", "Arm chains"}};
    // Limb-joint labels carry wound overlays and stowed props; head, jaw and eye joints carry the face itself.
    const std::regex face(R"((head|jaw|eye))"); const std::string root = m.skeleton.bones.empty() ? "" : lower(m.def.name); const bool hero = root == "heroa00" || root == "son00", branchy = !hero && m.skeleton.bones.size() >= 200; Branches br(m, b); std::map<int, const SubMesh*> first; if (branchy) for (auto& p : m.mesh.parts) first.emplace(p.group, &p);
    for (auto& [g, raw] : label) { std::string n = lower(raw); std::smatch k; if (only[g]) { b.g.overlays.insert(g); continue; } if (branchy) { br.sort(g, *first[g], raw); continue; } if (Branches::distant(n, br.names)) { b.g.loose[g] = raw; continue; }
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
        else if ([&] { // labelled only with a joint that carries a weapon's resting place (JO...Holster1): the holder itself, such as the snake on Kratos's back
            static const std::regex rest(R"(^jo[a-z]+holster\d+$)"); auto& B = m.skeleton.bones; for (auto& x : B) if (x.parent >= 0 && size_t(x.parent) < B.size() && lower(B[size_t(x.parent)].name) == n && std::regex_match(lower(x.name), rest)) return true; return false; }()) b.g.base.insert(g);
        else b.g.loose[g] = raw; }
    for (auto& s : b.g.slots) { std::stable_sort(s.options.begin(), s.options.end(), [](auto& x, auto& y) { return x.id < y.id; }); for (auto& o : s.options) std::sort(o.groups.begin(), o.groups.end()); }
    auto def = [&](const char* s, const char* o) { b.g.select(s, o); };
    for (auto s : {"shoulders", "arms", "waist", "chains"}) def(s, "defense01"); def("tunic", "base00"); def("blade", "level1"); def("pommel", "01"); def("pommel", "00"); def("body", "00"); def("body", "knife"); def("string", "1");
    static const std::vector<std::string> order{"blade", "body", "tunic", "shoulders", "arms", "chains", "waist", "pommel", "string"}; auto rank = [&](const GearSlot& s) { return std::find(order.begin(), order.end(), s.id) - order.begin(); };
    std::stable_sort(b.g.slots.begin(), b.g.slots.end(), [&](auto& x, auto& y) { return rank(x) < rank(y); });
    for (auto& s : b.g.slots) if (!s.optional && s.selected < 0 && !s.options.empty()) s.selected = 0;
    if (branchy) br.choose(); return b.g;
}
}
