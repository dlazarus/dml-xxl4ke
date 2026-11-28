#pragma once
// Geometría del frontal — Apolo XXL 4k E (docs/ESPEC.md §3).
// Lógico 408x546 (3 paneles de 136x546), escala 1.5 → ventana 612x819 px.
// F0: rejilla provisional de mandos (2 columnas por panel) para tener el
// mecanismo X11 + render PNG funcionando. F4 sustituirá esto por el frontal
// definitivo estilo bx_console (docs/ref/PA.png).
static const double UI_SCALE = 1.5;
static const int UI_W = 408;
static const int UI_H = 546;
static const int WIN_W = 612;               // 408 * 1.5
static const int WIN_H = 819;               // mismo alto que el Neve 1073

static const double PANEL_RAD = 10.0;
static const double PANEL_W = 136.0;        // 3 paneles

// ---- knobs provisionales ----------------------------------------------------
enum KnobColor { KC_GRAY = 0, KC_RED, KC_GREEN, KC_BLUE, KC_BLACK, KC_WHITE };

struct KnobUI {
  int param;
  double cx, cy, r;
  const char *label;
  int color;         // KnobColor
  int steps;         // -1 = continuo (240 deg), >=2 = detentes
};

// Ley del puntero (misma que knobAngleCont del Neve 1073, docs ESPEC §1):
// ángulo en grados medido DESDE "arriba" en sentido horario:
//   min -> 60° (las 2h), centro -> 180° (las 6h), max -> 300° (las 10h).
// Barrido total 240° por la parte INFERIOR, hueco arriba.
static inline double knobAngleCont(double v, double mn, double mx) {
  double n = (v - mn) / (mx - mn);
  if (n < 0) n = 0; if (n > 1) n = 1;
  return 60.0 + 240.0 * n;
}

// Rejilla provisional F0: panel 1 = 3 columnas x 8 filas; panel 2 = 2x7;
// panel 3 = 2 columnas bajo el medidor. F4 pondrá el frontal definitivo.
#define KCOL(p, c) ((p) * PANEL_W + 24.0 + (c) * 44.0)     // 3 col: 24/68/112
#define KC2(p, c)  ((p) * PANEL_W + 34.0 + (c) * 68.0)    // 2 col: 34/102
#define KROW(i) (64.0 + (i) * 58.0)
#define KROW2(i) (70.0 + (i) * 64.0)

static const KnobUI KNOBS[40] = {
  // ---- panel 1: ENTRADA + FILTROS + DINÁMICA (params 0..21) ---------------
  { P_TRIM,      KCOL(0, 0), KROW(0), 12, "TRIM",     KC_GRAY,  -1 },
  { P_DRIVE,     KCOL(0, 1), KROW(0), 12, "DRIVE",    KC_RED,   -1 },
  { P_HPF,       KCOL(0, 2), KROW(0), 12, "HPF",      KC_GRAY,  -1 },
  { P_LPF,       KCOL(0, 0), KROW(1), 12, "LPF",      KC_GRAY,  -1 },
  { P_RATIO,     KCOL(0, 1), KROW(1), 12, "RATIO",    KC_GRAY,  -1 },
  { P_CMP_THR,   KCOL(0, 2), KROW(1), 12, "THR",      KC_GRAY,  -1 },
  { P_CMP_REL,   KCOL(0, 0), KROW(2), 12, "RELEASE",  KC_GRAY,  -1 },
  { P_EXP_RANGE, KCOL(0, 1), KROW(2), 12, "RANGE",    KC_GREEN, -1 },
  { P_EXP_THR,   KCOL(0, 2), KROW(2), 12, "EXP THR",  KC_GREEN, -1 },
  { P_EXP_REL,   KCOL(0, 0), KROW(3), 12, "EXP REL",  KC_GREEN, -1 },
  { P_DRIVE_ON,  KCOL(0, 1), KROW(3), 10, "DRV ON",   KC_WHITE,  2 },
  { P_DYN_IN,    KCOL(0, 2), KROW(3), 10, "DYN IN",   KC_WHITE,  2 },
  { P_CMP_IN,    KCOL(0, 0), KROW(4), 10, "CMP IN",   KC_WHITE,  2 },
  { P_EXP_IN,    KCOL(0, 1), KROW(4), 10, "EXP IN",   KC_WHITE,  2 },
  { P_CMP_FATK,  KCOL(0, 2), KROW(4), 10, "F.ATK",    KC_WHITE,  2 },
  { P_EXP_MODE,  KCOL(0, 0), KROW(5), 10, "GATE/EXP", KC_GREEN,  2 },
  { P_EXP_FATK,  KCOL(0, 1), KROW(5), 10, "F.ATK E",  KC_GREEN,  2 },
  { P_DYN_TO,    KCOL(0, 2), KROW(5), 11, "DYN TO",   KC_WHITE,  3 },
  { P_FLT_IN,    KCOL(0, 0), KROW(6), 10, "FLT IN",   KC_WHITE,  2 },
  { P_FLT_SC,    KCOL(0, 1), KROW(6), 10, "FLT SC",   KC_WHITE,  2 },
  { P_EQ_PRE,    KCOL(0, 2), KROW(6), 10, "EQ PRE",   KC_WHITE,  2 },
  { P_EQ_SC,     KCOL(0, 0), KROW(7), 10, "EQ SC",    KC_WHITE,  2 },
  // ---- panel 2: EQUALISER '242 (params 18, 23..34) -------------------------
  { P_EQ_IN,     KC2(1, 0), KROW2(0), 10, "EQ IN",    KC_WHITE,  2 },
  { P_HF_GAIN,   KC2(1, 1), KROW2(0), 13, "HF GAIN",  KC_RED,   -1 },
  { P_HF_FREQ,   KC2(1, 0), KROW2(1), 13, "HF FREQ",  KC_RED,   -1 },
  { P_HF_BELL,   KC2(1, 1), KROW2(1), 10, "HF BELL",  KC_WHITE,  2 },
  { P_HMF_GAIN,  KC2(1, 0), KROW2(2), 13, "HMF GAIN", KC_GREEN, -1 },
  { P_HMF_FREQ,  KC2(1, 1), KROW2(2), 13, "HMF FREQ", KC_GREEN, -1 },
  { P_HMF_Q,     KC2(1, 0), KROW2(3), 12, "HMF Q",    KC_GREEN, -1 },
  { P_LMF_GAIN,  KC2(1, 1), KROW2(3), 13, "LMF GAIN", KC_BLUE,  -1 },
  { P_LMF_FREQ,  KC2(1, 0), KROW2(4), 13, "LMF FREQ", KC_BLUE,  -1 },
  { P_LMF_Q,     KC2(1, 1), KROW2(4), 12, "LMF Q",    KC_BLUE,  -1 },
  { P_LF_GAIN,   KC2(1, 0), KROW2(5), 13, "LF GAIN",  KC_BLACK, -1 },
  { P_LF_FREQ,   KC2(1, 1), KROW2(5), 13, "LF FREQ",  KC_BLACK, -1 },
  { P_LF_BELL,   KC2(1, 0), KROW2(6), 10, "LF BELL",  KC_WHITE,  2 },
  // ---- panel 3: SALIDA / GLOBAL (params 35..39) ----------------------------
  { P_OUT_FADER, KC2(2, 0), KROW2(2), 14, "OUT",      KC_WHITE, -1 },
  { P_POLARITY,  KC2(2, 1), KROW2(2), 10, "PHASE",    KC_WHITE,  2 },
  { P_LINK,      KC2(2, 0), KROW2(3), 10, "LINK",     KC_WHITE,  2 },
  { P_POWER,     KC2(2, 1), KROW2(3), 10, "IN",       KC_WHITE,  2 },
  { P_OS,        KC2(2, 0), KROW2(4), 10, "OS x4",    KC_WHITE,  2 },
};
static const int N_KNOBS = 40;

// Logo del panel 3: "APOLO" (clic = OS x4) + "XXL 4k E"
static const double LOGO_X = 2 * PANEL_W + 68.0;
static const double LOGO_Y = 30.0;
static const double LOGO_HW = 30.0, LOGO_HH = 11.0;
