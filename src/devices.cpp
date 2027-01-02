// SPDX-License-Identifier: GPL-3.0-only
#include "canal.h"
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <audiopolicy.h>
#include <endpointvolume.h>
#include <dshow.h>
#include <physicalmonitorenumerationapi.h>
#include <lowlevelmonitorconfigurationapi.h>
#include <setupapi.h>
#include <cfgmgr32.h>
#include <hidsdi.h>
#include <winioctl.h>
#include <winsock2.h>
#include <ws2ipdef.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <condition_variable>
#include <deque>
#include <set>
#include <map>
#include <strings.h>
#include <array>
#include <cstdarg>
using std::make_shared; using std::max; using std::min;

wstring fmt(const wchar_t* f, ...) { wchar_t b[1024]; va_list a; va_start(a, f); int n = _vsnwprintf(b, 1023, f, a); va_end(a); b[n < 0 ? 1023 : n] = 0; return b; }
static wstring low(wstring s) { CharLowerBuffW(&s[0], s.size()); return s; }
bool has(const wstring& a, const wchar_t* b) { return low(a).find(low(b)) != wstring::npos; }

// ---------- Hilo de aparatos ----------
static std::mutex qm; static std::condition_variable qc; static std::deque<std::function<void()>> q;
void post(std::function<void()> f) {
    static std::once_flag once; std::call_once(once, [] { std::thread([] {
        CoInitializeEx(0, COINIT_MULTITHREADED);
        for (;;) { std::function<void()> x; { std::unique_lock<std::mutex> l(qm); qc.wait(l, [] { return !q.empty(); }); x = std::move(q.front()); q.pop_front(); } try { x(); } catch (...) {} }
    }).detach(); });
    { std::lock_guard<std::mutex> l(qm); q.push_back(std::move(f)); } qc.notify_one();
}
void readItem(const ItemP& i) {
    for (auto& c : i->ctls) if (c->read && !c->pend) {
        Val v; wstring e; try { v = c->read(); } catch (Err& x) { e = x.msg; }
        ui([=] { if (c->pend || GetTickCount64() - c->at < 1500) return; c->err = e; if (e.empty()) { c->val = v.v; if (!v.text.empty()) c->text = v.text; } });
    }
}

void readPower(const ItemP& i) {                   // solo la carga: si el aparato se durmió, queda lo último que dijo, sin el rayo
    for (auto n : {L"Batería", L"Energía"}) if (auto c = i->get(n); c && c->read) { Val v; bool ok = true; try { v = c->read(); } catch (Err&) { ok = false; }
        ui([=] { if (ok) { c->err.clear(); c->val = v.v; if (!v.text.empty()) c->text = v.text; } else if (size_t p = c->text.find(L','); p != wstring::npos) c->text.resize(p); }); }
}

// ---------- Audio ----------
static const PROPERTYKEY FriendlyName = {{0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}}, 14};
struct DECLSPEC_UUID("f8679f50-850a-41cf-9c72-430f290290c8") IPolicyConfig : IUnknown {   // cambia el aparato principal de Windows
    virtual HRESULT WINAPI a0() = 0; virtual HRESULT WINAPI a1() = 0; virtual HRESULT WINAPI a2() = 0; virtual HRESULT WINAPI a3() = 0; virtual HRESULT WINAPI a4() = 0;
    virtual HRESULT WINAPI a5() = 0; virtual HRESULT WINAPI a6() = 0; virtual HRESULT WINAPI a7() = 0; virtual HRESULT WINAPI a8() = 0; virtual HRESULT WINAPI a9() = 0;
    virtual HRESULT WINAPI SetDefaultEndpoint(LPCWSTR id, ERole r) = 0;
};
static const GUID IID_Policy = {0xf8679f50, 0x850a, 0x41cf, {0x9c, 0x72, 0x43, 0x0f, 0x29, 0x02, 0x90, 0xc8}}, CLSID_Policy = {0x870af99c, 0x171d, 0x4f9e, {0xaf, 0x0d, 0xe6, 0x3d, 0xf4, 0x0c, 0x2b, 0xc9}};
static Com<IMMDeviceEnumerator> devEnum() { Com<IMMDeviceEnumerator> e; check(CoCreateInstance(__uuidof(MMDeviceEnumerator), 0, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&e)); return e; }
static wstring idOf(IMMDevice* d) { LPWSTR s = 0; if (FAILED(d->GetId(&s))) return L""; wstring r = s; CoTaskMemFree(s); return r; }
static wstring defOf(EDataFlow f, ERole r) { Com<IMMDevice> d; return SUCCEEDED(devEnum()->GetDefaultAudioEndpoint(f, r, &d)) ? idOf(d.p) : L""; }
wstring defaultOut() { try { return defOf(eRender, eConsole); } catch (Err&) { return L""; } }
static bool worn(IPropertyStore* st, const wstring& name) {   // auriculares o cascos, según Windows o según el catálogo
    static const PROPERTYKEY Form = {{0x1da5d803, 0xd492, 0x4edd, {0x8c, 0x23, 0xe0, 0xc0, 0xff, 0xee, 0x7f, 0x0e}}, 0}; PROPVARIANT p; PropVariantInit(&p); bool r = st && SUCCEEDED(st->GetValue(Form, &p)) && p.vt == VT_UI4 && (p.ulVal == 3 || p.ulVal == 5); PropVariantClear(&p); return r || model(L"a", name, L"");
}
bool handsFree(const wstring& bus, const wstring& name) { return has(bus, L"BTH") || has(name, L"hands-free") || has(name, L"manos libres") || has(name, L"airpods"); }
// ---------- Balance por Bluetooth ----------
// Muchos audífonos Bluetooth reciben un solo volumen para los dos lados, así que el balance de Windows no les llega. Dubhub baja un lado en el sonido de cada app, antes de enviarlo
struct Sides final : IAudioSessionNotification {
    LONG n = 1; ULONG WINAPI AddRef() override { return InterlockedIncrement(&n); } ULONG WINAPI Release() override { LONG k = InterlockedDecrement(&n); if (!k) delete this; return k; }
    HRESULT WINAPI QueryInterface(REFIID i, void** o) override { if (i == __uuidof(IUnknown) || i == __uuidof(IAudioSessionNotification)) { *o = this; AddRef(); return S_OK; } *o = 0; return E_NOINTERFACE; }
    HRESULT WINAPI OnSessionCreated(IAudioSessionControl* c) override { if (c) { c->AddRef(); post([c] { lean(c, bal); c->Release(); }); } return S_OK; }   // una app que empieza a sonar después
    static void lean(IAudioSessionControl* c, int b) {
        Com<IChannelAudioVolume> v; UINT32 k = 0; if (FAILED(c->QueryInterface(__uuidof(IChannelAudioVolume), (void**)&v)) || FAILED(v->GetChannelCount(&k)) || k < 2) return;
        float g[2] = {min(1.f, 1 - b / 100.f), min(1.f, 1 + b / 100.f)}; for (UINT32 i = 0; i < k; i++) if (i < 2 || i > 3) v->SetChannelVolume(i, g[i % 2], 0);   // el centro y los graves no tienen lado
    }
    static int bal; static wstring id; static Com<IAudioSessionManager2> m; static Sides* w;
    static bool all() { Com<IAudioSessionEnumerator> e; int k = 0; if (!m || FAILED(m->GetSessionEnumerator(&e)) || FAILED(e->GetCount(&k))) return false; for (int j = 0; j < k; j++) { Com<IAudioSessionControl> c; if (SUCCEEDED(e->GetSession(j, &c))) lean(c.p, bal); } return true; }
    static void off() { bal = 0; if (!m) return; m->UnregisterSessionNotification(w); all(); w->Release(); w = 0; m = Com<IAudioSessionManager2>(); id.clear(); }
    static void set(const wstring& to, int b) {
        if (m && id != to) off(); bal = b; if (!b) { if (m) off(); return; } if (m && all()) return; if (m) off(), bal = b;
        Com<IMMDevice> d; check(devEnum()->GetDevice(to.c_str(), &d)); check(d->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, 0, (void**)&m)); w = new Sides; id = to; m->RegisterSessionNotification(w); if (!all()) throw Err{L"Windows no dejó cambiar el balance"};
    }
};
int Sides::bal = 0; wstring Sides::id; Com<IAudioSessionManager2> Sides::m; Sides* Sides::w = 0;
void sidesOff() { Sides::off(); }                    // al salir, las apps vuelven a sonar igual por los dos lados
static void scanAudio(vector<ItemP>& r) {
    auto en = devEnum(); bool kept = false;
    for (EDataFlow fl : {eCapture, eRender}) {
        Com<IMMDeviceCollection> col; UINT n = 0; if (FAILED(en->EnumAudioEndpoints(fl, DEVICE_STATE_ACTIVE, &col))) continue; col->GetCount(&n);
        for (UINT i = 0; i < n; i++) {
            Com<IMMDevice> d; Com<IPropertyStore> st; Com<IAudioEndpointVolume> v; if (FAILED(col->Item(i, &d)) || FAILED(d->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, 0, (void**)&v))) continue;
            auto it = make_shared<Item>(); it->group = fl == eCapture ? G::Mic : G::Out; it->id = idOf(d.p); wstring id = it->id; bool air = false;
            if (SUCCEEDED(d->OpenPropertyStore(STGM_READ, &st))) { PROPVARIANT p; PropVariantInit(&p); if (SUCCEEDED(st->GetValue(FriendlyName, &p)) && p.vt == VT_LPWSTR) it->name = p.pwszVal; PropVariantClear(&p); }
            if (st) {                              // de qué aparato es y por dónde va conectado
                static const PROPERTYKEY Box = {{0x8c7ed206, 0x3f8a, 0x4827, {0xb3, 0xab, 0xae, 0x9e, 0x1f, 0xae, 0xfc, 0x6c}}, 2}, Bus = {{0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}}, 24}, Form = {{0x1da5d803, 0xd492, 0x4edd, {0x8c, 0x23, 0xe0, 0xc0, 0xff, 0xee, 0x7f, 0x0e}}, 0};
                PROPVARIANT p; wchar_t b[64]; wstring bus; int form = -1; PropVariantInit(&p); if (SUCCEEDED(st->GetValue(Box, &p)) && p.vt == VT_CLSID && StringFromGUID2(*p.puuid, b, 64)) it->box = b; PropVariantClear(&p); if (SUCCEEDED(st->GetValue(Bus, &p)) && p.vt == VT_LPWSTR) bus = p.pwszVal; PropVariantClear(&p); if (SUCCEEDED(st->GetValue(Form, &p)) && p.vt == VT_UI4) form = p.ulVal; PropVariantClear(&p);
                air = handsFree(bus, it->name); it->hands = fl == eCapture && air; if (isLaptop()) it->built = fl == eCapture ? builtInMic(it->name, bus) : form == 1 && !has(bus, L"USB") && !has(bus, L"BTH"); }
            auto vol = it->add(L"Volumen", Kind::Range), c = vol; c->unit = L" %"; c->read = [v] { float f; check(v->GetMasterVolumeLevelScalar(&f)); return Val{(int)lroundf(f * 100), L""}; }; c->write = [v](int x) { check(v->SetMasterVolumeLevelScalar(x / 100.f, 0)); };
            it->ears = worn(st.p, it->name); UINT ch = 0; if (fl == eRender && SUCCEEDED(v->GetChannelCount(&ch)) && ch == 2 && it->ears) {   // solo en lo que se lleva puesto: baja el lado contrario
                c = it->add(L"Balance", Kind::Range); c->min = -100; auto last = make_shared<int>(0);
                c->read = [v, last] { float a, b; check(v->GetChannelVolumeLevelScalar(0, &a)); check(v->GetChannelVolumeLevelScalar(1, &b)); float m = max(a, b); if (m > .005f) *last = (int)lroundf((b - a) / m * 100); return Val{*last, L""}; };
                c->write = [v, last](int x) { float m; check(v->GetMasterVolumeLevelScalar(&m)); *last = x; check(v->SetChannelVolumeLevelScalar(0, m * min(1.f, 1 - x / 100.f), 0)); check(v->SetChannelVolumeLevelScalar(1, m * min(1.f, 1 + x / 100.f), 0)); };
                vol->write = [v, last](int x) {      // cada lado por separado: así llegar a cero no borra el balance
                    float a, b, to = x / 100.f; check(v->GetChannelVolumeLevelScalar(0, &a)); check(v->GetChannelVolumeLevelScalar(1, &b)); float m = max(a, b); if (m > .005f) *last = (int)lroundf((b - a) / m * 100);
                    check(v->SetChannelVolumeLevelScalar(0, to * min(1.f, 1 - *last / 100.f), 0)); check(v->SetChannelVolumeLevelScalar(1, to * min(1.f, 1 + *last / 100.f), 0)); };
#ifdef PRUEBA
                air |= !!_wgetenv(L"PORLADOS");
#endif
                if (air) {
                    wstring key = L"lados|" + id; int b = recall(key) < 0 ? 0 : recall(key) - 100;
                    vol->write = [v](int x) { check(v->SetChannelVolumeLevelScalar(0, x / 100.f, 0)); check(v->SetChannelVolumeLevelScalar(1, x / 100.f, 0)); };   // unos AirPods no hacían caso al volumen general, y sí al de cada lado
                    c->read = [key] { return Val{recall(key) < 0 ? 0 : recall(key) - 100, L""}; }; c->write = [key, id](int x) { recall(key, x + 100, true); Sides::set(id, x); };
                    if (b) { kept = true; try { Sides::set(id, b); } catch (Err&) {} }
                }
            }
            c = it->add(L"Silenciado", Kind::Toggle); c->read = [v] { BOOL m; check(v->GetMute(&m)); return Val{m ? 1 : 0, L""}; }; c->write = [v](int x) { check(v->SetMute(x, 0)); };
            c = it->add(L"Principal", Kind::Toggle); c->read = [=] { return Val{defOf(fl, eConsole) == id && defOf(fl, eCommunications) == id, L""}; };
            c->write = [id](int x) { if (!x) return; Com<IPolicyConfig> p; check(CoCreateInstance(CLSID_Policy, 0, CLSCTX_ALL, IID_Policy, (void**)&p)); for (int k = 0; k < 3; k++) check(p->SetDefaultEndpoint(id.c_str(), (ERole)k)); };
            Com<IAudioClient> a; WAVEFORMATEX* f; if (SUCCEEDED(d->Activate(__uuidof(IAudioClient), CLSCTX_ALL, 0, (void**)&a)) && SUCCEEDED(a->GetMixFormat(&f))) { it->info(L"Formato", fmt(L"%g kHz, %d %ls", f->nSamplesPerSec / 1000.0, f->nChannels, f->nChannels == 1 ? L"canal" : L"canales")); CoTaskMemFree(f); }
            r.push_back(it);
        }
    }
    if (!kept) Sides::off();
}
struct Watch final : IAudioEndpointVolumeCallback {
    std::function<void()> f; LONG n = 1;
    ULONG WINAPI AddRef() override { return InterlockedIncrement(&n); } ULONG WINAPI Release() override { LONG k = InterlockedDecrement(&n); if (!k) delete this; return k; }
    HRESULT WINAPI QueryInterface(REFIID i, void** o) override { if (i == __uuidof(IUnknown) || i == __uuidof(IAudioEndpointVolumeCallback)) { *o = this; AddRef(); return S_OK; } *o = 0; return E_NOINTERFACE; }
    HRESULT WINAPI OnNotify(PAUDIO_VOLUME_NOTIFICATION_DATA) override { f(); return S_OK; }
};
void watchVolume(const wstring& id, std::function<void()> f) {
    static Com<IAudioEndpointVolume> v; static Watch* w = 0; if (w) { if (v) v->UnregisterControlChangeNotify(w); w->Release(); w = 0; } v = Com<IAudioEndpointVolume>();
    if (id.empty()) return; Com<IMMDevice> d; if (FAILED(devEnum()->GetDevice(id.c_str(), &d)) || FAILED(d->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, 0, (void**)&v))) return; w = new Watch; w->f = f; v->RegisterControlChangeNotify(w);
}

// ---------- Volumen por app ----------
struct AppVol { wstring name, path, sig; bool on = false; vector<Com<ISimpleAudioVolume>> v; };
vector<ItemP> scanApps() {
    vector<AppVol> l; Com<IMMDeviceCollection> col; UINT n = 0; try { check(devEnum()->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &col)); } catch (Err&) { return {}; } col->GetCount(&n);
    for (UINT i = 0; i < n; i++) {                 // una app puede sonar por varias salidas o con varios procesos: se juntan en un solo control
        Com<IMMDevice> d; Com<IAudioSessionManager2> m; Com<IAudioSessionEnumerator> e; int k = 0; if (FAILED(col->Item(i, &d)) || FAILED(d->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, 0, (void**)&m)) || FAILED(m->GetSessionEnumerator(&e))) continue; e->GetCount(&k);
        for (int j = 0; j < k; j++) {
            Com<IAudioSessionControl> c; Com<IAudioSessionControl2> c2; Com<ISimpleAudioVolume> v; AudioSessionState st; DWORD pid = 0; if (FAILED(e->GetSession(j, &c)) || FAILED(c->GetState(&st)) || st == AudioSessionStateExpired || FAILED(c->QueryInterface(__uuidof(IAudioSessionControl2), (void**)&c2)) || FAILED(c->QueryInterface(__uuidof(ISimpleAudioVolume), (void**)&v))) continue;
            bool sys = c2->IsSystemSoundsSession() == S_OK; c2->GetProcessId(&pid); if (!sys && (!pid || pid == GetCurrentProcessId())) continue; wstring p = sys ? L"" : pathOf(pid), name = sys ? L"Sonidos de Windows" : p.empty() ? L"" : appName(p);
            if (name.empty()) { LPWSTR s = 0; if (SUCCEEDED(c->GetDisplayName(&s)) && s) { name = s; CoTaskMemFree(s); } if (name.empty()) continue; } if (p.empty()) p = name;
            AppVol* a = 0; for (auto& x : l) if (x.path == p) a = &x; if (!a) { l.push_back({name, p}); a = &l.back(); } a->on |= st == AudioSessionStateActive; a->v.push_back(v); LPWSTR s = 0; if (SUCCEEDED(c2->GetSessionInstanceIdentifier(&s)) && s) { a->sig += s; CoTaskMemFree(s); }
        }
    }
    vector<ItemP> r; static const wchar_t* E = L"La app dejó de usar el sonido";
    for (auto& a : l) {
        auto it = make_shared<Item>(); it->group = G::App; it->name = a.name; it->id = a.path; it->note = a.sig; auto vs = a.v; auto c = it->add(a.name.c_str(), Kind::Range); c->unit = L" %"; c->text = a.on ? L"Sonando" : L"En pausa";
        c->read = [vs] { float m = 0, f; for (auto& v : vs) { check(v->GetMasterVolume(&f), E); m = max(m, f); } return Val{(int)lroundf(m * 100), L""}; }; c->write = [vs](int x) { for (auto& v : vs) check(v->SetMasterVolume(x / 100.f, 0), E); };
        c = it->add(L"Silenciado", Kind::Toggle); c->read = [vs] { BOOL b, all = 1; for (auto& v : vs) { check(v->GetMute(&b), E); all &= b; } return Val{all ? 1 : 0, L""}; }; c->write = [vs](int x) { for (auto& v : vs) check(v->SetMute(x, 0), E); };
        try { for (auto& k : it->ctls) k->val = k->read().v; } catch (Err&) { continue; } r.push_back(it);
    }
    std::sort(r.begin(), r.end(), [](const ItemP& a, const ItemP& b) { bool x = a->id == a->name, y = b->id == b->name; return x != y ? y : low(a->name) < low(b->name); }); return r;
}

#ifdef PRUEBA
struct Peaks : IUnknown { virtual HRESULT WINAPI peak(float*) = 0; virtual HRESULT WINAPI count(UINT*) = 0; virtual HRESULT WINAPI each(UINT32, float*) = 0; virtual HRESULT WINAPI hw(DWORD*) = 0; }; static const GUID IID_Peaks = {0xC02216F6, 0x8C67, 0x4B5B, {0x9D, 0x00, 0xD0, 0x08, 0xE7, 0x3E, 0x00, 0x64}};
int checkSides(const wchar_t* out) {                // un tono bajito por los dos lados y el medidor de Windows, que mira antes del volumen del aparato
    FILE* f = _wfopen(out, L"wb"); int bad = 0; auto t = [&](const char* q, bool ok, float a, float b) { bad += !ok; fprintf(f, "%s %s (izquierdo %.4f, derecho %.4f)\n", ok ? "bien " : "FALLO", q, a, b); };
    try { ItemP it; for (auto& i : scan(true)) if (i->group == G::Out && i->get(L"Balance")) { it = i; break; } if (!it) { fprintf(f, "FALLO no hay audifonos\n"); fclose(f); return 1; } auto b = it->get(L"Balance"); int was = b->read().v;
        Com<IMMDevice> d; Com<Peaks> mt; check(devEnum()->GetDevice(it->id.c_str(), &d)); check(d->Activate(IID_Peaks, CLSCTX_ALL, 0, (void**)&mt));
        struct Tone { Com<IAudioClient> c; Com<IAudioRenderClient> r; UINT32 n = 0; WAVEFORMATEX* w = 0; void open(IMMDevice* d) { GUID g; CoCreateGuid(&g); check(d->Activate(__uuidof(IAudioClient), CLSCTX_ALL, 0, (void**)&c)); check(c->GetMixFormat(&w)); check(c->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 2000000, 0, w, &g)); check(c->GetBufferSize(&n)); check(c->GetService(__uuidof(IAudioRenderClient), (void**)&r)); fill(); check(c->Start()); }
            void fill() { UINT32 p = 0; BYTE* b; c->GetCurrentPadding(&p); if (n > p && SUCCEEDED(r->GetBuffer(n - p, &b))) { float* o = (float*)b; for (UINT32 i = 0; i < (n - p) * w->nChannels; i++) o[i] = i / w->nChannels / 48 % 2 ? .01f : -.01f; r->ReleaseBuffer(n - p, 0); } } };
        auto see = [&](std::initializer_list<Tone*> l, float* p) { for (int i = 0; i < 20; i++) { for (auto x : l) x->fill(); Sleep(20); } mt->each(2, p); }; float p[2];
        Tone a; a.open(d.p); b->write(0); see({&a}, p); t("al centro, igual", p[0] > .001f && fabsf(p[0] - p[1]) < .001f, p[0], p[1]);
        b->write(-60); see({&a}, p); t("a la izquierda baja el derecho", p[0] > .001f && fabsf(p[1] / p[0] - .4f) < .08f, p[0], p[1]); b->write(100); see({&a}, p); t("todo a la derecha calla el izquierdo", p[1] > .001f && p[0] < .0005f, p[0], p[1]);
        a.c->Stop(); Tone z; z.open(d.p); see({&z}, p); t("una app que empieza despues tambien", p[1] > .001f && p[0] < .0005f, p[0], p[1]); scan(true); see({&z}, p); t("sigue tras volver a mirar los aparatos", p[1] > .001f && p[0] < .0005f, p[0], p[1]);
        sidesOff(); see({&z}, p); t("al salir quedan iguales", p[0] > .001f && fabsf(p[0] - p[1]) < .001f, p[0], p[1]); z.c->Stop(); b->write(was); } catch (Err& e) { bad++; fprintf(f, "FALLO error\n"); }
    fclose(f); return bad;
}
#endif
// ---------- Cámara ----------
template <class T> static void addCam(Item& it, Com<T> x, const vector<const wchar_t*>& names) {
    for (long i = 0; i < (long)names.size(); i++) {
        long a, b, s, d, caps, v, f; if (!names[i] || FAILED(x->GetRange(i, &a, &b, &s, &d, &caps)) || b <= a || FAILED(x->Get(i, &v, &f))) continue; wstring n = names[i]; static const wchar_t* E = L"La cámara no aceptó el cambio";
        if ((caps & 3) == 3) {
            bool fem = n.size() > 3 && (n.substr(n.size() - 3) == L"ión" || n.substr(n.size() - 2) == L"ez" || n == L"Ganancia"); auto t = it.add((n + (fem ? L" automática" : L" automático")).c_str(), Kind::Toggle); t->def = 1; t->adv = n != L"Exposición";
            t->read = [=] { long p, q; check(x->Get(i, &p, &q), E); return Val{(int)(q & 1), L""}; }; t->write = [=](int on) { long p, q; check(x->Get(i, &p, &q), E); check(x->Set(i, p, on ? 1 : 2), E); };
        }
        auto c = it.add(n.c_str(), Kind::Range); c->min = a; c->max = b; c->step = max(1L, s); c->def = d; c->adv = n != L"Brillo" && n != L"Contraste" && n != L"Saturación";
        c->read = [=] { long p, q; check(x->Get(i, &p, &q), E); return Val{(int)p, L""}; }; c->write = [=](int k) { check(x->Set(i, k, 2), E); };
    }
}
static void scanCam(vector<ItemP>& r) {
    Com<ICreateDevEnum> de; Com<IEnumMoniker> e; if (FAILED(CoCreateInstance(CLSID_SystemDeviceEnum, 0, CLSCTX_ALL, IID_ICreateDevEnum, (void**)&de)) || de->CreateClassEnumerator(CLSID_VideoInputDeviceCategory, &e, 0) != S_OK) return;
    for (;;) {
        Com<IMoniker> m; if (e->Next(1, &m, 0) != S_OK) break; Com<IPropertyBag> bag; Com<IBaseFilter> flt; auto it = make_shared<Item>(); it->group = G::Cam;
        if (SUCCEEDED(m->BindToStorage(0, 0, IID_IPropertyBag, (void**)&bag))) { VARIANT v; VariantInit(&v); if (SUCCEEDED(bag->Read(L"FriendlyName", &v, 0)) && v.vt == VT_BSTR) it->name = v.bstrVal; VariantClear(&v); VariantInit(&v); if (SUCCEEDED(bag->Read(L"DevicePath", &v, 0)) && v.vt == VT_BSTR) it->id = v.bstrVal, it->usb = usbId(it->id); VariantClear(&v); }
        if (FAILED(m->BindToObject(0, 0, IID_IBaseFilter, (void**)&flt))) continue; Com<IAMVideoProcAmp> a; Com<IAMCameraControl> c;
        if (SUCCEEDED(flt->QueryInterface(IID_IAMVideoProcAmp, (void**)&a))) addCam(*it, a, {L"Brillo", L"Contraste", L"Tono", L"Saturación", L"Nitidez", L"Gamma", nullptr, L"Balance de blancos", L"Contraluz", L"Ganancia"});
        if (SUCCEEDED(flt->QueryInterface(IID_IAMCameraControl, (void**)&c))) addCam(*it, c, {L"Giro horizontal", L"Inclinación", L"Rotación", L"Zoom", L"Exposición", L"Iris", L"Enfoque"});
        r.push_back(it);
    }
}

// ---------- Pantallas ----------
static wstring screenName(const wchar_t* gdi) {
    UINT32 np = 0, nm = 0; GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &np, &nm); vector<DISPLAYCONFIG_PATH_INFO> p(np); vector<DISPLAYCONFIG_MODE_INFO> m(nm); if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &np, p.data(), &nm, m.data(), 0)) return L"";
    for (UINT32 i = 0; i < np; i++) {
        DISPLAYCONFIG_SOURCE_DEVICE_NAME s = {}; s.header = {DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, sizeof s, p[i].sourceInfo.adapterId, p[i].sourceInfo.id}; if (DisplayConfigGetDeviceInfo(&s.header) || wcscmp(s.viewGdiDeviceName, gdi)) continue;
        DISPLAYCONFIG_TARGET_DEVICE_NAME t = {}; t.header = {DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME, sizeof t, p[i].targetInfo.adapterId, p[i].targetInfo.id}; if (!DisplayConfigGetDeviceInfo(&t.header)) return t.monitorFriendlyDeviceName;
    }
    return L"";
}
static DEVMODEW mode(const wstring& dev) { DEVMODEW z = {}; z.dmSize = sizeof z; EnumDisplaySettingsW(dev.c_str(), ENUM_CURRENT_SETTINGS, &z); return z; }
static void setHz(const wstring& dev, int hz, DWORD flags) {
    DEVMODEW z = mode(dev); z.dmDisplayFrequency = hz; z.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT | DM_BITSPERPEL | DM_DISPLAYFREQUENCY;
    if (ChangeDisplaySettingsExW(dev.c_str(), &z, 0, CDS_TEST, 0)) throw Err{fmt(L"La pantalla no admite %d Hz", hz)};
    if (ChangeDisplaySettingsExW(dev.c_str(), &z, 0, flags, 0)) throw Err{L"Windows no aplicó el cambio"};
}
static bool vcp(HANDLE h, BYTE c, DWORD& v, DWORD& m) { for (int i = 0; i < 3; i++) { if (GetVCPFeatureAndVCPFeatureReply(h, c, 0, &v, &m)) return true; Sleep(50); } return false; }
// Lo que el propio monitor dice admitir. Tarda más de un segundo, así que se pregunta una vez por monitor.
static std::mutex km; static std::map<wstring, std::string> known; void knowScreen(const wstring& n, const std::string& c) { std::lock_guard<std::mutex> l(km); known[n] = c; } std::string screenCaps(const wstring& n) { std::lock_guard<std::mutex> l(km); auto k = known.find(n); return k == known.end() ? "" : k->second; }
static std::string caps(HANDLE h, const wstring& key) { std::string old = screenCaps(key); if (!old.empty()) return old; DWORD n = 0; for (int i = 0; i < 3 && !n; i++) { GetCapabilitiesStringLength(h, &n); if (!n) Sleep(60); } std::string s(n, 0); if (!n || !CapabilitiesRequestAndCapabilitiesReply(h, &s[0], n)) return ""; s = s.c_str(); if (std::count(s.begin(), s.end(), '(') != std::count(s.begin(), s.end(), ')')) return ""; knowScreen(key, s); return s; }   // una respuesta cortada no se guarda
static vector<int> allowed(const std::string& s, BYTE code) {   // valores que admite un código: «14(04 05 08 0B)»
    vector<int> r; char c[4]; sprintf(c, "%02X", code); size_t a = s.find("vcp("); if (a == std::string::npos) return r; a += 4;
    for (int deep = 0; a < s.size(); a++) { if (s[a] == '(') deep++; else if (s[a] == ')') { if (!deep--) break; } else if (!deep && isxdigit((BYTE)s[a]) && a + 1 < s.size()) { if (!strncasecmp(&s[a], c, 2)) { r.push_back(-1); if (a + 2 < s.size() && s[a + 2] == '(') { r.clear(); for (size_t k = a + 3; k < s.size() && s[k] != ')';) { if (s[k] == ' ') { k++; continue; } r.push_back(strtol(s.substr(k, 2).c_str(), 0, 16)); k += 2; } } return r; } a++; } } return r;
}
static bool innerScreen(const wchar_t* gdi) {       // la pantalla propia de una laptop
    UINT32 np = 0, nm = 0; GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &np, &nm); vector<DISPLAYCONFIG_PATH_INFO> p(np); vector<DISPLAYCONFIG_MODE_INFO> m(nm); if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &np, p.data(), &nm, m.data(), 0)) return false;
    for (UINT32 i = 0; i < np; i++) { DISPLAYCONFIG_SOURCE_DEVICE_NAME s = {}; s.header = {DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, sizeof s, p[i].sourceInfo.adapterId, p[i].sourceInfo.id}; if (DisplayConfigGetDeviceInfo(&s.header) || wcscmp(s.viewGdiDeviceName, gdi)) continue; UINT32 t = p[i].targetInfo.outputTechnology; if (t == 0x80000000 || t == 11 || t == 13 || t == 6) return true; } return false;   // interna, DisplayPort integrado, UDI integrado o LVDS
}
static void scanScreens(vector<ItemP>& r) {
    vector<HMONITOR> ms; EnumDisplayMonitors(0, 0, [](HMONITOR m, HDC, LPRECT, LPARAM l) -> BOOL { ((vector<HMONITOR>*)l)->push_back(m); return 1; }, (LPARAM)&ms);
    for (HMONITOR m : ms) {
        MONITORINFOEXW mi; mi.cbSize = sizeof mi; if (!GetMonitorInfoW(m, &mi)) continue; wstring dev = mi.szDevice; auto it = make_shared<Item>(); it->group = G::Screen; it->name = screenName(mi.szDevice); if (it->name.empty()) it->name = L"Pantalla"; it->built = isLaptop() && innerScreen(mi.szDevice); if (it->built) it->name = L"Pantalla de la laptop";
        DEVMODEW now = mode(dev), t = {}; t.dmSize = sizeof t; it->info(L"Resolución", fmt(L"%lu × %lu", now.dmPelsWidth, now.dmPelsHeight)); std::set<int> hz{(int)now.dmDisplayFrequency};
        for (int i = 0; EnumDisplaySettingsW(dev.c_str(), i, &t); i++) { int f = t.dmDisplayFrequency; if (t.dmPelsWidth == now.dmPelsWidth && t.dmPelsHeight == now.dmPelsHeight && t.dmBitsPerPel == now.dmBitsPerPel && f != 59 && f != 119 && f != 143) hz.insert(f); }
        while (hz.size() > 5) hz.erase(*hz.begin() == (int)now.dmDisplayFrequency ? std::next(hz.begin()) : hz.begin());
        auto c = it->add(L"Frecuencia", Kind::Choice); c->unit = L" Hz"; c->confirm = true; c->opts.assign(hz.begin(), hz.end()); c->read = [dev] { return Val{(int)mode(dev).dmDisplayFrequency, L""}; }; c->write = [dev](int v) { setHz(dev, v, 0); }; c->keep = [dev] { setHz(dev, mode(dev).dmDisplayFrequency, CDS_UPDATEREGISTRY); };
        DWORD n = 0; if (it->built) addBrightness(it); else if (GetNumberOfPhysicalMonitorsFromHMONITOR(m, &n) && n) {
            vector<PHYSICAL_MONITOR> ps(n); if (GetPhysicalMonitorsFromHMONITOR(m, n, ps.data())) {
                for (DWORD i = 1; i < n; i++) DestroyPhysicalMonitor(ps[i].hPhysicalMonitor); shared_ptr<void> h(ps[0].hPhysicalMonitor, [](void* x) { DestroyPhysicalMonitor(x); }); DWORD v, mx;
                static const struct { BYTE code; const wchar_t* n; bool adv; } T[] = {{0x10, L"Brillo", 0}, {0x12, L"Contraste", 0}, {0x8A, L"Intensidad de color", 0}, {0x90, L"Tono", 0}, {0x62, L"Volumen del monitor", 1}, {0x87, L"Nitidez", 1}, {0x16, L"Rojo", 0}, {0x18, L"Verde", 0}, {0x1A, L"Azul", 0}};
                bool ok = vcp(h.get(), 0x10, v, mx); for (int k = 0; k < 4 && !ok; k++) { Sleep(600); ok = vcp(h.get(), 0x10, v, mx); }   // tras cambiar de frecuencia tarda un par de segundos
                if (!ok) it->note = L"Este monitor no permite ajustes desde el PC. Revisa que DDC/CI esté activado en su menú.";
                else {
                bool asked = screenCaps(it->name).empty(); std::string cp = caps(h.get(), it->name); if (asked) for (int k = 0; k < 8 && !(Sleep(150), vcp(h.get(), 0x10, v, mx)); k++) {} bool zowie = cp.find("model(XL2411") != std::string::npos; size_t md = cp.find("model("); if (md != std::string::npos) { std::string s = cp.substr(md + 6, cp.find(')', md) - md - 6); if (!s.empty() && !has(it->name, wstring(s.begin(), s.end()).c_str())) it->info(L"Modelo", wstring(s.begin(), s.end())); }
                auto pick = [&](const wchar_t* name, BYTE code, const vector<std::pair<int, wstring>>& names) {   // un ajuste con opciones cerradas; cambiarlo mueve otros, por eso se vuelve a leer todo
                    auto ok = allowed(cp, code); auto c = make_shared<Ctl>(); c->name = name; c->kind = Kind::Choice; for (auto& n : names) if (std::find(ok.begin(), ok.end(), n.first) != ok.end()) c->opts.push_back(n.first), c->names.push_back(n.second); DWORD a, b; if (c->opts.size() < 2 || (!vcp(h.get(), code, a, b) && !(Sleep(300), vcp(h.get(), code, a, b)))) return; std::weak_ptr<Item> w = it;
                    c->read = [=] { DWORD a, b; if (!vcp(h.get(), code, a, b)) throw Err{L"El monitor no respondió"}; return Val{(int)(a & 0xFF), L""}; }; c->write = [=](int x) { if (!SetVCPFeature(h.get(), code, x)) throw Err{L"El monitor no aceptó el cambio"}; bool done = false; for (int k = 0; k < 25 && !done; k++) { Sleep(k ? 180 : 60); DWORD a, t; done = GetVCPFeatureAndVCPFeatureReply(h.get(), code, 0, &a, &t) && (int)(a & 0xFF) == x; } if (!done) throw Err{L"El monitor no aceptó el cambio"}; if (auto i = w.lock()) post([i] { readItem(i); }); };   it->ctls.push_back(c);   // al cambiar de modo deja de responder un par de segundos
                };
                if (zowie) pick(L"Modo de imagen", 0xDC, {{0x15, L"FPS 1"}, {0x16, L"FPS 2"}, {0x17, L"RTS"}, {0x00, L"Estándar"}, {0x0C, L"sRGB"}, {0x03, L"Película"}, {0x0B, L"Foto"}, {0x0E, L"Eco"}, {0x18, L"Gamer 1"}, {0x19, L"Gamer 2"}, {0x1A, L"Gamer 3"}});   // códigos de ddccontrol-db para este modelo
                { static const std::pair<int, const wchar_t*> E[] = {{1, L"VGA"}, {2, L"VGA 2"}, {3, L"DVI"}, {4, L"DVI 2"}, {15, L"DisplayPort"}, {16, L"DisplayPort 2"}, {17, L"HDMI"}, {18, L"HDMI 2"}, {27, L"USB-C"}}; auto ok = allowed(cp, 0x60); auto c = make_shared<Ctl>(); c->name = L"Entrada"; c->kind = Kind::Choice; c->adv = c->confirm = true; for (auto& e : E) if (std::find(ok.begin(), ok.end(), e.first) != ok.end()) c->opts.push_back(e.first), c->names.push_back(e.second); DWORD a, b;
                    if (c->opts.size() > 1 && vcp(h.get(), 0x60, a, b) && std::find(c->opts.begin(), c->opts.end(), (int)(a & 0xFF)) != c->opts.end()) { c->read = [=] { DWORD a, b; if (!vcp(h.get(), 0x60, a, b)) throw Err{L"El monitor no respondió"}; return Val{(int)(a & 0xFF), L""}; }; c->write = [=](int x) { for (int t = 0; t < 8; t++) { if (SetVCPFeature(h.get(), 0x60, x)) return; Sleep(400); } throw Err{L"El monitor no aceptó el cambio"}; }; c->keep = [] {}; it->ctls.push_back(c); } }   // al cambiar de entrada la pantalla deja de verse: si no confirmas, vuelve sola
                pick(L"Temperatura", 0x14, {{4, L"Cálida"}, {5, L"Normal"}, {6, L"7500 K"}, {7, L"8200 K"}, {8, L"Fría"}, {11, L"A medida"}}); pick(L"Gamma", 0x72, {{0x50, L"1,8"}, {0x64, L"2,0"}, {0x78, L"2,2"}, {0x8C, L"2,4"}, {0xA0, L"2,6"}});
                for (auto& k : T) {
                    if (!cp.empty() && allowed(cp, k.code).empty()) continue;
                    if (!vcp(h.get(), k.code, v, mx) || !mx || mx > 1000) continue; BYTE code = k.code; auto c = it->add(k.n, Kind::Range); c->max = mx; c->adv = k.adv; if (zowie && code == 0x87) c->min = 1; if (code == 0x10) c->unit = L" %";
                    c->read = [=] { DWORD a, b; if (!vcp(h.get(), code, a, b)) throw Err{L"El monitor no respondió"}; return Val{(int)a, L""}; }; c->write = [=](int x) { if (!SetVCPFeature(h.get(), code, x)) throw Err{L"El monitor no aceptó el cambio"}; Sleep(60); };
                } }
            }
        }
        r.push_back(it);
    }
}

// ---------- Ratones Logitech inalámbricos (protocolo HID++ 2.0) y teclado Wooting ----------
struct Link {
    HANDLE h, ev = CreateEventW(0, 1, 0, 0); BYTE idx = 1; explicit Link(HANDLE x) : h(x) {} ~Link() { if (h) CloseHandle(h); CloseHandle(ev); } typedef std::array<BYTE, 16> B;
#ifdef PRUEBA
    std::function<bool(BYTE feat, BYTE fn, const vector<BYTE>& a, B& out)> fake;   // un aparato de mentira
#endif
    bool io(bool wr, BYTE* b, DWORD& n, DWORD ms) { OVERLAPPED o = {}; o.hEvent = ev; ResetEvent(ev); BOOL ok = wr ? WriteFile(h, b, 20, 0, &o) : ReadFile(h, b, 20, 0, &o); if (!ok && GetLastError() != ERROR_IO_PENDING) return false; if (WaitForSingleObject(ev, ms)) { CancelIoEx(h, &o); GetOverlappedResult(h, &o, &n, 1); return false; } return GetOverlappedResult(h, &o, &n, 0); }
    bool ask(BYTE feat, BYTE fn, const vector<BYTE>& a, B& out, DWORD ms = 500) {
#ifdef PRUEBA
        if (fake) return fake(feat, fn, a, out);
#endif
        BYTE qy[20] = {0x11, idx, feat, (BYTE)(fn << 4 | 0xA)}, rb[20]; std::copy(a.begin(), a.end(), qy + 4); DWORD n; if (!io(true, qy, n, 500)) return false; ULONGLONG end = GetTickCount64() + ms;
        for (ULONGLONG t; (t = GetTickCount64()) < end;) { if (!io(false, rb, n, end - t)) return false; if (n < 20 || rb[1] != idx) continue; if (rb[2] == 0xFF && rb[3] == qy[2] && rb[4] == qy[3]) throw Err{L"El aparato rechazó la orden"}; if (rb[2] == qy[2] && rb[3] == qy[3]) { std::copy(rb + 4, rb + 20, out.begin()); return true; } }
        return false;
    }
    B must(BYTE f, BYTE fn, const vector<BYTE>& a) { B o; if (!ask(f, fn, a, o)) throw Err{L"No respondió; puede estar en reposo o apagado"}; return o; }
    BYTE feat(int id) { B o; try { return ask(0, 0, {(BYTE)(id >> 8), (BYTE)id}, o) ? o[0] : 0; } catch (Err&) { return 0; } }
};
static int W(const Link::B& b, int i) { return b[i] << 8 | b[i + 1]; }
// Con la memoria del ratón al mando (lo normal si no está abierto G HUB) rechaza los cambios directos: hay que editar su perfil.
// Se cambia una copia, con su suma de control, y antes se comprueba que cada dato está donde se espera. Formato: Solaar (GPL-2.0-or-later).
static unsigned short crc16(const BYTE* p, int n) { unsigned short c = 0xFFFF; for (; n--; p++) { c ^= *p << 8; for (int i = 0; i < 8; i++) c = c & 0x8000 ? c << 1 ^ 0x1021 : c << 1; } return c; }
struct Rat {
    shared_ptr<Link> k; BYTE dpi = 0, rate = 0, mem = 0; bool ext = false, fast = false; int wantDpi = 0, wantHz = 0; vector<int> list;
    int nowDpi() { return W(k->must(dpi, ext ? 5 : 2, {0}), 1); }
    int nowHz() { int v = k->must(rate, fast ? 2 : 1, {})[0]; return fast ? v < 7 ? 125 << v : 0 : 1000 / max(1, v); }
    bool own() { return mem && k->must(mem, 2, {})[0] == 1; }
    BYTE code(int hz) { if (!fast) return 1000 / hz; int i = 0; while (125 << i < hz) i++; return i; }
    int snap(int v) { int from = 0, r = v; for (size_t i = 0; i + 1 < list.size(); i++) { if (list[i] < 0xE000) { from = list[i]; continue; } int st = list[i] - 0xE000, to = list[i + 1]; if (st > 0 && v >= from && v <= to) return min(to, from + (v - from + st / 2) / st * st); } return r; }   // 100, de 1 en 1, 200, de 2 en 2, 500…
    void setDpi(int v) { if (own()) { wantDpi = v; return; } if (ext) { auto o = k->must(dpi, 5, {0}); BYTE a = v >> 8, b = v; k->must(dpi, 6, {0, a, b, a, b, o[9]}); } else k->must(dpi, 3, {0, (BYTE)(v >> 8), (BYTE)v}); }
    void setHz(int v) { if (own()) { wantHz = v; return; } k->must(rate, fast ? 3 : 2, {code(v)}); }
    vector<BYTE> load(int sec, int size) { vector<BYTE> m(size); for (int o = 0; o < size; o += 16) { int at = min(o, size - 16); auto b = k->must(mem, 5, {(BYTE)(sec >> 8), (BYTE)sec, (BYTE)(at >> 8), (BYTE)at}); std::copy(b.begin(), b.end(), m.begin() + at); } return m; }
    void store(int sec, const vector<BYTE>& m) { int n = m.size(); k->must(mem, 6, {(BYTE)(sec >> 8), (BYTE)sec, 0, 0, (BYTE)(n >> 8), (BYTE)n}); for (int o = 0; o < n; o += 16) { vector<BYTE> b(m.begin() + o, m.begin() + min(n, o + 16)); b.resize(16, 0xFF); k->must(mem, 7, b); } k->must(mem, 8, {}); }
    static bool edit(vector<BYTE>& m, bool ext, int idx, int isDpi, int isRate, int dpi, int rate) {   // false: no reconozco el formato, y no se toca
        int n = m.size(), at = ext ? 4 + 5 * idx : 3 + 2 * idx; if (n < 48 || idx < 0 || idx > 4 || crc16(m.data(), n - 2) != (m[n - 2] << 8 | m[n - 1]) || (m[at] | m[at + 1] << 8) != isDpi || (isRate >= 0 && (ext ? m[0] > 6 || m[1] > 6 : m[0] != isRate))) return false;
        if (dpi) { m[at] = dpi; m[at + 1] = dpi >> 8; if (ext) m[at + 2] = dpi, m[at + 3] = dpi >> 8; } if (rate >= 0) { if (ext) m[1] = rate, m[0] = min(rate, 3); else m[0] = rate; } int c = crc16(m.data(), n - 2); m[n - 2] = c >> 8; m[n - 1] = c; return true;   // en el formato nuevo, el primer byte es la tasa por cable (como mucho 1000 Hz) y el segundo la inalámbrica
    }
    void flush() {                                 // un solo grabado cuando terminas de mover la barra
        int d = wantDpi, z = wantHz; wantDpi = wantHz = 0; if (!d && !z) return; if (!own()) { if (d) setDpi(d); if (z) setHz(z); return; }
        auto in = k->must(mem, 0, {}); int size = W(in, 7), sec = W(k->must(mem, 4, {}), 0), idx = k->must(mem, 11, {})[0]; const wchar_t* no = L"Este ratón guarda sus ajustes de otra forma. Por ahora cámbialos en G HUB"; if (size < 48 || size > 1024 || !sec || sec > 0xFF || (z && ext != fast)) throw Err{no};
        auto old = load(sec, size), m = old; if (!edit(m, ext, idx, nowDpi(), rate ? code(nowHz()) : -1, d, z ? code(z) : -1)) throw Err{no}; if (m == old) return;
#ifdef PRUEBA
        if (auto q = _wgetenv(L"COPIA_RATON")) if (FILE* f = _wfopen(q, L"ab")) { for (BYTE b : old) fprintf(f, "%02x ", b); fprintf(f, "\n"); fclose(f); }
#endif
        bool ok = false; for (int t = 0; t < 2 && !ok; t++) try { store(sec, m); ok = load(sec, size) == m; } catch (Err&) { Sleep(150); } if (!ok) { try { store(sec, old); } catch (Err&) {} throw Err{L"El ratón no aceptó el cambio. Muévelo y vuelve a intentarlo"}; }
        k->must(mem, 3, {(BYTE)(sec >> 8), (BYTE)sec}); if (idx) k->must(mem, 12, {(BYTE)idx});
    }
};
#ifdef PRUEBA
static shared_ptr<Rat> testRat;
#endif
static int volts(int mv) {                         // batería a partir del voltaje; tabla de Solaar
    static const int T[][2] = {{4186, 100}, {4067, 90}, {3989, 80}, {3922, 70}, {3859, 60}, {3811, 50}, {3778, 40}, {3751, 30}, {3717, 20}, {3671, 10}, {3646, 5}, {3579, 2}, {3500, 0}}; if (mv >= T[0][0]) return 100;
    for (int i = 0; i < 12; i++) if (mv >= T[i + 1][0]) return T[i + 1][1] + ((T[i][1] - T[i + 1][1]) * (mv - T[i + 1][0]) + (T[i][0] - T[i + 1][0]) / 2) / (T[i][0] - T[i + 1][0]); return 0;
}
static vector<BYTE> zoneLight(BYTE zone, BYTE at, int id, int c) {   // orden de luz HID++ 0x8070 y 0x8071: zona, lugar del efecto en esa zona y sus datos
    vector<BYTE> a(12); a[0] = zone; a[1] = at; if (id == 1) a[2] = c >> 16, a[3] = c >> 8, a[4] = c; if (id == 3) a[7] = 5000 >> 8, a[8] = 5000 & 255, a[9] = 100; if (id == 10) a[2] = c >> 16, a[3] = c >> 8, a[4] = c, a[5] = 5000 >> 8, a[6] = 5000 & 255, a[8] = 100; if (id == 0x15) a[3] = 255, a[8] = 5000 >> 8, a[9] = 5000 & 255, a[10] = 100; return a;
}
static wstring logiMiss; wstring logitechStory() { return logiMiss; }   // qué luces dice tener cada Logitech, para el informe
static vector<BYTE> ledIds(shared_ptr<Link> k, BYTE f) {   // 0x8081: el aparato dice el número de cada luz que se puede pintar sola
    vector<BYTE> r; for (int p = 0; p < 3; p++) { auto o = k->must(f, 0, {0, 0, (BYTE)p}); for (int i = 0; i < 112; i++) if (int id = p * 112 + i; id && id < 255 && o[2 + i / 8] >> (i % 8) & 1) r.push_back(id); } return r;
}
static void ledFrame(shared_ptr<Link> k, BYTE f, const vector<BYTE>& ids, const vector<int>& c) {   // de cuatro en cuatro, y al final se muestra todo a la vez
    for (size_t i = 0; i < ids.size(); i += 4) { vector<BYTE> a; for (size_t n = i; n < min(i + 4, ids.size()); n++) { int q = c[n * c.size() / ids.size()]; for (int b : {(int)ids[n], q >> 16, q >> 8, q}) a.push_back(b); } k->must(f, 1, a); } k->must(f, 7, {0});
}
// Luces de colores: el aparato dice qué zonas tiene y qué efectos admite cada una. 0x8071 es la función nueva: pregunta y ordena con otros números (Solaar y OpenRGB, GPL-2.0-or-later).
static void lights(const ItemP& it, shared_ptr<Link> k, BYTE f, const wstring& usb, bool two, BYTE each) {
    struct Z { int fx[4] = {-1, -1, -1, -1}, id[4] = {0, 1, 10, 3}; }; auto zs = make_shared<vector<Z>>(); int n = min<int>(8, two ? k->must(f, 0, {0xFF, 0xFF, 0})[2] : k->must(f, 0, {})[0]); bool all[4] = {}; int fx0 = 0; wstring say = fmt(L" %04x", two ? 0x8071 : 0x8070);
    for (int z = 0; z < n; z++) { Z q; int m = min<int>(16, two ? k->must(f, 0, {(BYTE)z, 0xFF, 0})[4] : k->must(f, 1, {(BYTE)z, 0xFF, 0})[3]); if (!z) fx0 = m; say += fmt(L", zona %d con efectos", z); for (int e = 0; e < m; e++) { int id = W(k->must(f, two ? 0 : 2, {(BYTE)z, (BYTE)e, 0}), 2); say += fmt(L" %x", id); for (int i = 0; i < 4; i++) if (id == q.id[i] || (two && i == 3 && id == 0x15 && q.fx[3] < 0)) q.fx[i] = e, q.id[i] = id, all[i] = true; } zs->push_back(q); }
    auto ids = make_shared<vector<BYTE>>(); if (each && it->group == G::Mouse) try { *ids = ledIds(k, each); } catch (Err&) {} if (each) { say += L", 8081"; for (BYTE b : *ids) say += fmt(L" %d", b); } if (wstring me = usb + fmt(L".%d ", k->idx); !has(logiMiss, me.c_str())) logiMiss += me + it->name + L":" + say + L"\n";
    if (!all[1]) return; int solid = 0; for (auto& q : *zs) solid += q.fx[1] >= 0; bool led = (int)ids->size() > max(1, solid); int parts = led ? min<int>(64, ids->size()) : solid;   // en cuántas partes se puede partir el color
    wstring key = usb + fmt(L".%d|", k->idx); auto col = [key] { int v = recall(key + L"color"); return v < 0 ? 210100 : v; }; auto cols = [=](int c) { vector<int> r = {hue(c)}; int m = recall(key + L"mezcla"); for (int i = 1; i <= m && i < parts; i++) { int v = recall(key + (i == 1 ? L"color2" : L"color3")); r.push_back(hue(v < 0 ? i == 1 ? 345100 : 45100 : v)); } return r; };
    auto go = [=](int i, int c) {
        if (two && i == 4) k->must(f, 5, {1, 0, 0}); else { if (two) k->must(f, 5, {1, 3, 5}); else k->must(f, 8, {1});
            auto cc = cols(c); int n = 0; for (size_t z = 0; z < zs->size(); z++) { auto& q = (*zs)[z]; if (q.fx[i] < 0) continue; auto a = zoneLight(z, q.fx[i], q.id[i], led || solid < 2 ? cc[0] : cc[min<int>(cc.size() - 1, n++ * cc.size() / solid)]); if (two) a.push_back(1); k->must(f, two ? 1 : 3, a); }
            if (led && i == 1 && cc.size() > 1) { try { k->must(f, 1, {0xFF, (BYTE)fx0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1}); } catch (Err&) {} for (int r = 0; r < 2; r++) ledFrame(k, each, *ids, cc); }   // primero se aparta el efecto propio del ratón; el primer cuadro puede perderse, así que va dos veces (Solaar)
            if (two) try { k->must(f, 5, {1, 1, 0}); } catch (Err&) {} }   // Dubhub se queda con el color y le devuelve el apagado en reposo, para no gastar batería
        recall(key + L"color", c, false); recall(key + L"efecto", i, true); };
    auto c = it->add(L"Efecto de las luces", Kind::Choice); static const wchar_t* N[] = {L"Apagadas", L"Fija", L"Respirar", L"Espectro", L"Original"}; for (int i = 0; i < 5; i++) if (i == 4 ? two : all[i]) c->opts.push_back(i), c->names.push_back(N[i]); c->read = [key] { return Val{recall(key + L"efecto"), L""}; }; c->write = [=](int v) { go(v, col()); };
    c = it->add(L"Color de las luces", Kind::Choice); c->read = [=] { int e = recall(key + L"efecto"); return Val{e == 1 || e == 2 ? col() : -1, L""}; }; c->write = [=](int v) { go(recall(key + L"efecto") == 2 ? 2 : 1, v); }; if (parts < 2) return;
    auto again = [=] { go(recall(key + L"efecto") == 2 && !led ? 2 : 1, col()); }; auto m = it->add(L"Combinar las luces", Kind::Choice); m->opts = {0, 1}; m->names = {L"Un color", L"Dos colores"}; if (parts > 2) m->opts.push_back(2), m->names.push_back(L"Tres colores");
    m->read = [key] { return Val{max(0, recall(key + L"mezcla")), L""}; }; m->write = [=](int v) { recall(key + L"mezcla", v, false); again(); }; m->val = max(0, recall(key + L"mezcla"));
    for (int i = 1; i < min(3, parts); i++) { wstring q = key + (i == 1 ? L"color2" : L"color3"); int def = i == 1 ? 345100 : 45100; c = it->add(i == 1 ? L"Segundo color de las luces" : L"Tercer color de las luces", Kind::Choice); c->show = [i, w = std::weak_ptr<Ctl>(m)] { auto s = w.lock(); return s && s->val >= i; }; c->read = [=] { int v = recall(q); return Val{v < 0 ? def : v, L""}; }; c->write = [=](int v) { recall(q, v, false); again(); }; c->val = def; }
    if (it->note.empty()) it->note = led ? L"Este ratón dice que cada luz se puede pintar sola, pero Dubhub aún no lo ha probado con uno real. Si al despertar vuelve a un solo color, elige la combinación otra vez." : L"Cada color va a una zona distinta del aparato. Dubhub aún no lo ha probado con uno real: si algo no cambia, envía un informe.";
}
static void extras(const ItemP& it, shared_ptr<Link> k, const wstring& usb) {   // cada función se añade solo si el aparato dice que la tiene
    BYTE f; auto safe = [](std::function<void()> g) { try { g(); } catch (Err&) {} };
    if (!it->get(L"Batería")) { if ((f = k->feat(0x1000))) it->info(L"Batería", L"")->read = [=] { auto o = k->must(f, 0, {}); return o[0] ? Val{o[0], fmt(L"%d %%%ls", o[0], o[2] >= 1 && o[2] <= 4 && o[2] != 3 ? L", cargando" : o[2] == 3 ? L", completa" : L"")} : Val{-1, L"Cargando"}; };
        else if (BYTE v = k->feat(0x1001)) it->info(L"Batería", L"")->read = [=] { auto o = k->must(v, 0, {}); int p = volts(W(o, 0)); return Val{p, fmt(L"%d %%%ls", p, o[2] & 0x80 ? L", cargando" : L"")}; };
        else if (BYTE a = k->feat(0x1F20)) it->info(L"Batería", L"")->read = [=] { auto o = k->must(a, 0, {}); if (!(o[2] & 1)) return Val{-1, L"Apagado o en reposo"}; int p = volts(W(o, 0)); return Val{p, fmt(L"%d %%%ls", p, o[2] & 2 ? L", cargando" : L"")}; }; }
    if ((f = k->feat(0x8300))) { auto c = it->add(L"Escucharte a ti", Kind::Range); c->unit = L" %"; c->step = 5; c->read = [=] { return Val{k->must(f, 0, {})[0], L""}; }; c->write = [=](int v) { k->must(f, 1, {(BYTE)v}); }; }
    if (it->group == G::Ear && (f = k->feat(0x1F20))) safe([&] { k->must(f, 1, {}); auto c = it->add(L"Apagarse solos", Kind::Choice); c->adv = true; c->opts = {0, 5, 15, 30, 60}; c->names = {L"Nunca", L"5 min", L"15 min", L"30 min", L"1 hora"}; c->read = [=] { return Val{k->must(f, 1, {})[0], L""}; }; c->write = [=](int v) { k->must(f, 2, {(BYTE)v}); }; });
    if ((f = k->feat(0x2111)) || (f = k->feat(0x2110))) { bool two = k->feat(0x2111); auto c = it->add(L"Rueda", Kind::Choice); c->opts = {2, 1}; c->names = {L"Con pasos", L"Libre"}; c->read = [=] { return Val{k->must(f, two ? 1 : 0, {})[0], L""}; }; c->write = [=](int v) { k->must(f, two ? 2 : 1, {(BYTE)v, 0, 0}); }; }
    if (it->group == G::Keyboard) { bool host = false; if ((f = k->feat(0x40A2)) || (f = k->feat(0x40A0)) || (host = (f = k->feat(0x40A3)))) { vector<BYTE> pre; if (host) pre.push_back(0xFF); auto c = it->add(L"F1 a F12 como teclas especiales", Kind::Toggle); c->read = [=] { return Val{k->must(f, 0, pre)[host ? 1 : 0] & 1, L""}; }; c->write = [=](int v) { auto a = pre; a.push_back(v); k->must(f, 1, a); }; } }
    if ((f = k->feat(0x8040))) safe([&] { auto o = k->must(f, 0, {}); int mx = W(o, 0), mn = W(o, 4); if (mx <= mn || mx > 1000 || o[2] & 15) return; auto c = it->add(L"Brillo de las luces", Kind::Range); c->min = mn; c->max = mx; if (mx == 100) c->unit = L" %"; c->read = [=] { return Val{W(k->must(f, 1, {}), 0), L""}; }; c->write = [=](int v) { k->must(f, 2, {(BYTE)(v >> 8), (BYTE)v}); }; });
    if ((f = k->feat(0x8070))) safe([&] { lights(it, k, f, usb, false, 0); }); else if ((f = k->feat(0x8071))) safe([&] { lights(it, k, f, usb, true, k->feat(0x8081)); });
    if (!it->get(L"Efecto de las luces") && !has(logiMiss, (usb + fmt(L".%d ", k->idx)).c_str())) { wstring l; for (int id : {0x1300, 0x8070, 0x8071, 0x8080, 0x8081}) if (k->feat(id)) l += fmt(L" %04x", id); if (!l.empty()) logiMiss += usb + fmt(L".%d ", k->idx) + it->name + L":" + l + L"\n"; }
}
static ItemP mouse(shared_ptr<Link> k, const wstring& usb) {
    auto it = make_shared<Item>(); it->group = G::Mouse; it->name = L"Ratón Logitech"; BYTE f;
    if ((f = k->feat(5))) { int len = k->must(f, 0, {})[0]; wstring s; while ((int)s.size() < len) { auto o = k->must(f, 1, {(BYTE)s.size()}); for (int i = 0; i < 16 && (int)s.size() < len; i++) s += (wchar_t)o[i]; } if (!s.empty()) it->name = has(s, L"pro x 2") && !has(s, L"dex") && !has(s, L"superstrike") ? L"G Pro X Superlight 2" : s.c_str(); int type = k->must(f, 2, {})[0]; if (type == 0 || type == 2) it->group = G::Keyboard; if (type == 8 || (type != 3 && model(L"a", s, usb))) it->group = G::Ear, it->kind = L'a'; if (s.empty() && it->group != G::Mouse) it->name = it->group == G::Ear ? L"Audífonos Logitech" : L"Teclado Logitech"; }
    if ((f = k->feat(0x1004))) it->info(L"Batería", L"")->read = [=] { auto o = k->must(f, 1, {}); return Val{o[0], fmt(L"%d %%%ls", o[0], o[2] == 1 || o[2] == 2 ? L", cargando" : o[2] == 3 ? L", completa" : L"")}; };
    auto m = make_shared<Rat>(); m->k = k; m->mem = k->feat(0x8100); m->ext = false; if ((m->dpi = k->feat(0x2201))) {
        auto o = k->must(m->dpi, 1, {0}); int mn = 0, mx = 0, st = 50; for (int i = 1; i < 14; i += 2) { int v = W(o, i); if (!v) break; if (v > 0xE000) st = v - 0xE000; else { if (!mn) mn = v; mx = max(mx, v); } }
        auto c = it->add(L"Sensibilidad", Kind::Range); c->unit = L" DPI"; c->min = mn; c->max = mx; c->step = max(50, st); c->def = W(k->must(m->dpi, 2, {0}), 3); c->read = [m] { return Val{m->wantDpi ? m->wantDpi : m->nowDpi(), L""}; }; c->write = [m](int v) { m->setDpi(v); };
    } else if ((m->dpi = k->feat(0x2202))) {
        m->ext = true; vector<BYTE> raw; for (int page = 0; page < 8; page++) { auto o = k->must(m->dpi, 2, {0, 0, (BYTE)page}); raw.insert(raw.end(), o.begin() + 3, o.end()); bool end = false; m->list.clear(); for (size_t i = 0; i + 1 < raw.size() && !end; i += 2) { int v = raw[i] << 8 | raw[i + 1]; if (!v) end = true; else m->list.push_back(v); } if (end) break; }
        int mx = 0; for (int v : m->list) if (v < 0xE000) mx = max(mx, v); int v = m->nowDpi(); if (mx) { auto c = it->add(L"Sensibilidad", Kind::Range); c->unit = L" DPI"; c->min = 100; c->max = min(mx, max(12000, v)); c->step = 50; c->read = [m] { return Val{m->wantDpi ? m->wantDpi : m->nowDpi(), L""}; }; c->write = [m](int v) { m->setDpi(m->snap(v)); }; }   // el aparato llega a 44 000; más de 12 000 no cabe en una barra que se pueda usar
    }
    m->fast = (m->rate = k->feat(0x8061)); if (!m->rate) m->rate = k->feat(0x8060); if (m->rate) {
        auto c = it->add(L"Tasa de sondeo", Kind::Choice); c->unit = L" Hz"; auto o = k->must(m->rate, m->fast ? 1 : 0, {}); int bits = m->fast ? W(o, 0) : o[0]; if (m->fast) { for (int i = 0; i < 7; i++) if (bits >> i & 1) c->opts.push_back(125 << i); } else for (int i = 8; i; i--) if (bits >> (i - 1) & 1 && (i == 1 || i == 2 || i == 4 || i == 8)) c->opts.push_back(1000 / i);
        c->read = [m] { return Val{m->wantHz ? m->wantHz : m->nowHz(), L""}; }; c->write = [m](int v) { m->setHz(v); };
    }
    if (m->dpi || m->rate) it->save = [m] { m->flush(); }; extras(it, k, usb);
#ifdef PRUEBA
    testRat = m;
#endif
    return it;
}
// ---------- ROG Cetra True Wireless SpeedNova ----------
// Órdenes documentadas por PavelLizunov/omarchy-rog-cetra-control (licencia MIT). Solo se usan las que sus autores comprobaron con el aparato.
struct Ear {
    HANDLE h, ev = CreateEventW(0, 1, 0, 0); int here = 0, light = -1; explicit Ear(HANDLE x) : h(x) {} ~Ear() { CloseHandle(h); CloseHandle(ev); }
    bool io(bool wr, BYTE* b, DWORD ms) { OVERLAPPED o = {}; o.hEvent = ev; DWORD n; ResetEvent(ev); BOOL ok = wr ? WriteFile(h, b, 64, 0, &o) : ReadFile(h, b, 64, 0, &o); if (!ok && GetLastError() != ERROR_IO_PENDING) return false; if (WaitForSingleObject(ev, ms)) { CancelIoEx(h, &o); GetOverlappedResult(h, &o, &n, 1); return false; } return GetOverlappedResult(h, &o, &n, 0); }
    vector<BYTE> ask(BYTE what) { vector<BYTE> r(64); for (int k = 0; k < 2; k++) { BYTE q[64] = {0xCC, 0x12, what}; HidD_FlushQueue(h); if (!io(true, q, 300)) continue; ULONGLONG end = GetTickCount64() + 250; for (ULONGLONG t; (t = GetTickCount64()) < end;) { if (!io(false, r.data(), end - t)) break; if (r[0] == 0xCC && r[1] == 0x12 && r[2] == what) return r; } } throw Err{L"Los audífonos no respondieron"}; }
    void out(std::initializer_list<BYTE> a) { BYTE b[64] = {}; std::copy(a.begin(), a.end(), b); if (!HidD_SetOutputReport(h, b, 64)) throw Err{L"Los audífonos no aceptaron el cambio"}; }
    void need() { here = ask(1)[5]; if (!here) throw Err{L"Saca los audífonos del estuche"}; }
};
static ItemP ear(HANDLE h) {
    auto k = make_shared<Ear>(h); auto it = make_shared<Item>(); it->group = G::Ear; it->name = L"ROG Cetra SpeedNova";
    it->info(L"Estado", L"")->read = [k] { k->here = k->ask(1)[5]; return Val{k->here, k->here ? L"Puestos en marcha" : L"Guardados o apagados"}; };   // va primero: los demás dependen de él
    it->info(L"Batería", L"")->read = [k] { if (!k->here) return Val{-1, L"Sin leer"}; auto r = k->ask(7); int a = r[6] <= 100 ? r[6] : -1, b = r[7] <= 100 ? r[7] : -1; if (a < 0 && b < 0) return Val{-1, L"Sin leer"}; return Val{a < 0 ? b : b < 0 ? a : min(a, b), a < 0 ? fmt(L"Derecho %d %%", b) : b < 0 ? fmt(L"Izquierdo %d %%", a) : a == b ? fmt(L"Batería %d %%", a) : fmt(L"Izquierdo %d %%, derecho %d %%", a, b)}; };
    it->info(L"Estuche", L"")->read = [k] { if (!k->here) return Val{-1, L"Sin leer"}; int c = k->ask(7)[8]; return c > 100 ? Val{-1, L"Sin leer"} : Val{c, fmt(L"Estuche %d %%", c)}; };
    auto add = [&](const wchar_t* n, BYTE rd, BYTE wr, vector<wstring> names, int first, bool adv) { auto c = it->add(n, names.empty() ? Kind::Toggle : Kind::Choice); c->names = names; c->adv = adv; for (int i = 0; i < (int)names.size(); i++) c->opts.push_back(first + i); c->read = [k, rd] { return k->here ? Val{k->ask(rd)[5], L""} : Val{0, L""}; }; c->write = [k, wr](int v) { k->need(); k->out({0xCC, 0x41, wr, 0, 0, (BYTE)v}); }; };
    add(L"Ruido exterior", 0x25, 0x08, {L"Normal", L"Cancelar", L"Ambiente"}, 0, false); add(L"Cancelación adaptable", 0x2C, 0x0D, {}, 0, false); add(L"Fuerza", 0x2B, 0x0C, {L"Baja", L"Media", L"Alta"}, 1, false);
    add(L"Avisos", 0x28, 0x0A, {L"Pitidos", L"Inglés", L"Chino"}, 0, true); add(L"Detectar si los llevas puestos", 0x26, 0x09, {}, 0, true);
    auto c = it->add(L"Luz", Kind::Choice); c->read = [k] { return Val{k->light, L""}; };   // el aparato no dice qué luz tiene: se recuerda la última que elegiste
    c->write = [k](int v) { k->need(); BYTE fx = v >> 24 & 7, r = v >> 16, g = v >> 8, b = v; if (!fx) fx = 1, r = g = b = 0; for (BYTE z : {1, 0}) k->out({0xCC, 0x51, 0x28, 0, 0, z, fx, r, g, b}); k->out({0xCC, 0x50, 0x55}); k->out({0xCC, 0x50, 0x55}); k->light = v; };
    return it;
}
wstring noSerial(const wstring& s, const wchar_t* in) {   // algunos aparatos dan su número de serie como nombre. Se quitan las palabras de 12 letras o más con 4 cifras o más, y las direcciones Bluetooth
    wstring r; auto an = [](wchar_t c) { return (c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z'); };
    for (size_t i = 0; i < s.size();) {
        if (!an(s[i])) { r += s[i++]; continue; } size_t e = i, m = i, k = 0, n = 0; while (e < s.size() && an(s[e])) n += iswdigit(s[e++]) != 0;
        while (k < 6 && m + 1 < s.size() && iswxdigit(s[m]) && iswxdigit(s[m + 1])) { m += 2; if (++k < 6) { if (m < s.size() && (s[m] == L':' || s[m] == L'-')) m++; else break; } } bool mac = k == 6 && m - i == 17 && (m == s.size() || !an(s[m]));
        if (mac) e = m; if (mac || (e - i >= 12 && n >= 4)) r += in; else r += s.substr(i, e - i); i = e;
    }
    while (!r.empty() && r.back() <= L' ') r.pop_back(); return r;
}
wstring hidName(const wstring& p) { HANDLE h = CreateFileW(p.c_str(), 0, 3, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) return L""; wchar_t n[127] = L""; HidD_GetProductString(h, n, sizeof n - 2); CloseHandle(h); wstring s = n; while (!s.empty() && s.back() <= L' ') s.pop_back(); s = noSerial(s); return s.empty() && usbId(p).size() && has(p, L"vid&") ? btName(usbId(p)) : s; }   // por Bluetooth muchos no dan su nombre, pero Windows sí lo sabe
static wstring hidMaker(const wstring& p) { HANDLE h = CreateFileW(p.c_str(), 0, 3, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) return L""; wchar_t n[127] = L""; HidD_GetManufacturerString(h, n, sizeof n - 2); CloseHandle(h); wstring s = n; for (wchar_t c : s) if (c < L' ') return L""; while (!s.empty() && s.back() == L' ') s.pop_back(); s = noSerial(s); return s.size() > 24 ? L"" : s; }   // sin modelo, al menos la marca
static wstring makerOf(const wstring& id) { static const wchar_t* T[][2] = {{L"1e71", L"NZXT"}, {L"1532", L"Razer"}, {L"046d", L"Logitech"}, {L"0b05", L"ASUS"}, {L"1b1c", L"Corsair"}, {L"1038", L"SteelSeries"}, {L"0951", L"HyperX"}, {L"03f0", L"HyperX"}}; for (auto& t : T) if (id.find(t[0]) == 0) return t[1]; return L""; }
// Luces de los micrófonos HyperX: cada paquete lleva 64 bytes. El color se guarda en el micrófono, así que no hay que repetirlo
static vector<vector<BYTE>> micPackets(int top, int low) {
    vector<vector<BYTE>> l; auto reg = [&](BYTE r, BYTE a, BYTE b) { vector<BYTE> p(65); p[1] = 4; p[2] = r; p[8] = a; p[9] = b; l.push_back(p); }; vector<BYTE> c(65), end(65); for (int k = 0; k < 2; k++) { int v = k ? low : top; c[1 + 4 * k] = 0x81; c[2 + 4 * k] = v >> 16; c[3 + 4 * k] = v >> 8; c[4 + 4 * k] = v; } end[1] = 8; end[0x3C] = 0x28; end[0x3D] = 1; end[0x3F] = 0xAA; end[0x40] = 0x55;
    reg(0x53, 1, 0); l.push_back(c); reg(2, 0, 0); reg(0x23, 1, 0); l.push_back(end); reg(2, 0, 0); l.push_back(c); reg(0xF2, 0, 1); return l;   // guardar un cuadro y después mostrarlo
}
static void micLights(const vector<wstring>& ps, vector<ItemP>& r) {
    for (auto& p : ps) {
        wstring id = usbId(p); bool duo = id == L"03f0:098c", ours = duo; for (auto k : {L"0951:171f", L"03f0:0f8b", L"03f0:028c", L"03f0:048c", L"03f0:068c", L"03f0:0d8b", L"03f0:0294"}) ours |= id == k; if (!ours) continue; HANDLE h = CreateFileW(p.c_str(), 0, 3, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) continue;
        PHIDP_PREPARSED_DATA pp; HIDP_CAPS c = {}; if (HidD_GetPreparsedData(h, &pp)) { HidP_GetCaps(pp, &c); HidD_FreePreparsedData(pp); } CloseHandle(h); if (c.UsagePage != 0xFF90 || c.FeatureReportByteLength != 65) continue;
        auto it = make_shared<Item>(); it->group = G::Ear; it->kind = L'm'; it->name = duo ? L"HyperX DuoCast" : L"HyperX QuadCast S"; it->usb = it->hid = id; auto low = make_shared<int>(0), now = make_shared<int>(0);
        auto b = it->add(L"Luz de abajo", Kind::Choice); b->read = [low] { return Val{*low, L""}; }; b->write = [low](int v) { *low = v; };
        auto a = it->add(L"Luz del micrófono", Kind::Choice); a->read = [now] { return Val{*now, L""}; };   // no dice qué luz tiene: se recuerda la última que elegiste
        a->write = [p, low, now](int v) { HANDLE h = CreateFileW(p.c_str(), GENERIC_READ | GENERIC_WRITE, 3, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) throw Err{L"Otra app está usando las luces del micrófono"}; bool ok = true; for (auto& q : micPackets(v, *low)) { if (!(ok = HidD_SetFeature(h, q.data(), q.size()))) break; Sleep(15); } CloseHandle(h); if (!ok) throw Err{L"El micrófono no aceptó el cambio"}; *now = v; };
        r.push_back(it); return;
    }
}
static bool ghost(const wstring& id) { return id == L"046d:c231" || id == L"046d:c232"; }   // el ratón y el teclado virtuales que crea G HUB
static bool nameless(const wstring& n) { return n.empty() || has(n, L"receiver") || has(n, L"dongle") || (has(n, L"2.4g") && !has(n, L"keyboard") && !has(n, L"mouse")); }   // habla del receptor, no del aparato
struct Kind2 { int mouse = 99, key = 99, keys = 0; bool radio = false; };   // en qué parte del aparato aparecen el ratón y el teclado, cuántos teclados dice llevar y si tiene tecla de modo avión
static bool isRat(const Kind2& f, bool bt) { return bt && f.mouse < 99 && f.key < 99 ? !f.radio && f.keys < 2 && f.mouse < f.key : f.mouse <= f.key; }   // por Bluetooth todo va junto: cuenta lo que se anuncia primero
static void plainHid(const vector<wstring>& ps, const vector<wstring>& done, vector<ItemP>& r) {   // ratones y teclados de cualquier marca: solo se leen su nombre y su tipo
    struct F : Kind2 { wstring id, path; bool bt = false; }; vector<F> l;
    for (auto& p : ps) {
        wstring id = usbId(p); if (id.empty() || ghost(id) || id.find(L"31e3") == 0 || std::find(done.begin(), done.end(), id) != done.end()) continue; HANDLE h = CreateFileW(p.c_str(), 0, 3, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) continue;
        PHIDP_PREPARSED_DATA pp; HIDP_CAPS c = {}; if (HidD_GetPreparsedData(h, &pp)) { HidP_GetCaps(pp, &c); HidD_FreePreparsedData(pp); } CloseHandle(h); if (c.UsagePage != 1 || (c.Usage != 2 && c.Usage != 6 && c.Usage != 14)) continue;
        F* f = 0; for (auto& x : l) if (x.id == id) f = &x; if (!f) { l.emplace_back(); f = &l.back(); f->id = id; f->path = p; f->bt = has(p, L"vid&"); } if (c.Usage == 14) { f->radio = true; continue; } f->keys += c.Usage == 6; size_t m = p.find(f->bt ? L"&col" : L"mi_"); int mi = m == wstring::npos ? 0 : wcstol(p.c_str() + m + (f->bt ? 4 : 3), 0, 16); int& q = c.Usage == 2 ? f->mouse : f->key; q = min(q, mi);
    }
    for (auto& f : l) {
        if (f.mouse == 99 && f.key == 99) continue; wstring n = hidName(f.path); auto m = model(L"rt", n, f.id); if (has(n, L"virtual") || (!m && (model(L"amc", n, f.id) || has(n, L"headset") || has(n, L"headphone") || has(n, L"microphone") || has(n, L"audio") || has(n, L"camera")))) continue;   // la rueda de volumen de unos auriculares también dice ser un teclado
        bool rat = m ? m->kind == L'r' : has(n, L"mouse") ? true : has(n, L"keyboard") || has(n, L"teclado") ? false : isRat(f, f.bt); auto it = make_shared<Item>(); it->group = rat ? G::Mouse : G::Keyboard; it->usb = f.id; bool rx = nameless(n);
        wstring mk = n.empty() || rx ? hidMaker(f.path) : L""; if (n.empty() && mk.empty()) mk = makerOf(f.id); it->name = n.empty() || rx ? (rat ? L"Ratón" : L"Teclado") + (mk.empty() ? L"" : L" " + mk) : n; it->info(L"Conexión", f.bt ? L"Bluetooth" : (rx && !n.empty()) || has(n, L"wireless") || has(n, L"2.4g") || has(n, L"lightspeed") ? L"Inalámbrica" : L"USB"); r.push_back(it);
    }
}
// Puntero: ajustes de Windows, iguales para cualquier ratón
static void pointer(const ItemP& it) {
    auto sp = [](UINT a, UINT b, void* p) { if (!SystemParametersInfoW(a, b, p, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE)) throw Err{L"Windows no aceptó el cambio"}; };
    auto c = it->add(L"Velocidad del puntero", Kind::Range); c->min = 1; c->max = 20; c->def = 10; c->read = [] { int v = 10; SystemParametersInfoW(SPI_GETMOUSESPEED, 0, &v, 0); return Val{v, L""}; }; c->write = [sp](int v) { sp(SPI_SETMOUSESPEED, 0, (void*)(INT_PTR)v); };
    c = it->add(L"Aceleración", Kind::Toggle); c->read = [] { int m[3] = {}; SystemParametersInfoW(SPI_GETMOUSE, 0, m, 0); return Val{m[2] ? 1 : 0, L""}; }; c->write = [sp](int v) { int m[3] = {v ? 6 : 0, v ? 10 : 0, v}; sp(SPI_SETMOUSE, 0, m); };
    c = it->add(L"Líneas por giro de rueda", Kind::Range); c->min = 1; c->max = 15; c->def = 3; c->read = [] { UINT v = 3; SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &v, 0); return Val{(int)min(v, 15u), L""}; }; c->write = [sp](int v) { sp(SPI_SETWHEELSCROLLLINES, v, 0); };
    c = it->add(L"Tiempo de doble clic", Kind::Range); c->min = 200; c->max = 900; c->step = 50; c->def = 500; c->unit = L" ms"; c->read = [] { return Val{(int)GetDoubleClickTime(), L""}; }; c->write = [sp](int v) { sp(SPI_SETDOUBLECLICKTIME, v, 0); };
    c = it->add(L"Botones para zurdos", Kind::Toggle); c->def = 0; c->read = [] { return Val{GetSystemMetrics(SM_SWAPBUTTON) ? 1 : 0, L""}; }; c->write = [sp](int v) { sp(SPI_SETMOUSEBUTTONSWAP, v, 0); };
}
vector<wstring> hidPaths() {
    GUID g; HidD_GetHidGuid(&g); HDEVINFO s = SetupDiGetClassDevsW(&g, 0, 0, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE); SP_DEVICE_INTERFACE_DATA d; d.cbSize = sizeof d; vector<wstring> ps;
    for (DWORD i = 0; SetupDiEnumDeviceInterfaces(s, 0, &g, i, &d); i++) { DWORD n = 0; SetupDiGetDeviceInterfaceDetailW(s, &d, 0, 0, &n, 0); vector<BYTE> b(n); auto x = (SP_DEVICE_INTERFACE_DETAIL_DATA_W*)b.data(); x->cbSize = sizeof *x; if (SetupDiGetDeviceInterfaceDetailW(s, &d, x, n, 0, 0)) ps.push_back(low(x->DevicePath)); }
    SetupDiDestroyDeviceInfoList(s); return ps;
}
static void scanHid(vector<ItemP>& r) {
    auto ps = hidPaths(); bool woot = false; vector<wstring> done;
    for (auto& p : ps) {
        if (p.find(L"vid_31e3") != wstring::npos && !woot) { woot = true; auto it = make_shared<Item>(); it->group = G::Keyboard; it->name = p.find(L"pid_1232") != wstring::npos ? L"Wooting Two HE" : hidName(p); if (it->name.empty()) it->name = L"Teclado Wooting"; it->note = L"Este modelo se ajusta en Wootility, la app de Wooting."; it->info(L"Conexión", L"USB"); wstring live, name = it->name;
            for (auto& q : ps) if (q.find(L"vid_31e3") != wstring::npos) {   // un canal para ajustes y otro para el recorrido
                HANDLE h = CreateFileW(q.c_str(), GENERIC_READ | GENERIC_WRITE, 3, 0, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, 0); if (h == INVALID_HANDLE_VALUE) h = CreateFileW(q.c_str(), GENERIC_READ, 3, 0, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, 0); if (h == INVALID_HANDLE_VALUE) continue;
                PHIDP_PREPARSED_DATA pp; HIDP_CAPS c = {}; if (HidD_GetPreparsedData(h, &pp)) { HidP_GetCaps(pp, &c); HidD_FreePreparsedData(pp); }
                if (c.UsagePage == 0xFF55 && c.InputReportByteLength == 2047) { try { it = wooting(h, name); auto at = q.find(L"pid_"); int pid = wcstol(q.substr(at + 4, 4).c_str(), 0, 16) >> 8; it->cells->wide = pid == 0x12 ? 22.5f : pid == 0x11 || pid == 0x14 ? 18.25f : 15; } catch (...) { it->note = L"El teclado no respondió. Cierra Wootility si está abierta y pulsa Buscar aparatos en Ajustes."; } } else { if (c.UsagePage == 0xFF54 && c.InputReportByteLength == 49) live = q; CloseHandle(h); }
            } it->id = live; it->hid = usbId(p); r.push_back(it); }
        if (p.find(L"vid_0b05&pid_1ad3") != wstring::npos && p.find(L"col04") != wstring::npos) { HANDLE h = CreateFileW(p.c_str(), GENERIC_READ | GENERIC_WRITE, 3, 0, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, 0); if (h != INVALID_HANDLE_VALUE) r.push_back(ear(h)), r.back()->hid = usbId(p); continue; }
        if (p.find(L"vid_046d") == wstring::npos || centurion(usbId(p))) continue; HANDLE h = CreateFileW(p.c_str(), GENERIC_READ | GENERIC_WRITE, 3, 0, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, 0); if (h == INVALID_HANDLE_VALUE) continue;
        PHIDP_PREPARSED_DATA pp; HIDP_CAPS c = {}; if (HidD_GetPreparsedData(h, &pp)) { HidP_GetCaps(pp, &c); HidD_FreePreparsedData(pp); } if (c.UsagePage < 0xFF00 || c.InputReportByteLength != 20 || c.OutputReportByteLength != 20) { CloseHandle(h); continue; }
        auto k = make_shared<Link>(h); bool any = false; for (BYTE ix : {1, 0xFF}) { k->idx = ix; Link::B o; try { if (k->ask(0, 1, {0, 0, 0x5A}, o) && o[0] >= 2) { any = true; break; } } catch (Err&) {} }
        ItemP it; wstring usb = usbId(p); if (any) try { it = mouse(k, usb); } catch (Err&) {}
        vector<ItemP> more; for (auto id : {L"046d:c52b", L"046d:c532", L"046d:c548", L"046d:c534", L"046d:c545", L"046d:c547"}) if (usb == id) for (BYTE ix = 2; ix <= 6; ix++) {   // receptores que comparten varios aparatos: uno por lugar
            HANDLE h2 = CreateFileW(p.c_str(), GENERIC_READ | GENERIC_WRITE, 3, 0, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, 0); if (h2 == INVALID_HANDLE_VALUE) break; auto q = make_shared<Link>(h2); q->idx = ix; Link::B o; try { if (q->ask(0, 1, {0, 0, 0x5A}, o, 200) && o[0] >= 2) { auto e = mouse(q, usb); e->id = usb + fmt(L".%d", ix); more.push_back(e); } } catch (Err&) {} }
        if (!it && !more.empty()) { for (auto& e : more) e->hid = usb, r.push_back(e); done.push_back(usb); continue; }
        auto hs = model(L"a", hidName(p), usb); if (!it && hs) { it = make_shared<Item>(); it->group = G::Ear; it->kind = L'a'; it->name = hs->name; it->note = L"No responden. Enciéndelos y pulsa Buscar aparatos en Ajustes."; it->info(L"Receptor", L"Conectado"); }
        if (!it) { it = make_shared<Item>(); it->group = G::Mouse; it->name = p.find(L"pid_c54d") != wstring::npos ? L"G Pro X Superlight 2" : L"Ratón Logitech"; it->note = L"No responde. Enciéndelo o muévelo y aquí aparecerán su batería y sus ajustes."; it->info(L"Receptor", L"Conectado")->read = [k] { for (BYTE ix : {1, 0xFF}) { k->idx = ix; Link::B o; try { if (k->ask(0, 1, {0, 0, 0x5A}, o) && o[0] >= 2) return Val{1, L""}; } catch (Err&) {} } return Val{0, L""}; }; }
        done.push_back(it->hid = usb); r.push_back(it); for (auto& e : more) e->hid = usb, r.push_back(e);
    }
    plainHid(ps, done, r); micLights(ps, r); brands(ps, r); profiles(ps, r); for (auto& i : r) { if (i->group == G::Mouse) pointer(i); if (i->group == G::Keyboard) typing(i); }
}

// ---------- Equipo ----------
// Gráfica: se pregunta al núcleo de Windows, como el Administrador de tareas. La biblioteca de NVIDIA ocupaba 20 MB.
struct KAdapter { UINT h; LUID luid; ULONG sources; BOOL precise; }; struct KEnum { ULONG n; KAdapter* a; }; struct KQuery { UINT h; int type; void* data; UINT size; };
struct KPerf { ULONG index; ULONGLONG memHz, maxMemHz, maxMemOc, memBand, pcieBand; ULONG rpm, power, temp; UCHAR over; };   // potencia y temperatura en décimas
struct KNames { wchar_t adapter[MAX_PATH], bios[MAX_PATH], dac[MAX_PATH], chip[MAX_PATH]; }; struct KSeg { ULONGLONG video, system, shared; }; struct KLuid { LUID luid; UINT h; }; struct KClose { UINT h; };
template <class F> static F gdi(const char* n) { return (F)(void*)GetProcAddress(GetModuleHandleW(L"gdi32.dll"), n); }
static bool ask(UINT h, int type, void* d, UINT size) { static auto f = gdi<LONG(WINAPI*)(KQuery*)>("D3DKMTQueryAdapterInfo"); KQuery k = {h, type, d, size}; return f && f(&k) >= 0; }
static KPerf perf(LUID id) {
    static auto o = gdi<LONG(WINAPI*)(KLuid*)>("D3DKMTOpenAdapterFromLuid"); static auto c = gdi<LONG(WINAPI*)(KClose*)>("D3DKMTCloseAdapter"); KLuid k = {id, 0}; KPerf p = {}; bool ok = false;
    if (o && c && o(&k) >= 0) { ok = ask(k.h, 62, &p, sizeof p); KClose z = {k.h}; c(&z); } if (!ok || !p.temp) throw Err{L"La gráfica no respondió"}; return p;
}
static void scanPc(vector<ItemP>& r) {
    KAdapter ad[16]; KEnum en = {16, ad}; auto list = gdi<LONG(WINAPI*)(KEnum*)>("D3DKMTEnumAdapters2"); auto shut = gdi<LONG(WINAPI*)(KClose*)>("D3DKMTCloseAdapter");
    if (list && shut && list(&en) >= 0) for (ULONG i = 0; i < en.n; i++) {
        static KNames n; KSeg sg = {}; LUID id = ad[i].luid; memset(&n, 0, sizeof n); bool ok = ask(ad[i].h, 8, &n, sizeof n); ask(ad[i].h, 3, &sg, sizeof sg); KClose z = {ad[i].h}; shut(&z); if (!ok || !n.adapter[0] || has(n.adapter, L"Microsoft") || sg.video < (128 << 20)) continue;
        auto it = make_shared<Item>(); it->group = G::Gpu; it->name = it->id = n.adapter; if (it->name.find(L"NVIDIA GeForce ") == 0) it->name = it->name.substr(15);
        try { perf(id); it->info(L"Temperatura", L"")->read = [id] { int v = perf(id).temp / 10; return Val{v, fmt(L"%d °C", v)}; }; it->info(L"Ventilador", L"")->read = [id] { int v = perf(id).rpm; return Val{v, v ? fmt(L"%d rpm", v) : L"Parado"}; };
            it->info(L"Consumo", L"")->read = [id] { int v = perf(id).power / 10; return Val{v, fmt(L"%d %% de su máximo", v)}; }; } catch (Err&) {}
        if (auto m = gpuMaker(n.adapter); !m.empty()) it->info(L"Fabricante", m); it->info(L"Memoria", fmt(L"%.0f GB", sg.video / 1073741824.0)); wchar_t dv[64] = L""; HDEVINFO s = SetupDiGetClassDevsW(0, L"PCI", 0, DIGCF_ALLCLASSES | DIGCF_PRESENT); SP_DEVINFO_DATA d; d.cbSize = sizeof d;
        for (DWORD k = 0; SetupDiEnumDeviceInfo(s, k, &d); k++) { wchar_t t[256] = L""; SetupDiGetDeviceRegistryPropertyW(s, &d, SPDRP_DEVICEDESC, 0, (BYTE*)t, sizeof t, 0); if (wcscmp(t, n.adapter)) continue; HKEY r = SetupDiOpenDevRegKey(s, &d, DICS_FLAG_GLOBAL, 0, DIREG_DRV, KEY_READ); DWORD z = sizeof dv; if (r != INVALID_HANDLE_VALUE) { RegQueryValueExW(r, L"DriverVersion", 0, 0, (BYTE*)dv, &z); RegCloseKey(r); } }
        SetupDiDestroyDeviceInfoList(s); wstring v = dv; if (has(n.adapter, L"NVIDIA") && v.size() > 6) { wstring q; for (wchar_t x : v) if (x != L'.') q += x; q = q.substr(q.size() - 5); v = q.substr(0, 3) + L"." + q.substr(3); } if (!v.empty()) it->info(L"Driver", v); r.push_back(it);
    }
    auto it = make_shared<Item>(); it->group = G::Disk; it->name = L"Discos";
    for (int i = 0; i < 16; i++) {
        HANDLE h = CreateFileW(fmt(L"\\\\.\\PhysicalDrive%d", i).c_str(), 0, 3, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) continue; STORAGE_PROPERTY_QUERY pq = {}; pq.PropertyId = StorageDeviceProperty; BYTE b[4096] = {}; DWORD n; wstring name = L"Disco", t;
        if (DeviceIoControl(h, IOCTL_STORAGE_QUERY_PROPERTY, &pq, sizeof pq, b, sizeof b, &n, 0)) { auto x = (STORAGE_DEVICE_DESCRIPTOR*)b; if (x->ProductIdOffset) { const char* c = (char*)b + x->ProductIdOffset; name.assign(c, c + strlen(c)); while (!name.empty() && name.back() == ' ') name.pop_back(); } }
        BYTE gb[256]; if (DeviceIoControl(h, IOCTL_DISK_GET_DRIVE_GEOMETRY_EX, 0, 0, gb, sizeof gb, &n, 0)) t = fmt(L"%lld GB", ((DISK_GEOMETRY_EX*)gb)->DiskSize.QuadPart / 1000000000);
        // Salud NVMe: el propio disco dice cuánto se ha gastado y si tiene avisos
        memset(b, 0, sizeof b); auto pqs = (STORAGE_PROPERTY_QUERY*)b; pqs->PropertyId = (STORAGE_PROPERTY_ID)50; auto ps = (STORAGE_PROTOCOL_SPECIFIC_DATA*)pqs->AdditionalParameters; ps->ProtocolType = ProtocolTypeNvme; ps->DataType = NVMeDataTypeLogPage; ps->ProtocolDataRequestValue = 2; ps->ProtocolDataOffset = sizeof *ps; ps->ProtocolDataLength = 512;
        if (DeviceIoControl(h, IOCTL_STORAGE_QUERY_PROPERTY, b, sizeof b, b, sizeof b, &n, 0)) { auto pd = &((STORAGE_PROTOCOL_DATA_DESCRIPTOR*)b)->ProtocolSpecificData; BYTE* l = (BYTE*)pd + pd->ProtocolDataOffset; if (pd->ProtocolDataLength >= 512) t += l[0] ? wstring(L", revisar") : fmt(L", %d %% de vida", max(0, 100 - l[5])); }
        CloseHandle(h); it->info(name, t);
    }
    if (!it->ctls.empty()) r.push_back(it);
    it = make_shared<Item>(); it->group = G::Net; it->name = L"Red"; MIB_IF_TABLE2* tb; if (!GetIfTable2(&tb)) { for (ULONG i = 0; i < tb->NumEntries; i++) { auto& e = tb->Table[i]; if (e.InterfaceAndOperStatusFlags.ConnectorPresent && e.InterfaceAndOperStatusFlags.HardwareInterface && !e.InterfaceAndOperStatusFlags.FilterInterface && e.OperStatus == IfOperStatusUp) it->info(e.Description, fmt(L"%llu Mbps", e.TransmitLinkSpeed / 1000000)); } FreeMibTable(tb); } if (!it->ctls.empty()) r.push_back(it);
    it = make_shared<Item>(); it->group = G::Warn; it->name = L"Avisos"; HDEVINFO s = SetupDiGetClassDevsW(0, 0, 0, DIGCF_ALLCLASSES | DIGCF_PRESENT); SP_DEVINFO_DATA d; d.cbSize = sizeof d;
    for (DWORD i = 0; SetupDiEnumDeviceInfo(s, i, &d); i++) { ULONG st = 0, pr = 0; if (CM_Get_DevNode_Status(&st, &pr, d.DevInst, 0) || !pr) continue; wchar_t n[256] = L"Aparato sin nombre"; if (!SetupDiGetDeviceRegistryPropertyW(s, &d, SPDRP_FRIENDLYNAME, 0, (BYTE*)n, sizeof n, 0)) SetupDiGetDeviceRegistryPropertyW(s, &d, SPDRP_DEVICEDESC, 0, (BYTE*)n, sizeof n, 0); it->info(n, fmt(L"Sin driver o con fallo (código %lu)", pr)); }
    SetupDiDestroyDeviceInfoList(s); if (!it->ctls.empty()) r.push_back(it);
}
wstring yetiProblem() {                            // Windows ve el USB del Yeti pero su driver falló
    wstring r; HDEVINFO s = SetupDiGetClassDevsW(0, L"USB", 0, DIGCF_ALLCLASSES | DIGCF_PRESENT); SP_DEVINFO_DATA d; d.cbSize = sizeof d; wchar_t id[300];
    for (DWORD i = 0; SetupDiEnumDeviceInfo(s, i, &d); i++) if (SetupDiGetDeviceInstanceIdW(s, &d, id, 300, 0) && has(id, L"vid_b58e")) { ULONG st = 0, pr = 0; if (!CM_Get_DevNode_Status(&st, &pr, d.DevInst, 0) && pr) r = fmt(L"%lu", pr); }
    SetupDiDestroyDeviceInfoList(s); return r;
}
vector<ItemP> scan(bool audioOnly) {
    vector<ItemP> r; void (*f[])(vector<ItemP>&) = {scanAudio, bluetooth, airpods, scanCam, scanScreens, scanHid, bluetoothRest, scanPc, laptop}; for (int i = 0; i < (audioOnly ? 3 : 9); i++) try { f[i](r); } catch (...) {}
    for (auto& i : r) for (auto& c : i->ctls) if (c->read) try { Val v = c->read(); c->val = v.v; if (!v.text.empty()) c->text = v.text; } catch (Err& e) { c->err = e.msg; }
    return r;
}
#ifdef PRUEBA
ItemP fakeRat(int leds) {                          // un G705 de mentira para las capturas
    auto k = make_shared<Link>(nullptr); k->fake = [leds](BYTE feat, BYTE fn, const vector<BYTE>& a, Link::B& o) { o = {}; if (!feat) { int id = a[0] << 8 | a[1]; o[0] = id == 0x8071 ? 9 : id == 0x8081 ? 10 : 0; return true; } if (feat == 9 && !fn) { if (a[0] == 0xFF) o[2] = 1; else if (a[1] == 0xFF) o[4] = 3; else o[3] = a[1] == 2 ? 10 : a[1]; } if (feat == 10 && !fn && !a[2]) for (int i = 1; i <= leds; i++) o[2 + i / 8] |= 1 << (i % 8); return true; };
    auto it = make_shared<Item>(); it->group = G::Mouse; it->name = L"Logitech G705"; it->id = it->usb = L"046d:falso"; recall(L"046d:falso.1|mezcla", 2, false); recall(L"046d:falso.1|efecto", 1, false); extras(it, k, it->usb); for (auto& c : it->ctls) if (c->read) c->val = c->read().v; return it;
}
int checkMouse(const wchar_t* out, bool real) {    // edición del perfil del ratón; con «real», además en el que está conectado, dejándolo igual
    FILE* f = _wfopen(out, L"ab"); int bad = 0; auto t = [&](const char* n, bool ok) { bad += !ok; fprintf(f, "%s %s\n", ok ? "bien " : "FALLO", n); };
    vector<BYTE> m(255, 0xFF); const BYTE h[] = {3, 3, 0, 0, 0x20, 3, 0x20, 3, 2, 0xB0, 4, 0xB0, 4, 2}; std::copy(h, h + 14, m.begin()); int c = crc16(m.data(), 253); m[253] = c >> 8; m[254] = c; auto a = m; t("suma CRC", crc16((const BYTE*)"123456789", 9) == 0x29B1);
    t("raton cambia DPI", Rat::edit(a, true, 0, 800, 3, 1600, -1) && a[4] == 0x40 && a[5] == 6 && a[6] == 0x40 && a[8] == 2 && a[9] == 0xB0 && a[0] == 3 && crc16(a.data(), 253) == (a[253] << 8 | a[254])); a = m; t("raton cambia sondeo", Rat::edit(a, true, 0, 800, 3, 0, 5) && a[0] == 3 && a[1] == 5 && a[4] == 0x20); a = m; t("raton distinto: no se toca", !Rat::edit(a, true, 0, 900, 3, 1600, -1) && a == m); a[20] = 0; t("raton con suma mala: no se toca", !Rat::edit(a, true, 0, 800, 3, 1600, -1));
    Rat r; r.list = {100, 0xE001, 200, 0xE002, 500, 0xE005, 1000, 0xE00A, 2000, 0xE014, 5000, 0xE032, 10000, 0xE064, 20000}; t("raton redondea", r.snap(850) == 850 && r.snap(2050) == 2060 && r.snap(5050) == 5050 && r.snap(10050) == 10100 && r.snap(100) == 100);
    int seen = 0; if (real) for (int n = 0; n < 5 && !seen; n++, Sleep(seen ? 0 : 3000)) for (auto& i : scan(false)) if (i->group == G::Mouse && i->save) { seen++; auto d = i->get(L"Sensibilidad"), z = i->get(L"Tasa de sondeo"); try { int d0 = d->read().v, z0 = z->read().v; auto go = [&](int a, int b) { d->write(a); z->write(b); i->save(); Sleep(600); int x = d->read().v, y = z->read().v; fprintf(f, "  pide %d DPI %d Hz: lee %d, %d\n", a, b, x, y); return x == a && y == b; };
        bool one = go(d0 + 50, 500), two = go(d0 + 50, 2000), three = go(1600, 1000); t("raton real", one); t("raton real 2000 Hz", two); t("raton real 1600 DPI", three); t("raton real como estaba", go(d0, z0)); } catch (Err& e) { char b[300]; WideCharToMultiByte(CP_UTF8, 0, e.msg.c_str(), -1, b, 300, 0, 0); fprintf(f, "FALLO %s\n", b); bad++; } }
    if (real) t("raton encontrado", seen); fclose(f); return bad;
}
int restoreMouse(const wchar_t* from, const wchar_t* out) {   // devuelve al ratón la primera copia guardada, byte a byte
    vector<BYTE> m; if (FILE* f = _wfopen(from, L"rb")) { char b[4096] = ""; if (fgets(b, sizeof b, f)) for (char* p = b; isxdigit(*p); p += 3) m.push_back(strtol(p, 0, 16)); fclose(f); } FILE* o = _wfopen(out, L"ab"); int r = 1;
    if (m.size() == 255 && crc16(m.data(), 253) == (m[253] << 8 | m[254])) for (auto& i : scan(false)) if (i->group == G::Mouse && testRat) { auto& k = *testRat; try { int sec = W(k.k->must(k.mem, 4, {}), 0); fprintf(o, "sector %d, antes %d DPI %d Hz\n", sec, k.nowDpi(), k.nowHz()); k.store(sec, m); bool same = k.load(sec, 255) == m; k.k->must(k.mem, 3, {(BYTE)(sec >> 8), (BYTE)sec}); for (int t = 0; t < 6; t++) { Sleep(500); fprintf(o, "despues %d DPI %d Hz, igual %d, al mando %d\n", k.nowDpi(), k.nowHz(), same, k.own()); } r = !same; } catch (Err& e) { fprintf(o, "FALLO %ls\n", e.msg.c_str()); } break; }
    fclose(o); return r;
}
int checkNames(const wchar_t* out) {               // nombres reales de los informes de la comunidad
    FILE* f = _wfopen(out, L"wb"); int bad = 0; auto t = [&](const char* n, bool ok) { bad += !ok; fprintf(f, "%s %s\n", ok ? "bien " : "FALLO", n); };
    t("Akko conserva su nombre", !nameless(L"Akko 2.4G Wireless Keyboard")); t("receptor Logitech", nameless(L"USB Receiver")); t("receptor 2.4G", nameless(L"2.4G Wireless")); t("sin nombre", nameless(L"")); { Kind2 a, b, c; a.key = 1; a.mouse = 3; a.keys = 2; a.radio = true; b.mouse = 3; b.key = 4; b.keys = 1; c.mouse = c.key = 0; c.keys = 1; t("teclado Bluetooth con rueda es teclado", !isRat(a, true)); t("raton Bluetooth con macros es raton", isRat(b, true)); t("por cable sigue igual", isRat(c, false)); } t("G HUB fuera", ghost(L"046d:c232") && ghost(L"046d:c231") && !ghost(L"046d:c547"));
    auto a = model(L"a", L"ASTRO A30", L"9886:0050"); t("A30 por numero", a && a->name == L"Astro A30"); auto b = model(L"a", L"", L"9886:0050"); t("A30 sin nombre", b); auto q = model(L"mac", L"", L"03f0:068c"); t("QuadCast S por numero", q && q->name == L"HyperX QuadCast S"); auto g = model(L"r", L"G705 Mouse", L"046d:c547"); auto L = micPackets(0x112233, 0x445566); auto hex = [](const vector<BYTE>& v) { std::string s; char c[4]; for (int i = 0; i < 10; i++) { sprintf(c, "%02x", v[i]); s += c; } return s; }; const char* W[] = {"00045300000000000100", "00811122338144556600", "00040200000000000000", "00042300000000000100", "00080000000000000000", "00040200000000000000", "00811122338144556600", "0004f200000000000001"}; bool same = L.size() == 8; for (int i = 0; same && i < 8; i++) same = L[i].size() == 65 && hex(L[i]) == W[i]; t("paquetes de luz", same && L[4][60] == 0x28 && L[4][61] == 1 && L[4][62] == 0 && L[4][63] == 0xAA && L[4][64] == 0x55);
    // ratón de mentira con la luz nueva (0x8071): dos zonas, la segunda sin «Respirar»
    { auto rat = [](int page, bool shy, vector<std::pair<int, vector<BYTE>>>* log) { auto k = make_shared<Link>(nullptr); k->idx = 77; k->fake = [=](BYTE feat, BYTE fn, const vector<BYTE>& a, Link::B& o) { o = {}; if (!feat) { int id = a[0] << 8 | a[1]; o[0] = id == page ? 9 : 0; return true; } if (feat != 9) return false; static const int FX[2][5] = {{0, 1, 10, 0x15, 4}, {0, 1, 3, 0, 0}};
              if (fn == 0) { if (a[0] == 0xFF) { o[0] = o[1] = 0xFF; o[2] = 2; } else if (a[1] == 0xFF) { o[0] = a[0]; o[1] = 0xFF; o[3] = a[0] + 1; o[4] = a[0] ? 3 : 5; } else { o[0] = a[0]; o[1] = a[1]; o[3] = FX[a[0]][a[1]]; } return true; }
              if (shy && fn == 5 && a[1] == 1) throw Err{L"no"}; log->push_back({fn, a}); return true; }; return k; };
      vector<std::pair<int, vector<BYTE>>> l; typedef vector<BYTE> V; auto it = make_shared<Item>(); it->group = G::Mouse; extras(it, rat(0x8071, false, &l), L"prueba"); auto e = it->get(L"Efecto de las luces"), c = it->get(L"Color de las luces"); t("8071 aparece", e && c && e->opts == vector<int>({0, 1, 2, 3, 4})); t("8071 solo lee al buscarlo", l.empty());
      if (e && c) { e->write(1); int h = hue(210100); t("8071 fija: toma, dos zonas y suelta el reposo", l.size() == 4 && l[0] == std::pair(5, V{1, 3, 5}) && l[1].first == 1 && l[1].second.size() == 13 && l[1].second[0] == 0 && l[1].second[1] == 1 && (l[1].second[2] << 16 | l[1].second[3] << 8 | l[1].second[4]) == h && l[1].second[12] == 1 && l[2].second[0] == 1 && l[3] == std::pair(5, V{1, 1, 0}));
          l.clear(); e->write(2); t("8071 respirar: solo la zona que puede", l.size() == 3 && l[1].second[0] == 0 && l[1].second[1] == 2 && (l[1].second[5] << 8 | l[1].second[6]) == 5000 && l[1].second[8] == 100); l.clear(); c->write(120100); t("8071 el color respeta el efecto", l.size() == 3 && l[1].second[1] == 2 && e->read().v == 2 && c->read().v == 120100);
          l.clear(); e->write(3); t("8071 espectro: cada zona con el suyo", l.size() == 4 && l[1].second[1] == 3 && l[1].second[10] == 100 && l[2].second[1] == 2 && l[2].second[9] == 100); l.clear(); e->write(4); t("8071 vuelve a la original", l.size() == 1 && l[0] == std::pair(5, V{1, 0, 0}) && c->read().v == -1); }
      l.clear(); auto i2 = make_shared<Item>(); extras(i2, rat(0x8071, true, &l), L"prueba"); bool ok = i2->get(L"Efecto de las luces") != nullptr; if (ok) try { i2->get(L"Efecto de las luces")->write(1); } catch (Err&) { ok = false; } t("8071 si no suelta el reposo, sigue", ok && l.size() == 3);
      l.clear(); auto i3 = make_shared<Item>(); i3->name = L"Otro"; extras(i3, rat(0x8081, false, &l), L"prueba2"); t("luz desconocida: no toca nada y la anota", !i3->get(L"Efecto de las luces") && l.empty() && has(logitechStory(), L"Otro: 8081")); logiMiss.clear();
      // combinar: por zonas, y por luz suelta cuando el ratón las declara
      for (auto n : {L"mezcla", L"color2", L"color3", L"color", L"efecto"}) recall(wstring(L"prueba3.77|") + n, -1, false); l.clear(); auto i4 = make_shared<Item>(); i4->group = G::Mouse; i4->name = L"Zonas"; extras(i4, rat(0x8071, false, &l), L"prueba3"); auto m4 = i4->get(L"Combinar las luces"), s4 = i4->get(L"Segundo color de las luces"); t("combinar: con dos zonas, hasta dos colores", m4 && m4->opts.size() == 2 && s4 && !i4->get(L"Tercer color de las luces") && !s4->show() && l.empty() && has(logitechStory(), L"Zonas: 8071, zona 0 con efectos 0 1 a 15 4, zona 1 con efectos 0 1 3"));
      if (m4 && s4) { auto rgb3 = [](const V& a, int at) { return a[at] << 16 | a[at + 1] << 8 | a[at + 2]; }; m4->write(1); m4->val = 1; t("combinar: cada zona con su color", s4->show() && l.size() == 4 && rgb3(l[1].second, 2) == hue(210100) && rgb3(l[2].second, 2) == hue(345100) && i4->get(L"Efecto de las luces")->read().v == 1); l.clear(); s4->write(120100); t("combinar: cambia solo el segundo", l.size() == 4 && rgb3(l[1].second, 2) == hue(210100) && rgb3(l[2].second, 2) == hue(120100)); l.clear(); m4->write(0); t("combinar: vuelve a un color", l.size() == 4 && rgb3(l[2].second, 2) == hue(210100));
          for (int n : {1, 2, 8}) { wstring u = fmt(L"prueba4%d", n); for (auto q : {L"mezcla", L"color2", L"color3", L"color", L"efecto"}) recall(u + L".77|" + q, -1, false); vector<std::pair<int, V>> g; auto k = make_shared<Link>(nullptr); k->idx = 77; k->fake = [&g, n](BYTE feat, BYTE fn, const V& a, Link::B& o) { o = {}; if (!feat) { int id = a[0] << 8 | a[1]; o[0] = id == 0x8071 ? 9 : id == 0x8081 ? 10 : 0; return true; } if (feat == 9 && !fn) { if (a[0] == 0xFF) o[2] = 1; else if (a[1] == 0xFF) o[4] = 3; else o[3] = a[1] == 2 ? 10 : a[1]; return true; } if (feat == 10 && !fn) { if (!a[2]) for (int i = 1; i <= n; i++) o[2 + i / 8] |= 1 << (i % 8); return true; } g.push_back({feat * 16 + fn, a}); return true; };
              auto i5 = make_shared<Item>(); i5->group = G::Mouse; extras(i5, k, u); auto m5 = i5->get(L"Combinar las luces"); if (n < 2) { t("una sola luz: no ofrece combinar", !m5 && i5->get(L"Color de las luces")); continue; } if (!m5) { t("por luz: ofrece combinar", false); continue; } t("por luz: tres colores solo si caben", m5->opts.size() == (n > 2 ? 3u : 2u) && g.empty()); if (n < 8) continue;
              m5->write(2); t("por luz: orden y cantidad", g.size() == 10 && g[0].first == 0x95 && g[1].first == 0x91 && g[2].second == V({0xFF, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1}) && g[3].first == 0xA1 && g[4].first == 0xA1 && g[5] == std::pair(0xA7, V{0}) && g[6].second == g[3].second && g[9] == std::pair(0x95, V{1, 1, 0}));
              if (g.size() == 10) { auto& p = g[3].second; auto& q = g[4].second; t("por luz: reparte los tres", p.size() == 16 && q.size() == 16 && p[0] == 1 && q[12] == 8 && rgb3(p, 1) == hue(210100) && rgb3(p, 13) == hue(345100) && rgb3(q, 13) == hue(45100)); } g.clear(); i5->get(L"Efecto de las luces")->write(2); t("por luz: respirar usa un color", g.size() == 3 && g[1].first == 0x91); } }
      logiMiss.clear(); for (auto& m : recalled()) if (has(m.first, L"prueba")) forget(m.first); }
    { auto z = zoneLight(1, 2, 1, 0x102030); t("Logitech luz fija", z.size() == 12 && z[0] == 1 && z[1] == 2 && z[2] == 0x10 && z[4] == 0x30 && !z[5]); z = zoneLight(0, 3, 0x15, 0); t("Logitech espectro nuevo", z[3] == 255 && (z[8] << 8 | z[9]) == 5000 && z[10] == 100); t("Logitech espectro", (z = zoneLight(0, 3, 3, 0)).size() == 12 && (z[7] << 8 | z[8]) == 5000 && z[9] == 100); t("Logitech bateria por voltaje", volts(4200) == 100 && volts(3811) == 50 && volts(3400) == 0 && volts(3830) > 50 && volts(3830) < 60); auto h = model(L"a", L"", L"046d:0ab5"); t("G733 son audifonos", h && h->name == L"Logitech G733"); auto n = model(L"t", L"", L"1e71:2136"); t("NZXT Function 2 por numero", n && n->name == L"NZXT Function 2"); n = model(L"p", L"G27FC", L""); t("Gigabyte G27FC por nombre", n && n->name == L"Gigabyte G27FC"); }
    t("G705", g && g->name == L"Logitech G705"); fclose(f); return bad;
}
#endif
