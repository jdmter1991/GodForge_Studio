#include "render/walker.h"
#include <algorithm>
#include <cmath>
namespace gf {
Gait measureGait(const Skeleton& sk, const AnimPackage& a, std::string name, std::shared_ptr<SkinClip> c) {
    Gait g; g.name = std::move(name); g.clip = c; const int hip = sk.find("JOPelvis1"); if (!c || hip < 0 || c->seconds() <= 0) return g; auto at = [&](float f) { AnimPose p; c->sample(f, a.rig(), p); auto m = poseWorld(sk, a.rig(), p)[size_t(hip)]; return V3{m.m[3][0], 0, m.m[3][2]}; };
    V3 d = at(float(c->frames() - 1)) - at(0); g.speed = len(d) / c->seconds(); if (g.speed > .05f) g.heading = std::atan2(d.x, d.z); return g;
}
Walker::Walker(const Game& g, Scene& s) : s_(s) {
    // Names as the game's own movement sets use them; the first that exists wins.
    static const std::array<std::vector<const char*>, 4> want{{{"navCombatIdle_right", "navCombatBowStrafeIdle", "navCombatIdle"}, {"Movement#Walk Forward"}, {"Movement#Jog Forward", "navRun"}, {"Movement#Run Forward", "navCombatRunF"}}};
    auto take = [&](const AnimPackage& a, const Skeleton& sk) { for (size_t k = 0; k < 4; ++k) for (auto n : want[k]) { if (gaits[k].clip) break; int i = a.find(n); if (i < 0) continue; auto& act = a.acts()[size_t(i)]; const int c = primaryClip(act); if (c < 0) continue; try { gaits[k] = measureGait(sk, a, n, a.clip(act, act.clips[size_t(c)])); } catch (const ParseError&) { continue; } if (k != Idle && gaits[k].speed < .3f) gaits[k] = {}; } };
    if (s.anims) take(*s.anims, s.items[0].model->model.skeleton);
    std::string lent; if (std::any_of(gaits.begin(), gaits.end(), [](auto& x) { return !x.clip; })) { auto own = gaits; auto* k = findPreset("kratos"); auto sk = std::make_shared<Skeleton>(loadModel(g, k->wad, k->model).skeleton); auto a = std::make_shared<AnimPackage>(g, k->wad, "ANM_" + k->model, *sk); take(*a, *sk); lent_ = a; lentSk_ = sk; const float size = s.borrow(a, sk); static const char* names[]{"standing", "walking", "jogging", "running"}; for (size_t i = 0; i < 4; ++i) if (!own[i].clip && gaits[i].clip) { gaits[i].speed *= size; borrowed = true; lent += (lent.empty() ? "" : ", ") + std::string(names[i]); } }
    // Clips are authored facing the way they travel. A standing clip has no travel: take the quarter turn that brings its hips closest to the walk's.
    if (gaits[Idle].clip && gaits[Walk].clip) { auto face = [&](const Gait& q) { const bool other = s.anims && q.clip->rigHash() == s.anims->rig().hash; auto& sk = other ? s.items[0].model->model.skeleton : *lentSk_; auto& an = other ? *s.anims : *lent_; const int l = sk.find("JOLeftUpperLeg1"), r = sk.find("JORightUpperLeg1"); V3 d{}; if (l < 0 || r < 0) return 0.f; for (int k = 0; k < 8; ++k) { AnimPose p; q.clip->sample(float(q.clip->frames() - 1) * float(k) / 8, an.rig(), p); auto w = poseWorld(sk, an.rig(), p); for (int c = 0; c < 3; ++c) (&d.x)[c] += w[size_t(r)].m[3][c] - w[size_t(l)].m[3][c]; } return std::atan2(d.x, d.z); }; const float q = 1.5707963f; gaits[Idle].heading = gaits[Walk].heading + q * std::round(std::remainder(face(gaits[Idle]) - face(gaits[Walk]), 4 * q) / q); }
    if (borrowed) note = s.def.label + " has no clip of its own for " + lent + " in the game's files. These are borrowed from Kratos, fitted by joint name.";
    if (!gaits[Idle].clip && !gaits[Walk].clip) throw std::runtime_error("no movement clips found");
}
void Walker::step(float dt, V3 wish, int want, Ground* ground) {
    dt = std::min(dt, .1f); const bool go = len(wish) > .01f; want = go ? want : Idle; while (want > Idle && !gaits[size_t(want)].clip) --want; if (!gaits[size_t(want)].clip) want = Idle;
    auto& g = gaits[size_t(want)]; if (want != gait || fresh_) { // same foot at the same share of the cycle, as the game's blends do
        const auto& old = gaits[size_t(gait)]; const float part = gait != Idle && want != Idle && old.clip ? time_ / std::max(old.clip->seconds(), .01f) : 0; time_ = part * (g.clip ? g.clip->seconds() : 0); gait = want; if (!fresh_) s_.fade(.22f); }
    if (go) { const float to = std::atan2(wish.x, wish.z); float d = std::remainder(to - yaw, 6.2831853f); const float most = 9 * dt; yaw += std::clamp(d, -most, most); V3 next = at + V3{std::sin(yaw), 0, std::cos(yaw)} * (g.speed * dt); at = ground ? ground->move(at, next) : next; }
    if (fresh_) { float y; if (ground && ground->height(at, 1, 4, y)) at.y = y; shownY_ = at.y; } shownY_ += (at.y - shownY_) * (1 - std::exp(-14 * dt));
    if (!g.clip) return; time_ += dt; if (const float e = g.clip->seconds(); e > 0) time_ = std::fmod(time_, e); const float t = yaw - g.heading, c = std::cos(t), n = std::sin(t); M44 m; m.m[0][0] = m.m[2][2] = c; m.m[0][2] = -n; m.m[2][0] = n; m.m[3][0] = at.x; m.m[3][1] = shownY_; m.m[3][2] = at.z; s_.walk(*g.clip, time_, m, dt, fresh_); fresh_ = false;
}
}
