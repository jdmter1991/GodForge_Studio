#include "render/renderer.h"
#include <cstdio>
using namespace gf;
int main(int, char**) try {
    Game g(Game::detect().at(0)); Renderer r(g); auto m = r.upload(loadModel(g, "r_heroa00", "heroa00"));
    for (auto& p : m->parts) { auto n = lower(p.label); p.visible = p.lod == 0 && ((p.group >= 132 && p.group <= 150) || (p.group >= 169 && p.group != 174 && p.group != 175) || n.rfind("defense0_", 0) == 0 || n == "defense01_chains"); }
    std::string out = "../_research/out/r"; Camera cam; cam.target = {0, 1.0f, 0}; cam.dist = 3.6f; cam.yaw = 3.44f; ViewSettings vs; r.render({m}, cam, vs, 900, 1200); savePng(out + "/a.png", r.readback());
    cam.target = {0, 1.80f, -.05f}; cam.dist = .75f; cam.yaw = 3.39f; r.render({m}, cam, vs, 1200, 1200); savePng(out + "/b.png", r.readback());
    cam.target = {0, 1.83f, -.08f}; cam.dist = .28f; r.render({m}, cam, vs, 1200, 1200); savePng(out + "/c.png", r.readback()); return 0;
} catch (const std::exception& e) { fprintf(stderr, "error: %s\n", e.what()); return 1; }
