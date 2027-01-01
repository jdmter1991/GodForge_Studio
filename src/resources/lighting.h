#pragma once
// The game's own lights and lighting zones (sun, lamps, haze, sky light, exposure). Layout and evidence: docs/LEVELS.md
#include "resources/level.h"
namespace gf {
enum class LightType : uint32_t { Spot, Point, Sun, Fill };
/// One light resource. Field names are the game's own, read from its reflection table.
struct LightDef { std::string name, projector; LightType type = LightType::Spot; uint32_t bake = 0, category = 0, layer = 0; float ev = 0 /* log2 of the radiance; -10 is off */; V3 color{1, 1, 1}; float angularSize = 0, size = 0, cullDistance = 0, cullFade = 0, rangeOverride = -1, cone = 0, penumbra = 0, dropoff = 0, sourceStart = 0, shadowReach = 0, shadowBias = 0, shadowFilter = 0; uint32_t shadowSize = 0; bool fogOnly = false, particlesOnly = false, mirror = false, castsShadow = false; M44 local; };
LightDef decodeLight(View, std::string name);
/// What a settings record controls (the class number in the file).
enum class ZoneKind : uint32_t { SkyLight = 0x28, Shadows = 0x29, Occlusion = 0x2A, Exposure = 0x2B, ColorCorrection = 0x2C, Vignette = 0x2D, Bloom = 0x30, Fog = 0x31, VolumeFog = 0x32, Scattering = 0x33, Reflections = 0x34, Wind = 0x76, LightCategories = 0x38 };
/// Values left out by the authors are absent, not zero: another zone supplies them.
struct ZoneSetting { std::string name, texture; ZoneKind kind{}; std::map<std::string, float> values; std::map<std::string, V3> colors; float get(const char* k, float otherwise) const { auto i = values.find(k); return i == values.end() ? otherwise : i->second; } };
std::optional<ZoneSetting> decodeZoneSetting(View, std::string name); // nothing for record classes that are not described yet
struct PlacedLight { LightDef def; M44 world; int node = -1; V3 pos() const { return {world.m[3][0], world.m[3][1], world.m[3][2]}; } V3 dir() const; /* the way the light travels */ };
/// One settings object of a level or lighting archive with everything it sets.
struct LightZone { std::string name, state; /* outermost object below the archive's root */ int node = -1; std::vector<ZoneSetting> settings; const ZoneSetting* find(ZoneKind) const; };
/// Baked indirect light: a box of light probes. Sparse volumes go through an index of 4 m cells (16 voxels of 0.25 m) into an atlas of small bricks.
struct GiVolume { std::string name, texture; /* eight-digit prefix of its volume textures; empty when none has fitting dimensions */ M44 world; /* unit cube to world */ V3 size, tint{1, 1, 1}; float voxel = 0, priority = 0; /* where volumes overlap the higher one counts */ int node = -1; bool sparse = false; };
struct GiData { Volume sh[4], index; std::array<V4, 3> lo, range; /* of the direction-dependent coefficients */ };
GiData loadGi(const Wad&, const GiVolume&);
struct LevelLighting { std::vector<GiVolume> volumes; std::vector<PlacedLight> lights; std::vector<LightZone> zones; size_t undecoded = 0; };
LevelLighting loadLighting(const Wad&, const LevelScene&);
/// Name of the state object (…snowcubes, …fogcubes, …fxstorm) a node belongs to; empty when it belongs to none.
std::string lightingState(const LevelScene&, int node);
}
