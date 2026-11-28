#pragma once
// Parámetros del Apolo XXL 4k E (CLAP ids 0..39) — ver docs/ESPEC.md §2.
#include <cstdio>
#include <cstring>
#include <cmath>
#include <strings.h>
enum ParamID {
  P_TRIM        = 0,   // -20..+20 dB limpio
  P_DRIVE       = 1,   // 0..1 saturación
  P_DRIVE_ON    = 2,   // 0/1 camino no lineal activo
  P_HPF         = 3,   // 0 = OUT, 1 = 500 Hz (18 dB/oct)
  P_LPF         = 4,   // 0 = OUT, 1 = 22 kHz (12 dB/oct)
  P_DYN_IN      = 5,   // 0/1 habilita dinámica
  P_CMP_IN      = 6,   // 0/1 compresor en circuito
  P_EXP_IN      = 7,   // 0/1 gate/expander en circuito
  P_RATIO       = 8,   // 1..20 (>=16 ~ inf/lim)
  P_CMP_THR     = 9,   // -20..+10 dB (derecha = más compresión)
  P_CMP_REL     = 10,  // 0.1..4 s
  P_CMP_FATK    = 11,  // 0/1 fast attack 3 ms
  P_EXP_RANGE   = 12,  // 0..40 dB
  P_EXP_THR     = 13,  // -30..+10 dB
  P_EXP_REL     = 14,  // 0.1..4 s
  P_EXP_MODE    = 15,  // 0 = GATE (inf:1), 1 = EXPANDER (2:1)
  P_EXP_FATK    = 16,  // 0/1 fast attack 100 us
  P_DYN_TO      = 17,  // 0 = DYN, 1 = E (post-EQ), 2 = KEY
  P_EQ_IN       = 18,  // 0/1
  P_EQ_SC       = 19,  // EQ al sidechain
  P_EQ_PRE      = 20,  // EQ antes de la dinámica
  P_FLT_IN      = 21,  // filtros justo tras IN
  P_FLT_SC      = 22,  // filtros al sidechain
  P_HF_GAIN     = 23,  // ±18 dB
  P_HF_FREQ     = 24,  // 1500..16000 Hz
  P_HF_BELL     = 25,  // 0 = shelf, 1 = bell (Q 1.3)
  P_HMF_GAIN    = 26,
  P_HMF_FREQ    = 27,  // 600..7000 Hz
  P_HMF_Q       = 28,  // 0.5..4
  P_LMF_GAIN    = 29,
  P_LMF_FREQ    = 30,  // 200..2500 Hz
  P_LMF_Q       = 31,  // 0.5..4
  P_LF_GAIN     = 32,
  P_LF_FREQ     = 33,  // 30..450 Hz
  P_LF_BELL     = 34,  // 0 = shelf, 1 = bell (Q 1.3)
  P_OUT_FADER   = 35,  // -80 (= -inf) .. +10 dB
  P_POLARITY    = 36,  // 0/1
  P_LINK        = 37,  // 0/1 (defecto on)
  P_POWER       = 38,  // 0/1 bypass global (defecto on)
  P_OS          = 39,  // oversampling x4 (clic en "Apolo")
  P_NPARAMS     = 40
};

struct ParamDef {
  const char *name;
  double min, max, def;
  bool stepped;
};

static const ParamDef PARAM_DEFS[P_NPARAMS] = {
  { "Input Trim",      -20.0,   20.0,   0.0, false },
  { "Drive",             0.0,    1.0,   0.0, false },
  { "Drive On",          0.0,    1.0,   0.0, true  },
  { "HPF Freq",          0.0,    1.0,   0.0, false },
  { "LPF Freq",          0.0,    1.0,   0.0, false },
  { "Dyn In",            0.0,    1.0,   0.0, true  },
  { "Cmp In",            0.0,    1.0,   0.0, true  },
  { "Exp In",            0.0,    1.0,   0.0, true  },
  { "Ratio",             1.0,   20.0,   2.0, false },
  { "Cmp Threshold",   -20.0,   10.0,   0.0, false },
  { "Cmp Release",       0.1,    4.0,   0.5, false },
  { "Cmp Fast Attack",   0.0,    1.0,   0.0, true  },
  { "Exp Range",         0.0,   40.0,   0.0, false },
  { "Exp Threshold",   -30.0,   10.0, -20.0, false },
  { "Exp Release",       0.1,    4.0,   0.2, false },
  { "Exp Gate/Exp",      0.0,    1.0,   0.0, true  },
  { "Exp Fast Attack",   0.0,    1.0,   0.0, true  },
  { "Dynamics To",       0.0,    2.0,   0.0, true  },
  { "Eq In",             0.0,    1.0,   1.0, true  },
  { "Eq Dyn SC",         0.0,    1.0,   0.0, true  },
  { "Eq Pre Dyn",        0.0,    1.0,   0.0, true  },
  { "Filters To Input",  0.0,    1.0,   0.0, true  },
  { "Filters Dyn SC",    0.0,    1.0,   0.0, true  },
  { "HF Gain",         -18.0,   18.0,   0.0, false },
  { "HF Freq",        1500.0, 20000.0, 10000.0, false },
  { "HF Bell",           0.0,    1.0,   0.0, true  },
  { "HMF Gain",        -18.0,   18.0,   0.0, false },
  { "HMF Freq",        600.0, 10000.0, 3000.0, false },
  { "HMF Q",             0.5,    4.5,   1.4, false },
  { "LMF Gain",        -18.0,   18.0,   0.0, false },
  { "LMF Freq",        160.0, 2200.0, 1000.0, false },
  { "LMF Q",             0.5,    4.5,   1.4, false },
  { "LF Gain",         -18.0,   18.0,   0.0, false },
  { "LF Freq",          40.0,  450.0, 100.0, false },
  { "LF Bell",           0.0,    1.0,   0.0, true  },
  { "Output Fader",    -80.0,   10.0,   0.0, false },
  { "Polarity",          0.0,    1.0,   0.0, true  },
  { "Link",              0.0,    1.0,   1.0, true  },
  { "Power (IN)",        0.0,    1.0,   1.0, true  },
  { "Oversample x4",     0.0,    1.0,   0.0, true  },
};

// Texto legible por parámetro (dB / Hz / ms-s / OFF-ON / OUT / LIMIT).
// Devuelve true si escribió algo; ids no tratados -> false (texto numérico del host).
static inline bool paramToText(int id, double v, char *buf, unsigned cap) {
  if (!buf || cap == 0) return false;
  const ParamDef &d = PARAM_DEFS[id];
  auto onoff = [&](bool on) { snprintf(buf, cap, "%s", on ? "On" : "Off"); };
  switch (id) {
    case P_TRIM:      snprintf(buf, cap, "%+.1f dB", v); return true;
    case P_DRIVE:     snprintf(buf, cap, "%.0f %%", v * 100.0); return true;
    case P_DRIVE_ON:  onoff(v > 0.5); return true;
    case P_HPF:
      if (v <= 0.001) snprintf(buf, cap, "OUT");
      else snprintf(buf, cap, "%.0f Hz", 20.0 * pow(25.0, v));   // 20 -> 500 Hz exp
      return true;
    case P_LPF:
      if (v <= 0.001) snprintf(buf, cap, "OUT");
      else snprintf(buf, cap, "%.0f Hz", 3000.0 * pow(22000.0 / 3000.0, v));
      return true;
    case P_DYN_IN:    onoff(v > 0.5); return true;
    case P_CMP_IN:    onoff(v > 0.5); return true;
    case P_EXP_IN:    onoff(v > 0.5); return true;
    case P_RATIO:     if (v >= 16.0) snprintf(buf, cap, "LIMIT");
                      else snprintf(buf, cap, "%.1f : 1", v);
                      return true;
    case P_CMP_THR:   snprintf(buf, cap, "%+.1f dB", v); return true;
    case P_CMP_REL:   snprintf(buf, cap, v < 1.0 ? "%.0f ms" : "%.2f s",
                               v < 1.0 ? v * 1000.0 : v); return true;
    case P_CMP_FATK:  onoff(v > 0.5); return true;
    case P_EXP_RANGE: snprintf(buf, cap, "%.0f dB", v); return true;
    case P_EXP_THR:   snprintf(buf, cap, "%+.1f dB", v); return true;
    case P_EXP_REL:   snprintf(buf, cap, v < 1.0 ? "%.0f ms" : "%.2f s",
                               v < 1.0 ? v * 1000.0 : v); return true;
    case P_EXP_MODE:  snprintf(buf, cap, "%s", v > 0.5 ? "EXPANDER" : "GATE"); return true;
    case P_EXP_FATK:  onoff(v > 0.5); return true;
    case P_DYN_TO:    snprintf(buf, cap, "%s", v >= 1.5 ? "KEY" : (v >= 0.5 ? "E" : "DYN"));
                      return true;
    case P_EQ_IN:     onoff(v > 0.5); return true;
    case P_EQ_SC:     onoff(v > 0.5); return true;
    case P_EQ_PRE:    onoff(v > 0.5); return true;
    case P_FLT_IN:    onoff(v > 0.5); return true;
    case P_FLT_SC:    onoff(v > 0.5); return true;
    case P_HF_GAIN: case P_HMF_GAIN: case P_LMF_GAIN: case P_LF_GAIN:
                      snprintf(buf, cap, "%+.1f dB", v); return true;
    case P_HF_FREQ: case P_HMF_FREQ: case P_LMF_FREQ: case P_LF_FREQ:
                      snprintf(buf, cap, "%.0f Hz", v); return true;
    case P_HF_BELL: case P_LF_BELL:
                      snprintf(buf, cap, "%s", v > 0.5 ? "BELL" : "SHELF"); return true;
    case P_HMF_Q: case P_LMF_Q:
                      snprintf(buf, cap, "Q %.2f", v); return true;
    case P_OUT_FADER: if (v <= -79.5) snprintf(buf, cap, "-inf");
                      else snprintf(buf, cap, "%+.1f dB", v);
                      return true;
    case P_POLARITY:  snprintf(buf, cap, "%s", v > 0.5 ? "INV" : "NORM"); return true;
    case P_LINK:      onoff(v > 0.5); return true;
    case P_POWER:     onoff(v > 0.5); return true;
    case P_OS:        snprintf(buf, cap, "%s", v > 0.5 ? "OS x4 On" : "OS x4 Off");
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
  double v;
  if (sscanf(text, "%lf", &v) != 1) return false;
  if (v < d.min || v > d.max) return false;
  *out = v;
  return true;
}
