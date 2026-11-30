// probe_toggles — CLICKS al activar/desactivar BOTONES (polaridad, EQ IN, DYN IN, ruteo...).
//
// Queja del usuario (sesion 6): al activar y desactivar repetidamente el boton de
// INVERSION DE POLARIDAD/FASE con una senoide sonando se oye un CLICK.  Causa: la
// inversion se aplica como `if (invert) g = -g`, es decir se GIRA EL SIGNO en mitad de un
// ciclo -> salto instantaneo de hasta 2x la amplitud instantanea.
//
// Metrica de CLICK (distinta de la del POP de probe_eq_pop, que mira el PEAK): un click es
// un SALTO brusco entre muestras consecutivas.  Se compara el salto maximo en la ventana
// del cambio contra el SALTO NATURAL de la senal en regimen estacionario (su slew), en dB.
// Una senoide de 100 Hz a 0.7 con 48 kHz tiene un slew natural de ~0.009 por muestra; girar
// la fase a mitad de ciclo da saltos de ~1.4 -> +45 dB por encima del slew: oible y claro.
// Se mira tambien el peak contra los regimenes, para los botones que cambian el nivel.
//
// A/B: XXL_POL_XFADE / XXL_EQ_XFADE / XXL_DYN_XFADE (0 = comportamiento duro, el viejo).
#include "dsp.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <algorithm>

static int fails = 0;
static void CHECK(bool ok, const char *msg, double got, double want, double tol) {
  printf("  %s : %-54s got=%8.2f want=%8.2f (tol %.2f)\n", ok ? "ok  " : "FALLO",
         msg, got, want, tol);
  if (!ok) fails = 1;
}

static const double SR = 48000.0;
static const int N = 64;

struct Res { double peak = 0, jump = 0; };

// Pasa una senal continua (fase que avanza siempre) y mide peak + salto entre muestras.
// flipBand: parametro que se cambia en el bloque flipAt (-1 = ninguno).
static Res run(XxlDSP &dsp, const double vIn[P_NPARAMS], int blocks, int flipBand,
               double flipTo, int flipAt, int winFrom, int winTo) {
  Res r;
  double v[P_NPARAMS];
  for (int i = 0; i < P_NPARAMS; ++i) v[i] = vIn[i];
  std::vector<double> L(N), R(N), o0(N), o1(N);
  static double ph = 0;
  double prev = 0;
  for (int b = 0; b < blocks; ++b) {
    if (b == flipAt) { v[flipBand] = flipTo; dsp.refresh(v); }
    for (int i = 0; i < N; ++i) {
      double t = (ph++) / SR;
      double sg = 0.7 * sin(2 * M_PI * 100.0 * t);      // senoide grave y continua
      L[i] = sg; R[i] = sg;
    }
    double *ins[2] = { L.data(), R.data() };
    double *outs[2] = { o0.data(), o1.data() };
    dsp.process(ins, outs, N);
    // Medimos SOLO dentro de la ventana: fuera de ella se colarian los transitorios de
    // arranque de la corrida (filtros entrando cruzados, comp atacando, DC-blocker
    // asentando) y eso no es un click.
    bool inWin = (b >= winFrom && b < winTo);
    if (!inWin) { prev = o0[N - 1]; continue; }
    for (int i = 0; i < N; ++i) {
      double j = fabs(o0[i] - (i ? o0[i - 1] : prev));
      r.jump = std::max(r.jump, j);
      r.peak = std::max(r.peak, std::fabs(o0[i]));
    }
    prev = o0[N - 1];
  }
  return r;
}

int main() {
  printf("== probe_toggles :: clicks al conmutar botones (senoide 100 Hz continua) ==\n");
  printf("   XXL_POL_XFADE=%s XXL_EQ_XFADE=%s XXL_DYN_XFADE=%s\n",
         getenv("XXL_POL_XFADE") ? getenv("XXL_POL_XFADE") : "(def)",
         getenv("XXL_EQ_XFADE") ? getenv("XXL_EQ_XFADE") : "(def)",
         getenv("XXL_DYN_XFADE") ? getenv("XXL_DYN_XFADE") : "(def)");

  double base[P_NPARAMS];
  for (int i = 0; i < P_NPARAMS; ++i) base[i] = PARAM_DEFS[i].def;
  base[P_LINK] = 1;

  struct Case { const char *name; int band; double a, b; };
  // Cada caso: se pasa del valor `a` al valor `b` con la senal sonando.
  Case cases[] = {
    { "POLARIDAD off -> on (inversion de fase)",  P_POLARITY, 0, 1 },
    { "POLARIDAD on -> off",                      P_POLARITY, 1, 0 },
    { "EQ IN on -> off (con estante LF +15)",     P_EQ_IN,    1, 0 },
    { "EQ IN off -> on (con estante LF +15)",     P_EQ_IN,    0, 1 },
    { "DYN IN on -> off (comp con make-up)",      P_DYN_IN,   1, 0 },
    { "DYN IN off -> on (comp con make-up)",      P_DYN_IN,   0, 1 },
    { "GATE <-> EXPANDER (EXP_MODE)",             P_EXP_MODE, 0, 1 },
    { "TO INPUT (filtros al IN) off -> on",       P_FLT_IN,   0, 1 },
    { "TO INPUT on -> off",                       P_FLT_IN,   1, 0 },
    { "PRE DYN off -> on (EQ antes de dinamica)", P_EQ_PRE,   0, 1 },
    { "DYN TO 0 -> 1 (E post-EQ)",                P_DYN_TO,   0, 1 },
    { "EQ al SC (EQ SC) off -> on",               P_EQ_SC,    0, 1 },
    { "FLT al SC (FLT SC) off -> on",             P_FLT_SC,   0, 1 },
    { "DRIVE 0 -> 0.9 (pote subido en caliente)", P_DRIVE,    0, 0.9 },
    { "OS x4 -> x1 (P_OS, DRIVE 0.9 en caliente)", P_OS,      1, 0 },
    { "OS x1 -> x4 (P_OS, DRIVE 0.9 en caliente)", P_OS,      0, 1 },
  };

  for (Case &c : cases) {
    // Configuracion base: la que hace el caso sangrante (EQ con ganancia, comp con MK,
    // filtros puestos) para que el boton tenga que cambiar de verdad el sonido.
    double v[P_NPARAMS];
    for (int i = 0; i < P_NPARAMS; ++i) v[i] = base[i];
    v[P_EQ_IN] = 1; v[P_LF_GAIN] = 15; v[P_LF_FREQ] = 116; v[P_LF_BELL] = 0;
    v[P_HPF] = 0.5; v[P_LPF] = 0.5;                 // filtros puestos (cutoffs intermedios)
    v[P_RATIO] = 4; v[P_CMP_THR] = -24; v[P_CMP_REL] = 0.2;
    v[P_EXP_THR] = -34; v[P_EXP_RANGE] = 20;
    if (c.band == P_OS) v[P_DRIVE] = 0.9;   // el OS solo afecta al DRIVE: sin pote no hay nada que conmutar
    v[c.band] = c.a;

    // (1) regimen estacionario con A -> slew natural y peak
    XxlDSP a; a.setSampleRate(SR); a.reset(); a.refresh(v);
    Res stA = run(a, v, 40, -1, 0, -999, 20, 40);   // 20 bloques (26 ms) de asentamiento

    // (2) regimen estacionario con B
    double vB[P_NPARAMS];
    for (int i = 0; i < P_NPARAMS; ++i) vB[i] = v[i];
    vB[c.band] = c.b;
    XxlDSP b2; b2.setSampleRate(SR); b2.reset(); b2.refresh(vB);
    Res stB = run(b2, vB, 40, -1, 0, -999, 20, 40);

    // (3) conmutacion en caliente en el bloque 20 (ventana 20..24)
    XxlDSP t; t.setSampleRate(SR); t.reset(); t.refresh(v);
    Res sw = run(t, v, 40, c.band, c.b, 20, 20, 24);  // ventana del cambio (4 bloques)

    double refJump = std::max(stA.jump, stB.jump);
    double clickDb = 20 * log10(std::max(sw.jump, 1e-15) / std::max(refJump, 1e-15));
    double refPk = std::max(stA.peak, stB.peak);
    double overDb = 20 * log10(std::max(sw.peak, 1e-15) / std::max(refPk, 1e-15));
    printf("\n  %s\n    slew natural=%.5f   salto al conmutar=%.5f   CLICK %+6.1f dB   "
           "peak regimen=%.4f  al conmutar=%.4f  (%+5.1f dB)\n",
           c.name, refJump, sw.jump, clickDb, refPk, sw.peak, overDb);
    CHECK(clickDb <= 6.0, "sin CLICK: el salto al conmutar <= 6 dB sobre el slew", clickDb, 0, 6);
    CHECK(overDb <= 6.0, "sin POP: el peak al conmutar <= 6 dB sobre el regimen", overDb, 0, 6);
  }

  printf(fails ? "\nprobe_toggles: HAY FALLOS\n" : "\nprobe_toggles: TODO OK\n");
  return fails;
}
