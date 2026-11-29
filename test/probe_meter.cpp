// probe_meter — medidor de NIVEL DE SALIDA (la tira LEVEL/dBFS que se mudó al
// panel 3 cuando las tiras de reducción se fueron bajo la tecla GATE/EXP).
// Comprueba: calibración del peak, regla de encendido de los LEDs (on = peak >=
// umbral, la misma que usa drawMeterLevel), decaimiento ~190 dB/s, puerta cerrada
// = tira apagada, y DRIVE al máximo con recorte.
#include "dsp.h"
#include "layout.h"
#include <cstdio>
#include <cmath>

static int fails = 0;
static void CHECK(bool ok, const char *msg, double got, double want, double tol) {
  printf("  %s : %-52s got=%8.2f want=%8.2f (tol %.2f)\n", ok ? "ok  " : "FALLO",
         msg, got, want, tol);
  if (!ok) fails = 1;
}

static double pv[P_NPARAMS];
static void base() {                       // cadena neutra: sin dinámica ni drive
  for (int i = 0; i < P_NPARAMS; ++i) pv[i] = PARAM_DEFS[i].def;
  pv[P_DYN_IN] = 0; pv[P_DRIVE] = 0; pv[P_TRIM] = 0;
  pv[P_OUT_FADER] = 0.0;      // el fader esta en dB: 0 = 0 dBFS (rango -80..+10)
}

// mismo criterio de encendido que drawMeterLevel() en gui.cpp
static int ledsOn(double pkDb) {
  int n = 0;
  for (int i = 0; i < N_OLEDS; ++i) if (pkDb >= OLED_THR[i]) ++n;
  return n;
}

int main() {
  const double sr = 44100.0; const int N = 64;
  printf("== probe_meter :: peak de salida (tira LEVEL, dBFS) ==\n");
  double in[N], oL[N], oR[N];
  double *ins[2] = { in, in }; double *outs[2] = { oL, oR };

  // ---- 1) seno a -12 dBFS -> la tira marca -12 ------------------------------
  XxlDSP dsp; dsp.setSampleRate(sr); dsp.reset(); base(); dsp.refresh(pv);
  CHECK(dsp.outPkDb() <= -139.0, "reset(): tira en suelo (-140 dB)", dsp.outPkDb(), -140.0, 1.0);
  double ph = 0.0, amp = pow(10.0, -12.0 / 20.0);
  for (int k = 0; k < 40; ++k) {                       // ~58 ms: de sobra para el ataque
    for (int i = 0; i < N; ++i) in[i] = amp * sin(2 * M_PI * 997.0 * (ph++) / sr);
    dsp.process(ins, outs, N);
  }
  CHECK(std::fabs(dsp.outPkDb() + 12.0) <= 0.6, "seno -12 dBFS -> peak -12 dBFS",
        dsp.outPkDb(), -12.0, 0.6);
  // Regla de encendido de la tira (on = peak >= umbral), con picos sinteticos
  // para que el empate exacto con un umbral no dependa del redondeo.
  CHECK(ledsOn(-140.0) == 0, "mapeo LEDs: -140 dB -> 0 encendidos", 0.0, 0.0, 0.01);
  CHECK(ledsOn(-25.0) == 1, "mapeo LEDs: -25 dB -> 1 (-30)", 1.0, 1.0, 0.01);
  CHECK(ledsOn(-12.0 + 0.05) == 4, "mapeo LEDs: -12 dB -> 4 (-12..-30)", 4.0, 4.0, 0.01);
  CHECK(ledsOn(-5.0) == 5, "mapeo LEDs: -5 dB -> 5 (-6..-30)", 5.0, 5.0, 0.01);
  CHECK(ledsOn(8.0) == 7, "mapeo LEDs: +8 dB -> 7 (toda la tira)", 7.0, 7.0, 0.01);

  // ---- 2) decaimiento: ~190 dB/s (0.9995/muestra a 44.1k) ------------------
  for (int k = 0; k < (int)(sr * 0.100 / N); ++k) {    // 100 ms de silencio
    for (int i = 0; i < N; ++i) in[i] = 0.0;
    dsp.process(ins, outs, N);
  }
  CHECK(std::fabs(dsp.outPkDb() + 31.2) <= 3.0, "tras 100 ms cae ~19 dB (-12 -> -31)",
        dsp.outPkDb(), -31.2, 3.0);
  for (int k = 0; k < (int)(sr * 0.900 / N); ++k) {    // 900 ms mas
    for (int i = 0; i < N; ++i) in[i] = 0.0;
    dsp.process(ins, outs, N);
  }
  CHECK(dsp.outPkDb() <= -60.0, "tras 1 s de silencio, tira apagada (<= -60 dB)",
        dsp.outPkDb(), -140.0, 80.0);
  CHECK(ledsOn(dsp.outPkDb()) == 0, "0 LEDs encendidos con silencio",
        (double)ledsOn(dsp.outPkDb()), 0.0, 0.01);

  // ---- 3) gate cerrado = tira apagada (mide SALIDA, no entrada) ------------
  {
    XxlDSP g; g.setSampleRate(sr); g.reset();
    base(); pv[P_DYN_IN] = 1; pv[P_CMP_THR] = 10.0;    // solo gate (CMP fuera de juego)
    pv[P_EXP_THR] = -20.0; pv[P_EXP_RANGE] = 40.0; pv[P_EXP_REL] = 0.1;
    g.refresh(pv);
    double p2 = 0.0, a2 = pow(10.0, -40.0 / 20.0);     // tono de -40 dBFS: bajo el umbral -20 y su hist. de 5 dB
    for (int k = 0; k < 200; ++k) {
      for (int i = 0; i < N; ++i) in[i] = a2 * sin(2 * M_PI * 997.0 * (p2++) / sr);
      g.process(ins, outs, N);
    }
    CHECK(g.outPkDb() <= -60.0, "gate cerrado (tono -30 dBFS) -> tira apagada",
          g.outPkDb(), -140.0, 80.0);
    // y con el gate abierto (tono alto) la tira vuelve a vivir
    double p3 = 0.0, a3 = pow(10.0, -6.0 / 20.0);
    for (int k = 0; k < 200; ++k) {
      for (int i = 0; i < N; ++i) in[i] = a3 * sin(2 * M_PI * 997.0 * (p3++) / sr);
      g.process(ins, outs, N);
    }
    CHECK(std::fabs(g.outPkDb() + 6.0) <= 1.5, "gate abierto (tono -6 > umbral -20) -> peak -6",
          g.outPkDb(), -6.0, 1.5);
  }

  // ---- 4) DRIVE al maximo con entrada caliente: recorte y OVL --------------
  {
    XxlDSP d; d.setSampleRate(sr); d.reset();
    // Sin DRIVE, trim +18 sobre 0 dBFS desborda la salida -> la tira al techo y
    // OVL encendido.  Con DRIVE al maximo el tanh limita MUY por debajo de 0 dBFS
    // (~ -11 dBFS), y eso es lo que se ve en la tira: honesto, no falso 0 dBFS.
    base(); pv[P_DRIVE] = 0.0; pv[P_TRIM] = 18.0; d.refresh(pv);
    double p4 = 0.0, a4 = 1.0;                         // entrada a 0 dBFS, trim +18
    for (int k = 0; k < 200; ++k) {
      for (int i = 0; i < N; ++i) in[i] = a4 * sin(2 * M_PI * 997.0 * (p4++) / sr);
      d.process(ins, outs, N);
    }
    CHECK(d.outPkDb() >= -0.5, "trim +18 sin DRIVE -> tira al techo (0 dBFS)",
          d.outPkDb(), 0.0, 0.5);
    CHECK(d.ovl, "LED OVL encendido con la salida desbordada", d.ovl ? 1.0 : 0.0, 1.0, 0.01);
    XxlDSP d2; d2.setSampleRate(sr); d2.reset();
    base(); pv[P_DRIVE] = 1.0; pv[P_TRIM] = 18.0; d2.refresh(pv);
    double p5 = 0.0;
    for (int k = 0; k < 200; ++k) {
      for (int i = 0; i < N; ++i) in[i] = a4 * sin(2 * M_PI * 997.0 * (p5++) / sr);
      d2.process(ins, outs, N);
    }
    // Techo del DRIVE segun el modelo (medido): zener+norm ~-21 dBFS, zener+phys ~0 dBFS
    // (el zener sostiene el pico en el techo, como el circuito), tanh ~-11 dBFS.
    double want = driveZener() ? (driveNormMap() ? -21.0 : 0.0) : -11.0;
    const char *lbl = driveZener()
        ? (driveNormMap() ? "DRIVE max: el zener (mapa norm) limita ~-21 dBFS"
                          : "DRIVE max: el zener (mapa phys) sostiene el techo ~0 dBFS")
        : "DRIVE max: el tanh limita ~-11 dBFS";
    CHECK(d2.outPkDb() <= want + 3.5 && d2.outPkDb() >= want - 3.5, lbl, d2.outPkDb(), want, 3.5);
  }

  printf("%s\n", fails ? "HAY FALLOS" : "TODO OK");
  return fails;
}
