// SPDX-License-Identifier: GPL-3.0-only
#include "core.h"
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <mmsystem.h>
#include <xmmintrin.h>
using std::max; using std::min;

static WAVEFORMATEX mono(int ch) { WAVEFORMATEX f = {}; f.wFormatTag = 3; f.nChannels = ch; f.nSamplesPerSec = 48000; f.wBitsPerSample = 32; f.nBlockAlign = ch * 4; f.nAvgBytesPerSec = 48000 * ch * 4; return f; }
static Com<IAudioClient> client(const wstring& id) {
    Com<IMMDeviceEnumerator> e; Com<IMMDevice> d; Com<IAudioClient> c; HRESULT h;
    if (FAILED(h = CoCreateInstance(__uuidof(MMDeviceEnumerator), 0, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&e)) || FAILED(h = e->GetDevice(id.c_str(), &d)) || FAILED(h = d->Activate(__uuidof(IAudioClient), CLSCTX_ALL, 0, (void**)&c))) throw h;
    return c;
}
#define HR(x) do { HRESULT h_ = (x); if (FAILED(h_)) throw h_; } while (0)
static const DWORD CONVERT = 0x88000000;           // Windows convierte el formato si hace falta

struct Sink {                                      // escucharse o enviar la voz al cable virtual
    Com<IAudioClient> c; Com<IAudioRenderClient> r; UINT32 size = 0;
    explicit Sink(const wstring& id) { c = client(id); WAVEFORMATEX f = mono(2); HR(c->Initialize(AUDCLNT_SHAREMODE_SHARED, CONVERT, 2000000, 0, &f, 0)); HR(c->GetBufferSize(&size)); HR(c->GetService(__uuidof(IAudioRenderClient), (void**)&r)); quiet(960); HR(c->Start()); }
    ~Sink() { if (c) c->Stop(); }
    void quiet(UINT32 n) { BYTE* b; if (SUCCEEDED(r->GetBuffer(n, &b))) r->ReleaseBuffer(n, AUDCLNT_BUFFERFLAGS_SILENT); }
    void write(const float* m, UINT32 n) {
        UINT32 pad; HR(c->GetCurrentPadding(&pad)); if (pad > 3840 || pad + n + 960 > size) return;   // más de 80 ms: descarta para no retrasarse
        if (!pad) quiet(960);
        BYTE* b; HR(r->GetBuffer(n, &b)); float* o = (float*)b; for (UINT32 i = 0; i < n; i++) o[2 * i] = o[2 * i + 1] = m[i]; r->ReleaseBuffer(n, 0);
    }
};
void Engine::start(const wstring& id) { if (running) return; stop(); ResetEvent(ev); error = 0; rms = -120; peak = 0; running = true; th = std::thread([=] { loop(id); }); }
void Engine::stop() { SetEvent(ev); if (th.joinable()) th.join(); running = false; rms = -120; record(nullptr); }
void Engine::route(const wstring& a, const wstring& b) { std::lock_guard<std::mutex> l(m); mon = a; cab = b; }
void Engine::tune(const int g[5]) { std::lock_guard<std::mutex> l(m); for (int i = 0; i < 5; i++) curve[i] = g[i]; rev++; }
void Engine::record(shared_ptr<Take> t) { std::lock_guard<std::mutex> l(m); rec = t; }
bool Engine::recording() { std::lock_guard<std::mutex> l(m); return !!rec; }
void Engine::loop(wstring id) {
    _mm_setcsr(_mm_getcsr() | 0x8040);             // los valores casi nulos cuentan como cero: gastan mucho procesador
    CoInitializeEx(0, COINIT_MULTITHREADED);
    try {
        Com<IAudioClient> c = client(id); WAVEFORMATEX f = mono(1); Com<IAudioClient2> c2;
        // Señal directa: sin esto, el filtro de voz de Windows borra el fondo y parece que no llega sonido
        if (SUCCEEDED(c->QueryInterface(__uuidof(IAudioClient2), (void**)&c2))) { AudioClientProperties p = {}; p.cbSize = sizeof p; p.Options = AUDCLNT_STREAMOPTIONS_RAW; direct = SUCCEEDED(c2->SetClientProperties(&p)); }
        HR(c->Initialize(AUDCLNT_SHAREMODE_SHARED, CONVERT, 2000000, 0, &f, 0)); Com<IAudioCaptureClient> cap; HR(c->GetService(__uuidof(IAudioCaptureClient), (void**)&cap)); HR(c->Start());
        std::unique_ptr<Sink> sm, sc; wstring im, ic; int cur = -1, seen = -1; std::unique_ptr<Dsp> dsp; std::unique_ptr<Denoise> den; vector<float> raw, wet; double sum = 0; float pk = 0; int cnt = 0;
        auto swap = [](std::unique_ptr<Sink>& s, wstring& now, const wstring& want) { if (now == want) return; s.reset(); now = want; if (!want.empty()) try { s.reset(new Sink(want)); } catch (HRESULT) {} };
#ifdef PRUEBA
        vector<float> fake; size_t at = 0; if (const wchar_t* p = _wgetenv(L"DUBHUV_VOZ")) if (FILE* q = _wfopen(p, L"rb")) { fake.resize(480000); fake.resize(fread(fake.data(), 4, fake.size(), q)); fclose(q); }
#endif
        while (WaitForSingleObject(ev, sm || sc ? 10 : 60) == WAIT_TIMEOUT) {
            shared_ptr<Take> t; wstring wm, wc; { std::lock_guard<std::mutex> l(m); t = rec; wm = mon; wc = cab; }
            if (prof != cur) { cur = prof; dsp.reset(new Dsp(PROF[cur])); seen = -1; } if (rev != seen) { std::lock_guard<std::mutex> l(m); seen = rev; dsp->tune(curve); }
            swap(sm, im, wm); swap(sc, ic, wc); UINT32 n = 0; HR(cap->GetNextPacketSize(&n));
            while (n) {
                BYTE* b; UINT32 k; DWORD fl; HR(cap->GetBuffer(&b, &k, &fl, 0, 0)); raw.resize(k); wet.resize(k);
                if (fl & AUDCLNT_BUFFERFLAGS_SILENT) std::fill(raw.begin(), raw.end(), 0.f); else memcpy(raw.data(), b, k * 4);
                cap->ReleaseBuffer(k);
#ifdef PRUEBA
                if (!fake.empty()) for (auto& x : raw) { x = fake[at]; at = (at + 1) % fake.size(); }
#endif
                bool need = sm || sc; int cl = clean; if (!need || !cl) den.reset(); else if (!den) den.reset(new Denoise);
                for (UINT32 i = 0; i < k; i++) {
                    float x = raw[i], ax = fabsf(x); sum += x * x; pk = max(pk, ax); if (need) wet[i] = dsp->run(den ? den->run(x, KEEP[cl]) : x);
                    if (++cnt == 3200) { rms = dB((float)sqrt(sum / cnt)); peak = pk; fresh = true; if (t) { t->blocks.push_back(rms); if (pk > .985f) t->clips++; } sum = 0; pk = 0; cnt = 0; }   // 15 lecturas por segundo
                }
                if (t) { t->raw.insert(t->raw.end(), raw.begin(), raw.end()); }
                try { if (sm) sm->write(wet.data(), k); } catch (HRESULT) { sm.reset(); } try { if (sc) sc->write(wet.data(), k); } catch (HRESULT) { sc.reset(); }
                HR(cap->GetNextPacketSize(&n));
            }
        }
        c->Stop();
    } catch (HRESULT h) { error = h; }
    running = false; CoUninitialize();
}

wstring grade(const Take& t, const Profile& p, float& fix) {
    fix = 0; vector<float> b = t.blocks, v; if (b.size() < 10) return L"No llegó suficiente audio. Repite la prueba.";
    std::sort(b.begin(), b.end()); float noise = b[b.size() / 10], s = 0; for (float x : b) if (x > max(-55.f, noise + 9)) { v.push_back(x); s += x; }
    if (v.size() < 8) return L"No detecté tu voz. Repite la prueba hablando más cerca.";
    s /= v.size(); wstring n = fmt(L"Tu voz: %.0f dB. Ruido de fondo: %.0f dB. ", s, max(-90.f, noise));
    if (t.clips > 1) return n + L"Satura: baja la ganancia del micrófono y repite.";
    if (fabsf(p.target - s) >= 4) { fix = p.target - s; return n + fmt(L"Para %ls conviene estar cerca de %.0f dB.", p.name, p.target); }
    return n + (s - noise < 20 ? wstring(L"Buen nivel, pero hay ruido: acércate más y baja la ganancia.") : fmt(L"Buen nivel para %ls.", p.name));
}
void playSide(const wstring& id, int side) {       // dos notas suaves por un solo lado, para comprobar que no están al revés
    static std::atomic<bool> busy{false}; if (busy.exchange(true)) return;
    std::thread([id, side] { CoInitializeEx(0, COINIT_MULTITHREADED); try {
        Com<IAudioClient> c = client(id); WAVEFORMATEX f = mono(2); Com<IAudioRenderClient> r; const UINT32 n = 33600; HR(c->Initialize(AUDCLNT_SHAREMODE_SHARED, CONVERT, 10000000, 0, &f, 0)); HR(c->GetService(__uuidof(IAudioRenderClient), (void**)&r)); BYTE* b; HR(r->GetBuffer(n, &b));
        float* o = (float*)b; for (UINT32 i = 0; i < n; i++) { UINT32 k = i % 16800; float t = k / 48000.f, e = min(1.f, t * 100) * min(1.f, (16800 - k) / 2400.f) * expf(-5 * t); o[2 * i + side] = .16f * e * sinf(6.2831853f * (i < 16800 ? 523.25f : 659.26f) * t); o[2 * i + 1 - side] = 0; }
        HR(r->ReleaseBuffer(n, 0)); HR(c->Start()); Sleep(900); c->Stop(); } catch (...) {} CoUninitialize(); busy = false; }).detach();
}
static vector<BYTE> wav;
void stopWav() { PlaySoundW(0, 0, 0); wav.clear(); wav.shrink_to_fit(); }
void playWav(const vector<float>& s) {
    stopWav(); DWORD n = s.size() * 2; wav.resize(44 + n); BYTE* w = wav.data(); auto d = [&](int o, DWORD v) { memcpy(w + o, &v, 4); };
    memcpy(w, "RIFF", 4); d(4, 36 + n); memcpy(w + 8, "WAVEfmt ", 8); d(16, 16); d(20, 0x10001); d(24, 48000); d(28, 96000); d(32, 0x100002); memcpy(w + 36, "data", 4); d(40, n);
    short* o = (short*)(w + 44); for (float x : s) *o++ = (short)(max(-1.f, min(1.f, x)) * 32767); PlaySoundW((LPCWSTR)w, 0, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}
