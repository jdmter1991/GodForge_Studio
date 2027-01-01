#pragma once
// What a walking figure stands on and bumps into: the game's own collision bodies, and where a place has none, the visible geometry.
#include "core/common.h"
#include <functional>
#include <map>
namespace gf {
struct GroundTri { V3 a, b, c; bool snow = false; /* surface of deep snow: feet go through it */ uint8_t from = Seen; enum : uint8_t { Seen = 0 /* visible surface */, Body = 1 /* collision that stops the player */, Lens = 2 /* collision that stops the camera */ }; };
class Ground {
public:
    /// Adds every triangle that may touch the box. Called once per tile, when somebody first comes near it.
    using Source = std::function<void(V3 lo, V3 hi, std::vector<GroundTri>& out)>;
    explicit Ground(Source s) : source_(std::move(s)) {}
    /// Highest floor between p.y - down and p.y + up. Walls and steep slopes are no floor.
    bool height(V3 p, float up, float down, float& y);
    /// Where somebody ends up who walks from one point towards another: along walls, up and down steps, never off an edge.
    V3 move(V3 from, V3 to);
    /// How much of the way between two points is free, 0 to 1: keeps a following camera on this side of walls.
    float clear(V3 from, V3 to);
    std::function<float(V3)> snowDepth; /* how far feet sink in at a point of a deep snow surface, in metres */
    float radius = .32f, stepUp = .55f, stepDown = 1.2f, tall = 1.6f;
private:
    struct Tile { std::vector<GroundTri> tris; std::vector<std::vector<uint32_t>> cells; }; Tile& tile(int x, int z); template <class F> void near_(V3 p, float r, F f);
    Source source_; std::map<std::pair<int, int>, Tile> tiles_;
};
/// The point of a triangle closest to p.
V3 closestOnTriangle(V3 p, V3 a, V3 b, V3 c);
}
