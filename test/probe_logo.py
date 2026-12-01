#!/usr/bin/env python3
"""Regresion de la LUZ DEL LOGO (indicador del oversampling, 3-dic).

El logo «DML» se enciende en rojo luminoso mientras la etapa de DRIVE trabaja a x4
(ESPEC §9) y vuelve a blanco con el pote en OFF.  Este probe PINTA los estados y
MIDE el rojo en la caja del logo — no hay forma de comprobarlo con los probes de audio.

    python3 test/probe_logo.py        # -> RESULTADO: TODO OK / HAY FALLOS

Casos (todos render offscreen via test/render_gui.py, un proceso por caso porque
XXL_DRIVE_OS se lee una vez al arrancar la libreria):

  1 drive 0 (arranque)        -> blanco, sin rojo
  2 drive 1e-4 (OFF, 7h)      -> blanco   (misma frontera que el DSP: driveOn = >1e-3)
  3 drive 1e-2 (encendido)    -> ROJO
  4 drive 0.6                 -> ROJO
  5 drive 1.0                 -> ROJO
  6 drive 1.0 + POWER off     -> blanco   (bypass puro: no hay OS que indicar)
  7 drive 1.0 + XXL_DRIVE_OS=1-> blanco   (etapa directa: el logo no miente)
  8 el rojo NO se pasa de la raya del pie del panel 3 (y > 90 px igual que apagado)
"""
import os
import subprocess
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)

# Caja del logo en pixeles del PNG (UI 1.5x): panel 3 = x 408..612; el «DML» va
# centrado en (510, 39) y la regla del pie esta a y = 60 * 1.5 = 90.
BOX = (420, 6, 600, 84)          # x0, y0, x1, y1
BELOW = (420, 92, 600, 116)      # por debajo de la regla: no debe cambiar nada

fail = False


def check(cond, msg):
    global fail
    print(("  OK   " if cond else "  FALLO ") + msg)
    if not cond:
        fail = True


def render(out, drive=None, extra=None, env=None):
    args = ["python3", os.path.join(HERE, "render_gui.py"), out]
    if drive is not None:
        args += ["--drive", str(drive)]
    if extra:
        args += ["--set", extra]
    e = dict(os.environ)
    if env:
        e.update(env)
    r = subprocess.run(args, cwd=ROOT, env=e, capture_output=True, text=True)
    if r.returncode != 0 or "OK" not in r.stdout:
        print(r.stdout + r.stderr)
        raise SystemExit("render fallo: " + out)
    return Image.open(out).convert("RGB")


def redness(im, box=BOX):
    """Rojo medio de la caja: R - media(G,B), 0 en texto/blanco y gris SSL."""
    px = im.crop(box)
    n = px.width * px.height
    s = 0.0
    for r, g, b in px.getdata():
        s += max(0.0, r - 0.5 * (g + b))
    return s / n


print("Luz del logo (oversampling en el camino):")
off = render("/tmp/logo_off.png", drive=0.0)
base = redness(off)
rA = redness(render("/tmp/logo_a.png", drive=0.0001), )
rB = redness(render("/tmp/logo_b.png", drive=0.01))
rC = redness(render("/tmp/logo_c.png", drive=0.6))
rD = redness(render("/tmp/logo_d.png", drive=1.0))
rP = redness(render("/tmp/logo_pwr.png", drive=1.0, extra="35=0"))
rE = redness(render("/tmp/logo_os1.png", drive=1.0, env={"XXL_DRIVE_OS": "1"}))

print(f"       rojo medio: off={base:5.2f}  1e-4={rA:5.2f}  1e-2={rB:6.2f}  "
      f"0.6={rC:6.2f}  1.0={rD:6.2f}  POWER off={rP:5.2f}  OS=1={rE:5.2f}")

check(base < 1.0 and rA < 1.0, "arranque y pote en OFF (7h) = logo BLANCO, sin rojo")
check(rB > 5.0 and rC > 5.0 and rD > 5.0, "drive encendido = logo ROJO (x4 en el camino)")
check(rP < 1.0, "POWER off (bypass puro) = logo apagado")
check(rE < 1.0, "XXL_DRIVE_OS=1 (etapa directa) = logo apagado, no miente")

# Sin cartel «OS x4» y sin halo fuera del panel: lo de debajo de la raya es igual
# que con el logo apagado.
same = []
for n in ["b", "c", "d"]:
    im = Image.open(f"/tmp/logo_{n}.png").convert("RGB")
    a = list(im.crop(BELOW).getdata())
    z = list(off.crop(BELOW).getdata())
    same.append(max(abs(p[i] - q[i]) for p, q in zip(a, z) for i in range(3)))
print(f"       max dif. bajo la raya (y>90): {same}")
check(max(same) <= 2, "el rojo no se pasa de la raya del pie y no hay cartel «OS x4»")

print("\nRESULTADO: " + ("HAY FALLOS\n" if fail else "TODO OK\n"))
sys.exit(1 if fail else 0)
