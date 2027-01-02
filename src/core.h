// SPDX-License-Identifier: GPL-3.0-only
// Dubhuv: tipos compartidos entre el control de aparatos y la ventana
#pragma once
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <objbase.h>
#include <algorithm>
#include <atomic>
#include <climits>
#include <cmath>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
using std::wstring; using std::vector; using std::shared_ptr;

struct Err { wstring msg; };                       // fallo con texto para la persona
inline void check(HRESULT h, const wchar_t* m = L"Windows no aceptó el cambio") { if (FAILED(h)) throw Err{m}; }
template <class T> struct Com {                    // puntero COM que se libera solo
    T* p = nullptr; Com() {} Com(const Com& o) : p(o.p) { if (p) p->AddRef(); } ~Com() { if (p) p->Release(); }
    Com& operator=(const Com& o) { if (o.p) o.p->AddRef(); if (p) p->Release(); p = o.p; return *this; }
    T* operator->() const { return p; } T** operator&() { if (p) { p->Release(); p = nullptr; } return &p; } explicit operator bool() const { return p; }
};

// Una función de un aparato. La ventana dibuja el control según su tipo; no conoce el aparato.
enum class Kind { Info, Range, Toggle, Choice };
struct Val { int v = 0; wstring text; };
struct Ctl {
    wstring name, text, unit, err; Kind kind = Kind::Info; int min = 0, max = 100, step = 1, val = 0, def = INT_MIN;
    vector<int> opts; vector<wstring> names; bool confirm = false, adv = false;
    std::function<Val()> read; std::function<void(int)> write; std::function<void()> keep;  // se ejecutan en el hilo de aparatos
    std::function<bool()> show;                    // si dice que no, la fila no se dibuja: depende de otra
    std::atomic<int> want{0}; std::atomic<bool> pend{false}; ULONGLONG at = 0;
};
typedef shared_ptr<Ctl> CtlP;
enum class G { Mic, Out, Cam, Screen, Mouse, Keyboard, Ear, Gpu, Pc, Disk, Net, Warn, App };
struct Cells { std::mutex m; int px[126] = {}; float wide = 22.5f; };   // color de cada tecla, 6 filas de 21; wide: ancho del teclado en teclas
struct Item {
    G group; wstring name, id, note, usb, hid, shape, box; wchar_t kind = 0; bool ears = false, built = false, hands = false; vector<CtlP> ctls; std::function<void()> save, restore; shared_ptr<Cells> cells;   // box: el contenedor de Windows, igual en todas las piezas de un aparato. built: va dentro de la laptop. ears: Windows dice que se lleva en los oídos. save: grabar en la memoria del aparato lo que ya se nota
    CtlP add(const wchar_t* n, Kind k) { auto c = std::make_shared<Ctl>(); c->name = n; c->kind = k; ctls.push_back(c); return c; }
    CtlP info(const wstring& n, const wstring& t) { auto c = add(n.c_str(), Kind::Info); c->text = t; return c; }
    CtlP get(const wchar_t* n) const { for (auto& c : ctls) if (c->name == n) return c; return nullptr; }
};
typedef shared_ptr<Item> ItemP;

wstring fmt(const wchar_t* f, ...);
bool has(const wstring& a, const wchar_t* b);      // contiene, sin distinguir mayúsculas
// Hilo de aparatos: un monitor o un ratón lento no congela la ventana
void post(std::function<void()> f);                // al hilo de aparatos
void ui(std::function<void()> f);                  // al hilo de la ventana
vector<ItemP> scan(bool audioOnly);
bool handsFree(const wstring& bus, const wstring& name);   // micrófono Bluetooth: al abrirlo, los audífonos pasan a sonido de llamada
void readItem(const ItemP& i); void readPower(const ItemP& i);                     // en el hilo de aparatos; publica en la ventana
wstring defaultOut();
vector<ItemP> scanApps();                         // apps que usan el sonido: ctls[0] volumen, ctls[1] silencio; id = ruta del programa
void sidesOff();
void watchVolume(const wstring& id, std::function<void()> changed);   // avisa si otra app cambia el volumen
wstring yetiProblem(); void knowScreen(const wstring& name, const std::string& caps); std::string screenCaps(const wstring& name);   // lo que admite cada monitor, guardado para no volver a preguntarlo
// ---------- Teclado ----------
ItemP wooting(HANDLE h, const wstring& name); void typing(const ItemP& it);
struct Depth { std::atomic<int> now{0}, top{0}; void start(const wstring& path, std::function<void()> f); void stop(); private: struct Run; shared_ptr<Run> run; };   // recorrido de la tecla más hundida, de 0 a 255
// ---------- Perfiles de dispositivos ----------
vector<wstring> hidPaths(); wstring noSerial(const wstring& s, const wchar_t* in = L""); wstring hidName(const wstring& path); wstring btName(const wstring& id); void profiles(const vector<wstring>& paths, vector<ItemP>& r); int checkProfiles(const wchar_t* out); int checkNames(const wchar_t* out); void brands(const vector<wstring>& paths, vector<ItemP>& r); int checkBrands(const wchar_t* out); void brandNote(); bool isLaptop(); wstring laptopName(); bool addBrightness(const ItemP& it); bool builtInMic(const wstring& name, const wstring& bus); void laptop(vector<ItemP>& r); void bluetoothRest(vector<ItemP>& r); void bluetooth(vector<ItemP>& r); void airpods(vector<ItemP>& r); wstring airpodsStory(); wstring logitechStory(); int checkAirpods(const wchar_t* out); int checkListen(const wchar_t* out); int checkLaptop(const wchar_t* out); wstring boardModel(int id); wstring gpuMaker(const wstring& adapter, wstring* code = nullptr); wstring motherboard(); wstring modelsText(const vector<ItemP>& items); extern std::atomic<int> brandMem[9]; void newProfile(bool open = true);   // lo último que elegiste en los aparatos que no dicen cómo están
int hue(int v); int recall(const wstring& key); void recall(const wstring& key, int v, bool note); void forget(const wstring& key); vector<std::pair<wstring, int>> recalled();   // lo último elegido en aparatos que no lo dicen
#include "version.h"
#define APPVER L"" VER_TEXTO
wstring report(const vector<ItemP>& items); wstring versions(); wstring withoutNames(wstring s, const vector<wstring>& names); bool saveText(const wstring& path, const wstring& s); wstring reportPath();   // informe voluntario de equipos
// ---------- Catálogo ----------
struct Model { wchar_t kind; wstring name, photo, usb, words, shape; };   // r ratón, t teclado, a auriculares, p pantalla, m micrófono, c cámara
const vector<Model>& models(); const Model* model(const wchar_t* kinds, const wstring& name, const wstring& usb); wstring usbId(const wstring& path);

// ---------- Edición de Microsoft Store ----------
bool storeApp(); const wstring& dataDir(); void storeImport(); int storeStart(int want); bool storeAsk(HWND w); int storeAnswer();   // storeAsk pregunta a la Store si hay versión nueva; storeAnswer: -2 aún no contesta, -1 no se pudo, 0 no hay, 1 sí

// ---------- Versiones nuevas e imágenes propias ----------
struct Update { wstring name, tag; vector<BYTE> hash; }; enum class Check { Same, New, Offline, Bad };
bool updatable(); Check updateCheck(Update& u); HANDLE updateGet(const Update& u); bool updateRun(HANDLE file, bool show); void updateClean();
int fetch(const wstring& url, size_t limit, std::function<bool(const BYTE*, DWORD)> take, const std::string* post = nullptr, std::atomic<size_t>* all = nullptr); int updatePercent();
wstring server(); int sendReport(const wchar_t* kind, const wstring& text, const wstring& info); HWND reportForm(HWND owner, bool device, const wstring& info, float S, std::function<void(const wstring&)> say); bool formKey(MSG& m); bool setPicture(HWND w, const wstring& from, const wstring& to); bool photoMissing(const wstring& shot, const wstring& dir, const wstring& to); bool photoOnce(const wstring& shot, const wstring& dir, const wstring& to); bool getPicture(const wstring& url, const wstring& to); wstring photosUrl(); bool screenPicture(const wstring& from, int w, int h, bool fill, vector<DWORD>& px); void akkoPicture(const vector<DWORD>& px, int slot, std::function<void(int)> step); int akkoSlot(int usage); void akkoKeys(const vector<int>& rgb, std::function<void(int)> step);   // rgb: 128 colores, en el orden de akkoSlot
// ---------- Apps abiertas ----------
wstring pathOf(DWORD pid); wstring exeOf(const wstring& path); wstring appName(const wstring& path); bool isGame(const wstring& path); vector<wstring> openApps();
void watchApps(std::function<wstring(const wstring&)> rule, std::function<void()> changed);   // rule: qué regla cumple esa app, o vacío
void refreshApps(); bool ruleActive(const wstring& rule);

// ---------- Aviso de silencio ----------
struct Hear { static const int N = 512; float b[N], acc = 0, hp = 0, noise = 1; int k = 0, c = 0; unsigned hist = 0; bool speaking = false; void feed(const float* x, int n, bool echo); void block(bool echo); };   // recibe 48 kHz
void guard(bool on, std::function<void(wstring mic, wstring app)> talk);   // talk: hablas por un micrófono silenciado que usa esa app; vacío cuando deja de aplicar
void guardRefresh(); void guardHush();             // guardHush: deja de escuchar hasta que se abra el micrófono o la app lo suelte

// ---------- Pulsar para hablar ----------
extern std::atomic<bool> pttBlock;                 // silencio total: ni la tecla abre el micrófono
void ptt(int key, vector<wstring> open, std::function<void(bool talking, vector<wstring> open)> f);   // key 0: apagar y dejar los micrófonos como estaban. open: los que hay que volver a abrir
void pttRefresh();

// ---------- Botones ----------
enum BtnAct { B_Normal, B_Mute, B_Mode, B_Open, B_App, B_Play, B_Next, B_Prev, B_Up, B_Down, B_Copy, B_Paste, B_Shot, B_Key };
struct Btn { int vk = 0, act = B_Normal, key = 0; wstring path; };
extern std::atomic<bool> btnLearn; bool btnTrigger(int vk); bool btnTarget(int vk); bool btnGame(HWND w); vector<int> btnKeys(const Btn& b); int checkButtons(const wchar_t* out, bool live);
void buttons(const vector<Btn>& l, std::function<void(int vk, bool learn)> f);   // lista vacía: apagado y sin hilo. f: acciones que hace la ventana

// ---------- Voz ----------
struct Profile { const wchar_t* name; const wchar_t* tip; float hp, gate, thr, ratio, atk, rel, makeup, limit, target; };
extern const Profile PROF[3];
struct Take { vector<float> raw, blocks; int clips = 0; };
struct Band { const wchar_t* name; float hz, q; int kind; };   // kind: -1 graves, 0 campana, 1 agudos
extern const Band EQ[5], TONE[5]; extern const int EQDEF[3][5];         // curva de partida de cada perfil, en dB
struct Biquad { float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0; void set(const Band& b, float db, float rate = 48000); float db(float hz) const; float run(float x) { float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; } };
bool matchVoice(const vector<float>& raw, int out[5]);         // compara tu voz con el espectro medio del habla y propone la curva
vector<float> polish(const vector<float>& raw, int prof, const int eq[5], int noise = 0);
inline float dB(float v) { return v > 1e-6f ? 20 * log10f(v) : -120; }
struct Dsp {
    Biquad eq[5]; void tune(const int g[5]) { for (int i = 0; i < 5; i++) eq[i].set(EQ[i], g[i]); }
    Profile p; float b0, b1, b2, a1, a2, x1 = 0, x2 = 0, y1 = 0, y2 = 0, det = 0, lvl = 0, g = 1, red = 0, lim = 1; bool open = false; int hold = 0;
    float cAtk, cRel, gAtk, gRel, dRel, lRel, make, ceil_; explicit Dsp(const Profile& q); float run(float x);
};
struct Tone {                                      // ecualizador de lo que escuchas: cada canal por su lado y a cualquier frecuencia
    enum { CH = 8 }; Biquad eq[CH][5]; float now[5] = {}, want[5] = {}, pre = 0, preWant = 0, gain = 1, rate = 48000; int rest = 0; bool flat = true;
    void open(float hz); void tune(const int g[5], bool jump = false); void run(const float* x, float* y, int n, int ch); static float room(const int g[5]);   // room: cuánto hay que bajar para que no sature
private: bool step(); void apply();
};
struct Denoise {                                   // RNNoise: red neuronal que separa la voz del ruido, en bloques de 10 ms
    enum { N = 480, LAG = 1440 }; float in[N] = {}, out[N] = {}, dry[LAG] = {}; int n = 0, d = 0; float vad = 0; void* st = nullptr;
    ~Denoise(); bool open(); float run(float x, float keep);    // keep: parte del sonido original que se conserva
};
extern const float KEEP[3];                        // apagado, natural, máximo
struct Engine {                                    // captura: un solo hilo que duerme entre bloques
    std::atomic<bool> running{false}, fresh{false}, direct{false}; std::atomic<float> rms{-120}, peak{0}; std::atomic<long> error{0}; std::atomic<int> prof{0}, clean{0};
    void start(const wstring& id); void stop(); void route(const wstring& monitor, const wstring& cable); void record(shared_ptr<Take> t); bool recording(); void tune(const int g[5]);
private:
    void loop(wstring id); std::thread th; HANDLE ev = CreateEventW(0, 1, 0, 0); std::mutex m; wstring mon, cab; shared_ptr<Take> rec; int curve[5] = {}; std::atomic<int> rev{0};
};
// ---------- Imagen en vivo de la cámara ----------
struct Camera {                                    // un hilo que solo existe mientras te ves
    enum { Off, Opening, Live, Busy, Denied, Fail }; struct Frame { int w = 0, h = 0, stride = 0; bool full = false, hd = false; vector<BYTE> px; };
    std::atomic<int> state{Off}, frames{0}; std::atomic<HRESULT> error{0}; std::atomic<int> step{0}; std::atomic<ULONGLONG> since{0}; wstring story() { std::lock_guard<std::mutex> g(m); return log; }   // qué pasó en el último intento, para el reporte
#ifdef PRUEBA
    std::function<HRESULT(std::atomic<bool>& quit, std::function<void()> live)> fakeRun;   // una cámara de mentira, para probar atascos sin encender la tuya
#endif
    void start(const wstring& path, std::function<void()> f); void stop(bool wait = false); bool paint(DWORD* out, int w, int h); void size(int& w, int& h) { std::lock_guard<std::mutex> g(m); w = now.w; h = now.h; } void fake(); int light();
private:
    struct Run; shared_ptr<Run> run; std::mutex m; Frame now; wstring log; std::function<void()> notify; void clear(); void note(const wstring& s) { std::lock_guard<std::mutex> g(m); if (log.size() < 1500) log += s; } HRESULT session(Run* s, const wstring& path, int way);
};
extern Camera cam;
// ---------- Filtro dentro del Yeti ----------
bool filterOn(const wstring& micId); int filterSetup(const wstring& what, const wstring& micId, const wchar_t* log); int filterAsk(bool on, const wstring& micId); void filterSheet(const std::string& s); void toneSheet(const wstring& id, bool on, const int g[5]);
wstring grade(const Take& t, const Profile& p, float& fix);
void playWav(const vector<float>& s); void stopWav(); void playSide(const wstring& id, int side);   // side: 0 izquierdo, 1 derecho
