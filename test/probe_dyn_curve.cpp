// probe_dyn_curve — ley de transferencia del compresor E (ESPEC §7/§10):
// GR = (1-1/R)·over-easy(level-thr) con rodilla W=6 dB; el fondo del dial es la «∞»
// serigrafiada = param RATIO_TOP (100:1 interno), que deja la GR a 1 % del limitador.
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
  double mk = makeupFromThr(thr, ratio);   // mk CON ratio (ley 4K E, 1-dic)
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
    CHECK(std::fabs(gr - want) < 1.0, "R=20 (cifra serigrafiada a las 3 h): GR = 0.95*x", gr, want, 1.0);
  }
  // «∞» del fondo del dial (F6.2 paso 4 + 1-dic, opcion B del titular).  Fuentes S2/S4/S6
  // literales: «a TRUE LIMITER at the fully clockwise position» -> con el param en su
  // maximo la GR es el sobre-paso EXACTO (factor 1,0).  Por debajo sigue 1-1/R, asi que el
  // salto solo existe en el ultimo punto (14/top = 0,14 dB con 100:1).
  // A/B: XXL_CMP_TRUE_INF=0 = opcion A (tope 100:1 = 0,99*x); XXL_CMP_RATIO_TOP=20 = techo
  // viejo (20:1), sin tramo «∞».
  {
    double top = cmpRatioTop();                    // consciente del A/B (lea del entorno)
    bool inf = cmpTrueInf();
    double gr = steadyGr(14, 0, PARAM_DEFS[P_RATIO].max);
    double wantIdeal = 14.0;                       // limitador puro: GR = x
    double want = inf ? wantIdeal : (1.0 - 1.0 / top) * 14.0;
    char msg[96]; snprintf(msg, sizeof msg, "«∞» del dial (top %g:1): GR = %s", top,
                           inf ? "x exacta (true limiter)" : "(1-1/R)*x");
    CHECK(std::fabs(gr - want) < 0.5, msg, gr, want, 0.5);
    if (top >= 50.0) {
      double grJust = steadyGr(14, 0, top * 0.999);          // justo antes del fondo
      double salto = gr - grJust;
      double wantSalto = inf ? 14.0 / top : 0.0;
      CHECK(std::fabs(salto - wantSalto) < 0.2,
            "el salto a limitador solo existe en el ultimo punto", salto, wantSalto, 0.2);
      double grEps = steadyGr(14, 0, top * (1.0 - 1e-9));   // redondeo del host en el fondo
      CHECK(std::fabs(grEps - gr) < 0.05,
            "un 1e-9 por debajo del maximo cuenta como fondo (mismo lado)", grEps - gr,
            0.0, 0.05);
      double gr50 = steadyGr(14, 0, 50.0), gr20 = steadyGr(14, 0, 20.0);
      CHECK(gr50 > gr20 && gr50 <= gr + 1e-9, "monotono 20 < 50 <= ∞ (sin mesetas)",
            gr50 - gr20, 0.42, 0.25);
      printf("     modo «∞»: %s | GR@fondo %.2f dB (ideal %.2f) | GR@0,999*top %.2f\n",
             inf ? "TRUE LIMITER (factor 1,0)" : "100:1 (factor 0,99)", gr, wantIdeal, grJust);
    } else {
      printf("     INFO: techo %g:1 (legacy XXL_CMP_RATIO_TOP) -> no hay tramo «∞»;\n"
             "           los checks del limitador verdadero se omiten en este modo\n", top);
    }
    char b1[64]; paramToText(P_RATIO, 20.0, b1, sizeof b1);
    printf("     texto del host @20 = \"%s\", @fondo = ", b1);
    paramToText(P_RATIO, PARAM_DEFS[P_RATIO].max, b1, sizeof b1);
    printf("\"%s\"\n", b1);
    int tLim = !strcmp(b1, "LIMIT");
    CHECK(tLim, "texto del host: fondo del dial = LIMIT", tLim, 1.0, 0.0);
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

    // ---- EXPANDER 2:1: pendiente de la GR (sesion 9, 29-nov) --------------------
    // S2: «a 2:1 Downwards Expander» -> bajo el umbral la SALIDA cae 2 dB por cada 1 dB de
    // ENTRADA => la GR crece 1,0 dB/dB (tope en RANGE).  El viejo XXL_EXP_SPEC=0 (0,5 dB/dB,
    // 1,5:1) es la mitad de autoridad -> queja del usuario: «cuesta que expanda».
    {
      const double sr3 = 44100.0; const int N3 = 256;
      static double i3[N3], o3a[N3], o3b[N3];
      double *ins3[2] = { i3, i3 }; double *outs3[2] = { o3a, o3b };
      XxlDSP x; x.setSampleRate(sr3); x.reset();
      double pv3[P_NPARAMS];
      for (int i = 0; i < P_NPARAMS; ++i) pv3[i] = PARAM_DEFS[i].def;
      pv3[P_DYN_IN] = 1; pv3[P_CMP_THR] = PARAM_DEFS[P_CMP_THR].max;  // comp fuera de juego
      pv3[P_EXP_MODE] = 1; pv3[P_EXP_THR] = -18.0;                    // EXPANDER, umbral 0 VU
      // BALISTICA NORMAL (detector 1 ms): con tono puro el ripple del detector es ±0,3 dB y
      // el seguidor (sube por release, baja por la rampa de apertura) sesga la GR ~ -0,3 dB.
      // Con FAST (0,1 ms) el ripple sube a ±2,1 dB y el sesgo tambien (miniseco del valle de
      // dE): es fisica del detector rapido, no error de umbral -> el absolute se mide en normal.
      pv3[P_EXP_RANGE] = 40.0; pv3[P_EXP_REL] = 0.05; pv3[P_EXP_FATK] = 0;
      x.refresh(pv3);
      // senoidal de pico (thr - below): el detector pone levelE = 10log10(RMS^2)+3.01 = pico
      auto grAt = [&](double below) {
        double amp = pow(10.0, (-18.0 - below) / 20.0), ph = 0.0;
        for (int k = 0; k < 400; ++k) {
          for (int i = 0; i < N3; ++i) i3[i] = amp * sin(2 * M_PI * 997.0 * (ph++) / sr3);
          x.process(ins3, outs3, N3);
        }
        return x.dyn[0].grExp();
      };
      double slopeWant = expSpec() > 0.5 ? 1.0 : 0.5;
      double g5 = grAt(5.0), g12 = grAt(12.0);
      double slope = (g12 - g5) / 7.0;
      printf("  expansor: GR(-5)=%.2f GR(-12)=%.2f -> pendiente %.3f dB/dB (want %.1f)\n",
             g5, g12, slope, slopeWant);
      CHECK(std::fabs(slope - slopeWant) < 0.15, "expansor 2:1: pendiente GR 1,0 dB/dB (0,5 legacy)",
            slope, slopeWant, 0.15);
      double g10 = grAt(10.0);
      CHECK(std::fabs(g10 - 10.0 * slopeWant) < 1.5, "expansor: 10 dB bajo thr -> GR 10 (5 legacy)",
            g10, 10.0 * slopeWant, 1.5);
      // tope a -90 dB: con pendiente 1,0 daria 90 y con la legacy 45 -> ambas quedan
      // aplastadas en RANGE=40 (a -50 la legacy solo llegaria a 25, no es prueba de tope)
      double gCap = grAt(90.0);
      CHECK(std::fabs(gCap - 40.0) < 1.0, "expansor: tope de la GR en RANGE (40 dB)", gCap, 40.0, 1.0);
    }
  }

  printf(fails ? "\nprobe_dyn_curve: HAY FALLOS\n" : "\nprobe_dyn_curve: TODO OK\n");
  return fails;
}
