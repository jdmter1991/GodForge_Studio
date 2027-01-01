#pragma once
// Jedi Academy / OpenJK / NicJK export. Reads the user's own Jedi Academy install for the reference skeleton; nothing from it is redistributed by GodForge itself.
#include "export/exscene.h"
#include "export/ghoul2.h"
namespace gf {
enum class JaProfile { OwnProportions, Standard, OriginalRig };
struct JaOptions { fs::path jaBase; /* folder with assets1.pk3; not needed for OriginalRig */ JaProfile profile = JaProfile::OwnProportions; std::string name; /* model folder */ uint32_t vertexBudget = 32000, textureSize = 0 /* 0: full size */; float unitsPerMetre = 35; bool normalMaps = true, weapons = true; };
struct JaReport { std::vector<std::string> notes; uint32_t vertices = 0, triangles = 0, surfaces = 0, bones = 0, frames = 0; std::vector<fs::path> files; };
/// Writes <out>/<name>.pk3 plus an unpacked copy of its text files and a report.
JaReport exportJa(const fs::path& out, const ExScene&, const std::vector<ExClip>&, const JaOptions&, const std::function<void(const std::string&)>& progress = {});
fs::path findJediAcademy();
}
