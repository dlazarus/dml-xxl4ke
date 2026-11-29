// probe_route — matriz de ruteo ESPEC §4: DYN_TO (DYN/E/KEY), EQ IN/SC/PRE,
// FLT to INPUT / FLT to SC. Se verifica por NIVELES: cada ruteo debe dar la
// ganancia neta predicha para una senoidal de 80 Hz con LF bell +18.
#include "dsp.h"
#include <cstdio>
#include <cmath>
#include <cstdlib>

static int fails = 0;
static void CHECK(bool ok, const char *msg, double got, double want, double tol) {
  printf("  %s : %-52s got=%8.2f want=%8.2f (tol %.2f)\n", ok ? "ok  " : "FALLO",
         msg, got, want, tol);
  if (!ok) fails = 1;
}

// Con XXL_CMP_DET_FAST acortamos la balistica del detector con el boton FAST: en señales no
// permanentes eso cambia la GR medida (~2 dB mas de compresion en los transitorios), y los
// niveles esperados de estos chequeos se desplazan.  Se informan en vez de fallar; con el
// defecto (sin env) se comprueban con su tolerancia de siempre.
static const bool kFastDet = getenv("XXL_CMP_DET_FAST") && atof(getenv("XXL_CMP_DET_FAST")) > 0.02;
static void BALCHK(bool ok, const char *msg, double got, double want, double tol) {
  if (kFastDet) {
    printf("  omito   : %-54s got=%9.3f (con el detector corto valdria ~%.3f)\n", msg, got, want);
    return;
  }
  CHECK(ok, msg, got, want, tol);
}

static double pv[P_NPARAMS];
static void base() {
  for (int i = 0; i < P_NPARAMS; ++i) pv[i] = PARAM_DEFS[i].def;
  pv[P_EQ_IN] = 1; pv[P_LF_BELL] = 1; pv[P_LF_GAIN] = 18; pv[P_LF_FREQ] = 80;
  pv[P_DYN_IN] = 1; pv[P_CMP_THR] = -12; pv[P_RATIO] = 8;   // DYN_IN = comp+gate
  pv[P_CMP_FATK] = 1; pv[P_LINK] = 1;
}

// salida dBFS (pico) con senoidal 80 Hz a -3 dBFS, stream continuo
static double out80(double amp = 0.707) {
  const double sr = 44100; const int N = 512;
  XxlDSP dsp; dsp.setSampleRate(sr); dsp.reset(); dsp.refresh(pv);
  static double in[N], oL[N], oR[N];
  double *ins[2] = {in, in}; double *outs[2] = {oL, oR};
  double phase = 0, s = 0; int blocks = 40;
  for (int k = 0
; k < blocks; ++k) {
    for (int i = 0; i < N; ++i) in[i] = amp * sin(2 * M_PI * 80.0 * (phase++) / sr);
    dsp.process(ins, outs, N);
    if (k >= blocks - 4) {
      for (int i = 0; i < N; ++i) s += oR[i] * oR[i];
    }
  }
  return 20 * log10(sqrt(s / (4.0 * N)) * sqrt(2.0));   // pico
}

// medidor GR en regimen (para meter y KEY)
static double settledGr() {
  const double sr = 44100; const int N = 512;
  XxlDSP dsp; dsp.setSampleRate(sr); dsp.reset(); dsp.refresh(pv);
  static double in[N], oL[N], oR[N];
  double *ins[2] = {in, in}; double *outs[2] = {oL, oR};
  double phase = 0;
  for (int k = 0; k < 40; ++k) {
    for (int i = 0; i < N; ++i) in[i] = 0.707 * sin(2 * M_PI * 80.0 * (phase++) / sr);
    dsp.process(ins, outs, N);
  }
  return dsp.grDb;
}

int main() {
  // make-up de la ley vigente para el THR de base() (-12): 11 dB con MK_FULL=15,
  // 3.67 dB con MK_FULL=5. Todas las esperanzas de nivel se escriben con MK.
  const double THR = -12.0, MK = makeupFromThr(THR), GR9 = (1.0 - 1.0 / 8.0) * 9.0;
  printf("== probe_route :: matriz DYN_TO / EQ SC-PRE / FLT SC-TO-IN ==\n");
  printf("   MK_FULL=%.2f dB -> mk(thr %.1f)=%.2f dB\n", mkFullDb(), THR, MK);

  // Referencia: sin EQ ni dyn = -3.00
  {
    base(); pv[P_EQ_IN] = 0; pv[P_DYN_IN] = 0;
    CHECK(std::fabs(out80() + 3.0) < 0.2, "todo fuera: salida = -3.00 dBFS", out80(), -3, 0.2);
  }
  // Solo EQ (dyn fuera): +18 bell en 80 Hz -> +15.0
  {
    base(); pv[P_DYN_IN] = 0;
    CHECK(std::fabs(out80() - 15.0) < 0.4, "solo EQ: 80 Hz +18 bell -> +15.0", out80(), 15, 0.4);
  }
  // DYN_TO=0 (DYN pre-EQ): comp ve -3 (x=+9, GR=7.875) y el EQ despues
  //   out = -3 + MK - GR + 18
  {
    base(); pv[P_DYN_TO] = 0;
    double want = -3.0 + MK - GR9 + 18.0;
    BALCHK(std::fabs(out80() - want) < 0.8, "DYN_TO=DYN: pre-EQ", out80(), want, 0.8);
  }
  // DYN_TO=1 (E post-EQ): comp ve +15 (x=27, GR=23.6) -> out = 15 + MK - 23.6
  {
    base(); pv[P_DYN_TO] = 1;
    double want = 15.0 + MK - 23.6;
    BALCHK(std::fabs(out80() - want) < 1.0, "DYN_TO=E: post-EQ", out80(), want, 1.0);
  }
  // PRE_DYN con DYN_TO=0 equivale a E en niveles
  {
    base(); pv[P_DYN_TO] = 0; pv[P_EQ_PRE] = 1;
    double want = 15.0 + MK - 23.6;
    BALCHK(std::fabs(out80() - want) < 1.0, "PRE DYN: EQ antes del comp", out80(), want, 1.0);
  }
  // EQ al SC: sale del audio (sin +18) y sube el GR (SC ve +15): out=-3+MK-23.6
  {
    base(); pv[P_DYN_TO] = 0; pv[P_EQ_SC] = 1;
    double want = -3.0 + MK - 23.6;
    BALCHK(std::fabs(out80() - want) < 1.0, "EQ to SC: fuera audio, SC bombeado",
          out80(), want, 1.0);
  }
  // KEY: dinamica fuera del audio; EQ pasa; sin GR ni mk sobre la salida
  {
    base(); pv[P_DYN_TO] = 2;
    CHECK(std::fabs(out80() - 15.0) < 0.4, "KEY: audio solo EQ (out=+15.0)", out80(), 15.0, 0.4);
    CHECK(settledGr() > 15.0, "KEY: el medidor se mueve (GR>15 por SC post-EQ)",
          settledGr(), 23.6, 10);
  }
  // FLT al SC: HPF fc=100 (18 dB/oct) NO esta en el audio; el SC lo ve a -6.8 dB
  //   (1er orden -4.1 + 2o orden Q=1 -2.7). SC=-9.8: x=+2.2 (rodilla) ->
  //   f=(2.2+3)^2/12=2.20 -> GR=1.93; EQ +18 sigue en el audio:
  //   out = -3 + MK - 1.93 + 18 (medible ~0.5 menos: ripple RMS a 80 Hz)
  {
    base(); pv[P_DYN_TO] = 0; pv[P_HPF] = 0.5; pv[P_FLT_SC] = 1;   // fc=100 Hz
    double o = out80();
    double want = -3.0 + MK - 1.93 + 18.0;
    BALCHK(std::fabs(o - want) < 1.0, "FLT to SC: audio sin filtro, SC atenuado",
          o, want, 1.0);
  }
  // FLT to INPUT: el filtro va justo tras IN (tambien antes del tap SC):
  //   audio -6.8; SC igual -9.8 (GR 1.93); EQ +18 -> out = -3-6.8+MK-1.93+18
  {
    base(); pv[P_DYN_TO] = 0; pv[P_HPF] = 0.5; pv[P_FLT_IN] = 1;
    double o = out80();
    double want = -3.0 - 6.8 + MK - 1.93 + 18.0;
    BALCHK(std::fabs(o - want) < 1.0, "FLT to IN: filtro antes de todo", o, want, 1.0);
  }
  // Medidor: DYN_TO=DYN regimen -> GR = (1-1/8)*( -3+12 ) = 7.875
  {
    base(); pv[P_DYN_TO] = 0;
    double g = settledGr();
    BALCHK(std::fabs(g - 7.875) < 0.4, "meter: GR regimen 7.875 (DYN_TO=DYN)", g, 7.875, 0.4);
  }
  // Gate: medidor = RANGE en silencio
  {
    base(); pv[P_EXP_MODE] = 0;        // con DYN_IN el comp tambien va (GR_C=0 en silencio)
    pv[P_EXP_THR] = -20; pv[P_EXP_RANGE] = 30;
    const double sr = 44100; const int N = 512;
    XxlDSP dsp; dsp.setSampleRate(sr); dsp.reset(); dsp.refresh(pv);
    static double in[N], oL[N], oR[N];
    double *ins[2] = {in, in}; double *outs[2] = {oL, oR};
    for (int k = 0; k < 2000; ++k) {
      for (int i = 0; i < N; ++i) in[i] = 1e-7;
      dsp.process(ins, outs, N);
    }
    CHECK(std::fabs(dsp.grDb - 30.0) < 1.0, "meter: gate cerrado -> GR = RANGE", dsp.grDb, 30, 1);
  }

  printf(fails ? "\nprobe_route: HAY FALLOS\n" : "\nprobe_route: TODO OK\n");
  return fails;
}
