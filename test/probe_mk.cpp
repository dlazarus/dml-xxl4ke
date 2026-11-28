// probe_mk — make-up estático ligado al umbral (ESPEC §6, CIRCUITO §11.3).
// Ley vigente: mk = MK_FULL_DB * (10 - thr) / 30, con MK_FULL_DB = mkFullDb()
// (5 dB por defecto; override por entorno XXL_MK_FULL para A/B por oído).
//   thr +10 -> 0 dB ; thr 0 -> MK_FULL/3 ; thr -20 -> MK_FULL dB.
// Con MK_FULL = 15 (k = 0.5) y RATIO 2 la salida era constante al barrer THR;
// con k < 0.5 la salida CAE (1-1/R-k)*30 dB en el barrido completo. El probe
// comprueba la ley, la linealidad y esa pendiente prevista.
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
  const double full = mkFullDb();
  printf("== probe_mk :: make-up 0..%+.1f dB ligado al umbral (XXL_MK_FULL para A/B) ==\n",
         full);

  double pv[P_NPARAMS];
  auto base = [&]() {
    for (int i = 0; i < P_NPARAMS; ++i) pv[i] = PARAM_DEFS[i].def;
    pv[P_DYN_IN] = 1; pv[P_RATIO] = 2;   // DYN_IN mete compresor y gate a la vez
  };

  // 1) mk directo: senal MUY baja (-40 dBFS => GR=0) -> salida = in + mk
  {
    for (double thr : {10.0, 0.0, -20.0}) {
      XxlDSP dsp; dsp.setSampleRate(sr); dsp.reset();
      base(); pv[P_CMP_THR] = thr; dsp.refresh(pv);
      double rOut = runRms(dsp, 0.01, 40);           // senal -40 dBFS
      double inRms = 0.01 / sqrt(2.0);
      double gain = 20 * log10(rOut / inRms);
      double wantMk = full * (10.0 - thr) / 30.0;
      char msg[80]; snprintf(msg, sizeof msg, "thr %+5.1f dB: GR=0 -> salida = mk", thr);
      CHECK(std::fabs(gain - wantMk) < 0.5, msg, gain, wantMk, 0.5);
    }
  }

  // 2) constantes de la ley: mk(+10)=0, mk(0)=full/3, mk(-20)=full
  {
    for (double thr : {10.0, 0.0, -20.0}) {
      double want = full * (10.0 - thr) / 30.0;
      double got = makeupFromThr(thr);
      char msg[80]; snprintf(msg, sizeof msg, "makeupFromThr(%+5.1f)", thr);
      CHECK(std::fabs(got - want) < 1e-9, msg, got, want, 1e-6);
    }
    CHECK(std::fabs(makeupFromThr(-40.0) - full) < 1e-9, "mk saturado bajo thr -20",
          makeupFromThr(-40.0), full, 0.01);
  }

  // 3) barrido de umbral con senal al nivel de referencia (+10 dBFS, RATIO 2):
  //    la ley prevista es out(thr) = 10 - (1-1/R-k)*(10-thr), k = full/30
  //    => monotona NO CRECIENTE y caida total (1-1/R-k)*30 = 15 - full dB.
  {
    double first = 0, last = 0, worstMono = 0, prev = 0;
    printf("\n  thr(dB)   mk(dB)   out(dBFS)   out-prev(dB)\n");
    for (double thr = 10.0; thr >= -20.001; thr -= 2.5) {
      XxlDSP dsp; dsp.setSampleRate(sr); dsp.reset();
      base(); pv[P_CMP_THR] = thr; dsp.refresh(pv);
      double rOut = runRms(dsp, 3.1622776601683795, 60);   // +10 dBFS RMS
      double outDb = 20 * log10(rOut);
      if (thr > 9.9) { first = outDb; prev = outDb; }
      else worstMono = std::max(worstMono, outDb - prev);  // subidas (deben ser ~0)
      printf("  %+6.1f  %7.2f   %9.2f   %+9.2f\n", thr, makeupFromThr(thr), outDb,
             outDb - prev);
      prev = outDb;
      last = outDb;
    }
    double drop = first - last;
    double wantDrop = (1.0 - 0.5 - full / 30.0) * 30.0;    // 15 - full
    printf("\n");
    CHECK(worstMono < 0.6, "barrido THR: la salida no sube (monotona no creciente)",
          worstMono, 0, 0.6);
    CHECK(std::fabs(drop - wantDrop) < 2.0, "barrido THR: caida = (1-1/R-k)*30 dB",
          drop, wantDrop, 2.0);
  }

  printf(fails ? "\nprobe_mk: HAY FALLOS\n" : "\nprobe_mk: TODO OK\n");
  return fails;
}
