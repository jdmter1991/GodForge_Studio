#pragma once
// D3D11 renderer that executes the game's ORIGINAL material pixel shaders (read from the user's local install) into the
// original G-buffer layout, then resolves lighting with GodForge's own studio lighting (not the game's lighting).
#include "resources/motion.h"
#include "resources/particles.h"
#include "resources/resources.h"
#include <functional>
#include <d3d11_4.h>
#include <mutex>
#include <wrl/client.h>
namespace gf {
template <class T> using Com = Microsoft::WRL::ComPtr<T>;
enum class ShadingSource { Original, Fallback, Custom };
/// User-supplied replacement for one material. Empty paths keep the game's own map where it has one (normal) or a constant.
struct MaterialOverride { fs::path color, normal, roughness; float roughnessValue = .6f, metalness = 0, alphaCutoff = .1f; bool useOriginalNormal = true; };
struct Vertex { V3 p, n; V4 t; V2 uv0, uv1; uint16_t j[4]; float w[4]; V4 c{0, 0, 0, 0}; /* painted layer blend */ V4 tint{1, 1, 1, 1}; /* vertex color */ uint32_t frame2 = 62; /* 62: same tangent for both texture sets */ };
struct GpuTexture { Com<ID3D11ShaderResourceView> srv; uint32_t w = 0, h = 0, mips = 0; DXGI_FORMAT format{}; std::string name, source; uint32_t pages = 0; V4 sheet; /* several pictures in one: how many, columns, 1/columns, size of one */ };
/// The game cuts hair, fur and cloth edges out in a separate depth pass that runs its own original pixel shader.
struct DepthStage { std::vector<uint64_t> keys; /* per binding: sampler number, or fingerprint of the buffer layout */ std::string name; ShaderInfo info; Com<ID3D11PixelShader> ps; Com<ID3D11VertexShader> vs, vsBake; Com<ID3D11InputLayout> il; std::array<ID3D11ShaderResourceView*, 128> srvs{}; };
struct GpuMaterial { std::vector<uint64_t> keys; DepthStage cut; DepthStage glass; /* the original forward shader of transparent surfaces and skies */ DepthStage spark, bend; ShaderInfo sparkVs, bendVs; /* the original pairs that draw particles, and that bend the picture behind them */ bool sky = false; bool cutout() const { return cut.ps != nullptr; } bool feed = false; /* only fills the pressed-snow map */ bool projected = false; /* decal cast onto whatever lies inside a box */ bool decal = false; /* blended over the finished G-buffer: color, normal and gloss with their own alpha */ bool ownDepth = false; /* walk-through snow: writes displaced depth itself, so it cannot be matched against a depth pass */ bool forward = false; /* transparent forward-pass material: skipped by the G-buffer view */
    bool flows = false; /* its original shader moves with time */ std::shared_ptr<const MaterialMotion> motion; /* values that change by themselves */ Material mat; ShaderInfo info; ShadingSource source = ShadingSource::Fallback; std::string shaderName, note; Com<ID3D11PixelShader> ps; Com<ID3D11VertexShader> vs, vsBake; Com<ID3D11InputLayout> il; std::map<uint32_t, std::string> slotNames;
    std::vector<std::shared_ptr<GpuTexture>> textures; std::vector<uint8_t> constants; std::array<ID3D11ShaderResourceView*, 128> srvs{}; float custom[4] = {.65f, 0, .1f, 0}; int customHas[4] = {}; std::optional<MaterialOverride> replaced;
};
struct GpuPart { Com<ID3D11Buffer> vb, ib; uint32_t indexCount = 0, vertexCount = 0; int group = 0, lod = 0, part = 0; uint32_t material = 0; bool visible = true; bool skinned = false; uint16_t bone = 0; std::string label; Com<ID3D11Buffer> instBuf; Com<ID3D11ShaderResourceView> instSrv; uint32_t instances = 0, capacity = 0; bool castsShadow = true, mainView = true; V3 mid; float reach = 0; /* centre and radius at rest */ std::vector<M44> at; /* placements, for sorting see-through parts */ };
struct RenderModel { Model model; std::vector<GpuPart> parts; std::vector<std::shared_ptr<GpuMaterial>> materials; std::vector<M44> skin; Com<ID3D11Buffer> boneBuf; Com<ID3D11ShaderResourceView> boneSrv; M44 placement; bool enabled = true; bool backdrop = false; /* far scenery hung around a level: the level's light probes do not belong to it */ int presser = -2; /* the material whose meshes press deep snow; -1: none, -2: not looked up */ bool instanced = false; /* level geometry: every part carries its own list of placements */ };
struct Camera { V3 target{0, 1, 0}; float yaw = .35f, pitch = .08f, dist = 3, fov = 35; bool ortho = false; float nearZ = 0, farZ = 0; /* 0: chosen from the distance */ V3 eye() const; M44 view() const; M44 proj(float aspect) const; };
/// Channels 0..7 of the original characterFX buffer, named from the head shader's blend results.
struct CharacterFx { float mud = 0, snow = 0, blood = 0, fire = 0, frost = 0, poison = 0, shock = 0, wet = 0; };
/// Everything that lights a level, ready for the graphics card. Built by SceneLighting from the game's own records.
struct SceneLight { bool ambientShadow = true; /* off where the zone sets its strength to 0 */
    struct Light { V3 color; uint32_t type; V3 pos; float r2; V3 dir; float falloff, outer, rcp; int shadow; /* which lamp shadow, or -1 */ float cull, cullFade, filter, bias; uint32_t mapSize; /* 0: throws no shadow */ }; std::vector<Light> lights; // type as in LightType; color is radiance, falloff 1/range^4
    struct Gi { Com<ID3D11ShaderResourceView> tex[5]; M44 world, inv; V3 ind, atlas; V4 lo[3], range[3]; V3 tint{1, 1, 1}; float priority = 0, step = .5f; /* distance between probes */ bool sparse = false; }; std::vector<Gi> gi;
    bool sun = false; V3 sunDir{0, 1, 0} /* towards it */, sunColor; float splits[3] = {16, 60, 200};
    Com<ID3D11ShaderResourceView> env, lut; int envMips = 0; V3 envTint{1, 1, 1}; float envTurn = 0, openSky = 1, hemisphere = 0; V4 envSh[4];
    V3 fogColor, fogLight, fogDir{0, 1, 0}; float fogFall = 0, fogPower = 1, fogDensity = 0, fogStart = 0, fogLevel = 0 /* full density below it */, skyDepth = 10000; V3 mist{1, 1, 1}; float mistDensity = 0, mistFall = 0, mistStart = 0, mistReach = 150, mistLevel = 0; float mistAbsorb = 0; V3 wind; /* metres per second */ float fogAt(float eyeY) const { return std::exp(-fogFall * std::max(eyeY - fogLevel, 0.f)); }
    float ev = 0, evRange = 0, evBias = 0, contrast = 1.3f, shoulder = 1.3f, crosstalk = .7f; V3 white[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    struct { float strength = 0, gloss = .6f, border = .15f, thickness = .6f; int steps = 128; } mirror; /* reflections of what the picture shows; the program's defaults, off unless a zone turns them on */
    struct { float start = .9f, full = 8, falloff = .85f, most = 128, mostFalloff = .2f, scale = 1, narrow = 1, wide = .7f, narrowSigma = 4.5f, wideSigma = 9; } bloom; /* the program's own defaults */ struct { V3 color; float brightness = 1, falloff = .1f, scale = 16; } vignette;
};
/// A box whose material is projected along its Y axis onto the surfaces inside.
struct ProjectedDecal { std::shared_ptr<GpuMaterial> material; M44 world, inv; float start = 0, divider = 1, alpha = 1; };
/// A mesh that feeds the pressed-snow map of a level (custom render targets), with its placements.
struct SnowFeed { std::shared_ptr<RenderModel> model; std::vector<M44> at; };
/// A particle effect at its place in a level. node: the object it hangs on. follow: falls around the camera wherever it goes (weather).
struct FxSpawn { const PlacedFx* fx = nullptr; std::shared_ptr<GpuMaterial> material; M44 world, node; bool follow = false; };
std::string fxObstacle(const PlacedFx&); // why an effect is not drawn, or nothing
struct ViewSettings { const std::vector<FxSpawn>* effects = nullptr; float effectTime = 0; /* seconds that pass for the particles; new effects first run until they are in full swing */ const std::vector<ProjectedDecal>* decals = nullptr; const std::vector<SnowFeed>* snow = nullptr; /* null: untouched, even snow */ const SceneLight* scene = nullptr; /* lit view of a level with the game's lights; null: studio light */ float evShift = 0; bool showForward = false; bool fixedLight = false; /* light stays put in the world (levels) */ float shadowReach = 0; /* metres around the target; 0: character size */ int mode = 0; float exposure = .62f /* a surface facing the lights shows close to its texture color */, keyIntensity = 3.2f, fillIntensity = .7f, rimIntensity = 2.2f, ambient = .55f, keyYaw = -.7f, keyPitch = .75f; V3 background{.16f, .17f, .19f}; bool transparent = false, wireframe = false, shadows = true, skinScatter = true, ambientShadow = true /* screen-space, as in the game */, reflections = true /* likewise, where the area has them */, bones = false, grid = true; float emissiveScale = 1; CharacterFx fx; };
/// ViewSettings::mode values
const char* const kViewModes[] = {"Lit", "Albedo", "Normal (world)", "Roughness", "Specular F0", "Metalness", "AO", "Emissive", "Scatter", "Shading model", "Part id", "Material id", "UV checker"};
struct Image { uint32_t w = 0, h = 0; std::vector<float> rgba; };
struct Image8 { uint32_t w = 0, h = 0; std::vector<uint8_t> rgba; };
struct BakeResult { Image albedo /* alpha = original cut-out coverage */, normal, orm, emissive, scatter; std::string material, shader; ShadingSource source; uint32_t covered = 0; bool hasAlpha = false; };
class Renderer {
public:
    V3 bakeEye{0, 0, 1}; /* level materials fade out close to the camera and are baked from further away */ explicit Renderer(const Game&, ID3D11Device* shared = nullptr); ~Renderer();
    ID3D11Device* device() const { return dev_.Get(); } ID3D11DeviceContext* context() const { return ctx_.Get(); }
    std::shared_ptr<RenderModel> upload(Model m); std::shared_ptr<GpuMaterial> material(const std::string& wad, const std::string& name); std::shared_ptr<GpuTexture> texture(const std::string& wad, const std::string& name);
    /// Replaces (or, with nullopt, restores) a material everywhere it is used.
    void overrideMaterial(const std::string& wad, const std::string& name, const std::optional<MaterialOverride>&); std::shared_ptr<GpuTexture> imageTexture(const fs::path&, bool srgb);
    void updateSkin(RenderModel&, const std::vector<M44>& world); void trim(); /* frees textures and materials nothing on screen uses any more */ void setInstances(GpuPart&, const std::vector<M44>&);
    std::map<std::string, std::string> materialHomes; /* material -> archive, for materials an archive only refers to */
    size_t moving = 0; /* how often the last picture used one */ float clock = 0; /* seconds for materials that move by themselves, such as running water */
    float memoryUse() const; /* share of the video memory Windows grants this program; 0 when unknown */
    uint32_t textureLimit = 0; /* largest texture edge kept in video memory; 0: full size. Set before loading materials. */
    ID3D11ShaderResourceView* render(const std::vector<std::shared_ptr<RenderModel>>&, const Camera&, const ViewSettings&, uint32_t w, uint32_t h, uint32_t firstSample = 0, uint32_t samples = 16);
    /// Samples accumulate like the game's temporal filter: pass firstSample > 0 to keep refining an unchanged view.
    Com<ID3D11ShaderResourceView> volume(const Volume&); Com<ID3D11ShaderResourceView> cube(const Texture&); // for SceneLight
    /// Draws triangles (three corners and one RGBA color each) over the last picture, hidden behind its surfaces. They are uploaded again when `stamp` changes. Further than `reach` metres they fade out.
    ID3D11ShaderResourceView* overlay(const std::vector<V3>& corners, const std::vector<uint32_t>& colors, uint64_t stamp, const Camera&, float reach);
    Image readback(); // last rendered frame, with its overlay
    /// Runs the original pixel shader once per texel of the material's UV0 chart.
    /** Edge of the largest picture a material uses, as a power of two. */ uint32_t fullSize(const GpuMaterial&) const; /** size 0: full size, at least 2048, because one chart can repeat a small detail picture many times. */
    BakeResult bake(RenderModel&, uint32_t materialIndex, uint32_t size, const CharacterFx& fx = {}, int uvSet = 0); /// One projected decal looked at along its box, on a flat surface through the middle; the picture spans the box (see cutSurface).
    BakeResult bakeBox(const ProjectedDecal&, uint32_t size);
    /// The pressed-snow map of a level: R how far the snow is pressed (of 25 cm x G), G where deep snow lies. Empty when the level has none.
    struct SnowMap { Image image; M44 view; float x = 0, z = 0; /* metres covered */ bool at(V3 world, float out[2]) const; }; SnowMap snowMap(const std::vector<SnowFeed>&);
    /// Presses the snow with the models as they stand now, for a trail; `render` does this by itself for the current pose.
    void pressSnow(const std::vector<SnowFeed>& f, const std::vector<std::shared_ptr<RenderModel>>& m) { buildSnow(&f, &m); }
    void resetSnow() { snowKey_.clear(); snowReady_ = false; }
    /// From now on bakes with this pressed-snow value (as in SnowMap) instead of untouched deep snow; null: untouched.
    void setBakeSnow(const float* v);
    const std::string& adapter() const { return adapter_; }
    std::string fxLeftOut; /* the last effect there was no room for */ size_t particles = 0; /* drawn in the last picture */
private:
    struct FxState; std::shared_ptr<FxState> fx_; Com<ID3D11ComputeShader> fxEmit_, fxMove_[2], fogCs_; struct { Com<ID3D11ShaderResourceView> srv; Com<ID3D11UnorderedAccessView> uav; } air_[3]; Com<ID3D11RasterizerState> rsFx_; uint32_t fxBatch_[4] = {}; bool fxDraw_ = false;
    void buildFx(const std::vector<FxSpawn>&); bool anyFx() const; float fxWarm(V3 eye, bool finish = false); void airBlock(std::vector<uint8_t>&, size_t at, const M44& view, const M44& proj, V3 eye); void stepFx(const ViewSettings&, const M44& view, const M44& proj, V3 eye, float dt, bool fresh); void bindFx(const ShaderInfo&, GpuMaterial&, bool vertex, const M44& view, const M44& proj, V3 eye, uint32_t w, uint32_t h); void fillFog(const std::function<void()>& inputs, const M44& view, const M44& proj, V3 eye, uint32_t sample);
    std::vector<uint8_t> constants(const ShaderInfo&, const std::string& cbuffer, const GpuMaterial&, const M44& view, const M44& proj, V3 eye, uint32_t w, uint32_t h);
    struct Target { Com<ID3D11Texture2D> tex; Com<ID3D11RenderTargetView> rtv; Com<ID3D11ShaderResourceView> srv; };
    struct GBuffer { uint32_t w = 0, h = 0; Target t[5]; Com<ID3D11Texture2D> depth; Com<ID3D11DepthStencilView> dsv; Com<ID3D11ShaderResourceView> depthSrv; };
    void ensure(GBuffer&, uint32_t w, uint32_t h); struct LampView; std::vector<LampView> lampShadows(std::vector<SceneLight::Light>&, const std::vector<std::shared_ptr<RenderModel>>&, bool draw); Target makeTarget(uint32_t w, uint32_t h, DXGI_FORMAT); Target over_; bool overShown_ = false; uint64_t overStamp_ = 0; uint32_t overCount_ = 0; Com<ID3D11Buffer> overVb_; Com<ID3D11VertexShader> overVs_; Com<ID3D11PixelShader> overPs_; Com<ID3D11InputLayout> overIl_; Com<ID3D11BlendState> overBlend_; void buildShaders(GpuMaterial&); void setFx(const CharacterFx&);
    void drawModels(const std::vector<std::shared_ptr<RenderModel>>&, const M44& view, const M44& proj, V3 eye, const ViewSettings&, GBuffer&, float shift, bool bake, int onlyMat, int uvSet); Com<ID3D11Buffer> cbuffer(const void*, size_t); void drawDepth(const std::vector<std::shared_ptr<RenderModel>>&, const M44& view, const M44& proj, V3 eye, GBuffer&, float sx, float sy); std::vector<float> bakeAlpha(RenderModel&, uint32_t material, uint32_t size, int uvSet); V2 uvOrigin(const RenderModel&, uint32_t material, int uvSet) const; void bindMaterial(GpuMaterial&, const M44& view, const M44& proj, V3 eye, uint32_t w, uint32_t h, bool depth = false, bool glass = false);
    uint32_t phase_ = 0; bool hard_ = false, shadowPass_ = false; float jx_ = 0, jy_ = 0; Com<ID3D11DepthStencilState> dsEqual_, dsCount_, dsCountAll_; std::map<uint64_t, Com<ID3D11Buffer>> passBuffers_; /* constant buffers shared by all materials of one pass */ Com<ID3D11ShaderResourceView> rtInfo_; Com<ID3D11BlendState> accum_, decalBlend_; Com<ID3D11DepthStencilState> dsRead_; Com<ID3D11RasterizerState> rsDecal_; Image read(ID3D11Texture2D*);
    std::recursive_mutex cacheLock_; const Game& game_; Com<ID3D11Device> dev_; Com<ID3D11DeviceContext> ctx_; std::string adapter_; std::map<std::string, std::map<uint64_t, size_t>> motions_; std::map<std::string, std::shared_ptr<GpuMaterial>> mats_; std::map<std::string, std::shared_ptr<GpuTexture>> tex_;
    Com<ID3D11Texture2D> farTex_; Com<ID3D11ShaderResourceView> farSrv_; GBuffer gb_[2], bakeGb_[2], shadow_, shadowFar_[2]; GBuffer lampMap_; Target bloom_[6], lit_, sum_, luma_, litPart_[4]; /* light pass: rest, light, color, spare for the skin blur */ Com<ID3D11PixelShader> skinPs_, joinPs_; void lightPass(ID3D11PixelShader*, const std::function<void()>& inputs, const M44& proj, uint32_t w, uint32_t h, bool skin, float exposure, ID3D11RenderTargetView* to, ID3D11BlendState* blend, const float* factor); Target past_, rays_; M44 pastVp_; bool hasPast_ = false; Com<ID3D11PixelShader> mirrorPs_; Com<ID3D11PixelShader> scenePs_, copyPs_, fogPs_, lumaPs_, gradePs_, bloomPs_; Com<ID3D11BlendState> glassBlend_, fogBlend_, bendBlend_; Target bend_; Com<ID3D11PixelShader> bendPs_; const SceneLight* scene_ = nullptr; void buildScene(); bool glassPass_ = false; V3 glassEye_; struct PassInput { std::vector<uint8_t> gi, light, env, tile, vol; std::vector<SceneLight::Light> lamps; const SceneLight::Gi* near_[3] = {}; int volumes = 0; } pi_; const ProjectedDecal* box_ = nullptr; void buildSnow(const std::vector<SnowFeed>*, const std::vector<std::shared_ptr<RenderModel>>* bodies = nullptr); int presser(RenderModel&); std::vector<M44> snowPose_; V3 snowLo_, snowHi_; Com<ID3D11BlendState> minBlend_; Target snowPerm_, snowMap_; Com<ID3D11ShaderResourceView> snowInfo_, snowEven_, snowBake_; bool bakeSnow = false; M44 snowView_; float snowX_ = 0, snowZ_ = 0; Com<ID3D11BlendState> maxBlend_; std::vector<const void*> snowKey_; bool snowReady_ = false, snowDraw_ = false; Com<ID3D11VertexShader> boxVs_; Com<ID3D11RasterizerState> rsBox_; Com<ID3D11Texture2D> normTex_; Com<ID3D11ShaderResourceView> normSrv_; void drawBoxes(const std::vector<ProjectedDecal>&, const M44& view, const M44& proj, V3 eye, GBuffer&, float sx, float sy, bool raw = false); void linearDepth(GBuffer&, const M44& proj); Target atlas_, lin_; Com<ID3D11PixelShader> atlasPs_, linPs_; Com<ID3D11ShaderResourceView> mirror_; void drawFx(const M44& view, const M44& proj, V3 eye, uint32_t w, uint32_t h, ID3D11RenderTargetView* to); Target work_; void passInput(const M44* casc, bool shadows, const M44& view, const M44& proj); void partInput(V3 at); ID3D11ShaderResourceView* passTexture(const std::string& name); template <class F> bool glassValue(const ShaderVar&, F&& put); void renderScene(const std::vector<std::shared_ptr<RenderModel>>&, const Camera&, const ViewSettings&, uint32_t w, uint32_t h, uint32_t firstSample, uint32_t samples); void drawGlass(const std::vector<std::shared_ptr<RenderModel>>&, const M44& view, const M44& proj, V3 eye, uint32_t w, uint32_t h, bool sky); void shadowMap(GBuffer&, const std::vector<std::shared_ptr<RenderModel>>&, const M44& view, const M44& proj, V3 eye); Target out_; Com<ID3D11SamplerState> smp_[6]; Com<ID3D11RasterizerState> rs_, rsWire_, rsShadow_; Com<ID3D11DepthStencilState> ds_, dsOff_; Com<ID3D11VertexShader> fsVs_, shadowVs_; Com<ID3D11PixelShader> resolvePs_, fallbackPs_, debugPs_; Com<ID3D11VertexShader> stdVs_; Com<ID3D11InputLayout> stdIl_; Com<ID3D11InputLayout> shadowIl_; Com<ID3D11Buffer> fxBuf_; Com<ID3D11ShaderResourceView> fxSrv_, white_, noise_;
};
void savePng(const fs::path&, const Image&, bool srgbEncode = false); void saveImage(const fs::path&, const Image&, bool srgbEncode); // extension picks PNG, TGA, TIFF or DDS
void exportTexture(const Texture&, const fs::path&); // .dds keeps original block-compressed bytes; .png/.tga/.tif decode
Image decodeTexture(const Texture&, uint32_t mip = 0);
Image dilate(const Image& src, const std::vector<uint8_t>& mask, int iterations);
}
