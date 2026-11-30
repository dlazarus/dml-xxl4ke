// probe_link — LINK "el dominante gana" (ESPEC §5; en el 82E10 los diodos
// hacen OR de las tensiones de control). Transitorio solo en L: con LINK, R
// recibe la misma GR que L; sin LINK, R no se entera.
#include "dsp.h"
#include <cstdio>
#include <cmath>

static int fails = 0;
static void CHECK(bool ok, const char *msg, double got, double want, double tol) {
  printf("  %s : %-52s got=%8.2f want=%8.2f (tol %.2f)\n", ok ? "ok  " : "FALLO",
         msg, got, want, tol);
  if (!ok) fails = 1;
}

static void run(double linkOn, double &grL, double &grR) {
  const double sr = 44100; const int N = 512;
  static double iL[N], iR[N], oL[N], oR[N];
  XxlDSP dsp; dsp.setSampleRate(sr); dsp.reset();
  double pv[P_NPARAMS];
  for (int i = 0; i < P_NPARAMS; ++i) pv[i] = PARAM_DEFS[i].def;
  pv[P_DYN_IN] = 1; pv[P_CMP_THR] = -10; pv[P_RATIO] = 4;   // DYN_IN = comp+gate
  pv[P_CMP_FATK] = 1; pv[P_LINK] = linkOn;
  dsp.refresh(pv);
  double *ins[2] = {iL, iR}; double *outs[2] = {oL, oR};
  double phase = 0;
  double ampL = pow(10.0, -3.0 / 20.0);     // -3 dBFS (x = +7: comprime)
  double ampR = pow(10.0, -20.0 / 20.0);    // -20 dBFS (x = -10: no comprime solo)
  for (int k = 0; k < 60; ++k) {
    for (int i = 0; i < N; ++i) {
      iL[i] = ampL * sin(2 * M_PI * 1000.0 * phase / sr);
      iR[i] = ampR * sin(2 * M_PI * 1000.0 * phase / sr);
      phase += 1;
    }
    dsp.process(ins, outs, N);
  }
  // GR APLICADA por canal (el link manda la tension del dominante al VCA de
  // ambos): se mide por niveles de salida, no por el envoltorio local
  double rmsL = 0, rmsR = 0;
  for (int i = 0; i < N; ++i) { rmsL += oL[i] * oL[i]; rmsR += oR[i] * oR[i]; }
  double mk = makeupFromThr(-10, 4);        // pv[P_RATIO] = 4 en base()
  grL = mk + (-3.0 - 3.0103) - 20 * log10(sqrt(rmsL / N));
  grR = mk + (-20.0 - 3.0103) - 20 * log10(sqrt(rmsR / N));
}

int main() {
  printf("== probe_link :: LINK dominante / off independiente ==\n");
  double grL, grR;
  run(1, grL, grR);
  printf("       LINK on : GR_L=%.2f GR_R=%.2f\n", grL, grR);
  CHECK(grL > 4.0, "L comprime (transitorio fuerte): GR_L>4", grL, 5.25, 3);
  CHECK(std::fabs(grR - grL) < 0.3, "LINK on: GR_R = GR_L (dominante gana)", grR, grL, 0.3);
  run(0, grL, grR);
  printf("       LINK off: GR_L=%.2f GR_R=%.2f\n", grL, grR);
  CHECK(grR < 0.5, "LINK off: R no se entera (GR_R ~ 0)", grR, 0, 0.5);
  printf(fails ? "\nprobe_link: HAY FALLOS\n" : "\nprobe_link: TODO OK\n");
  return fails;
}
