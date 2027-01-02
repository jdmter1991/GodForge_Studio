#pragma once
// A character with its equipment and weapons: gear selection, weapon attachment to the animated weapon joints, clip playback.
#include "render/renderer.h"
#include "resources/animation.h"
#include "resources/combat.h"
#include "resources/items.h"
#include "resources/rig.h"
#include "physics/cloth.h"
namespace gf {
struct WeaponDef { std::string id, label, wad, model; std::vector<std::string> joints; bool shown = true; };
struct CharacterDef { std::string id, label, wad, model; std::vector<WeaponDef> weapons; std::string note; bool neutral = false; /* the original surface is a see-through vision effect: start on a plain grey surface */ };
/// Verified starting points. Any other model of the game loads through Scene::loadModel without a preset.
const std::vector<CharacterDef>& characterPresets(); const CharacterDef* findPreset(std::string_view id);
struct SceneItem { std::string id, label; WeaponDef def; std::shared_ptr<RenderModel> model; Gear gear; bool shown = true; bool drawn = false; /* out for this move, though not chosen */ bool mayDraw = true; /* false: hidden on purpose */ bool visible() const { return shown || (drawn && mayDraw); } std::vector<std::shared_ptr<RenderModel>> instances; std::vector<int> joints; /* where it hangs by default */ std::vector<int> at; /* where it hangs now: clips say so frame by frame */ bool named = false; /* the clip names that joint */ void applyGear();
    std::shared_ptr<AnimPackage> anims; std::shared_ptr<Physics> physics; std::string state; float stateTime = 0; std::vector<M44> clean; /* pose before simulation */ std::vector<M44> pose; /* current joint matrices in weapon space */ std::shared_ptr<SkinClip> synced; bool characterSpace = false; /* this clip places the weapon itself, in the character's space */ bool opened = false; /* shield unfolded for an attack or block */ int zero = -1; /* zeroJoint */ std::map<uint32_t, bool> rest; /* parts shown while no clip says otherwise, e.g. the folded shield */ std::vector<std::string> states; /* the weapon's own clips, e.g. shield open/close */ };
/// First clip of an act that moves the skeleton (additive layers and channel-only clips are skipped); -1 if none.
int primaryClip(const Act&);
/// The weapon an attachment joint belongs to, without the place: "JOMeleeHolster1_JOBack3_0" and "JOMeleeWeapon1" give "JOMelee1". Empty for other joints.
std::string weaponSlot(const std::string& joint);
class Scene {
public:
    Scene(const Game& g, Renderer& r) : game_(g), r_(r) {}
    void load(const CharacterDef&, const std::function<void(const std::string&)>& progress = {}); void loadModel(const std::string& wad, const std::string& model);
    CharacterDef def; std::vector<SceneItem> items; /* [0] is the character */ std::unique_ptr<AnimPackage> anims; std::string animError;
    SceneItem* item(std::string_view id); bool setState(std::string_view item, const std::string& clip, float seconds); bool select(std::string_view item, std::string_view slot, std::string_view option);
    /// Weapon clips that carry the same name as the character act (shield block, bow draw, ...) play in sync with it; other weapons keep their chosen state.
    void play(const std::string& actName);
    /// What the game shows during the move that is played: effects, streaks and fire along chains. Empty for other archives than the character's.
    std::vector<MoveCue> cues; std::string movesError;
    /// The particle effects of the move for the chosen weapon ranks. Call stepEffects after every pose; it returns the seconds that passed for them.
    bool particles = true; std::vector<FxSpawn> moveEffects; std::vector<std::string> missingEffects; /// Streaks behind the axe, made by stepEffects from where its edge has just been.
    std::vector<Ribbon> trails; void prepareEffects(); float stepEffects(float t, float seconds);
 void pose(const std::vector<M44>& world); void bindPose(); /// Samples a clip and moves every attached weapon with its joint.
    void pose(const SkinClip&, float seconds, bool inPlace = false); const std::vector<M44>& world() const { return world_; }
    /// Plays a clip on the spot while the character moves through a level: `stand` is where it is and faces. Cloth and hair feel that movement.
    void walk(const SkinClip&, float seconds, const M44& stand, float dt, bool restart); void fade(float seconds) { fadeFrom_ = lastPose_; fadeValues_ = lastValues_; fadeLeft_ = fadeTime_ = seconds; } /* blend from the present pose into the next clip */
    /// Lets clips of another model play here, matched by joint name. Returns how much longer this model's legs are.
    float borrow(std::shared_ptr<AnimPackage>, std::shared_ptr<Skeleton>);
    std::vector<std::shared_ptr<RenderModel>> drawList() const; void bounds(V3& lo, V3& hi) const;
    void prepareMaterials(); void originalTexture(const std::string& wad, const std::string& material); /* without user textures; neutral characters get their plain grey surface */
    /// Cloth, hair and fur follow every clip that is played in order. A jump in time starts from a settled state, so the same call sequence gives the same result.
    bool wrinkles = true; /* face wrinkle maps follow the expression */ bool shapes = true; /* meshes change shape point by point with the pose */ bool helpers = true; /* armor, belt and muscle joints follow the pose as in the game; off shows the bare clip */ void drive(const SceneItem&, std::vector<M44>& world, const std::vector<float>* values = nullptr) const;
    bool hairJoints = false; /* exports: give hair to GodForge's swinging joints instead of its original weights */
    PhysicsSettings physics;
    /// Fingers. Most clips hold one neutral hand and the game lays one of its hand poses over it. Automatic: the weapon grip when the hand holds something, otherwise relaxed (our choice; the game decides in its scripts).
    enum { HandAuto = -1, HandClip = -2 }; int hands[2] = {HandAuto, HandAuto}; /* left, right; 0...: number in handPoses */ const std::vector<std::string>& handPoses() const { return handNames_; }
private: struct Shelved { PlacedFx fx; M44 node; }; struct LiveFx { PlacedFx fx; M44 node; std::shared_ptr<GpuMaterial> material; size_t cue = 0; }; std::map<std::string, std::map<uint64_t, std::vector<Shelved>>> shelves_; std::vector<std::unique_ptr<LiveFx>> live_; struct Streak { size_t cue = 0; std::vector<int> joints; std::shared_ptr<RenderModel> look; struct Step { float age = 0; std::vector<V3> at; }; std::vector<Step> steps; /* oldest first */ }; std::vector<Streak> streaks_; std::map<std::string, std::shared_ptr<RenderModel>> looks_; void stepTrails(float t, float seconds, float dt, bool again); float lastTime_ = -1; uint32_t run_ = 0; int itemLevel(uint16_t); std::optional<M44> cuePlace(const MoveCue&); static constexpr size_t kChainLinks = 90; struct Chain { size_t blade = 0; int wrist = -1, attach = -1; std::vector<int> joints; std::vector<std::shared_ptr<RenderModel>> links; size_t used = 0; }; std::vector<Chain> chains_; void findChains(); void layChains(); std::shared_ptr<CombatData> moves_; bool movesRead_ = false; void readCues(const std::string& act); SceneItem make(const std::string& wad, const std::string& model); const Game& game_; Renderer& r_; std::vector<M44> world_; M44 clipToWorld_; std::vector<JointPose> lastPose_, fadeFrom_; std::vector<float> lastValues_, fadeValues_; float fadeLeft_ = 0, fadeTime_ = 1, lead_ = 0; std::vector<M44> walkWas_; std::shared_ptr<AnimPackage> lent_; std::shared_ptr<Skeleton> lentSk_; bool isLent(const SkinClip& c) const { return lent_ && (!anims || c.rigHash() != anims->rig().hash); } std::vector<M44> fit(const std::vector<M44>& pose) const; std::vector<std::string> handNames_; struct Hand { std::vector<size_t> channels; std::vector<std::vector<JointPose>> poses; std::vector<JointPose> neutral; int wrist = -1, grip = -1, relaxed = -1; } hand_[2]; const SkinClip* handClip_ = nullptr; int still_[2] = {}; void findHands(); void poseHands(const SkinClip&, float seconds, AnimPose&); void hang(const SkinClip&, float seconds); void shape(SceneItem&, const SkinClip*, float seconds, std::vector<M44>&) const; const SkinClip* simClip_ = nullptr; float simTime_ = 0, simPart_ = 1; std::vector<M44> sample(const SkinClip&, float seconds); void simulate(const SkinClip&, float seconds); std::vector<M44> itemWorld(const SceneItem&, const std::vector<M44>& body) const;
};
}
namespace gf {
/// White wireframe of a material's UV0 layout on transparent black: a painting guide for replacement textures.
Image uvTemplate(const Model&, uint32_t material, uint32_t size);
}
