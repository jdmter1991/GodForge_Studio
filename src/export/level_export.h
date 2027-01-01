#pragma once
// Writes what a level view shows to one GLB: a node per placement, meshes shared between placements, flat maps baked from the original shaders.
#include "render/level_view.h"
namespace gf {
struct LevelExportOptions { uint32_t size = 0; /* picture size; 0: as large as each material's own textures */ bool textures = true, objects = true; V3 center; float radius = 0; /* metres around center; 0: everything */ bool decals = true; const SceneLight* light = nullptr; /* sun and lamps to write along */ };
struct LevelExportStats { size_t nodes = 0 /* placed meshes */, decals = 0, lights = 0, meshes = 0, materials = 0, triangles = 0, skippedPlacements = 0; std::vector<std::string> notes; };
/// Finest detail of every placement in a shown layer. `progress` may return false to stop.
LevelExportStats exportLevel(const fs::path&, const LevelView&, Renderer&, const LevelExportOptions&, const std::function<bool(const std::string&)>& progress = {});
}
