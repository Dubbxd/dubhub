// SPDX-License-Identifier: GPL-3.0-only
// Funciones propias de cada marca que no caben en un perfil de texto: Astro A30, teclados Akko con receptor, Razer, ratones y placas ASUS, teclados NZXT, EVision y VIA, y luces estándar.
// Órdenes documentadas por: Dougsty/astro-a30-port (Astro), dniminenn/sharkfin, GPL-3.0 (Akko), OpenRazer, GPL-2.0-or-later (Razer), OpenRGB, GPL-2.0-or-later (placas ASUS; captura del teclado NZXT; teclados EVision, también en dokutan/rgb_keyboard, GPL-3.0, y su lectura en hex-dump/perihub, MIT), libratbag, MIT (ratones ASUS), y QMK/VIA, GPL-2.0-or-later (teclados).
// Lista cerrada: nunca se envían las de firmware, borrado, número de serie ni restablecer de fábrica.
#include "canal.h"
#include <map>
#include <mmsystem.h>
using std::make_shared; using std::max; using std::min;
typedef vector<BYTE> B; std::atomic<int> brandMem[9] = {{-1}, {-1}, {-1}, {-1}, {-1}, {-1}, {-1}, {345100}, {-1}};   // Astro: avisos, escucharte, ruido, mezcla, apagado, sonido. ASUS: efecto, color. Akko: color
// Lo último que elegiste en aparatos que no saben decir cómo están. Se guarda por aparato y función
static std::mutex memLock; static std::map<wstring, int> memo;
int recall(const wstring& k) { std::lock_guard<std::mutex> g(memLock); auto i = memo.find(k); return i == memo.end() ? -1 : i->second; }
void recall(const wstring& k, int v, bool note) { { std::lock_guard<std::mutex> g(memLock); if (memo.size() > 200 && !memo.count(k)) return; memo[k] = v; } if (note) brandNote(); }
void forget(const wstring& k) { std::lock_guard<std::mutex> g(memLock); memo.erase(k); }
vector<std::pair<wstring, int>> recalled() { std::lock_guard<std::mutex> g(memLock); return {memo.begin(), memo.end()}; }
namespace {
shared_ptr<Hid> open(const vector<wstring>& ps, const wchar_t* id, USHORT page, USHORT usage, DWORD mode = GENERIC_READ | GENERIC_WRITE) {
#ifdef PRUEBA
    if (_wgetenv(L"OTROS") && wcsncmp(id, L"0b05", 4)) { auto k = make_shared<Hid>(INVALID_HANDLE_VALUE); k->c.InputReportByteLength = k->c.OutputReportByteLength = 271; k->c.FeatureReportByteLength = 65; return k; }   // aparatos de mentira para las capturas
#endif
    for (auto& p : ps) if (usbId(p) == id) { HANDLE h = CreateFileW(p.c_str(), mode, 3, 0, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, 0); if (h == INVALID_HANDLE_VALUE) continue; auto k = make_shared<Hid>(h); PHIDP_PREPARSED_DATA pp; if (HidD_GetPreparsedData(h, &pp)) { HidP_GetCaps(pp, &k->c); HidD_FreePreparsedData(pp); } if (k->c.UsagePage == page && k->c.Usage == usage) return k; }
    return nullptr;
}
CtlP pick(const ItemP& it, const wchar_t* n, vector<std::pair<int, const wchar_t*>> o, bool adv = false) { auto c = it->add(n, Kind::Choice); c->adv = adv; c->val = -1; for (auto& x : o) c->opts.push_back(x.first), c->names.push_back(x.second); return c; }
int rgb(int v) { return hue(v); }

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
        it->note = L"Los A30 no dicen cómo están ahora. Lo que elijas aquí quedará marcado, y la batería la envían ellos al encenderse y cuando baja. Si no aparece, apágalos y enciéndelos.";
        it->info(L"Batería", L"")->read = [k, was = std::make_shared<int>(-1)] { k->drain(); int day = (int)(time(0) / 60); if (k->bat >= 0) { if (*was != k->bat) recall(L"a30|pila", *was = k->bat, false), recall(L"a30|hora", day, true); } else if (int v = recall(L"a30|pila"); v >= 0 && v <= 100 && day - recall(L"a30|hora") < 120) return Val{v, fmt(L"%d %%", v)};   // no contestan preguntas: al abrir Dubhub vale lo último que dijeron, si es reciente
            return k->bat < 0 ? Val{-1, L"Sin leer"} : Val{k->bat, fmt(L"%d %%%ls", k->bat, k->charge == 1 || k->charge == 2 ? L", cargando" : k->charge == 3 ? L", completa" : L"")}; };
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
bool akkoHasClock(int id); static const wchar_t* AKKO_WHO = L"akko|modelo";   // el teclado tarda en decir quién es: se recuerda para ponerle su nombre y su foto
static const wchar_t* AKKO_CABLE = L"Para cambiar su pantalla, conéctalo a la PC con su cable USB. Los botones aparecen aquí mismo.";
std::atomic<int> akkoEpoch{0};                     // sube cuando el teclado cambia por otro camino: lo que se recordaba de sus luces ya no vale
struct AkkoCable; B akkoWire(AkkoCable& k, const B& p, bool reply);
wstring akkoLast;                                  // lo último que dijo el receptor, para el informe
struct Akko {
    Rest rest; shared_ptr<Hid> d; shared_ptr<AkkoCable> wire; int id = 0, seen = 0; BYTE led[7] = {}, side[7] = {}; bool known = false, sided = false;   // wire: con el cable puesto se habla por ahí, que es más seguro. side: las luces de los lados. led: modo, velocidad, brillo, opciones, rojo, verde, azul
    B set(const B& p) { B q = p; if (!HidD_SetFeature(d->h, q.data(), q.size())) throw Err{L"El receptor del teclado no responde"}; return q; }
    B get() { B r(65); if (!HidD_GetFeature(d->h, r.data(), r.size())) throw Err{L"El receptor del teclado no responde"}; r.erase(r.begin()); return r; }
    B status() { set(akkoPack({0xF7}, false)); Sleep(10); B s = get(); akkoLast.clear(); for (int i = 0; i < 9; i++) akkoLast += fmt(L"%02x ", s[i]); return s; }
    bool wait(int i) { for (int k = 0; k < 6; k++) { if (status()[i] == 1) return true; Sleep(90); } return false; }
    B relay(const B& p, bool reply) {
        if (wire) return akkoWire(*wire, p, reply);   // el receptor pasa la orden al teclado y guarda su respuesta
        if (!wait(5) || status()[3]) throw Err{L"El teclado no responde. Pulsa una tecla y vuelve a intentarlo"}; set(akkoPack({0xF6, 10}, false)); Sleep(20); set(p); Sleep(80); if (!reply) return {}; int seen = -1;
        for (int k = 0; k < 6; k++) { if (!wait(0)) break; set(akkoPack({0xFC}, false)); Sleep(10); B r = get(); if (r[0] == p[1]) return r; seen = r[0]; Sleep(90); }   // al principio puede entregar la respuesta de antes
        throw Err{seen < 0 ? wstring(L"El teclado no respondió") : fmt(L"El teclado respondió otra cosa (%02x)", seen)};
    }
    void fresh() { if (int e = akkoEpoch; e != seen) seen = e, known = sided = false; }
    void learn() { fresh(); if (!known) rest.run([this] { find(); return 0; }); }
    void find() { B a = relay(akkoPack({0x8F}, false), true); id = a[1] | a[2] << 8; B l = relay(akkoPack({0x87}, false), true); std::copy(l.begin() + 1, l.begin() + 8, led); known = id && led[0] <= 31; if (!known) throw Err{L"No conozco este teclado"}; if (recall(AKKO_WHO) != id) recall(AKKO_WHO, id, true); }
    bool rainbow() { return (led[3] & 15) == (akkoSwap(id) ? 7 : 8); }
    void light(std::function<void(BYTE*)> f) {     // se parte de lo que el teclado dice, y se comprueba después
        learn(); BYTE n[7]; std::copy(led, led + 7, n); f(n); B a = {0x07}; a.insert(a.end(), n, n + 7); relay(akkoPack(a, true), false); B l = relay(akkoPack({0x87}, false), true); std::copy(l.begin() + 1, l.begin() + 8, led); if (led[0] != n[0] || led[2] != n[2]) throw Err{L"El teclado no aceptó el cambio"};
    }
    void look() { fresh(); if (!sided) rest.run([this] { B l = relay(akkoPack({0x88}, false), true); if (l[1] > 5) throw Err{L"No conozco estas luces"}; std::copy(l.begin() + 1, l.begin() + 8, side); sided = true; return 0; }); }
    void edge(std::function<void(BYTE*)> f) {      // las luces de los lados: misma forma, pero su velocidad no va al revés
        look(); BYTE n[7]; std::copy(side, side + 7, n); f(n); if (int q = n[3] & 15; n[0] == 3) n[3] = 8; else if (q != 7 && q != 8) n[3] = (n[3] & 0xF0) | (akkoSwap(id) ? 8 : 7);
        B a = {0x08}; a.insert(a.end(), n, n + 7); relay(akkoPack(a, true), false); sided = false; look(); if (side[0] != n[0] || side[2] != n[2]) throw Err{L"El teclado no aceptó el cambio"};
    }
};
bool akkoHasKeys(int id) { return id == 1923; }    // modelos con su mapa de teclas y sus luces laterales comprobados en el controlador oficial
const vector<std::pair<int, const wchar_t*>> AKKO_MORE = {{9, L"Converger"}, {10, L"Onda"}, {11, L"Caleidoscopio"}, {12, L"Líneas"}, {14, L"Láser"}, {15, L"Círculo"}, {16, L"Destellos"}, {19, L"Al pulsar, se apaga"}};
vector<const wchar_t*> akkoWays(int fx) {          // hacia dónde va cada efecto, en el orden del teclado
    switch (fx) { case 4: return {L"Derecha", L"Izquierda", L"Abajo", L"Arriba"}; case 7: return {L"Zigzag", L"Espiral"}; case 11: return {L"Hacia fuera", L"Hacia dentro"}; case 12: return {L"Derecha", L"Izquierda"}; case 15: return {L"Antihorario", L"Horario"}; } return {};
}
void akkoMore(const ItemP& it, int id) {           // en el hilo de la ventana: lo que solo tienen los 5098B
    auto c = it->get(L"Efecto de las luces"); if (!c || !akkoHasClock(id) || std::count(c->opts.begin(), c->opts.end(), 9)) return; for (auto& x : AKKO_MORE) c->opts.push_back(x.first), c->names.push_back(x.second); if (akkoHasKeys(id)) c->opts.push_back(13), c->names.push_back(L"Tus teclas");
}
std::weak_ptr<Akko> akkoAir; void akkoLights(const ItemP& it, shared_ptr<Akko> k);
void akko(const vector<wstring>& ps, vector<ItemP>& r) {
    ItemP it;
#ifdef PRUEBA
    if (_wgetenv(L"OTROS")) { it = make_shared<Item>(); it->group = G::Keyboard; it->name = L"Akko"; it->id = it->usb = L"3151:4011"; it->info(L"Conexión", L"Inalámbrico 2,4 GHz"); r.push_back(it); }
#endif
    for (auto& i : r) if (i->group == G::Keyboard && i->usb == L"3151:4011") it = i; if (!it) return; auto d = open(ps, L"3151:4011", 0xFFFF, 2); if (!d || d->c.FeatureReportByteLength != 65) return; auto k = make_shared<Akko>(); k->d = d;
#ifdef PRUEBA
    if (_wgetenv(L"OTROS")) k->known = true, k->id = _wgetenv(L"AKKOID") ? _wtoi(_wgetenv(L"AKKOID")) : 946, recall(AKKO_WHO, k->id, false), k->led[0] = 1, k->led[1] = 3, k->led[2] = 4, k->led[3] = 7;
#endif

    if (akkoHasClock(recall(AKKO_WHO))) it->note = AKKO_CABLE;
    akkoAir = k; it->info(L"Modelo", L"")->read = [k, w = std::weak_ptr<Item>(it)] { k->learn(); ui([w, id = k->id, n = akkoHasClock(k->id) ? AKKO_CABLE : L""] { if (auto i = w.lock()) { if (!i->get(L"Hora de la pantalla")) i->note = n; akkoMore(i, id); } }); wstring n = boardModel(k->id); return Val{k->id, n.empty() ? fmt(L"Sin nombre, número %d", k->id) : n + fmt(L" (%d)", k->id)}; };
    it->info(L"Batería", L"")->read = [k] { auto s = k->status(); return s[3] || s[1] > 100 || !s[1] ? Val{-1, L"Apagado o en reposo"} : Val{s[1], fmt(L"%d %%", s[1])}; };
    akkoLights(it, k);
}
void akkoLights(const ItemP& it, shared_ptr<Akko> k) {
    auto c = pick(it, L"Efecto de las luces", {{1, L"Fija"}, {2, L"Respirar"}, {3, L"Espectro"}, {4, L"Ola"}, {5, L"Ondas"}, {6, L"Estrellas"}, {7, L"Flujo"}, {8, L"Al pulsar"}, {17, L"Nieve"}, {18, L"Meteoros"}});
    c->read = [k] { k->learn(); return Val{k->led[0], L""}; }; c->write = [k](int v) { k->light([v, k](BYTE* n) { n[0] = v; n[3] &= 15; if (v == 13) n[3] = 0; else if (n[3] != 7 && n[3] != 8) n[3] = akkoSwap(k->id) ? 8 : 7; }); };
    std::weak_ptr<Ctl> fx = c; akkoMore(it, recall(AKKO_WHO)); auto free = [fx] { auto e = fx.lock(); return !e || e->val != 13; };   // con tus propias teclas no hay color, velocidad ni arcoíris que elegir
    auto way = pick(it, L"Dirección de las luces", {}); way->show = [fx, w = std::weak_ptr<Ctl>(way), last = -1]() mutable { auto e = fx.lock(); auto c = w.lock(); if (!e || !c || !akkoHasClock(recall(AKKO_WHO))) return false; if (last >= 0 && last != e->val) c->val = 0; last = e->val; auto n = akkoWays(e->val); c->opts.clear(); c->names.clear(); for (size_t i = 0; i < n.size(); i++) c->opts.push_back(i), c->names.push_back(n[i]); return !n.empty(); };   // las opciones cambian con el efecto
    way->read = [k] { k->learn(); return Val{k->led[3] >> 4, L""}; }; way->write = [k](int v) { k->light([v](BYTE* n) { if (v >= 0 && v < (int)akkoWays(n[0]).size()) n[3] = (n[3] & 15) | v << 4; }); };
    c = it->add(L"Brillo de las luces", Kind::Range); c->max = 4; c->read = [k] { k->learn(); return Val{min<int>(4, k->led[2]), L""}; }; c->write = [k](int v) { k->light([v](BYTE* n) { n[2] = v; }); };
    c = it->add(L"Velocidad de las luces", Kind::Range); c->min = 1; c->max = 4; c->show = free; c->read = [k] { k->learn(); return Val{max(1, min(4, 5 - k->led[1])), L""}; }; c->write = [k](int v) { k->light([v](BYTE* n) { n[1] = 5 - v; }); };   // el teclado cuenta al revés
    c = it->add(L"Arcoíris", Kind::Toggle); c->show = free; c->read = [k] { k->learn(); return Val{k->rainbow(), L""}; }; c->write = [k](int v) { k->light([v, k](BYTE* n) { n[3] = (n[3] & 0xF0) | (akkoSwap(k->id) == !!v ? 7 : 8); }); };
    c = it->add(L"Color de las luces", Kind::Choice); c->val = -1; c->show = free; c->read = [] { return Val{brandMem[8], L""}; };
    c->write = [k](int v) { int q = rgb(v); if (q == 0xFFFFFF) q = 0xFAFAFA; k->light([q, k](BYTE* n) { n[3] = (n[3] & 0xF0) | (akkoSwap(k->id) ? 8 : 7); n[4] = q >> 16; n[5] = q >> 8; n[6] = q; }); brandMem[8] = v; brandNote(); };
}
void akkoEdges(const ItemP& it, shared_ptr<Akko> k) {   // luces laterales: solo por cable y solo en los modelos comprobados
    auto m = pick(it, L"Luces laterales", {{0, L"Apagadas"}, {1, L"Fija"}, {2, L"Respirar"}, {3, L"Espectro"}, {4, L"Ola"}, {5, L"Serpiente"}}); m->read = [k] { k->look(); return Val{k->side[0], L""}; }; m->write = [k](int v) { k->edge([v](BYTE* n) { n[0] = v; if (v && !n[2]) n[2] = 4; }); };
    auto on = [w = std::weak_ptr<Ctl>(m)](int from) { auto c = w.lock(); return c && c->val >= from; };
    auto c = it->add(L"Brillo de las luces laterales", Kind::Range); c->max = 4; c->show = [on] { return on(1); }; c->read = [k] { k->look(); return Val{min<int>(4, k->side[2]), L""}; }; c->write = [k](int v) { k->edge([v](BYTE* n) { n[2] = v; }); };
    c = it->add(L"Velocidad de las luces laterales", Kind::Range); c->max = 3; c->show = [on] { return on(2); }; c->read = [k] { k->look(); return Val{min<int>(3, k->side[1]), L""}; }; c->write = [k](int v) { k->edge([v](BYTE* n) { n[1] = v; }); };
    c = it->add(L"Color de las luces laterales", Kind::Choice); c->val = -1; c->show = [w = std::weak_ptr<Ctl>(m)] { auto c = w.lock(); return c && c->val > 0 && c->val != 3; }; c->read = [] { return Val{recall(L"akko|lados"), L""}; };
    c->write = [k](int v) { int q = rgb(v); if (q == 0xFFFFFF) q = 0xFAFAFA; k->edge([q, k](BYTE* n) { n[3] = (n[3] & 0xF0) | (akkoSwap(k->id) ? 8 : 7); n[4] = q >> 16; n[5] = q >> 8; n[6] = q; }); recall(L"akko|lados", v, true); };
}

// ---------- Akko 5098B con cable: la hora y las imágenes de su pantalla ----------
// Más de cien teclados comparten el 3151:4015, así que primero se le pregunta quién es: solo a los números de la lista se les manda algo.
// La orden 0x28 lleva la hora local después de la suma. El teclado no dice qué hora tiene. Las imágenes van como las manda el controlador web de Akko para este mismo modelo:
// 0xA5 anuncia tamaño y espacio hasta que contesta 1, y 0x25 lleva 56 bytes por mensaje, columna a columna, con el color en RGB565. Nunca se borra la memoria (0xAC).
B akkoClock(const SYSTEMTIME& t) { B p = akkoPack({0x28}, false); const BYTE v[] = {(BYTE)(t.wYear >> 8), (BYTE)t.wYear, (BYTE)t.wMonth, (BYTE)t.wDay, (BYTE)t.wHour, (BYTE)t.wMinute, (BYTE)t.wSecond}; std::copy(v, v + 7, p.begin() + 9); return p; }
bool akkoHasClock(int id) { return id == 1923 || id == 2254; }
const int AKKO_W = 172, AKKO_H = 320;
B akkoPixels(const vector<DWORD>& px) { B r; r.reserve(AKKO_W * AKKO_H * 2); for (int x = 0; x < AKKO_W; x++) for (int y = 0; y < AKKO_H; y++) { DWORD c = px[y * AKKO_W + x]; int v = (c >> 19 & 31) << 11 | (c >> 10 & 63) << 5 | (c >> 3 & 31); r.push_back(v >> 8); r.push_back(v); } return r; }
B akkoAnnounce(int slot, unsigned n) { B p = akkoPack({0xA5, (BYTE)slot, 1, 0, (BYTE)n, (BYTE)(n >> 8)}, false); const BYTE v[] = {0, 0, AKKO_W, (BYTE)AKKO_H, 0, 0, 0, AKKO_H >> 8, (BYTE)(n >> 16), (BYTE)(n >> 24)}; std::copy(v, v + 10, p.begin() + 9); return p; }
B akkoPage(int slot, int i, const B& d) { size_t a = i * 56, n = min<size_t>(56, d.size() - a); B p = akkoPack({0x25, (BYTE)slot, 1, 0, (BYTE)i, (BYTE)(i >> 8), (BYTE)n}, false); std::copy(d.begin() + a, d.begin() + a + n, p.begin() + 9); return p; }
// Un color por tecla: 0x0C lleva 384 bytes en siete mensajes (128 lugares, columna a columna, rojo, verde y azul) y el efecto 13 los muestra. Así lo hace el controlador web de Akko para este teclado.
// Solo hay lugar para un diseño y no se puede leer. Si se le manda muy seguido, el teclado deja de contestar hasta reconectarlo (sharkfin): por eso las pausas.
static const BYTE AKKO_MAP[128] = {41, 53, 43, 57, 225, 224, 58, 30, 20, 4, 100, 0, 59, 31, 26, 22, 29, 227, 60, 32, 8, 7, 27, 226, 61, 33, 21, 9, 6, 0, 62, 34, 23, 10, 25, 0, 63, 35, 28, 11, 5, 44, 64, 36, 24, 13, 17, 0, 65, 37, 12, 14, 16, 0, 66, 38, 18, 15, 54, 0, 67, 39, 19, 51, 55, 230, 68, 45, 47, 52, 56, 240, 69, 46, 48, 50, 229, 80, 76, 42, 49, 40, 82, 81, 74, 83, 95, 92, 89, 79, 77, 84, 96, 93, 90, 98, 0, 85, 97, 94, 91, 99, 0, 86, 87, 0, 88};   // qué tecla hay en cada lugar (número USB); 240 es Fn
vector<B> akkoPaint(const vector<int>& c) {
    B d; for (int i = 0; i < 128; i++) for (int s : {16, 8, 0}) d.push_back(i < (int)c.size() && AKKO_MAP[i] ? c[i] >> s : 0); d.resize(7 * 56); vector<B> r; for (int p = 0; p < 7; p++) { B q = akkoPack({0x0C, 0, 0x80, 1, (BYTE)p}, false); std::copy(d.begin() + p * 56, d.begin() + (p + 1) * 56, q.begin() + 9); r.push_back(q); } return r;
}
#ifdef PRUEBA
static int akkoHaste = 1;                          // las pruebas no esperan de verdad
#else
static const int akkoHaste = 1;
#endif
struct AkkoCable {
    std::function<bool(B&)> put, get; int id = 0; ULONGLONG last = 0, drawn = 0;
    B ask(BYTE op) { for (int k = 0; k < 2; k++) { B p = akkoPack({op}, false); if (!put(p)) break; for (int n = 1; n < 4; n++) { Sleep(20 * n); B r(65); if (!get(r)) break; if (r[1] == op) { r.erase(r.begin()); return r; } } } throw Err{L"El teclado no responde. Comprueba que está conectado con el cable"}; }
    void keys(const vector<int>& c, const std::function<void(int)>& step) {
        if (c.size() != 128 || who() != id || !akkoHasKeys(id)) throw Err{L"El teclado no responde. Comprueba que está conectado con el cable"};
        if (ULONGLONG n = GetTickCount64() - drawn, gap = 10000 / akkoHaste; drawn && n < gap) Sleep(gap - n); B was = ask(0x87); auto all = akkoPaint(c);
        for (int i = 0; i < 7; i++) { drawn = GetTickCount64(); B p = all[i]; if (!put(p)) throw Err{L"El envío se cortó a la mitad. Conecta el teclado y vuelve a enviarlo"}; Sleep(100 / akkoHaste); step((i + 1) * 10); } Sleep(2000 / akkoHaste); step(90); drawn = GetTickCount64();
        if (was[1] != 13) { B p = akkoPack({7, 13, 2, was[3] ? min<BYTE>(4, was[3]) : (BYTE)4, 0, 0, 200, 200}, true); if (!put(p)) throw Err{L"Los colores llegaron, pero el teclado no los mostró. Elige el efecto Tus teclas"}; Sleep(100 / akkoHaste); if (ask(0x87)[1] != 13) throw Err{L"Los colores llegaron, pero el teclado no los mostró. Elige el efecto Tus teclas"}; } step(100);
    }
    int who() {                                    // al principio puede entregar la respuesta de antes: se espera a que repita la pregunta
        for (int k = 0; k < 2; k++) { B p = akkoPack({0x8F}, false); if (!put(p)) return 0; for (int n = 1; n < 4; n++) { Sleep(20 * n); B r(65); if (!get(r)) return 0; if (r[1] == 0x8F && r[4] != 0xFF && (r[2] || r[3])) return r[4] || r[5] ? 0 : r[2] | r[3] << 8; } } return 0;
    }
    void clock() {
        if (ULONGLONG n = GetTickCount64() - last; last && n < 1000) Sleep(1000 - n); if (who() != id || !akkoHasClock(id)) throw Err{L"El teclado no responde. Comprueba que está conectado con el cable"};
        SYSTEMTIME t; GetLocalTime(&t); B p = akkoClock(t); bool ok = put(p); last = GetTickCount64(); if (!ok) throw Err{L"El teclado no aceptó la hora"};
    }
    void picture(const B& d, int slot, const std::function<void(int)>& step) {
        if (slot < 0 || slot > 4 || d.size() != AKKO_W * AKKO_H * 2 || who() != id || !akkoHasClock(id)) throw Err{L"El teclado no responde. Comprueba que está conectado con el cable"};
        bool ready = false; for (int k = 0; k < 10 && !ready; k++) { B p = akkoAnnounce(slot, d.size()); if (!put(p)) break; Sleep(20); B r(65); if (!get(r)) break; ready = r[1] == 0xA5 && r[2] == 1; if (!ready) Sleep(100); } if (!ready) throw Err{L"El teclado no aceptó la imagen. No se cambió nada"};
        Sleep(100); int n = (d.size() + 55) / 56, was = -1; for (int i = 0; i < n; i++) { B p = akkoPage(slot, i, d); if (!put(p)) throw Err{L"El envío se cortó a la mitad. Conecta el teclado y vuelve a enviar la imagen"}; Sleep(5); if (int q = (i + 1) * 100 / n; q != was) step(was = q); } Sleep(500);
    }
};
static std::mutex akkoMx; static std::weak_ptr<AkkoCable> akkoNow; static std::atomic<bool> akkoBusy{false};   // mientras viaja una imagen nadie más le habla al teclado
B akkoWire(AkkoCable& k, const B& p, bool reply) { if (akkoBusy) throw Err{L"Espera a que termine el envío"}; if (reply) return k.ask(p[1]); B q = p; if (!k.put(q)) throw Err{L"El teclado no aceptó el cambio"}; Sleep(80); return {}; }
void akkoAlone(std::function<void(AkkoCable&)> f) {
    shared_ptr<AkkoCable> k; { std::lock_guard<std::mutex> l(akkoMx); k = akkoNow.lock(); if (!k) throw Err{L"Conecta el teclado con su cable USB"}; if (akkoBusy) throw Err{L"Espera a que termine el otro envío"}; akkoBusy = true; }
    struct Free { ~Free() { timeEndPeriod(1); akkoBusy = false; akkoEpoch++; } } z; timeBeginPeriod(1); Sleep(200); f(*k);   // la pausa deja terminar lo que ya iba en camino
}
void akkoShow(const vector<DWORD>& px, int slot, std::function<void(int)> step) {
    if (px.size() != AKKO_W * AKKO_H) throw Err{L"Esa imagen no es del tamaño de la pantalla"}; akkoAlone([&](AkkoCable& k) { k.picture(akkoPixels(px), slot, step); });
}
void akkoCable(const vector<wstring>& ps, vector<ItemP>& r) {
#ifdef PRUEBA
    if (_wgetenv(L"RELOJ")) { auto it = make_shared<Item>(); it->group = G::Keyboard; it->name = L"Akko 5098B"; it->id = it->usb = L"3151:4015"; it->info(L"Conexión", L"Cable USB"); r.push_back(it); }
#endif
    int before = recall(AKKO_WHO); for (auto it : vector<ItemP>(r)) if (it->group == G::Keyboard && it->usb == L"3151:4015") {
        shared_ptr<AkkoCable> k; bool same = false; { std::lock_guard<std::mutex> l(akkoMx); if (akkoBusy && (k = akkoNow.lock())) same = true; else k = make_shared<AkkoCable>(); }
#ifdef PRUEBA
        if (same) ; else if (_wgetenv(L"RELOJ")) { auto q = make_shared<std::array<B, 2>>(std::array<B, 2>{B{1, 2, 4, 8, 255, 0, 63}, B{4, 2, 3, 8, 0, 120, 255}}); auto op = make_shared<BYTE>(0); k->put = [q, op](B& b) { *op = b[1]; if (b[1] == 7 || b[1] == 8) std::copy(b.begin() + 2, b.begin() + 9, (*q)[b[1] - 7].begin()); return true; }; k->get = [q, op](B& b) { b[1] = *op; if (*op == 0x8F) b[2] = 1923 & 255, b[3] = 1923 >> 8; if (*op == 0x87 || *op == 0x88) std::copy((*q)[*op - 0x87].begin(), (*q)[*op - 0x87].end(), b.begin() + 2); return true; }; } else
#endif
        if (!same) { auto d = open(ps, it->usb.c_str(), 0xFFFF, 2); if (!d) d = open(ps, it->usb.c_str(), 0xFFFF, 1); if (!d || d->c.FeatureReportByteLength != 65) continue; k->put = [d](B& b) { return !!HidD_SetFeature(d->h, b.data(), b.size()); }; k->get = [d](B& b) { return !!HidD_GetFeature(d->h, b.data(), b.size()); }; }
        if (!same) k->id = k->who(); wstring n = boardModel(k->id); if (!k->id) continue; if (recall(AKKO_WHO) != k->id) recall(AKKO_WHO, k->id, true); it->info(L"Modelo", n.empty() ? fmt(L"Sin nombre, número %d", k->id) : n + fmt(L" (%d)", k->id)); if (!akkoHasClock(k->id)) continue; { std::lock_guard<std::mutex> l(akkoMx); akkoNow = k; }
        auto to = it; if (before == k->id) for (auto& i : r) if (i->group == G::Keyboard && i->usb == L"3151:4011") to = i; if (to != it) r.erase(std::find(r.begin(), r.end(), it));   // con el receptor y el cable a la vez es un solo teclado
        to->note = L"Estas funciones usan las órdenes del controlador oficial de Akko, pero Dubhub aún no las ha probado con un 5098B real."; auto c = to->add(L"Hora de la pantalla", Kind::Choice); c->read = [] { return Val{0, L""}; }; c->write = [k](int) { if (akkoBusy) throw Err{L"Espera a que termine el envío"}; k->clock(); };
        auto a = to != it ? akkoAir.lock() : nullptr; if (a) a->wire = k, a->known = false; else a = make_shared<Akko>(), a->wire = k, akkoLights(to, a);
        if (akkoHasKeys(k->id)) { akkoEdges(to, a); c = to->add(L"Luces de cada tecla", Kind::Choice); c->read = [] { return Val{0, L""}; }; c->write = [](int) {}; }
    }
}

// ---------- Razer: ratones y teclados ----------
// Todos hablan igual; cambia qué admite cada uno. Eso está en razer.txt, con el número exacto de cada modelo: si no está en la lista, no se le envía nada.
B razerPack(BYTE id, BYTE cls, BYTE cmd, BYTE size, const B& a) { B p(91); p[2] = id; p[6] = size; p[7] = cls; p[8] = cmd; std::copy(a.begin(), a.end(), p.begin() + 9); for (int i = 3; i < 89; i++) p[89] ^= p[i]; return p; }
struct RazerModel { char kind = 0; int port = 0; std::map<std::string, vector<std::string>> f; int hex(const char* k, int i) const { return strtol(f.at(k)[i].c_str(), 0, 16); } int dec(const char* k, int i) const { return atoi(f.at(k)[i].c_str()); } bool has(const char* k) const { return f.count(k); } vector<int> list(const char* k, int i, int base) const { vector<int> r; for (auto& x : part(f.at(k)[i], ',')) r.push_back(strtol(x.c_str(), 0, base)); return r; }
    static vector<std::string> part(const std::string& s, char c) { vector<std::string> r; size_t a = 0, b; do { b = s.find(c, a); r.push_back(s.substr(a, b == std::string::npos ? b : b - a)); a = b + 1; } while (b != std::string::npos); return r; } };
RazerModel razerModel(const wstring& usb) {
    RazerModel m; HMODULE h = GetModuleHandleW(0); HRSRC q = FindResourceW(h, MAKEINTRESOURCEW(42), (LPCWSTR)RT_RCDATA); if (!q || usb.size() != 9 || usb.find(L"1532:")) return m; std::string t((const char*)LockResource(LoadResource(h, q)), SizeofResource(h, q)), k = "\n" + std::string(usb.begin() + 5, usb.end()) + "|"; size_t a = t.find(k); if (a == t.npos) return m;
    auto w = RazerModel::part(t.substr(a + 1, t.find_first_of("\r\n", a + 1) - a - 1), '|'); if (w.size() != 4) return m; m.kind = w[1][0]; m.port = atoi(w[2].c_str()); for (auto& x : RazerModel::part(w[3], ' ')) { size_t e = x.find('='); if (e != x.npos) m.f[x.substr(0, e)] = RazerModel::part(x.substr(e + 1), ':'); } return m;
}
struct RazerCmd { BYTE cls, cmd, size; B a; };
vector<RazerCmd> razerLight(char form, BYTE store, BYTE led, int fx, int c) {   // fx: 0 apagadas, 1 fija, 4 espectro
    BYTE r = c >> 16, g = c >> 8, b = c;
    if (form == 'e' || form == 'E') { if (fx == 1) return {{15, 2, 9, {store, led, 1, 0, 0, 1, r, g, b}}}; return {{15, 2, 6, {store, led, (BYTE)(fx ? 3 : 0)}}}; }
    if (form == 'm') { if (fx == 1) return {{3, 13, 6, {store, led, 6, r, g, b}}}; return {{3, 13, 3, {store, led, (BYTE)(fx ? 4 : 0)}}}; }
    if (form == 'x') { if (fx == 1) return {{3, 10, 4, {6, r, g, b}}}; return {{3, 10, 1, {(BYTE)(fx ? 4 : 0)}}}; }
    if (!fx) return {{3, 0, 3, {store, led, 0}}}; vector<RazerCmd> l = {{3, 0, 3, {store, led, 1}}}; if (fx == 1) l.push_back({3, 1, 5, {store, led, r, g, b}}); l.push_back({3, 2, 3, {store, led, (BYTE)(fx == 1 ? 0 : 4)}}); return l;
}
struct Razer {
    Rest rest; shared_ptr<Hid> d; RazerModel m; wstring key;
    B ask(BYTE id, BYTE cls, BYTE cmd, BYTE size, const B& a = {}) { return rest.run([&] {
#ifdef PRUEBA
        if (_wgetenv(L"OTROS")) { B r(80); if (cls == 4) r[1] = 6, r[2] = 0x40; if (!cls) r[0] = 1, r[1] = 8; if (cls == 7) r[1] = cmd == 0x80 ? 204 : 0; if (cls == 15 || cls == 3) r[2] = 191; return r; }
#endif
        const wchar_t* zz = L"Está en reposo o apagado. Úsalo un momento y vuelve a intentarlo"; B p = razerPack(id, cls, cmd, size, a); if (!HidD_SetFeature(d->h, p.data(), p.size())) throw Err{L"No responde. Comprueba que está conectado"};
        for (int k = 0; k < 15; k++) { Sleep(40); B r(91); if (!HidD_GetFeature(d->h, r.data(), r.size())) throw Err{L"No responde. Comprueba que está conectado"}; if (r[1] < 2 || r[7] != cls || r[8] != cmd) continue; if (r[1] == 2) return B(r.begin() + 9, r.begin() + 89); throw Err{r[1] == 4 ? zz : L"Este modelo no admite el ajuste"}; }
        throw Err{zz}; }); }
    int dpi() { B r = ask(m.hex("dpi", 0), 4, 0x85, 7, {(BYTE)m.dec("dpi", 1)}); return r[1] << 8 | r[2]; }
    int rate() { bool two = m.dec("hz", 0) == 2; int v = two ? ask(m.hex("hz", 1), 0, 0xC0, 1)[1] : ask(m.hex("hz", 1), 0, 0x85, 1)[0]; if (!v || v & (v - 1) || v > (two ? 64 : 8)) throw Err{L"Frecuencia desconocida"}; return (two ? 8000 : 1000) / v; }
    void rate(int hz) { rest.until = 0; if (m.dec("hz", 0) == 1) ask(m.hex("hz", 2), 0, 5, 1, {(BYTE)(1000 / hz)}); else { BYTE c = 8000 / hz; ask(m.hex("hz", 2), 0, 0x40, 2, {0, c}); if (m.f["hz"][3] != "-") ask(m.hex("hz", 3), 0, 0x40, 2, {1, c}); } if (rate() != hz) throw Err{L"El aparato no aceptó el cambio"}; }
    BYTE store(const char* k, int i) { int s = m.dec(k, i); return s == 2 ? ask(0x1F, 5, 0x84, 1)[0] : s; }   // 2: el perfil que está en uso
    int level() { auto l = m.list("bri", 3, 16); BYTE s = store("bri", 2); bool e = m.f["bri"][0] == "e"; return (ask(m.hex("bri", 1), e ? 15 : 3, e ? 0x84 : 0x83, 3, {s, (BYTE)l[0]})[2] * 100 + 127) / 255; }
    void level(int v) { rest.until = 0; BYTE s = store("bri", 2); bool e = m.f["bri"][0] == "e"; for (int l : m.list("bri", 3, 16)) ask(m.hex("bri", 1), e ? 15 : 3, e ? 4 : 3, 3, {s, (BYTE)l, (BYTE)((v * 255 + 50) / 100)}); }
    int fx() { return recall(key + L"efecto"); } int color() { int c = recall(key + L"color"); return c < 0 ? 120100 : c; }
    void light(int f, int c) { rest.until = 0; BYTE s = store("luz", 2); char form = m.f["luz"][0][0]; for (int l : m.list("luz", 3, 16)) { for (auto& x : razerLight(form, s, l, f, rgb(c))) ask(m.hex("luz", 1), x.cls, x.cmd, x.size, x.a); if (form == 'x') break; } recall(key + L"color", c, false); recall(key + L"efecto", f, true); }
};
shared_ptr<Hid> razerOpen(const vector<wstring>& ps, const wstring& id, int port) {   // Windows no deja leer un ratón o un teclado, pero sí ajustarlo
#ifdef PRUEBA
    if (_wgetenv(L"OTROS")) return make_shared<Hid>(INVALID_HANDLE_VALUE);
#endif
    for (int pass = 0; pass < 2; pass++) for (auto& p : ps) if (usbId(p) == id && (pass || p.find(fmt(L"mi_%02x", port)) != wstring::npos)) { HANDLE h = CreateFileW(p.c_str(), 0, 3, 0, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, 0); if (h == INVALID_HANDLE_VALUE) continue; auto k = make_shared<Hid>(h); PHIDP_PREPARSED_DATA pp; if (HidD_GetPreparsedData(h, &pp)) { HidP_GetCaps(pp, &k->c); HidD_FreePreparsedData(pp); } if (k->c.FeatureReportByteLength == 91) return k; }
    return nullptr;
}
void razer(const vector<wstring>& ps, vector<ItemP>& r) {
#ifdef PRUEBA
    if (_wgetenv(L"OTROS")) for (int i = 0; i < 2; i++) { auto it = make_shared<Item>(); it->group = i ? G::Keyboard : G::Mouse; it->name = i ? L"Razer BlackWidow V4" : L"Razer Basilisk V3 Pro"; it->id = it->usb = i ? L"1532:0287" : L"1532:00aa"; it->info(L"Conexión", L"USB"); r.push_back(it); }
#endif
    for (auto& it : r) if ((it->group == G::Mouse || it->group == G::Keyboard) && it->usb.find(L"1532:") == 0) {
        auto m = razerModel(it->usb); if (!m.kind) continue; auto d = razerOpen(ps, it->usb, m.port); if (!d) continue; auto k = make_shared<Razer>(); k->d = d; k->m = m; k->key = it->usb + L"|"; it->group = m.kind == 'r' ? G::Mouse : G::Keyboard; it->note = wstring(UNTESTED) + L"Si usas Razer Synapse, puede volver a cambiar estos ajustes.";
        if (m.has("bat")) it->info(L"Batería", L"")->read = [k] { int id = k->m.hex("bat", 0), v = k->ask(id, 7, 0x80, 2)[1] * 100 / 255; bool on = k->ask(id, 7, 0x84, 2)[1]; return Val{v, fmt(L"%d %%%ls", v, on ? L", cargando" : L"")}; };
        if (m.has("dpi")) { auto c = it->add(L"Sensibilidad", Kind::Range); c->unit = L" DPI"; c->min = 100; c->max = min(12000, m.dec("dpi", 2)); c->step = 50; try { c->max = max(c->max, k->dpi()); } catch (Err&) {} c->read = [k] { return Val{k->dpi(), L""}; };
            c->write = [k](int v) { k->rest.until = 0; BYTE h = v >> 8, l = v; k->ask(k->m.hex("dpi", 0), 4, 5, 7, {1, h, l, h, l, 0, 0}); if (abs(k->dpi() - v) > 100) throw Err{L"El ratón no aceptó el cambio"}; }; }
        if (m.has("hz")) { auto c = it->add(L"Tasa de sondeo", Kind::Choice); c->unit = L" Hz"; c->opts = m.list("hz", 4, 10); c->read = [k] { return Val{k->rate(), L""}; }; c->write = [k](int v) { k->rate(v); }; }
        if (m.has("luz")) { vector<std::pair<int, const wchar_t*>> o = {{0, L"Apagadas"}, {1, L"Fija"}, {4, L"Espectro"}}; if (isupper(m.f["luz"][0][0])) o.erase(o.begin()); auto c = pick(it, L"Efecto de las luces", o); c->read = [k] { return Val{k->fx(), L""}; }; c->write = [k](int v) { k->light(v, k->color()); }; }
        if (m.has("bri")) { auto c = it->add(L"Brillo de las luces", Kind::Range); c->unit = L" %"; c->read = [k] { return Val{k->level(), L""}; }; c->write = [k](int v) { k->level(v); }; }
        if (m.has("luz")) { auto c = it->add(L"Color de las luces", Kind::Choice); c->val = -1; c->read = [k] { return Val{k->fx() == 1 ? k->color() : -1, L""}; }; c->write = [k](int v) { k->light(1, v); }; }
    }
}

// ---------- Ratones ASUS (ROG y TUF) ----------
struct AsusRat {                                   // cada orden se contesta; el aparato dice qué nivel de DPI está en uso
    Rest rest; shared_ptr<Hid> d; int slots = 4, step = 50; bool v2 = false;
    B ask(const B& a) { return rest.run([&] { B p(65); std::copy(a.begin(), a.end(), p.begin() + 1); HidD_FlushQueue(d->h); if (!d->io(true, p, 300)) throw Err{L"El ratón no responde"}; for (ULONGLONG end = GetTickCount64() + 400, n; (n = GetTickCount64()) < end;) { B r(65); if (!d->io(false, r, end - n)) break; if (r[1] == 0xFF && r[2] == 0xAA) throw Err{L"El ratón rechazó el cambio"}; if (r[1] == a[0] && r[2] == a[1]) return r; } throw Err{L"Está en reposo o apagado. Muévelo y vuelve a intentarlo"}; }); }
    int slot() { int i = ask({0x12, 0})[12]; if (i < 1 || i > slots) throw Err{L"El ratón no dice qué nivel usa"}; return i - 1; }
    static int at(const B& r, int i) { return r[5 + 2 * i] | r[6 + 2 * i] << 8; }
    int dpi() { int i = slot(); return (at(ask({0x12, 4}), i) + 1) * step; }
    int rate() { return 125 << min(3, at(ask({0x12, 4}), slots) & 7); }
    void put(int field, int v) { rest.until = 0; ask({0x51, 0x31, (BYTE)field, 0, (BYTE)v, (BYTE)(v >> 8)}); ask({0x50, 3}); }
};
void asusRat(const vector<wstring>& ps, vector<ItemP>& r) {
    static const struct { const wchar_t* id; int slots, step, max; } T[] = {{L"1816", 2, 50, 8200}, {L"1845", 2, 50, 12000}, {L"1846", 2, 50, 7200}, {L"1847", 2, 50, 5000}, {L"18b4", 2, 50, 7200}, {L"18cd", 2, 100, 12000}, {L"1877", 2, 100, 12000}, {L"18e1", 4, 50, 6200}, {L"18e3", 4, 100, 16000}, {L"18e5", 4, 100, 16000}, {L"1947", 4, 50, 16000}, {L"1949", 4, 50, 16000}, {L"1958", 4, 100, 16000}, {L"195c", 4, 100, 16000}, {L"195e", 4, 100, 16000}, {L"1960", 4, 100, 16000}, {L"1977", 4, 50, 19000}, {L"1979", 4, 50, 19000}, {L"1a03", 4, 50, 16000}, {L"1a66", 4, 50, 36000}, {L"1a68", 4, 50, 36000}, {L"1a88", 4, 50, 12000}, {L"1a92", 4, 50, 36000}, {L"1a9b", 4, 50, 8000}};
    for (auto& it : r) if (it->group == G::Mouse && it->usb.find(L"0b05:") == 0) for (auto& t : T) if (it->usb.substr(5) == t.id) {
        auto d = open(ps, it->usb.c_str(), 0xFF01, 1); if (!d || d->c.OutputReportByteLength != 65 || d->c.InputReportByteLength != 65) break; auto k = make_shared<AsusRat>(); k->d = d; k->slots = t.slots; k->step = t.step; it->note = wstring(UNTESTED) + L"Si usas Armoury Crate, puede volver a cambiar estos ajustes.";
        auto c = it->add(L"Sensibilidad", Kind::Range); c->unit = L" DPI"; c->min = 100; c->max = min(12000, t.max); c->step = max(50, t.step); try { c->max = max(c->max, k->dpi()); } catch (Err&) {} c->read = [k] { return Val{k->dpi(), L""}; }; c->write = [k](int v) { k->rest.until = 0; k->put(k->slot(), v / k->step - 1); if (abs(k->dpi() - v) > 100) throw Err{L"El ratón no aceptó el cambio"}; };
        c = it->add(L"Tasa de sondeo", Kind::Choice); c->unit = L" Hz"; c->opts = {125, 250, 500, 1000}; c->read = [k] { return Val{k->rate(), L""}; }; c->write = [k](int v) { int i = 0; while (125 << i < v) i++; k->put(k->slots, i); if (k->rate() != v) throw Err{L"El ratón no aceptó el cambio"}; }; break;
    }
}

// ---------- HyperX Pulsefire Haste: su luz NO se toca ----------
// Solo acepta color en un modo en el que deja de usar su propio DPI y el puntero va lentísimo. Pasó en la beta 11 (reporte 10) y también en OpenRGB (2283, 3233 y 4560). No volver a ponerla sin saber devolverle su DPI
void haste(const vector<wstring>&, vector<ItemP>& r) {
#ifdef PRUEBA
    if (_wgetenv(L"OTROS")) { auto m = make_shared<Item>(); m->group = G::Mouse; m->usb = L"0951:1727"; m->name = L"HyperX Pulsefire Haste"; r.push_back(m); }
#endif
    for (auto& it : r) if (it->group == G::Mouse && (it->usb == L"0951:1727" || it->usb == L"03f0:0f8f")) it->note = L"Dubhub no cambia la luz de este ratón: al hacerlo, el ratón deja de usar su propio DPI.";
}

// ---------- Teclados VIA (QMK): Keychron, Akko con cable, Epomaker y muchos más ----------
static wstring viaMiss;                            // para el informe: por qué un teclado VIA se quedó sin luces
struct Via {                                       // el teclado dice qué versión habla y qué canal de luz tiene
    Rest rest; shared_ptr<Hid> d; BYTE ch = 0;
    B ask(const B& a) { return rest.run([&] { B p(33); std::copy(a.begin(), a.end(), p.begin() + 1); HidD_FlushQueue(d->h); if (!d->io(true, p, 300)) throw Err{L"El teclado no responde"}; for (ULONGLONG end = GetTickCount64() + 300, n; (n = GetTickCount64()) < end;) { B r(33); if (!d->io(false, r, end - n)) break; if (r[1] == a[0] || r[1] == 0xFF) return B(r.begin() + 1, r.end()); } throw Err{L"El teclado no responde"}; }); }
    B get(BYTE id) { B r = ask({8, ch, id}); if (r[0] == 0xFF || r[1] != ch || r[2] != id) throw Err{L"El teclado no admite este ajuste"}; return r; }
    void put(BYTE id, BYTE a, BYTE b = 0) { rest.until = 0; if (ask({7, ch, id, a, b})[0] == 0xFF) throw Err{L"El teclado no admite este ajuste"}; }
    void keep() { ask({9, ch}); }
};
void via(const vector<wstring>& ps, vector<ItemP>& r) {
    for (auto& it : r) if (it->group == G::Keyboard && !it->usb.empty() && !it->get(L"Efecto de las luces")) {
#ifdef PRUEBA
        if (_wgetenv(L"OTROS")) break;
#endif
        auto d = open(ps, it->usb.c_str(), 0xFF60, 0x61); if (!d || d->c.OutputReportByteLength != 33 || d->c.InputReportByteLength != 33) continue; auto k = make_shared<Via>(); k->d = d;
        int ver = 0; auto log = [&](const wchar_t* w) { wstring l = it->usb + L": versión " + std::to_wstring(ver) + L", " + w + L"\n"; if (!has(viaMiss, l.c_str())) viaMiss += l; };
        try { B v = k->ask({1}); ver = v[0] == 1 ? v[1] << 8 | v[2] : -1; if (ver < 11 || ver > 64) { log(L"no la conocemos"); continue; } for (BYTE c : {3, 2, 5, 1}) if (!k->ch) { k->ch = c; try { k->get(1); } catch (Err&) { k->ch = 0; k->rest.until = 0; } } } catch (Err& e) { log(e.msg.c_str()); continue; } if (!k->ch) { log(L"sin canal de luces"); continue; }
        auto c = it->add(L"Brillo de las luces", Kind::Range); c->unit = L" %"; c->read = [k] { return Val{(k->get(1)[3] * 100 + 127) / 255, L""}; }; c->write = [k](int v) { k->put(1, (v * 255 + 50) / 100); }; it->save = [k] { k->keep(); }; if (k->ch != 2 && k->ch != 3) continue;
        c = pick(it, L"Efecto de las luces", {{0, L"Apagadas"}, {1, L"Fija"}}); c->read = [k] { int v = k->get(2)[3]; return Val{v > 1 ? -1 : v, L""}; }; c->write = [k](int v) { k->put(2, v); };
        c = it->add(L"Color de las luces", Kind::Choice); c->val = -1; c->read = [k] { B v = k->get(4); return Val{(v[3] * 360 / 256) * 1000 + v[4] * 100 / 255, L""}; }; c->write = [k](int v) { k->put(4, (v / 1000 * 256 + 180) / 360, v % 1000 * 255 / 100); };
    }
}

// ---------- Teclados NZXT Function 2 ----------
// Órdenes leídas en la captura pública de NZXT CAM con un Function 2 (OpenRGB, aviso 5593). Cada mensaje: 43, 80 más el largo, 0 y los datos.
// El teclado repite cada orden con E5 y luego contesta: 1 si la aceptó, o el valor que se le pidió.
B nzxtPack(const B& a) { B p(64); p[0] = 0x43; p[1] = 0x80 | (BYTE)a.size(); std::copy(a.begin(), a.end(), p.begin() + 3); return p; }
B nzxtColor(int c) { B a = {0x30, 0, 1, 0xFF, 0xFF, 0xFF, 0x5F, 0xFF, 0xFF, 0xFF, 0x7F, 0xFF, 0x6F, 0x27, 0x7E, 0xFB, 0x67, 0xFE, 0x7F, 0, 8, (BYTE)(c >> 16), (BYTE)(c >> 8), (BYTE)c}; return a; }   // en medio, un bit por tecla: todas
bool nzxtReply(const B& r) { return r.size() == 64 && r[0] == 0x43 && r[1] > 0x80 && r[1] < 0xC0 && !r[2]; }
struct Nzxt {
    Rest rest; shared_ptr<Hid> d; wstring key;
    int ask(const B& a) { return rest.run([&]() -> int {
        HidD_FlushQueue(d->h); B p = nzxtPack(a), r; if (!d->io(true, p, 300)) throw Err{L"El teclado no responde. Comprueba que está conectado"};
        for (ULONGLONG end = GetTickCount64() + 400, n; (n = GetTickCount64()) < end;) { r.assign(64, 0); if (!d->io(false, r, end - n)) break; if (nzxtReply(r)) return r[3]; } throw Err{L"El teclado no contestó"}; }); }
    void set(const B& a) { rest.until = 0; if (ask(a) != 1) throw Err{L"El teclado no aceptó el cambio"}; }
};
void nzxt(const vector<wstring>& ps, vector<ItemP>& r) {
    for (auto& it : r) if (it->usb == L"1e71:2131" || it->usb == L"1e71:2136" || it->usb == L"1e71:2137") {
        auto d = open(ps, it->usb.c_str(), 0xFFCA, 1); if (!d || d->c.OutputReportByteLength != 64 || d->c.InputReportByteLength != 64) continue; auto k = make_shared<Nzxt>(); k->d = d; k->key = it->usb + L"|";
        try { if (k->ask({0x40}) > 100) continue; } catch (Err&) { continue; }   // solo pregunta el brillo: si no contesta así, habla otro idioma y no se le manda nada
        it->note = wstring(it->usb == L"1e71:2131" ? UNTESTED : L"Órdenes vistas en otro teclado de la misma familia, que Dubhub aún no ha probado con este. ") + L"Si usas NZXT CAM, puede volver a cambiar las luces.";
        auto c = it->add(L"Brillo de las luces", Kind::Range); c->unit = L" %"; c->read = [k] { return Val{k->ask({0x40}), L""}; }; c->write = [k](int v) { k->set({0x41, (BYTE)max(0, min(100, v))}); };
        c = it->add(L"Color de las luces", Kind::Choice); c->val = -1; c->read = [k] { return Val{recall(k->key + L"color"), L""}; }; c->write = [k](int v) { k->set(nzxtColor(rgb(v))); k->set({0x39, 0}); recall(k->key + L"color", v, true); };
    }
}

// ---------- Teclados con chip EVision (varios Redragon y otras marcas) ----------
// Windows los llama «RGB Keyboard». Formato de OpenRGB y de dokutan/rgb_keyboard; leer la memoria (05), de la documentación de PeriHub, con respuestas reales de dos 320f:5000.
// Cada mensaje: 04, la suma de lo que va desde el byte 3, la orden, el largo, la posición y los datos. La respuesta repite orden y posición, y en el byte 7 un 0 dice que salió bien.
// Las luces son 8 bytes al principio: efecto, brillo, velocidad, dirección, arcoíris, rojo, verde y azul. Nunca se escribe en otra parte: detrás están las teclas.
B evisionPack(BYTE cmd, BYTE at = 0, const B& v = {}) { B p(64); p[0] = 4; p[3] = cmd; p[4] = (BYTE)v.size(); p[5] = at; std::copy(v.begin(), v.end(), p.begin() + 8); if (cmd == 5) p[4] = 8; int s = 0; for (int i = 3; i < 64; i++) s += p[i]; p[1] = s; p[2] = s >> 8; return p; }
bool evisionKnown(const wstring& id) { for (auto x : {L"320f:5000", L"320f:502a", L"320f:505b", L"320f:5064", L"320f:5078", L"320f:5084"}) if (id == x) return true; return false; }
struct Evision {
    shared_ptr<Hid> d; wstring key; BYTE led[8] = {}; ULONGLONG when = 0; Rest rest;
    B say(const B& q) {
        HidD_FlushQueue(d->h); B p = q; if (!d->io(true, p, 300)) throw Err{L"El teclado no responde. Comprueba que está conectado"};
        for (ULONGLONG end = GetTickCount64() + 400, n; (n = GetTickCount64()) < end;) { B r(64); if (!d->io(false, r, end - n)) break; if (r[0] == 4 && r[3] == q[3] && r[5] == q[5]) { if (r[7]) throw Err{L"El teclado no aceptó el cambio"}; return r; } } throw Err{L"El teclado no contestó"};
    }
    BYTE* look(bool now = false) {
        if (d && (now || !when || GetTickCount64() - when > 400)) rest.run([this] { B r = say(evisionPack(5)); if (r[4] != 8 || !r[8] || r[8] > 20 || r[9] > 5 || r[10] > 5) throw Err{L"No conozco las luces de este teclado"}; std::copy(r.begin() + 8, r.begin() + 16, led); when = GetTickCount64(); return 0; }); return led;
    }
    void set(BYTE at, const B& v) {                // solo si antes se dejó leer; al final se lee otra vez para saber si lo hizo
        rest.until = 0; look(true); say(evisionPack(1)); wstring bad; try { say(evisionPack(6, at, v)); } catch (Err& e) { bad = e.msg; } say(evisionPack(2)); if (!bad.empty()) throw Err{bad}; look(true); if (!std::equal(v.begin(), v.end(), led + at)) throw Err{L"El teclado no aceptó el cambio"};
    }
};
void evision(const vector<wstring>& ps, vector<ItemP>& r) {
#ifdef PRUEBA
    if (_wgetenv(L"EVISION")) { auto it = make_shared<Item>(); it->group = G::Keyboard; it->name = L"RGB Keyboard"; it->id = it->usb = L"320f:5000"; it->info(L"Conexión", L"Cable USB"); r.push_back(it); }
#endif
    for (auto& it : r) if (it->group == G::Keyboard && evisionKnown(it->usb)) {
        auto k = make_shared<Evision>(); k->key = it->usb + L"|";
#ifdef PRUEBA
        if (_wgetenv(L"EVISION")) { const BYTE v[] = {5, 4, 3, 0, 0, 0xFF, 0, 0x3F}; std::copy(v, v + 8, k->led); } else
#endif
        { k->d = open(ps, it->usb.c_str(), 0xFF1C, 0x92); if (!k->d || k->d->c.OutputReportByteLength != 64 || k->d->c.InputReportByteLength != 64) continue; try { k->look(); } catch (Err&) { continue; } }   // solo pregunta: si no contesta así, habla otro idioma y no se le manda nada
        it->note = L"Órdenes documentadas y vistas en otros teclados con este número, que Dubhub aún no ha probado con uno real. Los cambios se guardan en el teclado.";
        auto c = pick(it, L"Efecto de las luces", {{6, L"Fija"}, {5, L"Respirar"}, {4, L"Espectro"}, {2, L"Ola"}, {1, L"Ola corta"}, {12, L"Ola vertical"}, {3, L"Remolino"}, {13, L"Huracán"}, {10, L"Estrellas"}, {7, L"Al pulsar"}, {8, L"Ondas"}, {9, L"Línea al pulsar"}, {20, L"Color por tecla"}});
        c->read = [k] { return Val{k->look()[0], L""}; }; c->write = [k](int v) { k->set(0, {(BYTE)v}); };
        c = it->add(L"Color de las luces", Kind::Choice); c->val = -1; c->read = [k] { auto l = k->look(); int v = recall(k->key + L"color"); return Val{!l[4] && v >= 0 && rgb(v) == (l[5] << 16 | l[6] << 8 | l[7]) ? v : -1, L""}; };
        c->write = [k](int v) { int q = rgb(v); k->set(4, {0, (BYTE)(q >> 16), (BYTE)(q >> 8), (BYTE)q}); recall(k->key + L"color", v, true); };
        c = it->add(L"Brillo de las luces", Kind::Range); c->max = 4; c->read = [k] { return Val{min<int>(4, k->look()[1]), L""}; }; c->write = [k](int v) { k->set(1, {(BYTE)max(0, min(4, v))}); };   // con sus teclas puede llegar a 5: se muestra como el máximo
        c = it->add(L"Velocidad de las luces", Kind::Range); c->min = 1; c->max = 6; c->read = [k] { return Val{6 - k->look()[2], L""}; }; c->write = [k](int v) { k->set(2, {(BYTE)(6 - max(1, min(6, v)))}); };   // el teclado cuenta al revés
        c = it->add(L"Arcoíris", Kind::Toggle); c->read = [k] { return Val{!!k->look()[4], L""}; }; c->write = [k](int v) { k->set(4, {(BYTE)!!v}); };
    }
}

// ---------- Luces con el estándar HID LampArray ----------
// Lo usa la Iluminación dinámica de Windows: una sola forma de hablar para cualquier marca que lo admita.
struct Lamps {
    shared_ptr<Hid> d; PHIDP_PREPARSED_DATA pp = 0; int last = 0; wstring key; ~Lamps() { if (pp) HidD_FreePreparsedData(pp); }
    bool find(USAGE u, HIDP_VALUE_CAPS& c) const { USHORT n = 1; return HidP_GetSpecificValueCaps(HidP_Feature, 0x59, 0, u, &c, &n, pp) == HIDP_STATUS_SUCCESS && n; }
    B report(USAGE first, const vector<std::pair<USAGE, int>>& v) const { HIDP_VALUE_CAPS c; if (!find(first, c)) throw Err{L"Las luces no admiten el cambio"}; B b(d->c.FeatureReportByteLength); b[0] = c.ReportID; for (auto& x : v) if (HidP_SetUsageValue(HidP_Feature, 0x59, c.LinkCollection, x.first, x.second, pp, (PCHAR)b.data(), b.size()) != HIDP_STATUS_SUCCESS) throw Err{L"Las luces no admiten el cambio"}; return b; }
    void put(B b) { if (!HidD_SetFeature(d->h, b.data(), b.size())) throw Err{L"Otra app está usando las luces"}; }
    void paint(int fx, int c) { put(report(0x71, {{0x71, fx == 2}})); if (fx != 2) { int q = fx ? rgb(c) : 0; put(report(0x61, {{0x55, 1}, {0x61, 0}, {0x62, last}, {0x51, q >> 16}, {0x52, q >> 8 & 255}, {0x53, q & 255}, {0x54, 255}})); } recall(key + L"color", c, false); recall(key + L"efecto", fx, true); }
};
void lamps(const vector<wstring>& ps, vector<ItemP>& r) {
#ifdef PRUEBA
    if (_wgetenv(L"OTROS")) return;
#endif
    vector<wstring> ids; for (auto& p : ps) { auto i = usbId(p); if (!i.empty() && std::find(ids.begin(), ids.end(), i) == ids.end()) ids.push_back(i); }
    for (auto& id : ids) {
        ItemP it; bool lit = false; for (auto& i : r) if (i->usb == id || i->hid == id) { if (!it) it = i; for (auto& c : i->ctls) lit |= has(c->name, L"luces") || has(c->name, L"Luz") || c->name == L"Efecto"; } if (!it || lit) continue; auto d = open(ps, id.c_str(), 0x59, 1); if (!d) continue; auto k = make_shared<Lamps>(); k->d = d; k->key = id + L"|"; HIDP_VALUE_CAPS c; if (!HidD_GetPreparsedData(d->h, &k->pp) || !k->find(3, c)) continue;
        B b(d->c.FeatureReportByteLength); b[0] = c.ReportID; ULONG n = 0; if (!HidD_GetFeature(d->h, b.data(), b.size()) || HidP_GetUsageValue(HidP_Feature, 0x59, c.LinkCollection, 3, &n, k->pp, (PCHAR)b.data(), b.size()) != HIDP_STATUS_SUCCESS || !n || n > 4096) continue; k->last = n - 1;
        auto q = pick(it, L"Efecto de las luces", {{0, L"Apagadas"}, {1, L"Fija"}, {2, L"Las del aparato"}}); q->read = [k] { return Val{recall(k->key + L"efecto"), L""}; }; auto col = [k] { int v = recall(k->key + L"color"); return v < 0 ? 210100 : v; }; q->write = [k, col](int v) { k->paint(v, col()); };
        q = it->add(L"Color de las luces", Kind::Choice); q->val = -1; q->read = [k, col] { return Val{recall(k->key + L"efecto") == 1 ? col() : -1, L""}; }; q->write = [k](int v) { k->paint(1, v); }; if (it->note.empty()) it->note = L"Si la Iluminación dinámica de Windows está activada, puede volver a cambiar estas luces.";
    }
}

// ---------- Luces de las laptops Lenovo Legion (Spectrum) ----------
// Mensajes de 960 bytes documentados por Lenovo Legion Toolkit (GPL-3.0): 7, orden, C0, 03 y los datos. Solo brillo y logo; los perfiles de color guardados no se tocan.
B legionPack(BYTE op, int v) { B p(960); p[0] = 7; p[1] = op; p[2] = 0xC0; p[3] = 3; if (v >= 0) p[4] = v; return p; }
struct Legion {
    Rest rest; std::function<bool(B&)> put, get;
    int ask(BYTE op) { return rest.run([&]() -> int { B p = legionPack(op, -1); if (!put(p)) throw Err{L"El teclado no responde"}; B r(960); r[0] = 7; if (!get(r) || r[1] != op) throw Err{L"El teclado no contestó"}; return r[4]; }); }
    void set(BYTE op, BYTE back, int v) { rest.until = 0; B p = legionPack(op, v); if (!put(p)) throw Err{L"El teclado no aceptó el cambio"}; Sleep(30); if (ask(back) != v) throw Err{L"El teclado no aceptó el cambio. Si usas Lenovo Vantage o Legion Toolkit, ciérralo"}; }
};
bool legionLights(const ItemP& it, shared_ptr<Legion> k) {
    try { if (k->ask(0xD1)) return false; } catch (Err&) { return false; } int v = -1, l = -1; try { v = k->ask(0xCD); } catch (Err&) { k->rest.until = 0; } try { l = k->ask(0xA5); } catch (Err&) { k->rest.until = 0; }
    if (v >= 0 && v <= 9) { auto c = it->add(L"Brillo de las luces", Kind::Range); c->max = 9; c->val = v; c->read = [k] { return Val{k->ask(0xCD), L""}; }; c->write = [k](int x) { k->set(0xCE, 0xCD, x); }; }
    if (l == 0 || l == 1) { auto c = it->add(L"Luces del logo", Kind::Toggle); c->val = l; c->read = [k] { return Val{k->ask(0xA5) == 1, L""}; }; c->write = [k](int x) { k->set(0xA6, 0xA5, x); }; }
    return (v >= 0 && v <= 9) || l == 0 || l == 1;
}
void spectrum(const vector<wstring>& ps, vector<ItemP>& r) {
#ifdef PRUEBA
    if (_wgetenv(L"LEGION")) { auto it = make_shared<Item>(); it->group = G::Keyboard; it->name = L"ITE Device(8258)"; it->id = it->usb = L"048d:c980"; r.push_back(it); }
#endif
    if (!isLaptop()) return; for (auto& it : r) if (it->group == G::Keyboard && it->usb.find(L"048d:c9") == 0) {
        auto k = make_shared<Legion>();
#ifdef PRUEBA
        if (_wgetenv(L"LEGION")) { static BYTE mem[256]; static BYTE op; k->put = [](B& b) { op = b[1]; if (op == 0xCE) mem[0xCD] = b[4]; if (op == 0xA6) mem[0xA5] = b[4]; return true; }; k->get = [](B& b) { b[1] = op; b[4] = mem[op]; return true; }; } else
#endif
        { shared_ptr<Hid> d; for (auto& p : ps) if (!d && usbId(p) == it->usb) for (USHORT u : {7, 0xCC, 0x10}) if (!d) { auto h = open({p}, it->usb.c_str(), 0xFF89, u); if (h && h->c.FeatureReportByteLength == 960) d = h; } if (!d) continue; k->put = [d](B& b) { return !!HidD_SetFeature(d->h, b.data(), b.size()); }; k->get = [d](B& b) { return !!HidD_GetFeature(d->h, b.data(), b.size()); }; }
        if (legionLights(it, k)) { it->name = L"Teclado de la laptop"; it->built = true; it->note = L"Órdenes documentadas para las Lenovo Legion con luz por tecla, que Dubhub aún no ha probado con una real. Si Lenovo Vantage está abierto, puede volver a cambiarlas."; return; }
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
    wstring s, b = motherboard(); for (auto& i : items) if (i->group == G::Pc) { s += L"Laptop: " + i->name + L"\n"; for (auto n : {L"Batería", L"Salud de la batería", L"Cargas completas"}) if (auto c = i->get(n)) s += wstring(n) + L": " + (c->err.empty() ? c->text : c->err) + L"\n"; } if (!b.empty()) s += L"Placa base: " + b + L"\n";
    for (auto& i : items) if (i->group == G::Gpu) { wstring c, m = gpuMaker(i->id, &c); s += L"Tarjeta gráfica: " + (m.empty() ? L"" : m + L" ") + i->name + (c.empty() ? L"" : L"  " + c) + L"\n"; } else if (i->group != G::Warn) if (auto c = i->get(L"Modelo")) { wstring t = c->text; try { if (c->read) t = c->read().text; } catch (Err& e) { t = L"sin leer, " + e.msg; } s += i->name + L": " + t + L"\n"; if (i->usb == L"3151:4011" && !akkoLast.empty()) s += L"Estado del receptor Akko: " + akkoLast + L"\n"; }
    if (!viaMiss.empty()) s += L"Teclados VIA sin luces:\n" + viaMiss;
    if (auto t = logitechStory(); !t.empty()) s += L"Luces Logitech:\n" + t;
    DISPLAY_DEVICEW d, m; d.cb = m.cb = sizeof d; for (DWORD i = 0; EnumDisplayDevicesW(0, i, &d, 0); i++, d.cb = sizeof d) for (DWORD k = 0; EnumDisplayDevicesW(d.DeviceName, k, &m, 0); k++, m.cb = sizeof m) { wstring q = m.DeviceID; if (q.find(L"MONITOR\\") == 0) { q = L"Código de pantalla: " + q.substr(8, q.find(L'\\', 8) - 8) + L"\n"; if (!has(s, q.c_str())) s += q; } } return s;
}
shared_ptr<Hid> openHid(const vector<wstring>& ps, const wchar_t* id, USHORT page, USHORT usage, DWORD mode) { return open(ps, id, page, usage, mode); }
void akkoPicture(const vector<DWORD>& px, int slot, std::function<void(int)> step) { akkoShow(px, slot, step); }
int akkoSlot(int usage) { for (int i = 0; i < 128; i++) if (usage && AKKO_MAP[i] == usage) return i; return -1; }
void akkoKeys(const vector<int>& rgb, std::function<void(int)> step) { akkoAlone([&](AkkoCable& k) { k.keys(rgb, step); }); }
void brands(const vector<wstring>& ps, vector<ItemP>& r) { for (auto f : {a30, headsets, batteries, akko, akkoCable, razer, asusRat, haste, nzxt, evision, via, spectrum, lamps, aura}) try { f(ps, r); } catch (Err&) {} }
#ifdef PRUEBA
void checkWire(std::function<void(const char*, bool)> t); void checkHeadsets(std::function<void(const char*, bool)> t);
int checkBrands(const wchar_t* out) {              // los mensajes, byte a byte, sin tocar ningún aparato
    FILE* f = _wfopen(out, L"ab"); int bad = 0, was[9]; for (int i = 0; i < 9; i++) was[i] = brandMem[i]; auto t = [&](const char* n, bool ok) { bad += !ok; fprintf(f, "%s %s\n", ok ? "bien " : "FALLO", n); };
    B a = a30Out(14, 1, {0x81, 0, 0, 0, 0, 0}, 271), w = {0xF2, 0, 1, 0x1E, 0x0C, 0x82, 0x40, 0, 0, 0xF2, 0, 9, 0, 0, 0, 0, 14, 0x11, 0x81}; t("A30 orden", a.size() == 271 && std::equal(w.begin(), w.end(), a.begin()));
    A30 k; B n(271); n[0] = 0xF2; n[3] = 0x0C; n[4] = 0x1E; n[11] = 6; n[16] = 2; n[18] = 63; n[19] = 60; n[20] = 1; k.take(n); t("A30 bateria", k.bat == 63 && k.charge == 1); n[17] = 0x11; n[18] = 9; k.take(n); t("A30 ignora respuestas ajenas", k.bat == 63); n[11] = 250; n[17] = 0; k.take(n); n.resize(10); k.take(n); t("A30 mensaje roto", true);
    n.assign(271, 0); n[0] = 0xF2; n[3] = 0x0C; n[4] = 0x1E; n[11] = 8; n[16] = 8; n[18] = 2; n[19] = 0; n[20] = 10; n[21] = 1; n[22] = 50; k.take(n); t("A30 escucharte", k.side == 50); checkBatteries(t);
    auto p = akkoPack({0xF7}, false); t("Akko suma corta", p.size() == 65 && p[1] == 0xF7 && p[8] == 0x08); p = akkoPack({7, 1, 4, 4, 7, 255, 0, 0}, true); t("Akko suma de luces", p[9] == 0xFF - ((7 + 1 + 4 + 4 + 7 + 255) & 255)); t("Akko orden de colores", akkoSwap(69) && akkoSwap(606) && akkoSwap(4397) && !akkoSwap(946) && !akkoSwap(1173));
    { SYSTEMTIME h = {}; h.wYear = 2026; h.wMonth = 12; h.wDay = 30; h.wHour = 23; h.wMinute = 5; h.wSecond = 9; auto q = akkoClock(h); t("Akko hora byte a byte", q.size() == 65 && B(q.begin(), q.begin() + 16) == B({0, 0x28, 0, 0, 0, 0, 0, 0, 0xD7, 7, 0xEA, 12, 30, 23, 5, 9}) && std::all_of(q.begin() + 16, q.end(), [](BYTE b) { return !b; }));
        // teclado de mentira: guarda lo que recibe y entrega primero la respuesta de antes
        int id = 1923, stale = 1; bool dead = false; vector<B> got; B ans(65); AkkoCable k; k.put = [&](B& b) { if (dead) return false; got.push_back(b); stale = 1; return true; }; k.get = [&](B& b) { if (dead) return false; b.assign(65, 0); if (stale-- > 0) b[1] = 0x87; else b[1] = 0x8F, b[2] = id & 255, b[3] = id >> 8; return true; };
        k.id = k.who(); t("Akko por cable dice su numero", k.id == 1923); got.clear(); k.clock(); t("Akko pone la hora una vez", got.size() == 2 && got[0][1] == 0x8F && got[1][1] == 0x28 && (got[1][9] << 8 | got[1][10]) >= 2024 && got[1][11] >= 1 && got[1][11] <= 12);
        auto fails = [&] { got.clear(); bool e = false; try { k.clock(); } catch (Err&) { e = true; } for (auto& x : got) e &= x[1] != 0x28; return e; }; id = 2730; t("Akko: si ahora es otro teclado, no se le manda", fails()); k.id = 2730; t("Akko: otro modelo, no se le manda", fails()); id = k.id = 1923; dead = true; t("Akko desconectado: avisa", fails() && !k.who()); dead = false; k.get = [&](B& b) { b = akkoPack({0x8F}, false); b[4] = 0xFF; return true; }; t("Akko que rechaza la pregunta: sin numero", !k.who());
        t("Akko: solo los 5098B", akkoHasClock(1923) && akkoHasClock(2254) && !akkoHasClock(1195) && !akkoHasClock(0)); }
    { // un color por tecla y las demás luces del 5098B, con un teclado de mentira que guarda lo que recibe
      akkoHaste = 200; vector<int> c(128); for (int i = 0; i < 128; i++) c[i] = (i + 1) << 16 | (200 - i) << 8 | (i ^ 0x55); auto pk = akkoPaint(c); bool ok = pk.size() == 7; for (int p = 0; p < 7 && ok; p++) { int s = 0; for (int i = 1; i < 8; i++) s += pk[p][i]; ok = pk[p].size() == 65 && B(pk[p].begin(), pk[p].begin() + 8) == B({0, 0x0C, 0, 0x80, 1, (BYTE)p, 0, 0}) && pk[p][8] == 0xFF - (s & 0xFF); } t("teclas Akko: cabecera y suma", ok);
      auto at = [&](int i) { return pk[i / 56][9 + i % 56]; }; t("teclas Akko: cada color en su lugar", at(0) == 1 && at(1) == 200 && at(2) == 0x55 && at(106 * 3) == 107 && at(106 * 3 + 1) == 94 && !at(11 * 3) && !at(11 * 3 + 1) && !at(120 * 3) && !at(391));
      std::map<int, int> seen; for (int u = 1; u < 256; u++) if (int s = akkoSlot(u); s >= 0) seen[s]++; t("teclas Akko: 98 lugares sin repetir", seen.size() == 98 && akkoSlot(41) == 0 && akkoSlot(88) == 106 && akkoSlot(240) == 71 && akkoSlot(0) == -1 && akkoSlot(101) == -1);
      BYTE led[7] = {1, 2, 3, 8, 255, 0, 0}, side[7] = {1, 1, 4, 8, 0, 0, 255}; int id = 1923, cut = -1, last = -1; bool deaf = false; BYTE op = 0; vector<B> got; auto w = make_shared<AkkoCable>(); w->id = 1923; w->put = [&](B& b) { op = b[1]; if (op == 0x0C && b[5] == cut) return false; if (op < 0x80) got.push_back(b); if (!deaf && op == 7) std::copy(b.begin() + 2, b.begin() + 9, led); if (!deaf && op == 8) std::copy(b.begin() + 2, b.begin() + 9, side); return true; }; w->get = [&](B& b) { b.assign(65, 0); b[1] = op; if (op == 0x8F) b[2] = id & 255, b[3] = id >> 8; if (op == 0x87) std::copy(led, led + 7, b.begin() + 2); if (op == 0x88) std::copy(side, side + 7, b.begin() + 2); return true; };
      w->keys(c, [&](int p) { last = p; }); t("teclas Akko: siete mensajes y luego el efecto", got.size() == 8 && got[6] == pk[6] && B(got[7].begin() + 1, got[7].begin() + 9) == B({7, 13, 2, 3, 0, 0, 200, 200}) && led[0] == 13 && last == 100); got.clear(); w->keys(c, [](int) {}); t("teclas Akko: si ya se ven no repite el efecto", got.size() == 7);
      auto falls = [&](const vector<int>& v) { got.clear(); try { w->keys(v, [](int) {}); } catch (Err&) { return true; } return false; }; cut = 3; t("teclas Akko: si se corta lo dice", falls(c) && got.size() == 3); cut = -1; t("teclas Akko: faltan colores, no manda nada", falls({1, 2}) && got.empty()); id = 2254; t("teclas Akko: si ahora es otro, no manda nada", falls(c) && got.empty()); w->id = 2254; t("teclas Akko: el alemán no tiene mapa", falls(c) && got.empty()); w->id = id = 1923; akkoHaste = 1;
      recall(AKKO_WHO, 1923, false); auto it = make_shared<Item>(); auto k = make_shared<Akko>(); k->wire = w; akkoLights(it, k); akkoEdges(it, k); auto e = it->get(L"Efecto de las luces"), y = it->get(L"Dirección de las luces"), m = it->get(L"Luces laterales"), co = it->get(L"Color de las luces"); t("Akko: efectos completos", e && e->opts.size() == 19 && e->opts == vector<int>({1, 2, 3, 4, 5, 6, 7, 8, 17, 18, 9, 10, 11, 12, 14, 15, 16, 19, 13}) && e->opts.size() == e->names.size());
      e->val = 13; t("Akko: con tus teclas no pide color ni sentido", !co->show() && !y->show() && !it->get(L"Arcoíris")->show()); got.clear(); e->write(4); e->val = 4; t("Akko: al salir de tus teclas vuelve el color", got.size() == 1 && got[0][2] == 4 && got[0][5] == 8 && co->show()); t("Akko: la ola tiene cuatro sentidos", y->show() && y->opts.size() == 4); got.clear(); y->write(2); y->val = 2; t("Akko: sentido", got.size() == 1 && got[0][5] == 0x28 && y->read().v == 2 && !k->rainbow()); got.clear(); it->get(L"Arcoíris")->write(1); t("Akko: el arcoíris respeta el sentido", got[0][5] == 0x27 && k->rainbow()); e->write(7); e->val = 7; t("Akko: otro efecto, otros sentidos", y->show() && y->opts.size() == 2 && !y->val && !y->read().v); got.clear(); y->write(3); t("Akko: un sentido que no existe no se manda", got[0][5] >> 4 == 0);
      got.clear(); m->write(3); m->val = 3; t("lados: espectro como el controlador oficial", got.size() == 1 && B(got[0].begin() + 1, got[0].begin() + 6) == B({8, 3, 1, 4, 8}) && !it->get(L"Color de las luces laterales")->show() && it->get(L"Velocidad de las luces laterales")->show()); got.clear(); m->write(1); m->val = 1; it->get(L"Color de las luces laterales")->write(0); t("lados: blanco y color fijo", got.back()[5] == 8 && got.back()[6] == 0xFA && got.back()[8] == 0xFA && m->read().v == 1 && !it->get(L"Velocidad de las luces laterales")->show()); { int s = 0; for (int i = 1; i < 9; i++) s += got.back()[i]; t("lados: suma", got.back()[9] == 0xFF - (s & 0xFF)); } deaf = true; bool said = false; try { m->write(4); } catch (Err&) { said = true; } t("lados: si no lo acepta lo dice", said); deaf = false;
      led[0] = 2; akkoEpoch++; t("Akko: si cambió por otro lado, se vuelve a preguntar", e->read().v == 2); akkoBusy = true; akkoEpoch++; said = false; try { e->read(); } catch (Err&) { said = true; } akkoBusy = false; t("Akko: durante un envío nadie más le habla", said); recall(AKKO_WHO, -1, false); auto j = make_shared<Item>(); akkoLights(j, make_shared<Akko>()); t("Akko: otros modelos siguen igual", j->get(L"Efecto de las luces")->opts.size() == 10 && !j->get(L"Dirección de las luces")->show()); forget(AKKO_WHO); forget(L"akko|lados"); }
    { vector<ItemP> r; auto i = make_shared<Item>(); i->group = G::Mouse; i->usb = L"0951:1727"; r.push_back(i); haste({}, r); t("al Haste no se le manda nada", i->ctls.empty()); }
    { vector<DWORD> px(172 * 320); for (size_t i = 0; i < px.size(); i++) px[i] = 0xFF000000 | (DWORD)(i * 2654435761u >> 8); B d = akkoPixels(px); t("imagen Akko: columna a columna, byte alto primero", d.size() == 110080 && (DWORD)(d[2] << 8 | d[3]) == ((px[172] >> 19 & 31) << 11 | (px[172] >> 10 & 63) << 5 | (px[172] >> 3 & 31)));
      B a = akkoAnnounce(2, d.size()), w = {0, 0xA5, 2, 1, 0, 0, 0xAE, 0, 0xFF - ((0xA5 + 2 + 1 + 0xAE) & 255), 0, 0, 172, 64, 0, 0, 0, 1, 1, 0}; t("imagen Akko: anuncio", a.size() == 65 && std::equal(w.begin(), w.end(), a.begin()));
      AkkoCable k; k.id = 1923; int asks = 0, pages = 0, fail = -1, last = -1; bool order = true, no = false; B got, was; k.put = [&](B& b) { was = b; if (b[1] == 0x25) { if (pages == fail) return false; order &= (b[5] | b[6] << 8) == pages && b[2] == 4; pages++; got.insert(got.end(), b.begin() + 9, b.begin() + 9 + b[7]); } if (b[1] == 0xA5) asks++; return true; }; k.get = [&](B& b) { b[1] = was[1]; if (was[1] == 0x8F) b[2] = 1923 & 255, b[3] = 1923 >> 8; if (was[1] == 0xA5) b[2] = !no && asks > 2; return true; };
      k.picture(d, 4, [&](int p) { last = p; }); t("imagen Akko: llega entera y en orden", got == d && order && pages == 1966 && asks == 3 && last == 100); auto falls = [&](int slot) { try { k.picture(d, slot, [](int) {}); } catch (Err&) { return true; } return false; };
      pages = 0; fail = 7; t("imagen Akko: si se corta lo dice", falls(4) && pages == 7); pages = 0; fail = -1; t("imagen Akko: solo cinco espacios", falls(5) && falls(-1) && !pages); no = true; t("imagen Akko: sin permiso no manda nada", falls(0) && !pages); no = false; k.id = 1055; t("imagen Akko: otro teclado no recibe nada", falls(0) && !pages);
      bool lone = false; try { akkoPicture(px, 0, [](int) {}); } catch (Err&) { lone = true; } t("imagen Akko: sin cable lo dice", lone || _wgetenv(L"RELOJ")); }
    { auto k = make_shared<Legion>(); BYTE mem[256] = {}; mem[0xCD] = 5; mem[0xA5] = 1; BYTE op = 0; int sets = 0; bool deaf = false; B sent; k->put = [&](B& b) { op = b[1]; if (op == 0xCE || op == 0xA6) { sets++; sent = b; if (!deaf) mem[op == 0xCE ? 0xCD : 0xA5] = b[4]; } return true; }; k->get = [&](B& b) { b[1] = op; b[4] = mem[op]; return true; };
      Item i; auto it = make_shared<Item>(); t("Legion: aparecen brillo y logo", legionLights(it, k) && it->ctls.size() == 2 && !sets && it->ctls[0]->val == 5 && it->ctls[1]->val == 1); it->ctls[0]->write(9); B w = {7, 0xCE, 0xC0, 3, 9, 0}; t("Legion: brillo", sent.size() == 960 && std::equal(w.begin(), w.end(), sent.begin()) && it->ctls[0]->read().v == 9); it->ctls[1]->write(0); t("Legion: logo", sent[1] == 0xA6 && !sent[4] && !it->ctls[1]->read().v);
      deaf = true; bool said = false; try { it->ctls[0]->write(3); } catch (Err&) { said = true; } t("Legion: si no lo acepta lo dice", said); mem[0xD1] = 1; auto j = make_shared<Item>(); t("Legion: si no es compatible no aparece", !legionLights(j, k) && j->ctls.empty()); }
    { wstring m = modelsText({}); const wchar_t* q = L"Código de pantalla: "; bool one = true; for (size_t i = m.find(q); i != wstring::npos; i = m.find(q, i + 1)) one &= m.find(m.substr(i, m.find(L'\n', i) + 1 - i), i + 1) == wstring::npos; t("codigos de pantalla sin repetir", one); }
    t("modelo Akko por su numero", boardModel(69) == L"Akko 3098B" && boardModel(606) == L"Akko ACR75 v2" && boardModel(6).empty()); t("placa base", !motherboard().empty());
    t("colores", rgb(345100) == 0xFF003F && rgb(0) == 0xFFFFFF && rgb(130100) == 0x00FF2A);
    auto l = auraPackets({0, 1, 2, 3}, 1, 1, 0x102030); t("AURA orden", l.size() == 10 && l[0][1] == 0x52 && l[1][1] == 0x35 && l[1][2] == 0 && l[1][5] == 1 && l[2][3] == 1 && l[2][5] == 0x10 && l[9][1] == 0x3F && l[9][2] == 0x55); t("AURA tercera tira", l[7][2] == 3 && l[8][3] == 8 && l[8][14] == 0x10 && l[8][16] == 0x30 && !l[8][13]); t("AURA sin canales", auraGuess(1, 3, "AULA3-6K75-0207") == vector<int>({0, 1, 2, 3}) && auraGuess(1, 2, "AULA3-AR32-0207") == vector<int>({2, 0, 1}) && auraGuess(0, 2, "") == vector<int>({0, 1}));
    { auto z = razerPack(0x1F, 4, 0x85, 7, {0}); t("Razer leer DPI", z.size() == 91 && !z[0] && z[2] == 0x1F && z[6] == 7 && z[7] == 4 && z[8] == 0x85 && z[89] == (7 ^ 4 ^ 0x85) && !z[90]); z = razerPack(0x1F, 4, 5, 7, {1, 6, 0x40, 6, 0x40, 0, 0}); t("Razer poner DPI", z[9] == 1 && z[10] == 6 && z[11] == 0x40 && z[89] == (7 ^ 4 ^ 5 ^ 1)); }
    { auto m = razerModel(L"1532:00a5"); t("Razer Viper V2 Pro en la tabla", m.kind == 'r' && m.hex("dpi", 0) == 0x1F && m.dec("dpi", 1) == 0 && m.list("hz", 4, 10) == vector<int>({125, 500, 1000}) && m.has("bat") && !m.has("luz")); t("Razer desconocido: nada", !razerModel(L"1532:ffff").kind && !razerModel(L"046d:00a5").kind); m = razerModel(L"1532:0099"); t("Razer Basilisk V3", m.port == 3 && m.f["luz"][0] == "E" && m.list("luz", 3, 16) == vector<int>({0}));
        auto e = razerLight('e', 1, 5, 1, 0x112233); t("Razer luz fija", e.size() == 1 && e[0].cls == 15 && e[0].cmd == 2 && e[0].size == 9 && e[0].a == B({1, 5, 1, 0, 0, 1, 0x11, 0x22, 0x33})); t("Razer luz clasica", razerLight('c', 1, 4, 1, 0).size() == 3 && razerLight('c', 1, 4, 0, 0).size() == 1 && razerLight('c', 1, 4, 4, 0)[1].a[2] == 4); t("Razer luz de matriz", razerLight('x', 1, 5, 1, 0xFF)[0].a == B({6, 0, 0, 0xFF}) && razerLight('m', 1, 5, 4, 0)[0].size == 3);
        HMODULE h = GetModuleHandleW(0); HRSRC q = FindResourceW(h, MAKEINTRESOURCEW(42), (LPCWSTR)RT_RCDATA); std::string all((const char*)LockResource(LoadResource(h, q)), SizeofResource(h, q)); int n = 0, bien = 0; for (auto& l : RazerModel::part(all, '\n')) { if (l.size() < 5 || l[0] == '#') continue; n++; auto x = razerModel(L"1532:" + wstring(l.begin(), l.begin() + 4)); bool ok = (x.kind == 'r' || x.kind == 't') && !x.f.empty() && x.port < 4; for (auto& y : x.f) ok &= y.second.size() == (y.first == "dpi" ? 3u : y.first == "hz" ? 5u : y.first == "bat" ? 1u : 4u); bien += ok; } fprintf(f, "  %d modelos Razer\n", n); t("tabla Razer completa", n > 150 && n == bien); }
    { recall(L"prueba|x", 7, false); t("recuerda por aparato", recall(L"prueba|x") == 7 && recall(L"otro|x") == -1); }
    { B b(65); b[5] = 0x0F; b[7] = 0x1F; b[13] = 3; t("ASUS niveles de DPI", (AsusRat::at(b, 0) + 1) * 100 == 1600 && (AsusRat::at(b, 1) + 1) * 50 == 1600 && AsusRat::at(b, 4) == 3); }
    { auto hex = [](const char* s) { B b; for (; *s; s += 2) b.push_back((BYTE)strtol(std::string(s, 2).c_str(), 0, 16)); b.resize(64); return b; };   // los mensajes de la captura, tal cual
        t("NZXT rojo como NZXT CAM", nzxtPack(nzxtColor(0xFF0000)) == hex("439800300001ffffff5fffffff7fff6f277efb67fe7f0008ff0000")); t("NZXT azul como NZXT CAM", nzxtPack(nzxtColor(0x0000FF)) == hex("439800300001ffffff5fffffff7fff6f277efb67fe7f00080000ff"));
        t("NZXT brillo como NZXT CAM", nzxtPack({0x41, 0x5B}) == hex("438200415b") && nzxtPack({0x40}) == hex("43810040") && nzxtPack({0x39, 0}) == hex("43820039")); t("NZXT distingue el eco de la respuesta", !nzxtReply(hex("43e500415b")) && nzxtReply(hex("4381005b")) && hex("4381005b")[3] == 91 && !nzxtReply(hex("0181005b")) && !nzxtReply(B(3)));
        vector<ItemP> r; auto i = make_shared<Item>(); i->group = G::Keyboard; i->usb = L"1e71:2136"; r.push_back(i); nzxt({}, r); t("NZXT sin su canal no se toca", i->ctls.empty());
        // teclado de mentira: repite la orden con E5 y luego contesta, como en la captura
        wstring n = fmt(L"\\\\.\\pipe\\DubhubPrueba%d", (int)GetCurrentProcessId()); HANDLE a = CreateNamedPipeW(n.c_str(), PIPE_ACCESS_DUPLEX, PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE, 1, 4096, 4096, 0, 0), z = CreateFileW(n.c_str(), GENERIC_READ | GENERIC_WRITE, 0, 0, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, 0);
        if (a == INVALID_HANDLE_VALUE || z == INVALID_HANDLE_VALUE) t("NZXT teclado de mentira", false); else { int bri = 70, color = -1; bool kept = false, no = false, mute = false;
            std::thread w([&] { B q(64); for (DWORD k; ReadFile(a, q.data(), 64, &k, 0) && k == 64;) { if (mute) continue; B e = q, o(64); e[1] = 0xE5; WriteFile(a, e.data(), 64, &k, 0); o[0] = 0x43; o[1] = 0x81; o[3] = !no; if (q[3] == 0x40) o[3] = bri; else if (!no && q[3] == 0x41) bri = q[4]; else if (!no && q[3] == 0x30) color = q[24] << 16 | q[25] << 8 | q[26]; else if (q[3] == 0x39) kept = true; WriteFile(a, o.data(), 64, &k, 0); } });
            { Nzxt k; k.d = make_shared<Hid>(z); bool ok = k.ask({0x40}) == 70; k.set({0x41, 35}); t("NZXT lee y cambia el brillo", ok && bri == 35 && k.ask({0x40}) == 35); k.set(nzxtColor(0x112233)); k.set({0x39, 0}); t("NZXT cambia el color", color == 0x112233 && kept);
              no = true; ok = false; try { k.set({0x41, 90}); } catch (Err&) { ok = true; } t("NZXT avisa si no lo acepta", ok && bri == 35); mute = true; ok = false; try { k.ask({0x40}); } catch (Err&) { ok = true; } t("NZXT sin respuesta no se cuelga", ok); }
            w.join(); CloseHandle(a); } }
    {   // teclado EVision de mentira: su memoria empieza como la de uno real y contesta igual
        auto hex = [](const char* s) { B b; for (; *s; s += 2) b.push_back((BYTE)strtol(std::string(s, 2).c_str(), 0, 16)); b.resize(64); return b; };
        t("EVision empezar, terminar y leer", evisionPack(1) == hex("04010001") && evisionPack(2) == hex("04020002") && evisionPack(5) == hex("040d000508")); t("EVision brillo", evisionPack(6, 1, {4}) == hex("040c00060101000004"));
        t("EVision arcoiris y color", evisionPack(6, 4, {1}) == hex("040c00060104000001") && evisionPack(6, 5, {255, 255, 0}) == hex("040c020603050000ffff00")); t("EVision solo los conocidos", evisionKnown(L"320f:5000") && !evisionKnown(L"320f:5055") && !evisionKnown(L"0c45:5004"));
        vector<ItemP> r; auto i = make_shared<Item>(); i->group = G::Keyboard; i->usb = L"320f:5000"; r.push_back(i); evision({}, r); t("EVision sin su canal no se toca", i->ctls.empty());
        wstring n = fmt(L"\\\\.\\pipe\\DubhubEvision%d", (int)GetCurrentProcessId()); HANDLE a = CreateNamedPipeW(n.c_str(), PIPE_ACCESS_DUPLEX, PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE, 1, 4096, 4096, 0, 0), z = CreateFileW(n.c_str(), GENERIC_READ | GENERIC_WRITE, 0, 0, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, 0);
        if (a == INVALID_HANDLE_VALUE || z == INVALID_HANDLE_VALUE) t("EVision teclado de mentira", false); else { B mem = {10, 5, 0, 255, 0, 0x80, 0, 0xFF}, was = mem; bool in = false, mute = false, out = false, no = false, deaf = false; int sets = 0;
            std::thread w([&] { B q(64); for (DWORD k; ReadFile(a, q.data(), 64, &k, 0) && k == 64;) { if (mute) continue; B o = q; if (q[3] == 1) in = true; if (q[3] == 2) in = false; if (q[3] == 5) std::copy(mem.begin(), mem.end(), o.begin() + 8); if (q[3] == 6) { sets++; if (!in || q[5] + q[4] > 8) out = true; else if (no) o[7] = 1; else if (!deaf) std::copy(q.begin() + 8, q.begin() + 8 + q[4], mem.begin() + q[5]); } B e(64); e[0] = 4; e[3] = 9; WriteFile(a, e.data(), 64, &k, 0); WriteFile(a, o.data(), 64, &k, 0); } });
            { Evision k; k.d = make_shared<Hid>(z); auto fails = [&](BYTE at, B v) { try { k.set(at, v); } catch (Err&) { return true; } return false; }; bool ok = k.look()[0] == 10 && k.led[1] == 5 && k.led[7] == 0xFF; t("EVision lee como el teclado real", ok && !sets && mem == was);
              k.set(1, {3}); t("EVision cambia solo el brillo", mem == B({10, 3, 0, 255, 0, 0x80, 0, 0xFF})); k.set(4, {0, 0x11, 0x22, 0x33}); k.set(0, {6}); t("EVision cambia color y efecto", mem == B({6, 3, 0, 255, 0, 0x11, 0x22, 0x33}) && !in && !out && sets == 3);
              no = true; t("EVision avisa si lo rechaza, y cierra", fails(1, {1}) && !in && mem[1] == 3); no = false; deaf = true; t("EVision avisa si no hizo caso", fails(1, {1})); deaf = false; B good = mem; mem[0] = 77; int s = sets; t("EVision con otra memoria: no se le escribe", fails(1, {1}) && sets == s); mem = good; mute = true; t("EVision callado: avisa y no se le escribe", fails(1, {1}) && sets == s && mem == good); }
            w.join(); CloseHandle(a); } }
    checkWire(t); checkHeadsets(t);
    { Rest q; int n = 0; for (int i = 0; i < 3; i++) try { q.run([&]() -> int { n++; throw Err{L"duerme"}; }); } catch (Err& e) { if (e.msg != L"duerme") n = 9; } t("en reposo no se insiste", n == 1); q.until = 0; t("vuelve a leer al despertar", q.run([] { return 5; }) == 5); }
    t("AURA muchas luces", auraPackets({0, 1}, 40, 1, 0).size() == 2); { A30 otra; t("A30 recuerda lo elegido al buscar de nuevo", otra.side == 50); } for (int i = 0; i < 9; i++) brandMem[i] = was[i];
    fclose(f); return bad;
}
#endif
