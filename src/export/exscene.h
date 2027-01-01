#pragma once
// Renderer-independent description of a posed, equipped character. Every exporter (GLB/Blender, Jedi Academy, package) starts here.
#include "render/scene.h"
#include "json.hpp"
namespace gf {
struct ExJoint { std::string name; int parent = -1; M44 world, invBind; int item = 0, instance = 0, source = -1; };
struct ExSurface { std::string name, label; int material = -1, item = 0, instance = 0; std::vector<V3> pos, nrm; std::vector<V4> tan; std::vector<V2> uv, uv1; std::vector<std::array<uint16_t, 4>> joints; std::vector<V4> weights; std::vector<uint32_t> indices; };
struct ExMaterial { std::string name, id, wad, shader; ShadingSource source{}; std::map<std::string, std::string> slots; int item = 0; uint32_t index = 0; bool cutout = false, skin = false; std::shared_ptr<BakeResult> bake; };
struct ExClip { std::string name; uint64_t hash = 0; float fps = 30; uint32_t frames = 0; std::string note; std::vector<std::vector<M44>> world; /* [frame][joint] */ };
struct ExScene { std::string id, label; std::vector<ExJoint> joints; std::vector<ExSurface> surfaces; std::vector<ExMaterial> materials; nlohmann::json meta; int find(std::string_view joint) const; };
/// Collects what is visible right now: chosen armor, weapon ranks and weapon states. Effect-only and transparent overlay passes are listed in meta, not exported as surfaces.
ExScene gatherScene(Scene&);
/// Runs the original pixel shaders in UV space, one material at a time.
void bakeScene(ExScene&, Scene&, Renderer&, uint32_t size, const std::function<bool(size_t, size_t, const std::string&)>& progress = {});
/// Samples every frame of an act for the character and its attached weapons (weapon clips of the same name play in sync).
ExClip sampleAct(const ExScene&, Scene&, int act, int clip = -1);
struct GlbOptions { bool embedTextures = true; };
void writeGlb(const fs::path&, const ExScene&, const std::vector<ExClip>&, const GlbOptions& = {});
Image8 toBytes(const Image&, bool srgb); std::vector<uint8_t> encodePng(const Image8&); std::vector<uint8_t> encodeJpg(const Image8&); std::vector<uint8_t> encodePng(const Image&, bool srgb); std::vector<uint8_t> encodeJpg(const Image&, bool srgb); /* quality 95, alpha dropped */
}
