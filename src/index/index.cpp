#include "index/index.h"
#include "resources/animation.h"
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <set>
#include <thread>
#include <queue>
#include <windows.h>
#include <winsqlite/winsqlite3.h>
namespace gf {
namespace {
struct Stmt { sqlite3_stmt* s = nullptr; Stmt(sqlite3* db, const char* q) { if (sqlite3_prepare_v2(db, q, -1, &s, nullptr) != SQLITE_OK) throw std::runtime_error(std::string("sqlite: ") + sqlite3_errmsg(db)); } ~Stmt() { sqlite3_finalize(s); }
    void text(int i, const std::string& v) { sqlite3_bind_text(s, i, v.c_str(), int(v.size()), SQLITE_TRANSIENT); } void num(int i, int64_t v) { sqlite3_bind_int64(s, i, v); } void real(int i, double v) { sqlite3_bind_double(s, i, v); }
    bool step() { int r = sqlite3_step(s); if (r == SQLITE_ROW) return true; if (r == SQLITE_DONE) return false; throw std::runtime_error(std::string("sqlite: ") + sqlite3_errstr(r)); } void run() { step(); sqlite3_reset(s); } std::string str(int c) const { auto p = sqlite3_column_text(s, c); return p ? reinterpret_cast<const char*>(p) : ""; } int64_t i(int c) const { return sqlite3_column_int64(s, c); } };
struct Parsed { std::string wad, error; int64_t size = 0, mtime = 0; struct E { std::string name; uint32_t entry; uint16_t group, type; uint32_t size; }; std::vector<E> entries; std::vector<ActRow> acts; };
std::string like(const std::string& t) { std::string r = "%"; for (char c : t) { if (c == '%' || c == '_' || c == '\\') r += '\\'; r += c; } return r + "%"; }
}
const char* typeName(uint16_t g, uint16_t t) {
    static const std::map<uint32_t, const char*> n{{0x10001, "Blob"}, {0x10003, "WAD info"}, {0x10005, "PCA/DCL"}, {0x10007, "Wind"}, {0x10009, "Physics"}, {0x1000A, "Dialogue"}, {0x1000B, "Shader"}, {0x10014, "Material"}, {0x10018, "Script"}, {0x10023, "Joint data"}, {0x10035, "Light"}, {0x1003D, "Skeleton"}, {0x10051, "Particle emitter"}, {0x10072, "Animation package"}, {0x1008E, "Model"}, {0x10098, "Mesh"}, {0x18021, "Texture"}, {0x1D80A1, "Texture data"}, {0x1D8198, "Mesh data"}, {0x240000, "Lua"}};
    auto i = n.find(uint32_t(g) << 16 | t); return i == n.end() ? "Other" : i->second;
}
fs::path Index::defaultPath() { wchar_t b[MAX_PATH]; DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", b, MAX_PATH); return (n && n < MAX_PATH ? fs::path(b) : fs::temp_directory_path()) / "GodForgeStudio" / "index.db"; }
void Index::exec(const char* q) const { char* e = nullptr; if (sqlite3_exec(db_, q, nullptr, nullptr, &e) != SQLITE_OK) { std::string m = e ? e : "error"; sqlite3_free(e); throw std::runtime_error("sqlite: " + m); } }
Index::Index(const fs::path& p) {
    if (p.has_parent_path()) fs::create_directories(p.parent_path()); if (sqlite3_open(utf8(p).c_str(), &db_) != SQLITE_OK) { std::string m = db_ ? sqlite3_errmsg(db_) : "out of memory"; sqlite3_close(db_); throw std::runtime_error("cannot open index: " + m); }
    sqlite3_busy_timeout(db_, 5000); exec("PRAGMA journal_mode=WAL; PRAGMA synchronous=NORMAL;"); int v = 0; { Stmt s(db_, "PRAGMA user_version"); if (s.step()) v = int(s.i(0)); }
    if (v != kSchema) { exec("DROP TABLE IF EXISTS assets; DROP TABLE IF EXISTS acts; DROP TABLE IF EXISTS wads;"); exec(("PRAGMA user_version=" + std::to_string(kSchema)).c_str()); }
    exec("CREATE TABLE IF NOT EXISTS wads(name TEXT PRIMARY KEY, size INTEGER, mtime INTEGER, error TEXT);"
         "CREATE TABLE IF NOT EXISTS assets(id INTEGER PRIMARY KEY, wad TEXT, entry INTEGER, grp INTEGER, type INTEGER, size INTEGER, name TEXT);"
         "CREATE INDEX IF NOT EXISTS a_wad ON assets(wad); CREATE INDEX IF NOT EXISTS a_type ON assets(type, name COLLATE NOCASE);"
         "CREATE TABLE IF NOT EXISTS acts(wad TEXT, package TEXT, name TEXT, streamed INTEGER, duration REAL, clips INTEGER); CREATE INDEX IF NOT EXISTS c_wad ON acts(wad);");
}
Index::~Index() { sqlite3_close(db_); }
IndexStats Index::update(const Game& g, const std::atomic<bool>* cancel, const std::function<void(uint32_t, uint32_t, const std::string&)>& progress, unsigned threads) {
    auto t0 = std::chrono::steady_clock::now(); IndexStats st; auto names = g.wadNames(); st.wadsTotal = uint32_t(names.size()); std::map<std::string, std::pair<int64_t, int64_t>> have; { Stmt s(db_, "SELECT name,size,mtime FROM wads"); while (s.step()) have[s.str(0)] = {s.i(1), s.i(2)}; }
    std::vector<Parsed> todo; std::set<std::string> live(names.begin(), names.end()); auto stamp = [&](const std::string& n, int64_t& size, int64_t& mt) { auto p = g.wadDir() / (n + ".wad"); size = int64_t(fs::file_size(p)); mt = fs::last_write_time(p).time_since_epoch().count(); auto a = g.wadDir() / (n + ".as"); if (fs::exists(a)) { size += int64_t(fs::file_size(a)); mt ^= fs::last_write_time(a).time_since_epoch().count(); } };
    for (auto& n : names) { Parsed p; p.wad = n; stamp(n, p.size, p.mtime); auto h = have.find(n); if (h != have.end() && h->second == std::pair{p.size, p.mtime}) ++st.wadsSkipped; else todo.push_back(std::move(p)); }
    std::mutex m; std::condition_variable cv, room; std::queue<Parsed> done; std::atomic<size_t> next{0}; std::atomic<unsigned> running{std::max(1u, threads)}; std::atomic<bool> stop{false}; auto quit = [&] { return stop.load() || (cancel && cancel->load()); };
    std::vector<std::thread> pool; for (unsigned t = 0; t < std::max(1u, threads); ++t) pool.emplace_back([&] { for (size_t i; !quit() && (i = next++) < todo.size();) { Parsed p = todo[i]; try { Wad w(g.wadDir() / (p.wad + ".wad")); for (size_t k = 0; k < w.entries().size(); ++k) { auto& e = w.entries()[k]; if (e.size && !(e.group == 0x19 || (e.group == 1 && e.type == 0))) p.entries.push_back({e.name, uint32_t(k), e.group, e.type, e.size}); }
                fs::path as = g.wadDir() / (p.wad + ".as"); std::unique_ptr<MappedFile> f; if (fs::exists(as)) f = std::make_unique<MappedFile>(as); for (auto& a : AnimPackage::list(w)) if (a.rfind("FS_", 0) != 0 /* file-set lists, not clip packages */) try { for (auto& x : parseActs(w.data(size_t(w.find(a, ResType::Anim))), f ? f->view() : View{})) p.acts.push_back({p.wad, a, x.name, x.streamed, x.clips.empty() ? 0 : x.clips[0].duration, uint32_t(x.clips.size())}); } catch (const std::exception& e) { p.error += a + ": " + e.what() + "; "; } } catch (const std::exception& e) { p.error = e.what(); }
            std::unique_lock l(m); room.wait(l, [&] { return done.size() < 16 || quit(); }); done.push(std::move(p)); cv.notify_one(); } if (--running == 0) { std::lock_guard l(m); cv.notify_all(); } });
    auto join = [&] { stop = true; room.notify_all(); for (auto& t : pool) if (t.joinable()) t.join(); };
    try { Stmt dA(db_, "DELETE FROM assets WHERE wad=?"), dC(db_, "DELETE FROM acts WHERE wad=?"), dW(db_, "DELETE FROM wads WHERE name=?"), iA(db_, "INSERT INTO assets(wad,entry,grp,type,size,name) VALUES(?,?,?,?,?,?)"), iC(db_, "INSERT INTO acts VALUES(?,?,?,?,?,?)"), iW(db_, "INSERT OR REPLACE INTO wads VALUES(?,?,?,?)"); auto wipe = [&](const std::string& n) { for (Stmt* s : {&dA, &dC, &dW}) { s->text(1, n); s->run(); } };
        for (auto& [n, x] : have) if (!live.count(n)) { wipe(n); ++st.wadsRemoved; }
        for (;;) { Parsed p; { std::unique_lock l(m); cv.wait_for(l, std::chrono::milliseconds(200), [&] { return !done.empty() || !running; }); if (done.empty()) { if (!running) break; if (cancel && cancel->load()) break; continue; } p = std::move(done.front()); done.pop(); room.notify_one(); }
            exec("BEGIN"); try { wipe(p.wad); for (auto& e : p.entries) { iA.text(1, p.wad); iA.num(2, e.entry); iA.num(3, e.group); iA.num(4, e.type); iA.num(5, e.size); iA.text(6, e.name); iA.run(); } for (auto& a : p.acts) { iC.text(1, a.wad); iC.text(2, a.package); iC.text(3, a.name); iC.num(4, a.streamed); iC.real(5, a.duration); iC.num(6, a.clips); iC.run(); } iW.text(1, p.wad); iW.num(2, p.size); iW.num(3, p.mtime); iW.text(4, p.error); iW.run(); exec("COMMIT"); } catch (...) { exec("ROLLBACK"); throw; }
            if (!p.error.empty()) st.errors.push_back(p.wad + ": " + p.error); ++st.wadsParsed; if (progress) progress(st.wadsParsed + st.wadsSkipped, st.wadsTotal, p.wad); } } catch (...) { join(); throw; }
    join(); { Stmt s(db_, "SELECT (SELECT count(*) FROM assets),(SELECT count(*) FROM acts)"); if (s.step()) { st.assets = uint64_t(s.i(0)); st.acts = uint64_t(s.i(1)); } } st.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); return st;
}
std::vector<AssetRow> Index::search(const std::string& t, int type, const std::string& wad, uint32_t limit) const { std::string q = "SELECT id,wad,entry,grp,type,size,name FROM assets WHERE name LIKE ?1 ESCAPE '\\'"; if (type >= 0) q += " AND type=?2"; if (!wad.empty()) q += " AND wad=?3"; q += " ORDER BY name COLLATE NOCASE,wad LIMIT ?4"; Stmt s(db_, q.c_str()); s.text(1, like(t)); if (type >= 0) s.num(2, type); if (!wad.empty()) s.text(3, wad); s.num(4, limit); std::vector<AssetRow> r; while (s.step()) r.push_back({s.i(0), s.str(1), s.str(6), uint32_t(s.i(2)), uint16_t(s.i(3)), uint16_t(s.i(4)), uint32_t(s.i(5))}); return r; }
std::vector<ActRow> Index::acts(const std::string& t, const std::string& pkg, uint32_t limit) const { std::string q = "SELECT wad,package,name,streamed,duration,clips FROM acts WHERE name LIKE ?1 ESCAPE '\\'"; if (!pkg.empty()) q += " AND package=?2"; q += " ORDER BY name COLLATE NOCASE LIMIT ?3"; Stmt s(db_, q.c_str()); s.text(1, like(t)); if (!pkg.empty()) s.text(2, pkg); s.num(3, limit); std::vector<ActRow> r; while (s.step()) r.push_back({s.str(0), s.str(1), s.str(2), s.i(3) != 0, float(sqlite3_column_double(s.s, 4)), uint32_t(s.i(5))}); return r; }
std::map<std::string, std::string> Index::homes(const std::vector<std::string>& names, int type) const {
    std::map<std::string, std::string> r; std::map<std::string, std::vector<std::string>> by; for (auto& n : names) { Stmt s(db_, "SELECT wad,name FROM assets WHERE type=? AND name=? COLLATE NOCASE AND grp=1"); s.num(1, type); s.text(2, n); while (s.step()) by[s.str(0)].push_back(n); }
    while (true) { const std::string* best = nullptr; size_t most = 0; for (auto& [w, v] : by) { size_t c = 0; for (auto& n : v) c += !r.count(n); if (c > most) { most = c; best = &w; } } if (!best) return r; for (auto& n : by[*best]) r.try_emplace(n, *best); }
}
std::vector<std::string> Index::levels() const { std::vector<std::string> r; Stmt s(db_, "SELECT wad FROM assets WHERE type=11 AND name LIKE '%!_smsh!_data' ESCAPE '!' GROUP BY wad HAVING COUNT(*)>3 ORDER BY wad"); while (s.step()) r.push_back(s.str(0)); return r; }
std::map<int, uint64_t> Index::typeCounts() const { std::map<int, uint64_t> r; Stmt s(db_, "SELECT grp*65536+type,count(*) FROM assets GROUP BY 1"); while (s.step()) r[int(s.i(0))] = uint64_t(s.i(1)); return r; }
uint64_t Index::assetCount() const { Stmt s(db_, "SELECT count(*) FROM assets"); return s.step() ? uint64_t(s.i(0)) : 0; }
}
