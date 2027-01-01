#include "resources/animation.h"
#include <algorithm>
#include <bit>
namespace gf {
namespace {
constexpr float kHalfSqrt2 = 0.70710678f;
float bitsToFloat(uint64_t v) { return std::bit_cast<float>(uint32_t(v)); }
float halfToFloat(uint16_t h) { uint32_t s = uint32_t(h & 0x8000) << 16, e = (h >> 10) & 31, m = h & 1023; if (!e) return (s ? -1.f : 1.f) * float(m) * std::ldexp(1.f, -24); return std::bit_cast<float>(s | ((e == 31 ? 255u : e + 112u) << 23) | (m << 13)); }
/// Big-endian bit field of up to 32 bits.
uint32_t field(View b, size_t bit, uint32_t n) { if (!n) return 0; if (n > 32) throw ParseError("bit field too wide"); uint64_t v = 0; size_t o = bit >> 3, e = (bit + n + 7) >> 3; b.check(o, e - o); for (size_t i = o; i < e; ++i) v = v << 8 | b.p[i]; return uint32_t(v >> (e * 8 - bit - n)) & uint32_t(n == 32 ? ~0u : (1u << n) - 1); }
/// 32-bit component c of a raw n-component value, stored as one big-endian integer (last component first).
float rawFloat(View b, size_t bit, int n, int c) { return bitsToFloat(field(b, bit + 32 * size_t(n - 1 - c), 32)); }
Quat qmul(Quat a, Quat b) { return {a.w * b.x + b.w * a.x + a.y * b.z - a.z * b.y, a.w * b.y + b.w * a.y + a.z * b.x - a.x * b.z, a.w * b.z + b.w * a.z + a.x * b.y - a.y * b.x, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z}; }
Quat qexp(V3 v) { float n = len(v), s = n < 1e-7f ? 1 : std::sin(n) / n; return {v.x * s, v.y * s, v.z * s, std::cos(n)}; }
Quat smallest3(float a, float b, float c, uint32_t idx) { static constexpr uint8_t sh[4][4] = {{3, 1, 2, 0}, {0, 3, 2, 1}, {0, 1, 3, 2}, {0, 1, 2, 3}}; float v[4] = {a, b, c, std::sqrt(std::max(0.f, 1 - a * a - b * b - c * c))}; auto s = sh[idx & 3]; return {v[s[0]], v[s[1]], v[s[2]], v[s[3]]}; }
size_t r8(size_t n) { return (n + 7) & ~size_t(7); }
// Smallest-three components are centred: the midpoint code is exactly zero, so a constant-zero component can be stored in one bit.
float dequant(uint32_t v, uint32_t bits) { if (!bits) return 0; float mid = float(1ull << (bits - 1)); return (float(v) - mid) / mid * kHalfSqrt2; }
float dequantLinear(uint32_t v, uint32_t bits) { return float(v) * (2 * kHalfSqrt2) / float((1ull << bits) - 1) - kHalfSqrt2; }
}
SkinClip::SkinClip(View p) {
    if (p.at<uint32_t>(0) != 0x41430104) throw ParseError("not a skinning clip"); uint32_t size = p.at<uint32_t>(8); b_ = p.sub(0, size); hash_ = b_.at<uint32_t>(4); uint32_t ng = b_.at<uint16_t>(12), tab = b_.at<uint32_t>(0x14); fps_ = b_.at<float>(0x1C); enc_ = b_.at<uint16_t>(0x20); nf_ = b_.at<uint16_t>(0x22); tol_ = b_.at<float>(0x24);
    if (!nf_ && fps_ == 0) { nf_ = 1; fps_ = 30; return; } // intentionally empty: only effect channels move, the skeleton keeps the rig defaults
    if (!nf_ || !(fps_ > 0) || fps_ > 1000 || ng > 512) throw ParseError("implausible clip header");
    for (uint32_t i = 0; i < ng; ++i) { size_t e = tab + 16 * size_t(i); Group g{b_.at<uint32_t>(e), b_.at<uint32_t>(e + 8), b_.at<uint32_t>(e + 12), b_.at<uint8_t>(e + 6), b_.at<uint8_t>(e + 7), {}, {}};
        if (enc_ & 0x20) { size_t words = (nf_ + 31) / 32; for (uint32_t f = 0; f < nf_; ++f) if (b_.at<uint8_t>(g.seg + f / 8) >> (7 - f % 8) & 1) g.keys.push_back(uint16_t(f));
            if (g.keys.size() != size_t(g.n) + 1) throw ParseError("segment bitmap has " + std::to_string(g.keys.size()) + " keys for " + std::to_string(g.n) + " segments");
            size_t o = g.seg + words * 4 + ((6 * ((nf_ + 127) / 128) + 3) & ~3u); for (uint32_t k = 0; k <= g.n; ++k) g.offs.push_back(b_.at<uint32_t>(o + 4 * k)); }
        g_.push_back(std::move(g)); }
}
uint32_t SkinClip::channels() const { uint32_t n = 0; for (auto& g : g_) n += g.joints; return n; }
std::map<uint8_t, uint32_t> SkinClip::opcodes() const { std::map<uint8_t, uint32_t> r; for (auto& g : g_) for (size_t o = g.off;;) { uint16_t h = b_.at<uint16_t>(o); if (!(h & 255)) break; ++r[uint8_t(h)]; o += 2 + 2 * size_t(h >> 8); } return r; }
void SkinClip::find(const Group& g, float frame, size_t base, const uint16_t* p, std::vector<Item>& out) const {
    uint32_t n = p[0] & 0x7FF; bool perItem = p[0] >> 15; out.assign(n, {}); size_t wid = base + p[2];
    if (enc_ & 0x20) {
        size_t k = 0; while (k + 2 < g.keys.size() && frame >= g.keys[k + 1]) ++k;
        float lt = frame - g.keys[k]; size_t seg = g.offs[k]; uint16_t w0 = b_.at<uint16_t>(seg + p[4]), w1 = b_.at<uint16_t>(seg + p[4] + 2); size_t nb = (w0 & 3) + 1, bp = seg + (w0 & 0xFFFC), bit = (bp + w1) * 8;
        for (uint32_t i = 0; i < n; ++i, bp += nb) { uint32_t w = b_.at<uint8_t>(wid + (perItem ? i : 0)); if (!w) continue; uint32_t m = 0; for (size_t j = 0; j < 4; ++j) m = m << 8 | (j < nb ? b_.at<uint8_t>(bp + j) : 0);
            // bit j set => a key at local frame j+1; frame 0 always has a key
            uint32_t total = std::popcount(m), idx = 0; float f0 = 0, f1 = 0; bool next = false; for (uint32_t j = 0; j < 32; ++j) if (m >> (31 - j) & 1) { if (float(j + 1) <= lt) { ++idx; f0 = float(j + 1); } else { f1 = float(j + 1); next = true; break; } }
            out[i] = {bit + size_t(idx) * w, bit + size_t(next ? idx + 1 : idx) * w, next ? (lt - f0) / (f1 - f0) : 0}; bit += size_t(w) * (total + 1); }
    } else { uint32_t f = std::min(uint32_t(frame), nf_ - 1), f2 = std::min(f + 1, nf_ - 1); size_t a = (size_t(g.seg) + size_t(f) * g.n + p[4]) * 8, b = (size_t(g.seg) + size_t(f2) * g.n + p[4]) * 8; for (uint32_t i = 0; i < n; ++i) { uint32_t w = b_.at<uint8_t>(wid + (perItem ? i : 0)); out[i] = {a, b, frame - float(f)}; a += w; b += w; } }
}
void SkinClip::sample(float frame, const RigLayout& rig, AnimPose& out) const {
    if (hash_ != rig.hash) throw ParseError("clip was authored for a different rig layout (" + hex64(hash_) + ")"); if (channels() != rig.channelCount) throw ParseError("clip channel count differs from the rig");
    frame = std::clamp(frame, 0.f, float(nf_ - 1)); out.channels = rig.defaults; out.floats = rig.floatDefaults; size_t first = 0, firstF = 0; std::vector<Item> ik, fk; struct Val { float v[2][4]{}; float t = 0; }; std::vector<Val> T;
    for (auto& g : g_) { size_t end = size_t(g.joints) * 48; T.clear();
        auto slot = [&](size_t a, bool quat) -> float* { if (a == end) return nullptr; size_t c = a % 48; if (a > end || (quat ? c != 16 : (c != 0 && c != 32))) throw ParseError("bad channel address"); auto& j = out.channels.at(first + a / 48); return quat ? &j.rot.x : c ? &j.pos.x : &j.scale.x; };
        auto need = [&](size_t n) { if (T.size() < n) T.resize(n); };
        for (size_t o = g.off;;) { uint16_t h = b_.at<uint16_t>(o); uint8_t op = uint8_t(h), np = uint8_t(h >> 8); if (!op) break; uint16_t p[8]{}; if (np > 8) throw ParseError("clip command has too many parameters"); for (int i = 0; i < np; ++i) p[i] = b_.at<uint16_t>(o + 2 + 2 * i); o += 2 + 2 * size_t(np);
            uint32_t n = p[0] & 0x7FF; size_t base = g.off, tab = base + p[2], src = p[3] / 32;
            switch (op) {
            case 0x15: case 0x16: case 0x17: case 0x18: { size_t q = tab + 2 * r8(n); for (uint32_t i = 0; i < n; ++i) { float* d = slot(b_.at<uint16_t>(tab + 2 * i), op >= 0x17); if (!d) continue;
                if (op == 0x15) for (int c = 0; c < 3; ++c) d[c] = b_.at<float>(q + 12 * i + 4 * c); else if (op == 0x16) for (int c = 0; c < 3; ++c) d[c] = halfToFloat(b_.at<uint16_t>(q + 6 * i + 2 * c)); else if (op == 0x17) for (int c = 0; c < 4; ++c) d[c] = b_.at<float>(q + 16 * i + 4 * c);
                else { uint32_t lo = b_.at<uint32_t>(q + 6 * i), hi = b_.at<uint16_t>(q + 6 * i + 4); Quat r = smallest3(dequantLinear(hi, 16), dequantLinear(lo >> 17, 15), dequantLinear(lo >> 2 & 0x7FFF, 15), lo); memcpy(d, &r, 16); } } break; }
            case 0x19: { size_t q = tab + 2 * r8(n); for (uint32_t i = 0; i < n; ++i) { size_t a = b_.at<uint16_t>(tab + 2 * i) / 4; if (a < g.floats) out.floats.at(firstF + a) = b_.at<float>(q + 4 * i); } break; }
            case 0x0B: case 0x0D: { find(g, frame, base, p, ik); need(src + n); for (uint32_t i = 0; i < n; ++i) { auto& v = T[src + i]; v.t = ik[i].t; uint32_t w = b_.at<uint8_t>(base + p[2] + (p[0] >> 15 ? i : 0)); int c = w == 96 ? 3 : w == 128 ? 4 : 0; for (int k = 0; k < 2; ++k) for (int j = 0; j < c; ++j) v.v[k][j] = rawFloat(b_, k ? ik[i].b : ik[i].a, c, j); } break; }
            case 0x0C: case 0x0E: find(g, frame, base, p, fk); for (uint32_t i = 0; i < n; ++i) { uint32_t w = b_.at<uint8_t>(base + p[2] + (p[0] >> 15 ? i : 0)); if (w != 32 && w != 0) throw ParseError("float channel width " + std::to_string(w)); } break;
            case 0x1A: need(src + n); for (uint32_t i = 0; i < n; ++i) for (int k = 0; k < 2; ++k) for (int c = 0; c < 3; ++c) T[src + i].v[k][c] = halfToFloat(uint16_t(field(b_, (k ? ik.at(src + i).b : ik.at(src + i).a) + 16 * size_t(2 - c), 16))); break;
            case 0x1B: case 0x1C: { size_t wq = tab + (op == 0x1B ? 16 * size_t(n) : 0); need(src + n); float prev[2][3]{}; for (uint32_t i = 0; i < n; ++i) { size_t wr = wq + (p[0] >> 15 ? 4 * size_t(i) : 0); uint8_t B[4]; for (int c = 0; c < 4; ++c) B[c] = b_.at<uint8_t>(wr + c); uint32_t wx = B[0] & 63, wy = B[1] & 63, wz = B[3] & 63; uint32_t sel[3] = {uint32_t(B[0] >> 6), uint32_t(B[1] >> 6), uint32_t(B[3] >> 6)}; float sc[3]{}, bi[3]{};
                if (op == 0x1B) { uint64_t lo = b_.at<uint64_t>(tab + 16 * i), hi = b_.at<uint64_t>(tab + 16 * i + 8); sc[0] = bitsToFloat(lo >> 33 & 0x7FFFFE00); sc[1] = bitsToFloat(lo >> 11 & 0x7FFFFC00); sc[2] = bitsToFloat(lo << 10 & 0x7FFFFC00); bi[0] = bitsToFloat(hi >> 32 & 0xFFFFFC00); bi[1] = bitsToFloat(hi >> 10 & 0xFFFFF800); bi[2] = bitsToFloat(hi << 11); }
                for (int k = 0; k < 2; ++k) { size_t bo = k ? ik.at(src + i).b : ik.at(src + i).a; uint32_t r[3] = {field(b_, bo, wx), field(b_, bo + wx, wy), field(b_, bo + wx + wy, wz)}; float* d = T[src + i].v[k];
                    if (op == 0x1B) { float t[3]; for (int c = 0; c < 3; ++c) t[c] = float(r[c]) * sc[c] + bi[c] + (sel[c] ? prev[k][sel[c] - 1] : 0); memcpy(prev[k], t, 12); memcpy(d, t, 12); }
                    else { Quat q = smallest3(dequant(r[0], wx), dequant(r[1], wy), dequant(r[2], wz), field(b_, bo + wx + wy + wz, 2)); memcpy(d, &q, 16); } } } break; }
            case 0x1D: case 0x1E: for (uint32_t i = 0; i < n; ++i) { size_t row = tab + 16 * size_t(op == 0x1D ? i / 2 : i); auto rd = [&](int lane) { float c[4]; for (int j = 0; j < 4; ++j) c[j] = float(b_.at<int16_t>(row + 4 * j + 2 * lane)) / 32768.f; return Quat{c[0], c[1], c[2], c[3]}; };
                for (int k = 0; k < 2; ++k) { float* d = T.at(src + i).v[k]; Quat e = qexp({d[0], d[1], d[2]}), q = op == 0x1D ? qmul(rd(i & 1), e) : qmul(qmul(rd(0), e), rd(1)); memcpy(d, &q, 16); } } break;
            case 0x0F: case 0x12: for (uint32_t i = 0; i < n; ++i) if (float* d = slot(b_.at<uint16_t>(tab + 2 * i), false)) { auto& v = T.at(src + i); for (int c = 0; c < 3; ++c) d[c] = v.v[0][c] + (v.v[1][c] - v.v[0][c]) * v.t; } break;
            case 0x10: case 0x13: for (uint32_t i = 0; i < n; ++i) if (float* d = slot(b_.at<uint16_t>(tab + 2 * i), true)) { auto& v = T.at(src + i); Quat a, b; memcpy(&a, v.v[0], 16); memcpy(&b, v.v[1], 16); Quat r = slerp(a, b, v.t); float l = std::sqrt(r.x * r.x + r.y * r.y + r.z * r.z + r.w * r.w); if (l > 0) r = {r.x / l, r.y / l, r.z / l, r.w / l}; memcpy(d, &r, 16); } break;
            case 0x11: case 0x14: for (uint32_t i = 0; i < n; ++i) { size_t a = b_.at<uint16_t>(tab + 2 * i) / 4; if (a >= g.floats) continue; float x = rawFloat(b_, fk.at(i).a, 1, 0), y = rawFloat(b_, fk.at(i).b, 1, 0); out.floats.at(firstF + a) = x + (y - x) * fk[i].t; } break;
            default: throw ParseError("unsupported clip opcode " + std::to_string(op)); } }
        first += g.joints; firstF += g.floats; }
}
RigLayout decodeRigLayout(View d, const Skeleton& sk) {
    uint64_t types = d.at<uint64_t>(0x40); uint32_t nTypes = d.at<uint16_t>(0x30); size_t b = 0; for (uint32_t i = 0; i < nTypes; ++i) if (d.at<uint32_t>(size_t(types) + 32 * i) == 0 && d.at<uint16_t>(size_t(types) + 32 * i + 4)) { size_t o = size_t(d.at<uint64_t>(size_t(types) + 32 * i + 8)); b = o + d.at<uint32_t>(o); break; }
    if (!b || d.at<uint32_t>(b) != 0x41480106) throw ParseError("animation package has no rig layout"); RigLayout r; r.hash = d.at<uint32_t>(b + 4); r.jointCount = d.at<uint16_t>(b + 0x10); r.channelCount = d.at<uint16_t>(b + 0x12); r.floatCount = d.at<uint16_t>(b + 0x14); uint32_t ns = d.at<uint8_t>(b + 0x16);
    if (r.jointCount != sk.bones.size()) throw ParseError("rig layout has " + std::to_string(r.jointCount) + " joints, skeleton has " + std::to_string(sk.bones.size()));
    size_t def = b + d.at<uint32_t>(b + 0x20), fl = b + d.at<uint32_t>(b + 0x24), seg = b + d.at<uint32_t>(b + 0x2C);
    for (uint32_t i = 0; i < r.channelCount; ++i) { JointPose j; j.scale = d.at<V3>(def + 48 * i); j.rot = d.at<Quat>(def + 48 * i + 16); j.pos = d.at<V3>(def + 48 * i + 32); r.defaults.push_back(j); } for (uint32_t i = 0; i < r.floatCount; ++i) r.floatDefaults.push_back(d.at<float>(fl + 4 * i));
    uint32_t ch = 0; for (uint32_t i = 0; i < ns; ++i) { uint32_t fj = d.at<uint16_t>(seg + 32 * i), nj = d.at<uint16_t>(seg + 32 * i + 0x10), nc = d.at<uint16_t>(seg + 32 * i + 0x12); if (nc > nj || fj + nj > r.jointCount) throw ParseError("bad rig segment"); r.segments.push_back({fj, nj, ch, nc}); ch += nc; } if (ch != r.channelCount) throw ParseError("rig segments do not cover all channels");
    // Channels follow joint order inside each segment; joints evaluated by runtime constraints are omitted. The omitted ones are recovered by a
    // minimum-cost monotone alignment between the channel default transforms and the skeleton's local bind matrices.
    auto cost = [&](uint32_t c, uint32_t j) { auto& x = r.defaults[c]; M44 a = compose(x.pos, x.rot, x.scale), &l = const_cast<M44&>(sk.bones[j].local); float e = 0; for (int y = 0; y < 4; ++y) for (int z = 0; z < 3; ++z) e = std::max(e, std::fabs(a.m[y][z] - l.m[y][z])); return std::min(e, 1.f); };
    for (auto& s : r.segments) { uint32_t n = s.joints, m = s.channels, k = n - m; std::vector<std::vector<float>> F(n + 1, std::vector<float>(k + 1, 1e9f)); std::vector<std::vector<uint8_t>> skip(n + 1, std::vector<uint8_t>(k + 1)); F[0][0] = 0; // F[x][y]: x joints consumed, y of them skipped
        for (uint32_t x = 1; x <= n; ++x) for (uint32_t y = 0; y <= std::min(k, x); ++y) { float take = x - y >= 1 && x - y <= m ? F[x - 1][y] + cost(s.firstChannel + x - y - 1, s.firstJoint + x - 1) : 1e9f, drop = y ? F[x - 1][y - 1] + .001f : 1e9f; F[x][y] = std::min(take, drop); skip[x][y] = drop < take; }
        std::vector<int> map(m); uint32_t y = k; for (uint32_t x = n; x; --x) if (skip[x][y]) { r.drivenJoints.push_back(int(s.firstJoint + x - 1)); --y; } else { map[x - y - 1] = int(s.firstJoint + x - 1); r.worstMatch = std::max(r.worstMatch, cost(s.firstChannel + x - y - 1, s.firstJoint + x - 1)); } r.animToJoint.insert(r.animToJoint.end(), map.begin(), map.end()); }
    std::sort(r.drivenJoints.begin(), r.drivenJoints.end()); return r;
}
std::vector<std::string> AnimPackage::list(const Wad& w) { std::vector<std::string> r; for (auto& e : w.entries()) if (e.is(ResType::Anim) && e.size) r.push_back(e.name); return r; }
std::vector<Act> parseActs(View d, View as) {
    if (d.at<uint32_t>(0) != 0x10000002) throw ParseError("unknown animation package version"); std::vector<Act> out; uint32_t n = d.at<uint16_t>(0x32); for (uint32_t i = 0; i < n; ++i) { Act a; try { size_t o = size_t(d.at<uint64_t>(0x48 + 8 * size_t(i))); uint32_t kind = d.at<uint32_t>(o + 0x10); if (kind != 4 && kind != 5) continue; a.name = d.str(o + 0x28, 0x38); a.hash = d.at<uint64_t>(o + 0x20); a.streamed = kind == 5; a.offset = a.streamed ? d.at<uint32_t>(o + 0x18) : o; a.size = d.at<uint32_t>(o + 0x1C); if (a.streamed && !as.n) throw ParseError("streamed animation file is missing"); View c = a.streamed ? as : d; size_t b = size_t(a.offset);
            if (a.streamed && c.str(b + 0x28, 0x38) != a.name) throw ParseError("streamed act name mismatch"); a.flags = c.at<uint32_t>(b + 0x6C); uint32_t nc = c.at<uint32_t>(b + 0x70); if (nc > 4096) throw ParseError("implausible clip count");
            for (uint32_t k = 0; k < nc; ++k) { ClipRef r; r.block = b + c.at<uint64_t>(b + 0x78 + 8 * size_t(k)); size_t q = size_t(r.block); r.name = c.str(q + 8, 0x38); r.duration = c.at<float>(q + 0x5C); uint32_t ns = c.at<uint16_t>(q + 0x62);
                for (uint32_t s = 0; s < ns; ++s) { size_t z = q + 0x68 + 24 * size_t(s); ClipState st{c.at<uint32_t>(z), c.at<uint32_t>(z + 4) & 0xFFFF, c.at<uint16_t>(z + 8), c.at<float>(z + 12), c.at<uint64_t>(z + 16)}; if (st.type == 0 && st.count && !r.hasSkin) { size_t sb = q + size_t(st.offset); r.skin = sb + (uint64_t(c.at<uint32_t>(sb + 4)) << 16 | c.at<uint16_t>(sb + 14)); r.hasSkin = r.skin + 64 <= c.n && c.at<uint32_t>(size_t(r.skin)) == 0x41430104; } r.states.push_back(st); }
                a.clips.push_back(std::move(r)); } } catch (const std::exception& ex) { a.error = ex.what(); } out.push_back(std::move(a)); }
    return out;
}
AnimPackage::AnimPackage(const Game& g, const std::string& wad, const std::string& anm, const Skeleton& sk) : wadp_(g.wad(wad)), wadName_(wad), name_(anm) {
    int e = wadp_->find(anm, ResType::Anim); if (e < 0) throw ParseError(wad + " has no " + anm); d_ = wadp_->data(size_t(e)); if (d_.at<uint32_t>(0) != 0x10000002) throw ParseError("unknown animation package version"); fs::path as = g.wadDir() / (wad + ".as"); if (fs::exists(as)) as_ = std::make_unique<MappedFile>(as); { Skeleton own = sk; while (!own.bones.empty() && own.bones.back().name.rfind("GF_", 0) == 0) own.bones.pop_back(); /* joints added by GodForge */ rig_ = decodeRigLayout(d_, own); } acts_ = parseActs(d_, as_ ? as_->view() : View{});
}
View AnimPackage::container(const Act& a) const { if (!a.streamed) return d_; if (!as_) throw ParseError("streamed animation file is missing"); return as_->view(); }
uint32_t StepTrack::at(float t) const { return values.at(std::min(values.size() - 1, size_t(std::max(0.f, t / frameTime + 1e-3f)))); }
std::vector<StepTrack> decodeSteps(View d, const ClipRef& c, const ClipState& s) {
    std::vector<StepTrack> r; if (!s.count || (s.stride != 1 && s.stride != 4)) return r; if (s.count > 256 || !(s.frameTime > 0) || c.block + s.offset > d.n) throw ParseError("implausible step track"); const size_t o = size_t(c.block + s.offset);
    for (uint32_t i = 0; i < s.count; ++i) { const size_t e = o + 16 * size_t(i); StepTrack t; t.id = d.at<uint32_t>(e); t.frameTime = s.frameTime; const uint32_t n = d.at<uint16_t>(e + 8); const size_t v = e + d.at<uint16_t>(e + 14); if (!n) throw ParseError("empty step track"); d.check(v, size_t(n) * s.stride); for (uint32_t k = 0; k < n; ++k) t.values.push_back(s.stride == 1 ? d.at<uint8_t>(v + k) : d.at<uint32_t>(v + 4 * size_t(k))); r.push_back(std::move(t)); } return r;
}
std::shared_ptr<SkinClip> AnimPackage::clip(const Act& a, const ClipRef& c) const {
    if (!c.hasSkin) throw ParseError("clip has no skeletal track"); const View d = container(a); auto r = std::make_shared<SkinClip>(d.from(size_t(c.skin)));
    for (auto& s : c.states) if (s.type == 4 || s.type == 8) { const bool hang = s.type == 4; for (auto& t : decodeSteps(d, c, s)) { bool ok = hang ? s.stride == 4 : s.stride == 1 && t.id < rig_.jointCount; if (hang) for (auto v : t.values) ok &= v < rig_.jointCount; if (ok) (hang ? r->attach : r->visible).push_back(std::move(t)); } } return r;
}
int AnimPackage::find(std::string_view n) const { std::string q = lower(std::string(n)); for (size_t i = 0; i < acts_.size(); ++i) if (lower(acts_[i].name) == q) return int(i); return -1; }
std::vector<M44> poseWorld(const Skeleton& sk, const RigLayout& r, const AnimPose& p) {
    std::vector<M44> w(sk.bones.size()); for (size_t i = 0; i < w.size(); ++i) w[i] = sk.bones[i].local; for (size_t i = 0; i < r.animToJoint.size(); ++i) { auto& c = p.channels[i]; w[size_t(r.animToJoint[i])] = compose(c.pos, c.rot, c.scale); }
    for (size_t i = 0; i < w.size(); ++i) { int q = sk.bones[i].parent; if (q >= int(i)) throw ParseError("skeleton is not parent-first"); if (q >= 0) w[i] = mul(w[i], w[size_t(q)]); } return w;
}
}
