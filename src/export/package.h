#pragma once
// Asset-level exports: dependencies, materials, particle effects, and the lossless GodForge package (JA profile D).
#include "export/exscene.h"
namespace gf {
nlohmann::json dependencies(const Game&, const std::string& wad, const std::string& model);
/// Material definition with every texture it names; writes full-resolution PNGs (and the untouched DDS) into dir when it is not empty.
nlohmann::json exportMaterial(const Game&, Renderer&, const std::string& wad, const std::string& material, const fs::path& dir);
/// One particle effect: `name` is a prototype object (goProto...) or a single PEM_/PTC_/PDF_/FXG_ node. Links, transforms and textures are decoded; numeric parameters are kept raw.
nlohmann::json exportEffect(const Game&, const std::string& wad, const std::string& name, const fs::path& dir); std::vector<std::string> listEffects(const Wad&);
struct PackageReport { size_t files = 0; uint64_t bytes = 0; std::vector<std::string> missing; };
PackageReport writePackage(const fs::path& dir, const Game&, Scene&, Renderer&, const std::vector<int>& acts, const nlohmann::json& project, const std::function<void(const std::string&)>& say = {});
/// Re-reads a package and compares every file with its manifest.
std::vector<std::string> checkPackage(const fs::path& dir);
}
