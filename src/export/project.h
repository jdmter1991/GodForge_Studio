#pragma once
// Project files: a complete, reopenable description of the current look. Game data is referenced, never copied.
#include "export/exscene.h"
namespace gf {
nlohmann::json saveProject(const Scene&); CharacterDef projectCharacter(const nlohmann::json&); /* throws if this is not a project */
/// Gear, weapon states and user textures. Returns readable problems (missing image files and so on); everything else is still applied.
std::vector<std::string> applyProject(const nlohmann::json&, Scene&, Renderer&); nlohmann::json readJson(const fs::path&); fs::path path8(const std::string&);
fs::path findBlender(); // BLENDER variable, then the program registered for .blend files, then the default install folder
}
