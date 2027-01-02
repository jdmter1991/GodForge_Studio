#pragma once
// Level geometry: the scene tree of placed objects and the instanced static meshes. Layout: docs/LEVELS.md
#include "resources/collision.h"
namespace gf {
/// How a plant answers to the wind (`WLP_…` records). Field order is that of the original windleaves shader, which reads it as it is.
struct PlantWind { float highSpeed = 0, lowSpeedDensity = 0, highSpeedDensity = 0, weightScale = 0, bend = 1; uint32_t rotation = 0; float stretch = 0, windAtPivot = 0, spring = 0, damping = 0; uint32_t tree = 0; float treeBend = 1, treeWeight = 0, treeHeight = 100, treeLag = 0, unused = 0; }; static_assert(sizeof(PlantWind) == 64);
PlantWind decodePlantWind(View);
struct LevelNode { std::string name, proto; int parent = -1, joint = -1; size_t instance = 0, prototype = 0; M44 world; bool cyclic = false; bool collisionOff = false; /* flag 0x10000 at +0x64: its collision is off until a script switches it on (inferred) */ };
struct LodRange { float from, to; uint16_t begin, end; }; // distances in metres; draw indices
/// One placed object. `attach` is zero for geometry that never moves; then the matrix is world space.
struct StaticCluster { M44 world; V3 center; float radius = 0; uint64_t attach = 0; int joint = -1; std::vector<LodRange> lods; };
struct StaticDraw { uint16_t box, cluster, part, object; uint32_t flags; };
struct StaticObject { uint64_t id = 0; std::vector<Guid> path; };
struct StaticMesh { std::string name; size_t entry = 0; Mesh mesh; std::vector<std::string> materials; std::vector<M44> boxes; /* unit cube [-1,1] to a part's bounding box */ std::vector<StaticCluster> clusters; std::vector<StaticDraw> draws; std::vector<StaticObject> objects; std::vector<size_t> partOffsets; };
/// Definition only: reads the two halves of a static mesh resource. Vertices are filled in by loadStaticMesh.
StaticMesh decodeStaticMesh(View data); StaticMesh loadStaticMesh(const Game&, const Wad&, size_t smshEntry, bool vertices = true);
struct LevelModel { std::string model; int node; }; struct LevelLight { int node; size_t entry; }; struct LevelBody { int node; size_t entry; M44 world; /* of the joint that carries it */ };
struct LevelScene { std::string wad; std::vector<LevelNode> nodes; std::vector<LevelModel> models; std::vector<LevelLight> lights; std::vector<LevelBody> bodies; std::vector<size_t> meshes; std::unordered_map<size_t, std::vector<size_t>> winds; /* prototype -> its WLP_ records */ std::unordered_multimap<Guid, int, GuidHash> byKey; /* path key -> nodes */ std::map<size_t, int> rigSize; std::unordered_map<Guid, size_t, GuidHash> protoByGuid; size_t unresolved = 0;
    /// Nodes along an object's path, outermost first. Paths skip grouping nodes, and leave out nodes that were baked away.
    std::vector<int> chain(const StaticObject&) const;
    /// The wind record of a placed object: its own or that of the object it is part of. 0 = it stands still. `several` tells when that object lists more than one.
    size_t windOf(int node, bool* several = nullptr) const; };
/// Moves attached placements to the world with the rest pose of the object that carries them. Returns, per attach ID, the owning node.
struct LevelGeometry { LevelScene scene; std::vector<StaticMesh> meshes; std::map<uint64_t, int> owners; std::vector<std::string> errors; size_t empty = 0, unsure = 0, unplaced = 0; };
LevelGeometry loadLevel(const Game&, const std::string& wad, bool vertices, const std::function<void(const std::string&)>& progress = {});
LevelScene loadLevelScene(const Wad&);
}
