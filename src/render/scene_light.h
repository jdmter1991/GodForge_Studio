#pragma once
// Chooses and prepares the game's own lighting for a level: which sun, which zone settings, which story state.
#include "render/renderer.h"
#include "resources/lighting.h"
namespace gf {
/// The same place exists in several story states that the game's scripts switch between.
enum class Season { Any, Day, Fog, Storm, Winter };
const char* seasonName(Season); Season seasonOf(const std::string& objectName); Season seasonOf(const LevelScene&, int node);
/// Archives that light a level and draw its sky, from the region letters of its name ("for200_house" -> for075_lighting, for000_sky).
std::vector<std::string> lightingArchives(const Game&, const std::string& level);
class SceneLighting {
public:
    SceneLighting(const Game& g, Renderer& r) : game_(g), r_(r) {}
    void add(const std::string& wad); std::vector<Season> seasons() const; std::vector<std::string> zones() const;
    /// level: the archive being looked at. zone: a zone's name, or empty to go by the area number in the level's name.
    SceneLight build(const std::string& level, Season, const std::string& zone = {});
    std::string sun, zone, sky; std::vector<std::string> notes; // what the last build used
private:
    struct Source { std::string wad; LevelLighting light; std::vector<Season> lightSeason, zoneSeason, giSeason; std::vector<std::string> lightRoot; };
    const Game& game_; Renderer& r_; std::vector<Source> src_; std::map<std::string, SceneLight::Gi> gi_; struct Cube { Com<ID3D11ShaderResourceView> srv; int mips = 0; V4 sh[4]; }; std::map<std::string, Cube> cubes_; std::map<std::string, Com<ID3D11ShaderResourceView>> luts_; const Cube* cube(const std::string&);
};
}
