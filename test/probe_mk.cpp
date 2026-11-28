// probe_mk — make-up estático ligado al umbral (ESPEC §6, CIRCUITO §11.3).
// Ley: mk = 15*(10-thr)/30 ; thr +10 -> 0 dB ; thr -20 -> +15 dB.
// Propiedad del diseño k=0.5 + ratio 2: para una senoidal al nivel de
// referencia (+10 dBFS) la salida debe quedar CONSTANTE al barrer el umbral.
#include "dsp.h"
#include <cstdio>
#include <cmath>
#include <initializer_list>

static int fails = 0;
static void CHECK(bool ok, const char *msg, double got, double want, double tol) {
  printf("  %s : %-52s got=%8.2f want=%8.2f (tol %.2f)\n", ok ? "ok  " : "FALLO",
         msg, got, want, tol);
  if (!ok) fails = 1;
}

static double runRms(XxlDSP &dsp, double amp, int blocks) {
  const int N = 512;
  static double in[N], oL[N], oR[N];
  double phase = 0;
  double *ins[2] = {in, in};
  double *outs[2] = {oL, oR};
  double s = 0;
  for (int k = 0; k < blocks; ++k) {
    for (int i = 0; i < N; ++i) in[i] = amp * sin(2 * M_PI * 1000.0 * (phase++) / 44100.0);
    dsp.process(ins, outs, N);
    if (k >= 6) { for (int i = 0; i < N; ++i) s += oL[i] * oL[i]; }
  }
  return sqrt(s / (double)((blocks - 6) * N));
}

int main() {
  const double sr = 44100;
  printf("== probe_mk :: make-up 0..+15 dB ligado al umbral ==\n");

  double pv[P_NPARAMS];
  auto base = [&]() {
    for (int i = 0; i < P_NPARAMS; ++i) pv[i] = PARAM_DEFS[i].def;
    pv[P_DYN_IN] = 1; pv[P_CMP_IN] = 1; pv[P_RATIO] = 2;
  };

  // mk directo: senal MUY baja (-40 dBFS => GR=0) -> salida = in + mk
  {
    for (double thr : {10.0, 0.0, -20.0}) {
      XxlDSP dsp; dsp.setSampleRate(sr); dsp.reset();
      base(); pv[P_CMP_THR] = thr; dsp.refresh(pv);
      double rOut = runRms(dsp, 0.01, 40);           // senal -40 dBFS
      double inRms = 0.01 / sqrt(2.0);
      double gain = 20 * log10(rOut / inRms);
      double wantMk = 15.0 * (10.0 - thr) / 30.0;
      char msg[80]; snprintf(msg, sizeof msg, "thr %+5.1f dB: GR=0 -> salida = mk", thr);
      CHECK(std::fabs(gain - wantMk) < 0.5, msg, gain, wantMk, 0.5);
    }
  }

  // barrido de umbral con senal al nivel de referencia (+10 dBFS):
  // la salida debe variar <= +-2 dB en TODO el barrido (ratio 2, k=0.5)
  {
    double first = 0, worst = 0;
    for (double thr = 10.0; thr >= -20.001; thr -= 2.5) {
      XxlDSP dsp; dsp.setSampleRate(sr); dsp.reset();
      base(); pv[P_CMP_THR] = thr; dsp.refresh(pv);
      double rOut = runRms(dsp, 3.1622776601683795, 60);   // +10 dBFS
      double outDb = 20 * log10(rOut);
      if (thr == 10.0) first = outDb;
      worst = std::max(worst, std::fabs(outDb - first));
    }
    CHECK(worst < 2.0, "senal +10 dBFS: variacion de salida <= 2 dB al barrer thr",
          worst, 0, 2.0);
  }

  // mk(0) = 5 dB exactos (constante interna)
  {
    XxlDSP dsp; dsp.setSampleRate(sr); dsp.reset();
    base(); pv[P_CMP_THR] = 0; dsp.refresh(pv);
    CHECK(std::fabs(dsp.makeupDb - 5.0) < 1e-9, "makeupDb(thr 0) = 5.00", dsp.makeupDb, 5, 0.01);
  }

  printf(fails ? "\nprobe_mk: HAY FALLOS\n" : "\nprobe_mk: TODO OK\n");
  return fails;
}
