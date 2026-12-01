#!/usr/bin/env python3
"""Render offscreen de la GUI (F6.2).

Uso:  python3 test/render_gui.py [salida.png] [--meters comp,gate,ovl,pkdB]
                              [--drive 0.6] [--set id=val[,id=val...]]
  --meters: valores de medidores para ver LEDs encendidos
            comp/gate = dB de reduccion (0..-60 aprox, se pasa directo a m[])
            ovl = 1 enciende OVL ; pkdB = peak de salida en dBFS (p.ej. -18)
  --drive : valor del pote de DRIVE (param 1).  Con drive > 0 el logo "DML" sale
            ROJO LUMINOSO (oversampling x4 en el camino); en OFF sale blanco.
  --set   : cualquier param por id, p.ej. --set 1=0.8,35=0 (POWER off = sin luz).
            Los params que no se tocan quedan en su DEFAULT de fabrica (NaN = default).

LLama dml_xxl4ke_render_png(path, params, meters[4]) del .clap; params NULL = defaults.
"""
import ctypes, math, sys

P_NPARAMS = 39          # ParamID::P_NPARAMS (src/params.h)
P_DRIVE = 1

def main():
    args = sys.argv[1:]
    out = "gui_default.png"
    meters = [0.0, 0.0, 0.0, -140.0]
    over = {}                                   # param id -> valor pedido
    i = 0
    while i < len(args):
        if args[i] == "--meters":
            parts = [float(p) for p in args[i + 1].split(",")]
            meters = (parts + [0.0, 0.0, 0.0, -140.0])[:4]
            i += 2
        elif args[i] == "--drive":
            over[P_DRIVE] = float(args[i + 1])
            i += 2
        elif args[i] == "--set":
            for tok in args[i + 1].split(","):
                k, val = tok.split("=")
                over[int(k)] = float(val)
            i += 2
        else:
            out = args[i]
            i += 1
    lib = ctypes.CDLL("./build/dmlxxl4ke.clap")
    fn = lib.dml_xxl4ke_render_png
    fn.argtypes = [ctypes.c_char_p, ctypes.c_void_p,
                   ctypes.POINTER(ctypes.c_double)]
    fn.restype = ctypes.c_int
    mm = (ctypes.c_double * 4)(*meters)
    if over:
        # NaN = "deja el default de fabrica" (ver dml_xxl4ke_render_png)
        vp = (ctypes.c_double * P_NPARAMS)(*[math.nan for _ in range(P_NPARAMS)])
        for k, v in over.items():
            vp[k] = v
        rc = fn(out.encode(), vp, mm)
    else:
        rc = fn(out.encode(), None, mm)
    print(("OK " if rc == 0 else "FALLO ") + out)
    return rc

if __name__ == "__main__":
    sys.exit(main())
