#pragma once
// The game's scripts (Lua 5.2 chunks, archive group 0x24), read as data. Nothing in them is ever run. Layout: docs/LEVELS.md, "Walls that scripts switch"
#include "resources/resources.h"
#include <array>
#include <functional>
#include <map>
#include <set>
namespace gf {
struct LuaConst { enum Kind : uint8_t { Nil, Bool, Number, String } kind = Nil; double number = 0; std::string text; };
struct LuaFunction { int line = 0; std::vector<uint32_t> code; std::vector<LuaConst> constants; std::vector<LuaFunction> inner; std::vector<std::string> upvalues; /* names; empty when stripped */ };
LuaFunction decodeLua(View); // throws ParseError
/// A place in a script that switches the collision of a level object, named as `GameObjects.<object>` there.
struct WallSwitch { std::string object; /* lower case */ bool on = false; std::string function; bool atStart = false; /* always done while the area starts for the first time */ };
std::vector<WallSwitch> wallSwitches(const LuaFunction&);
/// The state of the walls of one archive before anything has happened in it. Only walls that a script switches are listed.
struct SwitchedWall { bool startsOff = false, unsure = false; /* unsure: start-up code does both */ std::set<std::string> turnsOn, turnsOff; /* names of the functions */ };
std::map<std::string, SwitchedWall> switchedWalls(const Wad&, std::vector<std::string>* problems = nullptr);
}
