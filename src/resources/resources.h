#pragma once
// Decoders: textures (GNF), geometry, skeletons, materials, shader reflection.
#include "archives/archives.h"
#include <dxgiformat.h>
namespace gf {
// ---- textures ----
struct Mip { uint32_t w, h; size_t offset, rowPitch, size; };
struct Texture {
    std::string name, source; uint64_t hash = 0; uint32_t width = 0, height = 0; DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN; uint32_t gnfFormat = 0, gnfNumType = 0;
    std::array<uint8_t, 4> swizzle{4, 5, 6, 7}; // GNF destination select: 0=0 1=1 4..7=RGBA
    uint32_t pages = 0, columns = 0; V2 cell{1, 1}; // several pictures in one texture: how many, per row, size of one (0 pages: a single picture)
    std::vector<Mip> mips; std::vector<uint8_t> pixels; // linear (detiled), original block compression preserved
};
Texture decodeGnf(View gnf, uint32_t missingMips = 0, uint32_t layers = 1, uint32_t layer = 0, bool plain = false); // missingMips: largest mips left out of the data
struct Volume { uint32_t w = 0, h = 0, d = 0, bytes = 0; DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN; std::vector<uint8_t> pixels; };
Volume decodeVolume(View gnf); Texture decodeCube(View gnf); // cube: six faces after each other, each with its mips
std::vector<uint8_t> textureBytes(const Game&, const Wad&, const std::string& entryName); // whole GNF image, empty when missing
void detile(const uint8_t* src, size_t srcSize, uint8_t* dst, uint32_t elemsW, uint32_t elemsH, uint32_t bytesPerElem);
uint64_t textureHashFromName(std::string_view name);
/// Resolves full-resolution streamed mips, falling back to the WAD-resident tail.
std::optional<Texture> loadTexture(const Game&, const Wad&, const std::string& entryName, uint32_t limit = 0);
// ---- geometry ----
struct Attribute { uint8_t semantic, type, count, offset, buffer; };
struct SubMesh {
    int group = 0, part = 0, lod = 0; uint16_t bone = 0; uint32_t material = 0, draw = 0; uint64_t streamHash = 0; std::array<float, 4> partDistances{}; V3 quantScale, quantBias; std::vector<Attribute> attributes;
    std::vector<V3> pos, nrm; std::vector<V4> tan; std::array<std::vector<V2>, 4> uv; std::vector<V4> color, tint, leaf; /* leaf: offset to the point a leaf turns about, and how far it bends */ std::vector<uint8_t> secondFrame; /* packed turn from the first texture set's tangent to the second's */ std::vector<std::array<uint16_t, 4>> joints; std::vector<V4> weights; /* as in the file, never changed */ std::vector<V4> hair; /* GodForge's own: two hair joints, the first one's share, and how far the point swings with them on top of its weights */ std::vector<uint32_t> indices;
    bool skinned() const { return !joints.empty(); } std::string dataSource, error;
};
struct Mesh { std::string name; std::vector<SubMesh> parts; std::vector<std::string> poseDrivers; uint32_t groupCount = 0; std::shared_ptr<const class ShapeSet> shapes; /* see shapes.h; null when it has none */ std::string shapeError; };
/// decodeVertices=false reads only the definition records (fast listing).
Mesh loadMesh(const Game&, const Wad&, size_t mgEntry, bool decodeVertices = true);
Mesh decodeMeshDefinition(View def);
void decodeSubMeshVertices(SubMesh&, View def, View data);
// ---- skeleton ----
struct Bone { std::string name; int parent = -1; uint16_t flags = 0; uint16_t firstChild = 0xFFFF, nextSibling = 0xFFFF; M44 local, world, invBind; /* stays identity when the rig stores none: its vertices are in joint space already */ bool hasInvBind = false; };
struct SkeletonValue { std::string name; uint32_t id = 0; };
struct Skeleton { std::string name, sourcePath; std::vector<Bone> bones; std::vector<SkeletonValue> values; /* numbers clips move besides the joints, in the clips' order */ int find(std::string_view) const; void updateWorld(); };
Skeleton decodeSkeleton(View, std::string name);
// ---- materials ----
struct MatParam { uint64_t name, layer; uint8_t type, size; uint16_t offset; float uiScale; };
struct MatTexture { uint16_t slot; uint8_t flag; uint32_t child; float tile; uint8_t kind = File; enum : uint8_t { None = 0, File = 1, Live = 2 /* a texture the game draws while it runs: child counts into Material::maps */ }; };
struct MaterialVariant { uint64_t name = 0; /* hash, see nameHash */ std::string tag; /* its first six letters */ std::string material; };
struct MatShader { std::string name; Guid guid; int entry = -1; std::string wad; };
struct Material {
    std::string name; uint64_t id = 0; /* hash of its authored name */ Guid guid{}; std::string wad; size_t entry = 0; uint32_t flags = 0; std::vector<MatParam> params; std::vector<MatTexture> textures; std::vector<uint8_t> constants;
    std::array<Guid, 8> maps{}; Guid target{}; /* the live maps this material reads, and the one it is drawn into */
    std::vector<std::string> textureNames, subMaterials; std::vector<MaterialVariant> variants; /* replacements an item can ask for */ std::vector<MatShader> shaders; std::vector<uint8_t> raw;
};
Material decodeMaterial(const Wad&, size_t entry);
/// A texture the game draws from above while it runs: wave heights, water masks, pressed snow.
struct LiveMap { std::string name; Guid id{}; float clear[4]{}; uint16_t w = 0, h = 0; V3 area; /* metres */ };
LiveMap decodeLiveMap(View, std::string name);
std::vector<LiveMap> liveMaps(const Wad&);
// ---- shader reflection ----
struct ShaderVar { std::string name, cls; uint32_t offset, size, rows, cols, elements; uint32_t startTexture = ~0u, textureCount = 0; };
struct ShaderBinding { std::string name; uint32_t kind; uint32_t slot, count; uint32_t dim; }; // kind: D3D_SHADER_INPUT_TYPE
struct ShaderSig { std::string semantic; uint32_t index, reg, sysValue, compType; uint8_t mask, used; };
struct ShaderInfo { std::string stage; uint32_t instructions = 0; std::vector<ShaderBinding> bindings; std::map<std::string, std::vector<ShaderVar>> cbuffers; std::vector<ShaderSig> inputs, outputs; std::map<std::string, uint32_t> cbTextureBase; };
View shaderBytecode(View resource); // DXBC container inside a type 0x0B resource
ShaderInfo reflectShader(View dxbc);
std::string disassembleShader(View dxbc);
/// Whether the code reads the value `name` of a constant buffer. Reflection does not say so for values inside the big shared blocks.
bool shaderReads(View dxbc, const ShaderInfo&, std::string_view name);
/// Material texture slot -> semantic name taken from the original shader ("layer_0_1__diffuse", "Tat_alpha", ...).
std::map<uint32_t, std::string> materialSlotNames(const ShaderInfo&);
uint32_t materialTextureBase(const ShaderInfo&);
// ---- model assembly ----
struct ModelDef { std::string name, wad; int mdl = -1, mg = -1, go = -1; std::vector<std::string> materials; };
std::vector<ModelDef> listModels(const Wad&);
class HelperRig;
/// One lock of hair or fur: a helper joint of GodForge that swings about `root`. `follow`: the game joints its skin hangs on.
struct HairLock { int joint = -1; V3 root, tip; bool head = false; std::vector<std::pair<int, float>> follow; };
/// Where a lock's joint is while nothing swings.
M44 hairRest(const HairLock&, const Skeleton&, const std::vector<M44>& world);
struct Model { ModelDef def; Mesh mesh; Skeleton skeleton; std::shared_ptr<const HelperRig> rig; /* moves the helper joints after every pose; may be null, see rig.h */ std::vector<HairLock> hair; };
Model loadModel(const Game&, const std::string& wad, const std::string& modelName);
}
