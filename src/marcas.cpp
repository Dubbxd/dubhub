// SPDX-License-Identifier: GPL-3.0-only
// Funciones propias de cada marca que no caben en un perfil de texto: Astro A30, teclados Akko con receptor, ratones Razer y luces de placas ASUS.
// Órdenes documentadas por: Dougsty/astro-a30-port (Astro), dniminenn/sharkfin, GPL-3.0 (Akko), OpenRazer, GPL-2.0-or-later (Razer), y OpenRGB, GPL-2.0-or-later (ASUS).
// Lista cerrada: nunca se envían las de firmware, borrado, número de serie ni restablecer de fábrica.
#include "core.h"
#include <hidsdi.h>
using std::make_shared; using std::max; using std::min;
typedef vector<BYTE> B; std::atomic<int> brandMem[9] = {{-1}, {-1}, {-1}, {-1}, {-1}, {-1}, {-1}, {345100}, {-1}};   // Astro: avisos, escucharte, ruido, mezcla, apagado, sonido. ASUS: efecto, color. Akko: color
namespace {
struct Hid {                                       // un canal abierto, con espera limitada
    HANDLE h, ev = CreateEventW(0, 1, 0, 0); HIDP_CAPS c = {}; explicit Hid(HANDLE x) : h(x) {} ~Hid() { CloseHandle(h); CloseHandle(ev); } Hid(const Hid&) = delete;
    bool io(bool wr, B& b, DWORD ms) { OVERLAPPED o = {}; o.hEvent = ev; DWORD n = 0; ResetEvent(ev); BOOL ok = wr ? WriteFile(h, b.data(), b.size(), 0, &o) : ReadFile(h, b.data(), b.size(), 0, &o); if (!ok && GetLastError() != ERROR_IO_PENDING) return false; if (WaitForSingleObject(ev, ms)) { CancelIoEx(h, &o); return GetOverlappedResult(h, &o, &n, 1); } return GetOverlappedResult(h, &o, &n, 0); }
};
shared_ptr<Hid> open(const vector<wstring>& ps, const wchar_t* id, USHORT page, USHORT usage, DWORD mode = GENERIC_READ | GENERIC_WRITE) {
#ifdef PRUEBA
    if (_wgetenv(L"OTROS") && wcsncmp(id, L"0b05", 4)) { auto k = make_shared<Hid>(INVALID_HANDLE_VALUE); k->c.InputReportByteLength = k->c.OutputReportByteLength = 271; k->c.FeatureReportByteLength = 65; return k; }   // aparatos de mentira para las capturas
#endif
    for (auto& p : ps) if (usbId(p) == id) { HANDLE h = CreateFileW(p.c_str(), mode, 3, 0, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, 0); if (h == INVALID_HANDLE_VALUE) continue; auto k = make_shared<Hid>(h); PHIDP_PREPARSED_DATA pp; if (HidD_GetPreparsedData(h, &pp)) { HidP_GetCaps(pp, &k->c); HidD_FreePreparsedData(pp); } if (k->c.UsagePage == page && k->c.Usage == usage) return k; }
    return nullptr;
}
CtlP pick(const ItemP& it, const wchar_t* n, vector<std::pair<int, const wchar_t*>> o, bool adv = false) { auto c = it->add(n, Kind::Choice); c->adv = adv; c->val = -1; for (auto& x : o) c->opts.push_back(x.first), c->names.push_back(x.second); return c; }
int rgb(int v) { int h = v / 1000, s = v % 1000; float x = h / 60.f, f = x - (int)x; int p = s ? 0 : 255, q = s ? 255 * (1 - f) : 255, t = s ? 255 * f : 255; int M[6][3] = {{255, t, p}, {q, 255, p}, {p, 255, t}, {p, q, 255}, {t, p, 255}, {255, p, q}}; auto m = M[(int)x % 6]; return m[0] << 16 | m[1] << 8 | m[2]; }   // «Color de las luces» viaja como tono × 1000 + saturación

// ---------- Astro A30 por su receptor ----------
// El receptor entrega las órdenes, pero los audífonos no contestan preguntas: solo avisan cuando algo cambia.
B a30Out(BYTE feat, BYTE fn, B args, size_t size) { B r(max<size_t>(size, 47)); r[0] = 0xF2; r[2] = 1; const BYTE head[] = {0x1E, 0x0C, 0x82, 0x40, 0, 0, 0xF2, 0, (BYTE)(3 + args.size())}; std::copy(head, head + 9, r.begin() + 3); r[16] = feat; r[17] = fn << 4 | 1; std::copy(args.begin(), args.end(), r.begin() + 18); return r; }
struct A30 {
    enum { BATTERY = 2, TONES = 6, SIDE = 8, GATE = 9, MIX = 10, SLEEP = 12, EQ = 14 };   // lugar de cada función en la lista del aparato
    shared_ptr<Hid> d; int bat = -1, charge = 0; std::atomic<int>&tones = brandMem[0], &side = brandMem[1], &gate = brandMem[2], &mix = brandMem[3], &sleep = brandMem[4], &eq = brandMem[5];
    void take(const B& r) {
        if (r.size() < 18 || r[0] != 0xF2 || r[3] != 0x0C || r[4] != 0x1E || r[11] < 4 || 15u + r[11] > r.size() || r[15] || r[16] == 0xFF || r[17] & 15) return; const BYTE* a = &r[18]; int n = r[11] - 3;
        switch (r[16]) { case BATTERY: if (n >= 3 && a[0] <= 100) bat = a[0], charge = a[2]; break; case TONES: tones = a[0]; break; case MIX: if (a[0] <= 20) mix = a[0]; break; case SLEEP: sleep = a[0]; break; case EQ: if (n >= 6) { eq = a[0]; if (eq == 4) for (int i = 1; i < 6; i++) if (a[i]) eq = -1; } break;
            case SIDE: case GATE: for (int i = 1; i + 1 < n; i += 2) if (a[i] == 1) (r[16] == SIDE ? side : gate) = a[i + 1]; }
    }
    void drain() { for (int k = 0; k < 64; k++) { B r(d->c.InputReportByteLength); if (!d->io(false, r, 2)) return; take(r); } }
    void put(BYTE f, B a) { auto r = a30Out(f, 1, a, d->c.OutputReportByteLength); if (!d->io(true, r, 400)) throw Err{L"El receptor de los A30 no aceptó el cambio"}; brandNote(); }
};
void a30(const vector<wstring>& ps, vector<ItemP>& r) {
    for (auto id : {L"9886:0050", L"9886:004f"}) {
        auto d = open(ps, id, 0xFF03, 1); if (!d || d->c.InputReportByteLength < 47 || d->c.OutputReportByteLength < 47) continue; auto k = make_shared<A30>(); k->d = d; HidD_SetNumInputBuffers(d->h, 64); auto it = make_shared<Item>(); it->group = G::Ear; it->kind = L'a'; it->name = L"ASTRO A30"; it->usb = it->hid = id;
        it->note = L"Los A30 no dicen cómo están ahora. Lo que elijas aquí quedará marcado, y la batería aparece cuando ellos la envían.";
        it->info(L"Batería", L"")->read = [k] { k->drain(); return k->bat < 0 ? Val{-1, L"Sin leer"} : Val{k->bat, fmt(L"%d %%%ls", k->bat, k->charge == 1 || k->charge == 2 ? L", cargando" : k->charge == 3 ? L", completa" : L"")}; };
        auto c = pick(it, L"Sonido", {{4, L"Plano"}, {0x80, L"Envolvente"}, {0x81, L"Pasos"}, {0x82, L"Estudio"}, {0x83, L"Juegos"}, {0x84, L"Pro"}}); c->read = [k] { return Val{k->eq, L""}; };
        c->write = [k](int v) { if (v != 0x80 && v != 0x81) { k->put(A30::EQ, {0x80, 0, 0, 0, 0, 0}); Sleep(100); } k->put(A30::EQ, {(BYTE)v, 0, 0, 0, 0, 0}); k->eq = v; };   // la app oficial también pasa por «Envolvente»
        c = pick(it, L"Juego o chat", {{20, L"Solo juego"}, {15, L"Más juego"}, {10, L"Iguales"}, {5, L"Más chat"}, {0, L"Solo chat"}}); c->read = [k] { return Val{k->mix, L""}; }; c->write = [k](int v) { k->put(A30::MIX, {(BYTE)v}); k->mix = v; };
        c = pick(it, L"Escucharte a ti", {{0, L"No"}, {25, L"25 %"}, {50, L"50 %"}, {75, L"75 %"}, {100, L"100 %"}}); c->read = [k] { return Val{k->side, L""}; }; c->write = [k](int v) { for (BYTE m : {0, 1}) k->put(A30::SIDE, {m, (BYTE)v}); k->side = v; };   // micrófono interno y de brazo
        c = pick(it, L"Quitar ruido del micrófono", {{0, L"No"}, {1, L"Noche"}, {2, L"Casa"}, {3, L"Torneo"}}); c->read = [k] { return Val{k->gate, L""}; }; c->write = [k](int v) { for (BYTE m : {0, 1}) k->put(A30::GATE, {m, (BYTE)v}); k->gate = v; };
        c = pick(it, L"Apagarse solos", {{0, L"Nunca"}, {15, L"15 min"}, {30, L"30 min"}, {60, L"1 hora"}}, true); c->read = [k] { return Val{k->sleep, L""}; }; c->write = [k](int v) { k->put(A30::SLEEP, {(BYTE)v, (BYTE)v}); k->sleep = v; };
        c = pick(it, L"Avisos", {{1, L"Todos"}, {2, L"Mínimos"}, {0, L"Ninguno"}}, true); c->read = [k] { return Val{k->tones, L""}; }; c->write = [k](int v) { k->put(A30::TONES, {(BYTE)v}); k->tones = v; };
        r.push_back(it); return;
    }
}

// ---------- Teclados Akko y parecidos con receptor de 2,4 GHz ----------
B akkoPack(B a, bool light) { B p(65); std::copy(a.begin(), a.end(), p.begin() + 1); int n = light ? 8 : 7, s = 0; for (int i = 1; i <= n; i++) s += p[i]; p[n + 1] = 0xFF - (s & 0xFF); return p; }
bool akkoSwap(int id) {                            // modelos donde 7 es arcoíris y 8 color fijo; en los demás es al revés
    static const short T[] = {69, 338, 413, 455, 457, 458, 459, 575, 594, 606, 620, 652, 668, 678, 679, 695, 771, 848, 859, 870, 885, 969, 983, 1023, 1042, 1148, 1200, 1215, 1264, 1280, 1304, 1308, 1367, 1374, 1395, 1419, 1436, 1452, 1495, 1528, 1588, 1594, 1604, 1637, 1674, 1714, 1868, 1923, 1933, 1991, 2247, 2268, 2288, 2299, 2304, 2305, 2306, 2307, 2352, 2381, 2387, 2453, 2464, 2536, 2567, 2581, 2585, 2600, 2601, 2619, 2648, 2655, 2679, 2683, 2704, 2721, 2735, 2739, 2743, 2753, 2763, 2782, 2785, 2786, 2796, 2807, 2811, 2819, 2829, 2832, 2835, 2836, 2839, 2845, 2871, 2872, 2874, 2881, 2885, 2903, 2924, 2938, 2942, 2949, 2950, 2964, 3008, 3013, 3031, 3034, 3039, 3052, 3091, 3095, 3099, 3103, 3105, 3113, 3114, 3115, 3127, 3129, 3130, 3131, 3142, 3145, 3147, 3160, 3161, 3162, 3163, 3187, 3200, 3245, 3263, 3265, 3269, 3270, 3273, 3275, 3285, 3296, 3299, 3300, 3321, 3322, 3330, 3341, 3357, 3359, 3364, 3368, 3369, 3376, 3378, 3379, 3397, 3401, 3402, 3405, 3421, 3424, 3429, 3444, 3448, 3452, 3460, 3463, 3543, 3573, 3579, 3582, 3589, 3608, 3640, 3643, 3656, 3658, 3663, 3674, 3694, 3722, 3739, 3773, 3779, 3782, 3785, 3791, 3800, 3813, 3815, 3818, 3820, 3827, 3842, 3869, 3900, 3906, 3912, 3913, 3938, 3946, 3951, 3954, 3955, 3956, 3959, 3964, 3981, 3993, 4010, 4017, 4030, 4031, 4044, 4045, 4049, 4060, 4088, 4117, 4134, 4135, 4158, 4176, 4177, 4180, 4208, 4211, 4212, 4252, 4287, 4294, 4299, 4304, 4311, 4341, 4372, 4374, 4379, 4397};
    return std::binary_search(std::begin(T), std::end(T), (short)id);
}
struct Rest {                                      // si un aparato inalámbrico duerme, no se le insiste en cada ajuste: se repite el mismo aviso unos segundos
    ULONGLONG until = 0; wstring why; template <class F> auto run(F f) { if (GetTickCount64() < until) throw Err{why}; try { return f(); } catch (Err& e) { why = e.msg; until = GetTickCount64() + 2500; throw; } }
};
wstring akkoLast;                                  // lo último que dijo el receptor, para el informe
struct Akko {
    Rest rest; shared_ptr<Hid> d; int id = 0; BYTE led[7] = {}; bool known = false;   // led: modo, velocidad, brillo, opciones, rojo, verde, azul
    B set(const B& p) { B q = p; if (!HidD_SetFeature(d->h, q.data(), q.size())) throw Err{L"El receptor del teclado no responde"}; return q; }
    B get() { B r(65); if (!HidD_GetFeature(d->h, r.data(), r.size())) throw Err{L"El receptor del teclado no responde"}; r.erase(r.begin()); return r; }
    B status() { set(akkoPack({0xF7}, false)); Sleep(10); B s = get(); akkoLast.clear(); for (int i = 0; i < 9; i++) akkoLast += fmt(L"%02x ", s[i]); return s; }
    bool wait(int i) { for (int k = 0; k < 6; k++) { if (status()[i] == 1) return true; Sleep(90); } return false; }
    B relay(const B& p, bool reply) {              // el receptor pasa la orden al teclado y guarda su respuesta
        if (!wait(5) || status()[3]) throw Err{L"El teclado no responde. Pulsa una tecla y vuelve a intentarlo"}; set(akkoPack({0xF6, 10}, false)); Sleep(20); set(p); Sleep(80); if (!reply) return {}; int seen = -1;
        for (int k = 0; k < 6; k++) { if (!wait(0)) break; set(akkoPack({0xFC}, false)); Sleep(10); B r = get(); if (r[0] == p[1]) return r; seen = r[0]; Sleep(90); }   // al principio puede entregar la respuesta de antes
        throw Err{seen < 0 ? wstring(L"El teclado no respondió") : fmt(L"El teclado respondió otra cosa (%02x)", seen)};
    }
    void learn() { if (!known) rest.run([this] { find(); return 0; }); }
    void find() { B a = relay(akkoPack({0x8F}, false), true); id = a[1] | a[2] << 8; B l = relay(akkoPack({0x87}, false), true); std::copy(l.begin() + 1, l.begin() + 8, led); known = id && led[0] <= 31; if (!known) throw Err{L"No conozco este teclado"}; }
    bool rainbow() { return (led[3] & 15) == (akkoSwap(id) ? 7 : 8); }
    void light(std::function<void(BYTE*)> f) {     // se parte de lo que el teclado dice, y se comprueba después
        learn(); BYTE n[7]; std::copy(led, led + 7, n); f(n); B a = {0x07}; a.insert(a.end(), n, n + 7); relay(akkoPack(a, true), false); B l = relay(akkoPack({0x87}, false), true); std::copy(l.begin() + 1, l.begin() + 8, led); if (led[0] != n[0] || led[2] != n[2]) throw Err{L"El teclado no aceptó el cambio"};
    }
};
void akko(const vector<wstring>& ps, vector<ItemP>& r) {
    ItemP it;
#ifdef PRUEBA
    if (_wgetenv(L"OTROS")) { it = make_shared<Item>(); it->group = G::Keyboard; it->name = L"Akko"; it->id = it->usb = L"3151:4011"; it->info(L"Conexión", L"Inalámbrico 2,4 GHz"); r.push_back(it); }
#endif
    for (auto& i : r) if (i->group == G::Keyboard && i->usb == L"3151:4011") it = i; if (!it) return; auto d = open(ps, L"3151:4011", 0xFFFF, 2); if (!d || d->c.FeatureReportByteLength != 65) return; auto k = make_shared<Akko>(); k->d = d;
#ifdef PRUEBA
    if (_wgetenv(L"OTROS")) k->known = true, k->id = 946, k->led[0] = 1, k->led[1] = 3, k->led[2] = 4, k->led[3] = 7;
#endif

    it->info(L"Modelo", L"")->read = [k] { k->learn(); wstring n = boardModel(k->id); return Val{k->id, n.empty() ? fmt(L"Sin nombre, número %d", k->id) : n + fmt(L" (%d)", k->id)}; };
    it->info(L"Batería", L"")->read = [k] { auto s = k->status(); return s[3] || s[1] > 100 || !s[1] ? Val{-1, L"Apagado o en reposo"} : Val{s[1], fmt(L"%d %%", s[1])}; };
    auto c = pick(it, L"Efecto de las luces", {{1, L"Fija"}, {2, L"Respirar"}, {3, L"Espectro"}, {4, L"Ola"}, {5, L"Ondas"}, {6, L"Estrellas"}, {7, L"Flujo"}, {8, L"Al pulsar"}, {17, L"Nieve"}, {18, L"Meteoros"}});
    c->read = [k] { k->learn(); return Val{k->led[0], L""}; }; c->write = [k](int v) { k->light([v](BYTE* n) { n[0] = v; n[3] &= 15; }); };
    c = it->add(L"Brillo de las luces", Kind::Range); c->max = 4; c->read = [k] { k->learn(); return Val{min<int>(4, k->led[2]), L""}; }; c->write = [k](int v) { k->light([v](BYTE* n) { n[2] = v; }); };
    c = it->add(L"Velocidad de las luces", Kind::Range); c->min = 1; c->max = 4; c->read = [k] { k->learn(); return Val{max(1, min(4, 5 - k->led[1])), L""}; }; c->write = [k](int v) { k->light([v](BYTE* n) { n[1] = 5 - v; }); };   // el teclado cuenta al revés
    c = it->add(L"Arcoíris", Kind::Toggle); c->read = [k] { k->learn(); return Val{k->rainbow(), L""}; }; c->write = [k](int v) { k->light([v, k](BYTE* n) { n[3] = (n[3] & 0xF0) | (akkoSwap(k->id) == !!v ? 7 : 8); }); };
    c = it->add(L"Color de las luces", Kind::Choice); c->val = -1; c->read = [] { return Val{brandMem[8], L""}; };
    c->write = [k](int v) { int q = rgb(v); if (q == 0xFFFFFF) q = 0xFAFAFA; k->light([q, k](BYTE* n) { n[3] = (n[3] & 0xF0) | (akkoSwap(k->id) ? 8 : 7); n[4] = q >> 16; n[5] = q >> 8; n[6] = q; }); brandMem[8] = v; brandNote(); };
}

// ---------- Ratones Razer ----------
B razerPack(BYTE cls, BYTE cmd, BYTE size, const B& a) { B p(91); p[2] = 0x1F; p[6] = size; p[7] = cls; p[8] = cmd; std::copy(a.begin(), a.end(), p.begin() + 9); for (int i = 3; i < 89; i++) p[89] ^= p[i]; return p; }
struct Razer {
    Rest rest; shared_ptr<Hid> d;
    B ask(BYTE cls, BYTE cmd, BYTE size, const B& a = {}) { return rest.run([&] {
        B p = razerPack(cls, cmd, size, a); if (!HidD_SetFeature(d->h, p.data(), p.size())) throw Err{L"El ratón no responde"};
        for (int k = 0; k < 10; k++) { Sleep(40); B r(91); if (!HidD_GetFeature(d->h, r.data(), r.size())) throw Err{L"El ratón no responde"}; if (r[1] < 2 || r[7] != cls || r[8] != cmd) continue; if (r[1] == 2) return B(r.begin() + 9, r.begin() + 89); throw Err{r[1] == 4 ? L"El ratón está en reposo. Muévelo y vuelve a intentarlo" : L"El ratón no admite este ajuste"}; }
        throw Err{L"El ratón está en reposo. Muévelo y vuelve a intentarlo"}; }); }
    int dpi() { B r = ask(4, 0x85, 7, {0}); return r[1] << 8 | r[2]; }
    int rate() { int v = ask(0, 0x85, 1)[0]; if (v != 1 && v != 2 && v != 8) throw Err{L"Frecuencia desconocida"}; return 1000 / v; }
};
void razer(const vector<wstring>& ps, vector<ItemP>& r) {   // solo el modelo cuyas órdenes están documentadas. Por cable y con su receptor
    for (auto& it : r) if (it->group == G::Mouse && (it->usb == L"1532:00a5" || it->usb == L"1532:00a6")) {
        auto d = open(ps, it->usb.c_str(), 1, 2, 0); if (!d || d->c.FeatureReportByteLength != 91) continue; auto k = make_shared<Razer>(); k->d = d; it->note = L"Si usas Razer Synapse, puede volver a cambiar estos ajustes.";   // Windows no deja leer un ratón, pero sí ajustarlo
        it->info(L"Batería", L"")->read = [k] { int v = k->ask(7, 0x80, 2)[1] * 100 / 255; bool on = k->ask(7, 0x84, 2)[1]; return Val{v, fmt(L"%d %%%ls", v, on ? L", cargando" : L"")}; };
        auto c = it->add(L"Sensibilidad", Kind::Range); c->unit = L" DPI"; c->min = 100; c->max = 12000; c->step = 50; try { c->max = max(12000, k->dpi()); } catch (Err&) {} c->read = [k] { return Val{k->dpi(), L""}; };
        c->write = [k](int v) { k->rest.until = 0; BYTE h = v >> 8, l = v; k->ask(4, 5, 7, {1, h, l, h, l, 0, 0}); if (k->dpi() != v) throw Err{L"El ratón no aceptó el cambio"}; };
        c = it->add(L"Tasa de sondeo", Kind::Choice); c->unit = L" Hz"; c->opts = {125, 500, 1000}; c->read = [k] { return Val{k->rate(), L""}; };
        c->write = [k](int v) { k->rest.until = 0; k->ask(0, 5, 1, {(BYTE)(1000 / v)}); if (k->rate() != v) throw Err{L"El ratón no aceptó el cambio"}; };
    }
}

// ---------- Luces de las placas base ASUS (AURA) ----------
vector<int> auraGuess(int fixed, int heads, const std::string& ver) {   // controladores que no describen sus canales: el fijo primero
    bool zero = ver.compare(0, 10, "AULA3-AR32") == 0; heads = min(heads, 8); vector<int> l; if (fixed) l.push_back(zero ? heads : 0); for (int i = 0; i < heads; i++) l.push_back(i + (fixed && !zero)); return l;
}
struct Aura { shared_ptr<Hid> d; vector<int> ch; int fixed = 0; std::atomic<int>&fx = brandMem[6], &col = brandMem[7]; };
vector<B> auraPackets(const vector<int>& ch, int fixed, int fx, int c) {   // ch: canales, el fijo primero. Cada canal ocupa sus luces en una lista común
    vector<B> l; auto add = [&](B a) { B p(65); p[0] = 0xEC; std::copy(a.begin(), a.end(), p.begin() + 1); l.push_back(p); }; add({0x52, 0x53, 0, 1}); int at = 0;
    for (size_t i = 0; i < ch.size(); i++) { int n = !i && fixed ? fixed : 1; if (at + n > 16) break; add({0x35, (BYTE)ch[i], 0, 0, (BYTE)fx}); int m = ((1 << n) - 1) << at; B p = {0x36, (BYTE)(m >> 8), (BYTE)m, 0}; p.resize(4 + 3 * at); for (int k = 0; k < n; k++) p.insert(p.end(), {(BYTE)(c >> 16), (BYTE)(c >> 8), (BYTE)c}); add(p); at += n; }
    add({0x3F, 0x55}); return l;
}
void aura(const vector<wstring>& ps, vector<ItemP>& r) {
    const wchar_t* id = L""; shared_ptr<Hid> d; for (auto x : {L"0b05:19af", L"0b05:1939"}) if (!d && (d = open(ps, x, 0xFF72, 0xA1))) id = x; if (!d || d->c.OutputReportByteLength != 65 || d->c.InputReportByteLength != 65) return; auto k = make_shared<Aura>(); k->d = d;
    auto ask = [&](B a, bool reply, B& o) { B p(65); p[0] = 0xEC; std::copy(a.begin(), a.end(), p.begin() + 1); if (reply) HidD_FlushQueue(d->h); if (!d->io(true, p, 300)) return false; if (!reply) return true; for (ULONGLONG end = GetTickCount64() + 300, n; (n = GetTickCount64()) < end;) { o.assign(65, 0); if (!d->io(false, o, end - n)) return false; if (o[1] == (a[0] & 0x7F)) return true; } return false; };   // puede haber otra app preguntando a la vez
    B o; if (!ask({0xB0}, true, o) || o[1] != 0x30) return; k->fixed = o[4 + 0x1B]; int heads = o[4 + 2]; vector<int> strips; int first = -1;
    for (int c = 0; c < 16; c++) { bool ok = false; for (int n = 0; n < 4 && !ok; n++) ok = ask({0x31, (BYTE)c}, false, o) && ask({0xB1}, true, o) && o[2] == c; if (!ok || !o[3]) break; if ((o[3] & 0xF0) == 0x10) { if (first < 0) first = c; } else if ((o[3] & 0xF0) == 0x20) strips.push_back(c); }
    if (first < 0 && strips.empty()) { std::string ver; if (ask({0x82}, true, o)) for (int i = 2; i < 18 && o[i]; i++) ver += (char)o[i]; k->ch = auraGuess(k->fixed, heads, ver); strips.assign(k->ch.begin() + !!(k->fixed && !k->ch.empty()), k->ch.end()); }
    else { if (k->fixed && first < 0) return; if (k->fixed) k->ch.push_back(first); k->ch.insert(k->ch.end(), strips.begin(), strips.end()); } if (k->ch.empty()) return;
    wchar_t n[128] = L""; DWORD z = sizeof n; RegGetValueW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\BIOS", L"BaseBoardProduct", RRF_RT_REG_SZ, 0, n, &z);
    auto it = make_shared<Item>(); it->group = G::Ear; it->kind = L'b'; it->name = n[0] ? wstring(L"ASUS ") + n : wstring(L"Placa ASUS"); it->usb = it->hid = id; it->info(L"Tiras de luz", fmt(strips.size() == 1 ? L"%d conector de luces" : L"%d conectores de luces", (int)strips.size()));
    it->note = L"La placa no dice qué luz tiene ahora. El cambio vale para la placa y para las tiras y ventiladores conectados a ella. Si usas Armoury Crate, puede volver a cambiarla.";
    auto send = [k] { for (auto& p : auraPackets(k->ch, k->fixed, k->fx, rgb(k->col))) { B q = p; if (!k->d->io(true, q, 400)) throw Err{L"La placa no aceptó el cambio"}; if (p[1] == 0x52) Sleep(60); } brandNote(); };
    auto c = pick(it, L"Efecto de las luces", {{0, L"Apagadas"}, {1, L"Fija"}, {2, L"Respirar"}, {3, L"Destello"}, {4, L"Espectro"}, {5, L"Arcoíris"}}); c->read = [k] { return Val{k->fx, L""}; }; c->write = [k, send](int v) { k->fx = v; send(); };
    c = it->add(L"Color de las luces", Kind::Choice); c->val = -1; c->read = [k] { return Val{k->fx > 0 && k->fx < 4 ? k->col.load() : -1, L""}; }; c->write = [k, send](int v) { k->col = v; if (k->fx < 1 || k->fx > 3) k->fx = 1; send(); }; r.push_back(it);
}
}
// ---------- Modelo exacto ----------
// Sin números de serie: solo marca, modelo y los códigos de modelo que comparten todos los aparatos iguales
wstring boardModel(int id) {
    HMODULE m = GetModuleHandleW(0); HRSRC h = FindResourceW(m, MAKEINTRESOURCEW(41), (LPCWSTR)RT_RCDATA); if (!h) return L""; std::string t((const char*)LockResource(LoadResource(m, h)), SizeofResource(m, h)), k = "\n" + std::to_string(id) + " "; size_t a = t.find(k); if (a == t.npos) return L""; a += k.size();
    std::string s = t.substr(a, t.find_first_of("\r\n", a) - a); wchar_t w[128] = L""; MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w, 128); return w;
}
wstring gpuMaker(const wstring& adapter, wstring* code) {   // quién fabricó la tarjeta: Windows solo dice el chip
    static const std::pair<int, const wchar_t*> T[] = {{0x1043, L"ASUS"}, {0x1462, L"MSI"}, {0x1458, L"Gigabyte"}, {0x3842, L"EVGA"}, {0x19DA, L"ZOTAC"}, {0x1569, L"Palit"}, {0x10B0, L"Gainward"}, {0x196E, L"PNY"}, {0x1DA2, L"Sapphire"}, {0x1682, L"XFX"}, {0x1EAE, L"XFX"}, {0x148C, L"PowerColor"}, {0x1849, L"ASRock"}, {0x1B4C, L"KFA2"}, {0x7377, L"Colorful"}, {0x10DE, L"NVIDIA"}, {0x1002, L"AMD"}, {0x1028, L"Dell"}, {0x103C, L"HP"}, {0x17AA, L"Lenovo"}, {0x8086, L"Intel"}, {0x1025, L"Acer"}};
    DISPLAY_DEVICEW d; d.cb = sizeof d; for (DWORD i = 0; EnumDisplayDevicesW(0, i, &d, 0); i++, d.cb = sizeof d) { if (adapter != d.DeviceString) continue; wstring s = d.DeviceID; size_t v = s.find(L"VEN_"), e = s.find(L"DEV_"), a = s.find(L"SUBSYS_"); if (v == wstring::npos || e == wstring::npos || a == wstring::npos || s.size() < a + 15) continue; wstring c = s.substr(a + 7, 4), w = s.substr(a + 11, 4); if (code) *code = s.substr(v + 4, 4) + L":" + s.substr(e + 4, 4) + L", fabricante " + w + L":" + c; int id = wcstol(w.c_str(), 0, 16); for (auto& x : T) if (x.first == id) return x.second; return L""; } return L"";
}
static wstring bios(const wchar_t* n) { wchar_t v[128] = L""; DWORD z = sizeof v; RegGetValueW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\BIOS", n, RRF_RT_REG_SZ, 0, v, &z); return v; }
wstring motherboard() { wstring m = bios(L"BaseBoardManufacturer"), p = bios(L"BaseBoardProduct"); if (has(m, L"ASUSTeK")) m = L"ASUS"; return m.empty() || has(p, m.c_str()) ? p : m + L" " + p; }
wstring modelsText(const vector<ItemP>& items) {
    wstring s, b = motherboard(); if (!b.empty()) s += L"Placa base: " + b + L"\n";
    for (auto& i : items) if (i->group == G::Gpu) { wstring c, m = gpuMaker(i->id, &c); s += L"Tarjeta gráfica: " + (m.empty() ? L"" : m + L" ") + i->name + (c.empty() ? L"" : L"  " + c) + L"\n"; } else if (i->group != G::Warn) if (auto c = i->get(L"Modelo")) { wstring t = c->text; try { if (c->read) t = c->read().text; } catch (Err& e) { t = L"sin leer, " + e.msg; } s += i->name + L": " + t + L"\n"; if (i->usb == L"3151:4011" && !akkoLast.empty()) s += L"Estado del receptor Akko: " + akkoLast + L"\n"; }
    DISPLAY_DEVICEW d, m; d.cb = m.cb = sizeof d; for (DWORD i = 0; EnumDisplayDevicesW(0, i, &d, 0); i++, d.cb = sizeof d) for (DWORD k = 0; EnumDisplayDevicesW(d.DeviceName, k, &m, 0); k++, m.cb = sizeof m) { wstring q = m.DeviceID; if (q.find(L"MONITOR\\") == 0) { q = q.substr(8); s += L"Código de pantalla: " + q.substr(0, q.find(L'\\')) + L"\n"; } } return s;
}
void brands(const vector<wstring>& ps, vector<ItemP>& r) { for (auto f : {a30, akko, razer, aura}) try { f(ps, r); } catch (Err&) {} }
#ifdef PRUEBA
int checkBrands(const wchar_t* out) {              // los mensajes, byte a byte, sin tocar ningún aparato
    FILE* f = _wfopen(out, L"ab"); int bad = 0, was[9]; for (int i = 0; i < 9; i++) was[i] = brandMem[i]; auto t = [&](const char* n, bool ok) { bad += !ok; fprintf(f, "%s %s\n", ok ? "bien " : "FALLO", n); };
    B a = a30Out(14, 1, {0x81, 0, 0, 0, 0, 0}, 271), w = {0xF2, 0, 1, 0x1E, 0x0C, 0x82, 0x40, 0, 0, 0xF2, 0, 9, 0, 0, 0, 0, 14, 0x11, 0x81}; t("A30 orden", a.size() == 271 && std::equal(w.begin(), w.end(), a.begin()));
    A30 k; B n(271); n[0] = 0xF2; n[3] = 0x0C; n[4] = 0x1E; n[11] = 6; n[16] = 2; n[18] = 63; n[19] = 60; n[20] = 1; k.take(n); t("A30 bateria", k.bat == 63 && k.charge == 1); n[17] = 0x11; n[18] = 9; k.take(n); t("A30 ignora respuestas ajenas", k.bat == 63); n[11] = 250; n[17] = 0; k.take(n); n.resize(10); k.take(n); t("A30 mensaje roto", true);
    n.assign(271, 0); n[0] = 0xF2; n[3] = 0x0C; n[4] = 0x1E; n[11] = 8; n[16] = 8; n[18] = 2; n[19] = 0; n[20] = 10; n[21] = 1; n[22] = 50; k.take(n); t("A30 escucharte", k.side == 50);
    auto p = akkoPack({0xF7}, false); t("Akko suma corta", p.size() == 65 && p[1] == 0xF7 && p[8] == 0x08); p = akkoPack({7, 1, 4, 4, 7, 255, 0, 0}, true); t("Akko suma de luces", p[9] == 0xFF - ((7 + 1 + 4 + 4 + 7 + 255) & 255)); t("Akko orden de colores", akkoSwap(69) && akkoSwap(606) && akkoSwap(4397) && !akkoSwap(946) && !akkoSwap(1173));
    t("modelo Akko por su numero", boardModel(69) == L"Akko 3098B" && boardModel(606) == L"Akko ACR75 v2" && boardModel(6).empty()); t("placa base", !motherboard().empty());
    t("colores", rgb(345100) == 0xFF003F && rgb(0) == 0xFFFFFF && rgb(130100) == 0x00FF2A);
    auto l = auraPackets({0, 1, 2, 3}, 1, 1, 0x102030); t("AURA orden", l.size() == 10 && l[0][1] == 0x52 && l[1][1] == 0x35 && l[1][2] == 0 && l[1][5] == 1 && l[2][3] == 1 && l[2][5] == 0x10 && l[9][1] == 0x3F && l[9][2] == 0x55); t("AURA tercera tira", l[7][2] == 3 && l[8][3] == 8 && l[8][14] == 0x10 && l[8][16] == 0x30 && !l[8][13]); t("AURA sin canales", auraGuess(1, 3, "AULA3-6K75-0207") == vector<int>({0, 1, 2, 3}) && auraGuess(1, 2, "AULA3-AR32-0207") == vector<int>({2, 0, 1}) && auraGuess(0, 2, "") == vector<int>({0, 1}));
    { auto z = razerPack(4, 0x85, 7, {0}); t("Razer leer DPI", z.size() == 91 && !z[0] && z[2] == 0x1F && z[6] == 7 && z[7] == 4 && z[8] == 0x85 && z[89] == (7 ^ 4 ^ 0x85) && !z[90]); z = razerPack(4, 5, 7, {1, 6, 0x40, 6, 0x40, 0, 0}); t("Razer poner DPI", z[9] == 1 && z[10] == 6 && z[11] == 0x40 && z[89] == (7 ^ 4 ^ 5 ^ 1)); }
    { Rest q; int n = 0; for (int i = 0; i < 3; i++) try { q.run([&]() -> int { n++; throw Err{L"duerme"}; }); } catch (Err& e) { if (e.msg != L"duerme") n = 9; } t("en reposo no se insiste", n == 1); q.until = 0; t("vuelve a leer al despertar", q.run([] { return 5; }) == 5); }
    t("AURA muchas luces", auraPackets({0, 1}, 40, 1, 0).size() == 2); { A30 otra; t("A30 recuerda lo elegido al buscar de nuevo", otra.side == 50); } for (int i = 0; i < 9; i++) brandMem[i] = was[i];
    fclose(f); return bad;
}
#endif
