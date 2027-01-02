#include "resources/scripts.h"
namespace gf {
namespace {
struct Reader {
    View d; size_t o = 0; template <class T> T get() { T v = d.at<T>(o); o += sizeof(T); return v; }
    /// A count of things that take at least `each` bytes, so that a broken count cannot ask for more memory than the file is long.
    size_t count(size_t each) { const int32_t n = get<int32_t>(); if (n < 0 || size_t(n) > (d.n - o) / each) throw ParseError("script: count runs past the end"); return size_t(n); }
    std::string text() { const uint64_t n = get<uint64_t>(); if (!n) return {}; if (n > d.n - o) throw ParseError("script: text runs past the end"); View v = d.sub(o, size_t(n)); o += size_t(n); return std::string(reinterpret_cast<const char*>(v.p), size_t(n) - 1); }
};
LuaFunction function(Reader& r, int depth) {
    if (depth > 64) throw ParseError("script: functions nested too deeply");
    LuaFunction f; f.line = r.get<int32_t>(); r.get<int32_t>(); r.get<uint8_t>(); r.get<uint8_t>(); r.get<uint8_t>();
    const size_t n = r.count(4); f.code.reserve(n); for (size_t i = 0; i < n; ++i) f.code.push_back(r.get<uint32_t>());
    for (size_t k = r.count(1); k; --k) { LuaConst c; switch (r.get<uint8_t>()) { case 0: break; case 1: c.kind = LuaConst::Bool; c.number = r.get<uint8_t>(); break; case 3: c.kind = LuaConst::Number; c.number = r.get<float>(); break; case 4: c.kind = LuaConst::String; c.text = r.text(); break; default: throw ParseError("script: unknown kind of constant"); } f.constants.push_back(std::move(c)); }
    for (size_t k = r.count(1); k; --k) f.inner.push_back(function(r, depth + 1));
    const size_t up = r.count(2); r.d.sub(r.o, up * 2); r.o += up * 2; r.text(); const size_t lines = r.count(4); r.o += lines * 4;
    for (size_t k = r.count(16); k; --k) { r.text(); r.get<int32_t>(); r.get<int32_t>(); }
    f.upvalues.resize(up); const size_t named = r.count(8); for (size_t k = 0; k < named; ++k) { auto s = r.text(); if (k < up) f.upvalues[k] = std::move(s); } return f;
}
enum Op { MOVE = 0, GETUPVAL = 5, GETTABUP = 6, GETTABLE = 7, SETTABUP = 8, SETUPVAL = 9, SETTABLE = 10, SELF = 12, JMP = 23, EQ = 24, LT = 25, LE = 26, TEST = 27, CALL = 29, TAILCALL = 30, RETURN = 31, FORPREP = 33, SETLIST = 36, CLOSURE = 37, LastOp = 39 };
/// What is known about a register: a global's name, a level object, a method of one, or a function.
struct Value { enum Kind : uint8_t { None, Global, Object, Switch, Function } kind = None; std::string name; bool on = false; size_t index = 0; };
struct Walk {
    struct Act { std::string object; bool on; bool always; std::string call; /* or the global function called here */ };
    struct Fn { const LuaFunction* f; std::string name; std::vector<Act> acts; }; std::vector<Fn> all; std::map<std::string, Value> shared; /* objects kept in globals and upvalues; None when more than one */
    void list(const LuaFunction& f, std::string name) { const size_t me = all.size(); all.push_back({&f, std::move(name), {}}); auto names = named(f); for (size_t i = 0; i < f.inner.size(); ++i) { auto n = names.find(i); list(f.inner[i], n != names.end() ? n->second : all[me].name + "." + std::to_string(i)); } }
    static std::map<size_t, std::string> named(const LuaFunction& f) { std::map<size_t, std::string> out; std::map<uint32_t, size_t> made; for (uint32_t c : f.code) { const uint32_t op = c & 63, A = c >> 6 & 255, C = c >> 14 & 511, B = c >> 23; if (op == CLOSURE) made[A] = c >> 14; else if (op == SETTABUP && (B & 256) && !(C & 256) && made.count(C) && (B & 255) < f.constants.size()) out.emplace(made[C], f.constants[B & 255].text); } return out; }
    void keep(const std::string& name, const Value& v) { if (name.empty() || v.kind != Value::Object) return; auto [it, add] = shared.try_emplace(name, v); if (!add && it->second.name != v.name) it->second = {}; }
    void run(Fn& fn, bool report) {
        const LuaFunction& f = *fn.f; std::array<Value, 256> reg{}; size_t maybeUntil = 0; bool left = false; /* a branch may already have returned */ const Value none;
        auto text = [&](uint32_t i) -> std::string { return (i & 256) && (i & 255) < f.constants.size() && f.constants[i & 255].kind == LuaConst::String ? f.constants[i & 255].text : std::string(); };
        auto up = [&](uint32_t i) { return i < f.upvalues.size() ? f.upvalues[i] : std::string(); }; auto known = [&](const std::string& n) { auto it = shared.find(n); return it != shared.end() && it->second.kind == Value::Object ? it->second : none; };
        for (size_t pc = 0; pc < f.code.size(); ++pc) {
            const uint32_t c = f.code[pc], op = c & 63, A = c >> 6 & 255, C = c >> 14 & 511, B = c >> 23; const int64_t jump = int64_t(c >> 14) - 131071; if (op > LastOp) throw ParseError("script: unknown instruction");
            switch (op) {
            case MOVE: reg[A] = B < 256 ? reg[B] : none; break;
            case GETUPVAL: reg[A] = known(up(B)); break;
            case GETTABUP: { const auto key = text(C); reg[A] = up(B) != "_ENV" ? none : known(key); if (reg[A].kind == Value::None && up(B) == "_ENV" && !key.empty()) { reg[A] = {}; reg[A].kind = Value::Global; reg[A].name = key; } break; }
            case GETTABLE: { const Value from = B < 256 ? reg[B] : none; const auto key = text(C); Value v; if (from.kind == Value::Global && from.name == "GameObjects" && !key.empty()) { v.kind = Value::Object; v.name = lower(key); } else if (from.kind == Value::Object && key == "Child") v = from; /* the object's own content */ reg[A] = v; break; }
            case SETTABUP: if (up(A) == "_ENV" && C < 256) keep(text(B), reg[C]); break;
            case SETUPVAL: keep(up(B), reg[A]); break;
            case SELF: { const Value from = B < 256 ? reg[B] : none; const auto key = text(C); Value v; if (from.kind == Value::Object && (key == "HideCollision" || key == "ShowCollision")) { v = from; v.kind = Value::Switch; v.on = key[0] == 'S'; } reg[A] = v; if (A < 255) reg[A + 1] = from; break; }
            case CALL: case TAILCALL: { const bool always = pc >= maybeUntil && !left; if (report && reg[A].kind == Value::Switch) fn.acts.push_back({reg[A].name, reg[A].on, always, {}}); else if (report && reg[A].kind == Value::Global) fn.acts.push_back({{}, false, always, reg[A].name}); for (size_t i = A; i < 256; ++i) reg[i] = none; break; }
            case RETURN: if (pc < maybeUntil) left = true; break;
            case JMP: case FORPREP: if (jump > 0) maybeUntil = std::max(maybeUntil, pc + 1 + size_t(jump)); break;
            case SETTABLE: case EQ: case LT: case LE: case TEST: case SETLIST: break;
            default: reg[A] = none;
            }
        }
    }
};
}
LuaFunction decodeLua(View d) {
    // 1B 'Lua', version 5.2, format 0, little-endian, int 4, size_t 8, instruction 4, number 4 (float), then the usual six tail bytes
    static constexpr uint8_t head[18] = {0x1B, 'L', 'u', 'a', 0x52, 0, 1, 4, 8, 4, 4, 0, 0x19, 0x93, 0x0D, 0x0A, 0x1A, 0x0A}; View h = d.sub(0, sizeof head); for (size_t i = 0; i < sizeof head; ++i) if (h.p[i] != head[i]) throw ParseError("not a Lua 5.2 chunk of this game");
    Reader r{d, sizeof head}; return function(r, 0);
}
std::vector<WallSwitch> wallSwitches(const LuaFunction& main) {
    Walk w; w.list(main, ""); for (int pass = 0; pass < 2; ++pass) for (auto& f : w.all) w.run(f, false); for (auto& f : w.all) w.run(f, true);
    std::map<std::string, size_t> byName; for (size_t i = 0; i < w.all.size(); ++i) if (!w.all[i].name.empty()) byName[w.all[i].name] = i;
    std::vector<WallSwitch> out; std::set<std::pair<size_t, size_t>> atStart; std::set<size_t> seen; std::function<void(size_t)> follow = [&](size_t i) { if (!seen.insert(i).second) return; auto& acts = w.all[i].acts; for (size_t k = 0; k < acts.size(); ++k) if (acts[k].always) { if (acts[k].call.empty()) atStart.insert({i, k}); else if (auto n = byName.find(acts[k].call); n != byName.end()) follow(n->second); } };
    follow(0); for (auto* n : {"OnScriptLoaded", "OnFirstStart", "OnStart"}) if (auto it = byName.find(n); it != byName.end()) follow(it->second);
    for (size_t i = 0; i < w.all.size(); ++i) for (size_t k = 0; k < w.all[i].acts.size(); ++k) if (auto& a = w.all[i].acts[k]; a.call.empty()) out.push_back({a.object, a.on, w.all[i].name, atStart.count({i, k}) != 0}); return out;
}
std::map<std::string, SwitchedWall> switchedWalls(const Wad& w, std::vector<std::string>* problems) {
    std::map<std::string, SwitchedWall> out; std::map<std::string, int> start; size_t bad = 0; std::string first;
    for (size_t i = 0; i < w.entries().size(); ++i) { auto& e = w.entries()[i]; if (e.group != 0x24 || e.type != 0 || !e.size) continue; try { for (auto& s : wallSwitches(decodeLua(w.data(i).from(0x204))) /* after two paths of 256 bytes and a number */) { auto& x = out[s.object]; (s.on ? x.turnsOn : x.turnsOff).insert(s.function); if (s.atStart) start[s.object] |= s.on ? 2 : 1; } } catch (const ParseError& x) { if (!bad++) first = e.name + ": " + x.what(); } }
    for (auto& [n, s] : start) { out[n].startsOff = s == 1; out[n].unsure = s == 3; } if (bad && problems) problems->push_back(std::to_string(bad) + " scripts could not be read (" + first + ")"); return out;
}
}
