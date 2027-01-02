#include "shapes.h"
#include "rig.h"
#include <algorithm>
#include <cmath>
#include <emmintrin.h>
namespace gf {
static std::string text(View d, size_t at, size_t n) { std::string s; for (size_t i = 0; i < n; ++i) { const char c = d.at<char>(at + i); if (!c) break; s += c; } return s; }
ShapeSet decodeShapes(View d, View data) {
    ShapeSet out; size_t at[10]; for (size_t i = 0; i < 10; ++i) at[i] = d.at<uint32_t>(4 * i);
    const size_t groups = d.at<uint16_t>(0x28), parts = d.at<uint16_t>(0x2A); size_t shape = 0, input = 0, solve = at[1], key = at[2]; const size_t shapes = d.at<uint16_t>(0x2E), inputs = d.at<uint16_t>(0x30);
    for (size_t g = 0; g < groups; ++g) {
        ShapeGroup s; const size_t r = at[0] + 0x24 * g, n = d.at<uint16_t>(r + 0x20), k = d.at<uint16_t>(r + 0x22); s.name = text(d, r, 32); if (!n || n > 512 || k > 512 || shape + n > shapes || input + k > inputs) throw ParseError("shape group size");
        auto floats = [&](size_t& from, size_t count) { std::vector<float> v(count); for (auto& x : v) { x = d.at<float>(from); from += 4; if (!std::isfinite(x)) throw ParseError("shape number"); } return v; };
        s.solve = floats(solve, n * n); s.key = floats(key, n * k); size_t w = at[3] + 4 * shape; s.width = floats(w, n);
        for (size_t i = 0; i < n; ++i) { s.kernel.push_back(d.at<int>(at[4] + 4 * (shape + i))); if (s.kernel.back() < 0 || s.kernel.back() > 7 || !(s.width[i] != 0)) throw ParseError("shape kernel"); s.on.push_back(d.at<uint8_t>(at[9] + shape + i)); s.shape.push_back(text(d, at[8] + 32 * (shape + i), 32)); }
        for (size_t i = 0; i < k; ++i) s.source.push_back(d.at<uint32_t>(at[6] + 4 * (input + i))); shape += n; input += k; out.groups.push_back(std::move(s));
    }
    for (size_t i = 0; i < parts; ++i) {
        ShapePart p; const size_t r = at[5] + 0x90 * i; uint32_t sum = 0; for (size_t k = 0; k < 9; ++k) { sum += p.field[k] = d.at<uint8_t>(r + 0x14 + k); if (p.field[k] > 16) throw ParseError("shape field width"); p.scale[k] = d.at<float>(r + 0x20 + 4 * k); p.move[k] = d.at<float>(r + 0x44 + 4 * k); if (!std::isfinite(p.scale[k]) || !std::isfinite(p.move[k])) throw ParseError("shape field range"); }
        p.bits = d.at<uint8_t>(r + 0x1E); p.draw = d.at<uint16_t>(r + 0x6A); p.vertices = d.at<uint16_t>(r + 0x6C); const size_t samples = d.at<uint16_t>(r + 0x6E), words = d.at<uint16_t>(r + 0x76); p.group = d.at<uint16_t>(r + 0x74);
        if (sum != p.bits || size_t(p.group) >= groups || words * 32 < size_t(p.vertices) * p.bits) throw ParseError("shape part");
        const size_t names = r + size_t(d.at<uint64_t>(r + 0x78)), from = size_t(d.at<uint64_t>(r + 0x80)), index = size_t(d.at<uint64_t>(r + 0x88)); for (size_t k = 0; k < out.groups[size_t(p.group)].shape.size(); ++k) p.sample.push_back(d.at<uint16_t>(names + 2 * k));
        View q = data.sub(index, size_t(p.vertices) * 2); for (size_t k = 0; k < p.vertices; ++k) p.point.push_back(q.at<uint16_t>(2 * k)); View b = data.sub(from, samples * words * 4); p.data.resize(samples); for (size_t k = 0; k < samples; ++k) { std::vector<uint32_t> w(words + 1); memcpy(w.data(), b.p + k * words * 4, words * 4); auto& o = p.data[k]; o.resize(size_t(p.vertices) * 9); size_t bit = 0; for (size_t v = 0; v < o.size(); ++v) { const uint32_t f = p.field[v % 9]; const size_t a = bit >> 5; const uint64_t both = w[a] | uint64_t(a < words ? w[a + 1] : 0) << 32; o[v] = uint16_t(both >> (bit & 31) & ((1u << f) - 1)); bit += f; } }
        out.parts.push_back(std::move(p));
    }
    out.slot.resize(groups); return out;
}
void ShapeSet::connect(const HelperRig& rig) { unconnected = 0; for (size_t g = 0; g < groups.size(); ++g) { slot[g].clear(); for (uint32_t id : groups[g].source) { slot[g].push_back(rig.slotOf(id)); unconnected += slot[g].back() < 0; } } }
std::vector<ShapeUse> ShapeSet::uses(const ShapeGroup& g, const float* in) {
    const size_t n = g.shape.size(), k = g.source.size(); std::vector<float> w(n); for (size_t i = 0; i < n; ++i) { float d = 0; for (size_t j = 0; j < k; ++j) { const float x = in[j] - g.key[i * k + j]; d += x * x; } const float near_ = rigKernel(g.kernel[i], d, g.width[i]); for (size_t j = 0; j < n; ++j) w[j] += near_ * g.solve[i * n + j]; }
    std::vector<ShapeUse> u; for (size_t i = 0; i < n; ++i) if (const float x = std::clamp(w[i], 0.f, 1.f); g.on[i] && x > 0) u.push_back({int(i), x});
    if (u.size() > 8) { std::stable_sort(u.begin(), u.end(), [](auto& a, auto& b) { return a.weight > b.weight; }); u.resize(8); std::sort(u.begin(), u.end(), [](auto& a, auto& b) { return a.shape < b.shape; }); } return u;
}
std::vector<std::vector<ShapeUse>> ShapeSet::uses(const std::vector<float>& v) const {
    std::vector<std::vector<ShapeUse>> out(groups.size()); std::vector<float> in; for (size_t g = 0; g < groups.size(); ++g) { in.clear(); for (int s : slot[g]) in.push_back(s >= 0 && size_t(s) < v.size() ? v[size_t(s)] : 0); if (in.size() == groups[g].source.size()) out[g] = uses(groups[g], in.data()); } return out;
}
bool ShapeSet::moves(uint32_t draw) const { return std::any_of(parts.begin(), parts.end(), [&](auto& p) { return p.draw == draw; }); }
void ShapeSet::apply(uint32_t draw, const std::vector<std::vector<ShapeUse>>& use, std::vector<V3>& pos, std::vector<V3>& nrm, std::vector<V4>& tan) const {
    for (auto& p : parts) {
        if (p.draw != draw || size_t(p.group) >= use.size()) continue; std::array<std::pair<const uint16_t*, float>, 8> on; size_t n = 0; float all = 0; for (auto& u : use[size_t(p.group)]) if (size_t(u.shape) < p.sample.size() && p.sample[size_t(u.shape)] < p.data.size() && n < on.size()) { on[n++] = {p.data[p.sample[size_t(u.shape)]].data(), u.weight}; all += u.weight; } if (!n) continue;
        static thread_local std::vector<float> sums; sums.assign(size_t(p.vertices) * 9, 0); for (size_t k = 0; k < n; ++k) { const uint16_t* d = on[k].first; const __m128 w = _mm_set1_ps(on[k].second); const __m128i zero = _mm_setzero_si128(); float* o = sums.data(); size_t i = 0; const size_t c = sums.size(); for (; i + 8 <= c; i += 8) { const __m128i x = _mm_loadu_si128(reinterpret_cast<const __m128i*>(d + i)); _mm_storeu_ps(o + i, _mm_add_ps(_mm_loadu_ps(o + i), _mm_mul_ps(_mm_cvtepi32_ps(_mm_unpacklo_epi16(x, zero)), w))); _mm_storeu_ps(o + i + 4, _mm_add_ps(_mm_loadu_ps(o + i + 4), _mm_mul_ps(_mm_cvtepi32_ps(_mm_unpackhi_epi16(x, zero)), w))); } for (; i < c; ++i) o[i] += float(d[i]) * on[k].second; }
        for (size_t i = 0; i < p.vertices; ++i) { const size_t v = p.point[i]; if (v >= pos.size()) continue; float sum[9]; for (size_t q = 0; q < 9; ++q) sum[q] = (sums[i * 9 + q] - p.move[q] * all) * p.scale[q];
            pos[v] = pos[v] + V3{sum[0], sum[1], sum[2]}; if (v < nrm.size()) nrm[v] = norm(nrm[v] + V3{sum[3], sum[4], sum[5]}); if (v < tan.size()) { V3 t = norm(V3{tan[v].x, tan[v].y, tan[v].z} + V3{sum[6], sum[7], sum[8]}); tan[v] = {t.x, t.y, t.z, tan[v].w}; } }
    }
}
}
