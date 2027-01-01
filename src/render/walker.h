#pragma once
// Walks a character through a level with the game's own movement clips, at the speed those clips carry.
#include "render/ground.h"
#include "render/scene.h"
namespace gf {
struct Gait { std::string name; std::shared_ptr<SkinClip> clip; float speed = 0; /* metres per second */ float heading = 0; /* the way the clip itself travels */ };
/// How far a clip takes the hips.
Gait measureGait(const Skeleton&, const AnimPackage&, std::string name, std::shared_ptr<SkinClip>);
class Walker {
public:
    /// Finds the clips. A model without movement clips of its own borrows those of Kratos by joint name; `note` says so.
    Walker(const Game&, Scene&);
    enum { Idle, Walk, Jog, Run }; std::array<Gait, 4> gaits; bool borrowed = false; std::string note;
    V3 at; float yaw = 0; int gait = Idle;
    void place(V3 p, float facing) { at = p; yaw = facing; fresh_ = true; }
    /// Moves on by `dt`. `wish`: direction on the ground, zero to stand. Poses the scene in level space.
    void step(float dt, V3 wish, int want, Ground*);
private: Scene& s_; std::shared_ptr<AnimPackage> lent_; std::shared_ptr<Skeleton> lentSk_; float time_ = 0, shownY_ = 0; bool fresh_ = true;
};
}
