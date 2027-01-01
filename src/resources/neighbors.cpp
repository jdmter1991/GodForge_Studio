#include "resources/neighbors.h"
#include "resources/items.h"
#include <algorithm>
#include <map>
namespace gf {
LoadTable decodeLoadTable(View d) {
    if (d.str(0x88, 64) != "DC_gbl_wadloadtable") throw ParseError("not the table of areas loaded together"); LoadTable t;
    auto at = [&](size_t field) { const uint64_t o = d.at<uint64_t>(field); if (o > d.n || field + o >= d.n) throw ParseError("loading table points outside the file"); return field + size_t(o); }; // counted from the field itself
    auto read = [&](size_t head, size_t keys, std::vector<LoadRow>& out) { const size_t row = at(head); const uint64_t n = d.at<uint64_t>(head + 8), size = 8 * keys + 16; if (n > d.n / size) throw ParseError("loading table is too long");
        for (size_t i = 0; i < n; ++i) { const size_t r = row + i * size; LoadRow x; x.area = d.at<uint64_t>(r); for (size_t k = 1; k < keys; ++k) x.when[k - 1] = d.at<uint64_t>(r + 8 * k); const uint64_t m = d.at<uint64_t>(r + 8 * keys + 8); if (m > 256) throw ParseError("loading row is too long"); if (m) { const size_t list = at(r + 8 * keys); for (size_t k = 0; k < m; ++k) x.archives.push_back(d.str(at(list + 8 * k), 128)); } out.push_back(std::move(x)); } };
    read(0xD0, 2, t.areas); read(0xE0, 3, t.zones); return t;
}
/// Archives with an area's own ground and walls: three digits after the region letters, and no word for anything else.
static bool isArea(const std::string& n) { size_t k = 0; while (k < n.size() && n[k] >= 'a' && n[k] <= 'z') ++k; if (!k || n.compare(0, 3, "gbl") == 0 || k + 4 > n.size() || n[k + 3] != '_') return false; for (size_t i = k; i < k + 3; ++i) if (n[i] < '0' || n[i] > '9') return false; for (auto* w : {"sound", "_sky", "_light", "lights", "_global", "cine", "_ai_", "_ai0", "_cs"}) if (n.find(w) != n.npos) return false; if (n.size() > 3 && n.compare(n.size() - 3, 3, "_ai") == 0) return false; if (const char* c = n.c_str() + k + 3; c[0] == '_' && c[1] == 'c' && (c[2] == '_' || (c[2] >= '0' && c[2] <= '9'))) return false; return true; }
std::vector<Neighbor> neighbors(const LoadTable& t, const std::vector<std::string>& archives, const std::string& wad) {
    std::map<std::string, std::string> real; for (auto& a : archives) real[lower(a)] = a; std::map<std::string, Neighbor::Kind> found; const auto self = lower(wad); const auto key = nameHash(self);
    for (auto* rows : {&t.areas, &t.zones}) for (auto& r : *rows) if (r.area == key) for (auto n : r.archives) { n = lower(n); auto kind = rows == &t.areas ? Neighbor::Always : Neighbor::OnTheWay; if (!n.empty() && n[0] == '~') { n.erase(0, 1); kind = Neighbor::MayStay; } if (n == self || !isArea(n) || !real.count(n)) continue; auto [i, fresh] = found.try_emplace(n, kind); if (!fresh) i->second = std::min(i->second, kind); }
    std::vector<Neighbor> v; for (auto& [n, k] : found) v.push_back({real[n], k}); std::stable_sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.kind < b.kind; }); return v;
}
std::vector<Neighbor> neighbors(const Game& g, const std::string& wad) { auto p = g.root() / "exec" / "dc" / "pc_le" / "gbl_wadloadtable.dcb"; if (!fs::exists(p)) return {}; MappedFile f(p); return neighbors(decodeLoadTable(f.view()), g.wadNames(), wad); }
}
