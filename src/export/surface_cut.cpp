#include "export/surface_cut.h"
#include <algorithm>
#include <cmath>
namespace gf {
namespace {
struct Corner { V3 local, pos, nrm; };
Corner between(const Corner& a, const Corner& b, float t) { return {a.local + (b.local - a.local) * t, a.pos + (b.pos - a.pos) * t, a.nrm + (b.nrm - a.nrm) * t}; }
float axis(const V3& v, int k) { return k == 0 ? v.x : k == 1 ? v.y : v.z; }
V3 row(const M44& m, int k) { return {m.m[k][0], m.m[k][1], m.m[k][2]}; }
float det(const M44& m) { return dot(row(m, 0), cross(row(m, 1), row(m, 2))); }
V3 turn(const M44& m, V3 v) { return row(m, 0) * v.x + row(m, 1) * v.y + row(m, 2) * v.z; }
}
void cutSurface(CutSurface& out, const SubMesh& s, const M44& world, const ProjectedDecal& box, float lift) {
    if (s.pos.empty() || s.nrm.size() != s.pos.size()) return; const V3 up = norm(row(box.world, 1)); const bool mirroredBox = det(box.world) < 0, mirrored = det(world) < 0; const M44 toBox = mul(world, box.inv);
    std::vector<V3> local(s.pos.size()); for (size_t i = 0; i < local.size(); ++i) local[i] = xformPoint(toBox, s.pos[i]);
    std::vector<Corner> poly, next; for (size_t t = 0; t + 2 < s.indices.size(); t += 3) {
        const uint32_t ix[3] = {s.indices[t], s.indices[t + 1], s.indices[t + 2]}; bool outside = false; for (int k = 0; k < 3 && !outside; ++k) { const float a = axis(local[ix[0]], k), b = axis(local[ix[1]], k), c = axis(local[ix[2]], k); outside = std::min({a, b, c}) > .5f || std::max({a, b, c}) < -.5f || !std::isfinite(a + b + c); } if (outside) continue;
        poly.clear(); for (auto i : ix) poly.push_back({local[i], xformPoint(world, s.pos[i]), norm(turn(world, s.nrm[i]))});
        for (int k = 0; k < 3; ++k) for (float side : {1.f, -1.f}) { next.clear(); for (size_t i = 0; i < poly.size(); ++i) { const Corner &a = poly[i], &b = poly[(i + 1) % poly.size()]; const float da = .5f - side * axis(a.local, k), db = .5f - side * axis(b.local, k); if (da >= 0) next.push_back(a); if ((da >= 0) != (db >= 0)) next.push_back(between(a, b, da / (da - db))); } poly.swap(next); }
        if (poly.size() < 3) continue; float most = 0; std::vector<float> fade; for (auto& c : poly) { c.nrm = norm(c.nrm); float f = std::clamp((dot(c.nrm, up) - box.start) * box.divider, 0.f, 1.f); fade.push_back(f * f); most = std::max(most, f); } if (most <= .01f) continue; // same ramp as the original shader
        const uint32_t base = uint32_t(out.pos.size()); for (size_t i = 0; i < poly.size(); ++i) { auto& c = poly[i]; out.pos.push_back(c.pos + c.nrm * lift); out.nrm.push_back(c.nrm); out.uv.push_back({c.local.x + .5f, mirroredBox ? .5f - c.local.z : .5f + c.local.z}); out.alpha.push_back(fade[i]); }
        for (uint32_t i = 1; i + 1 < poly.size(); ++i) { out.indices.push_back(base); out.indices.push_back(base + (mirrored ? i + 1 : i)); out.indices.push_back(base + (mirrored ? i : i + 1)); }
    }
}
}
