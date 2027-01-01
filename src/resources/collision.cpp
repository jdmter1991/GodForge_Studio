#include "resources/collision.h"
#include <cmath>
namespace gf {
static V3 turn(const float q[4], V3 v) { const V3 u{q[0], q[1], q[2]}, t = cross(u, v) * 2.f; return v + t * q[3] + cross(u, t); }
static V3 vec(View d, size_t at) { V3 v{d.at<float>(at), d.at<float>(at + 4), d.at<float>(at + 8)}; if (!std::isfinite(v.x + v.y + v.z)) throw ParseError("collision: a position is not a number"); return v; }
static void tri(CollisionShape& s, size_t a, size_t b, size_t c) { s.indices.insert(s.indices.end(), {uint32_t(a), uint32_t(b), uint32_t(c)}); }
/// Rings around the X axis from one pole to the other: {x, radius} each.
static void rings(CollisionShape& s, const std::vector<std::pair<float, float>>& r, int sides) {
    const size_t n = size_t(sides); for (auto [x, rad] : r) for (size_t i = 0; i < n; ++i) { const float a = 6.2831853f * float(i) / float(n); s.pos.push_back({x, rad * std::cos(a), rad * std::sin(a)}); }
    for (size_t k = 0; k + 1 < r.size(); ++k) for (size_t i = 0; i < n; ++i) { const size_t j = (i + 1) % n, a = k * n; if (r[k].second > 0) tri(s, a + i, a + j, a + n + i); if (r[k + 1].second > 0) tri(s, a + j, a + n + j, a + n + i); }
}
/// The game stores the radius first. A few capsules have a negative half length (total length entered below two radii); the segment is the same either way round.
static void round(CollisionShape& s, float rad, float half, int sides, bool flat) {
    std::vector<std::pair<float, float>> r; if (flat) r = {{-half, 0.f}, {-half, rad}, {half, rad}, {half, 0.f}}; else { const int q = std::max(2, sides / 4); for (int i = 0; i <= q; ++i) { const float a = 1.5707963f * float(i) / float(q); r.push_back({-half - rad * std::cos(a), i ? rad * std::sin(a) : 0.f}); } for (int i = q; i >= 0; --i) { const float a = 1.5707963f * float(i) / float(q); if (i < q || half > 0) r.push_back({half + rad * std::cos(a), i ? rad * std::sin(a) : 0.f}); } } rings(s, r, sides);
}
/// Convex hull: bounds, corner and index count, then the corners and a plain triangle list.
static void hull(CollisionShape& s, View d) {
    if (d.at<uint32_t>(0) != 0x56434550 || d.at<uint16_t>(4) != 0x0700) throw ParseError("collision: unknown hull"); const size_t nv = d.at<uint8_t>(0x12), ni = d.at<uint16_t>(0x13); if (d.at<uint32_t>(0x15) != d.n || d.at<uint32_t>(0x20) != 4 + nv * 12 + ni * 2 || ni % 3) throw ParseError("collision: hull sizes do not fit");
    for (size_t i = 0; i < nv; ++i) s.pos.push_back(vec(d, 0x24 + i * 12)); for (size_t i = 0; i < ni; ++i) { const uint32_t k = d.at<uint16_t>(0x24 + nv * 12 + i * 2); if (k >= nv) throw ParseError("collision: hull index out of range"); s.indices.push_back(k); }
}
/// Large mesh: a box tree (skipped) and up to 65535 pieces of at most 255 corners. Variant 3 stores corners as 16-bit shares of the mesh's box.
static void mesh(CollisionShape& s, View d) {
    if (d.at<uint32_t>(0) != 0x4D4C4550 || d.at<uint16_t>(4) != 0x0700) throw ParseError("collision: unknown mesh"); const int form = d.at<uint8_t>(6); if (form != 2 && form != 3) throw ParseError("collision: mesh variant " + std::to_string(form) + " is not known"); const V3 c = vec(d, 7), h = vec(d, 0x13); const size_t pieces = d.at<uint32_t>(0x1F); if (d.at<uint32_t>(0x33) != d.n || pieces > 0xFFFF) throw ParseError("collision: mesh sizes do not fit");
    const size_t tree = d.at<uint32_t>(0x40), nodes = d.at<uint32_t>(0x44); if (tree != 8 + nodes * 11) throw ParseError("collision: mesh tree does not fit"); size_t p = 0x40 + tree; const size_t corner = form == 2 ? 12 : 6, facet = form == 2 ? 26 : 16;
    for (size_t k = 0; k < pieces; ++k) { const size_t size = d.at<uint32_t>(p), nv = d.at<uint8_t>(p + 4), ne = d.at<uint8_t>(p + 5), nf = d.at<uint8_t>(p + 6); if (size != 0x1F + nv * corner + ne * 4 + nf * facet + std::max<size_t>(1, nf ? nf - 1 : 0) * 9) throw ParseError("collision: mesh piece does not fit"); View q = d.sub(p, size); p += size; const auto base = uint32_t(s.pos.size());
        for (size_t i = 0; i < nv; ++i) { const size_t at = 0x1F + i * corner; if (form == 2) s.pos.push_back(vec(q, at)); else { const float u = 1 / 32767.f; s.pos.push_back({c.x + h.x * u * q.at<int16_t>(at), c.y + h.y * u * q.at<int16_t>(at + 2), c.z + h.z * u * q.at<int16_t>(at + 4)}); } }
        for (size_t i = 0; i < nf; ++i) { const size_t at = 0x1F + nv * corner + ne * 4 + i * facet, ids = at + (form == 2 ? 16 : 6); for (size_t j = 0; j < 3; ++j) { const uint32_t v = q.at<uint8_t>(ids + j); if (v >= nv) throw ParseError("collision: mesh index out of range"); s.indices.push_back(base + v); } s.surfaces.push_back(q.at<uint32_t>(at + facet - 4)); } }
    if (p != d.n) throw ParseError("collision: bytes left over after the mesh");
}
CollisionBody decodeCollision(View d, int sides) {
    if (d.at<uint32_t>(0) != 4) throw ParseError("collision: version " + std::to_string(d.at<uint32_t>(0))); CollisionBody b; b.kind = d.at<uint8_t>(0xC); const size_t ns = d.at<uint8_t>(0xD), nr = d.at<uint8_t>(0xE), step = d.at<uint8_t>(0x12); b.joint = d.at<uint16_t>(0x10); b.piece = d.at<uint8_t>(0x13) != 0; b.source = d.str(0x14, 0x80); if (b.kind) return b;
    if (step != 40) throw ParseError("collision: shape records of " + std::to_string(step) + " bytes"); sides = std::clamp(sides, 4, 64); size_t p = 0x94 + ns * step; for (size_t i = 0; i < nr; ++i) b.surfaces.push_back(d.at<uint32_t>(p + i * 40 + 12)); p += nr * 40;
    for (size_t i = 0; i < ns; ++i) { const size_t r = 0x94 + i * step; CollisionShape s; const V3 at = vec(d, r); const float q[4]{d.at<float>(r + 12), d.at<float>(r + 16), d.at<float>(r + 20), d.at<float>(r + 24)}; s.layer = d.at<uint32_t>(r + 28); s.stops = d.at<uint32_t>(r + 32); s.surface = d.at<uint8_t>(r + 36); const int type = d.at<uint8_t>(r + 38); if (type > 6) throw ParseError("collision: shape type " + std::to_string(type)); s.type = ColType(type);
        if (!(std::fabs(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3] - 1) < .01f)) throw ParseError("collision: shape rotation is not one"); auto size = [&](bool sign = false) { const float v = d.at<float>(p); p += 4; if (!((sign || v >= -1e-4f) && std::fabs(v) < 1e6f)) throw ParseError("collision: shape size"); return sign ? v : std::max(v, 0.f); /* a few sizes are a rounding error below zero */ };
        if (type == 0 || type == 6) round(s, size(), 0, sides, false); else if (type == 1) { /* mirrored objects keep a minus on one side */ const float x = std::fabs(size(true)), y = std::fabs(size(true)), z = std::fabs(size(true)); for (int k = 0; k < 8; ++k) s.pos.push_back({k & 1 ? x : -x, k & 2 ? y : -y, k & 4 ? z : -z}); s.indices = {0, 2, 3, 0, 3, 1, 4, 5, 7, 4, 7, 6, 0, 1, 5, 0, 5, 4, 2, 6, 7, 2, 7, 3, 0, 4, 6, 0, 6, 2, 1, 3, 7, 1, 7, 5}; } else if (type < 4) { const float rad = size(), half = std::fabs(size(true)); round(s, rad, half, sides, type == 3); } else { const size_t n = d.at<uint32_t>(p); View body = d.sub(p + 4, n); p += 4 + n; if (type == 4) hull(s, body); else mesh(s, body); }
        for (auto& v : s.pos) v = turn(q, v) + at; b.shapes.push_back(std::move(s)); }
    if (d.n < p || d.n - p > 3) throw ParseError("collision: " + std::to_string(d.n - p) + " bytes left over"); return b;
}
}
