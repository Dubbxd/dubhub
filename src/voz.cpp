// SPDX-License-Identifier: GPL-3.0-only
// Motor de voz: ecualizador, supresión de ruido y dinámica. Lo comparten la app y el filtro de Windows
#include "core.h"
extern "C" {
#include "rnnoise/rnnoise.h"
}
using std::max; using std::min;

const Profile PROF[3] = {
    {L"Discord", L"En Discord, Voz y vídeo: desactiva el control automático de ganancia y no uses Krisp a la vez que «Quitar ruido».", 80, 0, -18, 3, 6, 60, 4, -3, -20},
    {L"Stream", L"En OBS no añadas filtros a esta voz: ya lleva puerta, compresor y limitador.", 90, -45, -18, 3, 5, 60, 6, -6, -20},
    {L"Podcast", L"Graba a 48 kHz y a unos 15 cm, con el ruido en Natural o Apagado. Exporta a −16 LUFS con pico máximo de −1 dB.", 80, 0, -20, 2.5f, 10, 120, 4, -1, -20}};

// ---------- Ecualizador ----------
const Band EQ[5] = {{L"Graves", 120, .7f, -1}, {L"Caja", 300, 1, 0}, {L"Medios", 1000, .8f, 0}, {L"Claridad", 3500, .8f, 0}, {L"Aire", 8000, .7f, 1}};
const int EQDEF[3][5] = {{-2, -2, 0, 3, 1}, {1, -3, 0, 3, 2}, {2, -2, 0, 2, 1}};
const Band TONE[5] = {{L"Graves", 80, .7f, -1}, {L"Cuerpo", 250, .8f, 0}, {L"Medios", 1000, .8f, 0}, {L"Claridad", 4000, .8f, 0}, {L"Brillo", 10000, .7f, 1}};
void Biquad::set(const Band& b, float g, float rate) {
    double A = pow(10, g / 40), w = 2 * 3.14159265358979 * std::min(b.hz, rate * .45f) / rate, c = cos(w), al = sin(w) / (2 * b.q), r = 2 * sqrt(A) * al, s = b.kind, n0, n1, n2, d0, d1, d2;
    if (!b.kind) { n0 = 1 + al * A; n1 = d1 = -2 * c; n2 = 1 - al * A; d0 = 1 + al / A; d2 = 1 - al / A; }
    else { n0 = A * (A + 1 + s * (A - 1) * c + r); n1 = -2 * s * A * (A - 1 + s * (A + 1) * c); n2 = A * (A + 1 + s * (A - 1) * c - r); d0 = A + 1 - s * (A - 1) * c + r; d1 = 2 * s * (A - 1 - s * (A + 1) * c); d2 = A + 1 - s * (A - 1) * c - r; }
    b0 = n0 / d0; b1 = n1 / d0; b2 = n2 / d0; a1 = d1 / d0; a2 = d2 / d0;
}
float Biquad::db(float hz) const { double w = 2 * 3.14159265358979 * hz / 48000, c = cos(w), s = sin(w), c2 = cos(2 * w), s2 = sin(2 * w), nr = b0 + b1 * c + b2 * c2, ni = b1 * s + b2 * s2, dr = 1 + a1 * c + a2 * c2, di = a1 * s + a2 * s2; return 10 * log10((nr * nr + ni * ni) / (dr * dr + di * di)); }
// ---------- Ecualizador de lo que escuchas ----------
float Tone::room(const int g[5]) { Biquad b[5]; for (int i = 0; i < 5; i++) b[i].set(TONE[i], g[i]); float top = 0; for (int k = 0; k <= 60; k++) { float hz = 20 * powf(1000, k / 60.f), d = 0; for (auto& q : b) d += q.db(hz); top = std::max(top, d); } return top; }
void Tone::apply() { gain = powf(10, -pre / 20); flat = false; rest = 0; for (int i = 0; i < 5; i++) { Biquad b; b.set(TONE[i], now[i], rate); for (auto& c : eq) { auto z1 = c[i].z1, z2 = c[i].z2; c[i] = b; c[i].z1 = z1; c[i].z2 = z2; } } }
void Tone::open(float hz) { *this = Tone(); rate = hz; }
void Tone::tune(const int g[5], bool jump) { for (int i = 0; i < 5; i++) want[i] = g[i]; preWant = room(g); if (jump) { for (int i = 0; i < 5; i++) now[i] = want[i]; pre = preWant; if (pre || std::any_of(now, now + 5, [](float v) { return v != 0; })) apply(); } }
bool Tone::step() { auto go = [](float& a, float b) { bool m = a != b; a = fabsf(b - a) <= .025f ? b : a + (b > a ? .025f : -.025f); return m; }; bool m = go(pre, preWant); for (int i = 0; i < 5; i++) m |= go(now[i], want[i]); if (m) apply(); return m; }   // pasos pequeños: al mover una barra no truena
void Tone::run(const float* x, float* y, int n, int ch) {
    for (int f = 0, e; f < n; f = e) { e = std::min(n, f + (step() ? 8 : n));
        if (!flat && pre < .001f && std::all_of(now, now + 5, [](float v) { return v == 0; }) && (rest += e - f) > rate / 4) { flat = true; for (auto& c : eq) for (auto& q : c) q.z1 = q.z2 = 0; }   // plano: espera a que se apague la cola y deja de trabajar
        if (flat) { if (x != y) memcpy(y + f * ch, x + f * ch, (e - f) * ch * 4); continue; }
        for (int c = 0; c < ch; c++) { if (c >= CH) { for (int i = f; i < e; i++) y[i * ch + c] = x[i * ch + c] * gain; continue; } auto q = eq[c]; for (int i = f; i < e; i++) { float s = x[i * ch + c]; if (!(fabsf(s) < 64)) s = 0; s *= gain; for (int k = 0; k < 5; k++) s = q[k].run(s); y[i * ch + c] = s; } } }
}
static void fft(vector<float>& re, vector<float>& im) {
    int n = re.size(); for (int i = 1, j = 0; i < n; i++) { int b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); } }
    for (int l = 2; l <= n; l <<= 1) for (int k = 0; k < l / 2; k++) { float a = -6.2831853f * k / l, c = cosf(a), s = sinf(a); for (int i = k; i < n; i += l) { int j = i + l / 2; float x = re[j] * c - im[j] * s, y = re[j] * s + im[j] * c; re[j] = re[i] - x; im[j] = im[i] - y; re[i] += x; im[i] += y; } }
}
bool matchVoice(const vector<float>& raw, int out[5]) {
    // Espectro medio del habla por tercios de octava, de 100 Hz a 12,5 kHz (Byrne y otros, 1994)
    static const float LT[22] = {54.4f, 57.7f, 56.8f, 60.2f, 60.3f, 59, 62.1f, 62.1f, 60.5f, 56.8f, 53.7f, 53, 52, 48.7f, 48.1f, 46.8f, 45.6f, 44.5f, 44.3f, 43.7f, 43.4f, 41.3f}; static const int R[5][2] = {{0, 2}, {3, 6}, {8, 11}, {14, 17}, {18, 21}};
    const int N = 4096; struct Fr { float e; float p[5]; }; vector<Fr> f; vector<float> re(N), im(N);
    for (size_t o = 0; o + N <= raw.size(); o += N / 2) { Fr r = {}; for (int i = 0; i < N; i++) { re[i] = raw[o + i] * (.5f - .5f * cosf(6.2831853f * i / N)); im[i] = 0; } fft(re, im);
        for (int b = 0; b < 5; b++) { float lo = 1000 * powf(10, (R[b][0] - 10.5f) / 10), hi = 1000 * powf(10, (R[b][1] - 9.5f) / 10); for (int k = lo * N / 48000 + 1; k <= hi * N / 48000; k++) r.p[b] += re[k] * re[k] + im[k] * im[k]; } for (int b = 1; b < 4; b++) r.e += r.p[b]; f.push_back(r); }
    if (f.size() < 20) return false; std::sort(f.begin(), f.end(), [](const Fr& a, const Fr& b) { return a.e < b.e; }); size_t q = f.size() / 5; if (!q || f[f.size() - 1 - q / 2].e < 30 * f[q / 2].e + 1e-9f) return false;   // sin 15 dB entre hablar y callar no hay voz clara
    double v[5] = {}, n[5] = {}; for (size_t i = 0; i < f.size(); i++) for (int b = 0; b < 5; b++) { if (i < q) n[b] += f[i].p[b] / q; if (i >= f.size() - 2 * q) v[b] += f[i].p[b] / (2 * q); }
    float d[5]; for (int b = 0; b < 5; b++) { double t = 0; for (int k = R[b][0]; k <= R[b][1]; k++) t += pow(10, LT[k] / 10); d[b] = 10 * log10(max(v[b] - n[b], v[b] * .01) + 1e-12) - 10 * log10(t); }
    float ref = max(min(d[1], d[2]), min(max(d[1], d[2]), d[3])); for (int b = 0; b < 5; b++) { float g = (ref - d[b]) * .75f, top = b == 0 ? 3 : b == 4 ? 4 : 6; if (v[b] < 10 * n[b]) top = 0; out[b] = (int)lroundf(max(-6.f, min(top, g))); }   // corrige tres cuartas partes y no sube donde solo hay ruido
    return true;
}
// ---------- Supresión de ruido ----------
const float KEEP[3] = {1, .1f, 0};                 // natural deja el fondo 20 dB más bajo; máximo lo quita entero
Denoise::~Denoise() { if (st) rnnoise_destroy((DenoiseState*)st); }
bool Denoise::open() { if (!st) st = rnnoise_create(nullptr); else rnnoise_init((DenoiseState*)st, nullptr); memset(in, 0, sizeof in); memset(out, 0, sizeof out); memset(dry, 0, sizeof dry); n = d = 0; return st; }   // reserva memoria solo la primera vez
float Denoise::run(float x, float keep) {
    if (!st) open();
    float y = out[n]; in[n] = x * 32768; if (++n == N) { n = 0; vad = rnnoise_process_frame((DenoiseState*)st, out, in); for (auto& v : out) v /= 32768; }
    float o = dry[d]; dry[d] = x; d = (d + 1) % LAG; return y * (1 - keep) + o * keep;
}
vector<float> polish(const vector<float>& raw, int k, const int g[5], int noise) {
    Dsp d(PROF[k]); d.tune(g); vector<float> o(raw.size()); if (!noise) { for (size_t i = 0; i < raw.size(); i++) o[i] = d.run(raw[i]); return o; }
    Denoise q; for (size_t i = 0; i < raw.size() + Denoise::LAG; i++) { float y = d.run(q.run(i < raw.size() ? raw[i] : 0, KEEP[noise])); if (i >= Denoise::LAG) o[i - Denoise::LAG] = y; } return o;
}

// ---------- Corte grave, puerta, compresor y limitador ----------
static const float FS = 48000;
static float K(float ms) { return 1 - expf(-1000.f / (ms * FS)); }
static float lin(float db) { return powf(10, db / 20); }
Dsp::Dsp(const Profile& q) : p(q) {
    double w = 2 * 3.14159265358979 * p.hp / FS, al = sin(w) / (2 * 0.7071), c = cos(w), a0 = 1 + al;
    b0 = (1 + c) / 2 / a0; b1 = -(1 + c) / a0; b2 = b0; a1 = -2 * c / a0; a2 = (1 - al) / a0;
    cAtk = K(p.atk); cRel = K(p.rel); gAtk = K(3); gRel = K(150); dRel = K(40); lRel = K(60); make = lin(p.makeup); ceil_ = lin(p.limit);
}
float Dsp::run(float x) {
    float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = x; y2 = y1; y1 = y;
    float a = fabsf(y); det = a > det ? a : det + dRel * (a - det); float db = dB(det);
    if (p.gate < 0) {
        if (db > p.gate) { open = true; hold = 9600; } else if (db < p.gate - 6 && --hold < 0) open = false;
        g += (open ? gAtk : gRel) * ((open ? 1 : .03f) - g);
    }
    y *= g; for (auto& b : eq) y = b.run(y); a = fabsf(y); lvl = a > lvl ? a : lvl + dRel * (a - lvl); db = dB(lvl);   // el compresor oye la voz ya ecualizada
    float want = db > p.thr ? (db - p.thr) * (1 - 1 / p.ratio) : 0; red += (want > red ? cAtk : cRel) * (want - red);
    y *= make * (red > .01f ? lin(-red) : 1); a = fabsf(y); float k = a > ceil_ ? ceil_ / a : 1; lim = k < lim ? k : lim + lRel * (k - lim);
    return y * lim;
}

