// SPDX-License-Identifier: GPL-3.0-only
// Teclados: Wooting por su canal de configuración, y la escritura de Windows para cualquier marca
// Protocolo: SDK oficial de Wooting (MPL 2.0), y los proyectos omni y Hubless (MIT), que documentan los ajustes.
// Lista cerrada de órdenes: nunca se envían las de arranque, borrado, número de serie, calibración ni autenticación.
#include "core.h"
#include <hidsdi.h>
#include <cstdio>
#include <map>
using std::make_shared; using std::max; using std::min;
typedef vector<BYTE> B; namespace { struct F { int f; bool blob; unsigned v; B b; }; } typedef vector<F> Msg;   // mensajes protobuf: lo que no se conoce se devuelve igual

static unsigned vint(const B& b, size_t& i) { unsigned v = 0; for (int s = 0; i < b.size(); s += 7) { BYTE x = b[i++]; if (s < 32) v |= (unsigned)(x & 127) << s; if (!(x & 128)) return v; } throw Err{L"El teclado envió datos incompletos"}; }
static Msg dec(const B& b) { Msg m; for (size_t i = 0; i < b.size();) { unsigned k = vint(b, i); F f = {(int)(k >> 3), (k & 7) == 2, vint(b, i), {}}; if ((k & 7) != 0 && !f.blob) throw Err{L"El teclado usa un formato que no conozco"}; if (f.blob) { if (f.v > b.size() - i) throw Err{L"El teclado envió datos incompletos"}; f.b.assign(b.begin() + i, b.begin() + i + f.v); i += f.v; } m.push_back(f); } return m; }
static void wr(B& o, unsigned v) { for (; v > 127; v >>= 7) o.push_back(v | 128); o.push_back(v); }
static B enc(const Msg& m) { B o; for (auto& f : m) { wr(o, f.f << 3 | (f.blob ? 2 : 0)); wr(o, f.blob ? f.b.size() : f.v); if (f.blob) o.insert(o.end(), f.b.begin(), f.b.end()); } return o; }
static const F* get(const Msg& m, int f) { for (auto& x : m) if (x.f == f) return &x; return nullptr; }
static unsigned num(const Msg& m, int f, unsigned d) { auto x = get(m, f); return x && !x->blob ? x->v : d; }
static void set(Msg& m, F n) { for (auto& x : m) if (x.f == n.f) { x = n; return; } auto p = m.begin(); while (p != m.end() && p->f < n.f) ++p; m.insert(p, n); }
static void drop(Msg& m, int f) { m.erase(std::remove_if(m.begin(), m.end(), [f](const F& x) { return x.f == f; }), m.end()); }
static F un(int f, unsigned v) { return {f, false, v, {}}; } static F bl(int f, const B& b) { return {f, true, 0, b}; }

static wstring here(const wchar_t* n) { wchar_t f[MAX_PATH]; GetModuleFileNameW(0, f, MAX_PATH); wstring s = f; return s.substr(0, s.rfind(L'\\') + 1) + n; }
static const wchar_t* COPY = L"teclado-original.txt";
struct Woot {
    enum { VERSION = 1, SAVELIGHT = 8, NOW = 11, ANALOG = 20, ACTIVATE = 23, ROWS1 = 35, ROWS2 = 36, RELOAD = 38, BASE = 39, PERKEY = 49, CORE = 50, GLOBAL = 51, NAME = 55, RT = 61 };
    HANDLE h, ev = CreateEventW(0, 1, 0, 0); int slot = 0; bool fine = false, dirtyKeys = false, dirtyLight = false; B base, rt, core, r1, r2, glob; std::map<int, Msg> last; explicit Woot(HANDLE x) : h(x) {} ~Woot() { CloseHandle(h); CloseHandle(ev); }
    B ask(BYTE id, BYTE a = 0) {
        for (int go = 0; go < 2; go++) {
            HidD_FlushQueue(h); BYTE q[8] = {1, 0xD1, 0xDA, id, a}; if (!HidD_SetFeature(h, q, 8)) throw Err{L"El teclado no responde"};
            ULONGLONG end = GetTickCount64() + 900; B r(2047); for (ULONGLONG t; (t = GetTickCount64()) < end;) {
                OVERLAPPED o = {}; o.hEvent = ev; ResetEvent(ev); DWORD n = 0; if (!ReadFile(h, r.data(), r.size(), 0, &o) && GetLastError() != ERROR_IO_PENDING) throw Err{L"El teclado no responde"};
                if (WaitForSingleObject(ev, end - t)) { CancelIoEx(h, &o); GetOverlappedResult(h, &o, &n, 1); break; } if (!GetOverlappedResult(h, &o, &n, 0)) throw Err{L"El teclado no responde"};
                if (r[1] != 0xD1 || r[2] != 0xDA || r[3] != id) continue; if (r[4] != 0x88) throw Err{L"El teclado no aceptó el cambio"}; size_t l = r[5] | r[6] << 8; if (l > r.size() - 7) break; return B(r.begin() + 7, r.begin() + 7 + l);
            }
        } throw Err{L"El teclado no responde"};
    }
    void out(BYTE type, BYTE flags, const B& p) {   // el informe más pequeño en que cabe
        static const int Z[] = {32, 62, 254, 510, 1022, 2046}; size_t n = p.size() + 6; int k = 0; while (k < 6 && Z[k] < (int)n) k++; if (k == 6) throw Err{L"Demasiados ajustes para el teclado"};
        B b(2047); BYTE q[] = {(BYTE)(k + 1), 0xD1, 0xDA, type, flags, (BYTE)p.size(), (BYTE)(p.size() >> 8)}; std::copy(q, q + 7, b.begin()); std::copy(p.begin(), p.end(), b.begin() + 7);
        OVERLAPPED o = {}; o.hEvent = ev; ResetEvent(ev); DWORD w = 0; if (!WriteFile(h, b.data(), b.size(), 0, &o) && GetLastError() != ERROR_IO_PENDING) throw Err{L"El teclado no aceptó el cambio"}; if (WaitForSingleObject(ev, 800)) { CancelIoEx(h, &o); GetOverlappedResult(h, &o, &w, 1); throw Err{L"El teclado no respondió"}; } if (!GetOverlappedResult(h, &o, &w, 0)) throw Err{L"El teclado no aceptó el cambio"};
    }
    void load() { if (dirtyKeys || dirtyLight) return; int s = ask(NOW).at(0); B b = ask(BASE, s), r = ask(RT, s), c = ask(CORE, s), a = ask(ROWS1, s), z = ask(ROWS2, s), g = ask(GLOBAL); slot = s; base = b; rt = r; core = c; r1 = a; r2 = z; glob = g; }
    // Copia de todo antes del primer cambio, una línea por perfil y parte
    static std::map<int, B> copy() { std::map<int, B> m; if (FILE* f = _wfopen(here(COPY).c_str(), L"r")) { int s, k; static char t[8200]; char line[8300]; while (fgets(line, sizeof line, f)) if (sscanf(line, "%d %d %8199s", &s, &k, t) == 3) { B b; for (char* p = t; p[0] && p[1] && *p != '-'; p += 2) { unsigned x; if (sscanf(p, "%2x", &x) != 1) break; b.push_back(x); } m[s << 8 | k] = b; } fclose(f); } return m; }
    void backup() {
        if (GetFileAttributesW(here(COPY).c_str()) != INVALID_FILE_ATTRIBUTES) return; std::map<int, B> m; m[GLOBAL] = ask(GLOBAL); for (int s = 0; s < 4; s++) if (!ask(NAME, s).empty()) for (int k : {(int)BASE, (int)RT, (int)PERKEY, (int)CORE, (int)ROWS1, (int)ROWS2}) m[s << 8 | k] = ask(k, s);
        wstring tmp = here(L"teclado-original.tmp"); FILE* f = _wfopen(tmp.c_str(), L"w"); if (!f) throw Err{L"No pude guardar la copia de tu teclado"}; for (auto& x : m) { fprintf(f, "%d %d ", x.first >> 8, x.first & 255); if (x.second.empty()) fputc('-', f); for (BYTE c : x.second) fprintf(f, "%02X", c); fputc('\n', f); } bool bad = ferror(f); if (fclose(f) || bad || !MoveFileW(tmp.c_str(), here(COPY).c_str())) throw Err{L"No pude guardar la copia de tu teclado"};
    }
    BYTE keep() const { return slot << 1 | 1; }
    int mm(unsigned v) const { float x = v > 255 ? (v & 0x3FFF) / 16383.f : v / 255.f; return (int)lroundf(x * 80) * 5; }   // centésimas de milímetro, de 0,05 en 0,05
    unsigned code(int c) const { return fine ? 0x4000 | lroundf(c / 400.f * 16383) : (unsigned)lroundf(c / 400.f * 255); }   // antes del firmware 2.13, un solo byte
    Msg keys() const { auto m = dec(base); auto f = get(m, 1); return f && f->blob ? dec(f->b) : Msg(); }
    void keys(const Msg& k) { backup(); auto m = dec(base); set(m, bl(1, enc(k))); base = enc(m); out(0x1D, 0, rt); out(0x11, 0, base); dirtyKeys = true; }   // se nota al momento; se graba al soltar
    void light(bool rows) { backup(); if (rows) { out(0x0E, 0, r1); out(0x0F, 0, r2); } out(0x16, 0, core); dirtyLight = true; }
    // Luz: un color por tecla y, encima, un efecto. 1 ola, 2 barrido, 3 respirar, 4 ciclo, 14 nebulosa y 15 espiral; las dos últimas llevan sus propios colores
    static int rgb(unsigned v) { int R = v >> 8 & 0xF8, G = v >> 3 & 0xFC, Z = v << 3 & 0xF8; return (R | R >> 5) << 16 | (G | G >> 6) << 8 | (Z | Z >> 5); }
    static unsigned c565(int c) { return (c >> 16 & 0xF8) << 8 | (c >> 8 & 0xFC) << 3 | (c & 0xF8) >> 3; }
    static bool known(int f) { return (f >= 1 && f <= 4) || f == 14 || f == 15; } static int speedAt(int fx) { return fx == 3 ? 1 : fx >= 14 ? 3 : 2; }
    void cells(int* px) const { for (int i = 0; i < 126; i++) px[i] = 0; int r = 0; for (auto* b : {&r1, &r2}) { r = b == &r2 ? 3 : 0; for (auto& row : dec(*b)) if (row.blob && r < 6) { int c = 0; for (auto& p : dec(row.b)) if (p.blob) for (size_t i = 0; i < p.b.size();) { unsigned v = vint(p.b, i); if (c < 21) px[r * 21 + c++] = rgb(v); } else if (c < 21) px[r * 21 + c++] = rgb(p.v); r++; } } }
    void paint(const int* px) { for (int half = 0; half < 2; half++) { Msg m; for (int r = 0; r < 3; r++) { B p; for (int c = 0; c < 21; c++) wr(p, c565(px[(half * 3 + r) * 21 + c])); m.push_back(bl(1, enc({bl(1, p)}))); } (half ? r2 : r1) = enc(m); } light(true); }
    Msg layers() const { auto m = dec(core); auto e = get(m, 4); return e && e->blob ? dec(e->b) : Msg(); }
    int effect(Msg* p = nullptr) const { bool any = get(dec(core), 3); for (auto& l : layers()) if (l.f == 1 && l.blob) { any = true; for (auto& x : dec(l.b)) if (x.blob && known(x.f)) { if (p) *p = dec(x.b); return x.f; } } return any ? -1 : 0; }   // -1: uno que solo conoce Wootility
    void effect(int fx, const Msg& p) {
        auto all = layers(); if (!fx) all.clear(); else { F mine = bl(1, enc({bl(fx, enc(p))})); bool done = false; for (auto& l : all) if (l.f == 1 && l.blob && !done) for (auto& x : dec(l.b)) if (x.blob && known(x.f)) { l = mine; done = true; break; } if (!done) all.insert(all.begin(), mine); }
        auto m = dec(core); drop(m, 3); set(m, bl(4, enc(all))); core = enc(m); light(false);
    }
    void choose(int fx) { Msg old; int was = effect(&old); if (was > 0) last[was] = old; if (fx < 0) throw Err{L"Ese efecto solo se puede elegir en Wootility"}; Msg p; if (fx) { if (last.count(fx)) p = last[fx]; else { static const std::map<int, Msg> D = {{1, {un(1, 0), un(2, 16), un(3, 0)}}, {2, {un(1, 1), un(2, 16), un(3, 30), un(4, 0)}}, {3, {un(1, 16), un(3, 0)}}, {4, {un(1, 0), un(2, 16)}}, {14, {un(1, 0x181F), un(2, 0x07E1), un(3, 16), un(4, 25)}}, {15, {un(1, 0xF81F), un(2, 0x07FF), un(3, 32), un(4, 100)}}}; p = D.at(fx); } } effect(fx, p); }
    int speed() const { Msg p; int fx = effect(&p); if (fx < 1) return 16; int v = num(p, speedAt(fx), 0); return fx == 15 ? abs((v >> 1) ^ -(v & 1)) : v; }
    void speed(int v) { Msg p; int fx = effect(&p); if (fx < 1) return; int f = speedAt(fx), o = num(p, f, 0); set(p, un(f, fx == 15 ? (o & 1 ? 2 * v - 1 : 2 * v) : v)); effect(fx, p); }   // la espiral guarda también el sentido de giro
    int tone(int n) const { Msg p; int fx = effect(&p); return fx < 14 ? 0 : 1 << 24 | rgb(num(p, n, 0)); }
    void tone(int n, int c) { Msg p; int fx = effect(&p); if (fx < 14) return; set(p, un(n, c565(c))); effect(fx, p); }
    void mine() { backup(); auto o = copy(); int s = slot << 8; if (!o.count(s | CORE)) throw Err{L"No encuentro la copia de tus luces"}; core = o[s | CORE]; r1 = o[s | ROWS1]; r2 = o[s | ROWS2]; last.clear(); light(true); }
    void save() {                                  // a la memoria del teclado, y se relee para comprobarlo
        if (dirtyKeys) { dirtyKeys = false; out(0x1D, keep(), rt); out(0x11, keep(), base); Sleep(60); if (ask(BASE, slot) != base) throw Err{L"El teclado no guardó el ajuste"}; }
        if (dirtyLight) { dirtyLight = false; out(0x0E, 0, r1); out(0x0F, 0, r2); out(0x16, 0, core); ask(SAVELIGHT, slot); Sleep(60); if (ask(CORE, slot) != core || ask(ROWS1, slot) != r1) throw Err{L"El teclado no guardó la luz"}; }
    }
    void restore() {
        auto o = copy(); if (o.empty()) throw Err{L"Aún no hay ninguna copia"}; dirtyKeys = dirtyLight = false; int now = ask(NOW).at(0);
        for (int s = 0; s < 4; s++) if (o.count(s << 8 | BASE)) for (int live = s == now; live >= 0; live--) { BYTE f = live ? 0 : s << 1 | 1; out(0x1D, f, o[s << 8 | RT]); out(0x11, f, o[s << 8 | BASE]); }
        out(0x0E, 0, o[now << 8 | ROWS1]); out(0x0F, 0, o[now << 8 | ROWS2]); out(0x16, 0, o[now << 8 | CORE]); ask(SAVELIGHT, now); if (o.count(GLOBAL)) out(0x17, 1, o[GLOBAL]); Sleep(80); load();
    }
};

ItemP wooting(HANDLE h, const wstring& name) {
    auto k = make_shared<Woot>(h); auto it = make_shared<Item>(); it->group = G::Keyboard; it->name = name; it->info(L"Conexión", L"USB"); std::weak_ptr<Item> me = it; B v = k->ask(Woot::VERSION); k->fine = v.at(0) > 2 || (v[0] == 2 && v.at(1) >= 13); k->load();
    auto c = it->add(L"Perfil", Kind::Choice); for (int s = 0; s < 4; s++) { auto b = k->ask(Woot::NAME, s); if (b.empty()) continue; auto n = get(dec(b), 1); std::string t = n ? std::string(n->b.begin(), n->b.end()) : ""; wchar_t w[64] = L""; MultiByteToWideChar(CP_UTF8, 0, t.c_str(), -1, w, 63); c->opts.push_back(s); c->names.push_back(*w ? w : fmt(L"Perfil %d", s + 1)); }
    c->read = [k] { k->load(); return Val{k->slot, L""}; };   // va primero: los demás salen de esta lectura
    c->write = [k, me](int s) { k->save(); k->ask(Woot::ACTIVATE, s); Sleep(100); k->ask(Woot::RELOAD, 0); Sleep(100); k->load(); if (k->slot != s) throw Err{L"El teclado no cambió de perfil"}; if (auto i = me.lock()) readItem(i); };
    auto dist = [&](const wchar_t* n, int lo, int hi, std::function<int(const Msg&)> rd, std::function<void(Msg&, int)> wr) { auto c = it->add(n, Kind::Range); c->min = lo; c->max = hi; c->step = 5; c->unit = L" mm"; c->read = [k, rd] { return Val{rd(k->keys()), L""}; }; c->write = [k, wr](int v) { auto m = k->keys(); wr(m, v); k->keys(m); }; };
    auto flag = [&](const wchar_t* n, bool adv, std::function<int(const Msg&)> rd, std::function<void(Msg&, int)> wr) { auto c = it->add(n, Kind::Toggle); c->adv = adv; c->read = [k, rd] { return Val{rd(k->keys()), L""}; }; c->write = [k, wr](int v) { auto m = k->keys(); wr(m, v); k->keys(m); }; };
    dist(L"Punto de activación", 10, 400, [k](const Msg& m) { return k->mm(num(m, 1, k->code(150))); }, [k](Msg& m, int v) { set(m, un(1, k->code(v))); });
    flag(L"Rapid Trigger", false, [](const Msg& m) { return (int)num(m, 3, 0); }, [](Msg& m, int v) { set(m, un(3, v)); });
    dist(L"Sensibilidad al pulsar", 10, 235, [k](const Msg& m) { return k->mm(num(m, 4, k->code(40))); }, [k](Msg& m, int v) { set(m, un(4, k->code(v))); });
    dist(L"Sensibilidad al soltar", 10, 235, [k](const Msg& m) { unsigned p = num(m, 4, k->code(40)), r = num(m, 8, 0); return k->mm(r ? r : p); }, [k](Msg& m, int v) { if (k->mm(num(m, 4, k->code(40))) == v) drop(m, 8); else set(m, un(8, k->code(v))); });
    flag(L"En todo el recorrido", false, [](const Msg& m) { return num(m, 7, 1) ? 0 : 1; }, [](Msg& m, int v) { set(m, un(7, !v)); });
    flag(L"Modo Tachyon", true, [](const Msg& m) { return (int)num(m, 5, 0); }, [](Msg& m, int v) { set(m, un(5, v)); if (get(m, 9)) set(m, un(9, v)); });
    auto cs = it->cells = make_shared<Cells>();
    c = it->add(L"Teclas", Kind::Choice); c->read = [k, cs] { int p[126]; k->cells(p); unsigned h = 7; for (int v : p) h = h * 31 + v; std::lock_guard<std::mutex> l(cs->m); std::copy(p, p + 126, cs->px); return Val{(int)(h & 0x7FFFFFFF), L""}; }; c->write = [k, cs](int) { int p[126]; { std::lock_guard<std::mutex> l(cs->m); std::copy(cs->px, cs->px + 126, p); } k->paint(p); };
    c = it->add(L"Efecto", Kind::Choice); c->opts = {0, 3, 1, 2, 4, 14, 15}; c->names = {L"Fija", L"Respirar", L"Ola", L"Barrido", L"Ciclo", L"Nebulosa", L"Espiral"}; c->read = [k] { return Val{k->effect(), L""}; }; c->write = [k, me](int v) { k->choose(v); if (auto i = me.lock()) for (auto n : {L"Velocidad", L"Color A", L"Color B"}) if (auto x = i->get(n)) { int q = x->read().v; ui([x, q] { x->val = q; }); } };
    c = it->add(L"Velocidad", Kind::Range); c->min = 1; c->max = 60; c->read = [k] { return Val{k->speed(), L""}; }; c->write = [k](int v) { k->speed(v); };
    for (int n : {1, 2}) { c = it->add(n == 1 ? L"Color A" : L"Color B", Kind::Choice); c->read = [k, n] { return Val{k->tone(n), L""}; }; c->write = [k, n](int v) { k->tone(n, v); }; }
    c = it->add(L"Mis luces", Kind::Choice); c->read = [] { return Val{0, L""}; }; c->write = [k, me](int) { k->mine(); if (auto i = me.lock()) { ui([i] { for (auto& c : i->ctls) c->at = 0; }); post([i] { readItem(i); ui([] {}); }); } };
    c = it->add(L"Brillo de las teclas", Kind::Range); c->unit = L" %"; c->step = 5; c->read = [k] { auto m = dec(k->core); auto b = get(m, 1); return Val{b ? (int)lroundf(num(dec(b->b), 1, 255) / 255.f * 20) * 5 : 100, L""}; }; c->write = [k](int v) { auto m = dec(k->core); auto b = get(m, 1); Msg q = b ? dec(b->b) : Msg(); set(q, un(1, lroundf(v * 2.55f))); set(m, bl(1, enc(q))); k->core = enc(m); k->light(false); };
    c = it->add(L"Apagar las luces tras", Kind::Choice); c->adv = true; c->unit = L" min"; c->opts = {5, 10, 30, 60}; c->read = [k] { auto m = dec(k->glob); auto t = get(m, 1); return Val{t ? (int)num(dec(t->b), 2, 0) : 0, L""}; };
    c->write = [k](int v) { k->backup(); auto m = dec(k->glob); auto t = get(m, 1); Msg q = t ? dec(t->b) : Msg(); set(q, un(1, min<unsigned>(num(q, 1, v), v))); set(q, un(2, v)); set(m, bl(1, enc(q))); B n = enc(m); k->out(0x17, 1, n); Sleep(60); k->glob = k->ask(Woot::GLOBAL); if (k->glob != n) throw Err{L"El teclado no guardó el tiempo"}; };
    it->save = [k] { k->save(); }; it->restore = [k] { k->restore(); };
    return it;
}
// Escritura: ajustes de Windows, iguales para cualquier teclado
void typing(const ItemP& it) {
    auto sp = [](UINT a, UINT b, void* p) { if (!SystemParametersInfoW(a, b, p, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE)) throw Err{L"Windows no aceptó el cambio"}; };
    auto c = it->add(L"Velocidad de repetición", Kind::Range); c->max = 31; c->def = 31; c->read = [] { DWORD v = 31; SystemParametersInfoW(SPI_GETKEYBOARDSPEED, 0, &v, 0); return Val{(int)v, L""}; }; c->write = [sp](int v) { sp(SPI_SETKEYBOARDSPEED, v, 0); };
    c = it->add(L"Espera antes de repetir", Kind::Choice); c->opts = {0, 1, 2, 3}; c->names = {L"Corta", L"Media", L"Larga", L"Muy larga"}; c->def = 1; c->read = [] { int v = 1; SystemParametersInfoW(SPI_GETKEYBOARDDELAY, 0, &v, 0); return Val{v, L""}; }; c->write = [sp](int v) { sp(SPI_SETKEYBOARDDELAY, v, 0); };
    c = it->add(L"Aviso al pulsar Mayús 5 veces", Kind::Toggle); c->read = [] { STICKYKEYS k = {sizeof k, 0}; SystemParametersInfoW(SPI_GETSTICKYKEYS, sizeof k, &k, 0); return Val{k.dwFlags & SKF_HOTKEYACTIVE ? 1 : 0, L""}; }; c->write = [sp](int v) { STICKYKEYS k = {sizeof k, 0}; SystemParametersInfoW(SPI_GETSTICKYKEYS, sizeof k, &k, 0); k.dwFlags = v ? k.dwFlags | SKF_HOTKEYACTIVE : k.dwFlags & ~SKF_HOTKEYACTIVE; sp(SPI_SETSTICKYKEYS, sizeof k, &k); };
}

// ---------- Recorrido en vivo ----------
// Solo la profundidad de la tecla más hundida, y solo con la ficha a la vista. Qué tecla es se descarta aquí mismo.
struct Depth::Run { HANDLE h = INVALID_HANDLE_VALUE, stop = CreateEventW(0, 1, 0, 0); ~Run() { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); CloseHandle(stop); } };
void Depth::start(const wstring& path, std::function<void()> f) {
    if (run) return; auto s = run = make_shared<Run>(); s->h = CreateFileW(path.c_str(), GENERIC_READ, 3, 0, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, 0); if (s->h == INVALID_HANDLE_VALUE) { run.reset(); return; }
    std::thread([this, s, f] { HANDLE ev = CreateEventW(0, 1, 0, 0), w[2] = {s->stop, ev}; ULONGLONG at = 0; for (;;) { BYTE b[64] = {}; OVERLAPPED o = {}; o.hEvent = ev; ResetEvent(ev); DWORD n = 0; if (!ReadFile(s->h, b, 49, 0, &o) && GetLastError() != ERROR_IO_PENDING) break; if (WaitForMultipleObjects(2, w, 0, INFINITE) != 1) { CancelIoEx(s->h, &o); GetOverlappedResult(s->h, &o, &n, 1); break; } if (!GetOverlappedResult(s->h, &o, &n, 0)) break; int m = 0; for (DWORD i = 1; i + 2 < n; i += 3) m = max(m, (int)b[i + 2]); SecureZeroMemory(b, sizeof b); ULONGLONG t = GetTickCount64(); now = m; if (m > top) top = m; if (t - at > 30 || !m) { at = t; ui(f); } } CloseHandle(ev); }).detach();
}
void Depth::stop() { if (run) { SetEvent(run->stop); run.reset(); } now = top = 0; }
