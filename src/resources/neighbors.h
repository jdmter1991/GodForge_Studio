#pragma once
// Which areas the game keeps loaded together, from exec/dc/pc_le/gbl_wadloadtable.dcb. Layout: docs/LEVELS.md
#include "archives/archives.h"
namespace gf {
/// A row names an area (by hash), the circumstances (hashes, mostly unresolved) and the archives wanted with it.
struct LoadRow { uint64_t area = 0; std::array<uint64_t, 2> when{}; std::vector<std::string> archives; };
struct LoadTable { std::vector<LoadRow> areas, /* wanted as long as one is in the area */ zones; /* wanted after walking into a loading zone */ };
LoadTable decodeLoadTable(View file);
struct Neighbor { std::string wad; enum Kind { Always, OnTheWay, MayStay } kind; };
/// Areas next to `wad`, nearest relation first. Cutscenes, enemies, sound, skies and lights are left out.
std::vector<Neighbor> neighbors(const LoadTable&, const std::vector<std::string>& archives, const std::string& wad);
std::vector<Neighbor> neighbors(const Game&, const std::string& wad); /* empty when the table is missing */
}
