// probe_dyn_ar — balística de ataque/release y gate/expander (ESPEC §7/§10,
// CIRCUITO §11.3: el FAST de comp es 3 ms; el AUTO sigue la pendiente del
// frente; el release es exponencial; el gate abre con el ATTACK (1.5 ms /
// 100 us) y cierra con el RELEASE; histéresis de apertura 5 dB).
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

static double pv[P_NPARAMS];
static void base() {
  for (int i = 0; i < P_NPARAMS; ++i) pv[i] = PARAM_DEFS[i].def;
  pv[P_DYN_IN] = 1; pv[P_CMP_THR] = -10; pv[P_RATIO] = 10;  // DYN_IN = comp+gate a la vez
}

int main() {
  const double sr = 44100; const int N = 16;   // bloques cortos: resolucion temporal
  printf("== probe_dyn_ar :: ataque program-dependent, release, gate ==\n");

  // ---- FAST: tiempo de subida del GR hasta 63% del regimen -------------------
  {
    XxlDSP dsp; dsp.setSampleRate(sr); dsp.reset();
    base(); pv[P_CMP_FATK] = 1; dsp.refresh(pv);
    static double in[N], oL[N], oR[N];
    double *ins[2] = {in, in}; double *outs[2] = {oL, oR};
    double phase = 0; double amp = pow(10.0, -3.0 / 20.0);
    double steady = 0.9 * 7.0;                  // (1-1/10)*x, x=+7 (rodilla W/4)
    double t63 = -1;
    for (int k = 0; k < 3000 && t63 < 0; ++k) {
      for (int i = 0; i < N; ++i) in[i] = amp * sin(2 * M_PI * 1000.0 * (phase++) / sr);
      dsp.process(ins, outs, N);
      if (dsp.dyn[0].grC >= 0.63 * steady) t63 = (k * N) / sr * 1000.0;
    }
    // El 63% del GR total incluye la balistica RMS (~10 ms: AD536J + R7 36K en la
    // mesa real, igual que aqui) y la RAMPA de ataque (20 dB / 3 ms, spec SSL).
    // Con la rampa lineal (F5.9) esto salio 7.6 ms; con el polo exponencial viejo
    // salia ~11.6 ms (CALIBRACION 19 y 20).  Target: 5..10 ms.
    // Con XXL_CMP_DET_FAST la media de 10 ms se acorta con el boton FAST y el 63% cae a
    // ~1-2 ms (la rampa de 3 ms/20 dB manda).  El chequeo es consciente del modo.
    const bool fastDet = !getenv("XXL_CMP_DET_FAST") || atof(getenv("XXL_CMP_DET_FAST")) > 0.02;  // defecto: 1 ms
    if (fastDet)
      CHECK(t63 > 0.3 && t63 < 5.0, "FAST con detector corto: 63% GR en 0.3..5 ms (rampa manda)",
            t63, 1.0, 2.0);
    else
      CHECK(t63 > 5.0 && t63 < 10.0, "FAST: 63% GR en 5..10 ms (RMS 10 + rampa 3 ms/20 dB)",
            t63, 7.6, 2.5);
  }

  // ---- AUTO (normal): frente empinado ~3 ms; rampa lenta -> GR mucho menor ---
  {
    // frente empinado (salto de amplitud)
    XxlDSP dsp; dsp.setSampleRate(sr); dsp.reset();
    base(); pv[P_CMP_FATK] = 0; dsp.refresh(pv);
    static double in[N], oL[N], oR[N];
    double *ins[2] = {in, in}; double *outs[2] = {oL, oR};
    double phase = 0; double amp = pow(10.0, -3.0 / 20.0);
    double grSteep[2] = {0, 0};
    for (int k = 0; k < 3000; ++k) {
      for (int i = 0; i < N; ++i) in[i] = amp * sin(2 * M_PI * 1000.0 * (phase++) / sr);
      dsp.process(ins, outs, N);
      double tms = k * N / sr * 1000.0;
      if (tms >= 50 && grSteep[0] == 0) grSteep[0] = dsp.dyn[0].grC;   // 50 ms
    }
    // rampa lenta: fade de 300 ms desde silencio hasta el mismo nivel
    XxlDSP d2; d2.setSampleRate(sr); d2.reset(); d2.refresh(pv);
    double phase2 = 0, grSlow = 0;
    int fadeSamples = (int)(0.3 * sr);
    for (int k = 0; k < 3000; ++k) {
      for (int i = 0; i < N; ++i) {
        double g = std::min(1.0, (phase2) / fadeSamples);
        in[i] = amp * g * sin(2 * M_PI * 1000.0 * (phase2++) / sr);
      }
      d2.process(ins, outs, N);
      double tms = k * N / sr * 1000.0;
      if (tms >= 50 && grSlow == 0) grSlow = d2.dyn[0].grC;             // 50 ms
    }
    printf("       GR a los 50 ms: frente-empinado=%.2f  rampa-lenta=%.2f\n",
           grSteep[0], grSlow);
    CHECK(grSteep[0] > 4.5, "AUTO: frente empinado GR>4.5 a los 50 ms",
          grSteep[0], 5.7, 2.0);
    CHECK(grSlow < grSteep[0] / 3.0, "AUTO: rampa lenta GR < 1/3 que frente empinado",
          grSlow, 0, grSteep[0] / 3.0);
  }

  // ---- release exponencial: 1/e del GR a ~tau --------------------------------
  {
    XxlDSP dsp; dsp.setSampleRate(sr); dsp.reset();
    base(); pv[P_CMP_FATK] = 1; pv[P_CMP_REL] = 0.5; dsp.refresh(pv);
    static double in[N], oL[N], oR[N];
    double *ins[2] = {in, in}; double *outs[2] = {oL, oR};
    double phase = 0; double amp = pow(10.0, -3.0 / 20.0);
    for (int k = 0; k < 800; ++k) {           // 0.3 s: regimen
      for (int i = 0; i < N; ++i) in[i] = amp * sin(2 * M_PI * 1000.0 * (phase++) / sr);
      dsp.process(ins, outs, N);
    }
    double g0 = dsp.dyn[0].grC;
    double t1e = -1;
    for (int k = 0; k < 20000 && t1e < 0; ++k) {
      for (int i = 0; i < N; ++i) in[i] = 0.0;   // señal cortada
      dsp.process(ins, outs, N);
      if (dsp.dyn[0].grC <= 0.368 * g0) t1e = k * N / sr;
    }
    CHECK(t1e > 0.30 && t1e < 0.75, "release 0.5 s: GR cae a 1/e en ~0.5 s", t1e, 0.5, 0.25);
  }

  // ---- GATE: cierre con silencio, apertura 1.5 ms, histeresis 5 dB ------------
  {
    XxlDSP dsp; dsp.setSampleRate(sr); dsp.reset();
    for (int i = 0; i < P_NPARAMS; ++i) pv[i] = PARAM_DEFS[i].def;
    pv[P_DYN_IN] = 1; pv[P_CMP_THR] = 10;          // comp fuera de accion: solo gate
    pv[P_EXP_THR] = -20; pv[P_EXP_RANGE] = 30; pv[P_EXP_MODE] = 0;   // GATE
    dsp.refresh(pv);
    static double in[N], oL[N], oR[N];
    double *ins[2] = {in, in}; double *outs[2] = {oL, oR};
    // silencio: gate cerrado
    for (int k = 0; k < 2000; ++k) {
      for (int i = 0; i < N; ++i) in[i] = 1e-7 * sin(2 * M_PI * 1000.0 * i / sr);
      dsp.process(ins, outs, N);
    }
    CHECK(std::fabs(dsp.dyn[0].grE - 30.0) < 1.5, "gate: silencio -> GR = RANGE",
          dsp.dyn[0].grE, 30, 1.5);
    // burst -14 dBFS (> thr+5): apertura = detector propio (~1 ms) + rampa
    // LINEAL de 40 dB en 1.5 ms (26.7 dB/ms) -> RANGE 30 dB en ~1.1 ms.
    // Con el detector de 10 ms del compresor esto salia ~20 ms (lento).
    double phase = 0; double amp = pow(10.0, -14.0 / 20.0);
    double tOpen = -1;
    for (int k = 0; k < 2000 && tOpen < 0; ++k) {
      for (int i = 0; i < N; ++i) in[i] = amp * sin(2 * M_PI * 1000.0 * (phase++) / sr);
      dsp.process(ins, outs, N);
      if (dsp.dyn[0].grE <= 1.0) tOpen = k * N / sr * 1000.0;
    }
    CHECK(tOpen >= 0.5 && tOpen < 12.0, "gate: burst -14 abre en ~2-10 ms", tOpen, 4, 8);

    // FAST (100 us/40 dB + detector 0.1 ms): apertura por debajo de ~1 ms
    dsp.reset();
    pv[P_EXP_FATK] = 1; dsp.refresh(pv);
    for (int k = 0; k < 2000; ++k) {
      for (int i = 0; i < N; ++i) in[i] = 1e-7 * sin(2 * M_PI * 1000.0 * i / sr);
      dsp.process(ins, outs, N);
    }
    phase = 0; tOpen = -1;
    for (int k = 0; k < 2000 && tOpen < 0; ++k) {
      for (int i = 0; i < N; ++i) in[i] = amp * sin(2 * M_PI * 1000.0 * (phase++) / sr);
      dsp.process(ins, outs, N);
      if (dsp.dyn[0].grE <= 1.0) tOpen = k * N / sr * 1000.0;
    }
    CHECK(tOpen >= 0 && tOpen < 1.5, "gate FAST: burst abre en <1.5 ms", tOpen, 0.4, 1.5);
  }
  {
    // HISTERESIS de la puerta.  Senal -17 dBFS de pico = RMS -20 dBFS = justo el pote.
    //   modo defecto (XXL_GATE_SPEC=0, aprobado a oido): ABRE en pote + histeresis -> con el
    //     RMS en el pote tiene que PERMANECER cerrado.
    //   modo spec  (XXL_GATE_SPEC=1): ABRE en el propio pote y CIERRA en pote - histeresis
    //     (S2/S3/S4/S5: "lower 'close' threshold") -> con el RMS en el pote abre, y solo
    //     sigue cerrado si el RMS baja de pote - histeresis.
    const bool spec = !getenv("XXL_GATE_SPEC") || atof(getenv("XXL_GATE_SPEC")) > 0.5;  // defecto: spec
    auto gateGr = [&](double peakDb) {
      XxlDSP dsp; dsp.setSampleRate(sr); dsp.reset();
      for (int i = 0; i < P_NPARAMS; ++i) pv[i] = PARAM_DEFS[i].def;
      pv[P_DYN_IN] = 1; pv[P_CMP_THR] = 10;          // solo gate
      pv[P_EXP_THR] = -20; pv[P_EXP_RANGE] = 30; pv[P_EXP_MODE] = 0;
      dsp.refresh(pv);
      static double in[N], oL[N], oR[N];
      double *ins[2] = {in, in}; double *outs[2] = {oL, oR};
      for (int k = 0; k < 2000; ++k) { for (int i = 0; i < N; ++i) in[i] = 1e-7; dsp.process(ins, outs, N); }
      double phase = 0, amp = pow(10.0, peakDb / 20.0);
      for (int k = 0; k < 10000; ++k) {  // 3.6 s al nivel dado
        for (int i = 0; i < N; ++i) in[i] = amp * sin(2 * M_PI * 1000.0 * (phase++) / sr);
        dsp.process(ins, outs, N);
      }
      return dsp.dyn[0].grE;
    };
    double g17 = gateGr(-17.0);                        // RMS justo en el pote
    if (spec) {
      CHECK(g17 < 1.0, "SPEC: RMS en el pote -> ABRE (el pote marca la apertura)", g17, 0.0, 1.0);
      CHECK(gateGr(-25.0) > 25.0, "SPEC: RMS por debajo de pote-histeresis sigue CERRADO",
            gateGr(-25.0), 30.0, 5.0);
    } else {
      CHECK(g17 > 25.0, "gate: -17 (dentro de histeresis) sigue cerrado", g17, 30, 5);
      CHECK(gateGr(-12.0) < 1.0, "por encima de pote+histeresis abre", gateGr(-12.0), 0.0, 1.0);
    }
  }

  // ---- EXPANDER 2:1: con nivel 10 dB bajo el umbral, GR 10 dB (spec; 5 legacy) ------
  {
    XxlDSP dsp; dsp.setSampleRate(sr); dsp.reset();
    for (int i = 0; i < P_NPARAMS; ++i) pv[i] = PARAM_DEFS[i].def;
    pv[P_DYN_IN] = 1; pv[P_CMP_THR] = 10;          // solo expander
    pv[P_EXP_THR] = -20; pv[P_EXP_RANGE] = 40; pv[P_EXP_MODE] = 1;   // EXPANDER
    dsp.refresh(pv);
    static double in[N], oL[N], oR[N];
    double *ins[2] = {in, in}; double *outs[2] = {oL, oR};
    double phase = 0; double amp = pow(10.0, -30.0 / 20.0);   // 10 dB bajo thr
    for (int k = 0; k < 4000; ++k) {
      for (int i = 0; i < N; ++i) in[i] = amp * sin(2 * M_PI * 1000.0 * (phase++) / sr);
      dsp.process(ins, outs, N);
    }
    double want = expSpec() > 0.5 ? 10.0 : 5.0;  // 2:1 spec: pendiente GR 1,0 dB/dB; viejo 0,5
    CHECK(std::fabs(dsp.dyn[0].grE - want) < 1.2, "expander 2:1: 10 dB bajo thr -> GR 10 (5 legacy)",
          dsp.dyn[0].grE, want, 1.2);
  }

  printf(fails ? "\nprobe_dyn_ar: HAY FALLOS\n" : "\nprobe_dyn_ar: TODO OK\n");
  return fails;
}
