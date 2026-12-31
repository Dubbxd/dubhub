// SPDX-License-Identifier: GPL-3.0-only
// Perfiles: las funciones de un aparato descritas en un archivo de texto. Solo se abre el archivo del aparato
// conectado, que se llama como su número USB (dispositivos\1038-2232.txt). El formato está en docs/DISPOSITIVOS.md
#include "core.h"
#include <hidsdi.h>
#include <shellapi.h>
static wstring trim(const wstring& s) { size_t a = s.find_first_not_of(L" \t\r"), b = s.find_last_not_of(L" \t\r"); return a == wstring::npos ? L"" : s.substr(a, b - a + 1); }
static vector<wstring> cut(const wstring& s, wchar_t c) { vector<wstring> r; size_t a = 0, b; do { b = s.find(c, a); wstring p = trim(s.substr(a, b == wstring::npos ? b : b - a)); if (!p.empty()) r.push_back(p); a = b + 1; } while (b != wstring::npos); return r; }
static wstring dir() { wchar_t f[MAX_PATH]; GetModuleFileNameW(0, f, MAX_PATH); wstring s = f; return s.substr(0, s.rfind(L'\\') + 1); }
static bool slurp(const wstring& p, wstring& t) {
    HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, 3, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) return false; DWORD z = GetFileSize(h, 0), n = 0; if (z > 65536) { CloseHandle(h); throw Err{L"El archivo pasa de 64 KB"}; }
    std::string b(z, 0); BOOL ok = ReadFile(h, &b[0], z, &n, 0); CloseHandle(h); if (!ok) return false; b.resize(n); if (b.find("\xEF\xBB\xBF") == 0) b.erase(0, 3); int k = MultiByteToWideChar(CP_UTF8, 0, b.data(), n = b.size(), 0, 0); t.assign(k, 0); MultiByteToWideChar(CP_UTF8, 0, b.data(), n, &t[0], k); return true;
}
static int num(const wstring& s, int base, int lo, int hi) { wchar_t* e; long v = wcstol(s.c_str(), &e, base); if (s.empty() || *e || v < lo || v > hi) throw Err{L"número no válido: «" + s.substr(0, 24) + L"»"}; return v; }
static std::pair<int, int> span(const wstring& s, int lo, int hi) { size_t p = s.find(L'-', 1); return p == wstring::npos ? std::make_pair(num(s, 10, lo, hi), num(s, 10, lo, hi)) : std::make_pair(num(trim(s.substr(0, p)), 10, lo, hi), num(trim(s.substr(p + 1)), 10, lo, hi)); }

typedef vector<short> Pack;                        // bytes de una orden; -1 valor, -2 su byte alto, -3 su byte bajo; -4, -5 y -6 rojo, verde y azul; -7 cualquiera, en una respuesta
static Pack pack(const wstring& s, bool val, bool any = false) {
    static const wchar_t* RGB[] = {L"{r}", L"{g}", L"{b}"}; Pack r; bool has = false; for (auto& w : cut(s, L' ')) if (any && w == L"..") r.push_back(-7); else if (auto c = std::find_if(RGB, RGB + 3, [&](const wchar_t* x) { return w == x; }); val && c != RGB + 3) { has = true; r.push_back(-4 - (c - RGB)); } else if (w == L"{v}" || w == L"{alto}" || w == L"{bajo}") { if (!val) throw Err{L"solo «escribir» admite " + w}; has = true; r.push_back(w == L"{v}" ? -1 : w == L"{alto}" ? -2 : -3); } else { if (w.size() != 2) throw Err{L"cada byte lleva dos cifras: «" + w.substr(0, 24) + L"»"}; r.push_back(num(w, 16, 0, 255)); }
    if (r.empty() || r.size() > 1024) throw Err{L"orden vacía o demasiado larga"}; if (val && !has) throw Err{L"a «escribir» le falta {v}"}; return r;
}
struct Fn { int chAt = -1, chBits = 0; vector<int> chIs; Pack chAsk, chReply; bool chNone = false; wstring name, unit; Pack ask, reply; vector<Pack> put, keep; int from = -1, to = -1, mask = 65535, off = -1, offIs = 0; bool color = false; std::pair<int, int> ok{0, 65535}, raw{0, 0}, shown{0, 0}; vector<int> opts; vector<wstring> names; int min = 0, max = 0, step = 1; bool range = false, toggle = false, adv = false, conv = false; };
struct Profile_ { wstring name, shape, source, note; wchar_t kind = 0; bool tested = false, source_ = false, mine = false, feature = false, own = false; int page = 0, usage = 0, port = -1, wait = 20; int x0 = 0, x1 = 0, xat = 0; vector<Fn> fns; };

int hue(int v) { int h = v / 1000, s = v % 1000; float x = h / 60.f, f = x - (int)x; int p = s ? 0 : 255, q = s ? 255 * (1 - f) : 255, t = s ? 255 * f : 255, M[6][3] = {{255, t, p}, {q, 255, p}, {p, 255, t}, {p, q, 255}, {t, p, 255}, {255, p, q}}; auto m = M[(int)x % 6]; return m[0] << 16 | m[1] << 8 | m[2]; }   // un color viaja como tono × 1000 + saturación
static Profile_ parse(const wstring& t) {
    Profile_ p; Fn* f = nullptr; int line = 0; static const std::pair<const wchar_t*, wchar_t> T[] = {{L"raton", L'r'}, {L"teclado", L't'}, {L"auriculares", L'a'}, {L"microfono", L'm'}};
    size_t a = 0; while (a <= t.size()) {
        size_t e = t.find(L'\n', a); wstring l = t.substr(a, e == wstring::npos ? e : e - a); a = e == wstring::npos ? t.size() + 1 : e + 1; line++; size_t c = l.find(L" #"); if (c != wstring::npos) l.resize(c); l = trim(l); if (l.empty() || l[0] == L'#') continue;
        try {
            if (l[0] == L'[') { if (l.back() != L']' || l.size() < 3) throw Err{L"sección sin cerrar"}; if (p.fns.size() == 32) throw Err{L"más de 32 funciones"}; p.fns.emplace_back(); f = &p.fns.back(); f->name = trim(l.substr(1, l.size() - 2)); continue; }
            size_t q = l.find(L'='); if (q == wstring::npos) throw Err{L"se esperaba «clave = valor»"}; wstring k = trim(l.substr(0, q)), v = trim(l.substr(q + 1)); if (v.empty()) throw Err{L"«" + k + L"» está vacía"};
            if (!f) {
                if (k == L"nombre") p.name = v; else if (k == L"forma") p.shape = v; else if (k == L"fuente") p.source = v; else if (k == L"nota") p.note = v; else if (k == L"probado") p.tested = v == L"si" || v == L"sí", p.source_ = v == L"fuente"; else if (k == L"interfaz") p.port = num(v, 10, 0, 15); else if (k == L"espera") p.wait = num(v, 10, 0, 200);
                else if (k == L"tipo") { for (auto& x : T) if (v == x.first) p.kind = x.second; if (!p.kind) throw Err{L"tipo: raton, teclado, auriculares o microfono"}; }
                else if (k == L"canal" && v == L"propio") p.own = true; else if (k == L"canal") { auto w = cut(v, L':'); if (w.size() != 2) throw Err{L"canal = página:uso, en hexadecimal"}; p.page = num(w[0], 16, 0, 0xFFFF); p.usage = num(w[1], 16, 0, 0xFFFF); if (p.page < 0x100 || p.page == 0xF1D0) throw Err{L"solo se permiten canales propios del fabricante, no los de teclas ni llaves de seguridad"}; }
                else if (k == L"metodo") { if (v != L"informe" && v != L"feature") throw Err{L"metodo: informe o feature"}; p.feature = v == L"feature"; }
                else if (k == L"suma") { auto w = cut(v, L' '); if (w.size() != 3 || w[0] != L"xor") throw Err{L"suma = xor desde-hasta destino"}; auto r = span(w[1], 0, 1023); p.x0 = r.first; p.x1 = r.second; p.xat = num(w[2], 10, 1, 1023); }
                else throw Err{L"no conozco «" + k.substr(0, 24) + L"»"};
            } else {
                if (k == L"leer") f->ask = pack(v, false); else if (k == L"responde") f->reply = pack(v, false, true); else if (k == L"escribir") f->put.push_back(pack(v, true)); else if (k == L"guardar") f->keep.push_back(pack(v, false)); else if (k == L"unidad") f->unit = L" " + v;
                else if (k == L"valor") { auto r = span(v, 0, 1023); f->from = r.first; f->to = r.second; if (abs(f->to - f->from) > 1) throw Err{L"un valor ocupa uno o dos bytes"}; }
                else if (k == L"mascara") f->mask = num(v, 16, 1, 65535); else if (k == L"apagado") { auto w = cut(v, L' '); if (w.size() != 2) throw Err{L"apagado = byte valor"}; f->off = num(w[0], 10, 0, 1023); f->offIs = num(w[1], 10, 0, 255); }
                else if (k == L"valido") f->ok = span(v, 0, 65535);
                else if (k == L"cargando") { auto w = cut(v, L' '); if (w.size() < 2) throw Err{L"cargando = byte valor, o byte &bits"}; f->chAt = num(w[0], 10, 0, 1023); for (size_t i = 1; i < w.size(); i++) if (w[i][0] == L'&') f->chBits = num(w[i].substr(1), 16, 1, 255); else f->chIs.push_back(num(w[i], 10, 0, 255)); }
                else if (k == L"leer carga") f->chAsk = pack(v, false); else if (k == L"responde carga") f->chReply = pack(v, false, true); else if (k == L"nivel al cargar") f->chNone = v == L"no";
                else if (k == L"convierte") { auto w = cut(v, L' '); if (w.size() != 2) throw Err{L"convierte = 0-4 0-100"}; f->raw = span(w[0], 0, 65535); f->shown = span(w[1], 0, 65535); if (f->raw.first == f->raw.second) throw Err{L"convierte: rango vacío"}; f->conv = true; }
                else if (k == L"rango") { auto w = cut(v, L' '); if (w.empty() || w.size() > 2) throw Err{L"rango = 0-10 1"}; auto r = span(w[0], 0, 65535); f->min = r.first; f->max = r.second; f->step = w.size() > 1 ? num(w[1], 10, 1, 65535) : 1; f->range = true; if (f->max <= f->min) throw Err{L"rango vacío"}; }
                else if (k == L"opciones") { for (auto& o : cut(v, L',')) { size_t s = o.find(L' '); if (s == wstring::npos) throw Err{L"opciones = 0 Bajo, 1 Alto"}; f->opts.push_back(num(o.substr(0, s), 10, 0, 65535)); f->names.push_back(trim(o.substr(s))); } if (f->opts.size() < 2) throw Err{L"hacen falta dos opciones o más"}; }
                else if (k == L"color") f->color = v == L"si" || v == L"sí"; else if (k == L"interruptor") f->toggle = v == L"si" || v == L"sí"; else if (k == L"avanzado") f->adv = v == L"si" || v == L"sí"; else throw Err{L"no conozco «" + k.substr(0, 24) + L"»"};
            }
        } catch (Err& x) { throw Err{fmt(L"línea %d: ", line) + x.msg}; }
    }
    if (p.name.empty() || !p.kind || (!p.page && !p.own)) throw Err{L"faltan nombre, tipo o canal"}; if (p.source.empty()) throw Err{L"falta «fuente»: de dónde salen las órdenes"}; if (p.fns.empty()) throw Err{L"no tiene ninguna función"};
    for (auto& x : p.fns) { if (x.ask.empty() && x.put.empty()) throw Err{L"[" + x.name + L"]: falta leer o escribir"}; if (!x.ask.empty() && x.from < 0) throw Err{L"[" + x.name + L"]: falta «valor», el byte de la respuesta"}; if (!x.put.empty() && x.range + x.toggle + x.color + !x.opts.empty() != 1) throw Err{L"[" + x.name + L"]: para escribir usa uno: rango, opciones, interruptor o color"}; for (auto& z : x.put) if (std::any_of(z.begin(), z.end(), [](short y) { return y <= -4; }) != x.color) throw Err{L"[" + x.name + L"]: {r}, {g} y {b} van con «color = si»"}; for (auto& y : p.fns) if (&x != &y && x.name == y.name) throw Err{L"[" + x.name + L"] está repetida"}; } return p;
}

// ---------- Conversación con el aparato ----------
struct Wire {
    wstring id; HANDLE h, ev = CreateEventW(0, 1, 0, 0); HIDP_CAPS c; Profile_ p; Pack last; vector<BYTE> got; ULONGLONG at = 0, mute = 0; int noCharge = 0; Wire(HANDLE x, HIDP_CAPS k, Profile_ q) : h(x), c(k), p(std::move(q)) {} ~Wire() { CloseHandle(h); CloseHandle(ev); }
    bool io(bool wr, vector<BYTE>& b, DWORD ms) { OVERLAPPED o = {}; o.hEvent = ev; DWORD n = 0; ResetEvent(ev); BOOL ok = wr ? WriteFile(h, b.data(), b.size(), 0, &o) : ReadFile(h, b.data(), b.size(), 0, &o); if (!ok && GetLastError() != ERROR_IO_PENDING) return false; if (WaitForSingleObject(ev, ms)) { CancelIoEx(h, &o); GetOverlappedResult(h, &o, &n, 1); return false; } return GetOverlappedResult(h, &o, &n, 0); }
    vector<BYTE> make(const Pack& a, int v) { size_t z = p.feature ? c.FeatureReportByteLength : c.OutputReportByteLength; if (a.size() > z || (int)z <= p.xat || (int)z <= p.x1) throw Err{L"El perfil no encaja con este aparato"}; vector<BYTE> b(z); for (size_t i = 0; i < a.size(); i++) b[i] = a[i] == -1 || a[i] == -3 ? v & 255 : a[i] == -2 ? v >> 8 : a[i] <= -4 ? v >> (a[i] == -4 ? 16 : a[i] == -5 ? 8 : 0) & 255 : a[i]; if (p.xat) { BYTE x = 0; for (int i = p.x0; i <= p.x1; i++) x ^= b[i]; b[p.xat] = x; } return b; }
    void send(const Pack& a, int v) { auto b = make(a, v); if (p.feature ? !HidD_SetFeature(h, b.data(), b.size()) : !io(true, b, 400)) throw Err{L"No respondió; puede estar apagado o en uso por otra app"}; at = 0; }
    vector<BYTE> ask(const Fn& f) {                // la misma pregunta sirve para varias funciones: no se repite
        if (at && f.ask == last && GetTickCount64() - at < 400) return got; if (mute && GetTickCount64() - mute < 1500) throw Err{L"No responde. Enciéndelo y vuelve a intentarlo"}; const Pack& r =   // dormido: no se espera una vez por función
            f.reply.empty() ? f.ask : f.reply;
        for (int k = 0; k < 2; k++) {
            if (p.feature) { send(f.ask, 0); Sleep(p.wait); vector<BYTE> b(c.FeatureReportByteLength); b[0] = f.ask[0]; if (HidD_GetFeature(h, b.data(), b.size()) && same(b, r)) return hold(f, b); continue; }
            HidD_FlushQueue(h); send(f.ask, 0); ULONGLONG end = GetTickCount64() + 300; for (ULONGLONG t; (t = GetTickCount64()) < end;) { vector<BYTE> b(c.InputReportByteLength); if (!io(false, b, end - t)) break; if (same(b, r)) return hold(f, b); }
        } mute = GetTickCount64(); throw Err{L"No responde. Enciéndelo y vuelve a intentarlo"};
    }
    static bool same(const vector<BYTE>& b, const Pack& r) { if (b.size() < r.size()) return false; for (size_t i = 0; i < r.size(); i++) if (r[i] != -7 && b[i] != r[i]) return false; return true; }
    const vector<BYTE>& hold(const Fn& f, const vector<BYTE>& b) { last = f.ask; got = b; at = GetTickCount64(); mute = 0; return got; }
    bool charging(const Fn& f) {                   // puede venir en la misma respuesta o tener su propia pregunta
        if (f.chAt < 0 || noCharge > 1) return false; vector<BYTE> b; if (f.chAsk.empty()) b = ask(f); else { Fn g; g.ask = f.chAsk; g.reply = f.chReply; try { b = ask(g); noCharge = 0; } catch (Err&) { noCharge++; mute = 0; return false; } }
        if (f.chAt >= (int)b.size()) return false; return (f.chBits && b[f.chAt] & f.chBits) || std::find(f.chIs.begin(), f.chIs.end(), b[f.chAt]) != f.chIs.end();
    }
    int value(const Fn& f) { auto b = ask(f); if ((int)b.size() <= std::max(f.from, f.to)) throw Err{L"El perfil no encaja con este aparato"}; if (f.off >= 0 && f.off < (int)b.size() && b[f.off] == f.offIs) return -1; int v = (f.from == f.to ? b[f.from] : b[f.from] << 8 | b[f.to]) & f.mask; if (v < f.ok.first || v > f.ok.second) return -1; if (f.conv) v = f.shown.first + (std::max(std::min(v, f.raw.second), f.raw.first) - f.raw.first) * (f.shown.second - f.shown.first) / (f.raw.second - f.raw.first); return v; }
};
static ItemP build(shared_ptr<Wire> w) {
    auto it = std::make_shared<Item>(); auto& p = w->p; it->group = G::Ear; it->name = p.name; it->kind = p.kind; it->shape = p.shape; bool wr = p.tested || p.mine || p.source_, blind = false; if (!wr) it->note = L"Este perfil aún no se ha probado con el aparato real, así que solo lee datos."; else if (p.source_ && !p.tested) it->note = L"Órdenes documentadas para este modelo, que Dubhub aún no ha probado con uno real.";
    for (auto& f : p.fns) {
        bool can = wr && !f.put.empty(), mute = f.ask.empty(); if (!can && mute) continue; blind |= can && mute; bool yes = f.toggle && mute; auto c = it->add(f.name.c_str(), !can ? Kind::Info : yes || f.color ? Kind::Choice : f.toggle ? Kind::Toggle : f.range ? Kind::Range : Kind::Choice);
        c->unit = f.unit; c->min = f.min; c->max = f.toggle ? 1 : f.max; c->step = f.step; c->opts = f.opts; c->names = f.names; c->adv = f.adv; if (yes) c->opts = {0, 1}, c->names = {L"No", L"Sí"}; wstring key = w->id + L"|" + f.name; auto ok = [f](int v) { return f.color ? v >= 0 && v < 360000 : f.range ? v >= f.min && v <= f.max : f.toggle ? v == 0 || v == 1 : std::find(f.opts.begin(), f.opts.end(), v) != f.opts.end(); };   // si el aparato no dice cómo está, se marca lo último elegido, o nada
        c->read = [w, f, mute, key, ok] { if (mute) { int v = recall(key); return Val{ok(v) ? v : f.range ? f.min : -1, L""}; } int v = w->value(f); wstring t = v < 0 ? wstring(f.off >= 0 ? L"Apagado o en reposo" : L"Sin leer") : fmt(L"%d", v) + f.unit; for (size_t i = 0; i < f.opts.size(); i++) if (f.opts[i] == v) t = f.names[i]; if (f.toggle && v >= 0) t = v ? L"Sí" : L"No"; if (f.chAt >= 0 && (v >= 0 || f.chNone) && w->charging(f)) { if (f.chNone) return Val{-1, L"Cargando"}; t += L", cargando"; } return Val{v, t}; };
        if (can) c->write = [w, f, mute, key, ok](int v) { if (!ok(v)) throw Err{L"Valor fuera de lo permitido"}; int q = f.color ? hue(v) : v; if (f.conv && f.shown.first != f.shown.second) q = f.raw.first + ((v - f.shown.first) * (f.raw.second - f.raw.first) + (f.shown.second - f.shown.first) / 2) / (f.shown.second - f.shown.first); for (auto& a : f.put) { if (&a != &f.put[0]) Sleep(w->p.wait); w->send(a, q); } for (auto& k : f.keep) { Sleep(w->p.wait); w->send(k, 0); } if (mute) recall(key, v, true); };
    } if (blind) it->note += wstring(it->note.empty() ? L"" : L" ") + L"No dice cómo está ahora: se marca lo último que elegiste aquí."; if (!p.note.empty()) it->note += wstring(it->note.empty() ? L"" : L" ") + p.note; return it;
}
static bool speaks(const wstring& path, const HIDP_CAPS& c, const Profile_& p) {   // «canal = propio»: el del fabricante que admite esas órdenes
    if (c.UsagePage < 0xFF00) return false; const Pack* a = nullptr; for (auto& f : p.fns) if (!a) a = !f.ask.empty() ? &f.ask : &f.put[0]; HANDLE h = CreateFileW(path.c_str(), 0, 3, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) return false; PHIDP_PREPARSED_DATA pp; bool ok = false;
    if (HidD_GetPreparsedData(h, &pp)) { auto kind = p.feature ? HidP_Feature : HidP_Output; USHORT n = p.feature ? c.NumberFeatureValueCaps : c.NumberOutputValueCaps, m = p.feature ? c.NumberFeatureButtonCaps : c.NumberOutputButtonCaps; vector<HIDP_VALUE_CAPS> v(n + 1); vector<HIDP_BUTTON_CAPS> b(m + 1); if (n && HidP_GetValueCaps(kind, v.data(), &n, pp) == HIDP_STATUS_SUCCESS) for (int i = 0; i < n; i++) ok |= v[i].ReportID == (*a)[0]; if (m && HidP_GetButtonCaps(kind, b.data(), &m, pp) == HIDP_STATUS_SUCCESS) for (int i = 0; i < m; i++) ok |= b[i].ReportID == (*a)[0]; HidD_FreePreparsedData(pp); }
    CloseHandle(h); return ok && (p.feature ? c.FeatureReportByteLength : c.OutputReportByteLength) >= a->size();
}
static wstring fileOf(const wstring& id) { wstring n = id; for (auto& c : n) if (c == L':') c = L'-'; return n + L".txt"; }
static bool caps(const wstring& path, HIDP_CAPS& c, HANDLE& h, bool open) { h = CreateFileW(path.c_str(), open ? GENERIC_READ | GENERIC_WRITE : 0, 3, 0, OPEN_EXISTING, open ? FILE_FLAG_OVERLAPPED : 0, 0); if (h == INVALID_HANDLE_VALUE) return false; PHIDP_PREPARSED_DATA pp; bool ok = HidD_GetPreparsedData(h, &pp); if (ok) { ok = HidP_GetCaps(pp, &c) == HIDP_STATUS_SUCCESS; HidD_FreePreparsedData(pp); } if (!ok || !open) CloseHandle(h); return ok; }

void profiles(const vector<wstring>& paths, vector<ItemP>& r) {
    vector<wstring> ids; for (auto& p : paths) { auto i = usbId(p); if (!i.empty() && std::find(ids.begin(), ids.end(), i) == ids.end()) ids.push_back(i); } wstring d = dir();
#ifdef PRUEBA
    const wchar_t* fake = _wgetenv(L"PERFIL"); if (fake) { ids.push_back(fake); if (auto m = model(L"rt", L"", fake)) { auto b = std::make_shared<Item>(); b->group = m->kind == L'r' ? G::Mouse : G::Keyboard; b->name = m->name; b->usb = fake; r.push_back(b); } }   // para las capturas
#endif
    for (auto& id : ids) for (bool mine : {true, false}) {   // el tuyo gana al de la comunidad
        wstring t; try {
            if (!slurp((mine ? dataDir() + L"mis-dispositivos\\" : d + L"dispositivos\\") + fileOf(id), t)) continue; if (trim(t).find(L"igual") == 0) { auto w = cut(cut(t, L'\n')[0], L'='); if (w.size() != 2 || w[1].size() != 9 || !slurp((mine ? dataDir() + L"mis-dispositivos\\" : d + L"dispositivos\\") + w[1] + L".txt", t)) throw Err{L"«igual» apunta a un archivo que no existe"}; }
            Profile_ p = parse(t); p.mine = mine; ItemP base; for (auto& i : r) if (i->usb == id || i->hid == id) base = i; HIDP_CAPS c = {}; HANDLE h; shared_ptr<Wire> w;
            for (auto& q : paths) if (usbId(q) == id && (p.port < 0 || q.find(fmt(L"mi_%02x", p.port)) != wstring::npos) && caps(q, c, h, false) && (p.own ? speaks(q, c, p) : c.UsagePage == p.page && c.Usage == p.usage) && caps(q, c, h, true)) { w = std::make_shared<Wire>(h, c, p); w->id = id; break; }
#ifdef PRUEBA
            if (fake && id == fake) { c.OutputReportByteLength = c.InputReportByteLength = c.FeatureReportByteLength = 65; w = std::make_shared<Wire>(INVALID_HANDLE_VALUE, c, p); w->id = id; }
#endif
            if (!w) break; auto it = build(w); it->hid = id;
            if (base && (base->group == G::Mouse || base->group == G::Keyboard) && (p.kind == L'r' || p.kind == L't')) {   // un ratón o un teclado: sus funciones van en su propia ficha
                base->group = p.kind == L'r' ? G::Mouse : G::Keyboard; base->ctls.erase(std::remove_if(base->ctls.begin(), base->ctls.end(), [&](const CtlP& y) { return it->get(y->name.c_str()); }), base->ctls.end()); base->ctls.insert(base->ctls.begin(), it->ctls.begin(), it->ctls.end()); base->note = it->note; break; }
            if (base) { it->name = base->name; it->usb = base->usb; for (auto& x : it->ctls) base->ctls.erase(std::remove_if(base->ctls.begin(), base->ctls.end(), [&](const CtlP& y) { return y->name == x->name; }), base->ctls.end()); } r.push_back(it); break;
        } catch (Err& e) { auto it = std::make_shared<Item>(); it->group = G::Warn; it->name = L"Perfiles"; it->info(L"Perfil " + fileOf(id), L"No se cargó. " + e.msg + L"; por revisar"); r.push_back(it); break; }
    }
}
int checkProfiles(const wchar_t* out) {            // revisa todos los archivos sin tocar ningún aparato. Lo usan los pull requests
    FILE* f = _wfopen(out, L"wb"); if (!f) return 2; int bad = 0, n = 0; auto put = [&](const wstring& s) { char b[2048]; int k = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, b, sizeof b, 0, 0); if (k > 1) fwrite(b, 1, k - 1, f); };
    for (wstring s : {dir() + L"dispositivos\\", dataDir() + L"mis-dispositivos\\"}) { WIN32_FIND_DATAW q; HANDLE h = FindFirstFileW((s + L"*.txt").c_str(), &q); if (h == INVALID_HANDLE_VALUE) continue; do {
        wstring k = q.cFileName, t; if (k == L"LEEME.txt") continue; n++; try { if (k.size() != 13 || k[4] != L'-') throw Err{L"el nombre debe ser marca-modelo en hexadecimal, como 1038-2232.txt"}; num(k.substr(0, 4), 16, 0, 0xFFFF); num(k.substr(5, 4), 16, 0, 0xFFFF); for (wchar_t c : k) if (iswupper(c)) throw Err{L"el nombre va en minúsculas"}; if (!slurp(s + k, t)) throw Err{L"no se puede leer"};
            if (trim(t).find(L"igual") == 0) { auto w = cut(cut(t, L'\n')[0], L'='); wstring u; if (w.size() != 2 || w[1].size() != 9 || !slurp(s + w[1] + L".txt", u) || trim(u).find(L"igual") == 0) throw Err{L"«igual» apunta a un archivo que no existe"}; put(L"bien  " + k + L" = " + w[1] + L"\n"); continue; }
            auto p = parse(t); put(L"bien  " + k + L" " + p.name + fmt(L", %d funciones", (int)p.fns.size()) + (p.tested ? L", probado\n" : p.source_ ? L", documentado\n" : L", sin probar\n")); } catch (Err& e) { bad++; put(L"FALLO " + k + L": " + e.msg + L"\n"); } } while (FindNextFileW(h, &q)); FindClose(h); }
    put(fmt(L"%d perfiles, %d con fallos\n", n, bad)); fclose(f); return bad ? 1 : 0;
}
#ifdef PRUEBA
void checkWire(std::function<void(const char*, bool)> t) {   // los bytes que saldrían, sin aparato
    HIDP_CAPS c = {}; c.OutputReportByteLength = 65; auto p = parse(L"nombre = x\ntipo = raton\ncanal = propio\nfuente = x\nprobado = fuente\n[A]\nescribir = 00 05 {r} {g} {b} 64\nescribir = 00 06 {r} {g} {b}\ncolor = si\n[B]\nleer = 00 d2\nresponde = 0b .. bb\nvalor = 2\nmascara = 7f\napagado = 4 1\nvalido = 1-21\nconvierte = 1-21 0-100\n"); Wire w(INVALID_HANDLE_VALUE, c, p); auto b = w.make(p.fns[0].put[0], hue(120100));
    { auto q = parse(L"nombre = x\ntipo = auriculares\ncanal = propio\nfuente = x\nprobado = fuente\n[Batería]\nleer = 00 b0\nvalor = 3\nvalido = 0-100\nunidad = %\ncargando = 4 1 &80\n"); auto z = std::make_shared<Wire>(INVALID_HANDLE_VALUE, c, q); auto it = build(z); auto say = [&](BYTE v, BYTE s) { z->last = q.fns[0].ask; z->got.assign(65, 0); z->got[3] = v; z->got[4] = s; z->at = GetTickCount64(); return it->get(L"Batería")->read().text; };
      t("perfil: cargando", say(60, 1) == L"60 %, cargando" && say(60, 0x82) == L"60 %, cargando" && say(60, 2) == L"60 %"); z->p.fns[0].chNone = true; Fn n = q.fns[0]; n.chNone = true; q.fns[0] = n; auto i2 = build(std::make_shared<Wire>(INVALID_HANDLE_VALUE, c, q)); t("perfil: sin nivel al cargar", i2->get(L"Batería") != nullptr); }
    t("perfil con color", p.fns[0].put.size() == 2 && b.size() == 65 && b[1] == 5 && !b[2] && b[3] == 255 && !b[4] && b[5] == 0x64); auto& f = p.fns[1]; w.last = f.ask; w.got.assign(65, 0); w.got[2] = 0x80 | 11; w.at = GetTickCount64(); t("perfil con mascara y escala", w.value(f) == 50); w.got[4] = 1; t("perfil: aparato apagado", w.value(f) == -1); t("perfil: respuesta con hueco", Wire::same({0x0b, 9, 0xbb}, f.reply) && !Wire::same({0x0b, 9, 0xbc}, f.reply));
    bool bad = false; try { parse(L"nombre = x\ntipo = raton\ncanal = propio\nfuente = x\n[A]\nescribir = 00 05 {v}\ncolor = si\n"); } catch (Err&) { bad = true; } t("perfil: color mal escrito", bad);
}
#endif
void newProfile(bool open) {                              // carpeta propia con una guía y los canales de lo que tienes conectado
    wstring d = dataDir() + L"mis-dispositivos\\"; CreateDirectoryW(d.c_str(), 0); wstring s = L"# Tus dispositivos\n# 1. Copia el ejemplo a un archivo nuevo de esta carpeta, con el nombre que ves abajo para tu aparato.\n# 2. Cambia las órdenes por las de tu aparato. Úsalas solo si vienen de una fuente fiable: aquí SÍ se escriben en él.\n# 3. En Dubhub: Ajustes, General, Buscar aparatos.\n# Formato completo: docs/DISPOSITIVOS.md en el proyecto.\n\n# --- Lo que tienes conectado ---\n";
    vector<wstring> seen; for (auto& p : hidPaths()) { HIDP_CAPS c = {}; HANDLE h; wstring id = usbId(p); if (id.empty() || !caps(p, c, h, false) || c.UsagePage < 0x100 || c.UsagePage == 0xF1D0) continue; wstring l = fmt(L"#   archivo %ls   canal = %04x:%04x   envía %d, recibe %d, feature %d   ", fileOf(id).c_str(), c.UsagePage, c.Usage, c.OutputReportByteLength, c.InputReportByteLength, c.FeatureReportByteLength) + hidName(p) + L"\n"; if (std::find(seen.begin(), seen.end(), l) == seen.end()) { seen.push_back(l); s += l; } }
    s += L"\n# --- Ejemplo ---\nnombre = Mis audífonos\ntipo = auriculares\ncanal = ff00:0001\nfuente = https://\n\n[Batería]\nleer = 00 b0\nvalor = 4\nvalido = 0-100\nunidad = %\n"; int k = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), s.size(), 0, 0, 0, 0); std::string b(k, 0); WideCharToMultiByte(CP_UTF8, 0, s.c_str(), s.size(), &b[0], k, 0, 0);
    if (FILE* f = _wfopen((d + L"LEEME.txt").c_str(), L"wb")) { fwrite(b.data(), 1, b.size(), f); fclose(f); } wstring q = d; if (open) ui([q] { ShellExecuteW(0, L"open", q.c_str(), 0, 0, SW_SHOWNORMAL); });
}

// ---------- Informe voluntario ----------
// Dubhub no envía nada: escribe un texto con los modelos y sus canales, y la persona decide si lo comparte.
// Nunca lleva números de serie, rutas de Windows, ni el valor de los ajustes
static wstring reg(const wchar_t* k, const wchar_t* n) { wchar_t v[256] = L""; DWORD z = sizeof v; RegGetValueW(HKEY_LOCAL_MACHINE, k, n, RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY, 0, v, &z); return v; }
wstring withoutNames(wstring s, const vector<wstring>& names) {   // «Audífonos de Ana» o «Ana's Buds»: Windows deja poner nombres de personas a los equipos Bluetooth
    for (auto& n : names) { if (n.size() < 3) continue; for (size_t i = 0; i + n.size() <= s.size(); i++) if (CompareStringOrdinal(s.c_str() + i, n.size(), n.c_str(), n.size(), TRUE) == CSTR_EQUAL) { s.replace(i, n.size(), L"[nombre]"); i += 7; } }
    for (auto m : {L"'s ", L"’s "}) { size_t e = s.find(m); if (e == wstring::npos || !e) continue; size_t b = s.rfind(L'(', e); b = b == wstring::npos ? 0 : b + 1; if (s.substr(b, e - b) != L"[nombre]") s.replace(b, e - b, L"[nombre]"); }
    for (auto& c : s) if (c < L' ' || c == L'|' || c == L'`') c = L' '; return trim(noSerial(s, L"[código]"));
}
static vector<wstring> people() {
    vector<wstring> r; wchar_t b[256]; DWORD z = 256; if (GetEnvironmentVariableW(L"USERNAME", b, 256)) r.push_back(b); if (GetComputerNameW(b, &z)) r.push_back(b); if (GetEnvironmentVariableW(L"USERPROFILE", b, 256)) { wstring p = b; r.push_back(p.substr(p.rfind(L'\\') + 1)); }
    typedef BOOLEAN(WINAPI * F)(int, LPWSTR, PULONG); if (HMODULE m = LoadLibraryExW(L"secur32.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32)) { ULONG n = 256; if (auto f = (F)(void*)GetProcAddress(m, "GetUserNameExW")) if (f(3, b, &n)) { r.push_back(b); for (auto& w : cut(b, L' ')) r.push_back(w); } FreeLibrary(m); }   // 3: el nombre que se muestra
    return r;
}
static const wchar_t* NT = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion"; wstring versions() { return L"Dubhub " APPVER L", Windows " + reg(NT, L"DisplayVersion") + L" (" + reg(NT, L"CurrentBuild") + L")"; }
wstring report(const vector<ItemP>& items) {
    auto who = people(); wstring s = L"INFORME DE EQUIPO PARA DUBHUB\nRevísalo antes de compartirlo. Si un nombre dice de quién es el equipo, bórralo.\n\nDubhub " APPVER L"\nWindows " + reg(NT, L"DisplayVersion") + L", compilación " + reg(NT, L"CurrentBuild") + L"\n\n== Conectado por USB o Bluetooth ==\n";
    struct D { wstring id, name, lines; bool bt; }; vector<D> l;
    for (auto& p : hidPaths()) {
        wstring id = usbId(p); HIDP_CAPS c = {}; HANDLE h; if (id.empty() || !caps(p, c, h, false)) continue; D* d = nullptr; for (auto& x : l) if (x.id == id) d = &x; if (!d) { l.push_back({id, L"", L"", has(p, L"{00001812-") || has(p, L"{00001124-")}); d = &l.back(); }
        if (d->name.empty()) d->name = withoutNames(hidName(p), who); wstring q = fmt(L"   canal %04x:%04x  envía %d  recibe %d  feature %d\n", c.UsagePage, c.Usage, c.OutputReportByteLength, c.InputReportByteLength, c.FeatureReportByteLength); if (d->lines.find(q) == wstring::npos) d->lines += q;
    }
    for (auto& d : l) { auto m = model(L"rtapmc", d.name, d.id); wstring t; bool own = slurp(dir() + L"dispositivos\\" + fileOf(d.id), t); s += d.id + L"  " + (d.name.empty() ? L"(sin nombre)" : d.name) + (d.bt ? L"  Bluetooth" : L"") + (m ? L"  [en el catálogo]" : L"") + (own ? L"  [con perfil]" : L"") + L"\n" + d.lines; } if (l.empty()) s += L"nada\n";
    s += L"\n== Lo que Dubhub ya puede ajustar ==\n"; for (auto& i : items) {
        const wchar_t* g = i->group == G::Mic ? L"Micrófono" : i->group == G::Out ? L"Sonido" : i->group == G::Cam ? L"Cámara" : i->group == G::Screen ? L"Pantalla" : i->group == G::Mouse ? L"Ratón" : i->group == G::Keyboard ? L"Teclado" : i->group == G::Ear ? i->kind == L'm' ? L"Luces del micrófono" : L"Audífonos" : nullptr; if (!g) continue;
        s += wstring(g) + L": " + withoutNames(i->name, who) + (i->usb.empty() && i->hid.empty() ? L"" : L"  " + (i->usb.empty() ? i->hid : i->usb)) + L"\n"; wstring f; for (auto& c : i->ctls) if (c->write) f += (f.empty() ? L"" : L", ") + c->name + (c->kind == Kind::Range ? fmt(L" %d-%d", c->min, c->max) : c->kind == Kind::Choice ? fmt(L" (%d opciones)", (int)c->opts.size()) : L"") + (c->err.empty() ? L"" : L" [falla: " + c->err + L"]"); s += L"   " + (f.empty() ? wstring(L"nada todavía") : f) + L"\n";
        if (i->group == G::Screen) { auto c = screenCaps(i->name); if (!c.empty()) s += L"   DDC/CI: " + wstring(c.begin(), c.end()) + L"\n"; }
    } if (auto z = cam.story(); !z.empty()) s += L"\n== Vista en vivo ==" + z + L"\n"; if (auto z = airpodsStory(); !z.empty()) s += L"\n== AirPods ==" + z + L"\n"; s += L"\n== Modelos ==\n"; for (auto& x : cut(modelsText(items), L'\n')) if (!x.empty()) s += withoutNames(x, who) + L"\n"; return s;   // al final: el servidor lee los apartados por su orden
}
bool saveText(const wstring& path, const wstring& s) { int k = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), s.size(), 0, 0, 0, 0); std::string b(k, 0); WideCharToMultiByte(CP_UTF8, 0, s.c_str(), s.size(), &b[0], k, 0, 0); FILE* f = _wfopen(path.c_str(), L"wb"); if (!f) return false; fwrite("\xEF\xBB\xBF", 1, 3, f); fwrite(b.data(), 1, b.size(), f); fclose(f); return true; }
wstring reportPath() { return dataDir() + L"informe-de-equipo.txt"; }
