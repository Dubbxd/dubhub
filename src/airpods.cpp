// SPDX-License-Identifier: GPL-3.0-only
// AirPods: carga de cada uno y del estuche, y pausa al quitártelos. Solo se escucha la señal que ellos emiten por Bluetooth; no se les manda nada
// ni hace falta un controlador. El significado de cada byte se tomó de CAPod (GPL-3.0). La cancelación de ruido va por un canal que Windows reserva a controladores.
#include "core.h"
#define ____FIReference_1_boolean_INTERFACE_DEFINED__   // en g++ choca con el de BYTE, y aquí no hace falta
#include <roapi.h>
#include <winstring.h>
#include <robuffer.h>
#include <windows.foundation.h>
#include <windows.devices.bluetooth.advertisement.h>
namespace wf = ABI::Windows::Foundation; namespace wa = ABI::Windows::Devices::Bluetooth::Advertisement; namespace wd = ABI::Windows::Storage::Streams;

// ---------- Lo que dice la señal ----------
struct Pods { int id = 0, left = -1, right = -1, box = -1; bool leftUp = false, rightUp = false, boxUp = false, leftIn = false, rightIn = false; int in() const { return leftIn + rightIn; } };   // carga de 0 a 100, -1 si no la dice; Up: cargando; In: puesto en el oído
static bool podsFrom(const BYTE* d, size_t n, Pods& p) {   // d: después del número de fabricante
    if (n < 27 || d[0] != 7 || d[1] != 25 || d[2] != 1) return false; p = {}; p.id = d[3] | d[4] << 8; BYTE s = d[5], b = d[6], f = d[7] >> 4, c = d[7] & 15;
    auto pct = [](int v) { return v == 15 ? -1 : std::min(v, 10) * 10; }; bool swap = !(s & 32), side = swap != !!(s & 64);   // el que habla primero es el izquierdo o el derecho; dentro del estuche se invierte
    p.left = pct(swap ? b >> 4 : b & 15); p.right = pct(swap ? b & 15 : b >> 4); p.box = pct(c); p.leftUp = f & (swap ? 2 : 1); p.rightUp = f & (swap ? 1 : 2); p.boxUp = f & 4;
    p.leftIn = s & (side ? 8 : 2); p.rightIn = s & (side ? 2 : 8); return true;
}
// Cuándo pausar y cuándo seguir. Hacen falta dos señales iguales: una suelta puede venir a medias
struct Ears {
    int was = -1, seen = -1, times = 0; ULONGLONG at = 0, cut = 0;
    int feed(int n, ULONGLONG now) {               // -1 pausar, 1 seguir, 0 nada
        if (was >= 0 && now - at > 30000) was = seen = -1, cut = 0; at = now; times = n == seen ? times + 1 : 1; seen = n; if (times < 2 || n == was) return 0; int old = was; was = n; if (old < 0) return 0;
        if (n < old) { bool again = cut; cut = now; return again ? 0 : -1; } if (cut && now - cut < 600000 && n > 0) { cut = 0; return 1; } cut = 0; return 0;
    }
};
// De todos los AirPods del mismo modelo que haya cerca, los tuyos son los de señal más fuerte. La dirección cambia cada pocos minutos
struct Near { ULONGLONG who = 0, at = 0; int power = -127; bool take(ULONGLONG a, int db, ULONGLONG now) { if (db < -80 || (a != who && now - at < 10000 && db < power + 10)) return false; who = a; at = now; power = db; return true; } };

// ---------- Windows ----------
static struct Ro {                                 // se cargan al usarlas: quien no tiene AirPods no gasta nada
    HRESULT(WINAPI* init)(RO_INIT_TYPE) = 0; HRESULT(WINAPI* make)(HSTRING, IInspectable**) = 0; HRESULT(WINAPI* fac)(HSTRING, REFIID, void**) = 0; HRESULT(WINAPI* str)(const wchar_t*, UINT32, HSTRING*) = 0; HRESULT(WINAPI* del)(HSTRING) = 0;
    bool load() { if (del) return true; HMODULE m = LoadLibraryExW(L"combase.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!m) return false; auto g = [&](auto& f, const char* n) { f = (std::decay_t<decltype(f)>)(void*)GetProcAddress(m, n); return f != nullptr; }; return g(init, "RoInitialize") && g(make, "RoActivateInstance") && g(fac, "RoGetActivationFactory") && g(str, "WindowsCreateString") && g(del, "WindowsDeleteString"); }
} ro;
struct Name { HSTRING h = 0; explicit Name(const wchar_t* s) { ro.str(s, wcslen(s), &h); } ~Name() { ro.del(h); } };

// Control de la música de Windows. g++ no trae estas interfaces: van aquí con el orden de sus funciones
struct IMedia : IInspectable { virtual HRESULT WINAPI GetCurrentSession(IUnknown**) = 0; };
struct ISong : IInspectable { virtual HRESULT WINAPI app(HSTRING*) = 0; virtual HRESULT WINAPI props(IUnknown**) = 0; virtual HRESULT WINAPI time(IUnknown**) = 0; virtual HRESULT WINAPI info(IUnknown**) = 0; virtual HRESULT WINAPI play(IUnknown**) = 0; virtual HRESULT WINAPI pause(IUnknown**) = 0; };
struct ISongInfo : IInspectable { virtual HRESULT WINAPI controls(IUnknown**) = 0; virtual HRESULT WINAPI status(int*) = 0; };
struct IMediaStart : IInspectable { virtual HRESULT WINAPI RequestAsync(IUnknown**) = 0; };
struct IDone : IInspectable { virtual HRESULT WINAPI a(void*) = 0; virtual HRESULT WINAPI b(void**) = 0; virtual HRESULT WINAPI GetResults(void**) = 0; };
static const IID MediaStart = {0x2050c4ee, 0x11a0, 0x57de, {0xae, 0xd7, 0xc9, 0x7c, 0x70, 0x33, 0x82, 0x45}};
static bool wait(IUnknown* op) { Com<IAsyncInfo> i; if (!op || FAILED(op->QueryInterface(__uuidof(IAsyncInfo), (void**)&i))) return false; for (int k = 0; k < 100; k++) { AsyncStatus s; if (FAILED(i->get_Status(&s))) return false; if (s == AsyncStatus::Completed) return true; if (s != AsyncStatus::Started) return false; Sleep(20); } return false; }
struct Player {
    Com<IMedia> m; Com<ISong> held;                // held: lo que Dubhub pausó; solo eso vuelve a sonar
    bool song(Com<ISong>& s) { if (!m) { Name n(L"Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager"); Com<IMediaStart> f; Com<IUnknown> op; if (FAILED(ro.fac(n.h, MediaStart, (void**)&f)) || FAILED(f->RequestAsync(&op)) || !wait(op.p) || FAILED(((IDone*)op.p)->GetResults((void**)&m)) || !m) return false; } Com<IUnknown> u; if (FAILED(m->GetCurrentSession(&u)) || !u) return false; *&s = (ISong*)u.p; u.p = 0; return true; }
    static int state(ISong* s) { Com<IUnknown> u; int v = -1; if (FAILED(s->info(&u)) || !u) return -1; ((ISongInfo*)u.p)->status(&v); return v; }   // 4: suena, 5: en pausa
    bool pause() { Com<ISong> s; if (!song(s) || state(s.p) != 4) return false; Com<IUnknown> op; if (FAILED(s->pause(&op)) || !wait(op.p)) return false; held = s; return true; }
    bool play() { Com<ISong> s = held; held = Com<ISong>(); if (!s || state(s.p) != 5) return false; Com<IUnknown> op; return SUCCEEDED(s->play(&op)) && wait(op.p); }
};

// ---------- Escucha ----------
static struct Listen {                             // un hilo que solo existe con unos AirPods conectados, y la radio solo escucha si miras su carga o quieres la pausa
    std::mutex m; Pods now; Near near_; Ears ears; ULONGLONG at = 0; int heard = 0, todo = 0; wstring raw, fail; std::weak_ptr<Item> item; wstring out;
    std::atomic<int> id{0}; std::atomic<bool> stop{false}, alive{false}, scan{false}; std::atomic<ULONGLONG> look{0}; HANDLE ev = CreateEventW(0, 0, 0, 0);
    bool take(const BYTE* d, size_t n, ULONGLONG a, int db, ULONGLONG t) {
        Pods p; if (!podsFrom(d, n, p) || p.id != id) return false; std::lock_guard<std::mutex> g(m); if (!near_.take(a, db, t)) return false; heard++; raw.clear(); for (int i = 2; i < 11; i++) raw += fmt(L"%02X ", d[i]);   // sin la parte cifrada ni la dirección
        if (p.box < 0) p.box = now.box, p.boxUp = false; bool news = p.left != now.left || p.right != now.right || p.box != now.box || p.leftUp != now.leftUp || p.rightUp != now.rightUp || p.boxUp != now.boxUp || !at; now = p; at = t; int k = ears.feed(p.in(), t); if (k) { todo = k; SetEvent(ev); } return news;
    }
    bool get(Pods& p) { look = GetTickCount64(); if (!scan) SetEvent(ev); std::lock_guard<std::mutex> g(m); if (!at || GetTickCount64() - at > 600000) return false; p = now; return true; }
    void run();
} ear;
static wstring pauseKey() { return fmt(L"004c:%04x|pausa", (int)ear.id); }
typedef wf::ITypedEventHandler<wa::BluetoothLEAdvertisementWatcher*, wa::BluetoothLEAdvertisementReceivedEventArgs*> OnAdv;
struct Heard : OnAdv {
    std::atomic<ULONG> n{1}; ULONG WINAPI AddRef() override { return ++n; } ULONG WINAPI Release() override { ULONG k = --n; if (!k) delete this; return k; } virtual ~Heard() {}
    HRESULT WINAPI QueryInterface(REFIID i, void** o) override { if (i == __uuidof(IUnknown) || i == __uuidof(IAgileObject) || i == __uuidof(OnAdv)) { *o = (OnAdv*)this; AddRef(); return S_OK; } *o = 0; return E_NOINTERFACE; }
    HRESULT WINAPI Invoke(wa::IBluetoothLEAdvertisementWatcher*, wa::IBluetoothLEAdvertisementReceivedEventArgs* e) override {
        Com<wa::IBluetoothLEAdvertisement> a; Com<wf::Collections::IVector<wa::BluetoothLEManufacturerData*>> l; unsigned n = 0; if (!e || FAILED(e->get_Advertisement(&a)) || FAILED(a->get_ManufacturerData(&l)) || FAILED(l->get_Size(&n))) return S_OK;
        for (unsigned i = 0; i < n; i++) { Com<wa::IBluetoothLEManufacturerData> d; UINT16 who = 0; Com<wd::IBuffer> b; UINT32 len = 0; Com<Windows::Storage::Streams::IBufferByteAccess> y; BYTE* p = 0; if (FAILED(l->GetAt(i, &d)) || FAILED(d->get_CompanyId(&who)) || who != 0x4C || FAILED(d->get_Data(&b)) || FAILED(b->get_Length(&len)) || len < 27 || FAILED(b->QueryInterface(__uuidof(Windows::Storage::Streams::IBufferByteAccess), (void**)&y)) || FAILED(y->Buffer(&p))) continue;
            INT16 db = -127; UINT64 adr = 0; e->get_RawSignalStrengthInDBm(&db); e->get_BluetoothAddress(&adr); if (ear.take(p, len, adr, db, GetTickCount64())) if (auto it = ear.item.lock()) post([it] { readItem(it); }); }
        return S_OK;
    }
};
void Listen::run() {
    if (!ro.load() || FAILED(ro.init(RO_INIT_MULTITHREADED))) { std::lock_guard<std::mutex> g(m); fail = L"Windows no ofrece la escucha"; alive = false; return; }
    { Com<wa::IBluetoothLEAdvertisementWatcher> w; EventRegistrationToken tok = {}; Player song; ULONGLONG retry = 0;
      while (!stop) {
        bool pause = recall(pauseKey()) == 1, need = pause || (look && GetTickCount64() - look < 60000);
        if (w) { wa::BluetoothLEAdvertisementWatcherStatus s; if (FAILED(w->get_Status(&s)) || s == wa::BluetoothLEAdvertisementWatcherStatus_Aborted || s == wa::BluetoothLEAdvertisementWatcherStatus_Stopped) { std::lock_guard<std::mutex> g(m); fail = L"el Bluetooth dejó de escuchar"; w = {}; scan = false; retry = GetTickCount64() + 15000; } }
        if (need && !w && GetTickCount64() >= retry) { Name n(L"Windows.Devices.Bluetooth.Advertisement.BluetoothLEAdvertisementWatcher"); Com<IInspectable> o; auto h = new Heard; HRESULT r = ro.make(n.h, &o); if (SUCCEEDED(r)) r = o->QueryInterface(__uuidof(wa::IBluetoothLEAdvertisementWatcher), (void**)&w); if (SUCCEEDED(r)) r = w->add_Received(h, &tok); if (SUCCEEDED(r)) r = w->Start(); h->Release(); std::lock_guard<std::mutex> g(m); if (FAILED(r)) { fail = fmt(L"código %08X", (unsigned)r); w = {}; retry = GetTickCount64() + 60000; } else fail.clear(); scan = SUCCEEDED(r); }
        else if (!need && w) { w->Stop(); w->remove_Received(tok); w = {}; scan = false; }
        WaitForSingleObject(ev, w ? 5000 : INFINITE); int k; wstring id_; { std::lock_guard<std::mutex> g(m); k = todo; todo = 0; id_ = out; } if (stop || !k || recall(pauseKey()) != 1) continue; if (k > 0) song.play(); else if (defaultOut() == id_) song.pause();
      }
      if (w) { w->Stop(); w->remove_Received(tok); } scan = false; }
    CoUninitialize(); alive = false;
}
static bool twoPods(int id) { for (int x : {0x2002, 0x200F, 0x2013, 0x200E, 0x2014, 0x2024, 0x2027, 0x2019, 0x201B, 0x2036, 0x2030}) if (x == id) return true; return false; }   // los Max son una sola pieza y no tienen estuche con carga
void airpods(vector<ItemP>& r) {
    ItemP it; int id = 0; for (auto& i : r) if (i->group == G::Out && swscanf(i->usb.c_str(), L"004c:%x", &id) == 1 && twoPods(id)) { it = i; break; }
    if (!it) { if (ear.alive) { ear.stop = true; SetEvent(ear.ev); } return; }
    { std::lock_guard<std::mutex> g(ear.m); if (ear.id != id) ear.now = {}, ear.near_ = {}, ear.ears = {}, ear.at = 0, ear.heard = 0; ear.id = id; ear.item = it; ear.out = it->id; }
#ifdef PRUEBA
    if (_wgetenv(L"BLUETOOTH")) { BYTE d[27] = {7, 25, 1, (BYTE)id, (BYTE)(id >> 8), 0x2B, 0x89, 0x94}; ear.take(d, 27, 1, -50, GetTickCount64()); } else
#endif
    { ear.stop = false; if (!ear.alive.exchange(true)) std::thread([] { ear.run(); }).detach(); }
    auto say = [](int v, bool up) { if (v < 0) throw Err{L"Sin leer"}; return Val{v, fmt(up ? L"%d %%, cargando" : L"%d %%", v)}; }; auto pods = [] { Pods p; if (!ear.get(p)) throw Err{L"Sin leer"}; return p; };
    if (!it->get(L"Batería")) it->info(L"Batería", L"")->read = [=] { auto p = pods(); int v = p.left < 0 ? p.right : p.right < 0 ? p.left : std::min(p.left, p.right); return say(v, false); };
    it->info(L"AirPod izquierdo", L"")->read = [=] { auto p = pods(); return say(p.left, p.leftUp); }; it->info(L"AirPod derecho", L"")->read = [=] { auto p = pods(); return say(p.right, p.rightUp); }; it->info(L"Estuche", L"")->read = [=] { auto p = pods(); return say(p.box, p.boxUp); };
    wstring key = fmt(L"004c:%04x|pausa", id); auto c = it->add(L"Pausar al quitarme un AirPod", Kind::Toggle); c->val = recall(key) == 1; c->read = [key] { return Val{recall(key) == 1, L""}; }; c->write = [key](int on) { recall(key, on ? 1 : 0, true); SetEvent(ear.ev); };
    if (it->note.empty()) { it->note = L"La música sigue al volver a ponértelo."; for (int x : {0x200E, 0x2014, 0x2024, 0x2027, 0x201B}) if (x == id) it->note += L" La cancelación de ruido se cambia manteniendo pulsado el tallo: Windows no deja hacerlo sin instalar un controlador."; }
}
wstring airpodsStory() { std::lock_guard<std::mutex> g(ear.m); if (!ear.id) return L""; DWORD off = 0, n = 4; bool set = !RegGetValueW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Bluetooth\\Audio\\AVRCP\\CT", L"DisableAbsoluteVolume", RRF_RT_REG_DWORD, 0, &off, &n); return fmt(L"\n   Volumen absoluto de Bluetooth: %ls", !set ? L"como viene" : off ? L"apagado" : L"encendido") + fmt(L"\n   Escuchando %d, señales %d", (int)ear.scan, ear.heard) + (ear.raw.empty() ? L"" : L", última " + ear.raw) + (ear.fail.empty() ? L"" : L", " + ear.fail); }
#ifdef PRUEBA
int checkListen(const wchar_t* out) {              // la escucha y la pausa de verdad, con un reproductor en silencio abierto por la prueba
    FILE* f = _wfopen(out, L"wb"); int bad = 0; auto t = [&](const char* n, bool ok) { bad += !ok; fprintf(f, "%s %s\n", ok ? "bien " : "FALLO", n); fflush(f); }; auto now = [] { int v = -1; std::thread([&] { ro.load(); ro.init(RO_INIT_MULTITHREADED); Player p; Com<ISong> s; if (p.song(s)) v = Player::state(s.p); }).join(); return v; };
    ear.id = 0x201B; ear.out = defaultOut(); recall(pauseKey(), 1, false); int s0 = now(); t("la musica suena", s0 == 4); if (s0 != 4) { fclose(f); return 1; } ear.alive = true; std::thread([] { ear.run(); }).detach(); Sleep(1500);
    auto say = [](BYTE st) { BYTE d[27] = {7, 25, 1, 0x1B, 0x20, st, 0x9A, 0x8F}; for (int i = 0; i < 2; i++) ear.take(d, 27, 7, -50, GetTickCount64()); Sleep(1500); };
    say(0x0B); t("con los dos puestos no toca nada", now() == 4); say(0x03); t("al quitar uno pausa", now() == 5); say(0x0B); t("al volver a ponerlo sigue", now() == 4); say(0x01); t("al quitar los dos pausa", now() == 5); recall(pauseKey(), 0, false); say(0x0B); t("con la opcion apagada no toca nada", now() == 5);
    recall(pauseKey(), 1, false); ear.out = L"otra salida"; fprintf(f, "aqui:%s\n", [] { auto s = airpodsStory(); return std::string(s.begin(), s.end()); }().c_str()); ear.stop = true; SetEvent(ear.ev); for (int i = 0; i < 50 && ear.alive; i++) Sleep(100); t("el hilo termina", !ear.alive); fclose(f); return bad;
}
int checkAirpods(const wchar_t* out) {
    FILE* f = _wfopen(out, L"wb"); int bad = 0; auto t = [&](const char* n, bool ok) { bad += !ok; fprintf(f, "%s %s\n", ok ? "bien " : "FALLO", n); fflush(f); };
    auto see = [](const char* h) { BYTE d[27]; unsigned v; for (int i = 0; i < 27; i++) { sscanf(h + i * 3, "%2x", &v); d[i] = v; } Pods p; p.id = -1; return podsFrom(d, 27, p) ? p : Pods{-1}; };   // señales reales publicadas en las pruebas de CAPod
    auto p = see("07 19 01 1B 20 0B 9A 8F 10 00 04 43 DF EC 1D D3 F1 C3 F4 A1 9B 29 26 B9 E7 3A A0"); t("AirPods 4 puestos", p.id == 0x201B && p.left == 90 && p.right == 100 && p.box < 0 && p.in() == 2 && !p.leftUp && !p.rightUp && !p.boxUp);
    p = see("07 19 01 14 20 55 88 F9 51 00 04 20 50 03 CA D5 C9 AC 0F FA 84 78 94 5A 4D DF F5"); t("Pro 2 en el estuche", p.id == 0x2014 && p.left == 80 && p.right == 80 && p.box == 90 && p.leftUp && p.rightUp && p.boxUp && !p.in());
    p = see("07 19 01 14 20 2B 9A 8F 01 00 04 0F 26 1A C4 2B FA 2F B9 B6 08 CD 60 CB DF 75 AB"); t("Pro 2 puestos, izquierdo primero", p.left == 100 && p.right == 90 && p.in() == 2);
    auto st = [&](const char* s) { return see((std::string("07 19 01 0E 20 ") + s + " AA B5 31 00 00 E0 0C A7 8A 60 4B D3 7D F4 60 4F 2C 73 E9 A7 F4").c_str()); }; t("oido izquierdo", st("22").leftIn && !st("20").leftIn && st("09").leftIn); t("oido derecho", st("29").rightIn && !st("21").rightIn && st("03").rightIn && !st("01").rightIn);
    p = see("07 19 01 0E 20 0B 98 94 52 00 05 09 73 3C 3D F9 2C 3E B3 DD 76 02 DD 4E 16 FD FB"); auto q = see("07 19 01 0E 20 2B 89 94 52 00 05 09 73 3C 3D F9 2C 3E B3 DD 76 02 DD 4E 16 FD FB"); t("carga igual hable quien hable", p.left == 90 && p.right == 80 && p.box == 40 && q.left == 90 && q.right == 80 && q.box == 40);
    Pods z; BYTE d[27] = {7, 25, 7}; t("ignora otras senales", !podsFrom(d, 27, z) && !podsFrom(d, 5, z) && see("10 05 01 1B 20 0B 9A 8F 10 00 04 43 DF EC 1D D3 F1 C3 F4 A1 9B 29 26 B9 E7 3A A0").id == -1);
    auto play = [](std::initializer_list<std::pair<int, int>> l) { Ears e; std::string s; ULONGLONG n = 1000; for (auto& x : l) { n += x.second; int k = e.feed(x.first, n); s += k < 0 ? 'P' : k ? 'S' : '.'; } return s; };
    t("quitar y poner", play({{2, 500}, {2, 500}, {1, 500}, {1, 500}, {2, 500}, {2, 500}}) == "...P.S"); t("una senal suelta no pausa", play({{2, 500}, {2, 500}, {1, 500}, {2, 500}, {2, 500}}) == "....."); t("quitar los dos pausa una vez", play({{2, 500}, {2, 500}, {1, 500}, {1, 500}, {0, 500}, {0, 500}, {1, 500}, {1, 500}}) == "...P...S");
    t("al conectar no hace nada", play({{0, 500}, {0, 500}, {2, 500}, {2, 500}}) == "...."); t("tras un silencio empieza de nuevo", play({{2, 500}, {2, 500}, {1, 40000}, {1, 500}}) == "...."); t("no sigue horas despues", play({{2, 500}, {2, 500}, {1, 500}, {1, 500}, {1, 20000}, {2, 40000}, {2, 500}}).find('S') == std::string::npos);
    Near a; t("los tuyos, no los del vecino", a.take(1, -45, 1000) && !a.take(2, -70, 1500) && a.take(1, -50, 2000) && !a.take(3, -90, 60000) && a.take(4, -55, 60000));
    std::thread([&] { bool on = ro.load() && SUCCEEDED(ro.init(RO_INIT_MULTITHREADED)); t("Windows ofrece la escucha", on); if (on) { Name n(L"Windows.Devices.Bluetooth.Advertisement.BluetoothLEAdvertisementWatcher"); Com<IInspectable> o; Com<wa::IBluetoothLEAdvertisementWatcher> w; EventRegistrationToken k; HRESULT r = ro.make(n.h, &o); if (SUCCEEDED(r)) r = o->QueryInterface(__uuidof(wa::IBluetoothLEAdvertisementWatcher), (void**)&w); auto h = new Heard; if (SUCCEEDED(r)) r = w->add_Received(h, &k); t("acepta el aviso de senal", SUCCEEDED(r)); if (w) w->remove_Received(k); w = {}; t("lo suelta al terminar", h->Release() == 0);
        Player s; Com<ISong> c; bool any = s.song(c); t("Windows ofrece el control de la musica", !!s.m); fprintf(f, "aqui: suena algo %d, estado %d\n", any, any ? Player::state(c.p) : -1); } }).join();   // en su propio hilo, como al escuchar. No se pausa nada: solo se mira
    fclose(f); return bad;
}
#endif
