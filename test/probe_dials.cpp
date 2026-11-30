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
#include <string>
#include <algorithm>

static int fails = 0;
static void CHECK(bool ok, const char *msg, double got, double want, double tol) {
  printf("  %s : %-52s got=%8.4f want=%8.4f (tol %.4g)\n", ok ? "ok  " : "FALLO",
         msg, got, want, tol);
  if (!ok) fails = 1;
}

// Angulo del puntero -> hora del reloj ("9h30"), solo para imprimir tablas legibles.
static const char *hourOf(double ang) {
  // Buffer ROTATORIO: con uno solo, varias llamadas dentro del mismo printf comparten la
  // memoria y se pinta la misma hora tres veces (paso por el que ya pasamos en este probe).
  static char buf[4][16];
  static int slot = 0;
  slot = (slot + 1) & 3;
  char *b = buf[slot];
  double h = 12.0 + ang / 30.0;                 // 0 deg = las 12 h; 1 hora = 30 deg
  int hh = (int)std::floor(h + 1e-9), mm = (int)std::lround((h - hh) * 60.0);
  if (mm == 60) { mm = 0; hh += 1; }
  snprintf(b, 16, "%dh%02d", hh > 12 ? hh - 12 : hh, mm);
  return b;
}

static const KnobUI *knobOf(int param) {
  for (int i = 0; i < N_KNOBS; ++i) if (KNOBS[i].param == param) return &KNOBS[i];
  return nullptr;
}

// ---- Verificacion ESTANDAR de un mando con 7 cifras serigrafiadas (paso 4) ----------
// Puntero a trozos (TAP_MAP / TAP_MAPDEC) que pisa las 7 posiciones del patron, numeros
// pintados = los dictados, ley inversa exacta y la cifra de las 12 h = la esperada.
//  scale/off: el texto pintado se pasa a valor del param con  v = atof(text)*scale + off
//             (kHz -> Hz: scale=1000, off=0;  VU -> dBFS: scale=1, off=-18;  Hz/ms: 1, 0)
//  withLog: imprime, informativo, donde habria caido cada cifra con la ley LOG antigua
static void check7Marks(const char *name, int param, const double *V, const double *N,
                        const char *const *lab, double scale, double off,
                        double want12, bool withLog) {
  const KnobUI *k = knobOf(param);
  const ParamDef &d = PARAM_DEFS[param];
  CHECK(k && (k->taper == TAP_MAP || k->taper == TAP_MAPDEC) && k->ticks && k->nticks == 7 &&
        k->nmap == 7, (std::string(name) + ": puntero a trozos con 7 puntos").c_str(),
        k ? (double)k->nticks : -1.0, 7.0, 0.0);
  if (!k) return;
  const double angs[7] = { -150.0, -90.0, -45.0, 0.0, 45.0, 90.0, 150.0 };
  double worst = 0, worstAng = 0, worstLab = 0, wInv = 0, worstText = 0;
  const double lo = d.min, hi = d.max;
  printf("\n    %-11s valor      n       angulo     numero      (log antigua)\n", name);
  for (int i = 0; i < 7; ++i) {
    double n = knobPos(V[i], *k), a = knobAngleN(n);
    if (std::fabs(n - N[i]) > worst) worst = std::fabs(n - N[i]);
    if (std::fabs(a - angs[i]) > worstAng) worstAng = std::fabs(a - angs[i]);
    const char *tx = k->ticks[i].text;
    if (!tx || std::strcmp(tx, lab[i]) != 0) worstLab = 1.0;
    double nlog = log(V[i] / lo) / log(hi / lo);
    printf("    %10.4g  %.4f  %+8.2f deg      %6s      %s\n", V[i], n, a, tx ? tx : "(null)",
           withLog ? hourOf(knobAngleN(nlog)) : "");
  }
  CHECK(worst < 1e-9, (std::string(name) + ": pisa las 7 cifras (0/.2/.35/.5/.65/.8/1)").c_str(),
        worst, 0.0, 1e-9);
  CHECK(worstAng < 1e-9, (std::string(name) + ": las 7 cifras en 7h/9h/10h30/12h/1h30/3h/5h").c_str(),
        worstAng, 0.0, 1e-9);
  CHECK(worstLab == 0.0, (std::string(name) + ": los numeros pintados son los dictados").c_str(),
        worstLab, 0.0, 1.0);
  for (int t = 0; t < 7; ++t) {
    double v = atof(k->ticks[t].text) * scale + off;
    double err = std::fabs(knobPos(v, *k) - k->ticks[t].n);
    if (err > worstText) worstText = err;
  }
  CHECK(worstText < 1e-9, (std::string(name) + ": cada numero pintado = posicion de su valor").c_str(),
        worstText, 0.0, 1e-9);
  for (int s = 0; s <= 400; ++s) {
    double n = s / 400.0;
    double err = std::fabs(knobPos(knobVal(n, *k), *k) - n);
    if (err > wInv) wInv = err;
  }
  CHECK(wInv < 1e-12, (std::string(name) + ": knobPos y knobVal son inversas exactas").c_str(),
        wInv, 0.0, 1e-9);
  CHECK(std::fabs(knobAngle(lo, *k) + 150.0) < 1e-9 &&
        std::fabs(knobAngle(hi, *k) - 150.0) < 1e-9,
        (std::string(name) + ": extremos del param en 7 h y 5 h").c_str(), 0.0, 0.0, 1e-9);
  CHECK(std::fabs(knobVal(0.5, *k) - want12) <= 1e-9 * std::fabs(want12) + 1e-6,
        (std::string(name) + ": a las 12 h el dial lee la cifra dictada").c_str(),
        knobVal(0.5, *k), want12, 1e-3);
}


int main() {
  printf("== probe_dials :: leyes del puntero (valor <-> serigrafia) ==\n");

  // ---- 1) Q: ley de 6 puntos (F6.4, sesion 13): 4·7h 3·9h 2·10h30 1.5·12h 1·1h30 .5·5h.
  // La serigrafia D_Q se queda con los 5 numeros de la UAD (3/2/1.5/1/.5): el "3" pintado
  // a las 7h es FACHADA, como en la mesa real -- a las 7h el Q REAL es 4 (S2 Revival "0.5
  // to 4") y el 3 real cae a las 9h, donde no hay numero pintado.  CALIBRACION §46.
  {
    double worst = 0;
    for (int i = 0; i < 6; ++i) {
      double n = qPos(QMAP_V[i]);
      if (std::fabs(n - QMAP_N[i]) > worst) worst = std::fabs(n - QMAP_N[i]);
      printf("    Q %-4.1f -> n=%.4f  ang=%+7.2f deg%s\n", QMAP_V[i], n, knobAngleN(n),
             i == 0 ? "  (minimo del pote: Q REAL 4; pintado '3')"
                    : i == 1 ? "  (3 real: sin numero pintado)"
                    : i == 3 ? "  (las 12 h)" : "");
    }
    CHECK(worst < 1e-9, "Q: el puntero pisa los 6 puntos de la ley (4·7h 3·9h 2·10h30 1.5·12h 1·1h30 .5·5h)",
          worst, 0.0, 1e-9);
    // la serigrafia D_Q (la tabla que se PINTA) sigue con los 5 numeros de la UAD
    const KnobUI *kq = knobOf(P_HMF_Q);
    CHECK(kq && kq->taper == TAP_QMAP && kq->ticks == D_Q && kq->nticks == 5,
          "Q HMF usa TAP_QMAP con la tabla D_Q de 5 puntos (serigrafia intacta)",
          kq ? kq->nticks : -1.0, 5.0, 0.0);
    worst = 0;
    if (kq) for (int t = 1; t < kq->nticks; ++t) {   // "2" "1.5" "1" ".5": pisan exacto
      double v = atof(kq->ticks[t].text);
      double err = std::fabs(knobPos(v, *kq) - kq->ticks[t].n);
      if (err > worst) worst = err;
    }
    CHECK(worst < 1e-9, "Q: los numeros pintados 2/1.5/1/.5 pisan su posicion", worst, 0.0, 1e-9);
    // DESVIO conocido y QUERIDO: el "3" pintado a las 7h vale en realidad 4; el 3 cae a
    // las 9h.  Se comprueba aqui para que no se cuele como bug de la ley (es F6.4).
    CHECK(kq && std::fabs(knobVal(0.0, *kq) - 4.0) < 1e-12 &&
          std::fabs(knobPos(3.0, *kq) - 0.20) < 1e-12,
          "Q: fondo del pote (7h, pintado '3') = Q REAL 4; el 3 cae a las 9h",
          kq ? knobVal(0.0, *kq) : 0.0, 4.0, 1e-9);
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
    for (double v = QMAP_V[5]; v <= QMAP_V[0] + 1e-12; v += 0.005)   // 0.5..4.0 (F6.4)
      if (std::fabs(qVal(qPos(v)) - v) > worstQ) worstQ = std::fabs(qVal(qPos(v)) - v);
    for (double n = 0; n <= 1.0 + 1e-12; n += 0.002)
      if (std::fabs(qPos(qVal(n)) - n) > worstQ) worstQ = std::fabs(qPos(qVal(n)) - n);
    CHECK(worstQ < 1e-9, "Q: qPos y qVal son inversas exactas", worstQ, 0.0, 1e-9);

    for (int i = 0; i < N_KNOBS; ++i) {
      const KnobUI &k = KNOBS[i];
      const ParamDef &d = PARAM_DEFS[k.param];
      if (k.steps >= 2) continue;                 // teclas: sin ley de puntero
      // Direccion REAL de la ley: la fijan sus propios extremos (QMAP y el LPF del
      // TAP_MAP van CRECIENTES en n cuando el valor BAJA; THRESHOLD con TAP_MAPDEC igual).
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

  // ---- 2b) THRESHOLD del compresor (F6.2 paso 4, 1-dic, dictado del titular):
  // +10(7h) +5(9h) 0(10h30) -5(12h) -10(1h30) -15(3h) -20(5h), en VU (0 VU = -18 dBFS).
  // Son 7 cifras a pasos IGUALES de 5 dB, pero las 7 posiciones del patron no estan
  // equiespaciadas: con la ley lineal invertida antigua el «+5» paraba a las 8h40, el «0»
  // a las 10h20, el «-10» a las 1h40 y el «-15» a las 3h20.  CALIBRACION §36.  El param sigue siendo dBFS -38..-8; solo cambia la
  // curva angulo<->valor del mando (TAP_MAPDEC, tabla decreciente como la del Q).
  {
    const KnobUI *kt = knobOf(P_CMP_THR);
    CHECK(kt && kt->taper == TAP_MAPDEC && kt->ticks == D_THR && kt->nticks == 7,
          "THRESH comp: TAP_MAPDEC con la tabla D_THR de 7 puntos",
          kt ? (double)kt->nticks : -1.0, 7.0, 0.0);
    // el valor interno es dBFS y la serigrafia VU: THR_V tiene que ser THR_VU - 18
    double wVu = 0;
    for (int i = 0; i < 7; ++i) wVu = std::max(wVu, std::fabs(THR_V[i] - (THR_VU[i] - 18.0)));
    CHECK(wVu < 1e-12, "THRESH: param dBFS = VU del frontal - 18 (0 VU = -18 dBFS)",
          wVu, 0.0, 1e-9);
    const double angs[7] = { -150.0, -90.0, -45.0, 0.0, 45.0, 90.0, 150.0 };
    const char *lab[7]   = { "+10", "+5", "0", "-5", "-10", "-15", "-20" };
    double worst = 0, worstAng = 0, worstLab = 0;
    printf("\n    THRESHOLD   n       angulo      param(dBFS)   numero pintado\n");
    for (int i = 0; i < 7; ++i) {
      double n = knobPos(THR_V[i], *kt);
      double a = knobAngleN(n);
      if (std::fabs(n - THR_N[i]) > worst) worst = std::fabs(n - THR_N[i]);
      if (std::fabs(a - angs[i]) > worstAng) worstAng = std::fabs(a - angs[i]);
      const char *tx = kt->ticks[i].text;
      if (std::strcmp(tx, lab[i]) != 0) worstLab = 1.0;
      printf("    %+6.1f VU  %.4f  %+8.2f deg   %+8.2f    %s\n", THR_VU[i], n, a,
             knobVal(n, *kt), tx ? tx : "(null)");
    }
    CHECK(worst < 1e-9, "THRESH: el puntero pisa las 7 cifras (0/.2/.35/.5/.65/.8/1)",
          worst, 0.0, 1e-9);
    CHECK(worstAng < 1e-9, "THRESH: esas 7 cifras caen en 7h/9h/10h30/12h/1h30/3h/5h",
          worstAng, 0.0, 1e-9);
    CHECK(worstLab == 0.0, "THRESH: los numeros pintados son +10 +5 0 -5 -10 -15 -20",
          worstLab, 0.0, 1.0);
    // la serigrafia pintada (VU) tiene que caer en la posicion de su valor (dBFS)
    worst = 0;
    for (int t = 0; t < kt->nticks; ++t) {
      double vu = atof(kt->ticks[t].text);
      double err = std::fabs(knobPos(vu - 18.0, *kt) - kt->ticks[t].n);
      if (err > worst) worst = err;
    }
    CHECK(worst < 1e-9, "THRESH: cada numero pintado = posicion de su valor", worst, 0.0, 1e-9);
    // inversas exactas en todo el recorrido (arrastrar no se desvia del numero)
    double wInv = 0;
    for (int s = 0; s <= 400; ++s) {
      double n = s / 400.0;
      double err = std::fabs(knobPos(knobVal(n, *kt), *kt) - n);
      if (err > wInv) wInv = err;
    }
    CHECK(wInv < 1e-12, "THRESH: knobPos y knobVal son inversas exactas", wInv, 0.0, 1e-9);
    // extremos: el param max (+10 VU = -8 dBFS) a las 7h y el min (-20 VU = -38) a las 5h
    CHECK(std::fabs(knobAngle(PARAM_DEFS[P_CMP_THR].max, *kt) + 150.0) < 1e-9 &&
          std::fabs(knobAngle(PARAM_DEFS[P_CMP_THR].min, *kt) - 150.0) < 1e-9,
          "THRESH: extremos del param en 7h (+10 VU) y 5h (-20 VU)", 0.0, 0.0, 1e-9);
    // Ojo con el centro del dial: con estas 7 cifras el «0» no cae a las 12 h sino a las
    // 10h30; a las 12 h (n=0.5) lo serigrafiado es «-5».  Se comprueban los dos.
    CHECK(std::fabs(knobVal(0.5, *kt) - (-23.0)) < 1e-9,
          "THRESH: a las 12 h el dial lee -5 VU (-23 dBFS)", knobVal(0.5, *kt), -23.0, 1e-9);
    CHECK(std::fabs(knobVal(0.35, *kt) - (-18.0)) < 1e-9,
          "THRESH: a las 10h30 el dial lee 0 VU (-18 dBFS)", knobVal(0.35, *kt), -18.0, 1e-9);
  }

  // ---- 2c) RELEASE del compresor (F6.2 paso 4, 2-dic, dictado del titular):
  // .1(7h) .15(9h) .2(10h30) .4(12h) 1(1h30) 2(3h) 4(5h)  en segundos.
  // No es progresion geometrica, con la ley LOG antigua el «.15» paraba a las 8h06, el
  // «.2» a las 8h53, el «.4» a las 10h45, el «1» a las 1h15 y el «2» a las 3h07.
  // TAP_MAP con REL_V/REL_N (valores crecientes, como RATIO).  CALIBRACION §37.
  {
    const KnobUI *kr = knobOf(P_CMP_REL);
    CHECK(kr && kr->taper == TAP_MAP && kr->ticks == D_REL && kr->nticks == 7 && kr->nmap == 7,
          "RELEASE comp: TAP_MAP con la tabla D_REL de 7 puntos",
          kr ? (double)kr->nticks : -1.0, 7.0, 0.0);
    // TRAMPA historica (2-dic): D_REL la compartian los dos releases con leyes DISTINTAS
    // (log el del expansor, TAP_MAP el del compresor) y eso pinta cifras en angulos falsos.
    // Ahora los dos releases son IDENTICOS en la mesa (0,1..4 s), asi que comparten ley Y
    // tabla -- legitimo, pero hay que vigilar que sigan siendo la misma pareja.
    const KnobUI *kx = knobOf(P_EXP_REL);
    CHECK(kx && kx->taper == TAP_MAP && kx->ticks == kr->ticks && kx->nticks == 7 &&
          kx->nmap == 7 && kx->mapv == kr->mapv && kx->mapn == kr->mapn,
          "RELEASE exp: MISMA ley y MISMA tabla que el del compresor (7 puntos)",
          kx ? (double)kx->nticks : -1.0, 7.0, 0.0);
    // y si alguna vez se separan las leyes, la tabla separada es obligatoria: dos leyes
    // distintas no pueden compartir posiciones.  Se comprueba que no haya mandos con la
    // misma tabla y taper distinto en TODA la tabla KNOBS.
    {
      int bad = 0;
      for (int i = 0; i < N_KNOBS; ++i) for (int j = i + 1; j < N_KNOBS; ++j) {
        if (KNOBS[i].ticks && KNOBS[i].ticks == KNOBS[j].ticks &&
            KNOBS[i].taper != KNOBS[j].taper) bad++;
      }
      CHECK(bad == 0, "Ningun mando comparte serigrafia con otro de ley distinta", (double)bad, 0.0, 0.0);
    }
    const double angs[7] = { -150.0, -90.0, -45.0, 0.0, 45.0, 90.0, 150.0 };
    const char *lab[7]   = { ".1", ".15", ".2", ".4", "1", "2", "4" };
    double worst = 0, worstAng = 0, worstLab = 0, wInv = 0;
    printf("\n    RELEASE     s       n       angulo     numero pintado\n");
    for (int i = 0; i < 7; ++i) {
      double n = knobPos(REL_V[i], *kr);
      double a = knobAngleN(n);
      if (std::fabs(n - REL_N[i]) > worst) worst = std::fabs(n - REL_N[i]);
      if (std::fabs(a - angs[i]) > worstAng) worstAng = std::fabs(a - angs[i]);
      const char *tx = kr->ticks[i].text;
      if (std::strcmp(tx, lab[i]) != 0) worstLab = 1.0;
      printf("    %6.2f s  %.4f  %+8.2f deg        %s\n", REL_V[i], n, a, tx ? tx : "(null)");
    }
    CHECK(worst < 1e-9, "RELEASE: el puntero pisa las 7 cifras (0/.2/.35/.5/.65/.8/1)",
          worst, 0.0, 1e-9);
    CHECK(worstAng < 1e-9, "RELEASE: esas 7 cifras caen en 7h/9h/10h30/12h/1h30/3h/5h",
          worstAng, 0.0, 1e-9);
    CHECK(worstLab == 0.0, "RELEASE: los numeros pintados son .1 .15 .2 .4 1 2 4",
          worstLab, 0.0, 1.0);
    // el texto pintado (segundos) cae en la posicion de su valor
    worst = 0;
    for (int t = 0; t < kr->nticks; ++t) {
      double v = atof(kr->ticks[t].text);
      double err = std::fabs(knobPos(v, *kr) - kr->ticks[t].n);
      if (err > worst) worst = err;
    }
    CHECK(worst < 1e-9, "RELEASE: cada numero pintado = posicion de su valor", worst, 0.0, 1e-9);
    for (int s = 0; s <= 400; ++s) {
      double n = s / 400.0;
      double err = std::fabs(knobPos(knobVal(n, *kr), *kr) - n);
      if (err > wInv) wInv = err;
    }
    CHECK(wInv < 1e-12, "RELEASE: knobPos y knobVal son inversas exactas", wInv, 0.0, 1e-9);
    CHECK(std::fabs(knobAngle(PARAM_DEFS[P_CMP_REL].min, *kr) + 150.0) < 1e-9 &&
          std::fabs(knobAngle(PARAM_DEFS[P_CMP_REL].max, *kr) - 150.0) < 1e-9,
          "RELEASE: 0,1 s a las 7 h y 4 s a las 5 h", 0.0, 0.0, 1e-9);
    CHECK(std::fabs(knobVal(0.5, *kr) - 0.4) < 1e-9,
          "RELEASE: a las 12 h el dial lee .4 s", knobVal(0.5, *kr), 0.4, 1e-9);
    CHECK(std::fabs(knobVal(0.65, *kr) - 1.0) < 1e-9,
          "RELEASE: a las 1h30 el dial lee 1 s", knobVal(0.65, *kr), 1.0, 1e-9);
  }

  // ---- 2d) THRESHOLD del EXPANSOR/GATE (F6.2 paso 4, 2-dic, dictado del titular):
  // -30(7h) -25(9h) -20(10h30) -12(12h) -4(1h30) +5(3h) +10(5h)  en VU.
  // Pasos desiguales (5,5,8,8,9,5 dB): con la ley LINEAL antigua el «-25» paraba a las
  // 8h15, el «-20» a las 9h30, el «-12» a las 11h30 y el «+5» a las 3h45 (acertaba los
  // extremos y el «-4»).  TAP_MAP con EXPTH_V/EXPTH_N.  CALIBRACION §38.
  {
    const KnobUI *ke = knobOf(P_EXP_THR);
    CHECK(ke && ke->taper == TAP_MAP && ke->ticks == D_EXPTHR && ke->nticks == 7 && ke->nmap == 7,
          "THRESH exp: TAP_MAP con la tabla D_EXPTHR de 7 puntos",
          ke ? (double)ke->nticks : -1.0, 7.0, 0.0);
    double wVu = 0;
    for (int i = 0; i < 7; ++i) wVu = std::max(wVu, std::fabs(EXPTH_V[i] - (EXPTH_VU[i] - 18.0)));
    CHECK(wVu < 1e-12, "THRESH exp: param dBFS = VU del frontal - 18", wVu, 0.0, 1e-9);
    // El eje de este mando va AL REVES que el del compresor: -30 VU a las 7 h, +10 a las 5 h.
    const double angs[7] = { -150.0, -90.0, -45.0, 0.0, 45.0, 90.0, 150.0 };
    const char *lab[7]   = { "-30", "-25", "-20", "-12", "-4", "+5", "+10" };
    double worst = 0, worstAng = 0, worstLab = 0, wInv = 0;
    printf("\n    THRESH exp    n       angulo     param(dBFS)   numero pintado\n");
    for (int i = 0; i < 7; ++i) {
      double n = knobPos(EXPTH_V[i], *ke);
      double a = knobAngleN(n);
      if (std::fabs(n - EXPTH_N[i]) > worst) worst = std::fabs(n - EXPTH_N[i]);
      if (std::fabs(a - angs[i]) > worstAng) worstAng = std::fabs(a - angs[i]);
      const char *tx = ke->ticks[i].text;
      if (std::strcmp(tx, lab[i]) != 0) worstLab = 1.0;
      printf("    %+6.1f VU  %.4f  %+8.2f deg   %+8.2f      %s\n", EXPTH_VU[i], n, a,
             knobVal(n, *ke), tx ? tx : "(null)");
    }
    CHECK(worst < 1e-9, "THRESH exp: el puntero pisa las 7 cifras (0/.2/.35/.5/.65/.8/1)",
          worst, 0.0, 1e-9);
    CHECK(worstAng < 1e-9, "THRESH exp: esas 7 cifras caen en 7h/9h/10h30/12h/1h30/3h/5h",
          worstAng, 0.0, 1e-9);
    CHECK(worstLab == 0.0, "THRESH exp: los numeros pintados son -30 -25 -20 -12 -4 +5 +10",
          worstLab, 0.0, 1.0);
    worst = 0;
    for (int t = 0; t < ke->nticks; ++t) {          // el texto esta en VU -> a dBFS
      double v = atof(ke->ticks[t].text) - 18.0;
      double err = std::fabs(knobPos(v, *ke) - ke->ticks[t].n);
      if (err > worst) worst = err;
    }
    CHECK(worst < 1e-9, "THRESH exp: cada numero pintado = posicion de su valor", worst, 0.0, 1e-9);
    for (int s = 0; s <= 400; ++s) {
      double n = s / 400.0;
      double err = std::fabs(knobPos(knobVal(n, *ke), *ke) - n);
      if (err > wInv) wInv = err;
    }
    CHECK(wInv < 1e-12, "THRESH exp: knobPos y knobVal son inversas exactas", wInv, 0.0, 1e-9);
    CHECK(std::fabs(knobAngle(PARAM_DEFS[P_EXP_THR].min, *ke) + 150.0) < 1e-9 &&
          std::fabs(knobAngle(PARAM_DEFS[P_EXP_THR].max, *ke) - 150.0) < 1e-9,
          "THRESH exp: -30 VU a las 7 h y +10 VU a las 5 h", 0.0, 0.0, 1e-9);
    CHECK(std::fabs(knobVal(0.5, *ke) - (-30.0)) < 1e-9,
          "THRESH exp: a las 12 h el dial lee -12 VU (-30 dBFS)", knobVal(0.5, *ke), -30.0, 1e-9);
    CHECK(std::fabs(knobVal(0.35, *ke) - (-38.0)) < 1e-9,
          "THRESH exp: a las 10h30 el dial lee -20 VU (-38 dBFS)", knobVal(0.35, *ke), -38.0, 1e-9);
    // Direccion CONTRARIA a la del compresor (los dos se llaman THRESHOLD y es facil
    // liarlos): el expansor sube con el puntero (-30 VU a las 7 h), el compresor baja
    // (+10 VU a las 7 h).  Se comprueba con la propia ley de cada mando.
    {
      const KnobUI *kc = knobOf(P_CMP_THR);
      bool expSube = knobPos(EXPTH_V[0], *ke) < knobPos(EXPTH_V[6], *ke);
      bool cmpBaja = knobPos(PARAM_DEFS[P_CMP_THR].max, *kc)
                   < knobPos(PARAM_DEFS[P_CMP_THR].min, *kc);
      CHECK(expSube && cmpBaja, "THRESH: expansor sube con el puntero, compresor baja",
            (expSube ? 1.0 : 0.0) + (cmpBaja ? 1.0 : 0.0), 2.0, 0.0);
    }
  }

  // ---- 2e) RANGE del expansor/gate (F6.2 paso 4, 2-dic, dictado del titular):
  // 0(7h) 5(9h) 10(10h30) 20(12h) 30(1h30) 35(3h) 40(5h)  dB.
  // Pasos desiguales (5,5,10,10,5,5).  Con TAP_LIN solo acertaba 0/20/40: «5» a las 8h15,
  // «10» a las 9h30, «30» a las 2h30 y «35» a las 3h45.  TAP_MAP con RNG_V/RNG_N. §39.
  {
    const KnobUI *kg = knobOf(P_EXP_RANGE);
    CHECK(kg && kg->taper == TAP_MAP && kg->ticks == D_RANGE && kg->nticks == 7 && kg->nmap == 7,
          "RANGE: TAP_MAP con la tabla D_RANGE de 7 puntos",
          kg ? (double)kg->nticks : -1.0, 7.0, 0.0);
    const double angs[7] = { -150.0, -90.0, -45.0, 0.0, 45.0, 90.0, 150.0 };
    const char *lab[7]   = { "0", "5", "10", "20", "30", "35", "40" };
    double worst = 0, worstAng = 0, worstLab = 0, wInv = 0;
    printf("\n    RANGE  dB       n       angulo     numero pintado\n");
    for (int i = 0; i < 7; ++i) {
      double n = knobPos(RNG_V[i], *kg);
      double a = knobAngleN(n);
      if (std::fabs(n - RNG_N[i]) > worst) worst = std::fabs(n - RNG_N[i]);
      if (std::fabs(a - angs[i]) > worstAng) worstAng = std::fabs(a - angs[i]);
      const char *tx = kg->ticks[i].text;
      if (std::strcmp(tx, lab[i]) != 0) worstLab = 1.0;
      printf("    %6.0f dB  %.4f  %+8.2f deg        %s\n", RNG_V[i], n, a, tx ? tx : "(null)");
    }
    CHECK(worst < 1e-9, "RANGE: el puntero pisa las 7 cifras (0/.2/.35/.5/.65/.8/1)",
          worst, 0.0, 1e-9);
    CHECK(worstAng < 1e-9, "RANGE: esas 7 cifras caen en 7h/9h/10h30/12h/1h30/3h/5h",
          worstAng, 0.0, 1e-9);
    CHECK(worstLab == 0.0, "RANGE: los numeros pintados son 0 5 10 20 30 35 40",
          worstLab, 0.0, 1.0);
    worst = 0;
    for (int t = 0; t < kg->nticks; ++t) {
      double v = atof(kg->ticks[t].text);
      double err = std::fabs(knobPos(v, *kg) - kg->ticks[t].n);
      if (err > worst) worst = err;
    }
    CHECK(worst < 1e-9, "RANGE: cada numero pintado = posicion de su valor", worst, 0.0, 1e-9);
    for (int s = 0; s <= 400; ++s) {
      double n = s / 400.0;
      double err = std::fabs(knobPos(knobVal(n, *kg), *kg) - n);
      if (err > wInv) wInv = err;
    }
    CHECK(wInv < 1e-12, "RANGE: knobPos y knobVal son inversas exactas", wInv, 0.0, 1e-9);
    CHECK(std::fabs(knobAngle(PARAM_DEFS[P_EXP_RANGE].min, *kg) + 150.0) < 1e-9 &&
          std::fabs(knobAngle(PARAM_DEFS[P_EXP_RANGE].max, *kg) - 150.0) < 1e-9,
          "RANGE: 0 dB a las 7 h (inactivo) y 40 dB a las 5 h", 0.0, 0.0, 1e-9);
    CHECK(std::fabs(knobVal(0.5, *kg) - 20.0) < 1e-9,
          "RANGE: a las 12 h el dial lee 20 dB", knobVal(0.5, *kg), 20.0, 1e-9);
    CHECK(std::fabs(knobVal(0.35, *kg) - 10.0) < 1e-9,
          "RANGE: a las 10h30 el dial lee 10 dB", knobVal(0.35, *kg), 10.0, 1e-9);
  }

  // ---- 2f) RELEASE del EXPANSOR (dictado 2-dic): .1 .15 .2 .4 1 2 4 s, igual que el del
  // compresor.  Antes tenia ley log con 5 cifras (.1/.5/1/2/4); con la log, si le hubieramos
  // pintado las 7 cifras nuevas, .15 habria caido a las 8h06 y el «1» a las 1h15. §40.
  {
    const KnobUI *kx = knobOf(P_EXP_REL);
    const double angs[7] = { -150.0, -90.0, -45.0, 0.0, 45.0, 90.0, 150.0 };
    double worst = 0, worstAng = 0, wInv = 0;
    printf("\n    RELEASE exp   s       n       angulo     numero pintado\n");
    for (int i = 0; i < 7; ++i) {
      double n = knobPos(REL_V[i], *kx);
      double a = knobAngleN(n);
      if (std::fabs(n - REL_N[i]) > worst) worst = std::fabs(n - REL_N[i]);
      if (std::fabs(a - angs[i]) > worstAng) worstAng = std::fabs(a - angs[i]);
      printf("    %6.2f s  %.4f  %+8.2f deg        %s\n", REL_V[i], n, a,
             kx->ticks[i].text ? kx->ticks[i].text : "(null)");
    }
    CHECK(worst < 1e-9, "RELEASE exp: el puntero pisa las 7 cifras", worst, 0.0, 1e-9);
    CHECK(worstAng < 1e-9, "RELEASE exp: las 7 cifras en 7h/9h/10h30/12h/1h30/3h/5h",
          worstAng, 0.0, 1e-9);
    for (int s = 0; s <= 400; ++s) {
      double n = s / 400.0;
      double err = std::fabs(knobPos(knobVal(n, *kx), *kx) - n);
      if (err > wInv) wInv = err;
    }
    CHECK(wInv < 1e-12, "RELEASE exp: knobPos y knobVal son inversas exactas", wInv, 0.0, 1e-9);
    CHECK(std::fabs(knobAngle(PARAM_DEFS[P_EXP_REL].min, *kx) + 150.0) < 1e-9 &&
          std::fabs(knobAngle(PARAM_DEFS[P_EXP_REL].max, *kx) - 150.0) < 1e-9,
          "RELEASE exp: 0,1 s a las 7 h y 4 s a las 5 h", 0.0, 0.0, 1e-9);
    CHECK(std::fabs(knobVal(0.5, *kx) - 0.4) < 1e-9,
          "RELEASE exp: a las 12 h el dial lee .4 s", knobVal(0.5, *kx), 0.4, 1e-9);
    // Con la LOG antigua, ¿donde habrian caido las cifras nuevas?  (informativo: explica
    // por que habia que cambiar la ley; ver CALIBRACION §40)
    double xlo = PARAM_DEFS[P_EXP_REL].min, xhi = PARAM_DEFS[P_EXP_REL].max;
    printf("    (log antigua: .15 -> %s, .4 -> %s, 1 -> %s)\n",
           hourOf(knobAngleN(log(REL_V[1] / xlo) / log(xhi / xlo))),
           hourOf(knobAngleN(log(REL_V[3] / xlo) / log(xhi / xlo))),
           hourOf(knobAngleN(log(REL_V[4] / xlo) / log(xhi / xlo))));
  }

  // ---- 2g) FRECUENCIA DE AGUDOS, la perilla roja (dictado 2-dic):
  // 1.5(7h) 2(9h) 5(10h30) 8(12h) 10(1h30) 14(3h) 16(5h) kHz.  Con la LOG antigua: «2» a
  // las 8h13, «5» a las 12h05, «8» a las 2h04, «10» a las 3h01 y «14» a las 4h26. §41.
  {
    const KnobUI *kf = knobOf(P_HF_FREQ);
    CHECK(kf && kf->taper == TAP_MAP && kf->ticks == D_HFF && kf->nticks == 7 && kf->nmap == 7,
          "HF freq: TAP_MAP con la tabla D_HFF de 7 puntos",
          kf ? (double)kf->nticks : -1.0, 7.0, 0.0);
    const double angs[7] = { -150.0, -90.0, -45.0, 0.0, 45.0, 90.0, 150.0 };
    const char *lab[7]   = { "1.5", "2", "5", "8", "10", "14", "16" };
    double worst = 0, worstAng = 0, worstLab = 0, wInv = 0;
    const double lo = PARAM_DEFS[P_HF_FREQ].min, hi = PARAM_DEFS[P_HF_FREQ].max;
    printf("\n    HF freq  kHz       n       angulo     numero     (log antigua)\n");
    for (int i = 0; i < 7; ++i) {
      double n = knobPos(HFF_V[i], *kf);
      double a = knobAngleN(n);
      double nlog = log(HFF_V[i] / lo) / log(hi / lo);
      if (std::fabs(n - HFF_N[i]) > worst) worst = std::fabs(n - HFF_N[i]);
      if (std::fabs(a - angs[i]) > worstAng) worstAng = std::fabs(a - angs[i]);
      const char *tx = kf->ticks[i].text;
      if (std::strcmp(tx, lab[i]) != 0) worstLab = 1.0;
      printf("    %6.1f kHz  %.4f  %+8.2f deg      %5s      %s\n", HFF_V[i] / 1000.0, n, a,
             tx ? tx : "(null)", hourOf(knobAngleN(nlog)));
    }
    CHECK(worst < 1e-9, "HF freq: el puntero pisa las 7 cifras (0/.2/.35/.5/.65/.8/1)",
          worst, 0.0, 1e-9);
    CHECK(worstAng < 1e-9, "HF freq: esas 7 cifras caen en 7h/9h/10h30/12h/1h30/3h/5h",
          worstAng, 0.0, 1e-9);
    CHECK(worstLab == 0.0, "HF freq: los numeros pintados son 1.5 2 5 8 10 14 16",
          worstLab, 0.0, 1.0);
    worst = 0;
    for (int t = 0; t < kf->nticks; ++t) {          // el texto esta en kHz
      double v = atof(kf->ticks[t].text) * 1000.0;
      double err = std::fabs(knobPos(v, *kf) - kf->ticks[t].n);
      if (err > worst) worst = err;
    }
    CHECK(worst < 1e-9, "HF freq: cada numero pintado = posicion de su valor", worst, 0.0, 1e-9);
    for (int s = 0; s <= 400; ++s) {
      double n = s / 400.0;
      double err = std::fabs(knobPos(knobVal(n, *kf), *kf) - n);
      if (err > wInv) wInv = err;
    }
    CHECK(wInv < 1e-12, "HF freq: knobPos y knobVal son inversas exactas", wInv, 0.0, 1e-9);
    CHECK(std::fabs(knobAngle(PARAM_DEFS[P_HF_FREQ].min, *kf) + 150.0) < 1e-9 &&
          std::fabs(knobAngle(PARAM_DEFS[P_HF_FREQ].max, *kf) - 150.0) < 1e-9,
          "HF freq: 1,5 kHz a las 7 h y 16 kHz a las 5 h", 0.0, 0.0, 1e-9);
    CHECK(std::fabs(knobVal(0.5, *kf) - 8000.0) < 1e-6,
          "HF freq: a las 12 h el dial lee 8 kHz", knobVal(0.5, *kf), 8000.0, 1e-3);
    CHECK(std::fabs(knobVal(0.35, *kf) - 5000.0) < 1e-6,
          "HF freq: a las 10h30 el dial lee 5 kHz", knobVal(0.35, *kf), 5000.0, 1e-3);
    // DEFAULT: regla del titular (2-dic, §42) -- TODAS las perillas del EQ arrancan a las
    // 12 h, asi que HF Freq vale 8000 Hz, la cifra serigrafiada a las 12 h.  (El antiguo
    // 4900 Hz, centro LOG del rango, con la ley a trozos caia a las 10h27: n = .345.)
    double adef = knobAngle(PARAM_DEFS[P_HF_FREQ].def, *kf);
    printf("    default %.0f Hz -> %s (%+.2f deg)\n", PARAM_DEFS[P_HF_FREQ].def, hourOf(adef), adef);
    CHECK(std::fabs(adef) < 1e-9, "HF freq: default 8 kHz = las 12 h (regla EQ al centro)",
          adef, 0.0, 1e-9);
    CHECK(std::fabs(PARAM_DEFS[P_HF_FREQ].def - 8000.0) < 1e-9,
          "HF freq: el default es la cifra serigrafiada de las 12 h (8 kHz)",
          PARAM_DEFS[P_HF_FREQ].def, 8000.0, 1e-6);
  }

  // ---- 2h) FRECUENCIA DE MEDIOS ALTOS, la perilla VERDE (dictado 2-dic):
  // .6(7h) .8(9h) 1.5(10h30) 3(12h) 4.5(1h30) 6(3h) 7(5h) kHz.  Default = 3 kHz, la cifra
  // de las 12 h (regla de §42).  No es geometrica: .6->.8 x1,33; .8->1.5 x1,875; 3->4.5
  // x1,5; 6->7 x1,17.  CALIBRACION §43.
  {
    static const char *const lab[7] = { ".6", ".8", "1.5", "3", "4.5", "6", "7" };
    check7Marks("HMF freq", P_HMF_FREQ, HMFV_V, HMFV_N, lab, 1000.0, 0.0, 3000.0, true);
    double adef = knobAngle(PARAM_DEFS[P_HMF_FREQ].def, *knobOf(P_HMF_FREQ));
    printf("    default %.0f Hz -> %s (%+.2f deg)\n", PARAM_DEFS[P_HMF_FREQ].def, hourOf(adef), adef);
    CHECK(std::fabs(adef) < 1e-9 && std::fabs(PARAM_DEFS[P_HMF_FREQ].def - 3000.0) < 1e-9,
          "HMF freq: default 3 kHz = las 12 h (regla EQ al centro)", adef, 0.0, 1e-9);
  }

  // ---- 2i) FRECUENCIA DE MEDIOS BAJOS, la perilla AZUL (dictado 2-dic):
  // .2(7h) .3(9h) .8(10h30) 1(12h) 1.5(1h30) 2(3h) 2.5(5h) kHz.  Default = 1 kHz (§42).
  // Sin progresion geometrica: .2->.3 x1,5; .3->.8 x2,67; 1->1.5 x1,5; 2->2.5 x1,25. §44.
  {
    static const char *const lab[7] = { ".2", ".3", ".8", "1", "1.5", "2", "2.5" };
    check7Marks("LMF freq", P_LMF_FREQ, LMFF_V, LMFF_N, lab, 1000.0, 0.0, 1000.0, true);
    double adef = knobAngle(PARAM_DEFS[P_LMF_FREQ].def, *knobOf(P_LMF_FREQ));
    printf("    default %.0f Hz -> %s (%+.2f deg)\n", PARAM_DEFS[P_LMF_FREQ].def, hourOf(adef), adef);
    CHECK(std::fabs(adef) < 1e-9 && std::fabs(PARAM_DEFS[P_LMF_FREQ].def - 1000.0) < 1e-9,
          "LMF freq: default 1 kHz = las 12 h (regla EQ al centro)", adef, 0.0, 1e-9);
  }

  // ---- 2j) FRECUENCIA DE GRAVES, la perilla GRIS (dictado 2-dic, el ultimo dial):
  // 30(7h) 50(9h) 100(10h30) 200(12h) 300(1h30) 400(3h) 450(5h) Hz.  Default 200 Hz (§42).
  // Con la LOG antigua: 50 a las 8h53, 100 a las 11h27, 200 a las 2h00, 300 a las 3h30 y
  // 400 (que no estaba serigrafiado) a las 4h34.  §45.
  {
    static const char *const lab[7] = { "30", "50", "100", "200", "300", "400", "450" };
    check7Marks("LF freq", P_LF_FREQ, LFF_V, LFF_N, lab, 1.0, 0.0, 200.0, true);
    double adef = knobAngle(PARAM_DEFS[P_LF_FREQ].def, *knobOf(P_LF_FREQ));
    printf("    default %.0f Hz -> %s (%+.2f deg)\n", PARAM_DEFS[P_LF_FREQ].def, hourOf(adef), adef);
    CHECK(std::fabs(adef) < 1e-9 && std::fabs(PARAM_DEFS[P_LF_FREQ].def - 200.0) < 1e-9,
          "LF freq: default 200 Hz = las 12 h (regla EQ al centro)", adef, 0.0, 1e-9);
  }

  // ---- 3) defaults de fabrica (ESPEC §2.2): angulo del puntero al abrir el plugin.
  // REGLA del titular (2-dic): TODAS las perillas del EQ a las 12 h.  En las frecuencias
  // eso es hoy la cifra serigrafiada a las 12 h (HF = 8 kHz) o, mientras el dial siga con
  // ley log, el centro logaritmo redondeado (2050/707/116 Hz -> ~0,2 grados de desvio,
  // tolerable).  Al numerar HMF/LMF/LF, su default pasa a ser la cifra de las 12 h.
  struct Exp { int param; double ang, tol; const char *what; };
  const Exp exps[] = {
    { P_HF_GAIN, 0, 1e-9, "HF gain 0 = 12 h" },
    // HF freq: default = la cifra de las 12 h (8 kHz), regla EQ al centro (2-dic, §42)
    { P_HF_FREQ, 0, 1e-9, "HF freq 8 kHz = 12 h" },
    { P_HMF_GAIN, 0, 1e-9, "HMF gain 0 = 12 h" },
    { P_HMF_FREQ, 0, 1e-9, "HMF freq 3 kHz = 12 h" },
    { P_HMF_Q, 0, 1e-9, "HMF Q 1.5 = 12 h" },
    { P_LMF_GAIN, 0, 1e-9, "LMF gain 0 = 12 h" },
    { P_LMF_FREQ, 0, 1e-9, "LMF freq 1 kHz = 12 h" },
    { P_LMF_Q, 0, 1e-9, "LMF Q 1.5 = 12 h" },
    { P_LF_GAIN, 0, 1e-9, "LF gain 0 = 12 h" },
    { P_LF_FREQ, 0, 1e-9, "LF freq 200 Hz = 12 h" },
    { P_TRIM, 0, 1e-9, "TRIM 0 dB = 12 h" },
    { P_OUT_FADER, 0, 1e-9, "SALIDA 0 = 12 h" },
    { P_DRIVE, -150, 1e-9, "DRIVE OFF = 7 h" },
    { P_HPF, -150, 1e-9, "HPF OUT = 7 h" },
    { P_LPF, -150, 1e-9, "LPF OUT = 7 h" },
    { P_RATIO, -150, 1e-9, "RATIO 1:1 = 7 h" },
    { P_CMP_THR, -150, 1e-9, "THRESH comp +10 VU (inv) = 7 h" },
    { P_CMP_REL, -150, 1e-9, "RELEASE comp 0.1 = 7 h" },
    { P_EXP_THR, -150, 1e-9, "THRESH exp -30 VU = 7 h" },
    { P_EXP_RANGE, -150, 1e-9, "RANGE 0 dB (inactivo) = 7 h" },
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
