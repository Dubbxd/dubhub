"""Crea voz.f32, la senal de prueba: silabas sinteticas con pausas y un poco de ruido.
No es la voz de nadie. 48 kHz, mono, flotante de 32 bits. Uso: python voz.py"""
import os
import numpy as np

SR, N = 48000, 576000
rng = np.random.default_rng(7)
VOCALES = {"a": (760, 1250, 2550), "e": (480, 1900, 2550), "i": (300, 2300, 3000), "o": (500, 900, 2450), "u": (320, 780, 2300)}


def silaba(vocal, dur, tono):
    n = int(dur * SR)
    t = np.arange(n) / SR
    f0 = tono * (1 + .06 * np.sin(2 * np.pi * 2.1 * t) - .10 * t / dur)
    fase = 2 * np.pi * np.cumsum(f0) / SR
    y = np.zeros(n)
    for k in range(1, 60):
        f = k * tono
        if f > 9000:
            break
        g = sum(a / (1 + ((f - c) / b) ** 2) for c, b, a in zip(VOCALES[vocal], (90, 120, 170), (1, .55, .3)))
        y += (g + .01) / k ** .5 * np.sin(k * fase)
    env = np.minimum(1, np.minimum(t / .03, (dur - t) / .06)).clip(0)
    c = int(.045 * SR)
    y[:c] += rng.normal(0, .35, c) * np.hanning(c)
    return y * env


x = np.zeros(N)
p = int(.35 * SR)
while p < N - SR:
    for _ in range(rng.integers(3, 7)):
        s = silaba("aeiou"[rng.integers(5)], rng.uniform(.14, .28), rng.uniform(105, 140))
        if p + len(s) >= N:
            break
        x[p:p + len(s)] += s
        p += len(s) + int(rng.uniform(.01, .05) * SR)
    p += int(rng.uniform(.25, .55) * SR)
x *= .28 / np.abs(x).max()
x += rng.normal(0, .0012, N)
x.astype("<f4").tofile(os.path.join(os.path.dirname(os.path.abspath(__file__)), "voz.f32"))
