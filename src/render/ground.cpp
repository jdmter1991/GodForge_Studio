#include "render/ground.h"
#include <algorithm>
#include <cmath>
namespace gf {
static constexpr int kCells = 8; static constexpr float kTile = 8; // metres; cells of one metre
V3 closestOnTriangle(V3 p, V3 a, V3 b, V3 c) {
    // By the region of the triangle's plane the point lies over: corner, edge or inside.
    V3 ab = b - a, ac = c - a, ap = p - a; float d1 = dot(ab, ap), d2 = dot(ac, ap); if (d1 <= 0 && d2 <= 0) return a;
    V3 bp = p - b; float d3 = dot(ab, bp), d4 = dot(ac, bp); if (d3 >= 0 && d4 <= d3) return b; float vc = d1 * d4 - d3 * d2; if (vc <= 0 && d1 >= 0 && d3 <= 0) return a + ab * (d1 / std::max(d1 - d3, 1e-12f));
    V3 cp = p - c; float d5 = dot(ab, cp), d6 = dot(ac, cp); if (d6 >= 0 && d5 <= d6) return c; float vb = d5 * d2 - d1 * d6; if (vb <= 0 && d2 >= 0 && d6 <= 0) return a + ac * (d2 / std::max(d2 - d6, 1e-12f));
    float va = d3 * d6 - d5 * d4; if (va <= 0 && d4 >= d3 && d5 >= d6) return b + (c - b) * ((d4 - d3) / std::max((d4 - d3) + (d5 - d6), 1e-12f));
    float k = 1 / std::max(va + vb + vc, 1e-12f); return a + ab * (vb * k) + ac * (vc * k);
}
Ground::Tile& Ground::tile(int x, int z) {
    auto [it, fresh] = tiles_.try_emplace({x, z}); auto& t = it->second; if (!fresh) return t; const V3 lo{float(x) * kTile, -1e6f, float(z) * kTile}, hi{lo.x + kTile, 1e6f, lo.z + kTile}; std::vector<GroundTri> all; source_(lo, hi, all); t.cells.resize(kCells * kCells);
    for (auto& q : all) { auto cell = [&](float v, float o) { return int(std::floor((v - o) * kCells / kTile)); }; int x0 = cell(std::min({q.a.x, q.b.x, q.c.x}), lo.x), x1 = cell(std::max({q.a.x, q.b.x, q.c.x}), lo.x), z0 = cell(std::min({q.a.z, q.b.z, q.c.z}), lo.z), z1 = cell(std::max({q.a.z, q.b.z, q.c.z}), lo.z);
        if (x1 < 0 || z1 < 0 || x0 >= kCells || z0 >= kCells) continue; const auto id = uint32_t(t.tris.size()); t.tris.push_back(q); for (int i = std::max(0, z0); i <= std::min(kCells - 1, z1); ++i) for (int k = std::max(0, x0); k <= std::min(kCells - 1, x1); ++k) t.cells[size_t(i * kCells + k)].push_back(id); }
    return t;
}
template <class F> void Ground::near_(V3 p, float r, F f) {
    const float s = kTile / kCells; for (int z = int(std::floor((p.z - r) / s)); z <= int(std::floor((p.z + r) / s)); ++z) for (int x = int(std::floor((p.x - r) / s)); x <= int(std::floor((p.x + r) / s)); ++x) { const int tx = int(std::floor(float(x) / kCells)), tz = int(std::floor(float(z) / kCells)); auto& t = tile(tx, tz); for (auto i : t.cells[size_t((z - tz * kCells) * kCells + (x - tx * kCells))]) f(t.tris[i]); }
}
static float steep(const GroundTri& q) { V3 n = cross(q.b - q.a, q.c - q.a); float l = len(n); return l > 1e-9f ? std::fabs(n.y) / l : 0; }
/// Whether a triangle lies above or below a point.
static bool over(const GroundTri& q, V3 p) { auto side = [&](V3 a, V3 b) { return (b.x - a.x) * (p.z - a.z) - (b.z - a.z) * (p.x - a.x); }; const float u = side(q.a, q.b), v = side(q.b, q.c), w = side(q.c, q.a); return (u >= -1e-5f && v >= -1e-5f && w >= -1e-5f) || (u <= 1e-5f && v <= 1e-5f && w <= 1e-5f); }
bool Ground::height(V3 p, float up, float down, float& y) {
    std::vector<std::pair<float, bool>> hit; std::vector<float> own; near_(p, 0, [&](const GroundTri& q) { if (q.from == GroundTri::Lens) return; const float d = (q.b.z - q.c.z) * (q.a.x - q.c.x) + (q.c.x - q.b.x) * (q.a.z - q.c.z); if (std::fabs(d) < 1e-10f) return; const float u = ((q.b.z - q.c.z) * (p.x - q.c.x) + (q.c.x - q.b.x) * (p.z - q.c.z)) / d, v = ((q.c.z - q.a.z) * (p.x - q.c.x) + (q.a.x - q.c.x) * (p.z - q.c.z)) / d, w = 1 - u - v; if (u < -1e-4f || v < -1e-4f || w < -1e-4f || steep(q) < .5f) return; const float h = u * q.a.y + v * q.b.y + w * q.c.y; if (h > p.y + up || h < p.y - down) return; if (q.from & GroundTri::Body) own.push_back(h); else hit.push_back({h, q.snow}); });
    if (!own.empty()) { // the game's floor decides; where it is the top of deep snow, feet sink in, down to the floor below
        std::sort(own.begin(), own.end(), std::greater<>()); y = own[0]; for (auto& [h, snow] : hit) if (snow && h > y - .12f && h < y + .6f) { const float top = y; y = h - (snowDepth ? snowDepth({p.x, h, p.z}) : .25f); for (float o : own) if (o < top - .01f || h > top + .12f) { y = std::max(y, o); break; } break; } return true; }
    if (hit.empty()) return false; std::sort(hit.begin(), hit.end(), [](auto& a, auto& b) { return a.first > b.first; }); if (!hit[0].second) { y = hit[0].first; return true; }
    y = hit[0].first - (snowDepth ? snowDepth({p.x, hit[0].first, p.z}) : .25f); for (auto& [h, snow] : hit) if (!snow) { if (h > y) y = h; break; } return true; // down to what lies under the snow
}
float Ground::clear(V3 from, V3 to) {
    const V3 d = to - from; /* visible walls and the game's camera blockers alike */ const float l = std::hypot(d.x, d.z); float best = 1; const int n = std::max(1, int(std::ceil(l / .8f)));
    for (int i = 0; i <= n && float(i - 1) / float(n) <= best; ++i) near_(from + d * (float(i) / float(n)), .5f, [&](const GroundTri& q) { if (q.from == GroundTri::Body) return;
        const V3 e = q.b - q.a, f = q.c - q.a, p = cross(d, f); const float det = dot(e, p); if (std::fabs(det) < 1e-12f) return; const V3 s = from - q.a; const float u = dot(s, p) / det; if (u < 0 || u > 1) return; const V3 k = cross(s, e); const float v = dot(d, k) / det; if (v < 0 || u + v > 1) return; const float t = dot(f, k) / det; if (t > 0 && t < best) best = t; });
    return best;
}
V3 Ground::move(V3 from, V3 to) {
    // Where the game has a floor, its walls count and nothing else: pictures of walls may hang in the way or be missing.
    bool own = false; near_(from, 0, [&](const GroundTri& q) { if ((q.from & GroundTri::Body) && steep(q) >= .5f && over(q, from) && std::max({q.a.y, q.b.y, q.c.y}) > from.y - stepDown && std::min({q.a.y, q.b.y, q.c.y}) < from.y + stepUp) own = true; });
    for (int k = 0; k < 4; ++k) { float deep = 0; V3 push{}; for (float h = stepUp + .1f; h <= tall + .01f; h += (tall - stepUp - .1f) / 2) { V3 c{to.x, from.y + h, to.z}; near_(c, radius, [&](const GroundTri& q) { if (q.snow || q.from == GroundTri::Lens || (own && q.from == GroundTri::Seen) || steep(q) >= .5f) return; V3 d = c - closestOnTriangle(c, q.a, q.b, q.c); if (std::fabs(d.y) > .05f) return; d.y = 0; const float l = len(d); if (radius - l > deep && l > 1e-5f) { deep = radius - l; push = d * (deep / l); } }); } if (deep < 1e-4f) break; to = to + push; }
    if (own) { bool still = false; near_(to, 0, [&](const GroundTri& q) { still |= (q.from & GroundTri::Body) && over(q, to) && steep(q) >= .5f; }); if (!still) return from; } /* scenery the game gives no floor to is out of bounds */
    float y; if (!height({to.x, from.y, to.z}, stepUp, stepDown, y)) return from; to.y = y; return to;
}
}
