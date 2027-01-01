#pragma once
// The game's own collision bodies (resource type 0x23). Layout: docs/LEVELS.md, "Collision"
#include "resources/resources.h"
namespace gf {
/// What a shape is and what it stops. Names and values are those of the game's own table.
enum CollisionLayer : uint32_t { kColEnvironment = 0x2, kColPlayer = 0x4, kColAI = 0x8, kColVehicle = 0x10, kColWater = 0x20, kColCamera = 0x40, kColProjectile = 0x80, kColRagdoll = 0x200, kColThrowable = 0x400, kColBarrier = 0x800, kColTrigger = 0x8000, kColFightSpace = 0x10000 };
enum class ColType : uint8_t { Sphere, Box, Capsule, Cylinder, Convex, Mesh, Sphere6 /* one radius like Sphere, on heads and limb joints; what sets it apart is not known */ };
struct CollisionShape { ColType type = ColType::Sphere; uint32_t layer = 0, stops = 0; /* CollisionLayer bits */ uint8_t surface = 0xFF; /* index into the body's surfaces; 0xFF: chosen per triangle */ std::vector<V3> pos; std::vector<uint32_t> indices, surfaces; /* per triangle, meshes only */ };
struct CollisionBody { std::string source; /* authoring file | id | object */ int kind = 0; /* 0 solid, others are areas that trigger something */ int joint = 0; bool piece = false; /* part of something that moves or breaks */ std::vector<uint32_t> surfaces; std::vector<CollisionShape> shapes; /* in the space of the joint */ };
/// Round shapes become triangles with `sides` around. Areas (kind other than 0) are returned without shapes.
CollisionBody decodeCollision(View data, int sides = 12);
}
