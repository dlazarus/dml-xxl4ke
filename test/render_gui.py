#!/usr/bin/env python3
"""Render offscreen de la GUI (F6.2).

Uso:  python3 test/render_gui.py [salida.png] [--meters comp,gate,ovl,pkdB]
  --meters: valores de medidores para ver LEDs encendidos
            comp/gate = dB de reduccion (0..-60 aprox, se pasa directo a m[])
            ovl = 1 enciende OVL ; pkdB = peak de salida en dBFS (p.ej. -18)

LLama apolo_xxl4ke_render_png(path, params NULL=defaults, meters[4]) del .clap.
"""
import ctypes, sys

def main():
    args = sys.argv[1:]
    out = "gui_default.png"
    meters = [0.0, 0.0, 0.0, -140.0]
    i = 0
    while i < len(args):
        if args[i] == "--meters":
            parts = [float(p) for p in args[i + 1].split(",")]
            meters = (parts + [0.0, 0.0, 0.0, -140.0])[:4]
            i += 2
        else:
            out = args[i]
            i += 1
    lib = ctypes.CDLL("./build/xxl4ke.clap")
    fn = lib.apolo_xxl4ke_render_png
    fn.argtypes = [ctypes.c_char_p, ctypes.c_void_p,
                   ctypes.POINTER(ctypes.c_double)]
    fn.restype = ctypes.c_int
    mm = (ctypes.c_double * 4)(*meters)
    rc = fn(out.encode(), None, mm)
    print(("OK " if rc == 0 else "FALLO ") + out)
    return rc

if __name__ == "__main__":
    sys.exit(main())
