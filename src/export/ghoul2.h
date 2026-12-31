#pragma once
// Ghoul2 (Jedi Academy) model and skeleton files, written from the public structure definitions; limits are checked, never worked around.
#include "core/common.h"
namespace gf {
/// 3x4 column-vector transform, the way Ghoul2 stores bones.
struct M34 { float m[3][4]{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}; };
M34 operator*(const M34&, const M34&); M34 inverse(const M34&); V3 point(const M34&, V3); V3 dir(const M34&, V3); M34 rigid(const M34&); /* nearest pure rotation + translation */
struct GlaBone { std::string name; uint32_t flags = 0; int parent = -1; M34 base, baseInv; };
constexpr uint32_t kGlmMaxVerts = 999, kGlmMaxTris = 1990, kGlmMaxBoneRefs = 32, kSkinMaxSurfaces = 128;
/// Frames hold one parent-relative delta per bone: skin(child) = skin(parent) * frame.
class Gla { public: std::string name; float scale = 1; std::vector<GlaBone> bones; uint32_t frames = 0;
    static Gla read(View); void write(const fs::path&) const; std::vector<uint8_t> bytes() const; int find(std::string_view) const;
    M34 get(uint32_t frame, uint32_t bone) const; void addFrame(const std::vector<M34>& local); std::vector<M34> skin(uint32_t frame) const; float worstClamp = 0; /* largest distance cut off by the format's +-512 unit range */
private: std::vector<std::array<uint16_t, 7>> pool_; std::vector<uint32_t> index_; std::unordered_map<std::string, uint32_t> map_; };
struct GlmVertex { V3 n, p; V2 uv; std::array<int, 4> bone{}; std::array<float, 4> weight{}; };
struct GlmSurface { std::string name, shader; uint32_t flags = 0; int parent = -1; std::vector<GlmVertex> verts; std::vector<uint32_t> tris; };
struct Glm { std::string name, anim; uint32_t bones = 0; std::vector<GlmSurface> surfaces; static Glm read(View, int lod = 0); std::vector<uint8_t> bytes() const; /* throws when an engine limit is exceeded */ };
/// Static MD3 (one frame) with optional tags; positions are stored in 1/64 unit steps.
struct Md3Tag { std::string name; M34 at; };
std::vector<uint8_t> writeMd3(const std::string& name, const std::vector<GlmSurface>&, const std::vector<Md3Tag>& = {});
/// Cuts a surface into pieces within the vertex, triangle and bone-reference limits.
std::vector<GlmSurface> splitSurface(const GlmSurface&);
}
