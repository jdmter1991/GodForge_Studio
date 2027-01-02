#pragma once
// Texture sets: a project file in <root>/<any folder>/*.godforge.json whose character matches. Only its textures are used.
#include "export/project.h"
#include <optional>
namespace gf {
struct TextureSet { fs::path file; nlohmann::json project; /* image paths are absolute */ };
/// GODFORGE_TEXTURES, the program's data folder, then `user_textures` next to the program or up to four folders above it.
std::vector<fs::path> textureRoots();
/// First match in root order, folders by name. Unreadable files are reported and skipped.
std::optional<TextureSet> findTextureSet(const CharacterDef&, const std::vector<fs::path>& roots, std::vector<std::string>* problems = nullptr);
/// Reads the images ahead, on any thread. While the result is held, applyTextures finds them ready.
std::vector<std::shared_ptr<GpuTexture>> preloadTextures(const nlohmann::json& project, Renderer&);
void originalTextures(const nlohmann::json& project, Scene&); // back to what the character shows without the set
}
