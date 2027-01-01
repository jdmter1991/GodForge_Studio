#include "resources/items.h"
#include <algorithm>
#include <fstream>
#include <mutex>
namespace gf {
uint64_t nameHash(std::string_view s) { uint64_t h = 0; for (char c : s) { h += uint8_t(c >= 'a' && c <= 'z' ? c - 32 : c); h *= 1025; h ^= h >> 6; } return h; }
std::map<uint32_t, std::string> decodeTexts(View d) {
    std::map<uint32_t, std::string> out; std::string_view t(reinterpret_cast<const char*>(d.p), d.n); size_t at = 0; uint32_t id = 0; std::string body; bool open = false; auto close = [&] { if (!open) return; while (!body.empty() && (body.back() == '\n' || body.back() == '\r' || !body.back())) body.pop_back(); out.emplace(id, std::move(body)); body.clear(); };
    while (at < t.size()) { auto e = t.find('\n', at); if (e == t.npos) e = t.size(); auto line = t.substr(at, e - at); at = e + 1; if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        if (line.size() > 2 && line.size() < 12 && line.front() == '*' && line.back() == '*' && std::all_of(line.begin() + 1, line.end() - 1, [](char c) { return c >= '0' && c <= '9'; })) { close(); id = uint32_t(std::stoul(std::string(line.substr(1, line.size() - 2)))); open = true; } else if (open) { body += line; body += '\n'; } }
    close(); return out;
}
std::vector<EquipmentItem> decodeEquipment(View d, const std::map<uint32_t, std::string>& texts, const std::set<uint64_t>& known, uint64_t object) {
    static const std::string_view kinds[] = {"KratosArmor", "SonArmor", "KratosShield"}; std::vector<std::pair<size_t, EquipmentItem>> found; std::string_view t(reinterpret_cast<const char*>(d.p), d.n);
    // A record states the numbers of its name and description 24 and 20 bytes before its id.
    for (auto k : kinds) for (size_t o = t.find(k); o != t.npos; o = t.find(k, o + 1)) { if (o < 24 || t[o - 1]) continue; size_t e = o; while (e < t.size() && (isalnum(uint8_t(t[e])) || t[e] == '_')) ++e; if (e >= t.size() || t[e] || e - o > 96) continue;
        auto n = texts.find(d.at<uint32_t>(o - 24)); if (n == texts.end() || n->second.empty()) continue; EquipmentItem i; i.id = t.substr(o, e - o); i.name = n->second; if (auto x = texts.find(d.at<uint32_t>(o - 20)); x != texts.end()) i.description = x->second; found.push_back({o, std::move(i)}); }
    std::sort(found.begin(), found.end(), [](auto& a, auto& b) { return a.first < b.first; }); std::vector<EquipmentItem> out;
    for (size_t k = 0; k < found.size(); ++k) { auto& [o, item] = found[k]; size_t end = std::min(d.n, k + 1 < found.size() ? found[k + 1].first : d.n); end = std::min(end, o + 0x4000);
        for (size_t a = (o + item.id.size() + 8) & ~size_t(7); a + 16 <= end; a += 8) { ItemPart p{d.at<uint64_t>(a), d.at<uint64_t>(a + 8)}; if (object && p.look == object) { item.parts = {{object, p.part}}; break; } if (!known.count(p.part)) continue;
            if (std::any_of(item.parts.begin(), item.parts.end(), [&](auto& q) { return q.part == p.part; })) break; // the same list again for the item's next stage
            item.parts.push_back(p); a += 8; }
        out.push_back(std::move(item)); }
    return out;
}
namespace {
std::vector<uint8_t> wholeFile(const fs::path& p) { std::ifstream f(p, std::ios::binary | std::ios::ate); if (!f) return {}; std::vector<uint8_t> v(size_t(f.tellg())); f.seekg(0); f.read(reinterpret_cast<char*>(v.data()), std::streamsize(v.size())); return f ? v : std::vector<uint8_t>{}; }
const std::map<uint32_t, std::string>& englishTexts(const Game& g) { static std::mutex m; static std::map<std::string, std::map<uint32_t, std::string>> all; std::lock_guard l(m); auto [it, fresh] = all.try_emplace(utf8(g.root())); if (fresh) try { auto w = g.wad("r_lang_en"); for (auto& e : w->entries()) if (e.size && e.name == "MSGS_TXT") { it->second = decodeTexts(w->data(e)); break; } } catch (const std::exception&) {} return it->second; }
/// "TankSet_Tier04" -> the label family the meshes use. Keeps older projects and scripts working.
std::string oldId(const std::string& set, bool son) { static const std::pair<std::string_view, std::string_view> fam[] = {{"TankSet_Tier", "defense"}, {"DamageSet_Tier", "offense"}, {"SpeedSet_Tier", "speed"}}; for (auto& [a, b] : fam) if (set.rfind(a, 0) == 0) return std::string(b) + set.substr(a.size());
    static const std::pair<std::string_view, std::string_view> one[] = {{"HuldraSindriSet_Tier06", "huldra"}, {"TyrSet_Tier06", "tyr"}, {"ValkyrieSet_Tier06", "valkyrie"}, {"ElementalSet_Tier06", "elemental"}, {"TravelerSet_Tier06", "traveler"}, {"Base", "base00"}, {"Bonus02", "zeus"}, {"Bonus03", "ares"}}; for (auto& [a, b] : one) if (set == a && !(son && set.rfind("Bonus", 0) == 0)) return std::string(b); std::string l = lower(set); return l; }
int rankOf(const std::string& set) { if (set.rfind("Starter", 0) == 0 || set == "Base") return 0; if (auto k = set.find("_Tier"); k != set.npos) return std::atoi(set.c_str() + k + 5) * 2 + (set.find("_NGP") != set.npos ? 7 : set.find("Tank") == 0 || set.find("Damage") == 0 || set.find("Speed") == 0 || set.find("PreOrder") == 0 ? 0 : 1); if (!set.empty() && isdigit(uint8_t(set.back()))) return set.rfind("Bonus", 0) == 0 ? 30 : set.back() - '0'; return 40; }
}
void addEquipment(const Game& g, const Wad& w, Model& m, Gear& gear) {
    gear.rest.clear(); for (auto& p : m.mesh.parts) gear.rest.push_back(p.material); const bool son = gear.slot("tunic") != nullptr, shield = gear.slots.empty() && lower(m.def.name).rfind("kratosshield", 0) == 0; if (!son && !shield && !gear.slot("shoulders")) return; const uint64_t object = shield ? nameHash("go" + m.def.name) : 0;
    std::map<uint64_t, std::vector<int>> groups; std::set<uint64_t> known; for (auto& p : m.mesh.parts) { auto h = nameHash(partLabel(m, p)); auto& v = groups[h]; if (std::find(v.begin(), v.end(), p.group) == v.end()) v.push_back(p.group); } for (auto& [h, v] : groups) known.insert(h);
    auto raw = wholeFile(g.root() / "exec" / "dc" / "pc_le" / "wad_r_perm.dcb"); if (raw.empty()) return; auto items = decodeEquipment(View{raw.data(), raw.size()}, englishTexts(g), known, object);
    struct Kind { std::string_view prefix, slot, label; }; static const Kind hero[] = {{"KratosArmorChest_", "shoulders", "Chest and shoulders"}, {"KratosArmorWrist_", "arms", "Arms"}, {"KratosArmorLegs_", "waist", "Waist"}}, boy[] = {{"SonArmor", "tunic", "Armor"}}, guard[] = {{"KratosShield_", "shield", "Shield"}};
    std::map<std::string, std::vector<MaterialVariant>> variants; auto variantOf = [&](const std::string& mat, uint64_t look) -> std::string { auto [it, fresh] = variants.try_emplace(mat); if (fresh) if (int e = w.find(mat, ResType::Material); e >= 0) it->second = decodeMaterial(w, size_t(e)).variants; for (auto& v : it->second) if (v.name == look) return v.material; return {}; };
    auto index = [&](const std::string& mat) { auto& l = m.def.materials; auto k = std::find(l.begin(), l.end(), mat); if (k == l.end()) { l.push_back(mat); return uint32_t(l.size() - 1); } return uint32_t(k - l.begin()); };
    auto build = [&](const Kind& k) { auto* slot = gear.slot(k.slot); if (!slot) return; struct Row { int rank; std::string set; GearOption o; }; std::vector<Row> rows; std::set<std::string> ids; const int had = slot->selected; const std::string was = had >= 0 ? slot->options[size_t(had)].id : "";
        for (auto& i : items) { if (i.id.rfind(k.prefix, 0) != 0 || i.id.find("_Reinforce") != i.id.npos || i.parts.empty() || i.name == "PLACEHOLDER") continue; std::string set = i.id.substr(k.prefix.size()); Row r{rankOf(set), set, {}}; r.o.id = oldId(set, son || shield); r.o.label = i.name; r.o.item = i.id; r.o.description = i.description; if (!ids.insert(r.o.id).second) continue;
            if (shield) for (size_t n = 0; n < gear.rest.size(); ++n) { if (gear.rest[n] >= m.def.materials.size()) continue; const std::string from = m.def.materials[gear.rest[n]]; if (auto to = variantOf(from, i.parts[0].look); !to.empty() && w.find(to, ResType::Material) >= 0) r.o.looks[n] = index(to); }
            if (!shield) for (auto& p : i.parts) for (int gr : groups[p.part]) { if (gear.overlays.count(gr)) continue; r.o.groups.push_back(gr); if (p.look) for (size_t n = 0; n < m.mesh.parts.size(); ++n) { auto& s = m.mesh.parts[n]; if (s.group != gr || gear.rest[n] >= m.def.materials.size()) continue; const std::string from = m.def.materials[gear.rest[n]]; if (auto to = variantOf(from, p.look); !to.empty() && w.find(to, ResType::Material) >= 0) r.o.looks[n] = index(to); } }
            std::sort(r.o.groups.begin(), r.o.groups.end()); rows.push_back(std::move(r)); }
        if (rows.empty()) return; std::sort(rows.begin(), rows.end(), [](auto& a, auto& b) { return std::tie(a.rank, a.set) < std::tie(b.rank, b.set); });
        // A "+" item that looks exactly like the one it improves adds nothing to choose from.
        slot->options.clear(); for (auto& r : rows) { bool twin = false; if (auto n = r.set.find("_NGP"); n != r.set.npos) { auto base = r.set.substr(0, n); for (auto& q : rows) if (q.set == base && q.o.groups == r.o.groups && q.o.looks == r.o.looks) twin = true; } if (!twin) slot->options.push_back(std::move(r.o)); }
        slot->label = k.label; slot->selected = slot->find(was); };
    if (shield) { gear.slots.push_back({"shield", "Shield", false, -1, {}}); build(guard[0]); auto& s = gear.slots.back(); if (s.options.empty()) gear.slots.pop_back(); else s.selected = std::max(0, s.find("01")); } else if (son) build(boy[0]); else { for (auto& k : hero) build(k); // the chains come with the arm piece
        auto* arms = gear.slot("arms"); if (arms && !arms->options.empty() && !arms->options[0].item.empty()) std::erase_if(gear.slots, [](auto& s) { return s.id == "chains"; }); }
}
}
