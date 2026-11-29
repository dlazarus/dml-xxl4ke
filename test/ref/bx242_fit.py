#!/usr/bin/env python3
# ---------------------------------------------------------------------------
# bx242_fit.py — trazado y ajuste de las curvas del modulo EQ '242 (SSL 4000 E)
# ---------------------------------------------------------------------------
# Sesiones 5 (2026-11-28). Sirve para decidir las LEYES de la EQ con evidencia,
# no "a ojo".  Fuente de las curvas (capturas publicas medidas con Bertom EQ
# Curve Analyzer sobre brainworx bx_console SSL 4000 E, modulo 82E242):
#   https://midi-audio-expert.com/bx-console-ssl-4000-e-eq-curve-analysis
# No son la mesa: son la emulacion de referencia mas accesible que existe
# publicada con curvas.  Se usan como PROXY, y el techo de ganancia SEGUIMOS
# poniendolo por el memorando SSL 82E242 Rev.4 (fuente primaria, docs/sch/).
#
# Metodo:
#  1) descarga el PNG de cada curva (los originales no van en el repo)
#  2) calibra los ejes detectando las lineas de rejilla (13 horizontales =
#     +24..-20 dB cada 4 dB; verticales = rejilla log, se ajusta px/decada)
#  3) traza el pixel mas oscuro de cada columna -> curva (Hz, dB)
#  4) ajusta modelos: biquad RBJ peak (f0, gain, Q) y estante de 1er orden
#  5) compara las leyes de Q del proyecto
#
# Uso:
#   python3 bx242_fit.py trace 1khz_boost_15db.png ...    # trazado + anchos
#   python3 bx242_fit.py fit                             # ajuste RBJ a las 9 curvas
#   python3 bx242_fit.py law                             # ley Q=q vs Q=q/A
#   python3 bx242_fit.py shelf                             # ajuste de estantes
# Requisitos: Pillow y numpy.  Descarga las imagenes a ./img/ la primera vez.
# ---------------------------------------------------------------------------
import math, os, sys, subprocess
import numpy as np
from PIL import Image

SR = 44100.0
BASE = "https://i0.wp.com/midi-audio-expert.com/wp-content/uploads/2023/07/"
HERE = os.path.dirname(os.path.abspath(__file__))
IMG = os.path.join(HERE, "img")

CURVES = {   # nombre -> (archivo PNG publicado, f0 del dial, ganancia dial, Q serigrafiada)
    "1khz_boost_6db":       ("brainworx_bx_console_ssl_4000_e_eq_242_curves_1khz_boost_6db.png", 1000., +6., 0.5),
    "1khz_boost_15db":      ("brainworx_bx_console_ssl_4000_e_eq_242_curves_1khz_boost_15db.png", 1000., +15., 0.5),
    "1khz_cut_15dbsharp":   ("brainworx_bx_console_ssl_4000_e_eq_242_curves_1khz_cut_15dbsharp.png", 1000., -15., 3.0),
    "250hz_cut_15db":       ("brainworx_bx_console_ssl_4000_e_eq_242_curves_250hz_cut_15db.png", 250., -15., 1.1),
    "8khz_boost_15dbbell":  ("brainworx_bx_console_ssl_4000_e_eq_242_curves_8khz_boost_15dbbell.png", 8000., +15., 1.0),
    "100hz_boost_15dbbell": ("brainworx_bx_console_ssl_4000_e_eq_242_curves_100hz_boost_15dbbell.png", 100., +15., 1.7),
    "100hz_boost_15db":     ("brainworx_bx_console_ssl_4000_e_eq_242_curves_100hz_boost_15db.png", 100., +15., None),
    "100hz_cut_15db":       ("brainworx_bx_console_ssl_4000_e_eq_242_curves_100hz_cut_15db.png", 100., -15., None),
    "10khz_boost_15dbshelve": ("brainworx_bx_console_ssl_4000_e_eq_242_curves_10khz_boost_15dbshelve.png", 10000., +15., None),
}

def fetch(name):
    os.makedirs(IMG, exist_ok=True)
    path = os.path.join(IMG, name + ".png")
    if not os.path.exists(path) or os.path.getsize(path) < 1000:
        url = BASE + CURVES[name][0]
        subprocess.run(["curl", "-sL", "--max-time", "25", url, "-o", path], check=True)
    return path

def groups(vals, gap=3):
    out = []
    for v in vals:
        if out and v - out[-1][-1] <= gap: out[-1].append(v)
        else: out.append([v])
    return [float(np.mean(g)) for g in out]

def calib(g):
    H, W = g.shape
    rows = groups([y for y in range(H) if np.median(g[y, 200:min(W - 5, 700)]) < 235])
    rows = [y for y in rows if 5 < y < H - 5]
    if len(rows) < 10: raise SystemExit("no se detectaron las rejillas horizontales")
    s = np.polyfit(range(len(rows)), rows, 1)          # px por rejilla (4 dB), y de +24 dB
    cols = groups([x for x in range(W) if np.median(g[40:min(H - 25, 300), x]) < 235])
    cands = [c for c in cols if c > 5]; x0 = cands[0]
    best = None
    for D in np.arange(150, 320, 0.1):                # px por decada
        err = 0.0
        for c in cands:
            t = (c - x0) / D; mant = t - math.floor(t)
            d = min(abs(math.log10(k) - mant) for k in range(1, 100))
            err += min(d, 1 - d)
        if best is None or err < best[0]: best = (err, D)
    D = best[1]; y24 = s[1]; pxDb = 4.0 / s[0]
    return (lambda y: 24.0 + (y24 - y) * pxDb), (lambda x: 10.0 * 10 ** ((x - x0) / D)), D, best[0]

def trace(name):
    g = np.asarray(Image.open(fetch(name)).convert("RGB")).astype(float).mean(axis=2)
    dbf, ff, D, err = calib(g)
    H, W = g.shape; xs, ys = [], []
    for x in range(60, W - 2):
        col = g[5:H - 25, x]; i = int(np.argmin(col))
        if col[i] < 150: xs.append(x); ys.append(5 + i)
    f = np.array([ff(x) for x in xs]); db = np.array([dbf(y) for y in ys])
    ok = (f > 12) & (f < 20000)
    return f[ok], db[ok], D, err

def width(f, db, ref=3.0):
    """ancho en octavas a `ref` dB por debajo del pico (o por encima del valle)"""
    i = int(np.argmax(np.abs(db))); pk = db[i]; boost = pk > 0
    lvl = pk - ref if boost else pk + ref
    lo = hi = None
    for k in range(i, -1, -1):
        if (db[k] < lvl) if boost else (db[k] > lvl): lo = f[k]; break
    for k in range(i + 1, len(f)):
        if (db[k] < lvl) if boost else (db[k] > lvl): hi = f[k]; break
    return math.log2(hi / lo) if lo and hi else float("nan")

def rbj_mag(f, f0, gainDb, Q):
    A = 10 ** (gainDb / 40.0); w = 2 * math.pi * f0 / SR
    al = math.sin(w) / (2 * Q); d = 1 + al / A
    b0 = (1 + al * A) / d; b1 = -2 * math.cos(w) / d; b2 = (1 - al * A) / d
    a1 = b1; a2 = (1 - al / A) / d
    wv = 2 * np.pi * np.asarray(f) / SR
    Nr = b0 + b1 * np.cos(wv) + b2 * np.cos(2 * wv); Ni = -(b1 * np.sin(wv) + b2 * np.sin(2 * wv))
    Dr = 1 + a1 * np.cos(wv) + a2 * np.cos(2 * wv); Di = -(a1 * np.sin(wv) + a2 * np.sin(2 * wv))
    return 10 * np.log10((Nr ** 2 + Ni ** 2) / (Dr ** 2 + Di ** 2))

def fit_bell(name, f0):
    f, db, D, err = trace(name)
    i = int(np.argmax(np.abs(db))); g0 = db[i]; best = None
    for ff in np.geomspace(f[i] * 0.55, f[i] * 1.8, 48):
        for g in np.arange(abs(g0) - 3, abs(g0) + 3.01, 0.5) * (1 if g0 > 0 else -1):
            for Q in np.geomspace(0.06, 6.0, 46):
                e = np.mean((rbj_mag(f, ff, g, Q) - db) ** 2)
                if best is None or e < best[0]: best = (e, ff, g, Q)
    e, ff, g, Q = best
    for _ in range(3):
        for ffb in np.linspace(ff * 0.9, ff * 1.1, 11):
            for gb in np.linspace(g - 1.0, g + 1.0, 11):
                for Qb in np.linspace(Q * 0.85, Q * 1.15, 11):
                    ee = np.mean((rbj_mag(f, ffb, gb, Qb) - db) ** 2)
                    if ee < e: e, ff, g, Q = ee, ffb, gb, Qb
    return e ** 0.5, ff, g, Q

def shelf1p(fc, g, low):
    """estante de 1er orden del proyecto (meseta anclada al dial), devolvemos coef-pares
    en forma de respuesta analoga para comparar: |H|^2 con esquinas fc y B*fc (LF)."""
    A = 10 ** (g / 20.0); B = A if A >= 1 else 1 / A
    def H(f):
        f = np.asarray(f, float)
        if low:
            fp, fz = (fc, B * fc) if A >= 1 else (B * fc, fc)
            return 10 * np.log10((f * f + fz * fz) / (f * f + fp * fp))
        else:
            fz, fp = (fc / B, fc) if A >= 1 else (fc, fc / B)
            return 10 * np.log10((f * f + fz * fz) / (f * f + fp * fp))
    return H

def main():
    mode = sys.argv[1] if len(sys.argv) > 1 else "fit"
    if mode == "trace":
        for n in sys.argv[2:]:
            f, db, D, err = trace(n)
            i = int(np.argmax(np.abs(db)))
            print(f"{n:26s} pico {db[i]:+6.2f} dB @ {f[i]:6.0f} Hz | ancho -3dB {width(f, db):5.2f} oct "
                  f"-6dB {width(f, db, 6.):5.2f} oct (D={D:.1f}px/dec err={err:.4f})")
    elif mode == "fit":
        print("== ajuste de un biquad RBJ peak a cada curva trazada ==")
        for n, (fn, f0, g0, qs) in CURVES.items():
            if qs is None: continue
            e, ff, g, Q = fit_bell(n, f0)
            A = 10 ** (abs(g) / 40.0)
            print(f"  {n:22s} rms={e:5.2f} dB | f0={ff:6.0f} gain={g:+6.2f} Q_fit={Q:5.2f} "
                  f"| Q_fit*A={Q*A:5.2f} (=Q serigrafiada si la ley es Q_rbj=Q/A){'' if qs is None else f'  Q dial={qs}'}")
    elif mode == "law":
        print("== ley de Q: Q_rbj = Q_silk (proyecto hasta ses.4) vs Q_rbj = Q_silk/A ==")
        tot = [0.0, 0.0]
        for n, (fn, f0, g0, qs) in CURVES.items():
            if qs is None: continue
            f, db, D, err = trace(n)
            A = 10 ** (abs(g0) / 40.0)
            eA = np.sqrt(np.mean((rbj_mag(f, f0, g0, qs) - db) ** 2))
            eB = np.sqrt(np.mean((rbj_mag(f, f0, g0, qs / A) - db) ** 2))
            tot[0] += eA; tot[1] += eB
            print(f"  {n:22s} Q=q: rms {eA:5.2f} dB | Q=q/A: rms {eB:5.2f} dB")
        print(f"  TOTAL rms: Q=q {tot[0]:.2f} | Q=q/A {tot[1]:.2f}")
    elif mode == "shelf":
        print("== estantes: modelo de 1er orden (esquinas fc y B*fc) vs curva trazada ==")
        for n, low in (("100hz_boost_15db", True), ("100hz_cut_15db", True), ("10khz_boost_15dbshelve", False)):
            f, db, D, err = trace(n)
            f0 = CURVES[n][1]
            best = None
            for g in np.arange(12., 22.01, 0.25):
                sgn = 1 if abs(db.max()) > abs(db.min()) else -1
                e = np.mean((shelf1p(f0, g * sgn, low)(f) - db) ** 2)
                if best is None or e < best[0]: best = (e, g * sgn)
            e15 = np.mean((shelf1p(f0, CURVES[n][2], low)(f) - db) ** 2)
            print(f"  {n:22s} mejor gain={best[1]:+6.2f} rms={best[0] ** 0.5:5.2f} dB | "
                  f"con ganancia del dial ({CURVES[n][2]:+.0f}) rms={e15 ** 0.5:5.2f} dB")
    else:
        print(__doc__)

if __name__ == "__main__":
    main()
