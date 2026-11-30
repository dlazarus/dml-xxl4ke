// probe_dials — LEYES DEL PUNTERO DE LOS MANDES (GUI pura, cero DSP).
//
// Queja del titular (1-dic): «las perillas de Q del EQ arrancan con algo menos de
// recorrido», y al mirar se vio que `qPos` estaba MAL (entraba siempre en el tramo
// 0 de una tabla DECRECIENTE): el puntero no pisaba la serigrafia y no era inversa
// de `qVal` (arrastrar se iba del numero).  CALIBRACION §31.
//
// Este probe deja vigiladas las tres cosas que deben cumplirse SIEMPRE:
//   1) el puntero PISA EXACTO los numeros serigrafiados (Q: los 5 del frontal;
//      HPF/LPF: los de su tabla TAP_MAP);
//   2) valor <-> puntero son INVERSAS exactas y MONOTONAS (arrastrar no se desvia);
//   3) los DEFAULTS DE FABRICA caen en el angulo que dice ESPEC §2.2 (EQ a las 12 h,
//      TRIM/SALIDA 0 a las 12 h, panel izquierdo al minimo).
#include "layout.h"
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <cstring>

static int fails = 0;
static void CHECK(bool ok, const char *msg, double got, double want, double tol) {
  printf("  %s : %-52s got=%8.4f want=%8.4f (tol %.4g)\n", ok ? "ok  " : "FALLO",
         msg, got, want, tol);
  if (!ok) fails = 1;
}

static const KnobUI *knobOf(int param) {
  for (int i = 0; i < N_KNOBS; ++i) if (KNOBS[i].param == param) return &KNOBS[i];
  return nullptr;
}

int main() {
  printf("== probe_dials :: leyes del puntero (valor <-> serigrafia) ==\n");

  // ---- 1) Q: los 5 numeros del frontal, exactos (3·7h 2·10h30 1.5·12h 1·1h30 .5·5h)
  {
    const double angs[5] = { -150.0, -45.0, 0.0, 45.0, 150.0 };
    double worst = 0;
    for (int i = 0; i < 5; ++i) {
      double n = qPos(QMAP_V[i]);
      if (std::fabs(n - QMAP_N[i]) > worst) worst = std::fabs(n - QMAP_N[i]);
      printf("    Q %-4.1f -> n=%.4f  ang=%+7.2f deg (seri %s)\n", QMAP_V[i], n,
             knobAngleN(n), i == 2 ? "las 12 h" : "");
    }
    CHECK(worst < 1e-9, "Q: el puntero pisa los 5 numeros del frontal", worst, 0.0, 1e-9);
    // y la serigrafia D_Q (la tabla que se PINTA) coincide con la ley
    const KnobUI *kq = knobOf(P_HMF_Q);
    CHECK(kq && kq->taper == TAP_QMAP && kq->ticks == D_Q && kq->nticks == 5,
          "Q HMF usa TAP_QMAP con la tabla D_Q de 5 puntos", kq ? kq->nticks : -1.0, 5.0, 0.0);
    worst = 0;
    if (kq) for (int t = 0; t < kq->nticks; ++t) {
      double v = atof(kq->ticks[t].text);          // "3" "2" "1.5" "1" ".5"
      double err = std::fabs(knobPos(v, *kq) - kq->ticks[t].n);
      if (err > worst) worst = err;
    }
    CHECK(worst < 1e-9, "Q: cada numero pintado = posicion de su valor", worst, 0.0, 1e-9);
    CHECK(std::fabs(qPos(1.5) - 0.5) < 1e-12 && std::fabs(knobAngleN(0.5)) < 1e-12,
          "Q 1.5 = las 12 h (angulo 0)", knobAngle(1.5, *kq), 0.0, 1e-9);
  }

  // ---- 1b) TAP_MAP: cada mando pisa EXACTO sus cifras del frontal (HPF, LPF, RATIO).
  // RATIO (F6.2 paso 4, 1-dic, titular + foto UAD): 1(7h) 2(9h) 3(10h30) 5(12h) 8(1h30)
  // 20(3h) «∞»(5h).  El «∞» vale param RATIO_TOP (100:1 interno; params.h).
  printf("\n    mandos TAP_MAP (valor del param -> angulo del puntero):\n");
  for (int i = 0; i < N_KNOBS; ++i) {
    const KnobUI &k = KNOBS[i];
    if (k.taper != TAP_MAP) continue;
    printf("     %-11s:", PARAM_DEFS[k.param].name);
    for (int t = 0; t < k.nmap; ++t) {
      const char *s = (k.ticks && t < k.nticks) ? k.ticks[t].text : "?";
      printf(" %s@%+.0f", s, knobAngleN(knobPos(k.mapv[t], k)));
    }
    printf("\n");
  }
  {
    const KnobUI *kr = knobOf(P_RATIO);
    double worst = 0;
    if (kr) for (int t = 0; t < kr->nmap; ++t) {
      double err = std::fabs(knobPos(kr->mapv[t], *kr) - kr->mapn[t]);
      if (err > worst) worst = err;
    }
    CHECK(kr && kr->taper == TAP_MAP && kr->nticks == 7 && worst < 1e-9,
          "RATIO: sus 7 cifras (1 2 3 5 8 20 ∞) caen en su angulo", worst, 0.0, 1e-9);
    CHECK(kr && std::fabs(knobPos(RATIO_TOP, *kr) - 1.0) < 1e-12,
          "RATIO: la «∞» del fondo = param max, puntero a las 5 h",
          kr ? knobPos(RATIO_TOP, *kr) : -1.0, 1.0, 1e-9);
  }

  // ---- 2) ida y vuelta valor <-> puntero, en todas las leyes (Q, MAP, LOG, LIN, INV)
  {
    double worstQ = 0, worstMap = 0, worstAll = 0;
    for (double v = QMAP_V[4]; v <= QMAP_V[0] + 1e-12; v += 0.005)
      if (std::fabs(qVal(qPos(v)) - v) > worstQ) worstQ = std::fabs(qVal(qPos(v)) - v);
    for (double n = 0; n <= 1.0 + 1e-12; n += 0.002)
      if (std::fabs(qPos(qVal(n)) - n) > worstQ) worstQ = std::fabs(qPos(qVal(n)) - n);
    CHECK(worstQ < 1e-9, "Q: qPos y qVal son inversas exactas", worstQ, 0.0, 1e-9);

    for (int i = 0; i < N_KNOBS; ++i) {
      const KnobUI &k = KNOBS[i];
      const ParamDef &d = PARAM_DEFS[k.param];
      if (k.steps >= 2) continue;                 // teclas: sin ley de puntero
      // Direccion REAL de la ley: la fijan sus propios extremos (QMAP y el LPF del
      // TAP_MAP van CRECIENTES en n cuando el valor BAJA; THRESHOLD con TAP_INV igual).
      // Barrido de comprobacion: en TAP_MAP solo la zona serigrafiada (mapv[0]..mapv[ult]);
      // por encima el puntero SATURA a las 5 h -- el tope aceptado por el titular (HPF
      // 350 Hz de dial; el param 0..1 del host sigue hasta 500 Hz, ver abajo).
      double vLo = d.min, vHi = d.max;
      if (k.taper == TAP_MAP && k.nmap > 1) { vLo = k.mapv[0]; vHi = k.mapv[k.nmap - 1]; }
      double nLo = knobPos(vLo, k), nHi = knobPos(vHi, k);
      double dir = nHi > nLo ? 1.0 : -1.0;
      double prevN = -1e9; bool monoBad = false, backBad = false; double w = 0;
      for (int s = 0; s <= 400; ++s) {
        double v = vLo + (vHi - vLo) * s / 400.0;
        double n = knobPos(v, k);
        if (n < -1e-9 || n > 1.0 + 1e-9) monoBad = true;         // fuera del barrido
        if (prevN > -1e9 && dir * (n - prevN) < -1e-9) monoBad = true;
        prevN = n;
        double err = std::fabs(knobVal(n, k) - v);               // ida y vuelta
        if (err > 1e-6) backBad = true;
        if (err > w) w = err;
      }
      if (w > worstAll) worstAll = w;
      char msg[96];
      snprintf(msg, sizeof msg, "%s: puntero 0..1, inverso y monotono", d.name);
      CHECK(!monoBad && !backBad, msg, w, 0.0, 1e-6);
      if (k.taper == TAP_MAP) {
        double w = 0;
        for (int t = 0; t < k.nmap; ++t) {
          double n = knobPos(k.mapv[t], k);
          if (std::fabs(n - k.mapn[t]) > w) w = std::fabs(n - k.mapn[t]);
        }
        if (w > worstMap) worstMap = w;
      }
    }
    CHECK(worstMap < 1e-9, "TAP_MAP (HPF/LPF/RATIO): el puntero pisa su tabla", worstMap, 0.0, 1e-9);

    // Tope SERIGRAFIADO aceptado por el titular (F6.2 paso 4): el dial del HPF llega a
    // 350 Hz (n=1); el param 0..1 que manda el host llega a 500 Hz y el puntero se queda
    // en las 5 h.  Es comportamiento conocido, no un bug: se comprueba aqui para que no
    // se cuele como «puntero que no pisa la cifra».
    {
      const KnobUI *kh = knobOf(P_HPF);
      CHECK(kh && std::fabs(knobPos(1.0, *kh) - 1.0) < 1e-12,
            "HPF: param 1.0 (500 Hz host) = puntero saturado a las 5 h",
            kh ? knobPos(1.0, *kh) : -1.0, 1.0, 1e-9);
      CHECK(kh && std::fabs(knobVal(1.0, *kh) - 0.8873) < 1e-9,
            "HPF: a las 5 h el dial lee 350 Hz (tope del frontal)",
            kh ? knobVal(1.0, *kh) : -1.0, 0.8873, 1e-9);
    }
  }

  // ---- 3) defaults de fabrica (ESPEC §2.2): angulo del puntero al abrir el plugin
  // (las frecuencias usan el CENTRO LOGARITMICO redondeado a numero entero en
  //  params.h: 4900/2050/707/116 Hz -> el puntero se desvia ~0.2 grados, tolerable)
  struct Exp { int param; double ang, tol; const char *what; };
  const Exp exps[] = {
    { P_HF_GAIN, 0, 1e-9, "HF gain 0 = 12 h" },
    { P_HF_FREQ, 0, 0.25, "HF freq centro log = 12 h" },
    { P_HMF_GAIN, 0, 1e-9, "HMF gain 0 = 12 h" },
    { P_HMF_FREQ, 0, 0.25, "HMF freq centro log = 12 h" },
    { P_HMF_Q, 0, 1e-9, "HMF Q 1.5 = 12 h" },
    { P_LMF_GAIN, 0, 1e-9, "LMF gain 0 = 12 h" },
    { P_LMF_FREQ, 0, 0.25, "LMF freq centro log = 12 h" },
    { P_LMF_Q, 0, 1e-9, "LMF Q 1.5 = 12 h" },
    { P_LF_GAIN, 0, 1e-9, "LF gain 0 = 12 h" },
    { P_LF_FREQ, 0, 0.25, "LF freq centro log = 12 h" },
    { P_TRIM, 0, 1e-9, "TRIM 0 dB = 12 h" },
    { P_OUT_FADER, 0, 1e-9, "SALIDA 0 = 12 h" },
    { P_DRIVE, -150, 1e-9, "DRIVE OFF = 7 h" },
    { P_HPF, -150, 1e-9, "HPF OUT = 7 h" },
    { P_LPF, -150, 1e-9, "LPF OUT = 7 h" },
    { P_RATIO, -150, 1e-9, "RATIO 1:1 = 7 h" },
    { P_CMP_THR, -150, 1e-9, "THRESH comp +10 VU (inv) = 7 h" },
    { P_CMP_REL, -150, 1e-9, "RELEASE comp 0.1 = 7 h" },
    { P_EXP_REL, -150, 1e-9, "RELEASE exp 0.1 = 7 h" },
  };
  for (const Exp &e : exps) {
    const KnobUI *k = knobOf(e.param);
    if (!k) { printf("  FALLO : no hay mando para el param %d\n", e.param); fails = 1; continue; }
    double a = knobAngle(PARAM_DEFS[e.param].def, *k);
    CHECK(std::fabs(a - e.ang) < e.tol, e.what, a, e.ang, e.tol);
  }

  printf(fails ? "\nprobe_dials: HAY FALLOS\n" : "\nprobe_dials: TODO OK\n");
  return fails;
}
