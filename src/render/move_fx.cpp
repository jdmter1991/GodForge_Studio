// Effects of a move: the move data says which effect begins when, on which joint and for which weapon rank (docs/COMBAT_DATA.md).
#include "render/scene.h"
#include "resources/level.h"
namespace gf {
namespace {
M44 frameOf(const MoveCue& c) { // size, then turn, then place, all in the joint's space (order inferred)
    const float d = .0174533f; auto rot = [](int a, float r) { M44 m; const int b = (a + 1) % 3, e = (a + 2) % 3; m.m[b][b] = m.m[e][e] = std::cos(r); m.m[b][e] = std::sin(r); m.m[e][b] = -std::sin(r); return m; }; M44 s; s.m[0][0] = c.scale.x; s.m[1][1] = c.scale.y; s.m[2][2] = c.scale.z;
    M44 m = mul(mul(mul(s, rot(0, c.turn.x * d)), rot(1, c.turn.y * d)), rot(2, c.turn.z * d)); m.m[3][0] = c.place.x; m.m[3][1] = c.place.y; m.m[3][2] = c.place.z; return m;
}
}
/// The level of an item as the move data counts it. Axe ranks have four shapes for six levels; 0, 1, 3 and 5 fit every range the data uses (inferred).
int Scene::itemLevel(uint16_t n) { auto rank = [&](const char* id) { auto* i = item(id); auto* s = i ? i->gear.slot("blade") : nullptr; return s ? s->selected : -1; }; if (n == 1) { static const int level[] = {0, 1, 3, 5}; const int k = rank("axe"); return k >= 0 && k < 4 ? level[k] : -1; } if (n == 3) return rank("blades"); return -1; }
void Scene::prepareEffects() {
    live_.clear(); moveEffects.clear(); streaks_.clear(); trails.clear(); missingEffects.clear(); lastTime_ = -1; if (!particles || cues.empty()) return;
    auto shelf = [&](const std::string& wad) -> const std::map<uint64_t, std::vector<Shelved>>& { auto [it, fresh] = shelves_.try_emplace(wad); if (!fresh) return it->second; try { auto w = game_.wad(wad); auto S = loadLevelScene(*w); for (auto& f : placeEffects(*w, S, nullptr, true)) { int top = f.node; for (int n = f.node; n >= 0; n = S.nodes[size_t(n)].parent) top = n; const M44 back = inverse(S.nodes[size_t(top)].world); Shelved q{f, mul(S.nodes[size_t(f.node)].world, back)}; q.fx.world = mul(f.world, back); for (auto& [x, m] : q.fx.fields) m = mul(m, back); it->second[nameHash(S.nodes[size_t(top)].name)].push_back(std::move(q)); } } catch (const std::exception&) {} return it->second; };
    std::vector<std::string> wads{def.wad, "r_perm"}; if (def.wad == "r_heroa00") for (auto& n : game_.wadNames()) { auto l = lower(n); if (l.rfind("r_frostspecial", 0) == 0 || l.rfind("r_bladespecial", 0) == 0) wads.push_back(l); }
    std::map<std::string, std::shared_ptr<GpuMaterial>> mats; std::set<std::tuple<uint64_t, uint64_t, uint64_t, float, float>> seen; // the same effect twice at once, for two conditions, counts once
    for (size_t k = 0; k < cues.size(); ++k) { auto& c = cues[k]; if (c.kind != MoveCue::Effect || !c.happens([&](uint16_t n) { return itemLevel(n); }) || !seen.insert({c.attachment, c.effect, c.joint, c.start, c.end}).second) continue;
        const std::vector<Shelved>* found = nullptr; std::string from; for (auto& w : wads) { auto& s = shelf(w); if (auto i = s.find(c.effect); i != s.end()) { found = &i->second; from = w; break; } } if (!found) { missingEffects.push_back(hex64(c.effect)); continue; }
        for (auto& q : *found) { if (auto why = fxObstacle(q.fx, true); !why.empty()) { missingEffects.push_back(q.fx.effect + ": " + why); continue; } auto l = std::make_unique<LiveFx>(); l->fx = q.fx; l->node = q.node; l->cue = k; if (!q.fx.material.empty()) { auto& m = mats[from + "/" + q.fx.material]; if (!m) try { m = r_.material(from, q.fx.material); } catch (const std::exception& e) { missingEffects.push_back(q.fx.effect + ": " + e.what()); } l->material = m; } live_.push_back(std::move(l)); } }
    // Streaks. The upgrade data gives the six axe levels the trails 1 2 3 3 4 4; the axe's edge is followed at four joints (both in wad_r_perm.dcb and wad_r_heroa.dcb).
    for (size_t k = 0; k < cues.size(); ++k) { auto& c = cues[k]; if (c.kind != MoveCue::Trail || c.attachment != nameHash("ATT_Axe") || !c.happens([&](uint16_t n) { return itemLevel(n); })) continue; auto* axe = item("axe"); static const int look[] = {1, 2, 3, 3, 4, 4}; const int level = itemLevel(1); if (!axe || level < 0) continue; if (std::any_of(streaks_.begin(), streaks_.end(), [&](auto& s) { return cues[s.cue].start == c.start && cues[s.cue].end == c.end; })) continue;
        Streak s; s.cue = k; for (auto* j : {"linkJoint", "midwaytrailJoint", "midwaytrailJoint02", "StaffEmbedJoint"}) if (const int b = axe->model->model.skeleton.find(j); b >= 0) s.joints.push_back(b); if (s.joints.size() < 2) continue; const std::string name = "axetrail0" + std::to_string(look[std::min(level, 5)]);
        try { auto& m = looks_[name]; if (!m) { m = r_.upload(gf::loadModel(game_, "r_perm", name)); if (m->materials.empty()) m->materials.resize(1); if (!m->materials[0]) m->materials[0] = r_.material("r_perm", m->model.def.materials.at(0)); } s.look = m; streaks_.push_back(std::move(s)); } catch (const std::exception& e) { missingEffects.push_back(name + ": " + e.what()); } }
    for (auto& l : live_) { FxSpawn s; s.fx = &l->fx; s.material = l->material; s.live = true; s.age = -1; moveEffects.push_back(s); }
}
/// Where a cue hangs: a joint of a weapon or of the character itself.
std::optional<M44> Scene::cuePlace(const MoveCue& c) {
    static const uint64_t axe = nameHash("ATT_Axe"), right = nameHash("Blade_Right"), left = nameHash("Blade_Left"); size_t n = 0; SceneItem* i = &items[0]; if (c.attachment == axe) i = item("axe"); else if (c.attachment == right) i = item("blades"); else if (c.attachment == left) { i = item("blades"); n = 1; } else if (c.attachment) return {}; if (!i) return {};
    auto& B = i->model->model.skeleton.bones; int j = -1; for (size_t k = 0; k < B.size(); ++k) if (nameHash(B[k].name) == c.joint) { j = int(k); break; } if (j < 0) { if (i != &items[0]) j = i->zero; if (j < 0) return {}; }
    if (i == &items[0]) return size_t(j) < world_.size() ? std::optional(world_[size_t(j)]) : std::nullopt; if (n >= i->instances.size() || size_t(j) >= i->pose.size()) return {}; return mul(i->pose[size_t(j)], i->instances[n]->placement);
}
/// Lets the effects follow the pose. Time that runs backwards or jumps starts them afresh.
float Scene::stepEffects(float t, float seconds) {
    if ((live_.empty() && streaks_.empty()) || world_.empty()) { lastTime_ = t; return 0; } const bool again = lastTime_ < 0 || t < lastTime_ - 1e-4f || t > lastTime_ + .25f; const float dt = again ? 0 : t - lastTime_; if (again) ++run_; lastTime_ = t;
    for (size_t k = 0; k < moveEffects.size(); ++k) { auto& s = moveEffects[k]; auto& l = **std::find_if(live_.begin(), live_.end(), [&](auto& x) { return &x->fx == s.fx; }); auto& c = cues[l.cue]; const float from = c.start * seconds, to = c.end * seconds; const bool begins = again || (s.age < 0 && t >= from); s.run = run_; s.age = t - from; s.on = s.age >= 0 && t <= std::max(to, from + dt + 1e-4f); if (s.age < 0) continue;
        if (!begins && !(c.flags & 0x10)) { s.was = s.world; continue; } /* stays where it began */ auto at = cuePlace(c); if (!at) { s.on = false; continue; } const M44 frame = mul(frameOf(c), *at); const M44 was = s.world; s.world = mul(l.fx.world, frame); s.node = mul(l.node, frame); s.root = frame; s.was = begins ? s.world : was; s.tint = c.tint; }
    stepTrails(t, seconds, dt, again); return dt;
}
namespace {
/// A line through time, rounded the way the game rounds it (0x9DDB60): a cubic B-spline that starts and ends on the outer points, walked by length.
struct Rounded {
    std::vector<V3> p; std::vector<float> at;
    explicit Rounded(const std::vector<V3>& c) { const int n = int(c.size()); auto get = [&](int i) { return i < 0 ? c[0] * 2.f - c[1] : i >= n ? c[size_t(n - 1)] * 2.f - c[size_t(n - 2)] : c[size_t(i)]; }; for (int s = 0; s + 1 < n; ++s) for (int k = s ? 1 : 0; k <= 8; ++k) { const float t = float(k) / 8, u = 1 - t; p.push_back((get(s - 1) * (u * u * u) + get(s) * (3 * t * t * t - 6 * t * t + 4) + get(s + 1) * (3 * u * u * u - 6 * u * u + 4) + get(s + 2) * (t * t * t)) * (1.f / 6)); } at.push_back(0); for (size_t i = 1; i < p.size(); ++i) at.push_back(at.back() + len(p[i] - p[i - 1])); }
    float length() const { return at.back(); }
    V3 walk(float d) const { const size_t i = size_t(std::clamp<ptrdiff_t>(std::upper_bound(at.begin(), at.end(), d) - at.begin(), 1, ptrdiff_t(at.size()) - 1)); const float span = at[i] - at[i - 1]; return p[i - 1] + (p[i] - p[i - 1]) * (span > 0 ? std::clamp((d - at[i - 1]) / span, 0.f, 1.f) : 0.f); }
};
}
/// The band behind the axe (0x6A7330, 0x78FD50, 0x78BF00, 0x78D680): where the edge was at most `duration` ago, one step per 1/60 s and 60 at most.
/// numbers: 0 duration, 1 length scale, 2-5 edge shape, 6 least edge width, 7 fade-out. The program works the edge shape out and then puts 1 in its place
/// (0x78C287), so every joint leaves a line of the same length; the least width is not read.
void Scene::stepTrails(float t, float seconds, float dt, bool again) {
    trails.clear(); auto* axe = item("axe"); if (!axe) return;
    for (auto& s : streaks_) { auto& c = cues[s.cue]; auto& n = c.numbers; const float from = c.start * seconds, to = c.end * seconds, fade = t <= to ? 1 : n[7] > 0 ? 1 - (t - to) / n[7] : 0; if (again) s.steps.clear(); for (auto& q : s.steps) q.age += dt; while (!s.steps.empty() && s.steps.front().age > n[0]) s.steps.erase(s.steps.begin());
        if (t < from || fade <= 0 || axe->instances.empty() || !axe->visible()) { s.steps.clear(); continue; } Streak::Step now; for (int j : s.joints) { const M44 m = mul(axe->pose[size_t(j)], axe->instances[0]->placement); now.at.push_back({m.m[3][0], m.m[3][1], m.m[3][2]}); } if (s.steps.size() > 1 && s.steps[s.steps.size() - 2].age < 1.f / 60 - 1e-4f) s.steps.back() = now; else { s.steps.push_back(now); if (s.steps.size() > 60) s.steps.erase(s.steps.begin()); } if (s.steps.size() < 2) continue;
        const size_t rows = s.joints.size(); std::vector<Rounded> line; for (size_t k = 0; k < rows; ++k) { std::vector<V3> p; for (auto& q : s.steps) p.push_back(q.at[k]); line.emplace_back(p); } const float reach = line.back().length(); if (reach < .01f) continue; const float step = std::clamp(.2f / std::max(reach * n[1] * fade, .001f), .004f, 1.f);
        auto place = [&](size_t k, float u) { const float w = n[1] * fade; return line[k].walk((1 - w + u * w) * line[k].length()); };
        Ribbon r; r.look = s.look; for (size_t k = 0; k + 1 < rows; ++k) for (float u = step, e = 2 * step; e < 1; u = e, e += step) { /* the first step is left out, as in the game */ if (e + step >= 1) e = 1; const V3 p[4] = {place(k, e), place(k + 1, e), place(k + 1, u), place(k, u)}; const V2 uv[4] = {{e, float(k) / float(rows - 1)}, {e, float(k + 1) / float(rows - 1)}, {u, float(k + 1) / float(rows - 1)}, {u, float(k) / float(rows - 1)}}; V3 along = p[0] - p[3], over = p[1] - p[0], face = cross(along, over); along = along * (1 / std::max(len(along), 1e-6f)); face = face * (1 / std::max(len(face), 1e-9f)); for (int i = 0; i < 4; ++i) { Vertex v{}; v.p = p[i]; v.n = face; v.t = {along.x, along.y, along.z, 1}; v.uv0 = v.uv1 = uv[i]; v.w[0] = 1; r.corners.push_back(v); } }
        trails.push_back(std::move(r)); }
}
}
