#pragma once
// Parámetros del Apolo XXL 4k E (CLAP ids 0..38) — ver docs/ESPEC.md §2.
//
// Sesión 3 (F5, decisiones del usuario):
//  · fuera P_CMP_IN / P_EXP_IN: DYN_IN mete SÉLAMENTE compresor y gate/expander
//    a la vez (menos botones, interfaz más clara).
//  · fuera P_DRIVE_ON: el propio pote de DRIVE tiene OFF en las 7h (como los
//    filtros), drive = 0 => camino limpio.
//  · Q 0.5..3.0 (techo original 3, no 4.5) con LEY INVERTIDA en la GUI:
//    3 en las 7h y 0.5 en las 5h (frontales UAD/Waves/PA).
//    F6.4 (sesion 13, titular): el PARAM sube a 0.5..4.0 porque la mesa real llega a
//    Q 4 (S2 Revival: "0.5 to 4" en HMF/LMF) y el memo Rev.4 da ±18 dB en la Q MAXIMA.
//    La SERIGRAFIA no se toca (UAD: 3/2/1.5/1/.5); la LEY del puntero pasa a 6 puntos:
//    .5(5h) 1(1h30) 1.5(12h) 2(10h30) intactos, y abajo 3(9h) y 4(fondo, 7h).  El "3"
//    pintado a las 7h es fachada: ahi el Q real vale 4, igual que en la mesa (serigrafa
//    3 y electricamente llega a 4).  Techo de campana: 15 dB en Q 0.5 -> 18 dB en Q 4
//    (eqBellCeilForQ lee este min/max).  CALIBRACION §46.
//  · THRESHOLD del compresor con ley invertida: +10 en las 7h → −20 en las 5h
//    (horario = más compresión), como el frontal original.
//  · LPF con ley invertida: OFF en las 7h y justo después la cutoff MÁS alta
//    (mínima afectación); al fondo del recorrido, 3 kHz.
//  · Rangos de frecuencia EQ = frontal de consola (CIRCUITO §3, S2/S5):
//    LF 30–450 · LMF 200–2500 · HMF 600–7000 · HF 1500–16000.
//    (El memorando '242 Rev.4 daba HF 1.5–20k / HMF 600–10k / LMF 160–2.2k /
//    LF 40–450; se adopta la serigrafía de consola por decisión de usuario.)
#include <cstdio>
#include <cstring>
#include <cmath>
#include <strings.h>
enum ParamID {
  P_TRIM        = 0,   // -20..+20 dB limpio
  P_DRIVE       = 1,   // 0 = OFF (7h) .. 1 saturación
  P_HPF         = 2,   // 0 = OUT, 1 = 500 Hz (18 dB/oct)
  P_LPF         = 3,   // 0 = OUT, 1 = 3 kHz (12 dB/oct; ley invertida)
  P_DYN_IN      = 4,   // 0/1 = compresor Y gate/expander en circuito
  P_DYN_TO      = 5,   // 0 = DYN, 1 = E (post-EQ), 2 = KEY
  P_RATIO       = 6,   // 1..100 (F6.2 paso 4, 1-dic): 1 = inactivo, 20 a las 3 h, el
                       // tope del dial (las 5 h) es la SERIGRAFIA «∞» = limitador
  P_CMP_THR     = 7,   // -20..+10 dB (horario = más compresión)
  P_CMP_REL     = 8,   // 0.1..4 s (taper log)
  P_CMP_FATK    = 9,   // 0/1 fast attack 3 ms
  P_EXP_MODE    = 10,  // 0 = GATE (inf:1), 1 = EXPANDER (2:1)
  P_EXP_THR     = 11,  // -30..+10 dB
  P_EXP_RANGE   = 12,  // 0..40 dB
  P_EXP_REL     = 13,  // 0.1..4 s (taper log)
  P_EXP_FATK    = 14,  // 0/1 fast attack
  P_LINK        = 15,  // 0/1 (defecto on)
  P_EQ_IN       = 16,  // 0/1
  P_EQ_SC       = 17,  // EQ al sidechain
  P_EQ_PRE      = 18,  // EQ antes de la dinámica
  P_FLT_IN      = 19,  // filtros justo tras IN
  P_FLT_SC      = 20,  // filtros al sidechain
  P_HF_GAIN     = 21,  // ±18 dB
  P_HF_FREQ     = 22,  // 1500..16000 Hz
  P_HF_BELL     = 23,  // 0 = shelf, 1 = bell (Q 1.0)
  P_HMF_GAIN    = 24,
  P_HMF_FREQ    = 25,  // 600..7000 Hz
  P_HMF_Q       = 26,  // param 0.5..4.0 (GUI: 4 al fondo izq.; el "3" pintado es fachada)
  P_LMF_GAIN    = 27,
  P_LMF_FREQ    = 28,  // 200..2500 Hz
  P_LMF_Q       = 29,  // param 0.5..4.0 (igual que HMF Q)
  P_LF_GAIN     = 30,
  P_LF_FREQ     = 31,  // 30..450 Hz
  P_LF_BELL     = 32,  // 0 = shelf, 1 = bell (Q 1.7)
  P_OUT_FADER   = 33,  // -80 (= -inf) .. +10 dB
  P_POLARITY    = 34,  // 0/1
  P_POWER       = 35,  // 0/1 bypass global (defecto on)
  P_OS          = 36,  // DEROGADO 2-dic (queda INERTE por compatibilidad de ids): el OS
                       // del DRIVE es fijo x4 con el pote encendido; no hay boton en la GUI.
  P_HPF_X3      = 37,  // x3 del HPF: la frecuencia del dial x3 (F6.2, paso 1)
  P_LPF_D3      = 38,  // /3 del LPF: la frecuencia del dial /3 (F6.2, paso 1)
  P_NPARAMS     = 39
};

struct ParamDef {
  const char *name;
  double min, max, def;
  bool stepped;
};

// RATIO (F6.2 paso 4, 1-dic): el frontal serigrafia 1 2 3 5 8 20 «∞».  Un param no
// puede valer infinito, asi que «∞» = RATIO_TOP (100:1), el TECHO INTERNO del modelo --
// igual que la puerta, cuyo «∞:1» (S4/S5/S11) se modela con techo (CIRCUITO §5).
// Con 100:1 la GR se queda a 1 % del limitador ideal (a 40 dB de sobre-paso, 0,40 dB de
// error; a 10 dB, 0,10 dB): continuo, monotono y sin meseta.
// A/B: XXL_CMP_RATIO_TOP=20 recupera el techo viejo (20:1 = «LIMIT»).
static const double RATIO_TOP = 100.0;      // valor interno que representa la «∞» del dial
static const double RATIO_LIM_TXT = 50.0;   // desde ahi el texto del host ya dice LIMIT

static const ParamDef PARAM_DEFS[P_NPARAMS] = {
  { "Input Trim",      -20.0,   20.0,   0.0, false },
  { "Drive",             0.0,    1.0,   0.0, false },   // 0 = OFF
  { "HPF Freq",          0.0,    1.0,   0.0, false },   // 0 = OUT
  { "LPF Freq",          0.0,    1.0,   0.0, false },   // 0 = OUT (ley invertida)
  { "Dynamics In",       0.0,    1.0,   0.0, true  },   // comp + gate/exp a la vez
  { "Dynamics To",       0.0,    2.0,   0.0, true  },
  { "Ratio",             1.0,  RATIO_TOP, 1.0, false }, // dial al minimo = 1:1; tope = «∞»
  // UMBRALES: el valor interno es dBFS, pero la serigrafia y el display del host
  // dan VU con la alinhacion de la mesa  0 dB VU = -18 dBFS  (SMPTE/EBU).  Es decir
  // dial "0" => -18 dBFS, dial "+10" => -8 dBFS, dial "-20" => -38 dBFS.  Sin este
  // desplazamiento la unidad apenas comprimia pistas de nivel normal (queja de
  // escucha del usuario en la sesion 4).
  { "Cmp Threshold",   -38.0,   -8.0,  -8.0, false },   // -20..+10 VU; def = +10 VU
  { "Cmp Release",       0.1,    4.0,   0.1, false },   // dial al minimo
  { "Cmp Fast Attack",   0.0,    1.0,   0.0, true  },
  { "Gate Expander",     0.0,    1.0,   0.0, true  },   // 0 GATE / 1 EXP
  { "Exp Threshold",   -48.0,   -8.0, -48.0, false },   // -30..+10 VU; def = -30 VU
  { "Exp Range",         0.0,   40.0,   0.0, false },   // dial al minimo
  // EXP RELEASE: pote al MINIMO (0.1 s) por decision del usuario (sesion 6) -> es el
  // punto de partida de una mezcla normal.  La medicion con material real
  // (test/probe_gate_mat.cpp, mezcla completa, THR -30 dBFS, RANGE 24 dB) queda como
  // GUIA, no como default:
  //   REL 0.10 -> 148 aperturas/cierres y 17 "chirridos" (2 cambios en <30 ms) en 30 s
  //   REL 0.20 ->  50 aperturas/cierres y  7 chirridos
  //   REL 0.50 ->  18 aperturas/cierres y  0 chirridos
  // Es decir: si en una mezcla concreta la puerta chirria, se SUBE el pote (0.2-0.5) o
  // se ensancha la histeresis (XXL_GATE_HYST=8); el default no lo hace por ti.
  { "Exp Release",       0.1,    4.0,   0.1, false },   // dial al minimo
  { "Exp Fast Attack",   0.0,    1.0,   0.0, true  },
  { "Link",              0.0,    1.0,   1.0, true  },
  { "Eq In",             0.0,    1.0,   1.0, true  },
  { "Eq Dyn SC",         0.0,    1.0,   0.0, true  },
  { "Eq Pre Dyn",        0.0,    1.0,   0.0, true  },
  { "Filters To Input",  0.0,    1.0,   0.0, true  },
  { "Filters Dyn SC",    0.0,    1.0,   0.0, true  },
  { "HF Gain",         -18.0,   18.0,   0.0, false },
  { "HF Freq",        1500.0, 16000.0, 8000.0, false },  // 8 kHz = cifra serigrafiada a las
                                  // 12 h.  Regla del titular (2-dic): TODAS las perillas del
                                  // EQ arrancan a las 12 h.  Antes 4900 (centro log), que con
                                  // la ley a trozos de las 7 cifras caia a las 10h27.  §42
  { "HF Bell",           0.0,    1.0,   0.0, true  },
  { "HMF Gain",        -18.0,   18.0,   0.0, false },
  { "HMF Freq",        600.0, 7000.0, 3000.0, false },  // 3 kHz = cifra serigrafiada a las
                                  // 12 h (regla del titular: toda la EQ a las 12 h, §42).
                                  // Antes 2050 = centro log, que caia a las 12 h con la ley
                                  // log pero no con la ley a trozos.  §43
  { "HMF Q",             0.5,    4.0,   1.5,  false },  // 1.5 = las 12 h (serigrafia TAP_QMAP).
                                  // Max 4.0 = Q real maxima de la mesa (S2 Revival, F6.4):
                                  // el dial la alcanza al fondo (7h, pintada "3").
  { "LMF Gain",        -18.0,   18.0,   0.0, false },
  { "LMF Freq",        200.0, 2500.0, 1000.0, false },  // 1 kHz = cifra serigrafiada a las
                                  // 12 h (regla de la EQ, §42).  Antes 707 = centro log.
  { "LMF Q",             0.5,    4.0,   1.5,  false },  // idem HMF Q (F6.4): param 0.5..4.
  { "LF Gain",         -18.0,   18.0,   0.0, false },
  { "LF Freq",          30.0,  450.0, 200.0, false },   // 200 Hz = cifra serigrafiada a las
                                  // 12 h (regla de la EQ, §42).  Antes 116 = centro log.
  { "LF Bell",           0.0,    1.0,   0.0, true  },
  { "Output Fader",    -20.0,   20.0,   0.0, false },   // igual que el TRIM (sesion 4)
  { "Polarity",          0.0,    1.0,   0.0, true  },
  { "Power (IN)",        0.0,    1.0,   1.0, true  },
  { "Oversample x4",     0.0,    1.0,   1.0, true  },   // INERTE (derogado 2-dic): el slot se
                                                         // conserva para no mover los ids 37/38
  // x3 // /3 (F6.2 paso 1, decisión del usuario 30-nov) AL FINAL del array: el
  // orden de PARAM_DEFS es por ID y los ids nuevos van tras "Oversample x4" (36).
  // Como en la mesa, amplían el rango MULTIPLICANDO/DIVIDENDO por 3 la frecuencia
  // del dial.  El dial es serigrafía FIJA (pintura en el acero); la multiplicación
  // es del circuito.  x3 solo afecta al HPF; /3 solo al LPF.  Dial en OUT =>
  // filtro OFF con el botón pulsado o sin él.
  { "HPF x3",              0.0,    1.0,   0.0, true  },   // id 37
  { "LPF /3",              0.0,    1.0,   0.0, true  },   // id 38
};

// Texto legible por parámetro (dB / Hz / ms-s / OFF-ON / OUT / LIMIT).
// Devuelve true si escribió algo; ids no tratados -> false (texto numérico del host).
static inline bool paramToText(int id, double v, char *buf, unsigned cap) {
  if (!buf || cap == 0) return false;
  const ParamDef &d = PARAM_DEFS[id];
  auto onoff = [&](bool on) { snprintf(buf, cap, "%s", on ? "On" : "Off"); };
  switch (id) {
    case P_TRIM:      snprintf(buf, cap, "%+.1f dB", v); return true;
    case P_DRIVE:     if (v <= 0.001) snprintf(buf, cap, "OFF");
                      else snprintf(buf, cap, "%.0f %%", v * 100.0);
                      return true;
    case P_HPF:
      if (v <= 0.001) snprintf(buf, cap, "OUT");
      else snprintf(buf, cap, "%.0f Hz", 20.0 * pow(25.0, v));   // 20 -> 500 Hz exp
      return true;
    case P_LPF:
      // ley invertida: junto a OUT la cutoff más alta (22 kHz), al fondo 3 kHz
      if (v <= 0.001) snprintf(buf, cap, "OUT");
      else snprintf(buf, cap, "%.0f Hz", 22000.0 * pow(3000.0 / 22000.0, v));
      return true;
    case P_DYN_IN:    onoff(v > 0.5); return true;
    case P_DYN_TO:    snprintf(buf, cap, "%s", v >= 1.5 ? "KEY" : (v >= 0.5 ? "E" : "DYN"));
                      return true;
    case P_RATIO:     // «∞» es la serigrafia del ultimo tramo (3 h -> 5 h): a partir de
                      // 50:1 la GR esta a <=2 % del limitador, y el dial ya dice «∞»
                      if (v >= RATIO_LIM_TXT) snprintf(buf, cap, "LIMIT");
                      else snprintf(buf, cap, "%.1f : 1", v);
                      return true;
    case P_CMP_THR:   snprintf(buf, cap, "%+.1f dB VU", v + 18.0); return true;
    case P_CMP_REL:   snprintf(buf, cap, v < 1.0 ? "%.0f ms" : "%.2f s",
                               v < 1.0 ? v * 1000.0 : v); return true;
    case P_CMP_FATK:  onoff(v > 0.5); return true;
    case P_EXP_MODE:  snprintf(buf, cap, "%s", v > 0.5 ? "EXPANDER" : "GATE"); return true;
    case P_EXP_THR:   snprintf(buf, cap, "%+.1f dB VU", v + 18.0); return true;
    case P_EXP_RANGE: snprintf(buf, cap, "%.0f dB", v); return true;
    case P_EXP_REL:   snprintf(buf, cap, v < 1.0 ? "%.0f ms" : "%.2f s",
                               v < 1.0 ? v * 1000.0 : v); return true;
    case P_EXP_FATK:  onoff(v > 0.5); return true;
    case P_LINK:      onoff(v > 0.5); return true;
    case P_EQ_IN:     onoff(v > 0.5); return true;
    case P_EQ_SC:     onoff(v > 0.5); return true;
    case P_EQ_PRE:    onoff(v > 0.5); return true;
    case P_FLT_IN:    onoff(v > 0.5); return true;
    case P_FLT_SC:    onoff(v > 0.5); return true;
    case P_HPF_X3:    onoff(v > 0.5); return true;
    case P_LPF_D3:    onoff(v > 0.5); return true;
    case P_HF_GAIN: case P_HMF_GAIN: case P_LMF_GAIN: case P_LF_GAIN:
                      snprintf(buf, cap, "%+.1f dB", v); return true;
    case P_HF_FREQ: case P_HMF_FREQ: case P_LMF_FREQ: case P_LF_FREQ:
                      if (v >= 1000.0) snprintf(buf, cap, "%.2g kHz", v / 1000.0);
                      else snprintf(buf, cap, "%.0f Hz", v);
                      return true;
    case P_HF_BELL: case P_LF_BELL:
                      snprintf(buf, cap, "%s", v > 0.5 ? "BELL" : "SHELF"); return true;
    case P_HMF_Q: case P_LMF_Q:
                      snprintf(buf, cap, "Q %.2f", v); return true;
    case P_OUT_FADER: if (v <= -79.5) snprintf(buf, cap, "-inf");
                      else snprintf(buf, cap, "%+.1f dB", v);
                      return true;
    case P_POLARITY:  snprintf(buf, cap, "%s", v > 0.5 ? "INV" : "NORM"); return true;
    case P_POWER:     onoff(v > 0.5); return true;
    case P_OS:        snprintf(buf, cap, "OS x4 always on (retired)");
                      return true;
    default: (void)d; return false;
  }
}

static inline bool paramFromText(int id, const char *text, double *out) {
  if (id < 0 || id >= P_NPARAMS || !text || !out) return false;
  const ParamDef &d = PARAM_DEFS[id];
  if (d.stepped || id == P_HPF || id == P_LPF) {
    if (!strcasecmp(text, "on") || !strcmp(text, "1")) { *out = d.max; return true; }
    if (!strcasecmp(text, "off") || !strcmp(text, "0")) { *out = d.min; return true; }
    if ((id == P_HPF || id == P_LPF) &&
        (!strcasecmp(text, "out") || !strcasecmp(text, "none"))) { *out = 0; return true; }
    if (id == P_EXP_MODE) {
      if (!strcasecmp(text, "gate")) { *out = 0; return true; }
      if (!strcasecmp(text, "expander") || !strcasecmp(text, "exp")) { *out = 1; return true; }
    }
    if (id == P_DYN_TO) {
      if (!strcasecmp(text, "dyn")) { *out = 0; return true; }
      if (!strcasecmp(text, "e")) { *out = 1; return true; }
      if (!strcasecmp(text, "key")) { *out = 2; return true; }
    }
    if ((id == P_HF_BELL || id == P_LF_BELL)) {
      if (!strcasecmp(text, "shelf")) { *out = 0; return true; }
      if (!strcasecmp(text, "bell")) { *out = 1; return true; }
    }
    if (id == P_POLARITY) {
      if (!strcasecmp(text, "norm")) { *out = 0; return true; }
      if (!strcasecmp(text, "inv")) { *out = 1; return true; }
    }
  }
  if (id == P_RATIO && (!strcasecmp(text, "limit") || !strcasecmp(text, "inf"))) {
    *out = d.max; return true;
  }
  // "8 kHz" / "1.5 kHz" / "120 Hz" -> Hz
  if (id == P_HF_FREQ || id == P_HMF_FREQ || id == P_LMF_FREQ || id == P_LF_FREQ) {
    double h;
    if (sscanf(text, "%lf", &h) == 1) {
      if (strstr(text, "k") || strstr(text, "K")) h *= 1000.0;
      if (h >= d.min && h <= d.max) { *out = h; return true; }
    }
  }
  double v;
  if (sscanf(text, "%lf", &v) != 1) return false;
  if (v < d.min || v > d.max) return false;
  *out = v;
  return true;
}
