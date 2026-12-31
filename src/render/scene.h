#pragma once
// A character with its equipment and weapons: gear selection, weapon attachment to the animated weapon joints, clip playback.
#include "render/renderer.h"
#include "resources/animation.h"
#include "resources/gear.h"
#include "physics/cloth.h"
namespace gf {
struct WeaponDef { std::string id, label, wad, model; std::vector<std::string> joints; bool shown = true; };
struct CharacterDef { std::string id, label, wad, model; std::vector<WeaponDef> weapons; std::string note; bool neutral = false; /* the original surface is a see-through vision effect: start on a plain grey surface */ };
/// Verified starting points. Any other model of the game loads through Scene::loadModel without a preset.
const std::vector<CharacterDef>& characterPresets(); const CharacterDef* findPreset(std::string_view id);
struct SceneItem { std::string id, label; WeaponDef def; std::shared_ptr<RenderModel> model; Gear gear; bool shown = true; std::vector<std::shared_ptr<RenderModel>> instances; std::vector<int> joints; void applyGear();
    std::shared_ptr<AnimPackage> anims; std::shared_ptr<Physics> physics; std::string state; float stateTime = 0; std::vector<M44> clean; /* pose before simulation */ std::vector<M44> pose; /* current joint matrices in weapon space */ std::shared_ptr<SkinClip> synced; bool characterSpace = false; /* this clip places the weapon itself, in the character's space */ bool opened = false; /* shield unfolded for an attack or block */ int zero = -1; /* zeroJoint */ std::vector<std::string> states; /* the weapon's own clips, e.g. shield open/close */ };
/// First clip of an act that moves the skeleton (additive layers and channel-only clips are skipped); -1 if none.
int primaryClip(const Act&);
class Scene {
public:
    Scene(const Game& g, Renderer& r) : game_(g), r_(r) {}
    void load(const CharacterDef&, const std::function<void(const std::string&)>& progress = {}); void loadModel(const std::string& wad, const std::string& model);
    CharacterDef def; std::vector<SceneItem> items; /* [0] is the character */ std::unique_ptr<AnimPackage> anims; std::string animError;
    SceneItem* item(std::string_view id); bool setState(std::string_view item, const std::string& clip, float seconds); bool select(std::string_view item, std::string_view slot, std::string_view option);
    /// Weapon clips that carry the same name as the character act (shield block, bow draw, ...) play in sync with it; other weapons keep their chosen state.
    void play(const std::string& actName); void pose(const std::vector<M44>& world); void bindPose(); /// Samples a clip and moves every attached weapon with its joint.
    void pose(const SkinClip&, float seconds, bool inPlace = false); const std::vector<M44>& world() const { return world_; }
    std::vector<std::shared_ptr<RenderModel>> drawList() const; void bounds(V3& lo, V3& hi) const;
    void prepareMaterials();
    /// Cloth, hair and fur follow every clip that is played in order. A jump in time starts from a settled state, so the same call sequence gives the same result.
    PhysicsSettings physics;
private: SceneItem make(const std::string& wad, const std::string& model); const Game& game_; Renderer& r_; std::vector<M44> world_; M44 clipToWorld_; const SkinClip* simClip_ = nullptr; float simTime_ = 0; std::vector<M44> sample(const SkinClip&, float seconds); void simulate(const SkinClip&, float seconds); std::vector<M44> itemWorld(const SceneItem&, const std::vector<M44>& body) const;
};
}
namespace gf {
/// White wireframe of a material's UV0 layout on transparent black: a painting guide for replacement textures.
Image uvTemplate(const Model&, uint32_t material, uint32_t size);
}
