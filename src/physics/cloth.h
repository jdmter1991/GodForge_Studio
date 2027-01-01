#pragma once
// Cloth: the game's own SCR_cloth setups (grids, rest lengths, pins, body capsules), solved by GodForge's own position-based solver.
// Hair and fur: the game has no simulation data for most beards and furs, so GodForge adds helper joints and a spring model of its own.
#include "resources/resources.h"
namespace gf {
struct ClothLink { uint16_t a, b; float rest; };
struct ClothJoint { int joint = -1; uint16_t vertex, across, along; };
struct Capsule { int joint = -1; V3 a, b; float radius = 0; };
/// One numeric cloth setting as the game's own settings table lists it. Values with `ranged` are stored as a share of [lo, hi].
struct ClothSetting { const char* name; float lo, hi; bool ranged; };
enum ClothValue { VerletSteps, ConstraintSteps, PinScale, PinFalloff, Damp, GravityScale, MotionResponseXZ, MotionResponseY, DebugVal, AnimBlend, GoalStrength, Softness, WorldMotionScale, WorldRotScale, CollisionResponse, DebugVal1, DebugVal2, CollisionScale, PrimaryStiffness, SecondaryStiffness, ShearStiffness, RepelStrength, MaxTravelDistance, CollisionRadiusScale, FrictionCoefficient, PinStrengthen, PinWeaken, MassScale, MaxMotionDistance, CullDistance, WindScale, WindInvFrequency, ClothValues };
const std::array<ClothSetting, ClothValues>& clothSettings(); const std::array<const char*, 29>& clothSwitches();
struct ClothDef { std::string name, attach; int attachJoint = -1; uint32_t width = 0, height = 0; std::vector<V3> rest; std::vector<float> hold; /* 1 = fixed to the body, falling towards the hem */ std::array<std::vector<ClothLink>, 3> links; /* structure, bend, shear */ std::vector<ClothJoint> joints; std::array<float, ClothValues> raw{}; std::array<uint32_t, 29> switches{}; uint32_t fps = 60; float value(ClothValue v) const { auto& s = clothSettings()[v]; return s.ranged ? s.lo + raw[v] * (s.hi - s.lo) : raw[v]; }
    std::vector<std::pair<int, float>> tether; /* nearest fixed point and the cloth length to it */ };
struct ClothSet { std::vector<ClothDef> cloths; std::vector<Capsule> capsules; float worstJointError = 0; };
/// Decodes one SCR_cloth resource. Joint indices are filled in by bindCloth.
ClothSet decodeCloth(View);
/// Matches grid points with skeleton joints by position; cloths that do not belong to this skeleton are dropped.
void bindCloth(ClothSet&, const Skeleton&);
struct HairLock { int joint = -1; V3 root, tip; bool head = false; std::vector<std::pair<int, float>> follow; };
/// Adds helper joints for beards, hair and furs to the model and re-weights those meshes. Call before the model is uploaded.
std::vector<HairLock> addHairJoints(Model&, const Wad&);
/// How the named game settings enter GodForge's solver. The names and values are the game's; these factors are ours (docs/PHYSICS.md).
struct ClothTuning { float damp = .5f, goal = 1, friction = 0, tether = 1.05f; bool worldMotion = true, radius = true, stiffness = true; int passes = 0; /* 0: as the cloth says */ };
struct PhysicsSettings { bool cloth = true, hair = true; float gravity = 1, stiffness = 1, damping = 1; V3 wind{}; /* metres per second */ bool replaceOriginal = false; /* simulate even where the clip carries its own cloth motion */ ClothTuning tuning; };
class Physics {
public:
    Physics(const Wad&, const Skeleton&, std::vector<HairLock>); bool empty() const { return set_.cloths.empty() && locks_.empty(); } const ClothSet& cloth() const { return set_; } const std::vector<HairLock>& hair() const { return locks_; }
    void reset(const std::vector<M44>& world); /// Moves the whole state along with the body: used when a clip loops or the character is relocated.
    void carry(const std::vector<M44>& world); /// How far the body shape would jump (metres): a clip whose end differs from its start must not whip the cloth.
    float jump(const std::vector<M44>& world) const; void step(const std::vector<M44>& world, float seconds, const PhysicsSettings&); // always use the same step length: leftovers of a frame make the cloth jump
    /// Cloths whose joints a clip moves itself keep that original motion. Takes a few poses spread over the clip.
    void findOriginal(const std::vector<std::vector<M44>>& poses); const std::vector<char>& original() const { return original_; }
    /// part: where between the last two steps (1 = the last one).
    void apply(std::vector<M44>& world, const PhysicsSettings&, float part = 1) const; const std::vector<V3>& points(size_t cloth) const { return s_.at(cloth).p; } float stretch() const; /* worst structural link length relative to rest */
private:
    void keepLast(); struct State { std::vector<V3> p, v, t; }; void targets(const std::vector<M44>&, std::vector<State>&) const; std::vector<M44> capsuleWorld(const std::vector<M44>&) const;
    ClothSet set_; const Skeleton* sk_; std::vector<HairLock> locks_; std::vector<State> s_; std::vector<std::vector<V3>> was_; std::vector<V3> tipWas_; /* one step earlier */ struct Tip { V3 p, v; }; std::vector<Tip> tips_; std::vector<M44> last_; float time_ = 0; std::vector<char> original_; std::vector<std::vector<float>> clothGap_; std::vector<std::vector<float>> hairGap_;
};
}
