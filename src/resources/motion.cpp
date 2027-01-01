#include "resources/motion.h"
#include "resources/animation.h"
#include "resources/items.h"
#include <algorithm>
#include <cmath>
namespace gf {
float ValueTrack::at(size_t k, float t) const {
    const float f = std::clamp(t / frameTime - float(lead), 0.f, float(frames - 1)); const size_t a = size_t(f), b = std::min<size_t>(a + 1, frames - 1); const float x = values[a * floats.size() + k], y = values[b * floats.size() + k]; return x + (y - x) * (f - float(a));
}
MaterialMotion decodeMotion(View d) {
    MaterialMotion m; if (d.at<uint32_t>(0) != 0x10000002) throw ParseError("unknown animation package version"); const uint32_t types = d.at<uint16_t>(0x30); const size_t table = size_t(d.at<uint64_t>(0x40)); uint32_t total = 0;
    for (uint32_t i = 0; i < types; ++i) { const size_t e = table + 16 * size_t(i); if (d.at<uint32_t>(e) != 9) continue; const size_t o = size_t(d.at<uint64_t>(e + 8)); const uint32_t n = d.at<uint32_t>(o + 4); if (n > 4096) throw ParseError("implausible number of animated values"); for (uint32_t k = 0; k < n; ++k) { const size_t q = o + 8 + 20 * size_t(k); m.targets.push_back({d.at<uint64_t>(q), d.at<uint64_t>(q + 8), d.at<uint16_t>(q + 16), d.at<uint16_t>(q + 18)}); total = std::max(total, m.targets.back().first + m.targets.back().count); } break; }
    if (m.targets.empty()) return m;
    for (auto& a : parseActs(d, View{})) { if (a.name != "default" || a.streamed || !a.error.empty()) continue;
        for (auto& c : a.clips) for (auto& s : c.states) { if (s.type != 9 || s.stride != 4) continue; if (s.count > 1024 || !(s.frameTime > 0)) throw ParseError("implausible value track"); m.seconds = std::max(m.seconds, c.duration);
            for (uint32_t i = 0; i < s.count; ++i) { const size_t h = size_t(c.block + s.offset) + 16 * size_t(i); ValueTrack t; t.frameTime = s.frameTime; const uint16_t id = d.at<uint16_t>(h), flags = d.at<uint16_t>(h + 2); t.frames = d.at<uint16_t>(h + 8); t.lead = d.at<uint16_t>(h + 10); t.tail = d.at<uint16_t>(h + 12); size_t q = h + d.at<uint16_t>(h + 14); if (!t.frames) throw ParseError("empty value track");
                if (flags & 2) { const uint32_t words = d.at<uint8_t>(q), n = d.at<uint8_t>(q + 1); for (uint32_t b = 0; b < 16 * words; ++b) if (d.at<uint16_t>(q + 4 + 2 * size_t(b / 16)) >> (b % 16) & 1) t.floats.push_back(id + b); if (t.floats.size() != n) throw ParseError("value track names a different number of values"); q += 4 + 4 * size_t((words + 1) / 2); } else t.floats.push_back(id);
                for (auto f : t.floats) if (f >= total) throw ParseError("value track outside its table"); const size_t n = t.floats.size() * t.frames; d.check(q, 4 * n); t.values.resize(n); for (size_t k = 0; k < n; ++k) { t.values[k] = d.at<float>(q + 4 * k); if (!std::isfinite(t.values[k])) throw ParseError("value track is not a number"); } m.tracks.push_back(std::move(t)); } }
        break; }
    return m;
}

std::map<uint64_t, size_t> motionPackages(const Wad& w) { std::map<uint64_t, size_t> r; auto& E = w.entries(); for (size_t i = 0; i < E.size(); ++i) if (E[i].is(ResType::Anim) && E[i].size && E[i].name.rfind("ANM_", 0) == 0) r.emplace(nameHash(std::string_view(E[i].name).substr(4)), i); return r; }
size_t MaterialMotion::apply(const Material& m, std::vector<uint8_t>& c, float time) const {
    if (tracks.empty() || seconds <= 0) return 0; const float t = std::fmod(std::max(0.f, time), seconds); size_t hit = 0;
    for (auto& g : targets) { float v[5]; bool set[5] = {}; const bool place = g.count == 4 || g.count == 5; if (g.count > 5) continue; for (auto& k : tracks) for (size_t i = 0; i < k.floats.size(); ++i) if (k.floats[i] >= g.first && k.floats[i] < g.first + g.count) { v[k.floats[i] - g.first] = k.at(i, t); set[k.floats[i] - g.first] = true; } if (std::none_of(set, set + 5, [](bool b) { return b; })) continue;
        for (auto& p : m.params) { if (p.name != g.name || p.layer != g.layer) continue; const int kind = p.type & 7; const size_t o = p.offset; auto get = [&](size_t at) { float f; memcpy(&f, &c[at], 4); return f; }; auto put = [&](size_t at, float f) { memcpy(&c[at], &f, 4); };
            if (g.count == 1 && kind == 1 && p.size != 8 && o + 4 <= c.size()) { put(o, v[0]); ++hit; }
            else if (place && kind == 4 && o + 28 <= c.size()) { // two rows x y move, applied after the placement the material was made with
                float r[6] = {get(o), get(o + 4), get(o + 8), get(o + 16), get(o + 20), get(o + 24)}; if (set[4]) { const float cs = std::cos(v[4]), sn = std::sin(v[4]); for (int k = 0; k < 3; ++k) { const float x = r[k] - (k == 2 ? .5f : 0), y = r[3 + k] - (k == 2 ? .5f : 0); r[k] = cs * x + sn * y + (k == 2 ? .5f : 0); r[3 + k] = -sn * x + cs * y + (k == 2 ? .5f : 0); } }
                for (int k = 0; k < 3; ++k) { if (set[0]) r[k] *= v[0]; if (set[1]) r[3 + k] *= v[1]; } if (set[2]) r[2] += v[2]; if (set[3]) r[5] += v[3]; for (int k = 0; k < 3; ++k) { put(o + 4 * size_t(k), r[k]); put(o + 16 + 4 * size_t(k), r[3 + k]); } ++hit; } } }
    return hit;
}
}
