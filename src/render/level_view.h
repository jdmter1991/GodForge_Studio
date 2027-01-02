#pragma once
// A game level in the viewport: static meshes with their placements, plus the separately modelled objects placed in it.
#include "render/renderer.h"
#include "resources/level.h"
#include "resources/neighbors.h"
#include "render/scene_light.h"
#include "render/ground.h"
#include "index/index.h"
namespace gf {
/// Meaning of the draw flags, read off the authored names (…_noshadow, …_shadowproxy, …_reflect_proxy); see docs/LEVELS.md.
constexpr uint32_t kDrawMainView = 0x80, kDrawShadow = 0x100, kDrawReflection = 0x08;
struct LevelLayer { std::string name; bool shown = true; size_t placements = 0; Season season = Season::Any; };
class LevelView {
public:
    /// The index tells where materials live that a level only refers to; without it those stay grey.
    LevelView(const Game& g, Renderer& r, const Index* index = nullptr) : game_(g), r_(r), index_(index) {}
    /// Adds a level. Several can be shown together: neighbouring archives share one world space.
    void load(const std::string& wad, const std::function<void(const std::string&)>& progress = {}, const std::atomic<bool>* cancel = nullptr, bool backdrop = false); /* backdrop: sky and distant scenery, not something to look around in */ void showSeason(Season);
    /// Adds the areas the game keeps loaded together with the first one, nearest relation first, until video memory gets tight.
    std::vector<std::string> loadNeighbors(const std::function<void(const std::string&)>& progress = {}, const std::atomic<bool>* cancel = nullptr); /* returns the ones added; `problems` names those there was no room for */
    /// Chooses detail levels for a camera position like the game does (distance ranges in metres times `scale`). scale 0: finest detail everywhere.
    /// With `viewProj`, placements outside the picture are left out, except close ones that can throw a shadow into it.
    void select(V3 eye, float scale = 1, const M44* viewProj = nullptr); std::vector<std::shared_ptr<RenderModel>> drawList() const; void frame(Camera&) const; /// Named places to jump to (chests, doors, encounters, ...).
    std::vector<std::pair<std::string, V3>> places; static void lookFrom(Camera&, V3 eye, float yaw);
    struct Entry { std::shared_ptr<StaticMesh> mesh; std::shared_ptr<RenderModel> model; std::vector<int> layer, plant; /* per draw; plant: number in `plants` from 1, 0 stands still */ std::vector<std::vector<M44>> buckets; };
    std::vector<std::string> wads; std::vector<Entry> entries; std::vector<LevelLayer> layers; bool showObjects = true; struct Placed { std::shared_ptr<RenderModel> model; std::vector<std::pair<M44, int>> at; std::vector<int> plant; /* like Entry::plant */ float radius = 0; /* about its own origin */ }; std::vector<Placed> objects; struct Decal { ProjectedDecal box; int layer = 0; }; std::vector<Decal> decals; std::vector<ProjectedDecal> shownDecals; struct Effect { PlacedFx fx; std::shared_ptr<GpuMaterial> material; M44 node; int layer = 0; bool follow = false; std::string obstacle; /* why it is not drawn */ }; std::vector<std::unique_ptr<Effect>> effects; std::vector<FxSpawn> shownEffects; std::vector<PlantSpot> plants; std::vector<SnowFeed> shownSnow; /* set by select */
    /// Surfaces near a box, for walking: the game's collision bodies and the visible surfaces without plants, decals, water and skies.
    void solids(V3 lo, V3 hi, std::vector<GroundTri>& out) const;
    /// The game's collision as triangles to look at: orange stops the character, red is an invisible wall, blue stops only the camera.
    void showBodies(std::vector<V3>& corners, std::vector<uint32_t>& colors) const;
    struct Solid { V3 lo, hi; int layer = 0; int wall = -1; /* the layer of a wall that scripts switch */ uint8_t from = 0; /* GroundTri::from */ std::string name; std::vector<V3> tris; bool barrier = false; /* an invisible wall by the game's own naming */ }; std::vector<Solid> bodies; /* the game's own collision, in level space */ bool useBodies = true; bool stands(const Solid& s) const { return (s.layer < 0 || layers[size_t(s.layer)].shown) && (s.wall < 0 || layers[size_t(s.wall)].shown); }
    std::vector<std::string> problems; size_t placements = 0, triangles = 0, scripted = 0, lights = 0; V3 lo, hi; // box around the bulk of the visible placements
private: const Game& game_; Renderer& r_; const Index* index_;
};
/// Archives that hold placed static geometry.
bool hasLevel(const Wad&);
}
