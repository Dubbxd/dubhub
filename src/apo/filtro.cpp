// SPDX-License-Identifier: GPL-3.0-only
// Filtro de Dubhuv para Windows: limpia la voz dentro del propio micrófono, así Discord y OBS la reciben sin cable virtual.
// En las salidas hace de ecualizador de lo que escuchas. Son dos clases con el mismo cuerpo.
// Lo carga el servicio de audio. En APOProcess no se reserva memoria, no se lee disco y no se espera a nadie.
#include "../core.h"
#include "apo.h"
#include <propsys.h>
#include <xmmintrin.h>
#include <new>
static std::atomic<long> objects{0}; static HMODULE self;
struct Sheet { int on = 1, prof = 0, eqOn = 1, noise = 1, eq[3][5]; Sheet() { memcpy(eq, EQDEF, sizeof eq); } };
static wstring folder() {
#ifdef PRUEBA
    if (const wchar_t* p = _wgetenv(L"DUBHUV_FILTRO")) return p;
#endif
    wchar_t b[MAX_PATH]; DWORD n = GetEnvironmentVariableW(L"ProgramData", b, MAX_PATH); return n && n < MAX_PATH ? wstring(b) + L"\\Dubhuv" : L"C:\\ProgramData\\Dubhuv";
}
static bool readSheet(const wstring& dir, Sheet& s) {
    HANDLE h = CreateFileW((dir + L"\\filtro.txt").c_str(), GENERIC_READ, 7, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) return false;
    char b[1024]; DWORD n = 0; bool ok = ReadFile(h, b, sizeof b - 1, &n, 0) && n; CloseHandle(h); if (!ok) return false; b[n] = 0; if (!strstr(b, "\nfin")) return false; Sheet t; int seen = 0;   // sin «fin», el archivo está a medio escribir
    auto lim = [](int v, int a, int z) { return v < a ? a : v > z ? z : v; };
    for (char* l = b; l && *l;) { char* e = strchr(l, '\n'); if (e) *e = 0; int v[5];
        if (sscanf(l, "activo=%d", v) == 1) { t.on = !!v[0]; seen++; } else if (sscanf(l, "perfil=%d", v) == 1) { t.prof = lim(v[0], 0, 2); seen++; } else if (sscanf(l, "ecualizador=%d", v) == 1) t.eqOn = !!v[0]; else if (sscanf(l, "ruido=%d", v) == 1) t.noise = lim(v[0], 0, 2);
        else if (l[0] == 'e' && l[1] == 'q' && l[2] >= '0' && l[2] <= '2' && sscanf(l + 3, "=%d,%d,%d,%d,%d", v, v + 1, v + 2, v + 3, v + 4) == 5) for (int i = 0; i < 5; i++) t.eq[l[2] - '0'][i] = lim(v[i], -12, 12);
        l = e ? e + 1 : nullptr; }
    if (seen < 2) return false; s = t; return true;
}

struct Tones { int on = 0, g[5] = {}; };
static bool readTones(const wstring& dir, const wstring& id, Tones& s) {
    HANDLE h = CreateFileW((dir + L"\\musica-" + id + L".txt").c_str(), GENERIC_READ, 7, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) return false;
    char b[256]; DWORD n = 0; bool ok = ReadFile(h, b, sizeof b - 1, &n, 0) && n; CloseHandle(h); if (!ok) return false; b[n] = 0; if (!strstr(b, "\nfin")) return false; Tones t; int* g = t.g;
    if (sscanf(b, "activo=%d tonos=%d,%d,%d,%d,%d", &t.on, g, g + 1, g + 2, g + 3, g + 4) != 6) return false; for (int i = 0; i < 5; i++) g[i] = g[i] < -12 ? -12 : g[i] > 12 ? 12 : g[i]; s = t; return true;
}
struct Filter final : IAudioProcessingObject, IAudioProcessingObjectRT, IAudioProcessingObjectConfiguration, IAudioSystemEffects {
    struct Inner final : IUnknown { Filter* f; HRESULT __stdcall QueryInterface(REFIID r, void** o) override { return f->query(r, o); } ULONG __stdcall AddRef() override { return ++f->refs; } ULONG __stdcall Release() override { ULONG n = --f->refs; if (!n) delete f; return n; } } inner;   // el motor de Windows puede envolver el filtro
    IUnknown* outer; std::atomic<ULONG> refs{1}; bool init = false, locked = false; int ch = 0; bool pass = false; UINT32 most = 0;
    std::mutex m; Dsp dsp{PROF[0]}; Denoise den; int cur = -1, quiet = 0; Sheet live;                 // solo los toca el hilo de audio
    std::atomic<unsigned> seq{0}; Sheet next; unsigned seen = 0; HANDLE quit = nullptr, th = nullptr; wstring dir;
    bool music; Tone tone; Tones tnext; wstring endpoint;      // solo en las salidas
    Filter(IUnknown* o, bool m2) : music(m2) { inner.f = this; outer = o ? o : &inner; objects++; }
    ~Filter() { stop(); objects--; }
    HRESULT query(REFIID r, void** o) {
        if (!o) return E_POINTER; *o = nullptr; if (r == IID_IUnknown) *o = &inner; else if (r == IID_Apo) *o = static_cast<IAudioProcessingObject*>(this); else if (r == IID_ApoRT) *o = static_cast<IAudioProcessingObjectRT*>(this); else if (r == IID_ApoCfg) *o = static_cast<IAudioProcessingObjectConfiguration*>(this); else if (r == IID_Fx) *o = static_cast<IAudioSystemEffects*>(this); else return E_NOINTERFACE;
        ((IUnknown*)*o)->AddRef(); return S_OK;
    }
    HRESULT __stdcall QueryInterface(REFIID r, void** o) override { return outer->QueryInterface(r, o); }
    ULONG __stdcall AddRef() override { return outer->AddRef(); }
    ULONG __stdcall Release() override { return outer->Release(); }

    // ----- Descripción y formatos -----
    HRESULT __stdcall Reset() override { return S_OK; }
    HRESULT __stdcall GetLatency(HNSTIME* t) override { if (!t) return E_POINTER; *t = music || pass || !live.on || !live.noise ? 0 : Denoise::LAG * 10000000LL / 48000; return S_OK; }
    HRESULT __stdcall GetRegistrationProperties(APO_REG_PROPERTIES** p) override {
        if (!p) return E_POINTER; auto r = (APO_REG_PROPERTIES*)CoTaskMemAlloc(sizeof(APO_REG_PROPERTIES)); *p = r; if (!r) return E_OUTOFMEMORY; memset(r, 0, sizeof *r); r->clsid = music ? CLSID_Tone : CLSID_Dubhuv; r->Flags = 15; wcscpy(r->szFriendlyName, L"Dubhuv"); wcscpy(r->szCopyrightInfo, L"Dubhuv");
        r->u32MajorVersion = r->u32MinInputConnections = r->u32MaxInputConnections = r->u32MinOutputConnections = r->u32MaxOutputConnections = r->u32NumAPOInterfaces = 1; r->u32MaxInstances = 0xFFFFFFFF; r->iidAPOInterfaceList[0] = IID_Apo; return S_OK;
    }
    HRESULT __stdcall Initialize(UINT32 n, BYTE* d) override { if (init) return APO_ALREADY; if (n && !d) return E_INVALIDARG; if (music) whose(n, d); init = true; return S_OK; }
    void whose(UINT32 n, const BYTE* d) {          // qué salida es, para usar su propia curva
        struct Init { UINT32 size; CLSID clsid; IPropertyStore* props; }; Init i; if (n < sizeof i) return; memcpy(&i, d, sizeof i); if (i.size < sizeof i || !i.props) return;
        static const PROPERTYKEY K = {{0x1DA5D803, 0xD492, 0x4EDD, {0x8C, 0x23, 0xE0, 0xC0, 0xFF, 0xEE, 0x7F, 0x0E}}, 4}; PROPVARIANT v; PropVariantInit(&v); if (SUCCEEDED(i.props->GetValue(K, &v)) && v.vt == VT_LPWSTR && v.pwszVal && wcslen(v.pwszVal) == 38 && !wcspbrk(v.pwszVal, L"\\/:.")) endpoint = v.pwszVal; PropVariantClear(&v);
    }
    static bool shape(IAudioMediaType* t, UNCOMPRESSEDAUDIOFORMAT& f) { static const GUID FL = {3, 0, 0x10, {0x80, 0, 0, 0xAA, 0, 0x38, 0x9B, 0x71}}; return t && SUCCEEDED(t->GetUncompressedAudioFormat(&f)) && f.guidFormatType == FL && f.dwBytesPerSampleContainer == 4 && f.dwSamplesPerFrame && f.dwSamplesPerFrame <= 32; }
    HRESULT fits(IAudioMediaType* other, IAudioMediaType* want, IAudioMediaType** ok) {
        if (!want || !ok) return E_POINTER; *ok = nullptr; UNCOMPRESSEDAUDIOFORMAT a, b; if (!shape(want, a)) return APO_FORMAT;
        if (other && shape(other, b) && (a.dwSamplesPerFrame != b.dwSamplesPerFrame || a.fFramesPerSecond != b.fFramesPerSecond)) { other->AddRef(); *ok = other; return S_FALSE; }   // entrada y salida, iguales
        want->AddRef(); *ok = want; return S_OK;
    }
    HRESULT __stdcall IsInputFormatSupported(IAudioMediaType* o, IAudioMediaType* w, IAudioMediaType** ok) override { return fits(o, w, ok); }
    HRESULT __stdcall IsOutputFormatSupported(IAudioMediaType* o, IAudioMediaType* w, IAudioMediaType** ok) override { return fits(o, w, ok); }
    HRESULT __stdcall GetInputChannelCount(UINT32* n) override { if (!n) return E_POINTER; *n = ch; return S_OK; }

    // ----- Preparación: aquí sí se puede reservar memoria -----
    HRESULT __stdcall LockForProcess(UINT32 ni, APO_CONNECTION_DESCRIPTOR** in, UINT32 no, APO_CONNECTION_DESCRIPTOR** out) override {
        std::lock_guard<std::mutex> l(m); if (!init) return APO_NOTINIT; if (locked) return APO_LOCKED; if (ni != 1 || no != 1 || !in || !out || !in[0] || !out[0]) return APO_CONNECTIONS;
        UNCOMPRESSEDAUDIOFORMAT a, b; if (!shape(in[0]->pFormat, a) || !shape(out[0]->pFormat, b) || a.dwSamplesPerFrame != b.dwSamplesPerFrame || a.fFramesPerSecond != b.fFramesPerSecond) return APO_FORMAT;
        ch = a.dwSamplesPerFrame; most = in[0]->u32MaxFrameCount; dir = folder(); quiet = 0; if (music) { pass = false; tone.open(a.fFramesPerSecond); Tones t; readTones(dir, endpoint, t); tnext = t; seen = seq = 0; tones(t, true); quit = CreateEventW(0, 1, 0, 0); th = CreateThread(0, 65536, watch, this, STACK_SIZE_PARAM_IS_A_RESERVATION, 0); locked = true; return S_OK; }
        pass = a.fFramesPerSecond != 48000; if (!den.open()) return E_OUTOFMEMORY; cur = -1;
        live = Sheet(); readSheet(dir, live); next = live; seen = seq = 0; apply(); if (!pass) { quit = CreateEventW(0, 1, 0, 0); th = CreateThread(0, 65536, watch, this, STACK_SIZE_PARAM_IS_A_RESERVATION, 0); }
        locked = true; return S_OK;
    }
    HRESULT __stdcall UnlockForProcess() override { std::lock_guard<std::mutex> l(m); if (!locked) return APO_UNLOCKED; stop(); locked = false; return S_OK; }
    void stop() { if (th) { SetEvent(quit); WaitForSingleObject(th, INFINITE); CloseHandle(th); th = nullptr; } if (quit) { CloseHandle(quit); quit = nullptr; } }
    static DWORD WINAPI watch(void* p) {           // duerme hasta que Dubhuv guarda un cambio
        auto f = (Filter*)p; HANDLE c = FindFirstChangeNotificationW(f->dir.c_str(), FALSE, FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_FILE_NAME); if (c == INVALID_HANDLE_VALUE) return 0; HANDLE w[2] = {f->quit, c};
        do { if (f->music) { Tones t; if (readTones(f->dir, f->endpoint, t)) { f->seq.fetch_add(1); std::atomic_thread_fence(std::memory_order_seq_cst); f->tnext = t; f->seq.fetch_add(1); } continue; } Sheet s; if (readSheet(f->dir, s)) { f->seq.fetch_add(1); std::atomic_thread_fence(std::memory_order_seq_cst); f->next = s; f->seq.fetch_add(1); } } while (WaitForMultipleObjects(2, w, FALSE, INFINITE) == WAIT_OBJECT_0 + 1 && FindNextChangeNotification(c)); FindCloseChangeNotification(c); return 0;
    }
    void tones(const Tones& t, bool jump) { static const int Z[5] = {}; tone.tune(t.on ? t.g : Z, jump); }
    void apply() { static const int Z[5] = {}; if (cur != live.prof) { cur = live.prof; dsp = Dsp(PROF[cur]); } dsp.tune(live.eqOn ? live.eq[cur] : Z); }

    // ----- Hilo de audio -----
    void __stdcall APOProcess(UINT32 ni, APO_CONNECTION_PROPERTY** in, UINT32 no, APO_CONNECTION_PROPERTY** out) override {
        if (!ni || !no || !locked) return; auto& i = *in[0]; auto& o = *out[0]; UINT32 n = i.u32ValidFrameCount; o.u32ValidFrameCount = n; o.u32BufferFlags = i.u32BufferFlags; if (i.u32BufferFlags == BUFFER_INVALID || !n) return;
        auto x = (const float*)i.pBuffer; auto y = (float*)o.pBuffer; bool mute = i.u32BufferFlags == BUFFER_SILENT;
        if (music) {
            unsigned q = seq.load(std::memory_order_acquire); if (q != seen && !(q & 1)) { Tones t = tnext; std::atomic_thread_fence(std::memory_order_acquire); if (seq.load() == q) { seen = q; tones(t, false); } }
            quiet = mute ? std::min(quiet + (int)n, 1 << 24) : 0; if (mute) { memset(y, 0, n * ch * 4); if (quiet > 24000) return; x = y; }   // deja terminar la cola del sonido y luego no gasta nada
            unsigned csr = _mm_getcsr(); _mm_setcsr(csr | 0x8040); tone.run(x, y, n, ch); _mm_setcsr(csr); o.u32BufferFlags = BUFFER_VALID; return;
        }
        unsigned q = seq.load(std::memory_order_acquire); if (q != seen && !(q & 1)) { Sheet s = next; std::atomic_thread_fence(std::memory_order_acquire); if (seq.load() == q) { bool fresh = (!live.on || !live.noise) && s.on && s.noise; seen = q; live = s; apply(); if (fresh) den.open(); } }
        if (pass || !live.on) { if (mute) memset(y, 0, n * ch * 4); else if (x != y) memcpy(y, x, n * ch * 4); return; }
        quiet = mute ? std::min(quiet + (int)n, 1 << 24) : 0; if (quiet > 96000) { memset(y, 0, n * ch * 4); return; }   // micrófono silenciado: no gasta nada
        unsigned csr = _mm_getcsr(); _mm_setcsr(csr | 0x8040); float keep = KEEP[live.noise], k = 1.f / ch; bool bad = false;
        for (UINT32 f = 0; f < n; f++) { float s = 0; if (!mute) { for (int c = 0; c < ch; c++) s += x[f * ch + c]; s *= k; if (!(fabsf(s) < 16)) s = 0; } if (live.noise) s = den.run(s, keep); s = dsp.run(s); if (!(fabsf(s) <= 1)) { s = 0; bad = true; } for (int c = 0; c < ch; c++) y[f * ch + c] = s; }
        if (bad) { cur = -1; apply(); } _mm_setcsr(csr); o.u32BufferFlags = BUFFER_VALID;
    }
    UINT32 __stdcall CalcInputFrames(UINT32 n) override { return n; }
    UINT32 __stdcall CalcOutputFrames(UINT32 n) override { return n; }
};
struct Factory final : IClassFactory {
    bool music; explicit Factory(bool m) : music(m) {}
    HRESULT __stdcall QueryInterface(REFIID r, void** o) override { if (!o) return E_POINTER; *o = r == IID_IUnknown || r == IID_IClassFactory ? this : nullptr; return *o ? S_OK : E_NOINTERFACE; }
    ULONG __stdcall AddRef() override { return 2; } ULONG __stdcall Release() override { return 1; }
    HRESULT __stdcall CreateInstance(IUnknown* outer, REFIID r, void** o) override { if (!o) return E_POINTER; *o = nullptr; if (outer && r != IID_IUnknown) return CLASS_E_NOAGGREGATION; auto f = new (std::nothrow) Filter(outer, music); if (!f) return E_OUTOFMEMORY; HRESULT h = f->query(r, o); f->inner.Release(); return h; }
    HRESULT __stdcall LockServer(BOOL b) override { objects += b ? 1 : -1; return S_OK; }
};
extern "C" HRESULT __stdcall DllGetClassObject(REFCLSID c, REFIID r, void** o) { static Factory f(false), g(true); if (o) *o = nullptr; return c == CLSID_Dubhuv ? f.QueryInterface(r, o) : c == CLSID_Tone ? g.QueryInterface(r, o) : CLASS_E_CLASSNOTAVAILABLE; }
extern "C" HRESULT __stdcall DllCanUnloadNow() { return objects ? S_FALSE : S_OK; }
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, void*) { if (r == DLL_PROCESS_ATTACH) { self = h; DisableThreadLibraryCalls(h); } return TRUE; }
