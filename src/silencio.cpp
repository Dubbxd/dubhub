// SPDX-License-Identifier: GPL-3.0-only
// Aviso "estás en silencio": duerme casi siempre. Solo escucha si un micrófono está silenciado Y otra app lo está usando.
// Un micrófono silenciado no entrega nada, así que oye por otro (la cámara, por ejemplo). Mide si hay voz; no guarda ni envía sonido.
#include "core.h"
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <audiopolicy.h>
#include <endpointvolume.h>
#include <functiondiscoverykeys_devpkey.h>
#ifdef PRUEBA
#include <cstdio>
#endif
using std::max; using std::min;
struct Meter : IUnknown { virtual HRESULT STDMETHODCALLTYPE GetPeakValue(float*) = 0; };
static const GUID IID_Meter = {0xC02216F6, 0x8C67, 0x4B5B, {0x9D, 0, 0xD0, 8, 0xE7, 0x3E, 0, 0x64}};
#define HR(x) do { HRESULT h_ = (x); if (FAILED(h_)) throw h_; } while (0)

void Hear::block(bool echo) {                      // 64 ms a 8 kHz: ¿suena más que el fondo y con tono de voz?
    float s = 0; for (float x : b) s += x * x; float db = 10 * log10f(s / N + 1e-12f); if (noise > 0) noise = db; bool v = false;
    if (!echo && db > max(-58.f, noise + 8)) { float best = 0; for (int l = 20; l <= 100; l++) { float c = 0, e = 0, f = 0; for (int i = 0; i + l < N; i++) { c += b[i] * b[i + l]; e += b[i] * b[i]; f += b[i + l] * b[i + l]; } best = max(best, c / sqrtf(e * f + 1e-12f)); } v = best > .5f; }
    noise += (db < noise ? .3f : .01f) * (db - noise); hist = (hist << 1 | v) & 0xFFFF; speaking = __builtin_popcount(hist) >= 8;   // 8 de los últimos 16 trozos: un golpe o una tecla no basta
}
void Hear::feed(const float* x, int n, bool echo) { for (int i = 0; i < n; i++) { acc += x ? x[i] : 0; if (++k < 6) continue; float y = acc / 6; acc = 0; k = 0; hp += .08f * (y - hp); b[c] = y - hp; if (++c == N) { c = 0; block(echo); } } }

struct VolWatch final : IAudioEndpointVolumeCallback {
    HANDLE ev; LONG n = 1; explicit VolWatch(HANDLE e) : ev(e) {}
    ULONG WINAPI AddRef() override { return InterlockedIncrement(&n); } ULONG WINAPI Release() override { LONG k = InterlockedDecrement(&n); if (!k) delete this; return k; }
    HRESULT WINAPI QueryInterface(REFIID i, void** o) override { if (i == __uuidof(IUnknown) || i == __uuidof(IAudioEndpointVolumeCallback)) { *o = this; AddRef(); return S_OK; } *o = 0; return E_NOINTERFACE; }
    HRESULT WINAPI OnNotify(PAUDIO_VOLUME_NOTIFICATION_DATA) override { SetEvent(ev); return S_OK; }
};
struct MicEnd { wstring id; int rank; Com<IMMDevice> d; Com<IAudioEndpointVolume> v; };
static HANDLE wake = CreateEventW(0, 0, 0, 0); static std::atomic<bool> quit{false}, stale{true}, hush{false}; static std::thread th; static std::function<void(wstring, wstring)> tell;

static UINT form(IMMDevice* d) { Com<IPropertyStore> p; PROPVARIANT v; PropVariantInit(&v); static const PROPERTYKEY K = {{0x1da5d803, 0xd492, 0x4edd, {0x8c, 0x23, 0xe0, 0xc0, 0xff, 0xee, 0x7f, 0x0e}}, 0}; if (FAILED(d->OpenPropertyStore(STGM_READ, &p)) || FAILED(p->GetValue(K, &v)) || v.vt != VT_UI4) return 0; return v.ulVal; }
static wstring userOf(IMMDevice* d) {              // qué otra app está usando este micrófono ahora
    Com<IAudioSessionManager2> m; Com<IAudioSessionEnumerator> e; int k = 0; if (FAILED(d->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, 0, (void**)&m)) || FAILED(m->GetSessionEnumerator(&e))) return L""; e->GetCount(&k);
    for (int j = 0; j < k; j++) { Com<IAudioSessionControl> c; Com<IAudioSessionControl2> c2; AudioSessionState st; DWORD pid = 0; if (FAILED(e->GetSession(j, &c)) || FAILED(c->GetState(&st)) || st != AudioSessionStateActive || FAILED(c->QueryInterface(__uuidof(IAudioSessionControl2), (void**)&c2))) continue; c2->GetProcessId(&pid); if (!pid || pid == GetCurrentProcessId()) continue; wstring n = appName(pathOf(pid)); return n.empty() ? L"otra app" : n; }
    return L"";
}
static void listen(IMMDeviceEnumerator* en, IMMDevice* ear, const std::function<bool()>& still, const wstring& id, const wstring& app) {
    Com<IAudioClient> c; Com<IAudioCaptureClient> cap; HR(ear->Activate(__uuidof(IAudioClient), CLSCTX_ALL, 0, (void**)&c)); WAVEFORMATEX f = {3, 1, 48000, 192000, 4, 32, 0};
    HR(c->Initialize(AUDCLNT_SHAREMODE_SHARED, 0x88000000, 3000000, 0, &f, 0)); HR(c->GetService(__uuidof(IAudioCaptureClient), (void**)&cap)); HR(c->Start());
    Com<IMMDevice> out; Com<Meter> meter; Com<IAudioEndpointVolume> vol; if (SUCCEEDED(en->GetDefaultAudioEndpoint(eRender, eConsole, &out))) { UINT t = form(out.p); if (t != 3 && t != 5) { out->Activate(IID_Meter, CLSCTX_ALL, 0, (void**)&meter); out->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, 0, (void**)&vol); } }   // con altavoces, la voz de los demás no cuenta como tuya
    Hear h; ULONGLONG told = 0, look = GetTickCount64(), loud = 0; bool ok = true;
#ifdef PRUEBA
    vector<float> wav; size_t at = 0; if (const wchar_t* p = _wgetenv(L"DUBHUV_OIDO")) if (FILE* q = _wfopen(p, L"rb")) { fseek(q, 0, SEEK_END); wav.resize(ftell(q) / 4); rewind(q); wav.resize(fread(wav.data(), 4, wav.size(), q)); fclose(q); }
#endif
    while (ok) {
        DWORD w = WaitForSingleObject(wake, 100); if (quit || stale || hush) break; ULONGLONG now = GetTickCount64(); if (w == WAIT_OBJECT_0 || now - look > 3000) { look = now; if (!still()) break; }
        float pk = 0; if (meter && SUCCEEDED(meter->GetPeakValue(&pk)) && pk > .01f) { BOOL m = 0; if (!vol || FAILED(vol->GetMute(&m)) || !m) loud = now; } UINT32 n = 0; HR(cap->GetNextPacketSize(&n));
        while (n) { BYTE* b; UINT32 k; DWORD fl; HR(cap->GetBuffer(&b, &k, &fl, 0, 0)); const float* x = fl & AUDCLNT_BUFFERFLAGS_SILENT ? nullptr : (float*)b;
#ifdef PRUEBA
            if (!wav.empty()) { if (at + k > wav.size()) at = 0; x = wav.data() + at; at += k; }
#endif
            h.feed(x, k, loud && now - loud < 500); cap->ReleaseBuffer(k); HR(cap->GetNextPacketSize(&n)); }
        if (h.speaking && (!told || now - told > 30000)) { told = now; tell(id, app); }
    }
    c->Stop(); tell(L"", L"");
}
static void mics(IMMDeviceEnumerator* en, vector<MicEnd>& l, VolWatch* cb) {
    Com<IMMDeviceCollection> col; UINT n = 0; if (SUCCEEDED(en->EnumAudioEndpoints(eCapture, DEVICE_STATE_ACTIVE, &col))) col->GetCount(&n);
            for (UINT i = 0; i < n; i++) { MicEnd m; LPWSTR s = 0; if (FAILED(col->Item(i, &m.d)) || FAILED(m.d->GetId(&s))) continue; m.id = s; CoTaskMemFree(s); if (FAILED(m.d->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, 0, (void**)&m.v))) continue;
                Com<IPropertyStore> p; PROPVARIANT v; PropVariantInit(&v); wstring name; if (SUCCEEDED(m.d->OpenPropertyStore(STGM_READ, &p)) && SUCCEEDED(p->GetValue(PKEY_Device_FriendlyName, &v)) && v.vt == VT_LPWSTR) name = v.pwszVal; PropVariantClear(&v); static const PROPERTYKEY Bus = {PKEY_Device_FriendlyName.fmtid, 24}; wstring bus; if (p && SUCCEEDED(p->GetValue(Bus, &v)) && v.vt == VT_LPWSTR) bus = v.pwszVal; PropVariantClear(&v);
                UINT t = form(m.d.p); m.rank = has(name, L"cable") || has(name, L"voicemeeter") ? -1 : t == 5 || t == 3 || has(name, L"cetra") || handsFree(bus, name) ? 0 : has(name, L"camera") || has(name, L"webcam") ? 2 : 1;   // no sirven de oído: -1 cable virtual, 0 audífonos
                m.v->RegisterControlChangeNotify(cb); l.push_back(m); }
}
static void loop() {
    CoInitializeEx(0, COINIT_MULTITHREADED); { Com<IMMDeviceEnumerator> en; vector<MicEnd> l; auto* cb = new VolWatch(wake); CoCreateInstance(__uuidof(MMDeviceEnumerator), 0, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&en);
    auto drop = [&] { for (auto& m : l) m.v->UnregisterControlChangeNotify(cb); l.clear(); }; auto off = [](const MicEnd& m) { BOOL b = 0; return SUCCEEDED(m.v->GetMute(&b)) && b; };
    while (en && !quit) {
        if (stale.exchange(false)) { drop(); mics(en.p, l, cb); }
        const MicEnd *mute = 0, *ear = 0; bool any = false; wstring app; for (auto& m : l) { if (off(m)) { any = true; if (!mute) { app = userOf(m.d.p); if (!app.empty()) mute = &m; } } else if (m.rank > 0 && (!ear || m.rank > ear->rank)) ear = &m; }
        if (!mute) hush = false;
        if (mute && ear && !hush) { try { listen(en.p, ear->d.p, [&] { return off(*mute) && !off(*ear) && !userOf(mute->d.p).empty(); }, mute->id, app); } catch (HRESULT) { tell(L"", L""); if (!quit && !stale) WaitForSingleObject(wake, 5000); } continue; }
        WaitForSingleObject(wake, any ? 3000 : INFINITE);
    }
    drop(); cb->Release(); } CoUninitialize();
}
void guard(bool on, std::function<void(wstring, wstring)> f) { if (th.joinable()) { quit = true; SetEvent(wake); th.join(); } if (on) { quit = false; stale = true; tell = f; ResetEvent(wake); th = std::thread(loop); } }
void guardHush() { hush = true; SetEvent(wake); }
void guardRefresh() { stale = true; SetEvent(wake); }

// ---------- Pulsar para hablar ----------
// Solo pregunta a Windows por la tecla elegida; no lee las demás. Cierra todos los micrófonos y los abre mientras se mantiene.
std::atomic<bool> pttBlock{false}; static std::atomic<int> pKey{0}; static std::atomic<bool> pQuit{false}, pStale{true}; static HANDLE pWake = CreateEventW(0, 0, 0, 0); static std::thread pth;
static void hold(vector<wstring> open, std::function<void(bool, vector<wstring>)> f) {
    CoInitializeEx(0, COINIT_MULTITHREADED); { Com<IMMDeviceEnumerator> en; vector<MicEnd> l; auto* cb = new VolWatch(pWake); CoCreateInstance(__uuidof(MMDeviceEnumerator), 0, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&en);
    auto drop = [&] { for (auto& m : l) m.v->UnregisterControlChangeNotify(cb); l.clear(); }; auto mine = [&](const MicEnd& m) { return std::find(open.begin(), open.end(), m.id) != open.end(); };
    auto set = [&](bool on) { for (auto& m : l) if (mine(m)) { BOOL b = 0; if (SUCCEEDED(m.v->GetMute(&b)) && !!b == on) m.v->SetMute(!on, 0); } };
    int was = -1; ULONGLONG up = 0; bool check = true;
    if (en) do {
        if (pStale.exchange(false)) { drop(); mics(en.p, l, cb); for (auto& m : l) { BOOL b = 1; if (m.rank >= 0 && !mine(m) && SUCCEEDED(m.v->GetMute(&b)) && !b) open.push_back(m.id); } f(was == 1, open); check = true; }   // primero se apunta qué abrir, por si la app se cierra de golpe
        if (pQuit) break; ULONGLONG now = GetTickCount64(); if (GetAsyncKeyState(pKey) & 0x8000) up = now + 200; bool on = up > now && !pttBlock;   // 200 ms de margen para no cortar el final de la frase
        if (on != was || check) { set(on); if (on != was) f(on, open); was = on; }
        check = WaitForSingleObject(pWake, 12) == WAIT_OBJECT_0;
    } while (true);
    if (!pttBlock) set(true); drop(); cb->Release(); } CoUninitialize();
}
void ptt(int key, vector<wstring> open, std::function<void(bool, vector<wstring>)> f) { if (key && pth.joinable()) { pKey = key; return; } if (pth.joinable()) { pQuit = true; SetEvent(pWake); pth.join(); } if (key) { pKey = key; pQuit = false; pStale = true; pth = std::thread(hold, open, f); } }
void pttRefresh() { pStale = true; SetEvent(pWake); }
