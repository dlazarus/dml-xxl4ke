#pragma once

// Version del plugin: unica fuente (descriptor CLAP + esquina inf. der. del frontal).
#define DML_VERSION "0.1.0"

// Geometría del frontal — Apolo XXL 4k E (docs/ESPEC.md §3).
// Lógico 408x546 (3 paneles de 136x546), escala 1.5 → ventana 612x819 px.
//
// SESIÓN 3 (F5): frontal con la DISPOSICIÓN RELATIVA del original (decisión del
// usuario): en cada banda de EQ la perilla de la IZQUIERDA es siempre la
// GANANCIA, a la DERECHA el selector de FRECUENCIA y ABAJO el FACTOR Q (o el
// conmutador BELL en LF/HF), como en la mesa y en los frontales UAD/Waves/PA.
// Dinámica: DYN IN + LINK arriba; bloque COMPRESS (RATIO/THRESH/RELEASE/FAST);
// bloque EXPAND (GATE-EXP, EXP THR, RANGE, EXP REL, F.ATK, DYN TO). Filtros
// arriba con sus dos botones de ruteo. Panel 3: INPUT (TRIM/DRIVE con OFF) +
// medidor DOBLE (GATE | COMP, escala 20/14/10/6/3) + OUTPUT/Ø/IN.
// Diales con serigrafía numerada y líneas blancas de separación de secciones.
#include "params.h"
#include <cmath>

static const double UI_SCALE = 1.5;
static const int UI_W = 408;
static const int UI_H = 546;
static const int WIN_W = 612;               // 408 * 1.5
static const int WIN_H = 819;               // mismo alto que el Neve 1073

static const double PANEL_RAD = 10.0;
static const double PANEL_W = 136.0;        // 3 paneles

// ---- knobs ------------------------------------------------------------------
enum KnobColor { KC_GRAY = 0, KC_RED, KC_GREEN, KC_BLUE, KC_BLACK, KC_WHITE,
                 KC_BROWN };

// Serigrafía de la falda: texto en la posición normalizada n (0 = las 7h,
// 0.5 = las 12h, 1 = las 5h) del recorrido del eje. Esas posiciones son las
// REALES del eje (ver knobPos): lineales o log según el taper, e invertidas
// cuando el eje va al revés (THRESHOLD, Q).
struct DialTick { const char *text; double n; };

// Ley del eje (param → posición n del puntero). Además del barrido SSL
// (min a las 7h, 0/centro arriba, max a las 5h) soporta:
//   TAP_LOG    posición logarítmica (potes log reales: frecuencia, release)
//   TAP_MAP    ley a trozos por la tabla (valores,n) del propio mando: HPF, LPF y RATIO
//   TAP_INV    invertido: el máximo a las 7h y el mínimo a las 5h — THRESHOLD
//              (+10 a la izquierda, −20 a la derecha = más compresión horarios)
//              y Q (3 a la izquierda, 0.5 a la derecha, como los frontales
//              UAD/Waves/PA). El LPF se invierte dentro de su propia ley de Hz
//              (ver dsp.h lpfHzFromKnob), no aquí.
enum { TAP_LIN = 0, TAP_LOG = 1, TAP_INV = 2, TAP_INVLOG = 3, TAP_QMAP = 4,
       TAP_MAP = 5,     // ley a trozos por la tabla mapv/mapn del propio mando
       TAP_MAPDEC = 6 };  // idem, pero con la tabla de valores DECRECIENTE (eje al revés:
                          //  THRESHOLD, que sube en VU hacia las 7h). Ver decPos/decVal.

// interpolacion lineal a trozos (tabla con xs estrictamente creciente)
static inline double interpFwd(double v, const double *xs, const double *ys, int n) {
  if (n <= 1 || v <= xs[0]) return ys[0];
  if (v >= xs[n - 1]) return ys[n - 1];
  for (int i = 0; i < n - 1; ++i)
    if (v <= xs[i + 1])
      return ys[i] + (ys[i + 1] - ys[i]) * (v - xs[i]) / (xs[i + 1] - xs[i]);
  return ys[n - 1];
}

// F6.2 paso 4 (30-nov, titular): el Q del frontal UAD va 3(7h) 2(10h30) 1.5(12h)
// 1(1h30) .5(5h) -- simetrico.  La ley lineal invertida vieja (0.5..3) no pasaba por
// ahi (2 caia a las 11h, 1.5 a las 12h36).  TAP_QMAP = ley de puntero lineal a trozos.
// F6.4 (sesion 13, titular): la mesa real llega a Q 4 (S2 Revival "0.5 to 4") aunque el
// frontal solo serigrafa hasta 3.  La LEY pasa a 6 puntos: 0.5..2 SIGUE intacta
// (.5·5h, 1·1h30, 1.5·12h, 2·10h30) y la zona baja concentra el resto: 3 cae a las 9h
// (sin numero pintado) y 4 al tope, a las 7h -- donde esta el "3" serigrafiado.  Eso es
// la mesa de verdad: el frontal dice 3 y el fondo real del pote vale 4.  El param va
// 0.5..4.0 (params.h); el techo de campana (Rev.4 15->18 dB) se interpola en 0.5..4.
// Interpolación lineal a trozos para mandos cuyo eje va AL REVÉS: la tabla de valores
// V es DECRECIENTE mientras las posiciones N crecen (Q: 3(7h)…0.5(5h); THRESHOLD:
// +10 VU(7h)…-20 VU(5h)).  OJO con la condición de entrada del tramo: hay que entrar
// cuando v >= V[i+1] (con `v <= V[i]` se entraba SIEMPRE en el tramo 0 y la ley salía
// lineal con la pendiente del primer tramo -- el bug real del Q, 30-nov, CALIBRACION §31).
static inline double decPos(double v, const double *V, const double *N, int n) {
  if (v >= V[0]) return N[0];
  if (v <= V[n - 1]) return N[n - 1];
  for (int i = 0; i < n - 1; ++i)
    if (v >= V[i + 1])
      return N[i] + (N[i + 1] - N[i]) * (V[i] - v) / (V[i] - V[i + 1]);
  return N[n - 1];
}
static inline double decVal(double p, const double *V, const double *N, int n) {
  if (p <= N[0]) return V[0];
  if (p >= N[n - 1]) return V[n - 1];
  for (int i = 0; i < n - 1; ++i)
    if (p <= N[i + 1])
      return V[i] + (V[i + 1] - V[i]) * (p - N[i]) / (N[i + 1] - N[i]);
  return V[n - 1];
}

static const double QMAP_V[6] = { 4.0, 3.0, 2.0, 1.5, 1.0, 0.5 };  // decreciente (F6.4)
static const double QMAP_N[6] = { 0.0, 0.20, 0.35, 0.50, 0.65, 1.0 };
static inline double qPos(double v) { return decPos(v, QMAP_V, QMAP_N, 6); }
static inline double qVal(double n) { return decVal(n, QMAP_V, QMAP_N, 6); }

struct KnobUI {
  int param;
  double cx, cy, r;
  const char *label;       // serigrafía bajo el eje (nullptr = sin nombre)
  int color;               // KnobColor
  int steps;               // -1 = continuo, >=2 = tecla/botón (2 o 3 posiciones)
  double bw;               // ancho de tecla (0 = 40 por defecto)
  int taper;               // TAP_*
  const DialTick *ticks;   // serigrafía numerada (nullptr = solo puntos)
  int nticks;
  // TAP_MAP (F6.2 paso 4): ley del puntero lineal a trozos por puntos (valor,n) del
  // frontal. Agregados sin estos campos = 0/nullptr (ningún mando salvo HPF lo usa).
  int nmap;
  const double *mapv;      // valores, creciente
  const double *mapn;      // posiciones n, creciente
  double ldy;              // offset vertical del nombre bajo el mando.  30-nov: HPF/LPF
                           //  llevaban -4 (iban ya subidos); F6.2 paso 9 (2-dic) SUBIO el
                           //  offset global de 18 a 11.5, asi que ese extra se PUSO A 0 para
                           //  que los filtros queden igual que el resto)
};

// Barrido 300° PASANDO POR ARRIBA con hueco abajo: n=0 → las 7h (−150°),
// n=0.5 → las 12h, n=1 → las 5h (+150°). Ángulos medidos desde "arriba",
// + = horario (como polar() en gui.cpp).
static inline double knobAngleN(double n) {
  if (n < 0) n = 0; if (n > 1) n = 1;
  return -150.0 + 300.0 * n;
}

static inline double knobPos(double v, const KnobUI &k) {
  const ParamDef &d = PARAM_DEFS[k.param];
  double n;
  if (k.taper == TAP_QMAP) return qPos(v);
  if (k.taper == TAP_MAP)  return interpFwd(v, k.mapv, k.mapn, k.nmap);
  if (k.taper == TAP_MAPDEC) return decPos(v, k.mapv, k.mapn, k.nmap);
  if (k.taper == TAP_LOG || k.taper == TAP_INVLOG) {
    double lo = d.min > 1e-9 ? d.min : 1e-9;
    n = log((v < lo ? lo : v) / lo) / log(d.max / lo);
  } else {
    n = (v - d.min) / (d.max - d.min);
  }
  if (k.taper == TAP_INV || k.taper == TAP_INVLOG) n = 1.0 - n;
  return n;
}
static inline double knobVal(double n, const KnobUI &k) {   // inverse de knobPos
  const ParamDef &d = PARAM_DEFS[k.param];
  if (k.taper == TAP_QMAP) { double v = qVal(n); return v < d.min ? d.min : (v > d.max ? d.max : v); }
  if (k.taper == TAP_MAPDEC) { double v = decVal(n, k.mapv, k.mapn, k.nmap);
                               return v < d.min ? d.min : (v > d.max ? d.max : v); }
  if (k.taper == TAP_MAP)  { double v = interpFwd(n, k.mapn, k.mapv, k.nmap);
                             return v < d.min ? d.min : (v > d.max ? d.max : v); }
  if (k.taper == TAP_INV || k.taper == TAP_INVLOG) n = 1.0 - n;
  double v;
  if (k.taper == TAP_LOG || k.taper == TAP_INVLOG) {
    double lo = d.min > 1e-9 ? d.min : 1e-9;
    v = lo * pow(d.max / lo, n);
  } else {
    v = d.min + n * (d.max - d.min);
  }
  if (v < d.min) v = d.min;
  if (v > d.max) v = d.max;
  return v;
}
static inline double knobAngle(double v, const KnobUI &k) { return knobAngleN(knobPos(v, k)); }

// posición normalizada bajo una ley log / lineal (para escribir los diales)
static inline double logPos(double mn, double mx, double v) {
  return log(v / mn) / log(mx / mn);
}
static inline double linPos(double mn, double mx, double v) { return (v - mn) / (mx - mn); }

// ---- diales (serigrafía numerada) ------------------------------------------
// TRIM y ganancias: posiciones lineales; las marcas ±15 caen donde caen con
// rango ±18 (la mesa marca ±15 en shelf y ±18 en bell).
// TRIM y SALIDA: lineales +-20 dB
// F6.2 paso 4 (30-nov, OK del titular en el patron gain): 3 valores 7h/12h/5h
static const DialTick D_TRIM[] = {                                     {"-20", 0.0000},
                                    {"0", 0.5000},
                                    {"+20", 1.0000} };

// DRIVE: 0 = OFF (las 7 h)
static const DialTick D_DRIVE[] = {                                     {"OFF", 0.0000},
                                    {"MAX", 1.0000} };

// Ganancias EQ: recorrido +-18 dB (la mesa serigrafia +-15)
// F6.2 paso 4 (30-nov): 3 valores en las 7h/12h/5h, como la referencia UAD (medido en
// docs/ref/uad.webp: HF = 0 arriba, -15 en las 7h, +15 en las 5h, «dB» abajo).  La ley
// sigue siendo ±18 (params.h; ESPEC: shelf ±15 / bell ±18): la serigrafía de la mesa
// marca ±15 y la campana llega a ±18 -- igual que en la mesa/UAD reales.
static const DialTick D_GAIN[] = {                                     {"-15", 0.0000},
                                    {"0", 0.5000},
                                    {"+15", 1.0000} };

// HPF -- F6.2 paso 4 (30-nov, titular): 7 numeros en las posiciones fijas de patron
// (7h/9h/10h30/12h/1h30/3h/5h) con los valores de la mesa: OUT 20 70 120 200 300 350.
// El puntero usa TAP_MAP para pisar exacto esos puntos (ver HPF_T/HPF_N abajo).
static const DialTick D_HPF[] = {                                     {"OUT", 0.0000},
                                    {"20", 0.2000},
                                    {"70", 0.3500},
                                    {"120", 0.5000},
                                    {"200", 0.6500},
                                    {"300", 0.8000},
                                    {"350", 1.0000} };
// Ley del puntero del HPF (GUI; la ley Hz del DSP NO cambia -- hpfHzFromKnob(t) sigue
// 20*25^t, t=param).  Tabla t<->n (t(Hz)=ln(Hz/20)/ln25): OUT ocupa 7h-9h (t<=1e-4),
// 20 Hz en las 9h, y 350 Hz en las 5h.  Consecuencia del patron pedido: el tope del
// DIAL es 350 Hz (500 ya no se alcanza girando; el param 0..1 por host/automation y
// el boton x3 siguen intactos).
static const double HPF_T[7] = { 0.0, 1e-4, 0.3892, 0.5566, 0.7153, 0.8413, 0.8873 };
static const double HPF_N[7] = { 0.0, 0.20, 0.35,   0.50,   0.65,   0.80,   1.00 };

// LPF INVERTIDO -- F6.2 paso 4 (30-nov, titular): patron de 7 (7h/9h/10h30/12h/1h30/
// 3h/5h) con valores OUT 12 8 5 4 3.5 3 (kHz).  Puntero TAP_MAP por la tabla LPF_T/N.
// La ley Hz del DSP NO cambia: lpfHzFromKnob(t) sigue 22000*(3000/22000)^t; las 5h son
// t=1 = 3 kHz exacto, asique el recorrido sigue 22k->3k (sin el recorte que hubo en HPF).
static const DialTick D_LPF[] = {                                     {"OUT", 0.0000},
                                    {"12", 0.2000},
                                    {"8", 0.3500},
                                    {"5", 0.5000},
                                    {"4", 0.6500},
                                    {"3.5", 0.8000},
                                    {"3", 1.0000} };
// t(Hz) = ln(22000/Hz)/ln(22000/3000):  12k=0.3042  8k=0.5077  5k=0.7436  4k=0.8556
// 3.5k=0.9226  3k=1
static const double LPF_T[7] = { 0.0, 0.3042, 0.5077, 0.7436, 0.8556, 0.9226, 1.0 };
static const double LPF_N[7] = { 0.0, 0.20,   0.35,   0.50,   0.65,   0.80,   1.0 };

// RATIO (F6.2 paso 4, 1-dic: el titular dicta 1 2 3 5 8 20 «∞» y la foto de UAD lo
// confirma; la tabla vieja 1/2/4/8/16/20 era ley LOG pura y el 20 caia a las 5 h).
// Patron de 7 posiciones, el mismo de HPF/LPF: 1(7h) 2(9h) 3(10h30) 5(12h) 8(1h30)
// 20(3h) ∞(5h).  El puntero usa TAP_MAP (RAT_V/RAT_N) para pisar exacto esas 7 cifras.
// El «∞» del fondo = param RATIO_TOP (100:1, techo interno; ver params.h).
static const DialTick D_RATIO[] = {                                     {"1", 0.0000},
                                    {"2", 0.2000},
                                    {"3", 0.3500},
                                    {"5", 0.5000},
                                    {"8", 0.6500},
                                    {"20", 0.8000},
                                    {"∞", 1.0000} };
static const double RAT_V[7] = { 1.0,  2.0,  3.0,  5.0,  8.0,  20.0, RATIO_TOP };
static const double RAT_N[7] = { 0.0,  0.20, 0.35, 0.50, 0.65, 0.80, 1.00 };

// THRESHOLD del compresor -- F6.2 paso 4 (1-dic, dictado del titular): el frontal lleva
//   +10(7h)  +5(9h)  0(10h30)  -5(12h)  -10(1h30)  -15(3h)  -20(5h)
// en VU (0 VU = -18 dBFS; SMPTE/EBU, ESPEC §2).  Son 7 cifras a PASOS IGUALES de 5 dB,
// pero las 7 posiciones del patron NO estan equiespaciadas (0 / .20 / .35 / .50 / .65 /
// .80 / 1): con la ley LINEAL invertida de antes (+10 y -20 si caian bien) el «+5» paraba
// a las 8h40, el «0» a las 10h20, el «-10» a las 1h40 y el «-15» a las 3h20 -- el puntero
// no pisaba la serigrafia (y faltaban las cifras -5 y -15).  Puntero TAP_MAPDEC (tabla DECRECIENTE, como
// el Q) por THR_V/THR_N: pisa exacto las 7 cifras.  El VALOR del param no cambia: sigue
// siendo dBFS -38..-8 (lo que come el DSP y lo que mueve el host); solo es la curva
// angulo<->valor del mando.  CALIBRACION §36.
static const double THR_VU[7] = { 10.0, 5.0, 0.0, -5.0, -10.0, -15.0, -20.0 };
static const double THR_V[7]  = { -8.0, -13.0, -18.0, -23.0, -28.0, -33.0, -38.0 };
                                  // = THR_VU - 18 (0 dB VU = -18 dBFS)
static const double THR_N[7]  = { 0.0, 0.20, 0.35, 0.50, 0.65, 0.80, 1.00 };
// (probe_dials comprueba que THR_V == THR_VU - 18 para los 7 puntos)
static const DialTick D_THR[] = {                                     {"+10", 0.0000},
                                    {"+5", 0.2000},
                                    {"0", 0.3500},
                                    {"-5", 0.5000},
                                    {"-10", 0.6500},
                                    {"-15", 0.8000},
                                    {"-20", 1.0000} };

// RELEASE del COMPRESOR -- F6.2 paso 4 (2-dic, dictado del titular): el frontal lleva
//   .1(7h)  .15(9h)  .2(10h30)  .4(12h)  1(1h30)  2(3h)  4(5h)   en segundos.
// No es una progresion geometrica (.1→.15→.2 son x1,5 y x1,33; .4→1 es x2,5), asi que la
// ley LOG exacta que usabamos no podia pisar esas 7 cifras: medido con knobPos, con la log
// el «.15» paraba a las 8h06, el «.2» a las 8h53, el «.4» a las 10h45, el «1» a las 1h15 y
// el «2» a las 3h07 (solo acertaba .1 y 4, los extremos).  Puntero TAP_MAP (valores CRECIENTES,
// como RATIO/HPF): lineal a trozos entre las 7 cifras, exacto en ellas.  El VALOR del param
// no cambia: 0,1..4 s con def 0,1 s a las 7 h; es solo la curva angulo<->valor del mando.
// CALIBRACION §37.
static const double REL_V[7]  = { 0.1, 0.15, 0.2, 0.4, 1.0, 2.0, 4.0 };
static const double REL_N[7]  = { 0.0, 0.20, 0.35, 0.50, 0.65, 0.80, 1.00 };
static const DialTick D_REL[] = {                                     {".1", 0.0000},
                                    {".15", 0.2000},
                                    {".2", 0.3500},
                                    {".4", 0.5000},
                                    {"1", 0.6500},
                                    {"2", 0.8000},
                                    {"4", 1.0000} };

// RELEASE del EXPANSOR (2-dic, dictado del titular): las MISMAS 7 cifras y la MISMA ley que
// el del compresor -- .1(7h) .15(9h) .2(10h30) .4(12h) 1(1h30) 2(3h) 4(5h), TAP_MAP con
// REL_V/REL_N y la tabla D_REL.  En la mesa los dos potenciometros de release son identicos
// (0,1..4 s), asi que aqui SI comparten frontal y ley: es el unico caso del proyecto en que
// dos mandos comparten tabla, y es legitimo porque comparten tambien la ley.
// OJO con la historia: D_REL la compartian ANTES con leyes DISTINTAS (log el del expansor,
// TAP_MAP el del compresor) y eso pintaba las cifras del expansor en angulos falsos -- el
// mismo bug del Q.  Por eso la tabla propia D_EXPREL (log) se ha BORRADO y probe_dials
// comprueba que los dos release usen la MISMA ley con la MISMA tabla (CALIBRACION §40).

// THRESHOLD del EXPANSOR/GATE -- F6.2 paso 4 (2-dic, dictado del titular): el frontal lleva
//   -30(7h)  -25(9h)  -20(10h30)  -12(12h)  -4(1h30)  +5(3h)  +10(5h)   en VU.
// Pasos DESIGUALES (5, 5, 8, 8, 9, 5 dB), como en la mesa: la escala del expansor se
// comprime arriba.  Con la ley LINEAL antigua solo acertaba los extremos y el «-4» (que
// caia justo a las 1h30): medido con knobPos, el «-25» paraba a las 8h15, el «-20» a las
// 9h30, el «-12» a las 11h30 y el «+5» a las 3h45.  Puntero TAP_MAP (valores CRECIENTES,
// como RATIO y el RELEASE del compresor): lineal a trozos entre las 7 cifras, exacto en
// ellas.  El param no cambia: dBFS -48..-8 (-30..+10 VU) con def -48 = -30 VU a las 7 h.
// Ojo: el eje va AL REVES que el del THRESHOLD del compresor (aqui -30 esta a la
// izquierda; alli +10).  CALIBRACION §38.
static const double EXPTH_VU[7] = { -30.0, -25.0, -20.0, -12.0, -4.0, 5.0, 10.0 };
static const double EXPTH_V[7]  = { -48.0, -43.0, -38.0, -30.0, -22.0, -13.0, -8.0 };
                                  // = EXPTH_VU - 18 (0 dB VU = -18 dBFS)
static const double EXPTH_N[7]  = { 0.0, 0.20, 0.35, 0.50, 0.65, 0.80, 1.00 };
static const DialTick D_EXPTHR[] = {                                    {"-30", 0.0000},
                                    {"-25", 0.2000},
                                    {"-20", 0.3500},
                                    {"-12", 0.5000},
                                    {"-4", 0.6500},
                                    {"+5", 0.8000},
                                    {"+10", 1.0000} };

// RANGE del expansor/gate -- F6.2 paso 4 (2-dic, dictado del titular): el frontal lleva
//   0(7h)  5(9h)  10(10h30)  20(12h)  30(1h30)  35(3h)  40(5h)   en dB de cierre.
// Pasos desiguales (5,5,10,10,5,5 dB: la zona de arriba, la del gate casi total, va mas
// apretada).  Con la ley LINEAL antigua solo acertaba 0, 20 y 40; medido con knobPos, el
// «5» paraba a las 8h15, el «10» a las 9h30, el «30» a las 2h30 y el «35» a las 3h45.
// Puntero TAP_MAP (valores crecientes, como RATIO/RELEASE/THRESH-exp): lineal a trozos por
// las 7 cifras, exacto en ellas.  El param no cambia: 0..40 dB con def 0 (inactivo) a las
// 7 h.  CALIBRACION §39.
static const double RNG_V[7]  = { 0.0, 5.0, 10.0, 20.0, 30.0, 35.0, 40.0 };
static const double RNG_N[7]  = { 0.0, 0.20, 0.35, 0.50, 0.65, 0.80, 1.00 };
static const DialTick D_RANGE[] = {                                     {"0", 0.0000},
                                    {"5", 0.2000},
                                    {"10", 0.3500},
                                    {"20", 0.5000},
                                    {"30", 0.6500},
                                    {"35", 0.8000},
                                    {"40", 1.0000} };

// Frecuencia de GRAVES (perilla GRIS) -- F6.2 paso 4 (2-dic, dictado del titular, el ultimo
// dial por numerar):  30(7h)  50(9h)  100(10h30)  200(12h)  300(1h30)  400(3h)  450(5h)  Hz.
// Antes 6 numeros con ley LOG exacta; las 7 posiciones nuevas siguen sin ser geometricas
// (30->50 x1,67; 50->100 x2; 200->300 x1,5; 400->450 x1,125), asi que el puntero pasa a
// TAP_MAP (Hz crecientes), como HF/HMF/LMF.  Default = la cifra de las 12 h = 200 Hz
// (regla del titular, §42).  El param sigue en Hz 30..450; el DSP come Hz reales. §45.
static const double LFF_V[7] = { 30.0, 50.0, 100.0, 200.0, 300.0, 400.0, 450.0 };
static const double LFF_N[7] = { 0.0, 0.20, 0.35, 0.50, 0.65, 0.80, 1.00 };
static const DialTick D_LFF[] = {                                     {"30", 0.0000},
                                    {"50", 0.2000},
                                    {"100", 0.3500},
                                    {"200", 0.5000},
                                    {"300", 0.6500},
                                    {"400", 0.8000},
                                    {"450", 1.0000} };

// Frecuencia de MEDIOS BAJOS (la perilla AZUL) -- F6.2 paso 4 (2-dic, dictado del titular):
//   .2(7h)  .3(9h)  .8(10h30)  1(12h)  1.5(1h30)  2(3h)  2.5(5h)   en kHz.
// Otra vez sin progresion geometrica (.2->.3 x1,5; .3->.8 x2,67; 1->1.5 x1,5; 2->2.5 x1,25):
// la TAP_LOG de 200..2500 Hz solo acertaba los extremos.  TAP_MAP (Hz crecientes), como HF y
// HMF.  Default = la cifra de las 12 h = 1 kHz (regla del titular, §42).  El param sigue en
// Hz 200..2500 y el DSP come Hz reales.  CALIBRACION §44.
static const double LMFF_V[7] = { 200.0, 300.0, 800.0, 1000.0, 1500.0, 2000.0, 2500.0 };
static const double LMFF_N[7] = { 0.0, 0.20, 0.35, 0.50, 0.65, 0.80, 1.00 };
static const DialTick D_LMF[] = {                                     {".2", 0.0000},
                                    {".3", 0.2000},
                                    {".8", 0.3500},
                                    {"1", 0.5000},
                                    {"1.5", 0.6500},
                                    {"2", 0.8000},
                                    {"2.5", 1.0000} };

// Frecuencia de MEDIOS ALTOS (la perilla VERDE) -- F6.2 paso 4 (2-dic, dictado del titular):
//   .6(7h)  .8(9h)  1.5(10h30)  3(12h)  4.5(1h30)  6(3h)  7(5h)   en kHz.
// Tampoco es geometrica (.6->.8 x1,33; .8->1.5 x1,875; 3->4.5 x1,5; 6->7 x1,17): la ley LOG
// exacta (600..7000 Hz) solo acertaba los extremos.  Puntero TAP_MAP (Hz crecientes), como
// HF.  El default es la cifra de las 12 h -- 3 kHz -- por la regla del titular (CALIBRACION
// §42/§43).  El param sigue en Hz 600..7000 y el DSP come Hz reales.
static const double HMFV_V[7] = { 600.0, 800.0, 1500.0, 3000.0, 4500.0, 6000.0, 7000.0 };
static const double HMFV_N[7] = { 0.0, 0.20, 0.35, 0.50, 0.65, 0.80, 1.00 };
static const DialTick D_HMF[] = {                                     {".6", 0.0000},
                                    {".8", 0.2000},
                                    {"1.5", 0.3500},
                                    {"3", 0.5000},
                                    {"4.5", 0.6500},
                                    {"6", 0.8000},
                                    {"7", 1.0000} };

// Frecuencia de AGUDOS (la perilla ROJA) -- F6.2 paso 4 (2-dic, dictado del titular):
//   1.5(7h)  2(9h)  5(10h30)  8(12h)  10(1h30)  14(3h)  16(5h)   en kHz.
// La serigrafia de la mesa NO es geometrica (1,5->2 es x1,33; 2->5 x2,5; 10->14 x1,4), asi
// que la ley LOG exacta no podia pisar esas 7 cifras: medido con knobPos, el «2» paraba a
// las 8h13, el «5» a las 12h05, el «8» a las 2h04, el «10» a las 3h01 y el «14» a las 4h26.
// Puntero TAP_MAP (valores CRECIENTES, en Hz): lineal a trozos por las 7 cifras del frontal,
// exacto en ellas.  El param sigue en Hz 1500..16000 y el DSP come Hz reales: no cambia la
// ley del estante de agudos, solo la curva angulo<->valor del mando.  CALIBRACION §41.
static const double HFF_V[7]  = { 1500.0, 2000.0, 5000.0, 8000.0, 10000.0, 14000.0, 16000.0 };
static const double HFF_N[7]  = { 0.0, 0.20, 0.35, 0.50, 0.65, 0.80, 1.00 };
static const DialTick D_HFF[] = {                                     {"1.5", 0.0000},
                                    {"2", 0.2000},
                                    {"5", 0.3500},
                                    {"8", 0.5000},
                                    {"10", 0.6500},
                                    {"14", 0.8000},
                                    {"16", 1.0000} };

// Q INVERTIDO -- SERIGRAFIA intacta (referencia UAD: 3/2/1.5/1/.5 = 7h/10h30/12h/1h30/5h).
// F6.2 paso 4 (30-nov): el puntero pasaba exacto por esos 5 puntos (ley de 5).
// F6.4 (sesion 13): la LEY pasa a 6 puntos -- 4(7h) 3(9h) 2(10h30) 1.5(12h) 1(1h30) .5(5h)
// -- y la serigrafia NO se toca: el "3" pintado a las 7h queda como fachada (a las 7h el
// Q REAL es 4, como en la mesa, que serigrafa 3 y electricamente llega a 4; el 3 real cae
// a las 9h, sin numero pintado).  El "2", "1.5", "1" y ".5" siguen pisando su cifra exacta.
static const DialTick D_Q[] = {                                     {"3", 0.0000},
                                    {"2", 0.3500},
                                    {"1.5", 0.5000},
                                    {"1", 0.6500},
                                    {".5", 1.0000} };

// SALIDA -20..+20 dB, igual que el TRIM (sesion 4: se quita el -inf)
// SALIDA: 3 valores (F6.2 paso 4, 30-nov), igual que TRIM
static const DialTick D_OUT[] = {                                     {"-20", 0.0000},
                                    {"0", 0.5000},
                                    {"+20", 1.0000} };
// columnas de panel
#define PC_L(p) ((p) * PANEL_W + 38.0)
#define PC_R(p) ((p) * PANEL_W + 98.0)

// cabeceras de sección (y del texto; el filete blanco va 8.5 px más abajo)
static const double Y_FILTERS  = 17.0,                    // regla a 25.5
                    Y_DYN      = 157.0;                   // cabecera DYNAMICS, regla 165.5
// (F6.2 paso 1: 150 -> 157 para que quepan debajo del LPF la tecla /3 y su LED
//  sin tocar la cabecera; el bloque de dinámica debajo no se mueve: RATIO 200.)
static const double Y_EQ       = 17.0, Y_EQ_ROUTING = 470.0;   // regla a 460
static const double Y_DYN_ROUTING = 470.0;                    // regla a 460 (fila DYN TO / DYN IN / LINK)
static const double Y_INPUT    = 68.0, Y_OUTPUT = 170.0;
// Serigrafia de grupo, impresa en la columna izquierda ENTRE los mandos (como en
// la mesa y en UAD: "RATIO / COMPRESS" y "RANGE / EXPAND").
// COMPRESS 238 = punto medio entre RATIO (200) y RELEASE (274).  EXPAND: antes 392
// (demasiado bajo, queja del titular 2-dic) -> 385 = punto medio entre RANGE (348) y
// RELEASE (422), la misma receta que COMPRESS en su zona.
static const double Y_SILK_COMPRESS = 238.0, Y_SILK_EXPAND = 385.0;
// Altura de tecla balancin: ANTES era 20 y sobrava boton por todos lados.
// El ancho ahora se autoajusta al texto (ver drawButton), asi que la tecla
// queda apretada como en los frontales originales sin tocar el tamano de letra.
static const double BTN_H = 15.0;

static const KnobUI KNOBS[] = {
  // ================= PANEL 1 · FILTROS + DINAMICA =================
  // Columna IZQUIERDA con el MISMO pitch uniforme de 74 px que la EQ y, ademas,
  // alineada con ella: RATIO 200 (= Q de HMF), RELEASE 274 (= gain de LMF),
  // RANGE 348 (= Q de LMF), RELEASE 422 (= gain de LF). Cada grupo de tres sigue
  // el triangulo de siempre: THRESHOLD a media altura entre sus dos mandos.
  // FAST / F.ATK pasan al canto izquierdo como plaquitas verticales "F.A/T/K",
  // igual que en la mesa y en UAD, y asi la columna derecha queda libre para
  // THRESHOLD, GATE/EXP y las dos tiras de LED de reduccion.
  { P_FLT_SC,   PC_L(0), 44.0,  10, "DYN SC",   KC_WHITE, 2, 0, TAP_LIN, nullptr, 0 },
  { P_FLT_IN,   PC_R(0), 44.0,  10, "TO INPUT", KC_WHITE, 2, 0, TAP_LIN, nullptr, 0 },
  // HPF a la IZQUIERDA y LPF a la DERECHA (orden del usuario, sesion 4 - al reves
  // que en la mesa: aqui manda la mano que arrastra, no el silk).
  { P_HPF,      PC_L(0), 90.0,  12, "HPF - Hz",   KC_WHITE, -1, 0, TAP_MAP, D_HPF, 7,
                7, HPF_T, HPF_N, 0.0 },
  { P_LPF,      PC_R(0), 90.0,  12, "LPF - KHz",  KC_WHITE, -1, 0, TAP_MAP, D_LPF, 7,
                7, LPF_T, LPF_N, 0.0 },
  // x3 // /3 (F6.2 paso 1, decisión del usuario): debajo de su filtro, teclas
  // pequeñas con LED verde como el resto.  El dial de papel es FIJO; el botón
  // x3 multiplica por 3 la frecuencia del HPF; /3 la divide por 3 en el LPF.
  { P_HPF_X3,   PC_L(0), 133.5, 10, "x3",       KC_WHITE, 2, 0, TAP_LIN, nullptr, 0 },
  { P_LPF_D3,   PC_R(0), 133.5, 10, "/3",       KC_WHITE, 2, 0, TAP_LIN, nullptr, 0 },

  // COMPRESS: RATIO (200) - RELEASE (274); THRESHOLD (237) a media altura
  { P_RATIO,    PC_L(0), 200.0, 12, "RATIO",     KC_WHITE,  -1, 0, TAP_MAP, D_RATIO, 7,
                7, RAT_V, RAT_N, 0.0 },
  { P_CMP_THR,  PC_R(0), 237.0, 12, "THRESHOLD", KC_WHITE,  -1, 0, TAP_MAPDEC, D_THR, 7,
    7, THR_V, THR_N, 0.0 },
  { P_CMP_REL,  PC_L(0), 274.0, 12, "RELEASE",   KC_WHITE,  -1, 0, TAP_MAP, D_REL, 7,
    7, REL_V, REL_N, 0.0 },
  { P_CMP_FATK, 12.0,    274.0, 10, "F.ATK",     KC_WHITE,  4, 11, TAP_LIN, nullptr, 0 },

  // EXPAND: THRESHOLD (297) subido sobre la fila de RANGE (348) -- como el raise
  // del selector de graves; GATE/EXP en la fila de RANGE (el SELECT original) y
  // debajo de esa tecla, las dos tiras de LED (MET_X/Y/W/H).
  { P_EXP_THR,  PC_R(0), 297.0, 12, "THRESHOLD", KC_GREEN, -1, 0, TAP_MAP, D_EXPTHR, 7,
    7, EXPTH_V, EXPTH_N, 0.0 },
  { P_EXP_RANGE,PC_L(0), 348.0, 12, "RANGE",     KC_GREEN, -1, 0, TAP_MAP, D_RANGE, 7,
    7, RNG_V, RNG_N, 0.0 },
  { P_EXP_MODE, PC_R(0), 348.0, 10, "GATE/EXP",  KC_GREEN, 2, 0, TAP_LIN, nullptr, 0 },
  { P_EXP_REL,  PC_L(0), 422.0, 12, "RELEASE",   KC_GREEN, -1, 0, TAP_MAP, D_REL, 7,
    7, REL_V, REL_N, 0.0 },
  { P_EXP_FATK, 12.0,    422.0, 10, "F.ATK",     KC_GREEN, 4, 11, TAP_LIN, nullptr, 0 },

  // Fila de ruteo al pie del panel (regla a 460, sin rotulo: los botones se
  // autodescriben y "DINAMICA" ya encabeza la seccion arriba)
  { P_DYN_TO,   26.0,    488.0, 10, "DYN TO",    KC_WHITE, 3, 0, TAP_LIN, nullptr, 0 },
  { P_DYN_IN,   68.0,    488.0, 10, "DYN IN",    KC_WHITE, 2, 0, TAP_LIN, nullptr, 0 },
  { P_LINK,     110.0,   488.0, 10, "LINK",      KC_WHITE, 2, 0, TAP_LIN, nullptr, 0 },

  // ================= PANEL 2 · EQUALISER '242 =================
  // Columna IZQUIERDA con pitch UNIFORME de 74 px (el usuario pide que las seis
  // perillas de la izquierda queden equidistantes, y que se aproveche el panel al
  // quitar los BELL de esa columna):
  //   HF gain 52, HMF gain 126, HMF Q 200, LMF gain 274, LMF Q 348, LF gain 422.
  // Columna DERECHA (como en UAD): BELL arriba, cada FREQ a media altura entre los
  // dos mandos de su izquierda, y el BELL de LF abajo (a 436, para no pisar la
  // falda numerada ni la etiqueta del selector de frecuencia de graves).
  { P_HF_GAIN,  PC_L(1), 52.0,  12, "HF",       KC_RED,   -1, 0, TAP_LIN, D_GAIN, 3 },
  { P_HF_BELL,  PC_R(1), 46.0,  10, "BELL",     KC_WHITE, 2, 0, TAP_LIN, nullptr, 0 },
  { P_HF_FREQ,  PC_R(1), 92.0,  12, "kHz",      KC_RED,   -1, 0, TAP_MAP, D_HFF, 7,
    7, HFF_V, HFF_N, 0.0 },

  { P_HMF_GAIN, PC_L(1), 126.0, 12, "HMF",      KC_GREEN, -1, 0, TAP_LIN, D_GAIN, 3 },
  { P_HMF_FREQ, PC_R(1), 163.0, 12, "kHz",      KC_GREEN, -1, 0, TAP_MAP, D_HMF, 7,
    7, HMFV_V, HMFV_N, 0.0 },
  { P_HMF_Q,    PC_L(1), 200.0, 12, "Q",        KC_GREEN, -1, 0, TAP_QMAP, D_Q, 5 },

  { P_LMF_GAIN, PC_L(1), 274.0, 12, "LMF",      KC_BLUE,  -1, 0, TAP_LIN, D_GAIN, 3 },
  { P_LMF_FREQ, PC_R(1), 311.0, 12, "kHz",      KC_BLUE,  -1, 0, TAP_MAP, D_LMF, 7,
    7, LMFF_V, LMFF_N, 0.0 },
  { P_LMF_Q,    PC_L(1), 348.0, 12, "Q",        KC_BLUE,  -1, 0, TAP_QMAP, D_Q, 5 },

  { P_LF_FREQ,  PC_R(1), 385.0, 12, "Hz",       KC_GRAY,  -1, 0, TAP_MAP, D_LFF, 7,
    7, LFF_V, LFF_N, 0.0 },
  { P_LF_GAIN,  PC_L(1), 422.0, 12, "LF",       KC_GRAY,  -1, 0, TAP_LIN, D_GAIN, 3 },
  { P_LF_BELL,  PC_R(1), 436.0, 10, "BELL",     KC_WHITE, 2, 0, TAP_LIN, nullptr, 0 },
  // ruteo del EQ (fila inferior)
  { P_EQ_IN,    PC_L(1) - 14.0, 490.0, 10, "EQ IN",   KC_WHITE, 2, 0, TAP_LIN, nullptr, 0 },
  { P_EQ_SC,    PC_L(1) + 30.0, 490.0, 10, "DYN SC",  KC_WHITE, 2, 0, TAP_LIN, nullptr, 0 },
  { P_EQ_PRE,   PC_R(1) + 14.0, 490.0, 10, "PRE DYN", KC_WHITE, 2, 0, TAP_LIN, nullptr, 0 },

  // ================= PANEL 3 · ENTRADA / SALIDA =================
  { P_TRIM,     PC_L(2), 106.0, 12, "TRIM",     KC_WHITE, -1, 0, TAP_LIN, D_TRIM, 3 },  // crema
                                  // igual que OUTPUT (F6.2 paso 8, 2-dic, titular); antes KC_GRAY
  { P_DRIVE,    PC_R(2), 106.0, 12, "DRIVE",    KC_RED,   -1, 0, TAP_LIN, D_DRIVE, 2 },
  { P_OUT_FADER,PC_L(2), 400.0, 13, "OUTPUT",   KC_WHITE, -1, 0, TAP_LIN, D_OUT, 3 },
  { P_POLARITY, PC_R(2), 396.0, 10, "\u00d8",  KC_WHITE, 2, 0, TAP_LIN, nullptr, 0 },
  { P_POWER,    PC_R(2), 452.0, 10, "IN",       KC_WHITE, 2, 0, TAP_LIN, nullptr, 0 },
};

static const int N_KNOBS = (int)(sizeof KNOBS / sizeof KNOBS[0]);

// Logo del panel 3: "APOLO" (clic = OS x4) + "XXL 4k E"
static const double LOGO_X = 2 * PANEL_W + 68.0;
static const double LOGO_Y = 26.0;
static const double LOGO_HW = 30.0, LOGO_HH = 11.0;

// Medidor DOBLE de reduccion: vive en el panel 1, debajo de la tecla GATE/EXP
// (como en UAD, donde las tiras EX/G1/G2 van justo bajo el SELECT).  Solo ocupa
// la columna derecha (x 74..128) para no tapar la perilla de RELEASE de 422.
static const double MET_X = 74.0;
static const double MET_Y = 372.0;
static const double MET_W = 54.0;
static const double MET_H = 76.0;

// Medidor de NIVEL DE SALIDA en el panel 3 (ocupa el hueco que dejo el medidor
// de reduccion al mudarse al panel 1): una columna de LEDs + escala en dB.
static const double OMET_X = 2 * PANEL_W + 14.0;
static const double OMET_Y = 188.0;
static const double OMET_W = PANEL_W - 28.0;
static const double OMET_H = 152.0;
static const double OVL_Y  = 356.0;         // fila de LED OVL bajo el medidor

// Umbrales de LED (dB), de arriba (mas reduccion) abajo: 20/14/10/6/3 del 82E10,
// exactamente la escala serigrafiada de los frontales de referencia.
static const double LED_THR[5] = { 20.0, 14.0, 10.0, 6.0, 3.0 };
static const char  *LED_NUM[5] = { "20", "14", "10", "6", "3" };
static const int    N_LEDS = 5;

// Escala del medidor de salida: +6 .. -30 dBFS (7 LEDs, paso de 6 dB)
static const double OLED_THR[7] = { 6.0, 0.0, -6.0, -12.0, -18.0, -24.0, -30.0 };
static const char  *OLED_NUM[7] = { "+6", "0", "-6", "-12", "-18", "-24", "-30" };
static const int    N_OLEDS = 7;
