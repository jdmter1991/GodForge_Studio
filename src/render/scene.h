#pragma once
// A character with its equipment and weapons: gear selection, weapon attachment to the animated weapon joints, clip playback.
#include "render/renderer.h"
#include "resources/animation.h"
#include "resources/gear.h"
namespace gf {
struct WeaponDef { std::string id, label, wad, model; std::vector<std::string> joints; bool shown = true; };
struct CharacterDef { std::string id, label, wad, model; std::vector<WeaponDef> weapons; std::string note; };
/// Verified starting points. Any other model of the game loads through Scene::loadModel without a preset.
const std::vector<CharacterDef>& characterPresets(); const CharacterDef* findPreset(std::string_view id);
struct SceneItem { std::string id, label; WeaponDef def; std::shared_ptr<RenderModel> model; Gear gear; bool shown = true; std::vector<std::shared_ptr<RenderModel>> instances; std::vector<int> joints; void applyGear(); };
class Scene {
public:
    Scene(const Game& g, Renderer& r) : game_(g), r_(r) {}
    void load(const CharacterDef&, const std::function<void(const std::string&)>& progress = {}); void loadModel(const std::string& wad, const std::string& model);
    CharacterDef def; std::vector<SceneItem> items; /* [0] is the character */ std::unique_ptr<AnimPackage> anims; std::string animError;
    SceneItem* item(std::string_view id); bool select(std::string_view item, std::string_view slot, std::string_view option);
    void pose(const std::vector<M44>& world); void bindPose(); /// Samples a clip and moves every attached weapon with its joint.
    void pose(const SkinClip&, float seconds, bool inPlace = false); const std::vector<M44>& world() const { return world_; }
    std::vector<std::shared_ptr<RenderModel>> drawList() const; void bounds(V3& lo, V3& hi) const;
private: SceneItem make(const std::string& wad, const std::string& model); const Game& game_; Renderer& r_; std::vector<M44> world_;
};
}
