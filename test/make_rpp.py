#!/usr/bin/env python3
"""Genera `test-xxl4ke.rpp` para el Apolo XXL 4k E (REAPER 7.84, CLAP).

Cada pista = un escenario de F5 (EQ, filtros, comp AUTO/FAST, gate/expander,
DRIVE, mezcla real, make-up). Los items van escalonados en el tiempo para que
un solo "play" desde 0 recorra los 10 demos uno detrás de otro, con marcadores.

Uso:  python3 test/make_rpp.py        # escribe test-xxl4ke.rpp
Los estados de plugin se escriben como state CLAP ("xxl4ke2 <37 valores>") en
base64 dentro del bloque <CLAP ...>, igual que en los proyectos hermanos.
"""
import base64
import io
import os
import re
import uuid

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# --- Lista de parametros LEIDA DE params.h (unica fuente de verdad) ----------
# Antes havia una lista NAMES/DEF escrita a mano y se desalinio con los ids
# (falta P_DYN_TO en la posicion 5): los estados del .rpp se grababan
# desplazados -> DYN TO en KEY, EQ "enganchada", botones "muertos". Ahora se
# parsea params.h, asi que es imposible que vuelva a descuadrar.
def _cargar_params(ruta):
    txt = io.open(ruta, encoding='utf-8').read()
    enum = txt[txt.index('enum ParamID'):txt.index('P_NPARAMS')]
    ids = re.findall(r'^\s*(P_[A-Z_]+)\s*=\s*(\d+)', enum, re.M)
    por_id = {int(v): n for n, v in ids}
    n = int(re.search(r'P_NPARAMS\s*=\s*(\d+)', txt).group(1))
    assert sorted(por_id) == list(range(n)), 'ids no contiguos en params.h'
    cuerpo = txt[txt.index('PARAM_DEFS['):]
    cuerpo = cuerpo[cuerpo.index('{'):cuerpo.index('};')]
    defs = re.findall(r'\{\s*"([^"]*)"\s*,([^}]*)\}', cuerpo)
    assert len(defs) == n, f'PARAM_DEFS tiene {len(defs)} filas, se esperaban {n}'
    nombres, df = [], []
    for (nm, resto) in defs:
        nums = []
        for x in resto.split(','):
            try:
                nums.append(float(x.strip()))
            except ValueError:
                pass
            if len(nums) == 3:      # min, max, def
                break
        assert len(nums) == 3, f'def ilegible: {nm}'
        nombres.append(nm)
        df.append(nums[2])          # min, max, DEF, stepped
    # nombres del enum -> orden de ids; PARAM_DEFS va en el mismo orden
    enum_n = [por_id[i] for i in range(n)]
    return enum_n, df, nombres

NAMES, DEF, DISPLAY = _cargar_params(os.path.join(ROOT, 'src', 'params.h'))
assert len(NAMES) == 37, f'se esperaban 37 parametros, hay {len(NAMES)}'

# Claves cortas usadas en las escenas -> id real (se verifica: clave rara = error)
CLAVE = {n: n for n in NAMES}
CLAVE.update({
    "TRIM": "P_TRIM", "DRIVE": "P_DRIVE", "HPF": "P_HPF", "LPF": "P_LPF",
    "DYN_IN": "P_DYN_IN", "RATIO": "P_RATIO", "CMP_THR": "P_CMP_THR",
    "CMP_REL": "P_CMP_REL", "CMP_FATK": "P_CMP_FATK", "EXP_RANGE": "P_EXP_RANGE",
    "EXP_THR": "P_EXP_THR", "EXP_REL": "P_EXP_REL", "EXP_MODE": "P_EXP_MODE",
    "EXP_FATK": "P_EXP_FATK", "DYN_TO": "P_DYN_TO", "EQ_IN": "P_EQ_IN",
    "EQ_SC": "P_EQ_SC", "EQ_PRE": "P_EQ_PRE", "FLT_IN": "P_FLT_IN",
    "FLT_SC": "P_FLT_SC", "HF_GAIN": "P_HF_GAIN", "HF_FREQ": "P_HF_FREQ",
    "HF_BELL": "P_HF_BELL", "HMF_GAIN": "P_HMF_GAIN", "HMF_FREQ": "P_HMF_FREQ",
    "HMF_Q": "P_HMF_Q", "LMF_GAIN": "P_LMF_GAIN", "LMF_FREQ": "P_LMF_FREQ",
    "LMF_Q": "P_LMF_Q", "LF_GAIN": "P_LF_GAIN", "LF_FREQ": "P_LF_FREQ",
    "LF_BELL": "P_LF_BELL", "OUT_FADER": "P_OUT_FADER", "POLARITY": "P_POLARITY",
    "LINK": "P_LINK", "POWER": "P_POWER", "OS": "P_OS",
})
# LINK tiene dos filas homonimas en PARAM_DEFS; la del enlace estereo es P_LINK
def idx(clave):
    if clave not in CLAVE:
        raise KeyError(f'parametro desconocido en escena: {clave}')
    return NAMES.index(CLAVE[clave])


def state(**kw):
    v = list(DEF)
    for k, val in kw.items():
        v[idx(k)] = val
    txt = "xxl4ke2 " + " ".join(f"{x:.9g}" for x in v) + "\n"
    return base64.b64encode(txt.encode()).decode()


def guid():
    return "{" + str(uuid.uuid4()).upper() + "}"


# Volumen de item por escena (lineal): el material sintético va a tope y la
# mezcla real viene de máster comercial; sin esto el máster de REAPER clippea y
# la distorsión de recorte se confunde con el carácter del plugin.
# (nombre pista, marker, wav, posición item, duración item, kwargs del estado)
SCENES = [
    ("1 EQ pink · sedección", "1 EQ: pink noise + EQ típico (shelf LF/HF + bells medios)",
     "noise-pink.wav", 0.0, 10.0,
     dict(EQ_IN=1, HF_GAIN=6, HF_FREQ=8000, HF_BELL=0, HMF_GAIN=-3, HMF_FREQ=2500,
          HMF_Q=1.0, LMF_GAIN=4, LMF_FREQ=700, LMF_Q=1.4, LF_GAIN=6, LF_FREQ=120)),
    ("2 EQ sweep · bells extremas", "2 EQ: barrido 20-20k con HF bell +12 y LF shelf -12",
     "sweep.wav", 12.0, 12.0,
     dict(EQ_IN=1, HF_GAIN=12, HF_FREQ=4000, HF_BELL=1, LF_GAIN=-12, LF_FREQ=200)),
    ("3 Filtros · blanco (TO IN)", "3 Filtros: HPF y LPF medios sobre ruido blanco (HPF 18 dB/oct, LPF 12 dB/oct)",
     "noise-white.wav", 26.0, 10.0,
     dict(FLT_IN=1, HPF=0.5, LPF=0.5)),
    ("4 CMP AUTO · kicks", "4 Comp AUTO: kicks, ratio 4, thr -10, rel 500 ms (expander fuera: RANGE 0)",
     "kicks.wav", 38.0, 8.0,
     dict(DYN_IN=1, RATIO=4, CMP_THR=-10, CMP_REL=0.5, CMP_FATK=0)),
    ("5 CMP FAST · kicks", "5 Comp FAST: mismo ajuste, ataque rápido (A/B con pista 4)",
     "kicks.wav", 48.0, 8.0,
     dict(DYN_IN=1, RATIO=4, CMP_THR=-10, CMP_REL=0.5, CMP_FATK=1)),
    ("6 GATE · sala", "6 Gate: thr -25, range 40. Comp neutralizado con THR +10 (DYN_IN mete los dos)",
     "room-tail.wav", 58.0, 6.0,
     dict(DYN_IN=1, CMP_THR=10.0, EXP_MODE=0, EXP_THR=-25, EXP_RANGE=40,
          EXP_REL=0.2, EXP_FATK=1)),
    ("7 EXPANDER · sala", "7 Expander 2:1 range 20: la misma cola, más suave (comp neutralizado)",
     "room-tail.wav", 66.0, 6.0,
     dict(DYN_IN=1, CMP_THR=10.0, EXP_MODE=1, EXP_THR=-30, EXP_RANGE=20,
          EXP_REL=0.2, EXP_FATK=1)),
    ("8 DRIVE 70% · bajo", "8 DRIVE 70 % en bajo: impares + graves gordos (OFF = pote a 0)",
     "bass-line.wav", 74.0, 8.0,
     dict(DRIVE=0.7)),
    ("9 MEZCLA A/B · Billie Jean", "9 Mezcla real: SSL suave (TRIM+2, DRIVE 30 %, comp 2:1, EQ +)",
     "mix-billie.wav", 84.0, 30.0,
     dict(TRIM=2, DRIVE=0.3, EQ_IN=1, LF_GAIN=2, LF_FREQ=80,
          HF_GAIN=1.5, HF_FREQ=10000, DYN_IN=1, RATIO=2, CMP_THR=-4,
          CMP_REL=0.6)),
    ("10 MAKE-UP · sine220", "10 Make-up (5 dB): al barrer THR la salida BAJA ~0.17 dB/dB, sin auto-compensar",
     "sine220.wav", 116.0, 8.0,
     dict(DYN_IN=1, RATIO=8, CMP_THR=-15, CMP_REL=0.5)),
]

HEADER = """<REAPER_PROJECT 0.1 "7.84/linux-x86_64" 1795802519 0
  <NOTES 0 2
    Apolo XXL 4k E -- test F5. Play desde 0 y los 10 demos suenan en cadena.
    Cada pista lleva su preset del plugin. Marcadores 1..10 en cada inicio.
  >
  RIPPLE 0 0
  GROUPOVERRIDE 0 0 0 0
  AUTOXFADE 128
  ENVATTACH 3
  TCPUIFLAGS 0
  MIXERUIFLAGS 11 52 0
  ENVFADESZ10 40
  PEAKGAIN 1
  FEEDBACK 0
  PANLAW 1
  PROJOFFS 0 0 0
  MAXPROJLEN 0 0
  GRID 3199 8 1 8 1 0 0 0
  TIMEMODE 1 5 -1 30 0 0 -1
  VIDEO_CONFIG 0 0 65792
  PANMODE 3
  PANLAWFLAGS 3
  CURSOR 0
  ZOOM 4 0 0
  VZOOMEX 6 0
  USE_REC_CFG 0
  RECMODE 1
  SMPTESYNC 0 30 100 40 1000 300 0 0 1 0 0
  LOOP 0
  LOOPGRAN 0 4
  RECORD_PATH "Media" ""
  <RECORD_CFG
  >
  <APPLYFX_CFG
  >
  RENDER_FILE ""
  RENDER_PATTERN ""
  RENDER_FMT 0 2 0
  RENDER_1X 0 0
  RENDER_RANGE 1 0 0 0 1000
  RENDER_RESAMPLE 3 0 1
  RENDER_ADDTOPROJ 0
  RENDER_STEMS 0
  RENDER_DITHER 0
  RENDER_TRIM 0.000001 0.000001 0 0
  TIMELOCKMODE 1
  TEMPOENVLOCKMODE 1
  ITEMMIX 1
  DEFPITCHMODE 589824 0
  TAKELANE 1
  SAMPLERATE 48000 0 1
  <RENDER_CFG
  >
  LOCK 0
  GLOBAL_AUTO -1
  TEMPO 120 4 4 0
  PLAYRATE 1 0 0.25 4
  SELECTION 1 1
  SELECTION2 0 0
  MASTERAUTOMODE 0
  MASTERTRACKHEIGHT 0 0
  MASTERPEAKCOL 16576
  MASTERMUTESOLO 0
  MASTERTRACKVIEW 0 0.6667 0.5 0.5 0 0 0 0 0 0 0 0 0 0 1
  MASTERHWOUT 0 0 1 0 0 0 0 -1
  MASTER_NCH 2 2
  MASTER_VOLUME 1 0 -1 -1 1
  MASTER_TRACKID {E6042358-7F37-901F-D9F1-EAD7C19E7C59}
"""

MARKER = '  MARKER {i} {pos} "{text}" 0 -1 c 0 0 -1\n'

TRACK = """  <TRACK {{{tg}}}
    NAME "{name}"
    PEAKCOL 16576
    BEAT -1
    AUTOMODE 0
    PANLAWFLAGS 3
    VOLPAN 1 0 -1 -1 1
    MUTESOLO 0 0 0
    IPHASE 0
    PLAYOFFS 0 1
    ISBUS 0 0
    BUSCOMP 0 0 0 0 0
    SHOWINMIX 1 0.6667 0.5 1 0.5 0 0 0 0
    FIXEDLANES 9 0 0 0 0
    LANEREC -1 -1 -1 0
    REC 0 0 1 0 0 0 0 0
    VU 64
    TRACKHEIGHT 0 0 0 0 0 0 0
    INQ 0 0 0 0.5 100 0 0 100
    NCHAN 2
    FX 1
    TRACKID {{{tg}}}
    PERF 0
    MIDIOUT -1 -1
    MAINSEND 1 0
    <FXCHAIN
      WNDRECT {rect}
      SHOW {show}
      LASTSEL 0
      DOCKED 0
      BYPASS 0 0 0
      <CLAP "CLAP: Apolo XXL 4k E (Apolo)" com.apolo.xxl4ke ""
        CFG 4 612 819 ""
        <STATE
          {st}
        >
      >
      MULTIFXLINK 0
      FLOATPOS 0 0 0 0
      FXID {fxg}
      WAK 0 0
    >
    <ITEM
      POSITION {pos}
      SNAPOFFS 0
      LENGTH {dur}
      LOOP 1
      ALLTAKES 0
      FADEIN 1 0 0 1 0 0 0 1 0 0 1 0 0
      FADEOUT 1 0 0 1 0 0 0 1 0 0 1 0 0
      MUTE 0 0
      SEL 0
      IGUID {ig}
      IID 1
      NAME {wav}
      VOLPAN {vol} 0 1 -1
      SOFFS 0
      PLAYRATE 1 1 0 -1 0 0.0025
      CHANMODE 0
      GUID {sg}
      <SOURCE WAVE
        FILE "Media/{wav}"
      >
    >
  >
"""


# volumen de item por escena (mismo orden que SCENES)
VOLS = [1.0, 0.8, 1.0, 0.8, 0.8, 0.7, 0.7, 0.8, 0.7, 0.8]


def main():
    out = [HEADER]
    for i, (name, marker, wav, pos, dur, kw) in enumerate(SCENES, 1):
        out.append(MARKER.format(i=i, pos=pos, text=marker))
    for i, (name, marker, wav, pos, dur, kw) in enumerate(SCENES, 1):
        # la cadena de la pista 1 se abre al cargar y a la derecha del todo,
        # para no tapar la lista de pistas (posición determinista)
        rect = "1008 56 880 896" if i == 1 else "32 32 676 896"
        show = 1 if i == 1 else 0
        out.append(TRACK.format(tg=guid()[1:-1], name=name, st=state(**kw),
                                fxg=guid(), ig=guid(), sg=guid(), pos=pos,
                                dur=dur, wav=wav, vol=VOLS[i - 1],
                                rect=rect, show=show))
    out.append(">  \n")
    path = os.path.join(ROOT, "test-xxl4ke.rpp")
    with open(path, "w") as f:
        f.write("".join(out))
    print(f"escrito {path} ({len(SCENES)} pistas, {len(SCENES)} marcadores)")


if __name__ == "__main__":
    main()
