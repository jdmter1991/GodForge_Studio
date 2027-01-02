#include "index/models.h"
#include <algorithm>
#include <map>
#include <set>
namespace gf {
std::string creatureLabel(const std::string& model) {
    static const std::map<std::string, const char*> known{
        {"heroa", "Kratos"}, {"son", "Atreus"}, {"youngkratos", "Young Kratos (Helheim)"}, {"zeus", "Zeus (Helheim)"}, {"thor", "Thor"}, {"athena", "Athena"}, {"baldur", "Baldur"}, {"baldurhallucination", "Baldur, Helheim vision"}, {"baldurdragon", "Dragon, Baldur fight"}, {"freya", "Freya"}, {"freyacreature", "Freya's turtle"}, {"freiahallucination", "Freya, Helheim vision"}, {"magni", "Magni"}, {"modi", "Modi"}, {"modihallucination", "Modi, Helheim vision"}, {"sonhallucination", "Atreus, Helheim vision"}, {"brok", "Brok"}, {"sindri", "Sindri"}, {"mimir", "Mimir, in the tree"}, {"mimirhead", "Mimir, head"}, {"motherbody", "Faye, wrapped body"},
        {"draugr", "Draugr"}, {"bandit", "Hel-walker"}, {"bandithuman", "Reaver"}, {"brawler", "Brawler"}, {"brawlercine", "Brawler, cutscene"}, {"traveler", "Traveler"}, {"fanatic", "Fanatic"}, {"fallenwarrior", "Fallen warrior"}, {"troll", "Troll"}, {"goblin", "Goblin"}, {"golem", "Ancient"}, {"wulver", "Wulver"}, {"witch", "Revenant"}, {"jotunn", "Ogre"}, {"valkyrie", "Valkyrie"}, {"valkyrieghost", "Valkyrie, ghost"}, {"darkone", "Dark elf"}, {"darkoneelite", "Dark elf, elite"}, {"darkonecine", "Dark elf, cutscene"}, {"darkonehive", "Dark elf, hive"}, {"lightone", "Light elf"}, {"projection", "Projection"}, {"helheimdead", "Helheim dead"}, {"huldracreature", "Huldra creature"}, {"stonemason", "Stone mason"}, {"worldsnake", "World serpent"}, {"dragon", "Dragon"}, {"earthdragon", "Earth dragon"}, {"helheimeagle", "Helheim eagle"},
        {"wolf", "Wolf"}, {"fenrir", "Wolf"}, {"crawler", "Crawler"}, {"flyer", "Nightmare"}, {"deer", "Deer"}, {"boar", "Boar"}, {"wildboar", "Wild boar"}, {"bear", "Bear"}, {"crow", "Crow"}, {"seagull", "Seagull"}, {"falcon", "Falcon"}, {"crab", "Crab"}, {"fish", "Fish"}, {"deadfish", "Fish, dead"}, {"frog", "Frog"}, {"rat", "Rat"}, {"salamander", "Salamander"}, {"squirrel", "Squirrel"}, {"grubs", "Grubs"}};
    std::string n = lower(model), tail; static const std::string cine = "_luachar"; if (n.size() > cine.size() && n.compare(n.size() - cine.size(), cine.size(), cine) == 0) { n.resize(n.size() - cine.size()); tail = ", scripted"; }
    if (n.size() < 3 || !isdigit((unsigned char)n[n.size() - 1]) || !isdigit((unsigned char)n[n.size() - 2])) { /* names without a number are parts of the menus, except for one cutscene model */ return n == "darkonecine" ? known.at(n) + tail : std::string(); }
    auto it = known.find(n.substr(0, n.size() - 2)); if (it == known.end()) return {};
    static const std::set<std::string> summons{"boar01", "crow10", "deer01", "falcon01", "fenrir00", "squirrel01", "bear10"}; /* made of light only, in r_perm and r_summonbear: the animals of Atreus' runic arrows */ if (summons.count(n)) return it->second + std::string(", runic summon"); const int no = (n[n.size() - 2] - '0') * 10 + n[n.size() - 1] - '0'; return std::string(it->second) + (no ? ", variant " + n.substr(n.size() - 2) : std::string()) + tail;
}
std::vector<ModelEntry> modelList(const Index& ix) {
    auto bare = [](const std::string& n) { auto l = lower(n.substr(0, 4)); return l == "mdl_" || l == "anm_" ? n.substr(4) : n; };
    std::set<std::pair<std::string, std::string>> clips; std::set<std::string> moving; for (auto& a : ix.search("", 0x72, {}, 1u << 30)) { auto n = lower(bare(a.name)); moving.insert(n); clips.emplace(n, a.wad); }
    std::map<std::string, std::vector<AssetRow>> by; for (auto& a : ix.search("", 0x8E, {}, 1u << 30)) if (a.group == 1) by[lower(bare(a.name))].push_back(a);
    std::vector<ModelEntry> r; for (auto& [key, rows] : by) { if (key.rfind("prs_", 0) == 0) continue; /* helpers that only make the game load something early; they have no shape */ /* the archive that also holds its clips, otherwise the first */
        const AssetRow* best = &rows[0]; for (auto& x : rows) if (clips.count({key, x.wad})) { best = &x; break; }
        ModelEntry e{bare(best->name), creatureLabel(key), best->wad, ModelKind::Still}; if (!e.label.empty()) e.kind = ModelKind::Creature; else { e.label = e.name; if (moving.count(key)) e.kind = ModelKind::Moving; } r.push_back(std::move(e)); }
    std::sort(r.begin(), r.end(), [](auto& a, auto& b) { return std::tie(a.kind, a.label, a.name) < std::tie(b.kind, b.label, b.name); }); return r;
}
}
