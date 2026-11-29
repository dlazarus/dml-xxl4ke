// probe_gate_atk.cpp — APERTURA del gate/expander contra la spec real.
//
// Spec (CIRCUITO 11.1/11.5, ESPEC 7; S2/S3/S4/S5, S9):
//   "a controlled LINEAR attack time of 1.5 ms per 40 dB"   -> 26.67 dB/ms  (normal)
//   boton FAST: "100 us per 40 dB"                          -> 400   dB/ms  (fast)
// El ataque del gate es el tiempo de APERTURA (recuperacion) tras cruzar el umbral (S4).
// Ademas el detector es PROPIO y rapido (1 ms normal / 0.1 ms fast, CALIBRACION 8): el
// detector anade retardo antes de que la rampa empiece, y eso es lo que se oye como "abre
// en X ms".  Aqui se separan las dos cosas:
//   lag      : ms desde el burst hasta que la GR empieza a bajar (cruce del umbral por el
//              detector propio, con histereis de apertura incluida)
//   tasa     : dB/ms de bajada de la GR (la RAMPA lineal -> debe ser 26.67 / 400 dB/ms)
//   t_abre   : ms desde el burst hasta quedar totalmente abierto (GR <= 0.05 dB)
//   t_rampa  : ms desde que arranca la rampa hasta abrir (lo que cifra SSL)
// Se mide el bloque Dyn aislado (muestra a muestra) y se coteja end-to-end con bloques de
// 8 muestras (0.167 ms) porque con 16 no se resuelve el caso FAST.

#include "dsp.h"
#include "params.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <algorithm>
#include <cstdlib>

static int fails = 0, warns = 0;
static void CHECK(bool ok, const char *msg, double got, double want, double tol) {
  printf("  %-4s : %-54s got=%9.3f want=%9.3f (tol %.3f)\n", ok ? "ok" : "FALLO",
         msg, got, want, tol);
  if (!ok) fails = 1;
}
static void WARN(bool d, const char *msg, double got, double want) {
  if (!d) return;
  printf("  AVISO  : %-54s got=%9.3f spec=%9.3f\n", msg, got, want);
  ++warns;
}

static const double SR = 48000.0;
static const double FREQ = 1000.0;
static const double THR = -20.0;     // umbral del gate (dominio del detector)
static const double RANGE = 40.0;    // RANGE a tope = los 40 dB que cifra la spec

struct G {
  double lag = 999, rate = 0, tOpen = 999, tRamp = 999, tRampStart = 999;
  double grEnd = 0;                  // GR residual
  bool opened = false;
};

// mode: true = GATE (inf:1, abre a 0 dB), false = EXPANDER 2:1
static G runGate(bool fast, double burstDb, bool gate = true, double range = RANGE,
                 double rel = 0.2) {
  G g;
  Dyn d; d.reset();                                // gateSpec() relee el entorno en cada llamada
  d.dynOn = true; d.cmpIn = false;                 // solo puerta
  d.expIn = true; d.expThr = THR; d.expRange = range; d.expRel = rel;
  d.expGate = gate; d.expFast = fast; d.expDetTau = fast ? 0.1e-3 : 1.0e-3;
  d.cmpThr = 0; d.ratio = 1.0;                     // compresor fuera

  // PRE tiene que dar tiempo a que el polo de CIERRE (expRel) cierre del todo: con
  // RELEASE 0.2 s hacen falta ~3 tau = 0.6 s, si no la GR no llega a RANGE y la rampa
  // medida sale mas corta de lo que es.
  const int PRE = (int)((rel * 3.5 + 0.05) * SR);
  const int POST = (int)(0.050 * SR);
  const double aSil = 1e-7, aBurst = pow(10.0, burstDb / 20.0);
  double ph = 0;
  for (int i = 0; i < PRE; ++i) { d.update(aSil * sin(2 * M_PI * FREQ * ph / SR), SR); ph += 1.0; }
  double grWas = d.grExp();
  bool rampStarted = false;
  for (int i = 0; i < POST; ++i) {
    d.update(aBurst * sin(2 * M_PI * FREQ * ph / SR), SR); ph += 1.0;
    double gr = d.grExp();
    double tms = (double)i / SR * 1000.0;
    if (!rampStarted && grWas - gr > 0.02) {        // la rampa arranca
      rampStarted = true; g.tRampStart = tms; g.lag = tms;
    }
    if (rampStarted && g.rate == 0 && grWas - gr > 0) {
      double r = (grWas - gr) * SR / 1000.0;        // dB por ms
      if (r > g.rate) g.rate = r;
    }
    if (g.tOpen == 999 && gr <= 0.05) { g.tOpen = tms; g.opened = true; }
    grWas = gr;
    g.grEnd = gr;
  }
  if (rampStarted && g.opened) g.tRamp = g.tOpen - g.tRampStart;
  return g;
}

// End-to-end: XxlDSP con bloques pequenos (resolucion = bloque)
static double endToEnd(bool fast, int blk) {
  static double pv[P_NPARAMS];
  for (int i = 0; i < P_NPARAMS; ++i) pv[i] = PARAM_DEFS[i].def;
  pv[P_EQ_IN] = 0; pv[P_LPF] = 0; pv[P_HPF] = 0; pv[P_DRIVE] = 0;
  pv[P_DYN_IN] = 1; pv[P_DYN_TO] = 0;
  pv[P_CMP_THR] = 10.0;                             // compresor fuera de accion
  pv[P_EXP_THR] = THR; pv[P_EXP_RANGE] = RANGE; pv[P_EXP_MODE] = 0;  // GATE
  pv[P_EXP_FATK] = fast ? 1.0 : 0.0; pv[P_EXP_REL] = 0.2;
  XxlDSP d; d.setSampleRate(SR); d.reset(); d.refresh(pv);
  static std::vector<double> iL(blk), iR(blk), oL(blk), oR(blk);
  double *ins[2] = {iL.data(), iR.data()}, *outs[2] = {oL.data(), oR.data()};
  double ph = 0;
  for (int b = 0; b < (int)(0.2 * SR / blk); ++b) {
    for (int i = 0; i < blk; ++i) { double v = 1e-7 * sin(2 * M_PI * FREQ * ph / SR); ph += 1.0;
                                    iL[i] = v; iR[i] = v; }
    d.process(ins, outs, blk);
  }
  double amp = pow(10.0, -6.0 / 20.0), t = 0;
  for (int b = 0; b < (int)(0.05 * SR / blk); ++b) {
    for (int i = 0; i < blk; ++i) { double v = amp * sin(2 * M_PI * FREQ * ph / SR); ph += 1.0;
                                    iL[i] = v; iR[i] = v; }
    d.process(ins, outs, blk);
    t += blk / SR * 1000.0;
    if (d.grExpDb <= 0.05) return t;
  }
  return 999.0;
}

int main() {
  printf("== probe_gate_atk :: APERTURA del gate (1.5 ms/40 dB normal, 100 us/40 dB FAST) ==\n");
  printf("   gate inf:1, RANGE 40 dB, umbral -20 dBFS, burst 1 kHz a -6 dBFS, RELEASE 0.2 s\n");
  printf("   lag = deteccion; t_rampa = lo que cifra SSL; t_abre = total percibido\n");

  // A) GATE normal
  printf("\n  A) GATE normal (1.5 ms por 40 dB  =>  26.67 dB/ms)\n");
  printf("     caso            lag ms   tasa dB/ms   t_rampa ms   t_abre ms\n");
  G a = runGate(false, -6.0);
  printf("     burst -6 dBFS   %8.3f   %11.2f   %11.3f   %9.3f\n", a.lag, a.rate, a.tRamp, a.tOpen);
  CHECK(a.opened, "gate abre del todo (GR <= 0.05 dB)", a.grEnd, 0.0, 0.05);
  CHECK(fabs(a.rate - 40.0 / 1.5) < 1.5, "RAMPA normal = 40 dB en 1.5 ms (26.67 dB/ms)",
        a.rate, 26.67, 1.5);
  CHECK(a.tRamp > 1.3 && a.tRamp < 1.8, "t_rampa 1.3..1.8 ms (spec 1.5 ms/40 dB)", a.tRamp, 1.5, 0.25);
  CHECK(a.lag < 1.2, "detector propio de 1 ms: lag < 1.2 ms", a.lag, 0.5, 0.7);
  CHECK(a.tOpen < 3.0, "apertura total < 3 ms (1.5 de rampa + ~0.4 de detector)", a.tOpen, 1.9, 1.1);

  // B) GATE fast (100 us / 40 dB = 400 dB/ms; detector 0.1 ms)
  printf("\n  B) GATE FAST (100 us por 40 dB  =>  400 dB/ms)\n");
  printf("     caso            lag ms   tasa dB/ms   t_rampa ms   t_abre ms\n");
  G f = runGate(true, -6.0);
  printf("     burst -6 dBFS   %8.3f   %11.2f   %11.3f   %9.3f\n", f.lag, f.rate, f.tRamp, f.tOpen);
  CHECK(f.opened, "gate FAST abre del todo", f.grEnd, 0.0, 0.05);
  CHECK(f.rate > 350.0, "RAMPA FAST ~400 dB/ms (100 us/40 dB)", f.rate, 400.0, 50.0);
  CHECK(f.tRamp < 0.15, "t_rampa FAST < 0.15 ms (spec 100 us/40 dB)", f.tRamp, 0.10, 0.05);
  CHECK(f.tOpen < 0.4, "apertura total FAST < 0.4 ms", f.tOpen, 0.2, 0.2);

  // C) la tasa es constante con el RANGE (SSL cifra por 40 dB, no por RANGE)
  printf("\n  C) la RAMPA no cambia con el RANGE (se cifra por 40 dB)\n");
  for (double rg : {10.0, 20.0, 40.0}) {
    G x = runGate(false, -6.0, true, rg);
    printf("     RANGE %4.0f dB  tasa %8.2f dB/ms   t_rampa %7.3f ms   t_abre %7.3f ms\n",
           rg, x.rate, x.tRamp, x.tOpen);
    CHECK(fabs(x.rate - 40.0 / 1.5) < 1.5, "tasa igual con cualquier RANGE", x.rate, 26.67, 1.5);
    CHECK(fabs(x.tRamp - rg / 26.67) < 0.15, "tiempo proporcional al RANGE (lineal)",
          x.tRamp, rg / 26.67, 0.15);
  }

  // D) EXPANDER 2:1: misma rampa de apertura, objetivo menor
  //    spec (XXL_EXP_SPEC=1, defecto): GR = bajo·1,0 dB/dB -> 5 dB bajo umbral = GR 5 dB;
  //    viejo (XXL_EXP_SPEC=0): 0,5 dB/dB -> 2,5 dB
  double wD = expSpec() > 0.5 ? 5.0 : 2.5;
  printf("\n  D) EXPANDER 2:1 usa la MISMA rampa de apertura\n");
  { G e1 = runGate(false, THR - 5.0, false);  // burst 5 dB por DEBAJO del umbral -> GR wD
    printf("     expander umbral-5 dB   lag %6.3f  tasa %8.2f dB/ms  GR final %6.2f dB\n",
           e1.lag, e1.rate, e1.grEnd);
    CHECK(e1.grEnd > wD - 1.0 && e1.grEnd < wD + 1.0, "expander 2:1: 5 dB bajo umbral -> GR 5 (2.5 legacy)",
          e1.grEnd, wD, 1.0); }

  // E) cotejo end-to-end por el plugin
  printf("\n  E) end-to-end por el plugin (resolucion = tamano de bloque)\n");
  double eN = endToEnd(false, 8), eF = endToEnd(true, 8);
  printf("     normal %.3f ms (bloques de 8 = 0.167 ms)   fast %.3f ms\n", eN, eF);
  CHECK(fabs(eN - a.tOpen) < 0.5, "plugin y bloque aislado coinciden (normal)", eN, a.tOpen, 0.5);
  CHECK(eF < 0.6, "plugin: FAST abre en < 0.6 ms (limitado por el bloque de 0.167 ms)", eF, 0.35, 0.25);

  // F) HISTERESIS: la spec dice que el POTE marca la APERTURA y el CIERRE queda mas abajo
  //    ("For any given 'open' setting, the Exp/Gate will have a lower 'close' threshold").
  //    DEFECTO desde 29-nov (decision del usuario) = spec.  XXL_GATE_SPEC=0 trae el modo viejo
  //    (aprobado a oido en sesion 5-6): abre a pote+histesis y cierra en el pote.
  printf("\n  F) HISTERESIS: que marca el pote (spec=DEFECTO vs viejo)\n");
  auto openAt = [](double db) { return runGate(false, db).opened; };
  auto holdAfter = [](double fromDb, double toDb) {
    Dyn d; d.reset();
    d.dynOn = true; d.cmpIn = false; d.expIn = true; d.expGate = true;
    d.expThr = THR; d.expRange = RANGE; d.expRel = 0.05; d.expFast = false; d.expDetTau = 1e-3;
    d.cmpThr = 0; d.ratio = 1.0;
    double ph = 0;
    for (int i = 0; i < (int)(0.3 * SR); ++i) { d.update(pow(10.0, fromDb / 20.0) * sin(2 * M_PI * FREQ * ph / SR), SR); ph += 1.0; }
    for (int i = 0; i < (int)(0.3 * SR); ++i) { d.update(pow(10.0, toDb / 20.0) * sin(2 * M_PI * FREQ * ph / SR), SR); ph += 1.0; }
    return d.grExp();
  };
  for (int spec = 0; spec <= 1; ++spec) {
    setenv("XXL_GATE_SPEC", spec ? "1" : "0", 1);
    bool o2 = openAt(THR + 2.0), o8 = openAt(THR + 8.0);
    double hold = holdAfter(THR + 8.0, THR - 2.0);      // de abierto a 2 dB por debajo del pote
    printf("     XXL_GATE_SPEC=%d : pote+2 %s | pote+8 %s | a pote-2 sigue GR %6.2f dB\n",
           spec, o2 ? "ABRE" : "cierra", o8 ? "ABRE" : "cierra", hold);
    if (spec) {
      CHECK(o2, "SPEC (defecto): el pote marca la APERTURA (pote+2 abre)", o2 ? 1.0 : 0.0, 1.0, 0.0);
      CHECK(hold < 1.0, "SPEC (defecto): bajo el pote sigue ABIERTA hasta pote-hystesis",
            hold, 0.0, 1.0);
    } else {
      CHECK(!o2, "viejo (XXL_GATE_SPEC=0): hay que pasar pote+histesis para abrir",
            o2 ? 1.0 : 0.0, 0.0, 0.0);
      CHECK(hold > 20.0, "viejo: cierra en cuanto baja del pote", hold, RANGE, 5.0);
    }
  }
  // y SIN botador en el entorno tiene que dar la spec (el defecto se adopto el 29-nov)
  unsetenv("XXL_GATE_SPEC");
  bool o2 = openAt(THR + 2.0), hold = holdAfter(THR + 8.0, THR - 2.0) < 1.0;
  printf("     sin env (defecto)  : pote+2 %s | a pote-2 sigue abierta %s\n",
         o2 ? "ABRE" : "cierra", hold ? "SI" : "NO");
  CHECK(o2, "DEFECTO sin botador = spec (pote marca la apertura)", o2 ? 1.0 : 0.0, 1.0, 0.0);
  CHECK(hold, "DEFECTO sin botador = cierre abajo del pote", hold ? 1.0 : 0.0, 1.0, 0.0);

  printf("\n  == contra la spec ==\n");
  printf("     normal: rampa medida %.2f dB/ms -> 40 dB en %.3f ms   (spec 1.5 ms/40 dB)\n",
         a.rate, a.tRamp);
  printf("     FAST  : rampa medida %.2f dB/ms -> 40 dB en %.3f ms   (spec 0.100 ms/40 dB)\n",
         f.rate, f.tRamp);
  printf("     total percibido: %.2f ms normal, %.3f ms FAST (el detector propio anade ~%.2f ms\n",
         a.tOpen, f.tOpen, a.lag);
  printf("     y ~%.3f ms en FAST: es la deteccion de 1 ms / 0.1 ms, no la rampa)\n", f.lag);
  printf("     (%d aviso(s))\n", warns);
  printf(fails ? "\nprobe_gate_atk: HAY FALLOS\n" : "\nprobe_gate_atk: TODO OK\n");
  return fails;
}
