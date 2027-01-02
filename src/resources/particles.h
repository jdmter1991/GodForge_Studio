#pragma once
// Particle effects: emitters, particles and force fields with the game's own field names. Layout: docs/EFFECT_FORMATS.md
#include "resources/level.h"
namespace gf {
/// type: f float, i 32-bit number, b yes/no or small number, e choice (one byte)
struct FxField { uint16_t at; const char* name; char type; };
extern const std::vector<FxField> kEmitterFields, kParticleFields, kForceFields;
struct RampKey { float at = 0; V3 value; /* x only, except for colors */ uint32_t interp = 1; /* 0 steps, 1 straight, 2 smooth */ };
/// One node of an effect: its name, its place and its record.
struct FxNode {
    enum Kind : uint16_t { Emitter, Mesh, Force, Particles }; Kind kind = Emitter; std::string name; M44 local; std::vector<uint8_t> body;
    float f(size_t at) const { return View(body).at<float>(at); } int32_t i(size_t at) const { return View(body).at<int32_t>(at); } uint8_t b(size_t at) const { return View(body).at<uint8_t>(at); } V3 v(size_t at) const { return {f(at), f(at + 4), f(at + 8)}; }
    const std::vector<FxField>& fields() const;
    /// Keys of a curve over the lifetime; empty when the effect has none there. Colors have three values per key.
    std::vector<RampKey> ramp(size_t at, bool color = false) const;
    std::string id; /* what particles and animations call them by */ std::vector<std::string> links(size_t at) const; /* 0x2F0 emitters, 0x300 fields, 0x310 meshes to draw */
};
/// Offsets of the curves in a particle record, in the order the shaders number them, and the color curve.
constexpr size_t kFxRamps[7] = {0xA8, 0xE0, 0x120, 0x110, 0x10, 0x48, 0x58}, kFxColorRamp = 0x30; extern const char* const kFxRampNames[7];
FxNode decodeFxNode(View, std::string name); // throws ParseError
/// A setting that an effect's own animation changes over time. `field` is the offset of the setting in the record of the node it belongs to.
struct FxTrack { Guid target{}; size_t field = 0; bool repeats = false; float step = 1 / 30.f, start = 0, period = 0; /* seconds */ std::vector<float> values; float at(float seconds) const; /* one-time tracks stay at their last value */ };
/// The id an animation uses for the same node: the text of the id as four little-endian numbers. Zeros when it is not such a text.
Guid fxTarget(const std::string& id);
/// What an animation package's first clip does to effects. `unread` counts the tracks stored in a form that is not understood.
struct FxMotion { bool repeats = false; size_t unread = 0; std::vector<FxTrack> tracks; };
FxMotion decodeFxMotion(View package); // throws ParseError
/// A surface that gives off particles (MSH_ records). `share`: the part of the whole area up to and with this triangle, as 0 to 65535.
struct FxSurface { struct Face { uint16_t a, b, c, share; }; std::vector<V3> points, normals; std::vector<Face> faces; };
FxSurface decodeFxSurface(View); // throws ParseError
/// A new particle from a surface, like 0x65C430; `r`: four random numbers from 0 to 1. In the space of the surface.
struct FxBirth { V3 at, speed; }; FxBirth fxBirth(const FxSurface&, const FxNode& emitter, const float r[4]);
/// One kind of particle from one emitter at its place in a level.
struct PlacedFx { int node = -1; /* in the scene */ size_t emitterEntry = 0, particleEntry = 0; std::string effect, material, animation; /* the effect object's own animation drives it: a script starts it */ std::vector<int> meshes; /* small meshes it draws: the objects in the scene that hold them */ M44 world; FxNode emitter, particles; /* one-time tracks already applied: the effect as it is when nothing happens */ std::vector<std::pair<FxNode, M44>> fields; std::vector<FxTrack> emitterTracks, particleTracks; /* repeating ones */ std::shared_ptr<const FxSurface> surface; /* emitters of kind 2; `world` is then the place of the surface */ };
/// Particles per second from an emitter that does not move (0x63AE60). `seconds`: time on the clock of its repeating animation.
float fxRate(const PlacedFx&, float seconds, float way = 0, float dt = 0); /* way: how far the emitter moved during dt */
/// `live`: the settings stay as stored and every track is kept, for effects that are started and played from their beginning.
std::vector<PlacedFx> placeEffects(const Wad&, const LevelScene&, std::vector<std::string>* problems = nullptr, bool live = false);
/// An effect node with its tracks applied at a time.
FxNode fxAt(const FxNode&, const std::vector<FxTrack>&, float seconds);
/// 256 samples from 0 to 1, as the game bakes its curves.
std::vector<V3> sampleRamp(const std::vector<RampKey>&, size_t count = 256);
}
