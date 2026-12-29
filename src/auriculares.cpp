// SPDX-License-Identifier: GPL-3.0-only
// Audífonos inalámbricos que hablan por un canal propio: Razer BlackShark (V2 HyperSpeed, V3 y V3 Pro) y Logitech nuevos (protocolo Centurion).
// Órdenes documentadas por: OpenRazer, GPL-2.0-or-later (propuestas 2794 y 2974), y HeadsetControl, GPL-3.0 (Centurion y la incidencia 661).
// Lista cerrada: nunca se envían las de firmware, número de serie, emparejar ni restablecer de fábrica.
#include "canal.h"
#include <map>
#include <cmath>
using std::make_shared; using std::max; using std::min;
namespace {
typedef vector<BYTE> B;
ULONGLONG skew; ULONGLONG now() { return GetTickCount64() + skew; }   // skew: solo lo mueven las pruebas
const wchar_t *OFF = L"Apagados o lejos del receptor. Enciéndelos y vuelve a intentarlo", *MUTE = L"El receptor de los audífonos no responde", *NO = L"Los audífonos no aceptaron el cambio", *NOFN = L"Estos audífonos no tienen esta función";
struct Port { std::function<bool(B&)> put; std::function<bool(B&, DWORD)> get; };   // por dónde se habla: un canal de verdad o uno de mentira
Port port(shared_ptr<Hid> d) { HidD_SetNumInputBuffers(d->h, 64); return {[d](B& b) { b.resize(d->c.OutputReportByteLength); return d->io(true, b, 400); }, [d](B& b, DWORD ms) { b.assign(d->c.InputReportByteLength, 0); return d->io(false, b, ms); }}; }
CtlP pick(const ItemP& it, const wchar_t* n, vector<std::pair<int, const wchar_t*>> o, bool adv = false) { auto c = it->add(n, Kind::Choice); c->adv = adv; c->val = -1; for (auto& x : o) c->opts.push_back(x.first), c->names.push_back(x.second); return c; }
int nearest(const vector<int>& o, int v) { if (v < 0) return -1; int r = o[0]; for (int x : o) if (abs(x - v) < abs(r - v)) r = x; return v && !r && o.size() > 1 ? o[1] : r; }   // el aparato tiene más pasos que botones; «No» solo si de verdad es cero
wstring charge(int v, bool in) { return fmt(L"%d %%%ls", v, in ? L", cargando" : L""); }

// ---------- Razer BlackShark ----------
// Preguntar la batería cada pocos segundos corta la conexión de radio. Por eso cada dato se pide una vez, separado del anterior, y luego se escuchan los avisos que envían ellos solos.
struct Shark {
    enum { ANC = 0x12, HS_EQ = 0x13, SIDE_ON = 0x18, SIDE = 0x19, LINK = 0x20, BAT = 0x21, CHARGE = 0x2A, SLEEP = 0x2C, MIC = 0x55, MIX = 0x5C, SLOT = 0x60, SET = 0x80 };
    struct Seen { B v; ULONGLONG next = 0, at = 0; int tries = 0; bool none = false; };
    Port p; BYTE to; bool hs; std::map<int, Seen> seen; ULONGLONG calm = now() + 4000, last = 0; int slot = -1, level = 4; bool off = false, dead = false, slots = false; vector<ItemP> made;
    static B pack(BYTE to, BYTE cmd, const B& a) { B r(64); r[0] = 2; r[2] = 0x60; r[6] = (BYTE)(4 + a.size()); r[9] = to; r[10] = cmd; r[12] = (BYTE)a.size(); std::copy(a.begin(), a.end(), r.begin() + 13); for (int i = 0; i < 62; i++) r[62] ^= r[i]; return r; }
    void take(const B& r) {
        if (r.size() < 64 || r[0] != 2 || (r[11] != 1 && r[11] != 2) || !r[12] || r[12] > 49 || r[10] & SET) return; BYTE c = r[10], v = r[13];
        if (c == LINK) { if (r[11] == 2) { off = v != 1; seen.clear(); slot = -1; slots = false; calm = now() + 3500; } return; }   // se encendieron o se apagaron: lo que se sabía ya no vale
        if (r[1] == 5) { seen[c].none = true; return; } if (v == 0xFF && !(hs && c == HS_EQ)) { if (c == BAT) { off = true; seen[c].v.clear(); } return; }
        if ((c == BAT && v > 100) || (c == SIDE && v > 15) || (c == MIX && v > 20)) return; if (c == SLOT) { if (r[12] >= 4 && r[16] == 1) slot = v; } if (c == ANC && r[12] > 1 && r[14] >= 1 && r[14] <= 4) level = r[14];
        off = false; auto& s = seen[c]; s.v.assign(r.begin() + 13, r.begin() + 13 + r[12]); s.at = now(); s.tries = 0;
    }
    void drain() { B r; for (int k = 0; k < 64 && p.get(r, 1); k++) take(r); }
    bool ask(BYTE c, const B& a, B* got = nullptr) {   // false: sin respuesta
        drain(); if (ULONGLONG t = GetTickCount64(); t - last < 120) Sleep((DWORD)(120 - (t - last))); auto b = pack(to, c, a); bool ok = p.put(b); last = GetTickCount64(); if (!ok) { dead = true; throw Err{MUTE}; }
        for (ULONGLONG t, end = last + 500; (t = GetTickCount64()) < end;) { B r; if (!p.get(r, (DWORD)(end - t))) break; take(r); if (r.size() < 64 || r[0] != 2 || r[10] != c || r[11] != 1) continue; if (r[1] == 5) throw Err{NOFN}; if (r[1] == 1 || r[1] == 4) return false; if (got) got->assign(r.begin() + 13, r.begin() + 13 + min<int>(r[12], 49)); return true; } return false;
    }
    const B* get(BYTE c, ULONGLONG keep = 0) {     // lo que se sabe; pregunta solo si hace falta y ya toca
        drain(); auto& s = seen[c]; bool old = keep && !s.v.empty() && now() - s.at > keep; if (s.none || (!s.v.empty() && !old)) return s.none ? nullptr : &s.v;
        if (now() >= calm && now() >= s.next && (!off || c == BAT)) { s.next = now() + min<ULONGLONG>(30000ull << min(s.tries, 4), 300000); s.tries++; try { ask(c, {}); } catch (Err& e) { if (dead) throw; } }
        auto& t = seen[c]; return t.v.empty() ? nullptr : &t.v;   // el aviso de encendido vacía la lista mientras se espera
    }
    int one(BYTE c) { auto v = get(c); return v ? (*v)[0] : -1; }
    void set(BYTE c, const B& a) { ask(c | SET, a); }
    void ready() { drain(); if (off) throw Err{OFF}; }
    void check(BYTE c, const B& want) { B g; if (!ask(c, {}, &g)) throw Err{L"Los audífonos no confirmaron el cambio"}; if (!g.empty() && g[0] == 0xFF && want[0] != 0xFF) throw Err{OFF}; if (g.size() < want.size() || !std::equal(want.begin(), want.end(), g.begin())) throw Err{NO}; }   // se vuelve a leer: manda lo que quedó
    int eq() { drain(); if (slot < 0 && !slots && !off && now() >= calm && one(BAT) >= 0) { slots = true; for (int i = 0; i < 9 && slot < 0; i++) if (!ask(SLOT, {(BYTE)i})) break; } return slot; }
    void eq(int v) {                               // se activa la curva que ya tiene guardada esa posición, sin tocarla
        ready(); B m; if (!ask(SLOT, {(BYTE)v}, &m) || m.size() < 6 || m[0] != v) throw Err{NO}; m.resize(6); set(0x61, {1}); m[3] = 1; set(SLOT, m); set(0x61, {2}); slot = -1; if (!ask(SLOT, {(BYTE)v}, &m) || slot != v) throw Err{NO};
    }
};
struct SharkKind { const wchar_t *id, *name; char model; bool cable; };   // h: V2 HyperSpeed, 3: V3, p: V3 Pro. El cable va antes que su receptor
const SharkKind SHARKS[] = {{L"1532:056e", L"Razer BlackShark V2 HyperSpeed", 'h', true}, {L"1532:0565", L"Razer BlackShark V2 HyperSpeed", 'h', false}, {L"1532:0579", L"Razer BlackShark V3", '3', true}, {L"1532:057a", L"Razer BlackShark V3", '3', false}, {L"1532:0576", L"Razer BlackShark V3 Pro", 'p', true}, {L"1532:0577", L"Razer BlackShark V3 Pro", 'p', false}};
ItemP sharkItem(shared_ptr<Shark> k, const SharkKind& m) {
    auto it = make_shared<Item>(); it->group = G::Ear; it->kind = L'a'; it->name = m.name; it->usb = it->hid = m.id; it->note = wstring(UNTESTED) + L"Los datos tardan unos segundos en aparecer: preguntarles muy seguido les corta la conexión.";
    it->info(L"Batería", L"")->read = [k] { auto v = k->get(Shark::BAT, 900000); int b = v ? (*v)[0] : -1; if (b < 0) return Val{-1, k->off ? L"Apagados" : L"Sin leer"}; int c = k->one(Shark::CHARGE); return Val{b, charge(b, c == 1)}; };
    if (m.model == 'h') { auto c = pick(it, L"Sonido", {{0, L"Plano"}, {7, L"Juego"}, {8, L"Música"}, {9, L"Película"}}); c->read = [k] { return Val{k->one(Shark::HS_EQ), L""}; }; c->write = [k](int v) { k->ready(); k->set(Shark::HS_EQ, {(BYTE)v}); k->set(0x1E, {1}); k->check(Shark::HS_EQ, {(BYTE)v}); }; }
    else { auto c = pick(it, L"Sonido", {{0, L"Normal"}, {1, L"Juego"}, {2, L"Película"}, {3, L"Música"}, {4, L"Competitivo"}}); c->read = [k] { return Val{k->eq(), L""}; }; c->write = [k](int v) { k->eq(v); }; }
    if (m.model == 'p') {
        auto c = pick(it, L"Cancelación de ruido", {{0, L"No"}, {1, L"Activa"}, {0x50, L"Oír alrededor"}}); c->read = [k] { return Val{k->one(Shark::ANC), L""}; }; c->write = [k](int v) { k->ready(); B a = {(BYTE)v, (BYTE)k->level}; k->set(Shark::ANC, a); k->check(Shark::ANC, {(BYTE)v}); };
        c = pick(it, L"Juego o chat", {{0, L"Solo juego"}, {5, L"Más juego"}, {10, L"Iguales"}, {15, L"Más chat"}, {20, L"Solo chat"}}); c->read = [k] { int v = k->one(Shark::MIX); return Val{v < 0 ? -1 : (v + 2) / 5 * 5, L""}; }; c->write = [k](int v) { k->ready(); k->set(Shark::MIX, {(BYTE)v}); k->check(Shark::MIX, {(BYTE)v}); };
    }
    bool hs = m.model == 'h'; auto c = pick(it, L"Escucharte a ti", {{0, L"No"}, {5, L"Bajo"}, {10, L"Medio"}, {15, L"Alto"}}); c->read = [k, hs] { if (hs && k->one(Shark::SIDE_ON) == 0) return Val{0, L""}; return Val{nearest({0, 5, 10, 15}, k->one(Shark::SIDE)), L""}; };
    c->write = [k, hs](int v) { k->ready(); if (hs && !v) { k->set(Shark::SIDE_ON, {0}); k->check(Shark::SIDE_ON, {0}); return; } k->set(Shark::SIDE_ON, {1}); k->set(Shark::SIDE, {(BYTE)v}); if (hs) k->check(Shark::SIDE_ON, {1}); k->check(Shark::SIDE, {(BYTE)v}); };
    it->info(L"Micrófono", L"")->read = [k] { int v = k->one(Shark::MIC); return Val{v, v < 0 ? L"Sin leer" : v ? L"Micrófono en silencio" : L"Micrófono abierto"}; };
    c = pick(it, L"Apagarse solos", {{0, L"Nunca"}, {15, L"15 min"}, {30, L"30 min"}, {45, L"45 min"}, {60, L"1 hora"}}, true); c->read = [k] { return Val{k->one(Shark::SLEEP), L""}; }; c->write = [k](int v) { k->ready(); k->set(Shark::SLEEP, {(BYTE)v}); k->check(Shark::SLEEP, {(BYTE)v}); };
    return it;
}

// ---------- Logitech nuevos (Centurion) ----------
// El receptor hace de puente: cada orden va dentro de otra, y los audífonos dicen en qué lugar tienen cada función.
typedef std::array<short, 30> Curve;              // diez bandas: frecuencia, dB x 20, anchura x 32
struct Tune { const wchar_t* name; Curve c; };
const vector<Tune> G522 = {{L"Normal", {20, 0, 22, 50, 0, 22, 125, 0, 22, 250, 0, 22, 500, 0, 22, 1000, 0, 22, 2500, 0, 22, 5000, 0, 22, 10000, 0, 22, 20000, 0, 22}},
    {L"Más graves", {20, 60, 22, 50, 50, 22, 125, 35, 22, 250, 20, 32, 500, 0, 22, 1000, 0, 22, 2500, 0, 22, 5000, 0, 22, 10000, 0, 22, 20000, 0, 22}}, {L"Juego", {20, 0, 22, 50, 0, 22, 250, 10, 22, 400, 10, 22, 800, 15, 22, 1500, 20, 22, 2500, 25, 22, 5000, 30, 22, 10000, 35, 22, 19000, 55, 22}},
    {L"Disparos", {20, 0, 22, 50, 0, 22, 125, 0, 22, 400, -20, 22, 800, -20, 22, 1250, 75, 64, 2500, 90, 32, 5000, 35, 22, 10000, 30, 22, 19000, 30, 22}}, {L"Multimedia", {20, 80, 22, 50, 60, 22, 125, 40, 22, 250, -10, 22, 500, -10, 22, 1000, 20, 22, 2500, 40, 22, 5000, 30, 22, 10000, 10, 22, 20000, -10, 22}}};
const vector<Tune> PROX3 = {G522[0], {L"Más graves", {20, 120, 22, 40, 50, 22, 80, 80, 22, 250, 0, 22, 500, 0, 22, 1000, 0, 22, 2500, 0, 22, 5000, 0, 22, 10000, 0, 22, 20000, 0, 22}},
    {L"Detallado", {20, -120, 3, 50, -70, 19, 550, 100, 64, 750, -110, 12, 2450, 60, 64, 2500, 120, 48, 3100, -80, 96, 5000, -70, 22, 5850, -100, 96, 10000, 120, 16}}, G522[4],
    {L"Neutro", {20, -100, 3, 20, -100, 3, 38, 70, 40, 75, 60, 32, 180, -20, 32, 300, 20, 32, 700, -20, 64, 2400, -60, 160, 2475, 90, 80, 20000, 0, 22}}, {L"Torneo", {20, -120, 3, 20, -100, 32, 160, 60, 64, 250, -120, 96, 350, -120, 64, 1100, -120, 32, 2400, 40, 96, 3800, -120, 80, 4000, -120, 128, 5000, 100, 160}}};
B curve(const Curve& c) { B r(3); for (int i = 0; i < 30; i += 3) { int f = c[i], g = c[i + 1] + 120; r.insert(r.end(), {(BYTE)(f >> 8), (BYTE)f, (BYTE)c[i + 2], (BYTE)(g >> 8), (BYTE)g}); } return r; }
struct CentKind { const wchar_t *id, *name; bool old, cable; int side; BYTE mic; bool sleep, timers; const vector<Tune>* eq; bool light, voice, led, noise; };   // side: pasos de «escucharte»; timers: el apagado lleva también los dos tiempos de las luces
const CentKind CENTS[] = {{L"046d:0af7", L"Logitech G Pro X 2", true, false, 100, 1, true, false, nullptr, false, false, false, false}, {L"046d:0b45", L"Logitech G Pro X 3", false, false, 9, 1, true, true, &PROX3, false, true, false, false},
    {L"046d:0b18", L"Logitech G522", false, false, 9, 1, true, true, &G522, true, true, true, false}, {L"046d:0b21", L"Logitech G325", false, false, 9, 0, true, false, nullptr, false, true, true, true},
    {L"046d:0b2e", L"Astro A20 X", false, true, 0, 0, false, false, nullptr, false, false, false, false}, {L"046d:0b35", L"Astro A20 X", false, false, 0, 0, false, false, nullptr, false, false, false, false}};
struct Cent {
    enum { BRIDGE = 3, BAT = 0x0104, SLEEP = 0x0108, EQ = 0x020D, LED = 0x0601, NOISE = 0x0602, SIDE = 0x0604, VOICE = 0x060B, LIMIT = 0x060D, LIGHT = 0x0621 };
    struct Keep { B v; ULONGLONG at; }; Port p; B pre; bool cable, off = false, dead = false; int bridge = -1; std::map<int, int> place; std::map<int, Keep> kept; ULONGLONG rest = 0; wstring why; vector<ItemP> made;
    static B frame(const B& pre, BYTE flags, const B& a) { B f = pre; f.push_back((BYTE)(a.size() + 1)); f.push_back(flags); f.insert(f.end(), a.begin(), a.end()); f.resize(64); return f; }
    static B inside(const B& pre, const B& f) { size_t h = pre.size(); if (f.size() < h + 3 || !std::equal(pre.begin(), pre.end(), f.begin()) || f[h] < 2 || f[h] + h + 1 > f.size()) return {}; return B(f.begin() + h + 2, f.begin() + h + 1 + f[h]); }
    void send(const B& a, BYTE flags = 0) { auto f = frame(pre, flags, a); if (!p.put(f)) { dead = true; throw Err{MUTE}; } }
    void event(const B& a) { if (bridge < 0 || a.size() < 4 || a[0] != bridge || a[1]) return; off = !a[3]; kept.clear(); rest = 0; }   // el receptor avisa cuando se encienden o se apagan
    void drain() { B f; for (int k = 0; k < 64 && p.get(f, 1); k++) event(inside(pre, f)); }
    B wait(ULONGLONG end) { for (ULONGLONG t; (t = GetTickCount64()) < end;) { B f; if (!p.get(f, (DWORD)(end - t))) break; auto a = inside(pre, f); if (a.size() < 2) continue; if (bridge >= 0 && a[0] == bridge && !a[1] && a.size() >= 4) { event(a); if (off) throw Err{OFF}; continue; } return a; } return {}; }
    B direct(BYTE i, BYTE fn, const B& a) { B m = {i, (BYTE)(fn | 1)}; m.insert(m.end(), a.begin(), a.end()); send(m); for (ULONGLONG end = GetTickCount64() + 700;;) { auto r = wait(end); if (r.empty()) throw Err{MUTE}; if (r[0] == 0xFF && r[1] == i) throw Err{NO}; if (r[0] == i && r[1] == (fn | 1)) return B(r.begin() + 2, r.end()); } }
    [[noreturn]] void lost() { B s; try { s = direct((BYTE)bridge, 0, {}); } catch (Err&) {} if (s.size() >= 4 && !s[2] && !s[3]) off = true; throw Err{off ? OFF : L"Los audífonos no respondieron"}; }
    B through(BYTE i, BYTE fn, const B& a) {       // por el puente, en trozos si no cabe
        B m = {0, i, (BYTE)(fn | 1)}; m.insert(m.end(), a.begin(), a.end()); BYTE n = 0; for (size_t at = 0; at < m.size(); n++) { size_t z = min<size_t>(n ? 60 : 56, m.size() - at); B f; if (!n) f = {(BYTE)bridge, 0x11, (BYTE)(m.size() >> 8 & 15), (BYTE)m.size()}; f.insert(f.end(), m.begin() + at, m.begin() + at + z); at += z; send(f, (BYTE)(n << 1 | (at < m.size()))); }
        for (ULONGLONG end = GetTickCount64() + 1200;;) { auto r = wait(end); if (r.empty() || (r[0] == 0xFF && r[1] == bridge)) lost(); if (r[0] != bridge || r[1] != 0x10 || r.size() < 7 || r[4]) continue; if (r[5] == 0xFF && r[6] == i) throw Err{NO}; if (r[5] == i) { off = false; return B(r.begin() + 7, r.end()); } }
    }
    B call(int f, BYTE fn, const B& a = {}) {      // busca el lugar de la función la primera vez y le habla
        drain(); auto hi = [](int x) { return B{(BYTE)(x >> 8), (BYTE)x}; }; if (!cable && bridge < 0) { auto r = direct(0, 0, hi(BRIDGE)); if (r.empty() || !r[0]) throw Err{NOFN}; bridge = r[0]; }
        if (!place.count(f)) { auto r = cable ? direct(0, 0, hi(f)) : through(0, 0, hi(f)); if (r.empty()) throw Err{MUTE}; place[f] = r[0]; } int i = place[f]; if (!i) throw Err{NOFN}; return cable ? direct((BYTE)i, fn, a) : through((BYTE)i, fn, a);
    }
    const B& read(int f, ULONGLONG keep) {         // si duermen no se insiste en cada función
        drain(); auto k = kept.find(f); if (k != kept.end() && now() - k->second.at < keep) return k->second.v; if (now() < rest) throw Err{why}; try { auto v = call(f, 0); return (kept[f] = {v, now()}).v; } catch (Err& e) { if (e.msg != NOFN) why = e.msg, rest = now() + 8000; throw; }
    }
    void write(int f, BYTE fn, const B& a) { call(f, fn, a); kept.erase(f); rest = 0; }
};
ItemP centItem(shared_ptr<Cent> k, const CentKind& m) {
    auto it = make_shared<Item>(); it->group = G::Ear; it->kind = L'a'; it->name = m.name; it->usb = it->hid = m.id; it->note = wstring(UNTESTED) + L"Si usas G HUB, puede volver a cambiar estos ajustes.";
    it->info(L"Batería", L"")->read = [k] { try { auto& v = k->read(Cent::BAT, 60000); if (v.empty() || v[0] > 100) return Val{-1, L"Sin leer"}; return Val{v[0], charge(v[0], v.size() > 2 && (v[2] == 1 || v[2] == 2))}; } catch (Err&) { if (!k->off) throw; return Val{-1, L"Apagados"}; } };
    wstring id = m.id; auto keep = [k, id](const CtlP& c, const wchar_t* n, std::function<void(int)> f) { wstring key = id + L"|" + n; c->read = [key] { return Val{recall(key), L""}; }; c->write = [key, f](int v) { f(v); recall(key, v, true); }; };   // no dicen cómo está: se marca lo último que elegiste
    auto live = [k](const CtlP& c, int f, std::function<int(const B&)> get) { c->read = [k, f, get] { try { return Val{get(k->read(f, 20000)), L""}; } catch (Err&) { if (!k->off) throw; return Val{-1, L""}; } }; };   // apagados no es un fallo
    if (m.eq) { vector<std::pair<int, const wchar_t*>> o; for (auto& t : *m.eq) o.push_back({(int)o.size(), t.name}); keep(pick(it, L"Sonido", o), L"Sonido", [k, e = m.eq](int v) { k->write(Cent::EQ, 0x20, curve(e->at(v).c)); }); }
    if (m.side) {
        vector<int> o = m.side == 100 ? vector<int>{0, 25, 50, 75, 100} : vector<int>{0, 3, 6, 9}; auto c = m.side == 100 ? pick(it, L"Escucharte a ti", {{0, L"No"}, {25, L"25 %"}, {50, L"50 %"}, {75, L"75 %"}, {100, L"100 %"}}) : pick(it, L"Escucharte a ti", {{0, L"No"}, {3, L"Bajo"}, {6, L"Medio"}, {9, L"Alto"}});
        live(c, Cent::SIDE, [o, top = m.side](const B& v) { int x = v.size() >= 4 ? v[3] : v.size() == 2 && top == 100 ? v[1] : -1; return x > top ? -1 : nearest(o, x); });
        c->write = [k, m](int v) { B a = {m.mic, 0xFF, (BYTE)v}; if (m.old && k->call(Cent::SIDE, 0).size() < 4) a = {m.mic, (BYTE)v}; k->write(Cent::SIDE, 0x10, a); };   // el Pro X 2 cambió de formato con una actualización
    }
    if (m.noise) { auto c = it->add(L"Quitar ruido del micrófono", Kind::Toggle); c->max = 1; live(c, Cent::NOISE, [](const B& v) { return v.empty() || v[0] > 1 ? -1 : (int)v[0]; }); c->write = [k](int v) { k->write(Cent::NOISE, 0x10, {(BYTE)v}); }; keep(pick(it, L"Limitar el volumen", {{0, L"No"}, {1, L"Sí"}}), L"Limitar el volumen", [k](int v) { k->write(Cent::LIMIT, 0x10, {(BYTE)v}); }); }
    if (m.light) { static const B ON = {0, 0, 4, 0, 0xB8, 0xFC, 0xFF, 0, 0xAB, 0x64}; keep(pick(it, L"Luces", {{0, L"Apagadas"}, {1, L"Azul de fábrica"}}), L"Luces", [k](int v) { k->write(Cent::LIGHT, 0x30, v ? ON : B(10)); }); }
    if (m.voice) keep(pick(it, L"Avisos", {{1, L"Con voz"}, {0, L"Con tonos"}}, true), L"Avisos", [k](int v) { k->write(Cent::VOICE, 0x50, {0, (BYTE)v}); });
    if (m.led) keep(pick(it, L"Luz al silenciar", {{0, L"No"}, {1, L"Sí"}}, true), L"Luz al silenciar", [k](int v) { k->write(Cent::LED, 0x20, {(BYTE)v}); });
    if (m.sleep) { auto c = pick(it, L"Apagarse solos", {{0, L"Nunca"}, {5, L"5 min"}, {15, L"15 min"}, {30, L"30 min"}, {60, L"1 hora"}}, true); live(c, Cent::SLEEP, [](const B& v) { return v.empty() ? -1 : (int)v[0]; });
        c->write = [k, t = m.timers](int v) { B a = {(BYTE)v}; if (t) { auto o = k->call(Cent::SLEEP, 0); if (o.size() < 3) throw Err{NO}; a.push_back(o[1]); a.push_back(o[2]); } k->write(Cent::SLEEP, 0x10, a); }; }
    if (!m.cable && (m.eq || m.voice)) it->note += L" El sonido, los avisos y las luces no se pueden leer: se marca lo último que elegiste aquí."; return it;
}
std::map<wstring, shared_ptr<Shark>> sharks; std::map<wstring, shared_ptr<Cent>> cents;   // siguen abiertos al buscar de nuevo, para no repetir preguntas

#ifdef PRUEBA
struct FakeShark {                                 // responde como dicen los documentos
    std::map<int, B> v = {{0x12, {1, 3}}, {0x13, {7}}, {0x18, {1}}, {0x19, {9}}, {0x21, {76}}, {0x2A, {0}}, {0x2C, {30}}, {0x55, {0}}, {0x5C, {10}}, {0x1E, {1}}}; int slot = 1, gate = 0; bool on = true, deaf = false; vector<B> log, out; int bat = 0;
    static B say(BYTE c, BYTE how, const B& a) { B r = Shark::pack(0x80, c, a); r[1] = 2; r[11] = how; return r; }
    bool put(B& q) {
        log.push_back(q); BYTE c = q[10]; B a(q.begin() + 13, q.begin() + 13 + q[12]); if (c == 0x21) bat++; if (deaf) return true; if (!on) { out.push_back(say(c, 1, {0xFF})); return true; }
        if (c == 0x60) out.push_back(say(c, 1, {a[0], (BYTE)(a[0] * 2), 1, (BYTE)(a[0] == slot), 7, 0})); else if (c == 0xE1) gate = a[0]; else if (c == 0xE0) { if (gate == 1 && a[1] == a[0] * 2 && a[4] == 7 && a[3] == 1) slot = a[0]; } else if (c & 0x80) { v[c & 0x7F] = a; out.push_back(say(c, 1, {0})); } else if (v.count(c)) out.push_back(say(c, 1, v[c])); else { auto r = say(c, 1, {0}); r[1] = 5; out.push_back(r); } return true;
    }
    bool get(B& b) { if (out.empty()) return false; b = out[0]; out.erase(out.begin()); return true; }
};
struct FakeCent {
    B pre; bool cable = false, on = true, lazy = false; std::map<int, B> v = {{0x0104, {64, 0, 1}}, {0x0108, {30, 5, 10}}, {0x020D, {}}, {0x0601, {}}, {0x0602, {1}}, {0x0604, {1, 0, 0, 6}}, {0x060B, {}}, {0x060D, {}}, {0x0621, {}}}; vector<B> out, raw; B part; std::map<int, B> wrote; int frames = 0;
    void say(const B& a) { out.push_back(Cent::frame(pre, 0, a)); }
    B answer(BYTE i, BYTE fn, const B& a, bool& ok) { ok = true; if (!i) { int f = a[0] << 8 | a[1], n = 4; if (f == 3) return {3, 0, 1}; for (auto& x : v) { if (x.first == f) return {(BYTE)n, 0, 1}; n++; } return {0, 0, 0}; } int n = 4; for (auto& x : v) if (n++ == i) { if (fn & 0xF0) { wrote[x.first] = a; wrote[-x.first] = {fn}; if (x.first == 0x0108) x.second = a.size() == 3 ? a : B{a[0], x.second[1], x.second[2]}; if (x.first == 0x0604) x.second = {a[0], 0, 0, a.back()}; if (x.first == 0x0602) x.second = a; return {}; } return x.second; } ok = false; return {}; }
    bool put(B& f) {
        frames++; raw.push_back(f); size_t h = pre.size(); BYTE flags = f[h + 1]; B a = Cent::inside(pre, f); bool ok; if (cable || (flags < 2 && a[0] != 3)) { auto r = answer(a[0], a[1], B(a.begin() + 2, a.end()), ok); B m = {a[0], a[1]}; if (!ok) m = {0xFF, a[0]}; m.insert(m.end(), r.begin(), r.end()); say(m); return true; }
        if (flags < 2 && a[1] == 1) { say({3, 1, 3, 0xE8, 0, (BYTE)on, 1}); return true; } if (flags < 2) part.clear(); part.insert(part.end(), a.begin(), a.end()); if (flags & 1) return true; if ((int)part.size() - 4 != ((part[2] << 8) | part[3])) return true;
        if (!on) { if (lazy) say({3, 0x11}); else say({0xFF, 3, 0x11, 5}); return true; } say({3, 0x11}); BYTE i = part[5]; auto r = answer(i, part[6], B(part.begin() + 7, part.end()), ok); B m = {3, 0x10, 0, (BYTE)(r.size() + 3), 0, ok ? i : (BYTE)0xFF, ok ? part[6] : i}; m.insert(m.end(), r.begin(), r.end()); say(m); return true;
    }
    bool get(B& b) { if (out.empty()) return false; b = out[0]; out.erase(out.begin()); return true; }
};
template <class T> Port fakePort(shared_ptr<T> f) { return {[f](B& b) { return f->put(b); }, [f](B& b, DWORD) { return f->get(b); }}; }
#endif
}
bool centurion(const wstring& id) { for (auto& m : CENTS) if (id == m.id) return true; return false; }
void headsets(const vector<wstring>& ps, vector<ItemP>& r) {
#ifdef PRUEBA
    const wchar_t* fake = _wgetenv(L"AUDIFONOS"); if (fake) {   // para las capturas
        for (auto& m : SHARKS) if (!wcscmp(fake, m.id)) { auto k = make_shared<Shark>(); k->p = fakePort(make_shared<FakeShark>()); k->to = m.cable ? 0 : 0x80; k->hs = m.model == 'h'; k->calm = 0; r.push_back(sharkItem(k, m)); }
        for (auto& m : CENTS) if (!wcscmp(fake, m.id)) { auto f = make_shared<FakeCent>(); auto k = make_shared<Cent>(); f->pre = k->pre = m.old ? B{0x51} : B{0x50, 0x23}; f->cable = k->cable = m.cable; k->p = fakePort(f); r.push_back(centItem(k, m)); }
    } if (fake || _wgetenv(L"OTROS")) return;
#endif
    auto here = [&](const wchar_t* id) { for (auto& p : ps) if (usbId(p) == id) return true; return false; }; const wchar_t* cable = L"";
    for (auto& m : SHARKS) {
        if (!here(m.id)) { sharks.erase(m.id); continue; } if (!m.cable && !wcscmp(cable, m.name)) continue; auto& k = sharks[m.id]; if (k && k->dead) k.reset();   // con el cable puesto ya está en la lista
        if (!k) { auto d = openHid(ps, m.id, 0xFF14, 1); if (!d || d->c.OutputReportByteLength != 64 || d->c.InputReportByteLength != 64) { sharks.erase(m.id); continue; } k = make_shared<Shark>(); k->p = port(d); k->to = m.cable ? 0 : 0x80; k->hs = m.model == 'h'; } else for (auto& s : k->seen) s.second.next = 0, s.second.tries = 0;
        if (m.cable) cable = m.name; r.push_back(sharkItem(k, m));
    } cable = L"";
    for (auto& m : CENTS) {
        if (!here(m.id)) { cents.erase(m.id); continue; } if (!m.cable && !wcscmp(cable, m.name)) continue; auto& k = cents[m.id]; if (k && k->dead) k.reset();
        if (!k) { auto d = openHid(ps, m.id, 0xFFA0, 1); if (!d || d->c.OutputReportByteLength != 64 || d->c.InputReportByteLength != 64) { cents.erase(m.id); continue; } k = make_shared<Cent>(); k->p = port(d); k->pre = m.old ? B{0x51} : B{0x50, 0x23}; k->cable = m.cable; } else k->rest = 0;
        if (m.cable) cable = m.name; r.push_back(centItem(k, m));
    }
}
#ifdef PRUEBA
void checkHeadsets(std::function<void(const char*, bool)> t) {   // con audífonos de mentira que contestan como los documentados
    auto fails = [](std::function<void()> f) { try { f(); } catch (Err& e) { return e.msg; } return wstring(); }; auto val = [](const ItemP& i, const wchar_t* n) { return i->get(n)->read().v; }; auto put = [](const ItemP& i, const wchar_t* n, int v) { i->get(n)->write(v); };
    auto b = Shark::pack(0x80, 0x99, {7}); t("BlackShark orden", b.size() == 64 && b[0] == 2 && b[2] == 0x60 && b[6] == 5 && b[9] == 0x80 && b[10] == 0x99 && b[12] == 1 && b[13] == 7 && b[62] == (2 ^ 0x60 ^ 5 ^ 0x80 ^ 0x99 ^ 1 ^ 7)); t("BlackShark pregunta", Shark::pack(0, 0x21, {})[6] == 4);
    auto shark = [&](int n, shared_ptr<FakeShark>& f, shared_ptr<Shark>& k) { f = make_shared<FakeShark>(); k = make_shared<Shark>(); k->p = fakePort(f); k->to = SHARKS[n].cable ? 0 : 0x80; k->hs = SHARKS[n].model == 'h'; return sharkItem(k, SHARKS[n]); }; auto was = skew; shared_ptr<FakeShark> f; shared_ptr<Shark> k;
    { auto i = shark(5, f, k); t("BlackShark espera recién conectado", val(i, L"Batería") == -1 && f->log.empty()); skew += 5000; t("V3 Pro bateria", val(i, L"Batería") == 76 && f->log[0][9] == 0x80); for (int n = 0; n < 200; n++) { skew += 2000; val(i, L"Batería"); } t("BlackShark no insiste con la batería", f->bat == 1); skew += 900000; val(i, L"Batería"); t("BlackShark la repasa a los 15 min", f->bat == 2);
        t("V3 Pro lee", val(i, L"Cancelación de ruido") == 1 && val(i, L"Juego o chat") == 10 && val(i, L"Escucharte a ti") == 10 && val(i, L"Apagarse solos") == 30 && val(i, L"Sonido") == 1 && val(i, L"Micrófono") == 0);
        put(i, L"Cancelación de ruido", 0x50); t("V3 Pro conserva el nivel de ruido", f->v[0x12] == B({0x50, 3})); put(i, L"Sonido", 4); t("V3 Pro sonido", f->slot == 4 && val(i, L"Sonido") == 4); put(i, L"Escucharte a ti", 15); t("V3 Pro escucharte", f->v[0x19][0] == 15 && f->v[0x18][0] == 1); put(i, L"Apagarse solos", 60); t("V3 Pro apagado", val(i, L"Apagarse solos") == 60);
        size_t n = f->log.size(); f->out.push_back(FakeShark::say(0x21, 2, {50})); f->out.push_back(FakeShark::say(0x12, 2, {0, 2})); t("BlackShark escucha los avisos", val(i, L"Batería") == 50 && val(i, L"Cancelación de ruido") == 0 && f->log.size() == n);
        f->out.push_back(FakeShark::say(0x20, 2, {0})); f->on = false; t("BlackShark apagados", i->get(L"Batería")->read().text == L"Apagados" && val(i, L"Sonido") == -1 && fails([&] { put(i, L"Apagarse solos", 15); }) == OFF); n = f->bat; for (int q = 0; q < 300; q++) { skew += 2000; val(i, L"Batería"); val(i, L"Juego o chat"); } t("BlackShark apagados: pregunta poco", f->bat - (int)n < 8);
        f->on = true; f->out.push_back(FakeShark::say(0x20, 2, {1})); val(i, L"Batería"); skew += 4000; t("BlackShark vuelven", val(i, L"Batería") == 76 && val(i, L"Sonido") == 4);
        f->deaf = true; t("BlackShark sin confirmar", !fails([&] { put(i, L"Juego o chat", 20); }).empty()); bool only = true; for (auto& q : f->log) only &= !!strchr("\x12\x18\x19\x21\x2a\x2c\x55\x5c\x60\x61", q[10] & 0x7F) && q[10] != 0x61; t("BlackShark solo órdenes de la lista", only); }
    { auto i = shark(0, f, k); skew += 5000; t("V2 HyperSpeed por cable", val(i, L"Sonido") == 7 && f->log[0][9] == 0 && !i->get(L"Cancelación de ruido")); put(i, L"Sonido", 9); put(i, L"Escucharte a ti", 0); t("V2 HyperSpeed cambia", f->v[0x13][0] == 9 && f->v[0x18][0] == 0 && val(i, L"Escucharte a ti") == 0); f->out.push_back(B(5)); f->out.push_back(B(64, 0xFF)); t("BlackShark mensaje roto", val(i, L"Batería") == 76); }
    { auto i = shark(3, f, k); f->on = false; skew += 5000; t("V3 apagados al empezar", val(i, L"Batería") == -1 && k->off && !i->get(L"Juego o chat")); f->v.erase(0x2C); f->on = true; skew += 40000; val(i, L"Batería"); size_t n = f->log.size(); val(i, L"Apagarse solos"); val(i, L"Apagarse solos"); skew += 900000; val(i, L"Apagarse solos"); t("BlackShark función que no existe: no se repite", f->log.size() == n + 1); }
    auto c = curve(G522[1].c); t("Logitech curva", c.size() == 53 && c[3] == 0 && c[4] == 20 && c[5] == 22 && c[6] == 0 && c[7] == 180); c = curve(PROX3[2].c); t("Logitech curva negativa", c[7] == 0 && c[5] == 3 && c[23 + 0] == 0x09 && c[24] == 0x92);
    auto cent = [&](int n, shared_ptr<FakeCent>& f, shared_ptr<Cent>& k) { f = make_shared<FakeCent>(); k = make_shared<Cent>(); f->pre = k->pre = CENTS[n].old ? B{0x51} : B{0x50, 0x23}; f->cable = k->cable = CENTS[n].cable; k->p = fakePort(f); return centItem(k, CENTS[n]); }; shared_ptr<FakeCent> g; shared_ptr<Cent> q;
    { auto i = cent(2, g, q); t("G522 batería", val(i, L"Batería") == 64 && i->get(L"Batería")->read().text == L"64 %, cargando"); B w = {0x50, 0x23, 5, 0, 0, 1, 0, 3}; t("Centurion orden directa", std::equal(w.begin(), w.end(), g->raw[0].begin())); w = {0x50, 0x23, 10, 0, 3, 0x11, 0, 5, 0, 0, 1, 1, 4}; t("Centurion orden por el puente", std::equal(w.begin(), w.end(), g->raw[1].begin())); int n = g->frames; val(i, L"Batería"); t("Centurion no repite", g->frames == n);
        t("G522 lee", val(i, L"Escucharte a ti") == 6 && val(i, L"Apagarse solos") == 30); put(i, L"Apagarse solos", 5); t("G522 conserva los tiempos de luces", g->wrote[0x0108] == B({5, 5, 10})); n = g->frames; put(i, L"Sonido", 3); t("G522 sonido", g->wrote[0x020D] == curve(G522[3].c) && g->frames == n + 2 && val(i, L"Sonido") == 3); n = g->frames; q->call(Cent::EQ, 0x20, B(130, 7)); t("Centurion orden larga en trozos", g->frames == n + 3 && g->wrote[0x020D] == B(130, 7) && g->raw[n][3] == 1 && g->raw[n + 1][3] == 3 && g->raw[n + 2][3] == 4); put(i, L"Escucharte a ti", 9); t("G522 escucharte", g->wrote[0x0604] == B({1, 0xFF, 9}) && g->wrote[-0x0604][0] == 0x11); put(i, L"Luces", 0); t("G522 luces", g->wrote[0x0621] == B(10)); put(i, L"Avisos", 0); t("G522 avisos", g->wrote[0x060B] == B({0, 0}) && g->wrote[-0x060B][0] == 0x51);
        g->say({3, 0, 0, 0}); g->on = false; t("Centurion se apagan", i->get(L"Batería")->read().text == L"Apagados" && val(i, L"Escucharte a ti") == -1 && fails([&] { put(i, L"Avisos", 1); }) == OFF); n = g->frames; val(i, L"Batería"); val(i, L"Batería"); t("Centurion apagados: no insiste", g->frames == n); g->say({3, 0, 0, 1}); g->on = true; t("Centurion vuelven", val(i, L"Batería") == 64); }
    { auto i = cent(3, g, q); g->on = false; g->lazy = true; t("G325 apagados sin aviso", i->get(L"Batería")->read().text == L"Apagados"); g->on = true; skew += 9000; put(i, L"Escucharte a ti", 3); put(i, L"Quitar ruido del micrófono", 0); put(i, L"Apagarse solos", 15); t("G325 cambia", g->wrote[0x0604] == B({0, 0xFF, 3}) && g->wrote[0x0602] == B({0}) && g->wrote[0x0108] == B({15}) && !i->get(L"Sonido")); }
    { auto i = cent(0, g, q); g->v[0x0604] = {1, 40}; t("Pro X 2 formato viejo", val(i, L"Escucharte a ti") == 50); put(i, L"Escucharte a ti", 75); t("Pro X 2 escribe el viejo", g->wrote[0x0604] == B({1, 75}) && g->raw[0][0] == 0x51); put(i, L"Escucharte a ti", 100); t("Pro X 2 escribe el nuevo", g->wrote[0x0604] == B({1, 0xFF, 100})); g->v.erase(0x0104); q->place.clear(); t("función que falta", fails([&] { val(i, L"Batería"); }) == NOFN); }
    { auto i = cent(4, g, q); t("A20 X por cable", val(i, L"Batería") == 64 && i->ctls.size() == 1); g->out.push_back(B(3)); g->out.push_back(B(64, 0xFF)); q->kept.clear(); t("Centurion mensaje roto", val(i, L"Batería") == 64); }
    t("Centurion reconoce", centurion(L"046d:0b18") && !centurion(L"046d:c54d")); skew = was;
}
#endif
