#!/usr/bin/env python3
"""Genera el material de prueba del Apolo XXL 4k E en Media/ (48 kHz, estéreo, f32).

Uso:  python3 test/make_media.py [ruta-flac-musica ...]

Sin argumentos se usan los excerpts de ~/Torrent (Michael Jackson - Thriller)
si existen; el usuario puede pasar sus propias pistas. Todo el material es
determinista (semilla fija) para poder repetir medidas en REAPER.
"""
import os
import subprocess
import sys

import numpy as np

SR = 48000
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Media")

rng = np.random.default_rng(42)


def write_wav(path, x, sr=SR):
    """Escribe stereo float32 WAV (PCM 32-bit float) sin dependencias extra."""
    x = np.asarray(x, dtype=np.float64)
    if x.ndim == 1:
        x = np.column_stack([x, x])
    n = x.shape[0]
    data = np.clip(x, -1.0, 1.0).astype("<f4").tobytes()
    with open(path, "wb") as f:
        f.write(b"RIFF")
        f.write((36 + len(data)).to_bytes(4, "little"))
        f.write(b"WAVEfmt ")
        f.write((16).to_bytes(4, "little"))
        f.write((3).to_bytes(2, "little"))          # IEEE float
        f.write((2).to_bytes(2, "little"))          # canales
        f.write((sr).to_bytes(4, "little"))
        f.write((sr * 8).to_bytes(4, "little"))
        f.write((8).to_bytes(2, "little"))
        f.write((32).to_bytes(2, "little"))
        f.write(b"data")
        f.write((len(data)).to_bytes(4, "little"))
        f.write(data)
    print(f"  {os.path.basename(path):18s} {n/sr:6.2f} s  peak {np.abs(x).max():.3f}")


def pink(n, rng):
    """Ruido rosa por filtro de Paul Kellet (3 dB/oct aprox)."""
    w = rng.standard_normal(n + 8)
    b0 = b1 = b2 = b3 = b4 = b5 = b6 = 0.0
    out = np.empty(n)
    for i in range(n):
        x = w[i + 8]
        b0 = 0.99886 * b0 + x * 0.0555179
        b1 = 0.99332 * b1 + x * 0.0750759
        b2 = 0.96900 * b2 + x * 0.1538520
        b3 = 0.86650 * b3 + x * 0.3104856
        b4 = 0.55000 * b4 + x * 0.5329522
        b5 = -0.7616 * b5 - x * 0.0168980
        out[i] = b0 + b1 + b2 + b3 + b4 + b5 + b6 + x * 0.5362
        b6 = x * 0.115926
    return out / np.abs(out).max()


def log_sweep(n, f0, f1):
    t = np.arange(n) / SR
    L = n / SR
    r = f1 / f0
    w0 = 2 * np.pi * f0
    x = np.sin(w0 * L / np.log(r) * (np.exp(t * np.log(r) / L) - 1))
    # ataque/caída cortos para no excitar el analizador en los extremos
    env = np.minimum(1.0, np.minimum(t / 0.02, (L - t) / 0.05))
    return x * env


def t_axis(dur):
    return np.arange(int(dur * SR)) / SR


def kick_train(dur=8.0, period=0.5, f=58.0, dec=0.20, click=0.006):
    t = t_axis(dur)
    x = np.zeros_like(t)
    for k, t0 in enumerate(np.arange(0, dur, period)):
        idx = int(t0 * SR)
        n = int(0.6 * SR)
        if idx + n > len(t):
            break
        tl = np.arange(n) / SR
        # pitch drop breve (carácter de bombo) + caída exponencial
        body = np.sin(2 * np.pi * (f + 40 * np.exp(-tl / 0.02)) * tl) * np.exp(-tl / dec)
        cli = (rng.standard_normal(n) * np.exp(-tl / click)) * 0.35
        x[idx:idx + n] += body * 0.9 + cli
    return x / np.abs(x).max()


def room_tail(dur=6.0, t_hit=0.15, t60=1.6):
    """Burst de ruido + cola exponencial (simula reverb de sala para gate)."""
    t = t_axis(dur)
    n = len(t)
    tail = rng.standard_normal(n) * np.exp(-(t - t_hit) / (t60 / 6.9))
    tail[t < t_hit] *= 0.001
    hit = np.zeros(n)
    i = int(t_hit * SR)
    m = int(0.004 * SR)
    hit[i:i + m] = rng.standard_normal(m)
    x = hit * 0.9 + tail * 0.5
    return x / np.abs(x).max()


def bass_line(dur=8.0):
    """Línea de bajo con fundamentales graves (55/73/82/98 Hz) + armónicos."""
    notes = [55.0, 55.0, 73.4, 82.4, 55.0, 98.0, 73.4, 82.4]
    t = t_axis(dur)
    x = np.zeros_like(t)
    per = dur / len(notes)
    for k, f in enumerate(notes):
        t0 = k * per
        m = np.clip(t - t0, 0, None)
        gate = np.exp(-np.clip(m - per * 0.8, 0, None) / 0.05) * (m < per)
        att = np.minimum(1.0, m / 0.008)
        env = gate * att * np.exp(-np.clip(m, 0, None) / (per * 1.2))
        s = (np.sin(2 * np.pi * f * m) + 0.45 * np.sin(2 * np.pi * 2 * f * m)
             + 0.22 * np.sin(2 * np.pi * 3 * f * m) + 0.10 * np.sin(2 * np.pi * 5 * f * m))
        x += s * env
    return x / np.abs(x).max()


def music_excerpts(flacs):
    """Convierte excerpts de pistas reales a 48 kHz (ffmpeg/soxr)."""
    for src, tstart, name in flacs:
        if not os.path.exists(src):
            print(f"  (omitido, no existe: {src})")
            continue
        dst = os.path.join(OUT, name)
        cmd = ["ffmpeg", "-hide_banner", "-v", "error", "-y", "-ss", str(tstart),
               "-t", "30", "-i", src, "-af", "aresample=48000:resampler=soxr",
               "-ac", "2", "-c:a", "pcm_f32le", dst]
        subprocess.run(cmd, check=True)
        print(f"  {name:18s} 30.00 s  peak n/d  <- {os.path.basename(src)} @{tstart}s")


def main():
    os.makedirs(OUT, exist_ok=True)
    print("== Media/ (48 kHz, estéreo, float32) ==")

    n = int(10 * SR)
    write_wav(f"{OUT}/noise-white.wav", rng.standard_normal(n) * 0.12)
    write_wav(f"{OUT}/noise-pink.wav", pink(n, rng) * 0.12)
    write_wav(f"{OUT}/sweep.wav", log_sweep(int(12 * SR), 20.0, 20000.0) * 0.30)
    write_wav(f"{OUT}/kicks.wav", kick_train())
    write_wav(f"{OUT}/room-tail.wav", room_tail())
    write_wav(f"{OUT}/bass-line.wav", bass_line())

    # sine220 del proyecto hermano (48 kHz estéreo)
    src = os.path.expanduser("~/Apolo/dev-plugins/ssl-bus-comp/Media/sine220.wav")
    if os.path.exists(src):
        subprocess.run(["ffmpeg", "-hide_banner", "-v", "error", "-y", "-i", src,
                        "-af", "aresample=48000:resampler=soxr", "-c:a", "pcm_f32le",
                        f"{OUT}/sine220.wav"], check=True)
        print("  sine220.wav")

    music = [
        (os.path.expanduser("~/Torrent/Michael Jackson - Thriller - PBTHAL/"
                            "06 - Billie Jean.flac"), 0, "mix-billie.wav"),
        (os.path.expanduser("~/Torrent/Michael Jackson - Thriller - PBTHAL/"
                            "01 - Wanna Be Startin' Somethin'.flac"), 0, "mix-wbss.wav"),
    ]
    for extra in sys.argv[1:]:
        music.append((extra, 0, f"mix-extra{len(music)}.wav"))
    music_excerpts(music)
    print("OK")


if __name__ == "__main__":
    main()
