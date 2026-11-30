#!/usr/bin/env python3
"""Genera test/rt/rt.rpp — round-trip de presets (F5.7.1).

Una pista con el XXL 4k E y valores DISTINTIVOS (38 no-default de 39) para
poder seguir cada param en el round-trip REAPER -> ST_load -> ST_save.

  python3 test/make_rt_rpp.py          # escribe test/rt/rt.rpp (+ rt_vals.txt)

El fichero de valores llanos (rt_vals.txt) es la referencia: tras pasar por
REAPER con `-saveas`, se decodifica el <STATE> del .rpp de salida y se
compara contra él.
"""
import base64
import io
import os
import re
import uuid

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'test', 'rt')


def _cargar_params(ruta):
    txt = io.open(ruta, encoding='utf-8').read()
    enum = txt[txt.index('enum ParamID'):txt.index('P_NPARAMS')]
    ids = re.findall(r'^\s*(P_[A-Z0-9_]+)\s*=\s*(\d+)', enum, re.M)
    por_id = {int(v): n for n, v in ids}
    n = int(re.search(r'P_NPARAMS\s*=\s*(\d+)', txt).group(1))
    assert sorted(por_id) == list(range(n)), 'ids no contiguos en params.h'
    cuerpo = txt[txt.index('PARAM_DEFS['):]
    cuerpo = cuerpo[cuerpo.index('{'):cuerpo.index('};')]
    # constantes nombradas que puedan aparecer en las filas (p. ej. RATIO_TOP, la «∞»
    # del dial del RATIO): se resuelven desde los `static const double X = v;` del propio
    # params.h, si no la fila con simbolos seria ilegible para este parser
    constes = {k: float(v) for k, v in
               re.findall(r'static\s+const\s+double\s+([A-Z_][A-Z0-9_]*)\s*=\s*([0-9.]+)', txt)}
    defs = re.findall(r'\{\s*"([^"]*)"\s*,([^}]*)\}', cuerpo)
    assert len(defs) == n, f'PARAM_DEFS tiene {len(defs)} filas, se esperaban {n}'
    nombres, df = [], []
    for (nm, resto) in defs:
        nums = []
        for x in resto.split(','):
            x = x.strip()
            if x in constes:
                nums.append(constes[x]); continue
            try:
                nums.append(float(x))
            except ValueError:
                pass
            if len(nums) == 3:      # min, max, def
                break
        assert len(nums) == 3, f'def ilegible: {nm}'
        nombres.append(nm)
        df.append(nums[2])          # min, max, DEF, stepped
    enum_n = [por_id[i] for i in range(n)]
    return enum_n, df, nombres


NAMES, DEF, DISPLAY = _cargar_params(os.path.join(ROOT, 'src', 'params.h'))
assert len(NAMES) == 39, f'se esperaban 39 parametros, hay {len(NAMES)}'

# Valores distintivos: no-default, memorables, dentro de rango (ver params.h)
VALS = {
    'P_TRIM': 1.75, 'P_DRIVE': 0.37, 'P_POWER': 1, 'P_OS': 1, 'P_POLARITY': 1,
    'P_FLT_IN': 1, 'P_HPF': 0.25, 'P_LPF': 0.75, 'P_FLT_SC': 1,
    'P_HPF_X3': 1, 'P_LPF_D3': 1,
    # 64:1 ejercita el RATIO nuevo (F6.2 paso 4, 1-dic): por encima del 20 serigrafiado,
    # en el tramo «∞» del dial (param 1..100; el texto del host ahi ya dice LIMIT)
    'P_DYN_IN': 1, 'P_RATIO': 64.0, 'P_CMP_THR': -17.25, 'P_CMP_REL': 1.25,
    'P_CMP_FATK': 1, 'P_LINK': 1,
    'P_EXP_MODE': 1, 'P_EXP_THR': -27.5, 'P_EXP_RANGE': 22.5, 'P_EXP_REL': 0.75,
    'P_EXP_FATK': 1, 'P_DYN_TO': 1,
    'P_EQ_IN': 1, 'P_EQ_SC': 1, 'P_EQ_PRE': 1,
    'P_HF_GAIN': 7.5, 'P_HF_FREQ': 9250, 'P_HF_BELL': 1,
    'P_HMF_GAIN': -4.25, 'P_HMF_FREQ': 3150, 'P_HMF_Q': 1.75,
    'P_LMF_GAIN': 5.5, 'P_LMF_FREQ': 630, 'P_LMF_Q': 0.75,
    'P_LF_GAIN': -6.75, 'P_LF_FREQ': 145, 'P_LF_BELL': 0,
    'P_OUT_FADER': -1.5,
}
# P_EXP_THR etc.: comprobar rango
for k, v in VALS.items():
    assert k in NAMES, f'param desconocido: {k}'


def state():
    v = list(DEF)
    for k, val in VALS.items():
        v[NAMES.index(k)] = val
    txt = "xxl4ke2 " + " ".join(f"{x:.9g}" for x in v) + "\n"
    return base64.b64encode(txt.encode()).decode(), txt


HEADER = """<REAPER_PROJECT 0.1 "7.84/linux-x86_64" 1795802519 0
  <NOTES 0 2
    Apolo XXL 4k E -- round-trip de presets (F5.7.1).
    1 pista, valores distintivos; ver test/make_rt_rpp.py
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
  SAMPLERATE 48000 0 0
  INDEXCD 1
  RECFILEPATHMODE 0 2 0
  RENDERSTILLMASTER 0
  RENDERFADERMODE 1 1 0
  RENDERPREMASTER 0 1
  RENDERFORMAT 0
  RENDERBITDEPTH 0
  RENDERENDMARKER 0 1
  RENDERMULTISELECT 1
  RENDERSTILLSEL 0
  <RENDER_CFG
    eHhsNGtlIHJvdW5kLXRyaXAK
  >
  <RENDER_METADATA
    "" 0
  >
  TRACKCOLUMNS "Track" 192 -1 "Name" 2 160 -1 "" 156 -1 "" 171 -1 ""
  TRACKCOLUMNS "Bus" 192 -1 "Name" 15 -1 "Pan/Law" 24 -1 "M/S" 23 -1 "Sur" 26 -1
  TRACKCOLUMNS "FX" 192 -1 "Name" 2 160 -1 "" 156 -1 "" 171 -1 ""
  TRACKCOLUMNS "Folder" 192 -1 "Name" 15 -1 "Pan/Law" 24 -1 "M/S" 23 -1 "I" 26 -1
  SHOWFXWIN 0 0 0 0
  VIDEO 0 0 0 1000 30 59.94 4 0 1 1 0.07 0 30 1 1 0 1000 1000 1000 0
  AZURE 0 0
  <NOTEBECKUP
    ""
  >
  TEMPO 120 1 1
  PLAYRATE 1 1 0 -1 0 0.0025 0 0 0 0 1 100 100 100 0 0 0 1 1 100 100 100 0 0 0
  SELECTIONTRACKAUTOZOOM 0
  SMPTHONOROFFSET 1073741824 0 0
  IGNORE_VST_MIDI_LATENCY 0 0
  VSTCONFIGSCRATCHPAD 2 0 0 2 10000
  DISABLE_FRAGMENTS 0 0 0 0
  TRACKLOCK 0 0
  EVENTMANAGER 0 0 0
  MIXERUIFLAGS2 0
  TRACKGROUPHIDE 0
  TRACKGROUPFOLD 0
  TRACKSSENDBUSMAINFOLDER 0 0
  ALLOWVST33272 0
  MASTERTRACKHEIGHT 0 0
  TCPFXDOCKEDHEIGHT 1 0
  TRACKVIEWPANPOS 0 0
  MASTERTRACKVIEW 0 0.6667 0.5 0.5 0 0 0 0 0 0 0 0 0 0 1
  MASTERFXCHAINSPLIT 0
  TRACKPEAKMODE 0 0
  MASTER_TRACKID {E6042358-7F37-901F-D9F1-EAD7C19E7C59}
"""

TRACK = """  <TRACK {{{tg}}}
    NAME "RT round-trip"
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
      WNDRECT 10 10 612 819
      SHOW 0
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
      POSITION 0
      SNAPOFFS 0
      LENGTH 8
      LOOP 1
      ALLTAKES 0
      FADEIN 1 0 0 1 0 0 0 1 0 0 1 0 0
      FADEOUT 1 0 0 1 0 0 0 1 0 0 1 0 0
      MUTE 0 0
      SEL 0
      IGUID {{~Apolo-rt1~}}
      IID 1
      NAME sine220.wav
      VOLPAN 0.8 0 1 -1
      SOFFS 0
      PLAYRATE 1 1 0 -1 0 0.0025
      CHANMODE 0
      GUID {{~Apolo-rt2~}}
      <SOURCE WAVE
        FILE "Media/sine220.wav"
      >
    >
  >
"""


def main():
    os.makedirs(OUT, exist_ok=True)
    st, plain = state()
    open(os.path.join(OUT, 'rt_vals.txt'), 'w').write(plain)
    tg = str(uuid.uuid4()).upper()
    fxg = str(uuid.uuid4()).upper()
    rpp = HEADER + TRACK.format(tg=tg, fxg=fxg, st=st) + ">\n"
    path = os.path.join(OUT, 'rt.rpp')
    open(path, 'w').write(rpp)
    print("escrito", path)
    print("llano:", plain.strip())


if __name__ == '__main__':
    main()
