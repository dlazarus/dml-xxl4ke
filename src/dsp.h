#pragma once
// ---------------------------------------------------------------------------
// DSP del Apolo XXL 4k E — ver docs/ESPEC.md y docs/CIRCUITO.md §11.
//  F0: pasamano.
//  F2.1 (esta sesión): TRIM + filtros (HPF 3er orden 18 dB/oct, LPF 2º 12 dB/oct)
//      + EQ '242 Rev.4 (LF/LMF/HMF/HF; shelf ±15 con Q=1.., bell ±18; Q bell
//      HF 1.0 / LF 1.7; medios Q 0.5–4.5) + fader/polaridad de salida.
//  Pendientes F2.2+: DRIVE, dinámica RMS+make-up, ruteo, OS x4, metering.
// Topologías de referencia (esquema '242): cada banda = filtro + sumador
// boost/cut; aquí biquads RBJ como caja blanca, corregidos contra probes.
// ---------------------------------------------------------------------------
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include "params.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// ---- biquad (Transposed Direct Form II, double) ----------------------------
struct Biquad {
  double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
  double z1 = 0, z2 = 0;

  void reset() { z1 = z2 = 0; }
  inline double process(double x) {
    double y = b0 * x + z1;
    z1 = b1 * x - a1 * y + z2;
    z2 = b2 * x - a2 * y;
    return y;
  }
  // respuesta compleja en f (para probes)
  void response(double f, double sr, double *magDb, double *phzDeg) const {
    double w = 2 * M_PI * f / sr;
    double c1 = std::cos(w), s1 = std::sin(w);
    double c2 = std::cos(2 * w), s2 = std::sin(2 * w);
    double nr = b0 + b1 * c1 + b2 * c2, ni = -(b1 * s1 + b2 * s2);
    double dr = 1 + a1 * c1 + a2 * c2, di = -(a1 * s1 + a2 * s2);
    double mr = nr * dr + ni * di, mi = ni * dr - nr * di;
    double den = dr * dr + di * di;
    if (magDb) *magDb = 10 * log10((mr * mr + mi * mi) / (den ? den * den : 1e-30));
    if (phzDeg) *phzDeg = atan2(mi, mr) * 180 / M_PI;
  }
};

// ---- secciones estándar -----------------------------------------------------
// HPF de 1er orden (prototipo s/(s+1)) — para el cascado de 18 dB/oct
static inline void setHpf1(Biquad &b, double fc, double sr) {
  double K = tan(M_PI * fc / sr);
  double d = 1.0 + K;
  b.b0 = 1.0 / d; b.b1 = -1.0 / d; b.b2 = 0;
  b.a1 = (K - 1.0) / d; b.a2 = 0;
}
// HPF 2º orden, Q=1 (prototipo 1/(s²+s+1)): 0 dB en fc → con el de 1er orden
// el conjunto da −3 dB exactos en fc y 18 dB/oct asintóticos.
static inline void setHpf2(Biquad &b, double fc, double sr, double Q = 1.0) {
  double w = 2 * M_PI * fc / sr, cs = cos(w), al = sin(w) / (2 * Q), d = 1 + al;
  b.b0 = (1 + cs) / 2 / d; b.b1 = -(1 + cs) / d; b.b2 = (1 + cs) / 2 / d;
  b.a1 = -2 * cs / d; b.a2 = (1 - al) / d;
}
// LPF 2º Butterworth (12 dB/oct, −3 dB en fc)
static inline void setLpf2(Biquad &b, double fc, double sr, double Q = 0.70711) {
  double w = 2 * M_PI * fc / sr, cs = cos(w), al = sin(w) / (2 * Q), d = 1 + al;
  b.b0 = (1 - cs) / 2 / d; b.b1 = (1 - cs) / d; b.b2 = (1 - cs) / 2 / d;
  b.a1 = -2 * cs / d; b.a2 = (1 - al) / d;
}

// ---- EQ '242 Rev.4 ----------------------------------------------------------
// Fórmulas EXACTAS del RBJ Audio-EQ-Cookbook (musicdsp.org, txt oficial):
//   A = 10^(dBgain/40); al(shelf) = sin/2*sqrt((A+1/A)(1/S-1)+2).
// Bell: pico en f0 = A^2 = gain dB exactos; boost/cut son inversos exactos
// (espejo log, propiedad del prototipo H(s)=(s²+s(A/Q)+1)/(s²+s/(AQ)+1)).
// Shelf: LF = lowShelf, HF = highShelf; techo ±15 en shelf lo impone update().
// El '242 real tiene leve overshoot en el estante: cero/polo extra si probe_eq
// no casa (ver ESPEC §10).
static inline void setBell(Biquad &b, double f, double sr, double gainDb, double Q) {
  double A = pow(10.0, gainDb / 40.0);
  double w = 2 * M_PI * f / sr, cs = cos(w), al = sin(w) / (2 * Q), d = 1 + al / A;
  b.b0 = (1 + al * A) / d; b.b1 = -2 * cs / d; b.b2 = (1 - al * A) / d;
  b.a1 = -2 * cs / d; b.a2 = (1 - al / A) / d;
}
static inline void setLowShelf(Biquad &b, double f, double sr, double gainDb, double S = 1.0) {
  double A = pow(10.0, gainDb / 40.0);
  double w = 2 * M_PI * f / sr, c = cos(w), sn = sin(w);
  double al = (sn / 2.0) * sqrt((A + 1.0 / A) * (1.0 / S - 1.0) + 2.0);
  double sa = 2.0 * sqrt(A) * al;
  double den = (A + 1) + (A - 1) * c + sa;
  b.b0 = A * ((A + 1) - (A - 1) * c + sa) / den;
  b.b1 = 2.0 * A * ((A - 1) - (A + 1) * c) / den;
  b.b2 = A * ((A + 1) - (A - 1) * c - sa) / den;
  b.a1 = -2.0 * ((A - 1) + (A + 1) * c) / den;
  b.a2 = ((A + 1) + (A - 1) * c - sa) / den;
}
static inline void setHighShelf(Biquad &b, double f, double sr, double gainDb, double S = 1.0) {
  double A = pow(10.0, gainDb / 40.0);
  double w = 2 * M_PI * f / sr, c = cos(w), sn = sin(w);
  double al = (sn / 2.0) * sqrt((A + 1.0 / A) * (1.0 / S - 1.0) + 2.0);
  double sa = 2.0 * sqrt(A) * al;
  double den = (A + 1) - (A - 1) * c + sa;
  b.b0 = A * ((A + 1) + (A - 1) * c + sa) / den;
  b.b1 = -2.0 * A * ((A - 1) + (A + 1) * c) / den;
  b.b2 = A * ((A + 1) + (A - 1) * c - sa) / den;
  b.a1 = 2.0 * ((A - 1) - (A + 1) * c) / den;
  b.a2 = ((A + 1) - (A - 1) * c - sa) / den;
}

// ---- techos de ganancia de la EQ (sesión 5: queja «EQ demasiado agresiva") ---
// Memorando 82E242 Rev.4 (CIRCUITO §11.1, cita literal):
//   HMF/IMF: "±15 dB (lowest Q) / ±18 dB (highest Q)"
//   HF/LF  : "±15 dB shelf / ±18 dB bell"
// O sea el tope de la CAMPANA depende de la Q: con la banda ancha (Q mínima) la
// mesa no da más de ±15 dB; ±18 dB solo con la Q más alta.  Nosotros dábamos los
// ±18 a cualquier Q -> más agresivo que la mesa en campanas anchas.  Esta ley se
// aplica SOLO a las bandas con Q variable (LMF/HMF); LF/HF bell tienen Q fija
// (1.7 / 1.0) y mantienen ±18.
//
// A/B por oído sin recompilar (igual que XXL_MK_FULL / XXL_GATE_HYST):
//   XXL_EQ_BELL_DB=<6..24>   techo de las campanas   (def 18)
//   XXL_EQ_SHELF_DB=<6..24>  techo de los estantes   (def 15)
//   XXL_EQ_QGAIN=0|1         ley techo-vs-Q del Rev.4 (def 1 = activada)
//   XXL_EQ_BW=<0..1>         ensancha la banda con la ganancia (def 0 = off).
//                            SIN base en el memorando: solo perilla de ajuste fino
//                            por escucha (análogo lo que hacen varias emulaciones).
static inline double eqBellCeilDb() {
  static const double v = [] {
    double d = 18.0;
    if (const char *e = getenv("XXL_EQ_BELL_DB")) { double x = atof(e); if (x >= 6 && x <= 24) d = x; }
    return d;
  }();
  return v;
}
static inline double eqShelfCeilDb() {
  static const double v = [] {
    double d = 15.0;
    if (const char *e = getenv("XXL_EQ_SHELF_DB")) { double x = atof(e); if (x >= 6 && x <= 24) d = x; }
    return d;
  }();
  return v;
}
// ---- LEY DE Q de las campanas: POLE-Q CONSTANTE (sesión 5) --------------------
// Medido, no leído. Se trazaron las curvas públicas del módulo '242 (bx_console
// SSL 4000 E, analisis con Bertom EQ Curve Analyzer en midi-audio-expert.com) y se
// ajusto un biquad RBJ a cada curva (test/ref/bx242_fit.py).  El Q_RBJ que reproduce
// la curva real NO es el numero de la serigrafia: es  Q_silk / A  con
// A = 10^(|gain|/40).  O sea la mesa mantiene el POLE-Q constant e con la ganancia.
//   curva medida              Q_fit   Q_fit*A  (=Q_silk implicado)
//   HMF 1 kHz +6 dB  (Q 0.5)   0.36     0.51   <- serigrafia 0.5  ✔
//   HMF 1 kHz +16 dB (Q 0.5)   0.20     0.50   <- serigrafia 0.5  ✔
//   LMF 250 Hz -16 dB (medio)  0.43     1.09   <- serigrafia ~1.1 ✔
//   HMF 1 kHz -18 dB (sharp)   1.52     4.35   <- memo Rev.4: Q max 4.5 ✔
//   LF  bell 100 Hz +19 dB     0.68     2.06   <- memo Rev.4: bell LF 1.7 ~✔
// Con nuestra ley anterior (Q_rbj = Q_silk) el POLE-Q valia A*Q_silk: al subir la
// ganancia la campana se ESTRECHABA (+16 dB a Q 0.5 daban 1.24 oct de ancho;  la mesa
// da 2.43).  Eso es exactamente la queja «EQ demasiado agresiva»: picos altos y
// punzantes.  Con pole-Q constante el ancho cae solo un poco con la ganancia, como
// en las curvas trazadas.  Error RMS contra las 6 curvas: 21.6 -> 11.6 dB total.
//
// XXL_EQ_PLAW=0|1  ley pole-Q constante (def 1 = activada; 0 = ley vieja Q_rbj=Q_silk)
static inline bool eqPoleQLaw() {
  static const bool v = [] {
    const char *e = getenv("XXL_EQ_PLAW");
    return !(e && atof(e) < 0.5);
  }();
  return v;
}
// ---- ESTANTE de 1er orden (1 polo + 1 cero) — modelo vigente ----------------
// Medido sobre las curvas trazadas del '242 (test/ref/bx242_fit.py).  Ajustando un
// estante RBJ de 2º orden salia rms 3.1-3.4 dB; ajustando un estante de 1er orden
// (un polo + un cero, con las dos esquinas separadas en la proporcion EXACTA de la
// ganancia: wz = A*wp, A = 10^(g/20), y la esquina de referencia en la frecuencia del
// dial) sale:
//     LF shelf 100 Hz +15 dB dial : rms 0.10 dB  (gain ajustado 16.75, esquina 0.85x)
//     LF shelf 100 Hz -15 dB dial : rms 1.92 dB
//     HF shelf 10 kHz +15 dB dial : rms 1.45 dB
// Es decir: el estante del '242 es de PRIMER ORDEN y su esquina esta en la frecuencia
// que marca el dial (no en el centro geometrico del relevo).  El ajuste de bx pide mas
// ganancia que el dial (16.7-18 dB con el pote a 15); eso es LA LEY DE SU POTE, no la
// forma: la forma se normaliza sola.  Nosotros mantenemos el techo del memorando Rev.4
// (shelf +-15), que es la fuente primaria.
//   XXL_EQ_SHELF_1P=0   -> vuelve al estante RBJ de 2º orden (A/B de oido sin recompilar)
//   XXL_EQ_SHELF_K=<x>  -> esquina = K * frecuencia del dial (def 1.0)
static inline bool eqShelf1Pole() {
  static const bool v = [] {
    const char *e = getenv("XXL_EQ_SHELF_1P");
    return !(e && atof(e) < 0.5);
  }();
  return v;
}
static inline double eqShelfK() {
  static const double v = [] {
    double d = 1.0;
    if (const char *e = getenv("XXL_EQ_SHELF_K")) { double x = atof(e); if (x >= 0.1 && x <= 10.0) d = x; }
    return d;
  }();
  return v;
}
// OVERSHOOT/UNDERSHOOT del estante cerca de la esquina (F6.7, sesion 13, CALIBRACION 48).
// S1 (SSL Channel Strip Guide, '242 en ORIGIN/Duality): "steeper shelving curves with
// undershoot/overshoot at the turnover frequency".  MEDIDO contra la curva LF trazada de
// bx242 (S12, 100 Hz +/-15): frente al estante de 1er orden la curva real tiene un HOMBRO de
// -0.7..+0.9 dB (signo CONTRARIO a la ganancia) alrededor de ~2.4-3 fc, espejo en boost/cut.
// Modelo: una etapa PEAKING (setBell, Q=1) en serie con el estante, en 2.4*fc (LF) o fc/2.4
// (HF), con ganancia -FRAC*gain (FRAC 0.05 -> -/+0.75 dB con pote a 15).  rms contra la
// traza: boost 0.37->0.25 dB, cut 0.52->0.39 dB (max desvio en la zona de esquina 0.6 dB).
// El HF no tiene traza util (la ley del dial de bx difiere, sesion 9): espejo por simetria,
// anotado como supuesto.  A/B: XXL_EQ_SHELF_OS=<frac> (0..0.2); XXL_EQ_SHELF_OS=0 = estante
// de 1er orden puro (el comportamiento aprobado en F5).  DEFECTO 0.05 = CON hombro: aprobado
// en vivo por el titular el 2-dic (sesion 13) tras oirlo en REAPER.  Criterio de fidelidad
// registrado: el hombro es lo que muestran la traza medida del '242 (S12) y el manual de
// consola S6 (estantes 12 dB/oct = red de 2o orden); el memo Rev.4 (1er orden) describe la
// pendiente, no la rodilla.  Ver CALIBRACION 48.
static inline double eqShelfOs() {
  static const double v = [] {
    double d = 0.05;   // defecto: CON hombro (aprobado por el titular, sesion 13)
    if (const char *e = getenv("XXL_EQ_SHELF_OS")) { double x = atof(e); if (x >= 0.0 && x <= 0.2) d = x; }
    return d;
  }();
  return v;
}
// Coeficiente digital de una esquina de 1er orden en f (BLT con prewarp en esa f).
// H = (z + p)/(z + p) trivial; p(f) = (tan(pi f/sr) - 1)/(tan(pi f/sr) + 1), creciente en f.
static inline double shelfCornerPole(double f, double sr) {
  double c = tan(M_PI * std::max(5.0, std::min(f, 0.49 * sr)) / sr);
  return (c - 1.0) / (c + 1.0);
}
// Estante de 1er orden UNIFICADO, ley sacada de las curvas trazadas (boost Y corte):
//   LF  -> meseta por DEBAJO del dial; esquinas en fc y B*fc   (B = 10^(|g|/20))
//   HF  -> meseta por ENCIMA  del dial; esquinas en fc/B y fc
// Es decir: la TRANSICION SIEMPRE cuelga del dial hacia el lado de la meseta contraria;
// boost y corte son ESPEJOS en ganancia pero con las MISMAS esquinas (un estante RBJ
// clasico espeja tambien las esquinas, y por eso su curva no casa con la mesa).
// Polo/cero se reparten segun el signo para que la meseta valga el ganancia pedida.
static inline void setShelf1P(Biquad &b, double fc, double sr, double gainDb, bool low) {
  double A = pow(10.0, gainDb / 20.0);      // >1 boost, <1 corte
  double pp = shelfCornerPole(fc, sr);      // la esquina del dial, EXACTA en fc
  double z1, p1, K;
  if (low) {                                // meseta en DC, transicion cuelga hacia arriba
    if (A >= 1.0) {                         // boost: polo en el dial, cero se despeja
      p1 = pp;
      z1 = (A * (1.0 + p1) - (1.0 - p1)) / ((1.0 - p1) + A * (1.0 + p1));
    } else {                                // corte: cero en el dial, polo se despeja
      z1 = pp;
      p1 = ((1.0 + z1) - A * (1.0 - z1)) / ((1.0 + z1) + A * (1.0 - z1));
    }
    K = A * (1.0 + p1) / (1.0 + z1);        // DC = A y HF = 1 EXACTOS (sin warping)
  } else {                                  // meseta en HF, transicion cuelga hacia abajo
    if (A >= 1.0) {                         // boost: polo en el dial, cero abajo despejado
      p1 = pp;
      z1 = ((1.0 + p1) - A * (1.0 - p1)) / ((1.0 + p1) + A * (1.0 - p1));
    } else {                                // corte: cero en el dial, polo abajo despejado
      z1 = pp;
      p1 = (A * (1.0 + z1) - (1.0 - z1)) / ((1.0 - z1) + A * (1.0 + z1));
    }
    K = A * (1.0 - p1) / (1.0 - z1);        // HF = A y DC = 1 EXACTOS
  }
  b.b0 = K; b.b1 = K * z1; b.b2 = 0;
  b.a1 = p1;  b.a2 = 0;
}
// ---- pendiente del estante de 2º orden (por si XXL_EQ_SHELF_1P=0) ---------------
// El estante del '242 es mucho MAS SUAVE que el estante RBJ clasico (S=1).  Ajuste
// sobre las curvas trazadas (100 Hz boost/cut y 10 kHz boost, dial a 15 dB):
//   LF 100 Hz +15 : S=1 rms 3.46 dB  ->  S=0.38 rms 0.66 dB
//   LF 100 Hz -15 : S=1 rms 3.40 dB  ->  S=0.40 rms 0.52 dB
//   HF 10 kHz +15 : S=1 rms 4.36 dB  ->  S=0.26 rms 1.04 dB
// S<1 ademas produce el leve overshoot cerca de la esquina que el ESPEC §10 pidia
// modelar aparte: sale solo, sin cero/polo extra.  OJO: el ajuste de bx daba tambien
// mas ganancia que el dial (+19 dB con el pote a 15); el techo SEGUIMOS poniendolo en
// ±15/±18 por el memorando Rev.4 (fuente primaria) y no por la emulacion.
// Limitacion medida y admitida: la transicion del estante real es ASIMETRICA (llega a
// la meseta rapida por debajo de fc y baja despacio por encima); un estante RBJ con un
// solo S es simetrico en log-f, asi que con S bajito el LF no alcanza los 15 dB exactos
// en 20 Hz (queda ~13) a cambio de una caida mucho mas parecida arriba.  Si el oido lo
// pide: cero/polo extra por banda (lo que ESPEC §10 ya anticipaba).  Ver CALIBRACION.
// XXL_EQ_SHELF_S=<0.05..2>  (sustituye el S de las dos bandas)
static inline double eqShelfS(bool low) {
  auto pick = [](double def) {
    double d = def;
    if (const char *e = getenv("XXL_EQ_SHELF_S")) { double x = atof(e); if (x >= 0.05 && x <= 2.0) d = x; }
    return d;
  };
  static const double vLo = pick(0.25);   // LF
  static const double vHi = pick(0.15);   // HF
  return low ? vLo : vHi;
}
static inline bool eqQGainLaw() {
  static const bool v = [] {
    const char *e = getenv("XXL_EQ_QGAIN");
    return !(e && atof(e) < 0.5);
  }();
  return v;
}
static inline double eqBwLaw() {
  static const double v = [] {
    double d = 0.0;
    if (const char *e = getenv("XXL_EQ_BW")) { double x = atof(e); if (x >= 0 && x <= 1) d = x; }
    return d;
  }();
  return v;
}
// Techo de campana según Q (Rev.4): 15 dB en la Q mínima -> full en la Q máxima.
// F6.4 (sesion 13): el recorrido Q va 0.5..4.0 (param; el dial satura en 3) => 15 dB en
// Q 0.5 y 18 dB en Q 4, que es la Q maxima REAL de la mesa (S2 Revival "0.5 to 4") y la
// "highest Q" del memo Rev.4.  Con el max viejo (3.0) el 18 caia en las 5 h del dial.
// Con qVar=false (LF/HF bell, Q fija) o ley apagada, techo plano = full.
// Duracion de la RAMPA DE LA DINAMICA (boton DYN IN): el make-up y la GR se van cruzando
// en vez de desaparecer de golpe (medido +14.1 dB de click al sacar la dinamica).
static inline double dynXfadeMs() {
  double d = 6.0;
  if (const char *e = getenv("XXL_DYN_XFADE")) { double x = atof(e); if (x >= 0 && x <= 100) d = x; }
  return d;
}
// Duracion de la RAMPA DE LA POLARIDAD (bug sesion 6: el boton de inversion de fase se
// aplicaba como `if (invert) g = -g`, o sea girar el signo EN MITAD DE UN CICLO -> CLICK).
static inline double polXfadeMs() {
  double d = 6.0;
  if (const char *e = getenv("XXL_POL_XFADE")) { double x = atof(e); if (x >= 0 && x <= 100) d = x; }
  return d;
}
// Duracion del CROSSFADE DE ETAPA (los filtros entran/salen del camino de audio, o cambian
// de posicion TO INPUT): los botones de ruteo tambien hacen click (probe_toggles).
static inline double fltXfadeMs() {
  double d = 6.0;
  if (const char *e = getenv("XXL_FLT_XFADE")) { double x = atof(e); if (x >= 0 && x <= 100) d = x; }
  return d;
}

// Duracion del CROSSFADE DE COEFICIENTES de la EQ (bug de la sesion 6: conmutar BELL
// con ganancia alta en GRAVES hacia POP de +20 dB -> saltaba la proteccion antipico de
// REAPER y muteaba la pista; en AGUDOS +2 dB, se notas pero no saltaba).  0 = sin
// crossfade (comportamiento viejo, para A/B de oido con XXL_EQ_XFADE=0).
static inline double eqXfadeMs() {
  double d = 6.0;
  if (const char *e = getenv("XXL_EQ_XFADE")) { double x = atof(e); if (x >= 0 && x <= 100) d = x; }
  return d;
}

static inline double eqBellCeilForQ(double q, bool qVar, double full = eqBellCeilDb()) {
  if (!qVar || !eqQGainLaw()) return full;
  double qmin = PARAM_DEFS[P_HMF_Q].min, qmax = PARAM_DEFS[P_HMF_Q].max;
  double t = (q - qmin) / (qmax - qmin);
  if (t < 0) t = 0; if (t > 1) t = 1;
  double lo = std::min(15.0, full);      // "±15 dB (lowest Q)"
  return lo + (full - lo) * t;
}

// ---- EQ por banda -----------------------------------------------------------
struct EqBand {
  Biquad bq;
  Biquad bqOs;                // segunda etapa del estante: hombro overshoot/undershoot
                              // (eqShelfOs; flat con bell, OS=0 o gain 0)
  double gain = 0, freq = 1000, q = 1.4;
  bool bell = false;
  bool lowShelf = false;      // en modo shelf: LF=low, HF=high
  bool qVar = false;          // LMF/HMF: Q del usuario -> techo según Q (Rev.4)
  // respuesta total de la banda (bq x bqOs) en dB, para probes
  double mag(double f, double sr) const {
    double a, c;
    bq.response(f, sr, &a, nullptr); bqOs.response(f, sr, &c, nullptr);
    return a + c;
  }

  void update(double sr) {
    if (!(q >= 0.05)) q = 0.5;      // NaN/0/inf de un host -> Q de fabrica (evita division por cero)
    double ceil = bell ? eqBellCeilForQ(q, qVar) : eqShelfCeilDb();
    double g = gain;
    if (g > ceil) g = ceil;
    if (g < -ceil) g = -ceil;
    // ensanchamiento con la ganancia (solo si XXL_EQ_BW > 0)
    double qe = q;
    if (bell) {
      if (eqPoleQLaw()) qe = q / pow(10.0, std::fabs(g) / 40.0);   // pole-Q constant e (medido)
      const double bw = eqBwLaw();
      if (bw > 0) qe /= (1.0 + bw * std::fabs(g) / 18.0);
    }
    double fcS = std::max(10.0, std::min(freq * eqShelfK(), 0.45 * sr));
    if (bell) setBell(bq, freq, sr, g, qe);
    else if (eqShelf1Pole()) setShelf1P(bq, fcS, sr, g, lowShelf);
    else if (lowShelf) setLowShelf(bq, freq, sr, g, eqShelfS(true));
    else setHighShelf(bq, freq, sr, g, eqShelfS(false));
    // Segunda etapa del estante: hombro de overshoot/undershoot (ver eqShelfOs).  Flat
    // fuera de shelf o con FRAC=0: la etapa queda en el camino con ganancia 0 (no hay
    // que la TOQUE, cero riesgo de click al conmutar BELL).
    const double osf = eqShelfOs();
    if (!bell && osf > 0.0 && std::fabs(g) > 1e-6) {
      double fos = lowShelf ? fcS * 2.4 : fcS / 2.4;
      fos = std::max(20.0, std::min(fos, 0.45 * sr));
      setBell(bqOs, fos, sr, -osf * g, 1.0);
    } else { bqOs.b0 = 1; bqOs.b1 = bqOs.b2 = bqOs.a1 = bqOs.a2 = 0; }
  }
};

// ---- mapeos de los potenciómetros (ESPEC §2; ley Alog de los pots reales) ---
static inline double hpfHzFromKnob(double t) {   // 0=OUT; 20 Hz → 500 Hz exp
  return t <= 1e-4 ? 0.0 : 20.0 * pow(25.0, t);
}
// LPF CON LEY INVERTIDA (sesión 3, decisión del usuario viendo UAD/Waves/PA):
// en las 7h = OUT y justo después la cutoff MÁS ALTA (22 kHz = mínimísima
// afectación); al girar hacia las 5h la cutoff BAJA hasta 3 kHz. Así no existe
// el salto brutal OFF → 3 kHz que tenía la ley ascendente.
static inline double lpfHzFromKnob(double t) {   // 0=OUT; 22 kHz → 3 kHz exp
  return t <= 1e-4 ? 0.0 : 22000.0 * pow(3000.0 / 22000.0, t);
}

// ---- DSP completo (canal) ----------------------------------------------------
// ---- DRIVE (F2.3): saturacion asimetrica propia, no clon ---------------------
// Documentado como diseno propio (82E149 recorta con zener simetrico 6V8; el
// caracter "impares + graves gordos" del canal E viene del transformador MIC,
// fuera de alcance). Modelo:
//   1) estante LF +6·drive dB a 150 Hz ANTES del clipper -> los graves se
//      saturan antes (mas peso en LF, como oimos en la mesa);
//   2) curvatura asimetrica x + c2*x^2 (c2 = 0.22·drive) -> par moderado;
//   3) tanh(k*x), k = 1 + 5·drive -> saturacion suave con dominance de
//      IMPARES (mas 3er/5o arm. que el Neve, que es predominantemente par);
//   4) ganancia de pequena senal = 1 (tanh(k x)/k) -> el knob solo ensucia.
// OS x4 en la etapa: interpolacion lineal + tanh a 4x, LP 2xButterworth 20 kHz
// (corta imagenes a 3sr/2 y alias de harmonicos altos antes del downsample).
// Perillas de caracter del DRIVE (sesion 5, A/B por oido SIN recompilar, igual que
// XXL_MK_FULL / XXL_GATE_HYST / las de EQ).  Las medias van a CALIBRACION.
//   XXL_DRIVE_K   <0..20>  pendiente del tanh:  k = 1 + K*drive        (def 5.0)
//   XXL_DRIVE_C2  <0..1>   curvatura par:  c2 = C2*drive               (def 0.22)
//   XXL_DRIVE_LF  <0..12>  estante LF previo en dB: Lf*drive          (def 6.0)
//   XXL_DRIVE_EXP <1..4>   LEY del pote: k = 1 + K*drive^EXP (def 1 = lineal).  Medido:
//                con ley lineal el THD a -12 dBFS es 4 % con el pote en 0.25 y 11 % en
//                0.50 -- el caracter llega MUY pronto para una mesa de linea (THD tipico
//                0.02-0.1 %).  Con EXP=2 el pote se vuelve util abajo: 0.5 -> ~1.4 % THD.
//                Por eso queda como perilla: la elige el oido y despues se fija el defecto.
//   XXL_DRIVE_MK  <0..14>  MAKE-UP del drive en dB (def 0 = OFF).  Mide el nivel de
//                salida con el pote: con tanh(k x)/k la ganancia de senal grande
//                CAE (a drive 1 el techo sale ~-10.7 dBFS), asi que un A/B honesto
//                de oido exige compensar.  El SSL 4K E de software hace justo eso
//                ("gain compensation: anade armonicos sin cambiar el nivel", ESPEC S9).
//                En la mesa real la caida de nivel ES parte del sonido; por eso el
//                defecto queda en 0 y se sube solo para comparar.
static inline double driveExp() {
  static const double v = [] { double d = 1.0;
    if (const char *e = getenv("XXL_DRIVE_EXP")) { double x = atof(e); if (x >= 1 && x <= 4) d = x; }
    return d; }();
  return v;
}
static inline double driveK() {
  static const double v = [] { double d = 5.0;
    if (const char *e = getenv("XXL_DRIVE_K")) { double x = atof(e); if (x >= 0 && x <= 20) d = x; }
    return d; }();
  return v;
}

// ================== MODELO 82E149: CLON DEL ZENER SIMETRICO (29-nov) ==================
// docs/CIRCUITO.md 11.4 (ssl_82E149.pdf, previo activo de linea):  -20 dB PAD + LINE
// TRIM +-20 dB (22K LIN) y LIMITACION por par de zener D1-D4 6V8 en ANTI-PARALELO detras
// de R15/R16 15K  ->  recorte DURO SIMETRICO ~+-6.8 V antes del buffer.  No hay estante LF
// ni asimetria: eso era decision nuestra (el peso en graves viene del trafo MIC, 82E01,
// fuera de alcance), asi que en este modelo valen 0 por defecto.
//
// Ley fisica del limitador shunt (R serie 15K + zener a masa, buffer de alta impedancia):
//   - Por DEBAJO del codo el par NO conduce -> el previo es EXACTAMENTE lineal (unidad).
//   - Por ENCIMA, la tension del zener crece LOGARITMO con la corriente
//     (V = Vz + n.Vt.ln(1 + I/Is)) y el exceso de tension cae en la R serie -> la
//     transferencia del nodo es logaritmica y C1 en el codo:
//         |u| <= k              ->  v = |u|
//         |u| >  k              ->  v = k + w.ln(1 + (|u| - k)/w)      (pendiente 1 en k)
//   - SIMETRICA: el 2o armonico no existe (a diferencia del tanh+c2 viejo).
// Con pote a tope y entrada a 0 dBFS el techo queda calibrado a 0 dBFS (constante `zcal`).
static inline bool driveZener() {
  static const bool v = [] {
    const char *e = getenv("XXL_DRIVE_MODEL");
    return !(e && strstr(e, "tanh") != nullptr);   // defecto: zener (el clon)
  }();
  return v;
}
static inline double driveZk() {   // codo, fraccion del umbral del zener
  static const double v = [] { double d = 0.70;
    if (const char *e = getenv("XXL_DRIVE_ZK")) { double x = atof(e); if (x >= 0.02 && x <= 0.99) d = x; }
    return d; }();
  return v;
}
static inline double driveZw() {   // pendiente logaritmica post-codo (0.005 = casi duro)
  static const double v = [] { double d = 0.10;
    if (const char *e = getenv("XXL_DRIVE_ZW")) { double x = atof(e); if (x >= 0.005 && x <= 4) d = x; }
    return d; }();
  return v;
}
static inline double driveZg() {   // ganancia maxima antes del clipper (dB) = cuanto se
  static const double v = [] { double d = 24.0;   // EMPUJA en el previo con el pote a tope
    if (const char *e = getenv("XXL_DRIVE_ZG")) { double x = atof(e); if (x >= 0 && x <= 48) d = x; }
    return d; }();
  return v;
}
static inline bool driveNormMap() {   // mapa de nivel del pote
  static const bool v = [] { const char *e = getenv("XXL_DRIVE_MAP");
    return !(e && strstr(e, "phys") != nullptr); }();
  return v;
}
// Sobre-muestreo INTERNO del clipper (x4: como antes; el coste sube con el factor).
// MEDIDO: el alias del zener NO lo limita el OS sino la PENDIENTE del LP de 20 kHz (al
// diezmar a 48 kHz hay que tumbar lo que pase de 24 kHz, y ahi cae el 3er armonico de
// una senal de 10 kHz).  x4 y x8 dan el MISMO alias (-24.8 dB rel H1 con 10 kHz a 0
// dBFS y pote a tope); x8 solo cuesta CPU.  A/B: XXL_DRIVE_OS=8, y XXL_DRIVE_LP=3..4
// para mas pendiente (cambia alias -25 -> -34 dB a costa de ~1.5 dB de techo).
// Stages del LP anti-alias de 20 kHz (cada uno es 2do orden -> 12 dB/oct).  El limite
// REAL del alias no es el factor de OS sino la pendiente: al diezmar a 48 kHz hay que
// tumbar TODO lo que pase de 24 kHz, y el 3er armonico de una senal de 10 kHz esta a
// 30 kHz (transicion de solo 0.26 octava).  2 stages = -25 dB de alias con 10 kHz a
// tope; 4 stages = -41 dB pero el techo se atenua ~-3.5 dB a 15 kHz.  Defecto 2.
static inline int driveLpN() {
  static const int v = [] { double d = 2.0;
    if (const char *e = getenv("XXL_DRIVE_LP")) { double x = atof(e); if (x >= 2 && x <= 6) d = floor(x); }
    return (int)d; }();
  return v;
}
static inline int driveOs() {
  static const int v = [] { double d = 4.0;
    if (const char *e = getenv("XXL_DRIVE_OS")) { double x = atof(e); if (x >= 2 && x <= 16) d = floor(x); }
    return (int)d; }();
  return v;
}
static inline double driveC2() {   // asimetria: 0 en el clon zener (simetrico)
  static const double v = [] { double d = driveZener() ? 0.0 : 0.22;
    if (const char *e = getenv("XXL_DRIVE_C2")) { double x = atof(e); if (x >= 0 && x <= 1) d = x; }
    return d; }();
  return v;
}
static inline double driveLfDb() {   // estante LF: 0 en el clon zener (no existe en 82E149)
  static const double v = [] { double d = driveZener() ? 0.0 : 6.0;
    if (const char *e = getenv("XXL_DRIVE_LF")) { double x = atof(e); if (x >= 0 && x <= 12) d = x; }
    return d; }();
  return v;
}
static inline double driveMkDb() {
  static const double v = [] { double d = 0.0;
    if (const char *e = getenv("XXL_DRIVE_MK")) { double x = atof(e); if (x >= 0 && x <= 14) d = x; }
    return d; }();
  return v;
}

// Duracion de la RAMPA DEL POTE DE DRIVE (sesion 6).  El pote reconfigura el estante LF
// y la pendiente del tanh; hacerlo de golpe soltaba la energia del estante y al APAGAR el
// drive se median +5.6 dB de transitorio (test/probe_eq_pop.cpp).  Con rampa el pote
// nunca salta.  0 = comportamiento viejo (A/B con XXL_DRIVE_XF=0).
static inline double driveXfadeMs() {
  double d = 6.0;
  if (const char *e = getenv("XXL_DRIVE_XF")) { double x = atof(e); if (x >= 0 && x <= 100) d = x; }
  return d;
}

struct DriveStage {
  Biquad shelf;              // a tasa OS
  Biquad lpA, lpB, lpC, lpD, lpE, lpF;   // anti-alias post-clipper, a tasa OS (lpN stages)
  double xPrev = 0;
  double dcL = 0;            // bloqueador DC (un polo, ~8 Hz): LP del offset
  double k = 1, c2 = 0, mkLin = 1;
  // modelo zener (82E149): pre-ganancia del previo, codo, pendiente log, techo calibrado
  double gLin = 1, zk = 0.70, zw = 0.10, zcal = 1;
  int os = driveOs();                     // sobre-muestreo interno (x8 en el zener)
  bool osEnable = true;                   // P_OS (clic en el logo APOLO): false = x1 DIRECTO,
                                          // sin interpolador ni LP anti-alias (alias audible;
                                          // opcion 2, 2-dic: el boton dice lo que hace)
  int lpN = driveLpN();                   // stages del LP de 20 kHz
  bool useShelf = false, zenerModel = true, normMap = true;
  // valor de pote SUAVIZADO: el pote pedido (driveTgt) se persigue a ~XXL_DRIVE_XF ms.
  // La etapa NO se saca del camino hasta que el valor suavizado llega a 0 (por eso
  // apagar el drive dejaba de dar golpe).
  double driveSm = 0, driveTgt = 0, driveRamp = 0;
  bool driveKnown = false;

  // Transferencia del PAR DE ZENER 6V8 EN ANTI-PARALELO con R serie 15K (D1-D4, 82E149):
  // lineal EXACTA debajo del codo (el par no conduce), logaritmica C1 encima (V del zener
  // crece con ln de la corriente), SIMETRICA (sin 2o armonico).
  static double zenerLaw(double u, double k, double w) {
    double a = u < 0 ? -u : u;
    double v = a <= k ? a : k + w * std::log(1.0 + (a - k) / w);
    return u < 0 ? -v : v;
  }

  void applyDrive(double d, double sr) {     // NO toca el estado de los filtros
    double osr = os * sr;
    double dEff = driveExp() == 1.0 ? d : pow(d, driveExp());
    zenerModel = driveZener();
    normMap = driveNormMap();
    zk = driveZk(); zw = driveZw();
    double gmax = pow(10.0, driveZg() / 20.0);          // pote a tope
    zcal = 1.0 / zenerLaw(gmax, zk, zw);                // techo a 0 dBFS con entrada 0 dBFS
    gLin = pow(10.0, driveZg() * dEff / 20.0);
    k = 1.0 + driveK() * dEff;
    c2 = driveC2() * dEff;
    mkLin = pow(10.0, driveMkDb() * d / 20.0);
    double lfg = driveLfDb() * d;
    useShelf = lfg > 1e-9;                              // el clon zener no lleva estante LF
    if (useShelf) setLowShelf(shelf, 150.0, osr, lfg);
  }
  // Avanza la rampa (a tasa base, una vez por muestra).  Devuelve si la etapa debe
  // seguir en el camino de audio.
  bool advance(double sr) {
    if (driveSm == driveTgt) return driveSm > 1e-9;
    if (driveSm < driveTgt) { driveSm += driveRamp; if (driveSm > driveTgt) driveSm = driveTgt; }
    else { driveSm -= driveRamp; if (driveSm < driveTgt) driveSm = driveTgt; }
    applyDrive(driveSm, sr);
    return driveSm > 1e-9;
  }

  void reset() { xPrev = 0; dcL = 0; driveSm = 0; driveKnown = false;
    // (cazado por el test de preset de la sesion 5) la memoria de los biquads del
    // drive (estante LF + anti-alias a tasa OS) NO se limpiaba: al cargar un preset
    // o re-activar quedaba memoria vieja y la instancia nueva sonaba DISTINTA.
    shelf.reset(); lpA.reset(); lpB.reset(); lpC.reset(); lpD.reset();
    lpE.reset(); lpF.reset(); }
  void configure(double drive, double sr) {
    os = osEnable ? driveOs() : 1;   // P_OS off = etapa directa a tasa base
    lpN = driveLpN();
    double osr = os * sr;
    // anti-alias fijos a 20 kHz (no dependen del pote)
    setLpf2(lpA, 20000.0, osr); setLpf2(lpB, 20000.0, osr);
    setLpf2(lpC, 20000.0, osr); setLpf2(lpD, 20000.0, osr);
    setLpf2(lpE, 20000.0, osr); setLpf2(lpF, 20000.0, osr);
    driveTgt = drive;
    driveRamp = 1.0 / (driveXfadeMs() * 1e-3 * sr);
    if (!driveKnown || driveXfadeMs() <= 0.0) {   // arranque / A/B sin rampa: valor fijo
      driveKnown = true; driveSm = drive; applyDrive(drive, sr);
    }
  }
  double step(double x, double &yOut) {   // sub-paso a tasa OS
    double y = useShelf ? shelf.process(x) : x;
    if (c2 != 0.0) y = y + c2 * y * y;    // asimetria (solo modelo tanh / A/B manual)
    if (zenerModel) {
      // el pote EMPIEJA la señal en el previo (gLin) y el par recorta; el mapa `norm`
      // devuelve la ganancia de señal pequeña a 1 (el pote = cantidad de recorte, sin
      // cambiar el nivel); `phys` deja la ganancia+limitacion cruda del circuito.
      y = zenerLaw(y * gLin, zk, zw);
      y *= normMap ? (1.0 / gLin) : zcal;
    } else {
      y = std::tanh(k * y) / k;
    }
    y *= mkLin;
    if (os > 1) {                    // anti-alias solo existe con OS; con x1 directo
      y = lpA.process(y);            // la etapa NO filtra (alias honesto, con su
      y = lpB.process(y);            // medida en ESPEC 9)
      if (lpN >= 3) y = lpC.process(y);
      if (lpN >= 4) y = lpD.process(y);
      if (lpN >= 5) y = lpE.process(y);
      if (lpN >= 6) y = lpF.process(y);
    }
    yOut = y;
    return y;
  }
  // DC blocker a tasa base (HP un polo ~8 Hz): quita el offset de la asimetria
  double dcBlock(double y, double sr) {
    const double a = exp(-2 * M_PI * 8.0 / sr);
    dcL = a * dcL + (1.0 - a) * y;    // componente DC (lowpass)
    return y - dcL;                   // HP = todo - DC
  }
};

struct XxlChannel {
  DriveStage drive;
  // lineal
  double trimDb = 0, outDb = 0;
  bool invert = false;
  Biquad hp1, hp2, lp;
  Biquad hp1X, hp2X, lpX;              // camino VIEJO del crossfade de fc (x3//3)
  double fltXw = 1.0, fltXr = 0.0;      // blend viejo->nuevo (como eqWet/eqRamp de la EQ)
  Biquad hp1s, hp2s, lps;            // filtros dedicados al sidechain
  EqBand slf, slmf, shmf, shf;       // EQ dedicado al sidechain (mismos coef.)
  double hpfKnob = 0, lpfKnob = 0;
  bool hpfX3 = false, lpfD3 = false;   // botones x3//3 (F6.2 paso 1): x3 de la
                                       // frecuencia del HPF; /3 de la del LPF
  double lastFh = -1, lastFl = -1;     // ultimas fc aplicadas (anti-clic del boton)
  double hpWet = 0, lpWet = 0;          // crossfade OUT (2 ms)
  double hpWetT = 0, lpWetT = 0;
  // (bug cazado en sesion 5) tras un reset()/carga de preset la rampa de crossfade
  // quedaba a medias: el filtro "crecia" ~2 ms al cargar el preset.  snapWet hace que
  // la siguiente setCrossovers() iguale wet=wetT SIN rampa (el estado ya es el pedido).
  bool snapWet = true;
  EqBand lf, lmf, hmf, hf;

  // ---- RAMPA DE POLARIDAD (sesion 6) ---------------------------------------
  // `if (invert) g = -g` gira el signo de golpe: con una senoide de 100 Hz a 0.7 el salto
  // vale hasta 2x la amplitud instantanea (medido +21.3 dB sobre el slew natural de la
  // senal en test/probe_toggles.cpp) -> CLICK claro al tocar el boton de fase.  El signo
  // se cruza en XXL_POL_XFADE ms pasando por 0 (un duck de 6 ms, inaudible).
  double polCur = 1.0;
  bool polKnown = false;
  double stepPolarity(double sr) {
    double tgt = invert ? -1.0 : 1.0;
    if (!polKnown) { polKnown = true; polCur = tgt; return polCur; }
    if (polCur == tgt) return polCur;
    double r = 1.0 / (polXfadeMs() * 1e-3 * sr);
    if (polXfadeMs() <= 0.0) { polCur = tgt; return polCur; }
    if (polCur < tgt) { polCur += r; if (polCur > tgt) polCur = tgt; }
    else { polCur -= r; if (polCur < tgt) polCur = tgt; }
    return polCur;
  }

  // ---- RUTEO DE LOS FILTROS EN EL AUDIO, con crossfade y SITIO (sesion 6) ----
  // Los botones de ruteo meten/sacan los filtros del camino (FLT AL SC) o los cambian de
  // sitio (TO INPUT): medido +17.9 dB de click y +11.6 dB de pop (probe_toggles).
  // fltW = presencia en el sitio fltSite.  Cambiar de sitio hace una SALIDA cruzada en el
  // sitio viejo y, al llegar a 0, una ENTRADA cruzada en el nuevo: no se filtra dos veces
  // y no queda memoria vieja suelta (los filtros se limpian al mudarse).
  double fltW = 0.0;
  int fltSite = 0;                 // 0 = posicion normal, 1 = "TO INPUT"
  int fltWantPos = 0;              // posicion que pide el boton TO INPUT
  bool fltWantIn = false;          // los filtros deben estar en el camino de audio

  // Se llama desde los DOS sitios de filtros en cada muestra; solo aplica el sitio donde
  // el canal esta o esta cruzando (fltSite).  OJO: tiene efecto secundario (avanza fltW).
  inline double fltRoute(double v, int site, double sr) {
    if (site != fltSite) return v;
    double tgt = (fltWantPos != fltSite) ? 0.0 : (fltWantIn ? 1.0 : 0.0);
    if (fltW != tgt) {
      double ms = fltXfadeMs();
      if (ms <= 0.0) fltW = tgt;
      else {
        double r = 1.0 / (ms * 1e-3 * sr);
        if (fltW < tgt) { fltW += r; if (fltW > tgt) fltW = tgt; }
        else { fltW -= r; if (fltW < tgt) fltW = tgt; }
      }
    }
    if (fltW <= 0.0) {
      // ya no hay presencia aqui: si se pide otro sitio, nos mudamos limpios
      if (fltWantPos != fltSite && fltWantIn) {
        fltSite = fltWantPos;
        hp1.reset(); hp2.reset(); lp.reset();       // sin memoria del sitio anterior
      }
      return v;
    }
    double f = fltA(v, sr);
    if (fltW >= 1.0) return f;
    double w = fltW, ss = w * w * (3.0 - 2.0 * w);
    return v + (f - v) * ss;
  }

  // ---- PRESENCIA DEL DRIVE EN EL CAMINO, con crossfade (sesion 6) ------------
  // Al poner el pote desde 0 la etapa entraba de golpe: el interpolador sobre-muestreado
  // arranca con xPrev = 0 (interpola DESDE CERO) y los filtros del stage estan vacios ->
  // salto de +13.3 dB sobre el slew natural (probe_toggles).  Se cruza la presencia y se
  // ceba xPrev con la muestra actual.
  double driveW = 0.0;
  bool driveWasOn = false;
  // ---- crossfade del OS (opcion 2, 2-dic) ----------------------------------
  // Al cambiar P_OS la etapa DRIVE conmuta entre el camino x4+anti-alias y el directo
  // x1. Los dos senales son parecidas pero NO identicas (coloreado y fase): cambiar de
  // golpe hace salto (medido +27 dB sobre el slew en probe_toggles). Como con la
  // polaridad, se cruza desde la ULTIMA salida de la ruta vieja (hold congelado) a la
  // nueva en ~3 ms: sin click y sin duck de nivel.  osX=1 => ruta nueva plena.
  double osX = 1.0;
  double osHold = 0.0;   // ultima salida del camino drive (congelada al conmutar)
  double drivePresence(double sr, bool on) {
    double tgt = on ? 1.0 : 0.0;
    if (driveW != tgt) {
      double ms = driveXfadeMs();
      if (ms <= 0.0) driveW = tgt;
      else {
        double r = 1.0 / (ms * 1e-3 * sr);
        if (driveW < tgt) { driveW += r; if (driveW > tgt) driveW = tgt; }
        else { driveW -= r; if (driveW < tgt) driveW = tgt; }
      }
    }
    return driveW;
  }

  // ---- CROSSFADE DE COEFICIENTES DE LA EQ (sesion 6) ------------------------
  // Cambiar los coeficientes de un biquad en caliente suelta la energia almacenada en
  // sus z1/z2: conmutar BELL con el estante LF a +15 dB daba picos de +20 dB sobre el
  // regimen estacionario (medido en test/probe_eq_pop.cpp) -> REAPER muteaba la pista
  // por su proteccion antipico.  Solucion, la misma tecnica de los filtros: al cambiar
  // la configuracion guardamos el juego de biquads ANTERIOR (con su estado), el nuevo
  // arranca SIN estado y se cruzan en XXL_EQ_XFADE ms (6 ms de defecto).
  Biquad lfX, lmfX, hmfX, hfX;
  Biquad lfXo, lmfXo, hmfXo, hfXo;       // idem para las etapas OS de los estantes
  double eqWet = 1.0, eqRamp = 0.0;      // 1 = solo camino nuevo (nada cruzando)
  double eqAudW = 0.0;                   // presencia de la EQ en el AUDIO (crossfade)
  bool eqCfgKnown = false;
  double eqCfg[4][5] = {{0}};            // gain, freq, q, bell, sr aplicados

  void reset() {
    hp1.reset(); hp2.reset(); lp.reset();
    hp1s.reset(); hp2s.reset(); lps.reset();
    lf.bq.reset(); lmf.bq.reset(); hmf.bq.reset(); hf.bq.reset();
    lf.bqOs.reset(); lmf.bqOs.reset(); hmf.bqOs.reset(); hf.bqOs.reset();
    slf.bq.reset(); slmf.bq.reset(); shmf.bq.reset(); shf.bq.reset();
    slf.bqOs.reset(); slmf.bqOs.reset(); shmf.bqOs.reset(); shf.bqOs.reset();
    lfX.reset(); lmfX.reset(); hmfX.reset(); hfX.reset();
    lfXo.reset(); lmfXo.reset(); hmfXo.reset(); hfXo.reset();
    eqWet = 1.0; eqRamp = 0.0; eqCfgKnown = false; eqAudW = 0.0;
    polCur = 1.0; polKnown = false; fltW = 0.0;
    fltSite = 0; driveW = 0.0; driveWasOn = false;
    drive.reset();
    snapWet = true;
    fltXw = 1.0; fltXr = 0.0; lastFh = -1; lastFl = -1;
  }

  void setCrossovers(double sr) {
    double fh = hpfHzFromKnob(hpfKnob), fl = lpfHzFromKnob(lpfKnob);
    // x3 // /3 (F6.2 paso 1): el dial es fijo (serigrafía); el botón multiplica
    // o divide POR 3 la frecuencia resultante.  OUT (fh=0) sigue siendo OFF.
    if (hpfX3 && fh > 0) fh *= 3.0;
    if (lpfD3 && fl > 0) fl /= 3.0;
    hpWetT = fh > 0 ? 1 : 0;
    lpWetT = fl > 0 ? 1 : 0;
    if (snapWet) { hpWet = hpWetT; lpWet = lpWetT; snapWet = false; }
    // x3 // /3 conmutado CON el filtro puesto (ESPEC 2.0.4: ninguna etapa cambia
    // de golpe): la fc salta un factor 3.  No se bucea a seco (eso ES un click:
    // la señal sin filtro entra a full) -- se hace CROSSFADE viejo->nuevo como la
    // EQ: el camino viejo conserva su estado y el nuevo arranca limpio.
    // Sin crossfade: OUT->ON (su propio wet) y barrido continuo del dial (saltos
    // pequenos).  XXL_FLT_XFADE=0 = salto duro, para A/B.
    bool hpJump = fh > 0 && lastFh > 0 && (fh > 2.0 * lastFh || lastFh > 2.0 * fh);
    bool lpJump = fl > 0 && lastFl > 0 && (fl > 2.0 * lastFl || lastFl > 2.0 * fl);
    lastFh = fh; lastFl = fl;
    if (!snapWet && fltXfadeMs() > 0 && (hpJump || lpJump)) {
      // SE COPIAN SIEMPRE LOS DOS caminos (aunque solo salte uno): el camino que
      // no salta mezcla viejo==nuevo -> sin efecto.  Si se copiara solo el que
      // salta, el otro mezclaria con una copia ANTIGUA y quedaria corrupto.
      hp1X = hp1; hp2X = hp2; lpX = lp;           // coeficientes + estado actuales
      fltXw = 0.0; fltXr = 1.0 / (fltXfadeMs() * 1e-3 * sr);
    }
    if (hpJump) { hp1.reset(); hp2.reset(); }     // el nuevo arranca SIN energia
    if (lpJump) lp.reset();
    if (fh > 0) { setHpf1(hp1, fh, sr); setHpf2(hp2, fh, sr);
                 setHpf1(hp1s, fh, sr); setHpf2(hp2s, fh, sr); }
    if (fl > 0) { setLpf2(lp, fl > 20000 ? 20000 : fl, sr);
                  setLpf2(lps, fl > 20000 ? 20000 : fl, sr); }
  }
  void setEq(double sr) {
    double want[4][5] = {
      { lf.gain,  lf.freq,  lf.q,  lf.bell ? 1.0 : 0.0, sr },
      { lmf.gain, lmf.freq, lmf.q, 1.0,                 sr },
      { hmf.gain, hmf.freq, hmf.q, 1.0,                 sr },
      { hf.gain,  hf.freq,  hf.q,  hf.bell ? 1.0 : 0.0, sr },
    };
    bool changed = !eqCfgKnown;
    if (eqCfgKnown)
      for (int b = 0; b < 4; ++b)
        for (int k = 0; k < 5; ++k)
          if (want[b][k] != eqCfg[b][k]) changed = true;
    eqCfgKnown = true;
    for (int b = 0; b < 4; ++b)
      for (int k = 0; k < 5; ++k) eqCfg[b][k] = want[b][k];

    if (changed) {
      double ms = eqXfadeMs();
      if (ms > 0.0) {
        lfX = lf.bq; lmfX = lmf.bq; hmfX = hmf.bq; hfX = hf.bq;   // camino viejo, CON su estado
        lfXo = lf.bqOs; lmfXo = lmf.bqOs; hmfXo = hmf.bqOs; hfXo = hf.bqOs;
        eqRamp = 1.0 / (ms * 1e-3 * sr);
        eqWet = 0.0;
      } else { eqWet = 1.0; eqRamp = 0.0; }   // XXL_EQ_XFADE=0 -> salto duro (el viejo)
    }
    lf.update(sr); lmf.update(sr); hmf.update(sr); hf.update(sr);
    if (changed && eqWet < 1.0) {
      // el camino nuevo arranca SIN energia almacenada: el golpe lo absorbe la rampa
      lf.bq.reset(); lmf.bq.reset(); hmf.bq.reset(); hf.bq.reset();
      lf.bqOs.reset(); lmf.bqOs.reset(); hmf.bqOs.reset(); hf.bqOs.reset();
    }
    slf = lf; slmf = lmf; shmf = hmf; shf = hf;
    slf.bq.reset(); slmf.bq.reset(); shmf.bq.reset(); shf.bq.reset();
    slf.bqOs.reset(); slmf.bqOs.reset(); shmf.bqOs.reset(); shf.bqOs.reset();
  }
  // EQ con entra/sale del camino de audio CRUZADA (EQ IN / EQ AL SC).  eqA sigue
  // corriendo mientras la mezcla no este a 0, asi que el estado de la EQ esta vivo en los
  // dos sentidos (antes, al volver a meter la EQ, su estado estaba congelado).
  inline double eqMix(double v, bool inPath, double sr) {
    if (!inPath && eqAudW <= 0.0) return v;           // fuera y sin nada cruzando: directo
    double e = eqA(v);
    double tgt = inPath ? 1.0 : 0.0;
    if (eqAudW != tgt) {
      double ms = eqXfadeMs();
      if (ms <= 0.0) eqAudW = tgt;
      else {
        double r = 1.0 / (ms * 1e-3 * sr);
        if (eqAudW < tgt) { eqAudW += r; if (eqAudW > tgt) eqAudW = tgt; }
        else { eqAudW -= r; if (eqAudW < tgt) eqAudW = tgt; }
      }
    }
    if (eqAudW >= 1.0) return e;
    double w = eqAudW, ss = w * w * (3.0 - 2.0 * w);
    return v + (e - v) * ss;
  }

  // EQ/audio y EQ/SC (unidades por separado)
  inline double eqA(double v) {
    double a = v;
    a = lf.bq.process(a); a = lf.bqOs.process(a);
    a = lmf.bq.process(a); a = lmf.bqOs.process(a);
    a = hmf.bq.process(a); a = hmf.bqOs.process(a);
    a = hf.bq.process(a); a = hf.bqOs.process(a);
    if (eqWet < 1.0) {
      double b = v;
      b = lfX.process(b); b = lfXo.process(b);
      b = lmfX.process(b); b = lmfXo.process(b);
      b = hmfX.process(b); b = hmfXo.process(b);
      b = hfX.process(b); b = hfXo.process(b);
      double w = eqWet;
      eqWet = eqWet + eqRamp >= 1.0 ? 1.0 : eqWet + eqRamp;
      double s = w * w * (3.0 - 2.0 * w);        // smoothstep: sin rodilla en la pendiente
      return b + (a - b) * s;
    }
    return a;
  }
  inline double eqS(double v) {
    v = slf.bq.process(v); v = slf.bqOs.process(v);
    v = slmf.bq.process(v); v = slmf.bqOs.process(v);
    v = shmf.bq.process(v); v = shmf.bqOs.process(v);
    v = shf.bq.process(v); v = shf.bqOs.process(v); return v;
  }
  // filtros con crossfade ~2 ms (audio) y sin crossfade (SC, inaudible)
  inline double fltA(double v, double sr) {
    const double ramp = 1.0 / (0.002 * sr);
    double hw = hpWet;
    if (hw < hpWetT) hpWet = std::min(hw + ramp, hpWetT);
    else if (hw > hpWetT) { hpWet = std::max(hw - ramp, hpWetT); hw = hpWet; }
    // HPF; si hay crossfade de fc en curso (x3//3), mezclar camino viejo/nuevo
    double fw = hp1.process(v); fw = hp2.process(fw);
    bool xf = fltXw < 1.0;
    double w = fltXw, s = w * w * (3.0 - 2.0 * w);     // smoothstep, como la EQ
    if (xf) {
      double o = hp1X.process(v); o = hp2X.process(o);
      fw = o + (fw - o) * s;
      fltXw = std::min(w + fltXr, 1.0);
    }
    v = v * (1 - hw) + fw * hw;
    double lw = lpWet;
    if (lw < lpWetT) lpWet = std::min(lw + ramp, lpWetT);
    else if (lw > lpWetT) { lpWet = std::max(lw - ramp, lpWetT); lw = lpWet; }
    double gw = lp.process(v);
    if (xf) {
      double o = lpX.process(v);
      gw = o + (gw - o) * s;
    }
    return v * (1 - lw) + gw * lw;
  }
  inline double fltS(double v) {
    double fw = hp1s.process(v); fw = hp2s.process(fw); v = fw;
    return lps.process(v);
  }
};

// ---- dinámica E (ESPEC §7 + CIRCUITO §11.3) ---------------------------------
// Detector RMS: one-pole de potencia con balística ~10 ms (equivalente al
// AD536J + red del 82E10), ley en dB (sidechain real: 10 dB = 1 V).
// COMP: GR = (1-1/R)*over-easy(level-thr), rodilla W=6 dB; ataque 3..30 ms
// program-dependent (seguidor de la pendiente del frente de onda — la red AUTO
// del 82E10 carga con corriente proporcional a dL/dt) o FAST 3 ms; release
// exponencial (lineal en dB = log en amplitud) 0.1..4 s.
// GATE ∞:1 / EXPANDER 2:1 hacia abajo. Como en el canal E, el ATTACKE del
// expander gobierna la APERTURA (1.5 ms; FAST 100 µs) y el RELEASE el cierre
// (0.1..4 s). Histéresis de apertura 5 dB fija (el 82E10 no tiene red de
// histéresis: es comportamiento de la interacción A/R+RANGE; ESPEC §7).
// MAKE-UP estático (pote LIN.DUAL del 82E10): thr +10 -> 0 dB, thr -20 -> MK_FULL_DB.
// LINK: dominante gana (los diodos del 82E10 hacen OR de tensiones).
// GR total = GR_comp + GR_exp en serie sobre el mismo VCA (10 dB = 2 V).
//
// MK_FULL_DB -- tope del make-up con el umbral al fondo (thr -20):
//   15 dB  -> ley k=0.5 histórica: con RATIO 2 la salida queda CONSTANTE al barrer
//             THR (target del probe_mk original). En la escucha de F5 (sesión 3) el
//             usuario la juzga excesiva: sube el nivel de forma artificial.
//   5 dB   -> valor vigente (decisión de escucha 2026-11-28). Con k=1/6 la salida ya
//             NO es invariante al barrer THR: cae ~1/3 dB por dB de umbral (ratio 2),
//             que es lo que se oye en una mesa real cuando no hay make-up total.
// Para A/B por oído sin recompilar: XXL_MK_FULL=<dB> en el entorno del host.
static inline double mkFullDb() {
  static const double v = [] {
    double d = 5.0;
    if (const char *e = getenv("XXL_MK_FULL")) {
      double x = atof(e);
      if (x >= 0.0 && x <= 40.0) d = x;
    }
    return d;
  }();
  return v;
}

// Histéresis de la PUERTA (dB).  La puerta se cierra cuando el nivel del detector
// baja del umbral y no vuelve a abrir hasta umbral + HYST: con 0 dB (sin
// histéresis) una señal que roza el umbral chirria; con ventana grande la puerta
// se vuelve perezosa y se "come" finales.  Calibrada en 5 dB (medida con
// probe_gate_hyst: cierra en el umbral, abre en umbral + 5.00 dB).
// XXL_GATE_HYST=<0..20> permite A/B de oido sin recompilar, como XXL_MK_FULL.
// Semántica de la histéresis del gate (lea en cada llamada para poder conmutar en un test).
//   1 (DEFECTO desde 29-nov, decisión del usuario): spec SSL — abre en el pote y cierra a
//     pote-histéresis ("lower close threshold", S2/S3/S4/S5).
//   0: comportamiento viejo (aprobado a oído en sesión 5-6): abre a pote+histéresis y cierra
//     en el pote, es decir unos dB menos sensible.  A/B: XXL_GATE_SPEC=0.
static inline double gateSpec() {
  double d = 1.0;              // defecto = spec (adoptado 29-nov; XXL_GATE_SPEC=0 = viejo)
  if (const char *e = getenv("XXL_GATE_SPEC")) { double x = atof(e); if (x >= 0 && x <= 1) d = x; }
  return d;
}
// Pendiente del EXPANSOR 2:1 (sesion 9, 29-nov): S2 Revival p.11, «The Expander/Gate section
//   can act either as a ∞:1 Gate or, when the EXP switch is pressed, a 2:1 Downwards
//   Expander».  En un expansor 2:1 la SALIDA cae 2 dB por cada 1 dB que la ENTRADA cae bajo
//   el umbral -> la GR crece con pendiente 1,0 dB/dB (GR = thr − nivel, tope en RANGE; con
//   pendiente 0,5 seria un 1,5:1, la mitad de autoridad - queja del usuario al oirlo).
//   El viejo 0,5 (interpretacion inicial, embebida en los probes hasta 29-nov) queda como
//   A/B: XXL_EXP_SPEC=0.
static inline double expSpec() {
  double d = 1.0;              // defecto = spec 2:1 (pendiente GR 1,0 dB/dB)
  if (const char *e = getenv("XXL_EXP_SPEC")) { double x = atof(e); if (x >= 0 && x <= 1) d = x; }
  return d;
}
static inline double gateHystDb() {
  static const double v = [] {
    double d = 5.0;
    if (const char *e = getenv("XXL_GATE_HYST")) {
      double x = atof(e);
      if (x >= 0.0 && x <= 20.0) d = x;
    }
    return d;
  }();
  return v;
}

// --- MAKE-UP con RATIO (opcion B, 1-dic; fuentes y medida en CALIBRACION §35) ---------
// S3/S4: «The THRESHOLD **and RATIO** controls also provide automatic make-up gain …
// maintaining a steady output level regardless of the amount of compression» · S7 (Waves
// E-Channel): «make-up, **calculated from the Ratio and Threshold settings**» · S9 (SSL 4K
// E): «the **reference level** used to calculate the auto make-up gain … the level at which
// the input and output levels are the **same on the compressor gain curve**» · S14
// (Duality): «in conjunction with the **Ratio setting**».  Y S4/S2/S6: con RATIO 1:1 «the
// section is **inactive**» -> sin GR, luego sin make-up.
// Ley adoptada:  mk = MK_FULL * ratioFac(ratio) * f_knee(ref - thr) / (ref - thr_lo)
// i.e. la GR que habria EN el nivel de referencia (S9), escalada a MK_FULL (que sigue
// siendo el tope con el pote al fondo y ratio ∞).  MK_FULL=5 (escucha F5) => K = 5/20 =
// 0,25; con XXL_MK_FULL=20 se recupera el «steady output level» literal del manual.
// A/B: XXL_MK_LAW=0 = ley vieja (solo umbral, sesion 3); XXL_MK_REF_VU=<VU> desplaza la
// referencia (def 0 VU = -18 dBFS).

// Adelanto: la ley del make-up necesita la ley del RATIO, definida mas abajo.
static inline double cmpRatioTop();
static inline bool cmpTrueInf();

// Rodilla over-easy del compresor E (W = 6 dB, ESPEC §7). Es la MISMA que usa el make-up:
// la definicion del '4K E' es «la GR habria en el nivel de referencia sobre la curva».
static inline double cmpKneeF(double x) {
  const double W = 6.0;
  if (x <= -W / 2) return 0.0;
  if (x >=  W / 2) return x;
  return (x + W / 2) * (x + W / 2) / (2 * W);
}

// Factor de la ley del ratio, (1 - 1/R), con el techo del dial y la «∞» (true limiter).
static inline double ratioFac(double ratio) {
  double R = ratio; if (R < 1) R = 1;
  double rTop = cmpRatioTop();
  if (R >= rTop * (1.0 - 1e-6) && cmpTrueInf()) return 1.0;   // «∞» = limitador exacto
  if (R > rTop) R = rTop;
  return 1.0 - 1.0 / R;
}

// 1 (DEFECTO) = make-up con RATIO; 0 = ley vieja (solo umbral). A/B XXL_MK_LAW.
static inline bool mkLawRatio() {
  double d = 1.0;
  if (const char *e = getenv("XXL_MK_LAW")) { double x = atof(e); if (x >= 0 && x <= 1) d = x; }
  return d != 0.0;
}
// Nivel de REFERENCIA del make-up (S9): 0 dB VU = -18 dBFS. A/B XXL_MK_REF_VU (en VU).
static inline double mkRefDbfs() {
  double vu = 0.0;
  if (const char *e = getenv("XXL_MK_REF_VU")) { double x = atof(e); if (x >= -20 && x <= 10) vu = x; }
  return PARAM_DEFS[P_CMP_THR].max - 10.0 + vu;   // +10 VU -> 0 VU = -18 dBFS, + offset
}

static inline double makeupFromThr(double thr, double ratio) {
  double full = mkFullDb();
  double hi = PARAM_DEFS[P_CMP_THR].max, lo = PARAM_DEFS[P_CMP_THR].min;
  if (!mkLawRatio()) {                          // A/B: ley vieja, solo umbral
    double m0 = full * (hi - thr) / (hi - lo);
    if (m0 < 0) m0 = 0; if (m0 > full) m0 = full;
    return m0;
  }
  double ref = mkRefDbfs();
  double span = ref - lo; if (span < 1.0) span = 1.0;   // ref -> fondo del pote (20 dB)
  double f = cmpKneeF(ref - thr);
  if (f > span) f = span;
  double mk = full * ratioFac(ratio) * f / span;
  if (mk < 0) mk = 0; if (mk > full) mk = full;
  return mk;
}

// (version antigua de la firma, solo umbral -- la usa el A/B XXL_MK_LAW=0 y los probes
//  que quieren la ley vieja explicitamente)
static inline double makeupStaticOnly(double thr) {
  double full = mkFullDb();
  double hi = PARAM_DEFS[P_CMP_THR].max, lo = PARAM_DEFS[P_CMP_THR].min;
  double mk = full * (hi - thr) / (hi - lo);
  if (mk < 0) mk = 0; if (mk > full) mk = full;
  return mk;
}

// GATE/EXPANDER (sesión 3, decisión de escucha del usuario: «el fast attack del
// gate es todavía lento; recuerdo el original más agresivo»). Dos causas:
//  1) el detector: con el RMS de 10 ms del compresor la APERTURA va detrás del
//     frente de onda. El camino del expander usa su PROPIO detector, rápido
//     (tau 1 ms; FAST 0.1 ms) — el ataque de la spec (1.5 ms/40 dB) sería
//     inalcanzable con un detector de 10 ms. Decisión de proyecto anotada
//     (el 82E10 lleva conversores RMS-DC por caminos; el del expander no está medido).
//  2) la envolvente: la spec es «a controlled LINEAR attack time of 1.5 ms per
//     40 dB» (S2/S3/S4/S5; fast 100 µs/40 dB) → la apertura se implementa como
//     RAMPA LINEAL en dB (26.7 dB/ms; FAST 400 dB/ms), no como un polo.
// Cierre = RELEASE exponencial (0.1–4 s), como antes.
// ================= ATAQUE del compresor: RAMPA LINEAL en dB (29-nov, F5.9) =================
// SSL no cifra el ataque como un tau: lo cifra como TIEMPO POR BLOQUE DE GANANCIA REDUCIDA.
//   FAST   = 3 ms por 20 dB de GR  (S2/S3/S4/S5/S9)                      -> 6.667 dB/ms
//   normal = program-dependent 3..30 ms: "a steep wavefront is met with a correspondingly
//            fast attack; attack time decreases to meet gentler level changes" (S6)
// El circuito (CIRCUITO 11.3): C5 3u3 se carga por R19 300R (FAST) o R22 1K (SLOW), y en AUTO
// T4 BC212 inyecta una corriente PROPORCIONAL A LA PENDIENTE => seguidor de pendiente, no tau
// fijo.  El modelo anterior (polo exponencial + pendiente tomada de la SALIDA del detector RMS
// de 10 ms) se clavaba en el techo de 30 ms (CALIBRACION 19).  Ahora: la pendiente se mide
// sobre una envolvente RAPIDA (lo que ve el seguidor del circuito: la senal rectificada, no la
// media de 10 ms) y la GR sube en RAMPA LINEAL entre 20 dB/30 ms y 20 dB/3 ms.
// A/B con la ley vieja: XXL_ATK_LIN=0.
static inline double atkLin() {
  static const double v = [] { double d = 1.0;
    if (const char *e = getenv("XXL_ATK_LIN")) { double x = atof(e); if (x >= 0 && x <= 1) d = x; }
    return d; }();
  return v;
}
// Balistica del DETECTOR del compresor (el AD536J true-RMS del 82E10).
// OJO: los 10 ms de siempre eran SUPUESTO nuestro, no un valor trazado del esquema: en el
// AD536A la media la fija solo el condensador CAV ("time constant = 25 ms per uF", datasheet),
// y en el 82E10 lo trazado dice "R7 36K + C2 3n3 fijan la balistica", valor no confirmable a
// esta resolucion.  El ATTACK switch del esquema (pin 21) SOLO cambia la red de carga de C5
// (R19 300R FAST / R22 1K SLOW / T4 AUTO) - no hay detector separado para FAST.  Aun asi, con
// 10 ms de media la rampa de 3 ms queda tapada por la propia deteccion (t90 ~10 ms) y FAST
// suena igual que NORMAL; por eso se expone XXL_CMP_DET_FAST para audicion (29-nov, oido del
// usuario: el FAST original aplastaba mas bombo/caja).
static inline double cmpDetMs() {        // tau del detector, modo NORMAL (defecto 10 ms)
  double d = 10.0;
  if (const char *e = getenv("XXL_CMP_DET")) { double x = atof(e); if (x >= 0.05 && x <= 50) d = x; }
  return d;
}
static inline double cmpDetFastMs() {    // tau del detector CON EL BOTON FAST
  double d = 1.0;   // DEFECTO 1 ms (adoptado 29-nov, oido del usuario): FAST = 3 ms reales.
                    // XXL_CMP_DET_FAST=0 lo iguala al NORMAL (balistica larga de siempre).
  if (const char *e = getenv("XXL_CMP_DET_FAST")) { double x = atof(e); if (x >= 0 && x <= 50) d = x; }
  return d;
}
static inline double atkFastMs() {   // FAST: ms por cada 20 dB de GR (spec SSL = 3)
  static const double v = [] { double d = 3.0;
    if (const char *e = getenv("XXL_ATK_FAST_MS")) { double x = atof(e); if (x >= 0.2 && x <= 20) d = x; }
    return d; }();
  return v;
}
static inline double atkSlowMs() {   // tope del modo normal: ms por 20 dB (spec = 30)
  static const double v = [] { double d = 30.0;
    if (const char *e = getenv("XXL_ATK_SLOW_MS")) { double x = atof(e); if (x >= 3 && x <= 120) d = x; }
    return d; }();
  return v;
}
// Techo del RATIO (F6.2 paso 4, 1-dic): el fondo del dial es la «∞» serigrafiada (el
// frontal UAD marca 1 2 3 5 8 20 ∞ y CIRCUITO §5 dice «tope horario = limitador
// verdadero»).  Un param no puede valer infinito: «∞» = RATIO_TOP = 100:1, el TECHO
// INTERNO del modelo (igual que el «∞:1» de la puerta, que se modela con techo).  Con
// 100:1 la GR queda a 1 % del limitador ideal: a 40 dB de sobre-paso, 0,40 dB de error;
// a 10 dB, 0,10 dB.  Continuo y monotono, sin meseta.  A/B: XXL_CMP_RATIO_TOP=20
// recupera el techo viejo (20:1 = «LIMIT»).  Nota rodilla: W=6 dB NO se cierra con ∞
// (una meseta de 6 dB sigue siendo «over-easy»; si el titular pide limitador duro se
// hara como ley aparte).
static inline double cmpRatioTop() {
  static const double v = [] { double d = 100.0;
    if (const char *e = getenv("XXL_CMP_RATIO_TOP")) { double x = atof(e); if (x >= 20 && x <= 1000) d = x; }
    return d; }();
  return v;
}

// «∞» = LIMITADOR VERDADERO en el fondo del dial (1-dic, opcion B; el titular quiere
// emular la 4000 E lo mejor posible).  Tres fuentes lo dicen literal:
//   S4 X-Rack E Series Dynamics: «Turning the control clockwise increases the compression
//     ratio, giving a TRUE LIMITER at the fully clockwise position» + specs «Ratio (slope)
//     Variable from 1 to infinity (limit)».
//   S2 Revival 4000 (consola E, EQ 02/242): «…to give a TRUE LIMITER at the fully
//     clockwise position» + specs idem.
//   Manual de consola (cap. 611G; ojo: el PDF es el manual G Series, que cubre E porque
//     «son basicamente muy similares»): «…to give a TRUE PEAK LIMITER in the fully
//     clockwise position».
// O sea: al final del pote la GR = sobre-paso EXACTO (factor 1,0), no 0,99.  Solo rige en
// el ultimo punto: por debajo sigue la ley continua 1-1/R (el salto en el fondo es 1/R^2,
// ~1 %: con x=14 dB, 0,14 dB).  No hay evidencia de que la rodilla cambie con el ratio: la
// rodilla es un MODO (PK = peak sensing -> hard knee), y ahi seguimos con over-easy W=6 dB.
// A/B: XXL_CMP_TRUE_INF=0 deja el tope en 100:1 (comportamiento de la opcion A).
// El modo legacy XXL_CMP_RATIO_TOP=20 (techo viejo) NO activa limitador verdadero: la «∞»
// solo existe si el techo cae en el tramo serigrafiado (>= RATIO_LIM_TXT = 50:1).
static inline bool cmpTrueInf() {
  static const bool v = [] {
    double top = cmpRatioTop();
    if (top < 50.0) return false;                 // modo legacy (techo 20:1) = sin «∞»
    if (const char *e = getenv("XXL_CMP_TRUE_INF")) return atof(e) != 0.0;
    return true;
  }();
  return v;
}
static inline double atkDetMs() {    // envolvente rapida del seguidor de pendiente (ms)
  static const double v = [] { double d = 1.0;
    if (const char *e = getenv("XXL_ATK_DET")) { double x = atof(e); if (x >= 0.05 && x <= 10) d = x; }
    return d; }();
  return v;
}
static inline double atkSlo() {      // pendiente (dB/ms) que vale por ataque LENTO
  static const double v = [] { double d = 2.0;
    if (const char *e = getenv("XXL_ATK_SLO")) { double x = atof(e); if (x >= 0.1 && x <= 50) d = x; }
    return d; }();
  return v;
}
static inline double atkShi() {      // pendiente (dB/ms) que vale por ataque RAPIDO
  static const double v = [] { double d = 20.0;
    if (const char *e = getenv("XXL_ATK_SHI")) { double x = atof(e); if (x >= 1 && x <= 400) d = x; }
    return d; }();
  return v;
}

static const double EXP_RATE_SLOW = 40.0 / 0.0015;   // 26.67 dB/ms
static const double EXP_RATE_FAST = 40.0 / 0.0001;   // 400 dB/ms

struct Dyn {
  // config (valores físicos; la pone setParams)
  double cmpThr = 0, cmpRel = 0.5, ratio = 2;
  bool cmpIn = false, cmpFast = false, dynOn = false;
  double expThr = -20, expRel = 0.2, expRange = 0;
  bool expIn = false, expGate = true, expFast = false;
  double expDetTau = 1.0e-3;        // tau del detector propio del expander (s)

  // estado
  double rmsP = 0, rmsPE = 0, levelPrev = -200;
  // seguidor de pendiente: envolvente rapida + pendiente sobre VENTANA (no muestra a muestra,
  // que en el dominio dB se dispara con cualquier salto).  Anillo de 1 ms de levelF.
  static const int SLOPK = 1024;
  double sloBuf[SLOPK];
  int sloIdx = 0, sloFill = 0;
  double rmsF = 0, slpF = 0;
  double grC = 0, grE = 0;
  bool gateClosed = false;

  void reset() { rmsP = 0; rmsPE = 0; levelPrev = -200; grC = 0; grE = 0;
                 rmsF = 0; slpF = 0; sloIdx = 0; sloFill = 0;
                 for (int i = 0; i < SLOPK; ++i) sloBuf[i] = -200.0;
                 gateClosed = false; }

  // una muestra del sidechain; actualiza envoltorios y devuelve GR total (dB)
  void update(double x, double sr) {
    // RMS one-pole sobre la potencia; con senoide pura converge a level = 20log10(A) dBFS
    // (10log10(A^2/2)+3.0103) - la tau NO cambia la ley en regimen permanente, solo la
    // transitoria.  tau: XXL_CMP_DET (defecto 10 ms) y XXL_CMP_DET_FAST con el boton FAST.
    double detMs = cmpDetMs();
    if (cmpFast) { double f = cmpDetFastMs(); if (f > 0.02) detMs = f; }
    if (detMs < 0.05) detMs = 0.05;
    const double kRms = 1.0 - exp(-1.0 / (detMs * 1e-3 * sr));
    rmsP += kRms * (x * x - rmsP);
    double level = 10.0 * log10(rmsP + 1e-12) + 3.0103;

    // ---- compresor ----------------------------------------------------------
    double dC = 0;
    if (dynOn && cmpIn) {
      // Rodilla over-easy W=6 dB (cmpKneeF) y factor del ratio (ratioFac, con la «∞»
      // = true limiter).  Helpers COMPARTIDOS con el make-up: la definicion del '4K E' (S9)
      // es justo «la GR que habria en el nivel de referencia sobre la curva de ganancia».
      dC = ratioFac(ratio) * cmpKneeF(level - cmpThr);
    }
    double dLms = (level - levelPrev) * sr / 1000.0;   // dB por ms (solo modo exponencial)
    levelPrev = level;

    // ---- seguidor de pendiente (T4 BC212): envolvente RAPIDA, no la media de 10 ms ----
    // Pendiente = (levelF(t) - levelF(t - W)) / W con W = XXL_ATK_DET (defecto 1 ms).  Es la
    // "empinadura del frente" que S6 pide: 20 dB en 1 ms = frente empinado; 20 dB en 10 ms =
    // frente suave.  Medirla muestra a muestra dispararia en dB cualquier salto minimo.
    const double kF = 1.0 - exp(-1.0 / (atkDetMs() * 1e-3 * sr));
    rmsF += kF * (x * x - rmsF);
    double levelF = 10.0 * log10(rmsF + 1e-12) + 3.0103;
    int W = (int)(atkDetMs() * 1e-3 * sr); if (W < 1) W = 1; if (W > SLOPK) W = SLOPK;
    double sIns = 0;
    if (sloFill >= W) {
      sIns = (levelF - sloBuf[sloIdx]) * (sr / 1000.0) / (double)W;   // dB por ms
      if (!(sIns > 0)) sIns = 0;                                       // solo frentes de SUBIDA
    } else ++sloFill;
    sloBuf[sloIdx] = levelF; sloIdx = (sloIdx + 1) % SLOPK;
    const double kSl = 1.0 - exp(-1.0 / (atkDetMs() * 1e-3 * sr));   // suavizado de la pendiente
    slpF += kSl * (sIns - slpF);

    // RAMPA LINEAL en dB (lo que SSL cifra como "3 ms por 20 dB") o polo exponencial (A/B)
    const double rateFast = 20.0 / atkFastMs();           // dB/ms
    const double rateSlow = 20.0 / atkSlowMs();           // dB/ms
    double rateA = rateSlow;
    if (cmpFast) rateA = rateFast;
    else {
      double lo = atkSlo(), hi = atkShi(); if (hi <= lo) hi = lo + 1.0;
      double t = (slpF - lo) / (hi - lo); if (t < 0) t = 0; if (t > 1) t = 1;
      rateA = rateSlow + (rateFast - rateSlow) * t;       // 20/30 -> 20/3 dB/ms
    }

    double tauA = 0.003;                                  // modo viejo (XXL_ATK_LIN=0)
    if (!cmpFast) {
      double s = dLms > 0 ? dLms : 0;
      double t = s / 3.0; if (t > 1) t = 1;
      tauA = 0.030 - 0.027 * t;
    }
    if (dC > grC) {
      if (atkLin() > 0.5) {
        double st = rateA * 1000.0 / sr;                  // dB por muestra
        grC += st; if (grC > dC) grC = dC;                // la rampa se para al llegar al obj.
      } else {
        grC += (dC - grC) * (1.0 - exp(-1.0 / (tauA * sr)));
      }
    } else          grC += (dC - grC) * (1.0 - exp(-1.0 / (cmpRel * sr)));

    // ---- gate / expander ------------------------------------------------------
    // Detector propio rápido (ver cabecera de esta sección)
    const double tauE = expDetTau > 1e-6 ? expDetTau : 1e-6;
    const double kRmsE = 1.0 - exp(-1.0 / (tauE * sr));
    rmsPE += kRmsE * (x * x - rmsPE);
    double levelE = 10.0 * log10(rmsPE + 1e-12) + 3.0103;

    double dE = 0;
    if (dynOn && expIn && expRange > 0) {
      double below = expThr - levelE;
      if (gateSpec() > 0.5 && expGate) {   // defecto: spec
        // HISTÉRESIS TAL COMO LA DEFINE SSL (S2/S3/S4/S5): "For any given 'OPEN' setting, the
        // Exp/Gate will have a LOWER 'CLOSE' threshold.  The hysteresis value is increased as
        // the Threshold is lowered to maintain stable operation".  Es decir: el POTE marca la
        // APERTURA y el cierre queda en pote - histéresis.
        // El viejo modo (aprobado a oído en sesión 5-6: abre a pote+histéresis y cierra en el
        // pote, unos dB menos sensible) queda disponible con XXL_GATE_SPEC=0.
        if (gateClosed) { if (levelE > expThr) gateClosed = false; }
        else if (levelE < expThr - gateHystDb()) gateClosed = true;
        dE = gateClosed ? expRange : 0.0;
      } else if (below > 0) {
        // ∞:1: todo el RANGE; 2:1: GR = (thr−nivel)·1,0 dB/dB con tope en RANGE (spec S2;
        // con XXL_EXP_SPEC=0 vuelve el viejo 0,5 = 1,5:1)
        dE = expGate ? expRange : below * (expSpec() > 0.5 ? 1.0 : 0.5);
        if (dE > expRange) dE = expRange;
        gateClosed = true;
      } else if (gateClosed && expGate && levelE < expThr + gateHystDb()) {
        dE = expRange;       // histéresis solo en el gate (5 dB, ver gateHystDb)
      } else {
        gateClosed = false;
      }
    } else gateClosed = false;
    // Cierre (sube la GR) = release exponencial; APERTURA = rampa LINEAL en dB
    if (dE > grE) grE += (dE - grE) * (1.0 - exp(-1.0 / (expRel * sr)));
    else {
      double rate = (expFast ? EXP_RATE_FAST : EXP_RATE_SLOW) / sr;   // dB/muestra
      grE = dE > grE - rate ? dE : grE - rate;
      if (grE < 0) grE = 0;
    }
  }

  double gr() const { double g = grC + grE; return g < 0 ? 0 : g; }
  // medidores por separado (dos columnas de LEDs, decisión F5 del usuario)
  double grComp() const { return grC < 0 ? 0 : grC; }
  double grExp() const { return grE < 0 ? 0 : grE; }
};

struct XxlDSP {
  double sr = 44100.0;
  bool eqIn = true, driveOn = false;
  bool snapRoute = true;            // el siguiente refresh() fija el ruteo sin rampa
  bool osWas = true;                // ultimo P_OS visto (toggle OS x4<->x1, opcion 2 2-dic)
  // Presencia de la DINAMICA en el camino (boton DYN IN) con rampa: quitar la GR y el
  // make-up de golpe hace CLICK (+14.1 dB medidos en probe_toggles).
  double dynW = 1.0;
  double grHeld0 = 0, grHeld1 = 0;   // ultima GR aplicada (congelada al sacar la dinamica)
  double stepDynW(double sr, bool on) {
    double tgt = on ? 1.0 : 0.0;
    if (dynW == tgt) return dynW;
    double ms = dynXfadeMs();
    if (ms <= 0.0) { dynW = tgt; return dynW; }
    double r = 1.0 / (ms * 1e-3 * sr);
    if (dynW < tgt) { dynW += r; if (dynW > tgt) dynW = tgt; }
    else { dynW -= r; if (dynW < tgt) dynW = tgt; }
    return dynW;
  }
  int  dynTo = 0;                 // 0 DYN(pre-EQ) | 1 E(post-EQ) | 2 KEY
  bool eqSc = false, eqPre = false, fltToIn = false, fltSc = false;       // secciones "in" (ruteo completo: F3)
  XxlChannel ch[2];
  Dyn dyn[2];
  bool link = true;
  double makeupDb = 0;

  double grDb = 0.0;                    // medidor: GR total del bloque
  double grCompDb = 0.0;                // columna COMP del medidor doble
  double grExpDb = 0.0;                 // columna GATE del medidor doble
  bool clipping = false;
  double outPk = 0.0;                   // medidor: peak de SALIDA (lineal, con decaimiento)
  double ovlHold = 0.0;                 // retención del LED OVL (muestras)
  bool ovl = false;

  void setSampleRate(double s) { sr = s <= 0 ? 44100.0 : s; }
  double sampleRate() const { return sr; }
  // Polaridad para el glue del plugin: el camino BYPASS de POWER no pasa por el DSP y
  // necesita la MISMA rampa.  stepPolarity avanza la rampa (una vez por muestra);
  // polGain solo la lee (para cuando el DSP ya la ha avanzado en este bloque).
  double stepPolarity(int c) { return ch[c < 0 ? 0 : (c > 1 ? 1 : c)].stepPolarity(sr); }
  double polGain(int c) const { return ch[c < 0 ? 0 : (c > 1 ? 1 : c)].polCur; }
  void reset() {
    snapRoute = true;        // tras reset()/activate no hay senal que cruzar: el ruteo se FIJA
    grDb = 0.0; grCompDb = 0.0; grExpDb = 0.0; clipping = false;
    dynW = 1.0;
    ovlHold = 0.0; ovl = false; outPk = 0.0;
    ch[0].reset(); ch[1].reset(); dyn[0].reset(); dyn[1].reset();
  }

  // El plugin llama esto cuando cambian parámetros; v[] = valores físicos.
  void refresh(const double v[P_NPARAMS]) {
    eqIn = v[P_EQ_IN] > 0.5;
    // DRIVE sin botón: el propio pote tiene OFF en las 7h (decisión F5)
    driveOn = v[P_DRIVE] > 1e-3;
    // OS conmutable (opcion 2, 2-dic): P_OS (clic en el logo APOLO) manda de verdad.
    // On  = DRIVE a x4 con anti-alias 20 kHz (el sonido aprobado; defecto del param = 1).
    // Off = etapa DIRECTA a tasa base, sin interpolador ni LP: alias audible a 0.1 dB.
    // Conmutar CON señal encima no hace click: se suelta el duck de presencia del DRIVE
    // (driveW=0) y el camino nuevo entra cruzando en XXL_DRIVE_XF ms, como el boton DRIVE.
    const bool osOn = v[P_OS] > 0.5;
    double dt = v[P_DYN_TO]; dynTo = dt < 0.5 ? 0 : (dt < 1.5 ? 1 : 2);
    eqSc = v[P_EQ_SC] > 0.5;
    eqPre = v[P_EQ_PRE] > 0.5 && !eqSc;   // EQ SC excluye PRE DYN (ESPEC §4)
    fltSc = v[P_FLT_SC] > 0.5;            // SC anula TO INPUT (ESPEC §4)
    fltToIn = v[P_FLT_IN] > 0.5 && !fltSc;                        // filtros en el camino (ruteo: F3)
    // Ruteo de los filtros: se pide la posicion (TO INPUT) y la presencia en el audio, y
    // el canal cruza solo (fltRoute).  En el ARRANQUE (reset() -> activate) se FIJA sin
    // rampa: ahi no hay senal que cruzar y los probes miden la respuesta desde el bloque 1.
    const bool fltAudNow = !fltSc;      // filtros en el AUDIO (en process() es fltAud)
    if (snapRoute) {
      for (int c = 0; c < 2; ++c) {
        ch[c].fltWantPos = fltToIn ? 1 : 0;
        ch[c].fltWantIn = fltAudNow;
        ch[c].fltSite = fltToIn ? 1 : 0;
        ch[c].fltW = fltAudNow ? 1.0 : 0.0;
        ch[c].eqAudW = (eqIn && !eqSc) ? 1.0 : 0.0;
        ch[c].driveW = v[P_DRIVE] > 1e-3 ? 1.0 : 0.0;
        ch[c].driveWasOn = v[P_DRIVE] > 1e-3;
      }
      dynW = (v[P_DYN_IN] > 0.5 && dynTo != 2) ? 1.0 : 0.0;   // arranque: sin rampa
      osWas = osOn;                                            // arranque: sin duck
      snapRoute = false;
    } else {
      for (int c = 0; c < 2; ++c) {
        ch[c].fltWantPos = fltToIn ? 1 : 0;
        ch[c].fltWantIn = fltAudNow;
      }
      if (osOn != osWas) {           // toggle OS en marcha: crossfade de ruta (osX=0).
        osWas = osOn;                // OJO: NO soltar el duck de presencia (driveW): el paso
        ch[0].osX = 0.0;             // a raw de golpe hace un salto MAYOR que el propio
        ch[1].osX = 0.0;             // cambio de OS (primer intento: +27 dB de click)
      }
    }
    link = v[P_LINK] > 0.5;
    // mk con RATIO (opcion B, 1-dic): mk = MK_FULL * ratioFac * f_knee(ref-thr)/span.
    // Con RATIO 1:1 el mk es 0 (S4/S2/S6: «the section is inactive»).  ESPEC §6, CALIBRACION §35.
    makeupDb = makeupFromThr(v[P_CMP_THR], v[P_RATIO]);
    for (int c = 0; c < 2; ++c) {
      XxlChannel &x = ch[c];
      x.trimDb = v[P_TRIM]; x.outDb = v[P_OUT_FADER]; x.invert = v[P_POLARITY] > 0.5;
      x.hpfKnob = v[P_HPF]; x.lpfKnob = v[P_LPF];
      x.hpfX3 = v[P_HPF_X3] > 0.5; x.lpfD3 = v[P_LPF_D3] > 0.5;
      x.lf.gain = v[P_LF_GAIN];  x.lf.freq = v[P_LF_FREQ];
      x.lf.bell = v[P_LF_BELL] > 0.5; x.lf.lowShelf = true;
      x.lf.q = x.lf.bell ? 1.7 : 1.0;
      x.lmf.gain = v[P_LMF_GAIN]; x.lmf.freq = v[P_LMF_FREQ]; x.lmf.q = v[P_LMF_Q];
      x.lmf.bell = true;  x.lmf.qVar = true;   // Q variable -> techo 15..18 (Rev.4)
      x.hmf.gain = v[P_HMF_GAIN]; x.hmf.freq = v[P_HMF_FREQ]; x.hmf.q = v[P_HMF_Q];
      x.hmf.bell = true;  x.hmf.qVar = true;
      x.hf.gain = v[P_HF_GAIN];  x.hf.freq = v[P_HF_FREQ];
      x.hf.bell = v[P_HF_BELL] > 0.5; x.hf.lowShelf = false;
      x.hf.q = 1.0;
      x.setCrossovers(sr);
      x.setEq(sr);
      x.drive.osEnable = osOn;
      x.drive.configure(v[P_DRIVE], sr);
      Dyn &d = dyn[c];
      d.cmpThr = v[P_CMP_THR]; d.cmpRel = v[P_CMP_REL]; d.ratio = v[P_RATIO];
      d.cmpFast = v[P_CMP_FATK] > 0.5;
      // DYN_IN mete SÉLAMENTE compresor Y gate/expander (fuera CMP_IN/EXP_IN,
      // decisión F5 del usuario: menos botones redundantes)
      d.dynOn = v[P_DYN_IN] > 0.5;
      d.cmpIn = d.dynOn;
      d.expIn = d.dynOn;
      d.expThr = v[P_EXP_THR]; d.expRel = v[P_EXP_REL]; d.expRange = v[P_EXP_RANGE];
      d.expGate = v[P_EXP_MODE] < 0.5;
      d.expFast = v[P_EXP_FATK] > 0.5;
      d.expDetTau = d.expFast ? 0.1e-3 : 1.0e-3;   // detector del expander
    }
  }

  // Matriz ESPEC §4: IN(trim/drive) -> [FLT to IN] -> {DYN|E|KEY} ->
  // [EQ segun PRE/pos] -> [FLT normal] -> OUT(fader). Sidechain dedicado:
  // EQ/FLT propios si sus botones SC; tap segun DYN_TO. POWER off: plugin.
  void process(double *const *in, double *const *out, int n) {
    bool act = dyn[0].dynOn;          // DYN_IN = compresor + gate/expander
    bool eqAud = eqIn && !eqSc;
    // Con la EQ fuera no debe quedar ninguna rampa cruzando: el estado del camino viejo
    // ya no se alimenta y al re-activar EQ IN soltarlo producia un golpe.
    if (!eqAud) { ch[0].eqWet = 1.0; ch[1].eqWet = 1.0; }
    bool fltAud = !fltSc;                       // FLT al SC los quita del audio
    double tg0 = pow(10.0, ch[0].trimDb / 20.0), tg1 = pow(10.0, ch[1].trimDb / 20.0);
    double og0 = ch[0].outDb <= -79.5 ? 0.0 : pow(10.0, ch[0].outDb / 20.0);
    double og1 = ch[1].outDb <= -79.5 ? 0.0 : pow(10.0, ch[1].outDb / 20.0);
    // La polaridad NO se aplica aqui: va por muestra con rampa (stepPolarity), porque
    // girar el signo de golpe en mitad de un ciclo hace CLICK (sesion 6).
    double mk = makeupDb;                        // el comp siempre va con DYN_IN
    const double osRamp = 1.0 / (3.0e-3 * sr);   // crossfade del toggle OS: 3 ms
    double grMax = 0, gcMax = 0, geMax = 0, peak = 0;
    auto updMeter = [&]() {
      double c0 = dyn[0].grComp(), c1 = dyn[1].grComp();
      double e0 = dyn[0].grExp(),  e1 = dyn[1].grExp();
      if (c0 > gcMax) gcMax = c0;
      if (c1 > gcMax) gcMax = c1;
      if (e0 > geMax) geMax = e0;
      if (e1 > geMax) geMax = e1;
    };
    double *i0 = in[0], *i1 = in[1], *o0 = out[0], *o1 = out[1];

    // Sitio de la EQ en la cadena: 0 = antes de la dinamica, 1 = despues, 2 = en las
    // posiciones E/KEY.  UN solo sitio por muestra: asi eqA nunca se llama dos veces
    // (dos llamadas avanzarian dos veces su estado).
    int eqSite = (dynTo == 0) ? (eqPre ? 0 : 1) : 2;

    for (int i = 0; i < n; ++i) {
      double v0 = i0[i] * tg0, v1 = i1[i] * tg1;
      // La ganancia de la dinamica (GR + make-up) se aplica SIEMPRE que haya presencia,
      // con la GR retenida: si no, al sacar DYN IN la ganancia desaparece de golpe
      // (+14.1 dB de click, probe_toggles) porqu el bloque `if (act)` simplemente se salta.
      bool dynAud = act && dynTo != 2;             // dinamica aplicada al AUDIO
      double dw = stepDynW(sr, dynAud);            // presencia, por muestra (XXL_DYN_XFADE)
      // El pote de DRIVE va con rampa (advance): la etapa se queda en el camino mientras
      // el valor suavizado no llega a 0, que es lo que quita el golpe al encender/apagar.
      // OJO: advance() TIENE EFECTO SECUNDALE (sube la rampa y reconfigura los filtros),
      // asi que esta prohibido evaluarlos con `||` a secas: el `||` corta en corto y el
      // canal derecho no avanzaba nunca su rampa -> el DRIVE funcionaba en L y en R no
      // (bug reportado por el usuario en la sesion 6, seccion I de probe_drive).
      bool dOn0 = ch[0].drive.advance(sr);
      bool dOn1 = ch[1].drive.advance(sr);
      bool dOn = dOn0 || dOn1;
      double raw0 = v0, raw1 = v1;        // senal SIN drive, para cruzar la presencia
      if (dOn) {
        // Al ENTRAR en la etapa se ceba xPrev con la muestra actual: si no, el
        // interpolador sobre-muestreado interpola desde 0 y el primer sub-paso da un salto.
        if (!ch[0].driveWasOn && dOn0) { ch[0].drive.xPrev = raw0; ch[0].osX = 1.0; }
        if (!ch[1].driveWasOn && dOn1) { ch[1].drive.xPrev = raw1; ch[1].osX = 1.0; }
        const int os = ch[0].drive.os;
        const double inv = 1.0 / (double)os;
        double y0, y1, xp = ch[0].drive.xPrev;
        for (int jj = 0; jj < os; ++jj)
          ch[0].drive.step(xp + (v0 - xp) * inv * (jj + 1), y0);
        ch[0].drive.xPrev = v0;
        v0 = ch[0].drive.dcBlock(y0, sr);
        xp = ch[1].drive.xPrev;
        for (int jj = 0; jj < os; ++jj)
          ch[1].drive.step(xp + (v1 - xp) * inv * (jj + 1), y1);
        ch[1].drive.xPrev = v1;
        v1 = ch[1].drive.dcBlock(y1, sr);
        // crossfade OS (ver XxlChannel::osX): se entra con osX=0 solo al conmutar P_OS
        if (ch[0].osX < 1.0) {
          ch[0].osX += osRamp; if (ch[0].osX > 1.0) ch[0].osX = 1.0;
          double s = ch[0].osX; s = s * s * (3.0 - 2.0 * s);
          v0 = s * v0 + (1.0 - s) * ch[0].osHold;
        }
        if (ch[1].osX < 1.0) {
          ch[1].osX += osRamp; if (ch[1].osX > 1.0) ch[1].osX = 1.0;
          double s = ch[1].osX; s = s * s * (3.0 - 2.0 * s);
          v1 = s * v1 + (1.0 - s) * ch[1].osHold;
        }
        ch[0].osHold = v0;
        ch[1].osHold = v1;
      }
      // Presencia del DRIVE cruzada (XXL_DRIVE_XF): subir el pote desde 0 con la pista
      // sonando deja de ser un salto (+13.3 dB medidos sobre el slew en probe_toggles).
      double dw0 = ch[0].drivePresence(sr, dOn0), dw1 = ch[1].drivePresence(sr, dOn1);
      if (dw0 < 1.0) v0 = raw0 + (v0 - raw0) * (dw0 * dw0 * (3.0 - 2.0 * dw0));
      if (dw1 < 1.0) v1 = raw1 + (v1 - raw1) * (dw1 * dw1 * (3.0 - 2.0 * dw1));
      ch[0].driveWasOn = dOn0; ch[1].driveWasOn = dOn1;
      double a0 = v0, a1 = v1;
      // sitio "TO INPUT" (justo tras IN): se aplica tambien mientras el canal esta
      // cruzando en este sitio (fltSite), que es lo que hace la SALIDA cruzada
      if (fltToIn || ch[0].fltSite == 1) a0 = ch[0].fltRoute(a0, 1, sr);
      if (fltToIn || ch[1].fltSite == 1) a1 = ch[1].fltRoute(a1, 1, sr);

      double g0 = 0, g1 = 0;
      auto scOf = [&](double v, double a, XxlChannel &c) {
        if (eqSc || fltSc) {
          // Orden del camino de key con AMBOS asignados al SC: los filtros ANTES que la
          // EQ (S2 Revival / S5 XLogic: "Filters and/or EQ can be assigned to the
          // side-chain; if both, the Filters precede the EQ").  Antes iba al reves
          // (EQ->FLT, sesion 13, CALIBRACION 47).  Ojo: ambas etapas son LTI y conmutan
          // en nivel -- el orden no cambia el sonido; es fidelidad a la mesa.
          double t = v;
          if (fltSc) t = c.fltS(t);
          if (eqSc) t = c.eqS(t);
          return t;
        }
        return a;   // tap en la posicion de la dinamica
      };

      if (dynTo == 0) {                         // DYN pre-EQ
        if (eqSite == 0) { a0 = ch[0].eqMix(a0, eqAud, sr); a1 = ch[1].eqMix(a1, eqAud, sr); }
        if (act) {
          double s0 = scOf(v0, a0, ch[0]), s1 = scOf(v1, a1, ch[1]);
          dyn[0].update(s0, sr); dyn[1].update(s1, sr);
          g0 = dyn[0].gr(); g1 = dyn[1].gr();
          if (link) { double gm = g0 > g1 ? g0 : g1; g0 = gm; g1 = gm; }
          grHeld0 = g0; grHeld1 = g1;
          grMax = g0 > g1 ? g0 : g1;
          updMeter();
        }
        if (dw > 0.0) {
          a0 *= pow(10.0, dw * (mk - grHeld0) / 20.0);
          a1 *= pow(10.0, dw * (mk - grHeld1) / 20.0);
        }
        if (eqSite == 1) { a0 = ch[0].eqMix(a0, eqAud, sr); a1 = ch[1].eqMix(a1, eqAud, sr); }
      } else if (dynTo == 1) {                  // E post-EQ
        if (eqSite == 2) { a0 = ch[0].eqMix(a0, eqAud, sr); a1 = ch[1].eqMix(a1, eqAud, sr); }
        if (act) {
          double s0 = scOf(v0, a0, ch[0]), s1 = scOf(v1, a1, ch[1]);
          dyn[0].update(s0, sr); dyn[1].update(s1, sr);
          g0 = dyn[0].gr(); g1 = dyn[1].gr();
          if (link) { double gm = g0 > g1 ? g0 : g1; g0 = gm; g1 = gm; }
          grHeld0 = g0; grHeld1 = g1;
          grMax = g0 > g1 ? g0 : g1;
          updMeter();
        }
        if (dw > 0.0) {
          a0 *= pow(10.0, dw * (mk - grHeld0) / 20.0);
          a1 *= pow(10.0, dw * (mk - grHeld1) / 20.0);
        }
      } else {                                  // KEY: fuera del audio
        if (eqSite == 2) { a0 = ch[0].eqMix(a0, eqAud, sr); a1 = ch[1].eqMix(a1, eqAud, sr); }
        if (!fltToIn || ch[0].fltSite == 0) a0 = ch[0].fltRoute(a0, 0, sr);
        if (!fltToIn || ch[1].fltSite == 0) a1 = ch[1].fltRoute(a1, 0, sr);
        if (act) {
          double s0 = scOf(v0, a0, ch[0]), s1 = scOf(v1, a1, ch[1]);
          dyn[0].update(s0, sr); dyn[1].update(s1, sr);
          g0 = dyn[0].gr(); g1 = dyn[1].gr();
          grMax = (g0 > g1 ? g0 : g1);          // solo medidor (fuera del audio)
          updMeter();
        }
        if (dw > 0.0) {                        // si venia con ganancia, se va cruzando
          a0 *= pow(10.0, dw * (mk - grHeld0) / 20.0);
          a1 *= pow(10.0, dw * (mk - grHeld1) / 20.0);
        }
      }

      // filtros en posicion normal (en KEY ya se aplicaron dentro de la rama)
      if (dynTo != 2) {
        if (!fltToIn || ch[0].fltSite == 0) a0 = ch[0].fltRoute(a0, 0, sr);
        if (!fltToIn || ch[1].fltSite == 0) a1 = ch[1].fltRoute(a1, 0, sr);
      }
      // Polaridad con rampa, por muestra (XXL_POL_XFADE): el boton de fase deja de clickar
      double pol0 = ch[0].stepPolarity(sr), pol1 = ch[1].stepPolarity(sr);
      o0[i] = a0 * og0 * pol0;
      o1[i] = a1 * og1 * pol1;
      double pa = fabs(o0[i]), pb = fabs(o1[i]);
      if (pa > peak) peak = pa;
      if (pb > peak) peak = pb;
    }
    grDb = grMax;
    // Medidor de salida: peak del bloque con decaimiento exponencial. 0.9995 por
    // muestra ~= -200 dB/s (300 ms desde 0 dBFS al suelo de la tira), que es lo que
    // se ve "caer" en los medidores de consola.
    outPk = fmax(peak, outPk * pow(0.9995, (double)n));
    grCompDb = gcMax;
    grExpDb = geMax;
    // LED OVL: retención ~250 ms tras cualquier muestra que llegue a 0 dBFS
    if (peak >= 1.0) ovlHold = 0.25 * sr;
    else if (ovlHold > (double)n) ovlHold -= (double)n;
    else ovlHold = 0;
    ovl = ovlHold > 0;
    clipping = peak >= 1.0;
  }
  // peak de salida en dB para la tira del panel 3 (suelo -140 dB)
  double outPkDb() const {
    return outPk > 1e-7 ? 20.0 * log10(outPk) : -140.0;
  }
};
