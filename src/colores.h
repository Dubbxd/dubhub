// SPDX-License-Identifier: GPL-3.0-only
// Colores de la ventana: de uno, dos o tres tonos salen todos los demás, y el contraste se corrige solo. La barra de arriba no cambia: siempre negra.
#pragma once
#include <windows.h>
#include <cmath>
struct Pal { COLORREF bg, ink, mut, line, soft, card, hot, hotInk, act, actInk, warn, ring; };   // hot: principal. act: lo que está encendido. warn: avisos, siempre rojos. ring: el principal sobre un aparato negro
static const Pal LIGHT = {0xFFFFFF, 0x222222, 0x666666, 0xE2E2E2, 0xF2F2F2, 0xFFFFFF, 0xE0214F, 0xFFFFFF, 0x222222, 0xFFFFFF, 0xE0214F, 0xE0214F}, DARK = {0x161616, 0xF2F2F2, 0xABABAB, 0x3A3A3A, 0x2A2A2A, 0x1F1F1F, 0xE8315D, 0xFFFFFF, 0xF2F2F2, 0x161616, 0xE8315D, 0xE8315D};   // en RGB
struct Tema { bool on = false, tres = false; int h[3] = {345, 345, 345}, s[3] = {100, 0, 100}; };   // tonos: principal, fondo y controles. s 0: sin color
namespace tono {
struct C { float r, g, b; };
inline C of(COLORREF c) { return {(float)(c >> 16 & 255), (float)(c >> 8 & 255), (float)(c & 255)}; }
inline COLORREF to(C c) { auto q = [](float v) { return (COLORREF)(v < 0 ? 0 : v > 255 ? 255 : lroundf(v)); }; return q(c.r) << 16 | q(c.g) << 8 | q(c.b); }
inline COLORREF mix(COLORREF a, COLORREF b, float k) { C x = of(a), y = of(b); return to({x.r + (y.r - x.r) * k, x.g + (y.g - x.g) * k, x.b + (y.b - x.b) * k}); }
inline COLORREF hsl(float h, float s, float l) { auto f = [&](float n) { float k = fmodf(n + h / 30, 12), m = fminf(k - 3, 9 - k); return 255 * (l - s * fminf(l, 1 - l) * fmaxf(-1, fminf(m, 1))); }; return to({f(0), f(8), f(4)}); }
inline float lum(COLORREF c) { auto f = [](float v) { v /= 255; return v <= .03928f ? v / 12.92f : powf((v + .055f) / 1.055f, 2.4f); }; C q = of(c); return .2126f * f(q.r) + .7152f * f(q.g) + .0722f * f(q.b); }
inline float contrast(COLORREF a, COLORREF b) { float x = lum(a), y = lum(b); return x > y ? (x + .05f) / (y + .05f) : (y + .05f) / (x + .05f); }
inline COLORREF until(COLORREF c, COLORREF b1, COLORREF b2, COLORREF b3, float min, COLORREF goal) { for (int i = 0; i <= 50; i++) { COLORREF q = mix(c, goal, i / 50.f); if (contrast(q, b1) >= min && contrast(q, b2) >= min && contrast(q, b3) >= min) return q; } return goal; }
inline COLORREF inkOn(COLORREF c) { return contrast(0xFFFFFF, c) >= contrast(0x141414, c) ? 0xFFFFFF : 0x141414; }
}
static Pal paletteOf(const Tema& t, bool dark) {
    using namespace tono; if (!t.on) return dark ? DARK : LIGHT; Pal p; COLORREF goal = dark ? 0xFFFFFF : 0x000000, tint = t.s[1] ? hsl(t.h[1], .5f, .5f) : 0x808080;
    p.bg = !t.s[1] ? (dark ? 0x161616 : 0xFFFFFF) : dark ? hsl(t.h[1], .16f, .092f) : hsl(t.h[1], .66f, .957f);
    p.ink = dark ? 0xF2F2F2 : mix(0x202020, tint, .06f); p.soft = mix(p.bg, dark ? 0xFFFFFF : tint, dark ? .085f : .10f); p.line = mix(p.bg, dark ? 0xFFFFFF : tint, dark ? .16f : .22f); p.card = mix(p.bg, 0xFFFFFF, dark ? .04f : .6f);
    p.mut = until(mix(p.bg, p.ink, .66f), p.bg, p.soft, p.card, 4.6f, goal);
    auto main = [&](int i) { return t.s[i] ? until(dark ? hsl(t.h[i], .74f, .68f) : hsl(t.h[i], .68f, .46f), p.bg, p.soft, p.card, 4.5f, goal) : p.ink; };
    p.hot = main(0); p.act = t.tres ? main(2) : p.ink; p.hotInk = inkOn(p.hot); p.actInk = t.tres ? inkOn(p.act) : p.bg;
    p.warn = until(dark ? 0xE8315D : 0xE0214F, p.bg, p.soft, p.card, 4.5f, goal); p.ring = t.s[0] ? hsl(t.h[0], .8f, .66f) : 0xF2F2F2; return p;
}
