#include "render/renderer.h"
#include "resources/animation.h"
#include <cstdio>
#include <algorithm>
using namespace gf;
int main(int argc, char** argv) try { bool sweep = argc > 1 && std::string(argv[1]) == "sweep";
    Game g(Game::detect().at(0)); Model mdl = loadModel(g, "r_heroa00", "heroa00"); AnimPackage pk(g, "r_heroa00", "ANM_heroa00", mdl.skeleton); auto& rig = pk.rig(); size_t clips = 0, bad = 0, fail = 0, nan = 0; double unit = 0; std::map<std::string, int> errs; std::map<int, int> ops;
    printf("acts %zu rig %u/%u driven %zu worst %.3f\n", pk.acts().size(), rig.channelCount, rig.jointCount, rig.drivenJoints.size(), rig.worstMatch);
    if (sweep) for (auto& a : pk.acts()) { if (!a.error.empty()) { ++bad; ++errs[a.error]; } for (auto& c : a.clips) { ++clips; if (!c.hasSkin) { ++errs["no skin"]; continue; } try { auto s = pk.clip(a, c); for (auto& [o, n] : s->opcodes()) ops[o] += int(n); AnimPose p; for (float f : {0.f, s->frames() * .37f, float(s->frames() - 1)}) { s->sample(f, rig, p); for (auto& j : p.channels) { double l = std::sqrt(j.rot.x * j.rot.x + j.rot.y * j.rot.y + j.rot.z * j.rot.z + j.rot.w * j.rot.w); if (!std::isfinite(l + j.pos.x + j.pos.y + j.pos.z)) ++nan; unit = std::max(unit, std::fabs(l - 1)); } } } catch (const std::exception& e) { ++fail; ++errs[e.what()]; } } }
    printf("clips %zu bad acts %zu fail %zu nan %zu maxUnitErr %.4g\n", clips, bad, fail, nan, unit); for (auto& [e, n] : errs) printf("  %d x %s\n", n, e.c_str()); for (auto& [o, n] : ops) printf(" %02x:%d", o, n); puts("");
    Renderer r(g); auto m = r.upload(std::move(mdl)); for (auto& p : m->parts) { auto n = lower(p.label); p.visible = p.lod == 0 && ((p.group >= 132 && p.group <= 150) || (p.group >= 169 && p.group != 174 && p.group != 175) || n.rfind("defense0_", 0) == 0 || n == "defense01_chains"); }
    for (int i = 1; i < argc; ++i) { int a = pk.find(argv[i]); if (a < 0) { printf("no act %s\n", argv[i]); continue; } auto& act = pk.acts()[size_t(a)]; for (auto& c : act.clips) printf("%s | %s %.2fs\n", act.name.c_str(), c.name.c_str(), c.duration); auto s = pk.clip(act, act.clips[0]); Image strip{4 * 480, 640, std::vector<float>(4 * 480 * 640 * 4)};
        for (uint32_t k = 0; k < 4; ++k) { AnimPose p; s->sample((s->frames() - 1) * k / 3.f, rig, p); auto w = poseWorld(m->model.skeleton, rig, p); r.updateSkin(*m, w); auto& pv = w[size_t(m->model.skeleton.find("JOPelvis1"))]; Camera cam; cam.target = {pv.m[3][0], pv.m[3][1], pv.m[3][2]}; cam.dist = 4; cam.yaw = 3.6f; r.render({m}, cam, {}, 480, 640); Image im = r.readback(); for (uint32_t y = 0; y < 640; ++y) memcpy(&strip.rgba[(y * strip.w + k * 480) * 4], &im.rgba[y * 480 * 4], 480 * 16); }
        savePng("../_research/out/r/anim" + std::to_string(i) + ".png", strip); }
    return 0;
} catch (const std::exception& e) { fprintf(stderr, "error: %s\n", e.what()); return 1; }
