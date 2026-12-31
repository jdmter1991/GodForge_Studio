#include "archives.h"
#include <windows.h>
#include <algorithm>
#include <fstream>
#pragma comment(lib, "version.lib")
#pragma comment(lib, "advapi32.lib")
namespace gf {
Wad::Wad(const fs::path& p) : f_(std::make_unique<MappedFile>(p)), v_(f_->view()), name_(lower(utf8(p.stem()))) { parse(); }
Wad::Wad(View b, std::string n) : v_(b), name_(std::move(n)) { parse(); }
void Wad::parse() {
    constexpr size_t H = 0x60; size_t o = 0;
    while (o + H <= v_.n) {
        WadEntry e; e.group = v_.at<uint16_t>(o); e.type = v_.at<uint16_t>(o + 2); e.size = v_.at<uint32_t>(o + 4);
        memcpy(e.guid.data(), v_.p + o + 8, 16); e.name = v_.str(o + 0x18, 0x38); e.offset = o + H;
        if (e.size > v_.n - o - H) throw ParseError(name_ + ": entry " + std::to_string(entries_.size()) + " '" + e.name + "' overruns the archive");
        o += H; if (e.size) o = (o + e.size + 15) & ~size_t(15);
        if (e.size && e.group == 1) { byName_.emplace(e.name, entries_.size()); byGuid_.emplace(e.guid, entries_.size()); }
        entries_.push_back(std::move(e));
    }
    if (o < v_.n) throw ParseError(name_ + ": trailing bytes after last entry");
}
int Wad::find(std::string_view n, ResType t) const { int best = -1; auto [a, b] = byName_.equal_range(std::string(n)); for (; a != b; ++a) if (entries_[a->second].is(t) && (best < 0 || int(a->second) < best)) best = int(a->second); return best; }
int Wad::findGuid(const Guid& g, ResType t) const { int best = -1; auto [a, b] = byGuid_.equal_range(g); for (; a != b; ++a) if (entries_[a->second].is(t) && (best < 0 || int(a->second) < best)) best = int(a->second); return best; }
std::vector<size_t> Wad::children(size_t i) const {
    std::vector<size_t> r; int depth = 0;
    for (size_t k = i + 1; k < entries_.size(); ++k) { auto& e = entries_[k]; if (e.group == 2) { ++depth; continue; } if (e.group == 3) { if (depth-- == 0) break; continue; } if (!depth && !(e.group == 1 && e.size)) r.push_back(k); else if (!depth) break; }
    return r;
}
static std::vector<uint8_t> slurp(const fs::path& p) { std::ifstream f(p, std::ios::binary); if (!f) throw std::runtime_error("cannot open " + utf8(p)); return {std::istreambuf_iterator<char>(f), {}}; }
Texpack::Texpack(const fs::path& p) : path_(p), name_(utf8(p.stem())), toc_(slurp(fs::path(p) += ".toc")) {
    View v(toc_); uint32_t n = v.at<uint32_t>(0x2C); v.check(0x38, size_t(n) * 24); map_.reserve(n);
    for (uint32_t i = 0; i < n; ++i) map_[v.at<uint64_t>(0x38 + 24ull * i)] = v.at<uint64_t>(0x48 + 24ull * i);
}
std::vector<TexBlock> Texpack::blocks(uint64_t h) const {
    std::vector<TexBlock> r; auto it = map_.find(h); if (it == map_.end()) return r; View v(toc_); uint64_t o = it->second;
    while (o != ~0ull) { if (r.size() > 32) throw ParseError("texpack block chain loops"); size_t q = size_t(o);
        r.push_back({uint64_t(v.at<uint32_t>(q)) << 4, v.at<uint32_t>(q + 4), v.at<uint64_t>(q + 8), v.at<uint8_t>(q + 16), v.at<uint8_t>(q + 17), v.at<uint16_t>(q + 18), v.at<uint16_t>(q + 20), v.at<uint16_t>(q + 22)}); o = v.at<uint64_t>(q + 24); }
    std::reverse(r.begin(), r.end()); return r;
}
std::vector<uint8_t> Texpack::gnf(uint64_t h, uint32_t limit, uint32_t* skipped) const {
    auto bl = blocks(h); if (bl.empty()) return {}; uint32_t full = std::max(bl[0].width, bl[0].height); size_t from = 0; while (limit && from + 1 < bl.size() && std::max(bl[from].width, bl[from].height) > limit) ++from; if (skipped) { *skipped = 0; for (uint32_t w = std::max(bl[from].width, bl[from].height); w && w < full; w *= 2) ++*skipped; } { std::lock_guard g(lock_); if (!data_) data_ = std::make_unique<MappedFile>(path_); } View v = data_->view(); std::vector<uint8_t> hdr, body;
    for (size_t i = 0; i < bl.size(); ++i) { auto& b = bl[i]; size_t o = size_t(b.offset); uint32_t dataOff = v.at<uint32_t>(o + 4);
        if (dataOff == 0x124) { View g = v.sub(o + 0x10, 0x100); hdr = g.copy(); } else if (dataOff != 0x20) throw ParseError("unknown texpack chunk header size " + std::to_string(dataOff));
        if (i < from) continue; View d = v.sub(o + dataOff, b.rawSize); body.insert(body.end(), d.p, d.p + d.n); }
    if (hdr.empty()) return {}; hdr.insert(hdr.end(), body.begin(), body.end()); return hdr;
}
std::vector<View> Texpack::pieces(uint64_t h, uint32_t limit) const { auto bl = blocks(h); if (bl.empty()) return {}; { std::lock_guard g(lock_); if (!data_) data_ = std::make_unique<MappedFile>(path_); } View v = data_->view(); size_t from = 0; while (limit && from + 1 < bl.size() && std::max(bl[from].width, bl[from].height) > limit) ++from; std::vector<View> r; for (size_t i = from; i < bl.size(); ++i) if (bl[i].offset < v.n) r.push_back(v.sub(size_t(bl[i].offset), std::min<size_t>(v.n - size_t(bl[i].offset), bl[i].rawSize + 0x124ull))); return r; }
void prefetch(std::vector<View> r) {
    std::sort(r.begin(), r.end(), [](auto& a, auto& b) { return a.p < b.p; }); std::vector<WIN32_MEMORY_RANGE_ENTRY> e; for (auto& v : r) { if (!v.n) continue; auto* a = const_cast<uint8_t*>(v.p); if (!e.empty()) { auto* end = static_cast<uint8_t*>(e.back().VirtualAddress) + e.back().NumberOfBytes; if (a <= end + 262144) { e.back().NumberOfBytes = size_t(std::max(end, a + v.n) - static_cast<uint8_t*>(e.back().VirtualAddress)); continue; } } e.push_back({a, v.n}); }
    for (size_t i = 0; i < e.size(); i += 256) PrefetchVirtualMemory(GetCurrentProcess(), std::min<size_t>(256, e.size() - i), &e[i], 0);
}
void Game::prefetchTextures(const std::vector<uint64_t>& hs, uint32_t limit) const { std::vector<View> r; for (auto h : hs) for (auto& t : tex_) if (t->contains(h)) { auto p = t->pieces(h, limit); r.insert(r.end(), p.begin(), p.end()); break; } prefetch(std::move(r)); }
Lodpack::Lodpack(const fs::path& p) : path_(p), name_(utf8(p.stem())) {
    auto toc = slurp(fs::path(p) += ".toc"); View v(toc); uint32_t g = v.at<uint32_t>(0), m = v.at<uint32_t>(4); size_t mo = 16 + 24ull * g; v.check(mo, 24ull * m); map_.reserve(m);
    for (uint32_t i = 0; i < m; ++i) { size_t o = mo + 24ull * i; uint32_t gi = v.at<uint32_t>(o); if (gi >= g) throw ParseError("lodpack group index"); map_[v.at<uint64_t>(o + 8)] = {v.at<uint64_t>(16 + 24ull * gi) + v.at<uint32_t>(o + 4), v.at<uint32_t>(o + 16)}; }
}
std::optional<View> Lodpack::find(uint64_t h) const { auto it = map_.find(h); if (it == map_.end()) return {}; { std::lock_guard g(lock_); if (!data_) data_ = std::make_unique<MappedFile>(path_); } return data_->view().sub(size_t(it->second.off), it->second.size); }
bool Game::looksValid(const fs::path& p) { std::error_code e; return fs::exists(p / "GoW.exe", e) && fs::is_directory(p / "exec/wad/pc_le", e); }
std::vector<fs::path> Game::detect() {
    std::vector<fs::path> r; auto add = [&](const fs::path& p) { if (looksValid(p)) { std::error_code e; for (auto& q : r) if (fs::equivalent(p, q, e)) return; r.push_back(p); } };
    wchar_t buf[1024]; DWORD n = sizeof buf;
    if (!RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", RRF_RT_REG_SZ, nullptr, buf, &n)) {
        fs::path st = buf; add(st / "steamapps/common/GodOfWar"); std::ifstream f(st / "steamapps/libraryfolders.vdf"); std::string l;
        while (std::getline(f, l)) { auto k = l.find("\"path\""); if (k == l.npos) continue; auto a = l.find('"', k + 6), b = l.rfind('"'); if (a == l.npos || b <= a) continue; std::string s = l.substr(a + 1, b - a - 1), t; for (size_t i = 0; i < s.size(); ++i) { t += s[i]; if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == '\\') ++i; } add(fs::path(std::u8string(t.begin(), t.end())) / "steamapps/common/GodOfWar"); }
    }
    DWORD d = GetLogicalDrives(); // common library locations on fixed drives only
    for (int i = 0; i < 26; ++i) if (d >> i & 1) { std::wstring rt{wchar_t(L'A' + i), L':', L'\\'}; if (GetDriveTypeW(rt.c_str()) != DRIVE_FIXED) continue; for (auto s : {L"SteamLibrary\\steamapps\\common\\GodOfWar", L"Epic Games\\GodofWar", L"Program Files\\Epic Games\\GodofWar", L"GOG Games\\God of War", L"Program Files (x86)\\GOG Galaxy\\Games\\God of War"}) add(fs::path(rt) / s); }
    return r;
}
Game::Game(fs::path r) : root_(std::move(r)) {
    if (!looksValid(root_)) throw std::runtime_error("not a God of War (2018) PC installation: " + utf8(root_)); wads_ = root_ / "exec/wad/pc_le";
    std::vector<fs::path> dirs{wads_}; for (auto s : {"patch/pc_le", "exec/patch/pc_le"}) if (fs::is_directory(root_ / s)) dirs.insert(dirs.begin(), root_ / s); // patch layers win
    for (auto& d : dirs) for (auto& e : fs::directory_iterator(d)) { auto x = e.path().extension(); if (x == ".texpack") tex_.push_back(std::make_unique<Texpack>(e.path())); else if (x == ".lodpack") lod_.push_back(std::make_unique<Lodpack>(e.path())); }
}
std::string Game::buildString() const { auto p = (root_ / "GoW.exe").wstring(); DWORD h, n = GetFileVersionInfoSizeW(p.c_str(), &h); if (!n) return "unknown"; std::vector<char> b(n); GetFileVersionInfoW(p.c_str(), 0, n, b.data()); struct T { WORD l, c; }* t; UINT k; if (!VerQueryValueW(b.data(), L"\\VarFileInfo\\Translation", (void**)&t, &k) || !k) return "unknown"; wchar_t q[64]; swprintf(q, 64, L"\\StringFileInfo\\%04x%04x\\ProductVersion", t->l, t->c); wchar_t* s; if (!VerQueryValueW(b.data(), q, (void**)&s, &k)) return "unknown"; return utf8(fs::path(s)); }
std::vector<std::string> Game::wadNames() const { std::vector<std::string> r; for (auto& e : fs::directory_iterator(wads_)) if (e.path().extension() == ".wad") r.push_back(lower(utf8(e.path().stem()))); std::sort(r.begin(), r.end()); return r; }
std::shared_ptr<Wad> Game::wad(const std::string& n) const { auto k = lower(n); if (k.find_first_of("/\\:") != k.npos) throw std::runtime_error("bad archive name"); std::lock_guard g(*lock_); if (auto p = open_[k].lock()) return p; auto p = std::make_shared<Wad>(wads_ / (k + ".wad")); open_[k] = p; return p; }
std::vector<uint8_t> Game::streamedGnf(uint64_t h, std::string* pk, uint32_t limit, uint32_t* skipped) const { for (auto& t : tex_) if (t->contains(h)) { if (pk) *pk = t->name(); return t->gnf(h, limit, skipped); } return {}; }
std::optional<View> Game::streamedMesh(uint64_t h, std::string* pk) const { for (auto& t : lod_) if (auto v = t->find(h)) { if (pk) *pk = t->name(); return v; } return {}; }
}
