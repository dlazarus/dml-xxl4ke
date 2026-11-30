// probe_mk — LEY DEL MAKE-UP AUTOMÁTICO (ESPEC §6, CIRCUITO §5, CALIBRACIÓN §35).
//
// Ley VIGENTE (opción B, 1-dic) — el make-up entra del UMBRAL **y del RATIO**:
//     mk = MK_FULL · ratioFac(ratio) · f_knee(ref − thr) / (ref − thr_lo)
//   ratioFac = 1 − 1/R (1,0 en la «∞» del dial)      f_knee = rodilla over-easy W=6 dB
//   ref      = nivel de referencia = 0 dB VU = −18 dBFS (A/B XXL_MK_REF_VU)
//   MK_FULL  = tope con el pote al fondo y ratio ∞ (5 dB por defecto; XXL_MK_FULL)
// Es, escalada, LA DEFINICIÓN del '4K E' (S9): «la referencia es el nivel en el que
// entrada y salida son iguales SOBRE LA CURVA DE GANANCIA del compresor».  Con
// MK_FULL=20 (K=1) sale el «steady output level» literal de S3/S4/S7.
//
// Fuentes (1-dic): S3/S4 «The THRESHOLD **and RATIO** controls also provide automatic
// make-up gain … maintaining a steady output level regardless of the amount of
// compression» · S7 Waves «calculated from the **Ratio and Threshold** settings» · S14
// Duality «in conjunction with the **Ratio setting**» · S4/S2/S6: con ratio 1:1 «the
// section is **inactive**» -> mk = 0.
//
// A/B: XXL_MK_LAW=0 = ley vieja (solo umbral, sesión 3): mk = MK_FULL·(hi−thr)/30.
#include "dsp.h"
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <initializer_list>

static int fails = 0;
static void CHECK(bool ok, const char *msg, double got, double want, double tol) {
  printf("  %s : %-52s got=%8.3f want=%8.3f (tol %.3g)\n", ok ? "ok  " : "FALLO",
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
  const double HI = PARAM_DEFS[P_CMP_THR].max, LO = PARAM_DEFS[P_CMP_THR].min;
  const double SPAN = HI - LO;                      // 30 dB de recorrido del pote
  const bool law = mkLawRatio();
  const double ref = mkRefDbfs();                   // -18 dBFS = 0 VU
  const double MSP = ref - LO;                      // span del mk (20 dB)
  const auto vu = [](double dbfs) { return dbfs + 18.0; };

  printf("== probe_mk :: make-up %s (MK_FULL=%.2f dB, ref %+.1f dBFS = %+.1f VU) ==\n",
         law ? "CON RATIO (ley 4K E)" : "SOLO UMBRAL (A/B XXL_MK_LAW=0)", full, ref, vu(ref));
  if (!law) printf("   modo LEGACY: mk = MK_FULL*(hi-thr)/30, sin RATIO\n");

  auto mkWant = [&](double thr, double R) {
    if (!law) { double m = full * (HI - thr) / SPAN; if (m < 0) m = 0; if (m > full) m = full;
                return m; }
    double f = cmpKneeF(ref - thr); if (f > MSP) f = MSP; if (f < 0) f = 0;
    double m = full * ratioFac(R) * f / MSP;
    if (m < 0) m = 0; if (m > full) m = full;
    return m;
  };

  double pv[P_NPARAMS];
  auto base = [&](double R) {
    for (int i = 0; i < P_NPARAMS; ++i) pv[i] = PARAM_DEFS[i].def;
    pv[P_DYN_IN] = 1; pv[P_RATIO] = R;              // DYN_IN mete compresor y gate a la vez
  };

  // ---- 1) mk analitico: matriz (umbral x ratio) ------------------------------
  {
    printf("\n   mk(dB) por umbral y ratio          %s\n", law ? "LEY CON RATIO" : "LEY VIEJA");
    const double Rs[] = { 1.0, 1.5, 2.0, 4.0, 20.0, PARAM_DEFS[P_RATIO].max };
    printf("   thr(VU)");
    for (double R : Rs) printf("  R=%-5.4g", R);
    printf("\n");
    for (double vuTh : { 10.0, 5.0, 0.0, -3.0, -10.0, -20.0 }) {
      double thr = vuTh - 18.0;
      printf("   %+6.1f", vuTh);
      for (double R : Rs) {
        double got = makeupFromThr(thr, R);
        printf("  %6.3f ", got);
      }
      printf("\n");
      for (double R : Rs) {
        double got = makeupFromThr(thr, R), want = mkWant(thr, R);
        char msg[96]; snprintf(msg, sizeof msg, "mk thr %+5.1f VU, R=%-4.4g", vuTh, R);
        CHECK(std::fabs(got - want) < 1e-9, msg, got, want, 1e-9);
      }
    }
    // con ratio 1:1 la sección está INACTIVA (S4/S2/S6) -> mk = 0 a cualquier umbral
    if (law) for (double vuTh : { 10.0, 0.0, -20.0 }) {
      double got = makeupFromThr(vuTh - 18.0, 1.0);
      char msg[96]; snprintf(msg, sizeof msg, "RATIO 1:1 -> mk = 0 (thr %+4.1f VU)", vuTh);
      CHECK(std::fabs(got) < 1e-12, msg, got, 0.0, 1e-9);
    }
    // saturación bajo el fondo del pote + monotonía con el umbral
    CHECK(std::fabs(makeupFromThr(LO - 2.0, PARAM_DEFS[P_RATIO].max) - mkWant(LO, PARAM_DEFS[P_RATIO].max)) < 1e-9,
          "mk saturado bajo el fondo del pote", makeupFromThr(LO - 2.0, PARAM_DEFS[P_RATIO].max),
          mkWant(LO, PARAM_DEFS[P_RATIO].max), 0.01);
    double prev = -1, worstMono = 0;
    for (double thr = HI; thr >= LO; thr -= 0.5) {
      double m = makeupFromThr(thr, 2.0);
      if (prev > -0.5 && m < prev - 1e-12) worstMono = prev - m;
      prev = m;
    }
    CHECK(worstMono == 0.0, "mk monotono NO decreciente al bajar el umbral", worstMono, 0.0, 1e-9);
  }

  // ---- 2) señal MUY baja (GR = 0): la salida sube exactamente mk -------------
  {
    for (double R : { 1.0, 2.0, PARAM_DEFS[P_RATIO].max }) {
      double thr = LO;                               // pote al fondo -> mk maximo
      XxlDSP dsp; dsp.setSampleRate(sr); dsp.reset();
      base(R); pv[P_CMP_THR] = thr; dsp.refresh(pv);
      double rOut = runRms(dsp, 0.001, 40);          // -60 dBFS: muy por debajo de todo
      double inRms = 0.001 / sqrt(2.0);
      double gain = 20 * log10(rOut / inRms);
      char msg[96]; snprintf(msg, sizeof msg, "senal -60 dBFS, R=%-4.4g: salida = mk", R);
      CHECK(std::fabs(gain - mkWant(thr, R)) < 0.5, msg, gain, mkWant(thr, R), 0.5);
    }
  }

  // ---- 3) EL PUNTO QUE VELO EL TITULAR: con RATIO 1:1 el umbral NO afecta -----
  {
    double a = 0, b = 0;
    for (int k = 0; k < 2; ++k) {
      double thr = k ? LO : HI;
      XxlDSP dsp; dsp.setSampleRate(sr); dsp.reset();
      base(1.0); pv[P_CMP_THR] = thr; dsp.refresh(pv);      // RATIO 1:1
      double out = 20 * log10(runRms(dsp, pow(10.0, -12.0 / 20.0), 60));
      if (!k) a = out; else b = out;
    }
    double d = b - a;
    double want = law ? 0.0 : full;                 // legacy: +5 dB de ganancia pura
    char msg[96]; snprintf(msg, sizeof msg,
                           "RATIO 1:1: barrer THR +10->-20 VU mueve %+.2f dB", d);
    CHECK(std::fabs(d - want) < (law ? 0.05 : 0.4), msg, d, want, law ? 0.05 : 0.4);
  }

  // ---- 4) barrido al NIVEL DE REFERENCIA: la compensación parcial prevista ----
  {
    const double R = 2.0;
    const double L = law ? ref : 10.0;              // en legacy se barría a +10 dBFS
    double first = 0, last = 0, prev = 0, worstMono = 0;
    printf("\n   barrido THR con senal en la referencia (%+.1f dBFS), R=%.3g\n", L, R);
    printf("   thr(VU)   mk(dB)   out(dBFS)  out-prev(dB)\n");
    for (double thr = HI; thr >= LO - 1e-9; thr -= SPAN / 12.0) {
      XxlDSP dsp; dsp.setSampleRate(sr); dsp.reset();
      base(R); pv[P_CMP_THR] = thr; dsp.refresh(pv);
      double outDb = 20 * log10(runRms(dsp, pow(10.0, L / 20.0), 60));
      if (thr > HI - 1e-9) { first = outDb; prev = outDb; }
      else worstMono = std::max(worstMono, outDb - prev);
      printf("   %+6.1f  %7.3f   %8.2f    %+8.2f\n", vu(thr), makeupFromThr(thr, R),
             outDb, outDb - prev);
      prev = outDb; last = outDb;
    }
    double drop = first - last;
    double wantDrop;
    if (law) {
      // out = L - rf*f*(1 - MK_FULL/MSP), f de 0 -> MSP  =>  caida = rf*(MSP - MK_FULL)
      wantDrop = ratioFac(R) * (MSP - full);
    } else {
      wantDrop = (1.0 - 1.0 / R - full / SPAN) * SPAN;
    }
    CHECK(worstMono < 0.6, "barrido THR: la salida no sube (monotona no creciente)",
          worstMono, 0, 0.6);
    CHECK(std::fabs(drop - wantDrop) < 1.5, "caida del barrido = compensacion prevista",
          drop, wantDrop, 1.5);
    // con K=1 (MK_FULL = span) la salida queda PRACTICAMENTE constante: es el
    // «steady output level» que prometen S3/S4/S7.  Se comprueba con MK_FULL=XXL.
    if (law && std::fabs(full - MSP) < 1e-9)
      CHECK(drop < 1.0, "K=1 (MK_FULL=span) -> salida constante al barrer (steady output)",
            drop, 0.0, 1.0);
  }

  printf(fails ? "\nprobe_mk: HAY FALLOS\n" : "\nprobe_mk: TODO OK\n");
  return fails;
}
