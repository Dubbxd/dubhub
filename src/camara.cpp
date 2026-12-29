// SPDX-License-Identifier: GPL-3.0-only
// Tu imagen en vivo en la ficha de la cámara. Solo captura mientras la pides; no guarda ni envía nada.
#include "core.h"
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>

using std::min; using std::max;
Camera cam;
struct Camera::Run { std::atomic<bool> quit{false}, told{false}; std::mutex m; IMFMediaSource* src = nullptr; HANDLE done = CreateEventW(0, 1, 0, 0); ~Run() { CloseHandle(done); } };
static HANDLE lastDone;                            // una sesión a la vez: la nueva espera a que la anterior suelte la cámara, pero no para siempre

// Windows carga estas piezas solo al encender la cámara
static struct MF {
    decltype(&MFStartup) up; decltype(&MFShutdown) down; decltype(&MFCreateAttributes) attrs; decltype(&MFCreateMediaType) type; decltype(&MFEnumDeviceSources) devs; decltype(&MFCreateSourceReaderFromMediaSource) reader;
    bool load() {
        if (reader) return true; HMODULE a = LoadLibraryExW(L"mfplat.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32), b = LoadLibraryExW(L"mf.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32), c = LoadLibraryExW(L"mfreadwrite.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!a || !b || !c) return false;
        auto get = [](HMODULE h, const char* n, auto& f) { f = (std::decay_t<decltype(f)>)(void*)GetProcAddress(h, n); return !!f; };
        return get(a, "MFStartup", up) && get(a, "MFShutdown", down) && get(a, "MFCreateAttributes", attrs) && get(a, "MFCreateMediaType", type) && get(b, "MFEnumDeviceSources", devs) && get(c, "MFCreateSourceReaderFromMediaSource", reader);
    }
} mf;
static wstring stem(const wstring& s) { return s.substr(0, s.find(L"#{")); }   // el mismo aparato, sin la clase con la que se pidió

static HRESULT source(const wstring& path, IMFMediaSource** out) {
#ifdef PRUEBA
    if (auto v = _wgetenv(L"CAMVIDEO")) { auto mk = (decltype(&MFCreateSourceResolver))(void*)GetProcAddress(GetModuleHandleW(L"mfplat.dll"), "MFCreateSourceResolver"); Com<IMFSourceResolver> r; Com<IUnknown> u; MF_OBJECT_TYPE k; HRESULT h = mk(&r); if (FAILED(h) || FAILED(h = r->CreateObjectFromURL(v, MF_RESOLUTION_MEDIASOURCE, 0, &k, (IUnknown**)&u))) return h; return u->QueryInterface(__uuidof(IMFMediaSource), (void**)out); }
#endif
    Com<IMFAttributes> a; HRESULT h = mf.attrs(&a, 1); if (FAILED(h)) return h; a->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE, MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID);
    IMFActivate** l = nullptr; UINT32 n = 0; h = mf.devs(a.p, &l, &n); if (FAILED(h)) return h; h = MF_E_NOT_FOUND;
    for (UINT32 i = 0; i < n; i++) { wchar_t* s = nullptr; UINT32 z; if (h == MF_E_NOT_FOUND && SUCCEEDED(l[i]->GetAllocatedString(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_SYMBOLIC_LINK, &s, &z))) { if (!_wcsicmp(stem(s).c_str(), stem(path).c_str())) { h = l[i]->ActivateObject(__uuidof(IMFMediaSource), (void**)out); } CoTaskMemFree(s); } l[i]->Release(); }
    CoTaskMemFree(l); return h;
}
static const DWORD ALL = MF_SOURCE_READER_ALL_STREAMS;
static wstring four(const GUID& g) { wstring s; for (int i = 0; i < 4; i++) { wchar_t c = g.Data1 >> 8 * i & 255; s += c > 32 && c < 127 ? c : L'.'; } return s == L"...." || g.Data1 < 256 ? fmt(L"tipo %lu", g.Data1) : s; }
static bool known(const GUID& g) { for (auto& k : {MFVideoFormat_NV12, MFVideoFormat_YUY2, MFVideoFormat_MJPG, MFVideoFormat_UYVY, MFVideoFormat_I420, MFVideoFormat_IYUV, MFVideoFormat_YV12, MFVideoFormat_RGB24, MFVideoFormat_RGB32, MFVideoFormat_H264}) if (g == k) return true; return false; }   // en color y con traductor en Windows; los infrarrojos de Windows Hello no valen
static DWORD pick(IMFSourceReader* r, wstring& all) {   // las cámaras de laptop pueden dar varios canales: color, foto e infrarrojo
    DWORD best = MF_SOURCE_READER_FIRST_VIDEO_STREAM; for (DWORD s = 0; s < 8; s++) { Com<IMFMediaType> t; if (FAILED(r->GetNativeMediaType(s, 0, &t))) { Com<IMFMediaType> q; if (FAILED(r->GetNativeMediaType(s + 1, 0, &q))) break; continue; } GUID a = {}; t->GetGUID(MF_MT_MAJOR_TYPE, &a); if (a != MFMediaType_Video) continue; int n = 0; bool ok = false; wstring kinds; for (DWORD i = 0; i < 400; i++) { Com<IMFMediaType> q; if (FAILED(r->GetNativeMediaType(s, i, &q))) break; GUID g = {}; q->GetGUID(MF_MT_SUBTYPE, &g); n++; ok |= known(g); wstring k = four(g); if (kinds.find(k) == wstring::npos) kinds += L" " + k; }
        all += fmt(L" canal %lu (%d):", s, n) + kinds + L";"; if (ok && best == (DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM) best = s; } return best;
}
static void smallest(IMFSourceReader* r, DWORD V) {         // el formato más pequeño que llena el hueco: menos USB y menos CPU
    Com<IMFMediaType> best; double top = 1e18;
    for (DWORD i = 0; i < 400; i++) { Com<IMFMediaType> t; if (FAILED(r->GetNativeMediaType(V, i, &t))) break; UINT64 z = 0, f = 0; GUID g = {}; t->GetUINT64(MF_MT_FRAME_SIZE, &z); t->GetUINT64(MF_MT_FRAME_RATE, &f); t->GetGUID(MF_MT_SUBTYPE, &g); double w = z >> 32, h = (UINT32)z, fps = (UINT32)f ? (double)(f >> 32) / (UINT32)f : 0; if (w < 1 || h < 1 || !known(g)) continue;
        double c = w * h; if (w < 640) c += 4e7; if (fabs(w / h - 16 / 9.) > .05) c += 3e6; if (fps < 24) c += 2e7; if (fps > 31) c += 2e5 * fps / 30; if (g != MFVideoFormat_NV12 && g != MFVideoFormat_YUY2) c += 5e4; if (g == MFVideoFormat_H264) c += 9e7; if (c < top) top = c, best = t; }
    if (best) r->SetCurrentMediaType(V, 0, best.p);
}
static HRESULT shape(IMFSourceReader* r, DWORD V, Camera::Frame& f) {
    Com<IMFMediaType> t; HRESULT h = r->GetCurrentMediaType(V, &t); if (FAILED(h)) return h; UINT64 z = 0; t->GetUINT64(MF_MT_FRAME_SIZE, &z); f.w = z >> 32; f.h = (UINT32)z; UINT32 v = 0; f.full = SUCCEEDED(t->GetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, &v)) && v == 1; v = 0; f.hd = SUCCEEDED(t->GetUINT32(MF_MT_YUV_MATRIX, &v)) && v == 1; v = 0; f.stride = SUCCEEDED(t->GetUINT32(MF_MT_DEFAULT_STRIDE, &v)) && (int)v > 0 ? v : f.w; return f.w > 1 && f.h > 1 && f.w <= 4096 && f.h <= 4096 ? S_OK : MF_E_INVALIDMEDIATYPE;
}
HRESULT Camera::session(Run* s, const wstring& path, int way) {   // 0: conversor completo de Windows, el único que acepta YUY2, muy común en laptops; 1: el sencillo; 2: el completo, con el formato que trae la cámara
    DWORD V = MF_SOURCE_READER_FIRST_VIDEO_STREAM; Com<IMFMediaSource> src; step = 1; HRESULT h = source(path, &src); if (FAILED(h)) return h;
    { std::lock_guard<std::mutex> g(s->m); s->src = src.p; } HANDLE seen = CreateEventW(0, 1, 0, 0); bool cut = false;
    std::thread dog([&] { if (WaitForSingleObject(seen, 6000) == WAIT_TIMEOUT) { std::lock_guard<std::mutex> g(s->m); cut = true; src->Shutdown(); } });   // encendida pero sin dar imagen: se corta y se prueba de otra forma
    h = [&]() -> HRESULT {
        Com<IMFAttributes> a; Com<IMFSourceReader> r; Com<IMFMediaType> t; HRESULT h; Frame f; if (FAILED(h = mf.attrs(&a, 1))) return h; a->SetUINT32(way != 1 ? MF_SOURCE_READER_ENABLE_ADVANCED_VIDEO_PROCESSING : MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, 1); step = 2; if (FAILED(h = mf.reader(src.p, a.p, &r))) return h; step = 3; wstring all; DWORD v = pick(r.p, all); note(all); r->SetStreamSelection(ALL, FALSE); if (FAILED(r->SetStreamSelection(v, TRUE))) r->SetStreamSelection(V, TRUE); else V = v; if (way < 2) smallest(r.p, V); { Com<IMFMediaType> q; GUID g = {}; UINT64 z = 0; if (SUCCEEDED(r->GetCurrentMediaType(V, &q))) q->GetGUID(MF_MT_SUBTYPE, &g), q->GetUINT64(MF_MT_FRAME_SIZE, &z), note(L" usa " + four(g) + fmt(L" %dx%d", (int)(z >> 32), (int)z)); }
        if (FAILED(h = mf.type(&t))) return h; t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video); t->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12); if (FAILED(h = r->SetCurrentMediaType(V, 0, t.p))) { note(L" (sin conversión)"); return h; } if (FAILED(h = shape(r.p, V, f))) return h; step = 4;
        while (!s->quit) {
            DWORD fl = 0; Com<IMFSample> p; h = r->ReadSample(V, 0, 0, &fl, 0, &p); if (s->quit) return S_OK; if (FAILED(h)) return h; if (fl & (MF_SOURCE_READERF_ERROR | MF_SOURCE_READERF_ENDOFSTREAM)) return MF_E_VIDEO_RECORDING_DEVICE_INVALIDATED; if (fl & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED && FAILED(h = shape(r.p, V, f))) return h; if (!p) { Sleep(5); continue; }
            Com<IMFMediaBuffer> b; Com<IMF2DBuffer> d; BYTE* q = nullptr; LONG k = f.stride; DWORD len = 0; if (FAILED(p->ConvertToContiguousBuffer(&b))) continue; bool two = SUCCEEDED(b->QueryInterface(__uuidof(IMF2DBuffer), (void**)&d)) && SUCCEEDED(d->Lock2D(&q, &k)); if (!two && FAILED(b->Lock(&q, 0, &len))) continue;
            // el plano de color empieza tras las filas de luz; algunas cámaras rellenan el alto hasta un múltiplo de 16
            int rows = f.h; if (!two) { int all = k > 0 ? (int)(len / k) * 2 / 3 : 0; if (all < f.h) { b->Unlock(); continue; } rows = all; }
            if (k >= f.w) { std::lock_guard<std::mutex> g(m); now.w = f.w; now.h = f.h; now.full = f.full; now.hd = f.hd; now.stride = f.w; now.px.resize(f.w * (f.h + f.h / 2)); for (int y = 0; y < f.h; y++) memcpy(&now.px[y * f.w], q + (size_t)y * k, f.w); for (int y = 0; y < f.h / 2; y++) memcpy(&now.px[(f.h + y) * f.w], q + (size_t)(rows + y) * k, f.w); }
            if (two) d->Unlock2D(); else b->Unlock(); { std::lock_guard<std::mutex> g(s->m); if (s->quit) return S_OK; state = Live; }
#ifdef PRUEBA
            if (_wgetenv(L"CAMVIDEO")) Sleep(20);   // un archivo se lee de golpe; una cámara, no
#endif
            if (!frames++ || WaitForSingleObject(seen, 0)) SetEvent(seen); if (!s->told.exchange(true)) { auto n = notify; auto keep = run; ui([n, keep] { keep->told = false; n(); }); }
        } return S_OK; }();
    SetEvent(seen); dog.join(); CloseHandle(seen); { std::lock_guard<std::mutex> g(s->m); s->src = nullptr; } src->Shutdown(); return cut && !s->quit ? HRESULT_FROM_WIN32(ERROR_TIMEOUT) : h;
}
void Camera::start(const wstring& path, std::function<void()> f) {
    if (run) return; run = std::make_shared<Run>(); notify = f; state = Opening; since = GetTickCount64(); auto s = run; HANDLE before = lastDone; lastDone = nullptr; DuplicateHandle(GetCurrentProcess(), s->done, GetCurrentProcess(), &lastDone, 0, 0, DUPLICATE_SAME_ACCESS);
    std::thread([this, s, path, before] {
        if (before) { WaitForSingleObject(before, 4000); CloseHandle(before); } since = GetTickCount64(); { std::lock_guard<std::mutex> g(m); log.clear(); } error = S_OK; CoInitializeEx(0, COINIT_MULTITHREADED); HRESULT h = S_OK;
        for (int k = 0; !s->quit; k++) {           // recién apagada, una cámara puede tardar en aceptar otra vez: se insiste un poco antes de dar error
            int was = frames; if (k) since = GetTickCount64(); note(fmt(L"\n   Intento %d:", k + 1));
#ifdef PRUEBA
            if (fakeRun) h = fakeRun(s->quit, [this, s] { std::lock_guard<std::mutex> g(s->m); if (!s->quit) state = Live, frames++; }); else
#endif
            if (!mf.load() || FAILED(mf.up(MF_VERSION, MFSTARTUP_LITE))) h = E_FAIL; else { h = session(s.get(), path, k % 3); mf.down(); }
            if (FAILED(h)) error = h, note(fmt(L" paso %d, error %08X", (int)step, (unsigned)h));
            if (SUCCEEDED(h) || h == E_ACCESSDENIED || k == 4) break; if (frames != was) k = 0, state = Opening, since = GetTickCount64(); for (int i = 0; i < 6 * (k + 1) && !s->quit; i++) Sleep(50);
        }
        CoUninitialize(); SetEvent(s->done); if (!s->quit) ui([this, s, h] { if (run != s) return; run.reset(); error = h; state = h == E_ACCESSDENIED ? Denied : h == MF_E_VIDEO_RECORDING_DEVICE_PREEMPTED || h == MF_E_HW_MFT_FAILED_START_STREAMING || h == HRESULT_FROM_WIN32(ERROR_SHARING_VIOLATION) || h == HRESULT_FROM_WIN32(ERROR_BUSY) ? Busy : Fail; clear(); notify(); });
    }).detach();
}
void Camera::clear() { std::lock_guard<std::mutex> g(m); vector<BYTE>().swap(now.px); now.w = now.h = 0; }
void Camera::stop(bool wait) {
    if (run) { auto s = run; run.reset(); { std::lock_guard<std::mutex> g(s->m); s->quit = true; } auto end = [s](DWORD ms) { if (WaitForSingleObject(s->done, ms) == WAIT_OBJECT_0) return; std::lock_guard<std::mutex> g(s->m); if (s->src) s->src->Shutdown(); }; if (wait) end(1500), WaitForSingleObject(s->done, 1500); else std::thread(end, 1500).detach(); }   // si la cámara no contesta, se corta igual
    if (state == Opening || state == Live) state = Off; clear();
}
// Pasa la imagen al tamaño del hueco y la voltea como un espejo
bool Camera::paint(DWORD* out, int W, int H) {
    std::lock_guard<std::mutex> g(m); if (now.px.empty()) return false; int w = now.w, h = now.h; const BYTE *Y = now.px.data(), *C = Y + w * h; float z = min(w / (float)W, h / (float)H); int sx = (int)(z * 65536), ox = (int)((w - z * W) * 32768), oy = (int)((h - z * H) * 32768);
    int off = now.full ? 0 : 16, ky = now.full ? 256 : 298, r = now.hd ? now.full ? 403 : 459 : now.full ? 359 : 409, gu = now.hd ? now.full ? 48 : 55 : now.full ? 88 : 100, gv = now.hd ? now.full ? 120 : 136 : now.full ? 183 : 208, b = now.hd ? now.full ? 475 : 541 : now.full ? 454 : 516; auto cl = [](int v) { return (DWORD)(v < 0 ? 0 : v > 65535 ? 255 : v >> 8); };
    for (int y = 0; y < H; y++) {
        int fy = min((h - 1) << 16, oy + y * sx), y0 = fy >> 16, y1 = min(h - 1, y0 + 1), ty = fy >> 8 & 255; const BYTE *a = Y + y0 * w, *c = Y + y1 * w, *q = C + min(h / 2 - 1, y0 / 2) * w; DWORD* d = out + y * W + W - 1; int fx = ox;
        for (int x = 0; x < W; x++, fx += sx, d--) { int x0 = min(w - 1, fx >> 16), x1 = min(w - 1, x0 + 1), tx = fx >> 8 & 255, l = ((a[x0] * (256 - tx) + a[x1] * tx) * (256 - ty) + (c[x0] * (256 - tx) + c[x1] * tx) * ty) >> 16, u = q[(x0 & ~1) < w - 1 ? x0 & ~1 : w - 2] - 128, v = q[(x0 & ~1) < w - 1 ? (x0 & ~1) + 1 : w - 1] - 128, k = (l - off) * ky + 128; *d = cl(k + b * u) | cl(k - gu * u - gv * v) << 8 | cl(k + r * v) << 16; }
    } return true;
}
void Camera::fake() {                              // carta de prueba para revisar el diseño sin encender la cámara: arriba claro, izquierda roja
    std::lock_guard<std::mutex> g(m); now.w = 640; now.h = 360; now.full = now.hd = false; now.px.assign(640 * 540, 128); for (int y = 0; y < 360; y++) for (int x = 0; x < 640; x++) now.px[y * 640 + x] = 235 - y * 180 / 360 - (x / 40 + y / 40) % 2 * 20; for (int y = 0; y < 180; y++) for (int x = 0; x < 320; x++) { now.px[(360 + y) * 640 + x * 2 + 1] = x < 100 ? 200 : 128; now.px[(360 + y) * 640 + x * 2] = x > 220 ? 200 : 128; } state = Live;
}
int Camera::light() { std::lock_guard<std::mutex> g(m); if (now.px.empty()) return -1; long long s = 0; for (int i = 0; i < now.w * now.h; i++) s += now.px[i]; return s * 10 / (now.w * now.h); }
