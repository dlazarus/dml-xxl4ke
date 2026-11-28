// probe_dyn_curve — ley de transferencia del compresor E (ESPEC §7/§10):
// GR = (1-1/R)·over-easy(level-thr) con rodilla W=6 dB; ratio→20 = limitador.
// Mide la salida en regimen y deduce GR = mk + in - out.
#include "dsp.h"
#include <cstdio>
#include <cmath>

static int fails = 0;
static void CHECK(bool ok, const char *msg, double got, double want, double tol) {
  printf("  %s : %-52s got=%8.2f want=%8.2f (tol %.2f)\n", ok ? "ok  " : "FALLO",
         msg, got, want, tol);
  if (!ok) fails = 1;
}

// GR en regimen con senoidal a levelDb (dBFS), thr dado, ratio dado
static double steadyGr(double levelDb, double thr, double ratio, double rel = 0.5) {
  const double sr = 44100;
  XxlDSP dsp; dsp.setSampleRate(sr); dsp.reset();
  double pv[P_NPARAMS];
  for (int i = 0; i < P_NPARAMS; ++i) pv[i] = PARAM_DEFS[i].def;
  pv[P_DYN_IN] = 1; pv[P_CMP_THR] = thr; pv[P_RATIO] = ratio;   // DYN_IN = comp+gate
  pv[P_CMP_REL] = rel; pv[P_CMP_FATK] = 1;
  dsp.refresh(pv);
  const int N = 512;
  static double in[N], oL[N], oR[N];
  double phase = 0, amp = pow(10.0, levelDb / 20.0);
  double *ins[2] = {in, in}; double *outs[2] = {oL, oR};
  double s = 0; int blocks = 60;
  for (int k = 0; k < blocks; ++k) {
    for (int i = 0; i < N; ++i) in[i] = amp * sin(2 * M_PI * 1000.0 * (phase++) / sr);
    dsp.process(ins, outs, N);
    if (k >= 8) { for (int i = 0; i < N; ++i) s += oL[i] * oL[i]; }
  }
  // comparar RMS con RMS: la entrada de nivel levelDb (pico) tiene RMS =
  // levelDb - 3.01 dB
  double outDb = 20 * log10(sqrt(s / (double)((blocks - 8) * N)));
  double mk = makeupFromThr(thr);
  return mk + (levelDb - 3.0103) - outDb;   // GR aplicada
}

int main() {
  printf("== probe_dyn_curve :: GR vs umbral/ratio (over-easy W=6) ==\n");

  // senal -3 dBFS, thr -10 (x=+7, fuera de rodilla): GR pedida = (1-1/R)*7
  double L = -3, thr = -10;
  struct { double R; double want; } T[] = {
    {1, 0}, {2, 3.5}, {4, 5.25}, {10, 6.3}, {20, 6.65}
  };
  for (auto &t : T) {
    double gr = steadyGr(L, thr, t.R);
    char msg[80]; snprintf(msg, sizeof msg, "GR con ratio %g:1 (x=+7 dB)", t.R);
    CHECK(std::fabs(gr - t.want) < 0.6, msg, gr, t.want, 0.6);
  }

  // rodilla: x=0 (thr=L) -> GR = 0.5*(0+W/2)^2/(2W)= (1-1/2)*3 = 1.5 con R=2?
  // f(0)=(0+3)^2/12=0.75 ; GR=0.5*0.75=0.375
  {
    double gr = steadyGr(-3, -3, 2);
    CHECK(std::fabs(gr - 0.375) < 0.3, "rodilla: x=0 ratio 2 -> GR ~0.38 (over-easy)",
          gr, 0.375, 0.3);
  }
  // por debajo de la rodilla: x=-4 -> GR=0  (x = level - thr; thr = L+4 = +1)
  {
    double gr = steadyGr(-3, +1, 2);   // x = -3 - 1 = -4 < -W/2
    CHECK(std::fabs(gr) < 0.3, "bajo rodilla (x=-4): GR=0", gr, 0, 0.3);
  }
  // limitador: ratio 20, senal 14 dBFS por encima del thr +0: salida ~ thr+mk
  {
    double gr = steadyGr(14, 0, 20);
    double want = 0.95 * 14;   // (1-1/20)*x (x=14 fuera de rodilla)
    CHECK(std::fabs(gr - want) < 1.0, "limitador R=20: GR ~ 0.95*x", gr, want, 1.0);
  }

  printf(fails ? "\nprobe_dyn_curve: HAY FALLOS\n" : "\nprobe_dyn_curve: TODO OK\n");
  return fails;
}
