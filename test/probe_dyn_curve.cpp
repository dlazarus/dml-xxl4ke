// probe_dyn_curve — ley de transferencia del compresor E (ESPEC §7/§10):
// GR = (1-1/R)·over-easy(level-thr) con rodilla W=6 dB; ratio→20 = limitador.
// Mide la salida en regimen y deduce GR = mk + in - out.
#include "dsp.h"
#include <cstdio>
#include <cmath>
#include <cstring>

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

  // ---- alineacion 0 dB VU = -18 dBFS (sesion 4) ----------------------------
  // El pote sigue guardando dBFS (asi toda la ley anterior sigue intacta), pero la
  // serigrafia y el texto del host dan VU. Y, sobre todo, el umbral efectivo queda
  // 18 dB antes: con el dial en "0" una pista de nivel normal ya comprime, que era
  // la queja del usuario ("cuesta que empiece a comprimir pistas algo bajas").
  {
    char b1[64], b2[64];
    paramToText(P_CMP_THR, -18.0, b1, sizeof b1);
    paramToText(P_EXP_THR, -18.0, b2, sizeof b2);
    CHECK(std::strcmp(b1, "+0.0 dB VU") == 0 && std::strcmp(b2, "+0.0 dB VU") == 0,
          "texto del host: -18 dBFS se lee \"+0.0 dB VU\" (comp y gate)",
          (b1[0] == '+' ? 1.0 : 0.0), 1.0, 0.01);
    CHECK(std::fabs(PARAM_DEFS[P_CMP_THR].min + 38.0) < 1e-9 &&
          std::fabs(PARAM_DEFS[P_CMP_THR].max + 8.0) < 1e-9,
          "rango del pote de umbral: -38..-8 dBFS = -20..+10 VU",
          PARAM_DEFS[P_CMP_THR].max, -8.0, 1e-9);

    // Senal de nivel "normal" (senoidal con pico -9 dBFS -> RMS -12 dBFS):
    double gr0  = steadyGr(-9.0, -18.0, 4.0);                        // dial  0 VU
    double grHi = steadyGr(-9.0, PARAM_DEFS[P_CMP_THR].max, 4.0);    // dial arriba
    CHECK(gr0 > 2.0, "0 VU: una pista con RMS -12 dBFS comprimimos", gr0, 3.0, 6.0);
    // con el dial arriba (-8 dBFS) la senal cae 4 dB bajo el umbral: dentro de la
    // rodilla over-easy (W=6) queda un resto minimo, no compresion de verdad
    CHECK(grHi < 0.6, "dial al maximo (+10 VU = -8 dBFS): esa pista casi no comprime",
          grHi, 0.3, 0.6);

    // Gate con el mismo criterio: dial 0 VU = -18 dBFS
    {
      const double sr2 = 44100.0; const int N2 = 256;
      static double i2[N2], o2[N2], o3[N2];
      double *ins2[2] = { i2, i2 }; double *outs2[2] = { o2, o3 };
      XxlDSP g; g.setSampleRate(sr2); g.reset();
      double pv2[P_NPARAMS];
      for (int i = 0; i < P_NPARAMS; ++i) pv2[i] = PARAM_DEFS[i].def;
      pv2[P_DYN_IN] = 1; pv2[P_CMP_THR] = PARAM_DEFS[P_CMP_THR].max;  // comp fuera de juego
      pv2[P_EXP_MODE] = 0; pv2[P_EXP_THR] = -18.0;                    // GATE, umbral 0 VU
      pv2[P_EXP_RANGE] = 20.0; pv2[P_EXP_REL] = 0.05; pv2[P_EXP_FATK] = 1;
      g.refresh(pv2);
      auto rmsDb = [&](double amp) {
        double ph = 0.0, acc = 0.0; int nb = 0;
        for (int k = 0; k < 80; ++k) {
          for (int i = 0; i < N2; ++i) i2[i] = amp * sin(2 * M_PI * 997.0 * (ph++) / sr2);
          g.process(ins2, outs2, N2);
          if (k >= 10) { for (int i = 0; i < N2; ++i) acc += o2[i] * o2[i]; ++nb; }
        }
        return 20.0 * log10(sqrt(acc / (double)(nb * N2)) + 1e-12);
      };
      // OJO: rmsDb mide RMS de la senoidal; una senoidal de PICO -12 dBFS tiene
      // RMS -15.01 dBFS (-3.01 dB). El gate abierto no debe tocarla.
      double loud = rmsDb(pow(10.0, -12.0 / 20.0));     // pico -12 -> RMS -15.0
      double soft = rmsDb(pow(10.0, -32.0 / 20.0));     // pico -32 -> RMS -35.0
      CHECK(std::fabs(loud + 15.01) < 1.0, "gate 0 VU: senal por encima pasa SIN tocarla",
            loud, -15.01, 1.0);
      // RMS de entrada -35.01; con la puerta cerrada y RANGE 20 -> ~-55 dBFS
      CHECK(soft < -48.0, "gate 0 VU: senal 17 dB bajo el umbral se cierra (RANGE 20)",
            soft, -55.0, 7.0);
    }
  }

  printf(fails ? "\nprobe_dyn_curve: HAY FALLOS\n" : "\nprobe_dyn_curve: TODO OK\n");
  return fails;
}
