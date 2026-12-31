#include "resources/combat.h"
#include <algorithm>
#include <set>
namespace gf {
using json = nlohmann::json;
static float half(uint16_t h) { int e = h >> 10 & 31, m = h & 1023; float v = e == 0 ? std::ldexp(float(m), -24) : e == 31 ? (m ? NAN : INFINITY) : std::ldexp(float(m + 1024), e - 25); return h & 0x8000 ? -v : v; }
fs::path combatFile(const Game& g, const std::string& wad) { auto dir = g.root() / "exec" / "dc" / "pc_le"; auto n = lower(wad); auto p = dir / ("wad_" + n + ".dcb"); if (fs::exists(p)) return p; /* character archives carry a number their data file does not: r_heroa00 -> wad_r_heroa */ while (!n.empty() && isdigit(uint8_t(n.back()))) n.pop_back(); auto q = dir / ("wad_" + n + ".dcb"); if (fs::exists(q)) return q; throw std::runtime_error("there is no move data file for " + wad); }
DataHeap::DataHeap(const fs::path& p) {
    f_ = std::make_unique<MappedFile>(p); View v = f_->view(); View names, rel; for (size_t o = 0; o + 0x60 <= v.n;) { uint16_t g = v.at<uint16_t>(o); uint32_t s = v.at<uint32_t>(o + 4); View b = v.sub(o + 0x60, s); if (g == 12) d_ = b; else if (g == 14) names = b; else if (g == 15) rel = b; o += 0x60 + ((size_t(s) + 15) & ~size_t(15)); }
    if (!d_.n || !rel.n) throw ParseError("no data section in " + p.filename().string()); uint32_t n = rel.at<uint32_t>(0); rel.check(4, size_t(n) * 4); ptr_.reserve(n * 2); starts_.reserve(n);
    for (uint32_t i = 0; i < n; ++i) { uint32_t at = rel.at<uint32_t>(4 + 4 * size_t(i)); int64_t t = int64_t(at) + d_.at<int64_t>(at); if (t < 0 || uint64_t(t) >= d_.n) throw ParseError("pointer outside the data section"); ptr_[at] = uint32_t(t); starts_.push_back(uint32_t(t)); }
    std::sort(starts_.begin(), starts_.end()); starts_.erase(std::unique(starts_.begin(), starts_.end()), starts_.end()); if (names.n >= 4) for (uint32_t i = 0, c = names.at<uint32_t>(0); i < c; ++i) named_[names.at<uint32_t>(4 + 8 * size_t(i))] = names.str(names.at<uint32_t>(8 + 8 * size_t(i)), 128);
}
uint32_t DataHeap::sizeOf(uint32_t o) const { auto i = std::upper_bound(starts_.begin(), starts_.end(), o); return (i == starts_.end() ? uint32_t(d_.n) : *i) - o; }
std::string DataHeap::text(uint32_t o) const { auto s = d_.str(o, 200); if (s.size() < 3 || s.size() == 200) return {}; for (char c : s) if (c < 32 || c > 126) return {}; return s; }
CombatData::CombatData(const fs::path& p) : h_(p) {
    View d = h_.bytes(); std::set<uint32_t> found; auto list = [&](uint32_t at, uint32_t& base, uint32_t& n) { uint64_t c = d.at<uint64_t>(at + 8); auto t = h_.follow(at); n = uint32_t(c); base = t.value_or(0); if (!t) return c == 0 && d.at<uint64_t>(at) == 0; if (!c || c > 600 || *t + c * 8 > d.n) return false; for (uint32_t i = 0; i < n; ++i) if (!h_.isPointer(base + 8 * i)) return false; return true; };
    auto shape = [&](uint32_t o) { if (size_t(o) + 0x70 > d.n || h_.isPointer(o + 0x38) || h_.isPointer(o + 8) || h_.isPointer(o + 0x28)) return false; uint32_t b, n; return list(o, b, n) && list(o + 0x10, b, n) && list(o + 0x20, b, n); };
    for (uint32_t o : h_.starts()) { if (!h_.isPointer(o) || !h_.isPointer(o + 0x20) || !shape(o)) continue; found.insert(o); }
    // Moves without events or without transitions are only trusted when a known move leads to them.
    std::vector<uint32_t> todo(found.begin(), found.end()); while (!todo.empty()) { uint32_t o = todo.back(); todo.pop_back(); Move m; m.offset = o; m.act = d.at<uint64_t>(o + 0x38); m.act2 = d.at<uint64_t>(o + 0x40); uint32_t b, n; list(o, b, n);
        for (uint32_t i = 0; i < n; ++i) { MoveLink l; l.offset = *h_.follow(b + 8 * i); l.size = h_.sizeOf(l.offset); if (l.size < 0x10) continue; l.target = h_.follow(l.offset); l.open = half(d.at<uint16_t>(l.offset + 8)); l.close = half(d.at<uint16_t>(l.offset + 10)); l.kind = d.at<uint32_t>(l.offset + 12); if (l.kind == 13 && l.size >= 0x18) l.shared = h_.follow(l.offset + 0x10); if (l.target) { if (!found.count(*l.target) && shape(*l.target)) { found.insert(*l.target); todo.push_back(*l.target); } } m.links.push_back(l); }
        list(o + 0x20, b, n); for (uint32_t i = 0; i < n; ++i) { MoveEvent e; e.offset = *h_.follow(b + 8 * i); e.size = h_.sizeOf(e.offset); if (e.size < 8) continue; e.type = d.at<uint16_t>(e.offset); e.flags = d.at<uint16_t>(e.offset + 2); e.start = half(d.at<uint16_t>(e.offset + 4)); e.end = half(d.at<uint16_t>(e.offset + 6)); if (e.type == 0x1d && e.size >= 0x18) e.cls = d.at<uint64_t>(e.offset + 16); for (uint32_t k = 8; k + 8 <= e.size; k += 8) if (auto t = h_.follow(e.offset + k)) if (auto s = h_.text(*t); !s.empty()) e.texts.push_back(s); m.events.push_back(std::move(e)); }
        moves_.push_back(std::move(m)); }
    std::sort(moves_.begin(), moves_.end(), [](const Move& a, const Move& b) { return a.offset < b.offset; }); for (size_t i = 0; i < moves_.size(); ++i) by_[moves_[i].offset] = i;
}
const Move* CombatData::at(uint32_t o) const { auto i = by_.find(o); return i == by_.end() ? nullptr : &moves_[i->second]; }
CombatData::Meaning CombatData::meaning(const MoveEvent& e) {
    auto has = [&](const char* s) { for (auto& t : e.texts) if (t.rfind(s, 0) == 0) return true; return false; };
    if (has("LuaHook")) return {"script hook", "confirmed"}; if (has("Quest_")) return {"quest counter", "confirmed"}; if ((e.type & 0xff) == 0x24) return {"script or quest call", "likely"}; if (e.type == 0x11) return {"sound", has("SND") ? "confirmed" : "likely"}; if (e.type == 0x13) return {"looping sound", has("SND") ? "confirmed" : "likely"};
    // Type names are stored only as hashes. These two occur in 60% / 31% of Kratos attacks and 4% / 1% of other moves (research/probe/dc8.py).
    auto h = hex64(e.cls); if (h == "5D7D99A616A5798F") return {"attack setup (candidate)", "statistical"}; if (h == "BB40116D50729C53") return {"attack window (candidate)", "statistical"}; if (e.type == 0x2d) return {"attack phase (candidate)", "statistical"};
    return {"", "unknown"};
}
json CombatData::toJson(const std::vector<Act>& acts, const std::function<bool(const Move&, const std::string&)>& keep, bool raw) const {
    std::unordered_map<uint64_t, std::string> names; std::unordered_map<uint64_t, float> length; for (auto& a : acts) { names[a.hash] = a.name; float d = 0; for (auto& c : a.clips) d = std::max(d, c.duration); length[a.hash] = d; } auto nameOf = [&](uint64_t h) { auto i = names.find(h); return i == names.end() ? std::string() : i->second; }; auto id = [](uint32_t o) { char b[24]; snprintf(b, sizeof b, "move_%x", o); return std::string(b); }; auto hx = [](uint32_t o) { char b[16]; snprintf(b, sizeof b, "0x%x", o); return std::string(b); };
    View d = h_.bytes(); json out{{"schema", "godforge.combat/1"}, {"timeUnit", "fraction of the animation, 0 to 1"}, {"moves", json::array()}, {"objects", json::object()}}; std::set<uint32_t> pool; std::vector<uint32_t> todo; auto refer = [&](uint32_t o) { if (raw && !by_.count(o) && pool.insert(o).second) todo.push_back(o); };
    for (auto& m : moves_) { auto act = nameOf(m.act); if (!keep(m, act)) continue; float len = length.count(m.act) ? length[m.act] : 0; json j{{"id", id(m.offset)}, {"animation", act}, {"animationHash", hex64(m.act)}, {"variantHash", hex64(m.act2)}}; if (len > 0) j["seconds"] = len; json ls = json::array(), es = json::array();
        for (auto& l : m.links) { json q{{"object", hx(l.offset)}, {"from", l.open}, {"to", l.close}, {"kind", l.kind}}; if (l.target) { q["target"] = id(*l.target); if (auto* t = at(*l.target)) if (auto n = nameOf(t->act); !n.empty()) q["targetAnimation"] = n; } if (l.shared) q["sharedGroup"] = hx(*l.shared); refer(l.offset); ls.push_back(q); }
        for (auto& e : m.events) { auto w = meaning(e); json q{{"object", hx(e.offset)}, {"from", e.start}, {"to", e.end}, {"type", e.type}, {"flags", e.flags}}; if (e.cls) q["class"] = hex64(e.cls); if (*w.name) q["meaning"] = w.name; q["evidence"] = w.evidence; if (!e.texts.empty()) q["names"] = e.texts; refer(e.offset); es.push_back(q); }
        j["transitions"] = ls; j["events"] = es; if (raw) refer(m.offset); out["moves"].push_back(j); }
    // Every object reachable without passing through another move is kept byte for byte, with its pointers listed.
    for (size_t i = 0; i < todo.size(); ++i) { uint32_t o = todo[i], n = h_.sizeOf(o); static const char* H = "0123456789abcdef"; std::string s; for (uint32_t k = 0; k < n; ++k) { uint8_t b = d.at<uint8_t>(o + k); s += H[b >> 4]; s += H[b & 15]; } json p = json::object(); for (uint32_t k = 0; k + 8 <= n; ++k) if (auto t = h_.follow(o + k)) { bool mv = by_.count(*t) != 0; p[std::to_string(k)] = mv ? id(*t) : hx(*t); if (!mv && todo.size() < 400000) refer(*t); } json q{{"hex", s}}; if (!p.empty()) q["pointers"] = p; if (auto t = h_.text(o); !t.empty()) q["text"] = t; if (auto it = h_.named().find(o); it != h_.named().end()) q["name"] = it->second; out["objects"][hx(o)] = std::move(q); }
    return out;
}
}
