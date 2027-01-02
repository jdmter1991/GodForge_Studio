#include "export/looks.h"
#include "index/index.h"
#include <algorithm>
#include <windows.h>
namespace gf {
using json = nlohmann::json;
std::vector<fs::path> textureRoots() {
    std::vector<fs::path> v; std::error_code ec; auto add = [&](const fs::path& p) { if (fs::is_directory(p, ec) && std::find(v.begin(), v.end(), p) == v.end()) v.push_back(p); };
    if (const wchar_t* e = _wgetenv(L"GODFORGE_TEXTURES")) add(e);
    add(Index::defaultPath().parent_path() / "user_textures");
    wchar_t b[1024]; DWORD n = GetModuleFileNameW(nullptr, b, 1024); if (n && n < 1024) { fs::path d = fs::path(b).parent_path(); for (int i = 0; i < 5; ++i) { add(d / "user_textures"); if (d == d.parent_path()) break; d = d.parent_path(); } }
    return v;
}
std::optional<TextureSet> findTextureSet(const CharacterDef& d, const std::vector<fs::path>& roots, std::vector<std::string>* problems) {
    auto sorted = [](const fs::path& p, bool folders) { std::vector<fs::path> v; std::error_code ec; for (fs::directory_iterator i(p, ec), e; !ec && i != e; i.increment(ec)) { std::error_code x; if (folders ? i->is_directory(x) : i->is_regular_file(x)) v.push_back(i->path()); } std::sort(v.begin(), v.end()); return v; };
    for (auto& root : roots) for (auto& folder : sorted(root, true)) for (auto& f : sorted(folder, false)) {
        if (!lower(utf8(f.filename())).ends_with(".godforge.json")) continue;
        try { auto j = readProject(f); auto c = projectCharacter(j); if (c.id != d.id && (c.wad != d.wad || c.model != d.model)) continue; if (auto t = j.find("textures"); t == j.end() || !t->is_array() || t->empty()) continue; return TextureSet{f, std::move(j)}; }
        catch (const std::exception& e) { if (problems) problems->push_back(utf8(f) + ": " + e.what()); }
    }
    return std::nullopt;
}
std::vector<std::shared_ptr<GpuTexture>> preloadTextures(const json& j, Renderer& r) {
    std::vector<std::shared_ptr<GpuTexture>> v; if (!j.contains("textures")) return v;
    for (auto& t : j["textures"]) for (auto k : {"color", "normal", "roughness"}) try { if (auto p = t.value(k, std::string()); !p.empty()) v.push_back(r.imageTexture(path8(p), k[0] == 'c')); } catch (const std::exception&) {} // applyTextures reports it
    return v;
}
void originalTextures(const json& j, Scene& sc) { if (j.contains("textures")) for (auto& t : j["textures"]) try { sc.originalTexture(t.at("wad").get<std::string>(), t.at("material").get<std::string>()); } catch (const json::exception&) {} }
}
