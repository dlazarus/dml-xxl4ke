// probe_filters — HPF 18 dB/oct y LPF 12 dB/oct del XXL 4k E (ESPEC §10).
// Mide la respuesta en frecuencia de los biquads (caja blanca = respuesta
// exacta del filtro; el sine-RMS solo valida OUT=plano y el crossfade).
#include "dsp.h"
#include <cstdio>
#include <cmath>

static int fails = 0;
static void CHECK(bool ok, const char *msg, double got, double want, double tol) {
  printf("  %s : %-52s got=%8.2f want=%8.2f (tol %.2f)\n", ok ? "ok  " : "FALLO",
         msg, got, want, tol);
  if (!ok) fails = 1;
}

static double magCascade(const Biquad **bs, int n, double f, double sr) {
  double m = 0;
  for (int i = 0; i < n; ++i) { double d; bs[i]->response(f, sr, &d, nullptr); m += d; }
  return m;
}

int main() {
  const double sr = 44100.0;
  printf("== probe_filters :: HPF 18 dB/oct + LPF 12 dB/oct ==\n");

  // ---- HPF: 1er orden + 2º orden Q=1 en cascada (fc común) ------------------
  const double fc = 100.0;
  Biquad h1, h2;
  setHpf1(h1, fc, sr);
  setHpf2(h2, fc, sr, 1.0);
  const Biquad *hp[2] = { &h1, &h2 };
  double mfc = magCascade(hp, 2, fc, sr);
  CHECK(std::fabs(mfc + 3.0) < 0.3, "HPF -3 dB en fc (100 Hz)", mfc, -3.0, 0.3);
  double oct1 = magCascade(hp, 2, fc / 4, sr) - magCascade(hp, 2, fc / 8, sr);
  CHECK(std::fabs(oct1 - 18.0) < 1.5, "HPF pendiente 18 dB/oct (12.5->25 Hz)", oct1, 18.0, 1.5);
  double oct2 = magCascade(hp, 2, fc / 2, sr) - magCascade(hp, 2, fc / 4, sr);
  CHECK(std::fabs(oct2 - 18.0) < 1.5, "HPF pendiente 18 dB/oct (25->50 Hz)", oct2, 18.0, 1.5);
  double m10 = magCascade(hp, 2, fc / 10, sr);
  CHECK(std::fabs(m10 - (-60.0)) < 4.0, "HPF 3er orden: -60 dB/decada (fc/10)", m10, -60.0, 4.0);

  // ---- LPF: 2º Butterworth ----------------------------------------------------
  const double fl = 1000.0;
  Biquad l;
  setLpf2(l, fl, sr);
  double mlfc; l.response(fl, sr, &mlfc, nullptr);
  CHECK(std::fabs(mlfc + 3.0) < 0.3, "LPF -3 dB en fc (1 kHz)", mlfc, -3.0, 0.3);
  const Biquad *lp[1] = { &l };
  // octave 2x->4x fc: -12 dB/oct (no medir cerca de Nyquist: la guerra BLT
  // empina la curva; a 8x fc dariamos -13.6)
  double loct = magCascade(lp, 1, 2 * fl, sr) - magCascade(lp, 1, 4 * fl, sr);
  CHECK(std::fabs(loct - 12.0) < 1.5, "LPF pendiente -12 dB/oct (2k->4k)", loct, 12.0, 1.5);

  // ---- mapeos de perilla (ESPEC §2) ---------------------------------------------
  CHECK(std::fabs(hpfHzFromKnob(1.0) - 500.0) < 1.0, "knob HPF t=1 -> 500 Hz",
        hpfHzFromKnob(1.0), 500.0, 1.0);
  CHECK(hpfHzFromKnob(0.0) == 0.0, "knob HPF t=0 -> OUT", hpfHzFromKnob(0.0), 0.0, 0.0);
  // LPF con LEY INVERTIDA (sesión 3): junto a OUT la cutoff más alta (mínima
  // afectación) y al fondo del recorrido 3 kHz.
  CHECK(std::fabs(lpfHzFromKnob(1.0) - 3000.0) < 1.0, "knob LPF t=1 -> 3 kHz (fondo)",
        lpfHzFromKnob(1.0), 3000.0, 1.0);
  // justo despues de OFF la cutoff sigue estando por encima del oido: ningun
  // salto brutal OFF -> 3 kHz (que era el defecto de la ley ascendente)
  CHECK(lpfHzFromKnob(0.02) > 19000.0,
        "knob LPF recien salido de OUT -> >19 kHz (sin salto)", lpfHzFromKnob(0.02),
        21141.0, 2000.0);
  CHECK(lpfHzFromKnob(0.5) > 7000.0 && lpfHzFromKnob(0.5) < 9000.0,
        "knob LPF t=0.5 -> 8.1 kHz (geo-media)", lpfHzFromKnob(0.5), 8122.0, 900.0);

  // ---- OUT = plano y conmutación sin clics (con XxlDSP completo) --------------
  XxlDSP dsp;
  dsp.setSampleRate(sr);
  dsp.reset();
  double pv[P_NPARAMS];
  for (int i = 0; i < P_NPARAMS; ++i) pv[i] = PARAM_DEFS[i].def;
  pv[P_EQ_IN] = 0;                    // EQ fuera (no aporta nada, pero claro)
  // OUT (knobs 0)
  dsp.refresh(pv);
  const int N = 512;
  static double in[N], outL[N], outR[N], capL[6 * N];
  double phase = 0;   // senal CONTINUA entre bloques (si no, cada frontera es un clic)
  auto fillIn = [&]() {
    for (int i = 0; i < N; ++i) in[i] = 0.5 * sin(2 * M_PI * 60.0 * (phase++) / sr);
  };
  fillIn();
  double *ins[2], *outs[2];
  ins[0] = in; ins[1] = in; outs[0] = outL; outs[1] = outR;
  dsp.process(ins, outs, N);
  double maxErr = 0;
  for (int i = 64; i < N; ++i) maxErr = std::max(maxErr, std::fabs(outL[i] - in[i]));
  CHECK(maxErr < 0.002, "HPF/LPF en OUT = plano (+-0.1 dB)", 20 * log10(1 + maxErr / 0.5), 0.0, 0.1);

  // activar HPF t=0.5 (fc=100): transición con crossfade ~2 ms sin clics
  pv[P_HPF] = 0.5;
  dsp.refresh(pv);
  double maxJump = 0;
  double prev = outL[N - 1];
  for (int k = 0; k < 6; ++k) {
    fillIn();
    dsp.process(ins, outs, N);
    for (int i = 0; i < N; ++i) {
      maxJump = std::max(maxJump, std::fabs(outL[i] - prev));
      prev = outL[i];
      capL[k * N + i] = outL[i];
    }
  }
  CHECK(maxJump < 0.05, "conmutar HPF OUT->100 Hz sin clics (salto<0.05)", maxJump, 0.0, 0.05);
  // a regimen: 60 Hz con HPF 100 (3er Butterworth: 0.6^3/sqrt(1+0.6^6)=0.211 → −13.5)
  double s = 0;
  for (int i = 5 * N; i < 6 * N; ++i) s += capL[i] * capL[i];
  double rmsOut = sqrt(s / N), rmsIn = 0.5 / sqrt(2.0);
  double att = 20 * log10(rmsOut / rmsIn);
  CHECK(std::fabs(att + 13.5) < 1.5, "60 Hz con HPF 100: atenu -13.5 dB", att, -13.5, 1.5);

  // ---- x3 // /3 (F6.2 paso 1): x3 x3 la frecuencia del HPF; /3 /3 la del LPF ----
  // El dial es serigrafia fija; el boton es circuito.  Medida por el DSP completo
  // (tono senoidal a regimen + RMS sobre el ULTIMO bloque procesado -- ojo: tras
  // el bucle, outL contiene el bloque N-1, no hay region 5N..6N), con salto de
  // conmutacion vigilado (clic).  El ESPERADO sale de los propios biquads (resp.
  // digital BLT): a 10 kHz con sr=44.1k la formula analogica se desvia ~2.5 dB.
  auto hpfMagDb = [&](double fc) {        // cascada 1.º + 2.º Q=1 a 100 Hz
    Biquad a, b; setHpf1(a, fc, sr); setHpf2(b, fc, sr, 1.0);
    double m = 0, d; a.response(100.0, sr, &d, nullptr); m += d;
    b.response(100.0, sr, &d, nullptr); m += d; return m;
  };
  auto lpfMagDb = [&](double fc) {        // 2.º Butterworth a 10 kHz
    Biquad l; setLpf2(l, fc, sr);
    double d; l.response(10000.0, sr, &d, nullptr); return d;
  };
  // mapeos con boton
  CHECK(std::fabs(hpfHzFromKnob(0.5) * 3.0 - 300.0) < 1.0,
        "x3: dial HPF 0.5 (100 Hz) -> 300 Hz", hpfHzFromKnob(0.5) * 3.0, 300.0, 1.0);
  CHECK(std::fabs(lpfHzFromKnob(0.75) / 3.0 - 1644.9) < 2.0,
        "/3: dial LPF 0.75 (4935 Hz) -> 1645 Hz", lpfHzFromKnob(0.75) / 3.0, 1644.9, 2.0);

  double phase2 = 0;
  // deja sonar `blocks` bloques con tono de `freq` (fase continua) y mide RMS
  // del ultimo bloque en dB relativos a la entrada
  // El tono de 10 kHz tiene POR SÍ MISMO una pendiente por muestra de
  // 2*A*sin(pi*f/sr) ~= 0.12 -- un umbral ABSOLUTO de "salto" no vale para
  // detectar clics a esa frecuencia.  Lo que se mide es el EXCESO: la pendiente
  // máxima después de conmutar el botón no debe superar la pendiente que el
  // propio tono ya tenía antes de conmutar (más un margen corto).
  double slope0 = 0;   // pendiente máxima en régimen ANTES de conmutar
  auto runAt = [&](double freq, int blocks, bool trackSlope = false) {
    for (int k = 0; k < blocks; ++k) {
      for (int i = 0; i < N; ++i) in[i] = 0.5 * sin(2 * M_PI * freq * (phase2++) / sr);
      dsp.process(ins, outs, N);
      if (trackSlope && k >= blocks - 2)          // regimen: ultimos 2 bloques
        for (int i = 1; i < N; ++i)
          slope0 = std::max(slope0, std::fabs(outL[i] - outL[i - 1]));
    }
    double ss = 0;
    for (int i = 0; i < N; ++i) ss += outL[i] * outL[i];
    return 20 * log10(sqrt(ss / N) / (0.5 / sqrt(2.0)));
  };

  // HPF: dial 0.5 (fc=100), tono 100 Hz.  Sin x3: -3.0 dB; con x3 (fc=300): -28.6
  phase2 = 0;   // senal CONTINUA entre las dos mediciones (mismo phase2)
  pv[P_HPF] = 0.5; pv[P_HPF_X3] = 0;   // fc = 100 Hz
  dsp.refresh(pv);
  double aNoX3 = runAt(100.0, 6, true);
  CHECK(std::fabs(aNoX3 - hpfMagDb(100.0)) < 1.5, "100 Hz, HPF 100, x3 OFF",
        aNoX3, hpfMagDb(100.0), 1.5);
  pv[P_HPF_X3] = 1;
  dsp.refresh(pv);
  double jumpX3 = 0;
  prev = outL[N - 1];
  for (int k = 0; k < 6; ++k) {
    for (int i = 0; i < N; ++i) in[i] = 0.5 * sin(2 * M_PI * 100.0 * (phase2++) / sr);
    dsp.process(ins, outs, N);
    for (int i = 0; i < N; ++i) { jumpX3 = std::max(jumpX3, std::fabs(outL[i] - prev)); prev = outL[i]; }
  }
  double sX3 = 0;
  for (int i = 0; i < N; ++i) sX3 += outL[i] * outL[i];   // ultimo bloque procesado
  double aX3 = 20 * log10(sqrt(sX3 / N) / (0.5 / sqrt(2.0)));
  CHECK(std::fabs(aX3 - hpfMagDb(300.0)) < 1.5, "100 Hz, x3 ON -> fc 300 (-28.6 dB)",
        aX3, hpfMagDb(300.0), 1.5);
  CHECK(aX3 - aNoX3 < -20.0, "x3 APORTA >= 20 dB mas de corte a 100 Hz", aX3 - aNoX3, -25.6, 5.0);
  if (fltXfadeMs() > 0)
    CHECK(jumpX3 <= slope0 + 0.02, "x3 con HPF activo: pendiente <= regime + 0.02",
          jumpX3, slope0, 0.02);
  else
    printf("  INFO : LEGADO XXL_FLT_XFADE=0 (salto duro, click por diseño): x3 post=%.3f vs regime=%.3f\n",
           jumpX3, slope0);

  // LPF: dial 0.75 (fc=4935), tono 10 kHz.  Sin /3: -12.5; con /3 (fc=1645): -31.2
  pv[P_HPF_X3] = 0; pv[P_HPF] = 0; pv[P_LPF] = 0.75; pv[P_LPF_D3] = 0;
  dsp.refresh(pv);
  phase2 = 0;
  slope0 = 0;
  double aNoD3 = runAt(10000.0, 6, true);
  CHECK(std::fabs(aNoD3 - lpfMagDb(lpfHzFromKnob(0.75))) < 1.5,
        "10 kHz, LPF 4935, /3 OFF", aNoD3, lpfMagDb(lpfHzFromKnob(0.75)), 1.5);
  pv[P_LPF_D3] = 1;
  dsp.refresh(pv);
  double jumpD3 = 0; prev = outL[N - 1];
  for (int k = 0; k < 6; ++k) {
    for (int i = 0; i < N; ++i) in[i] = 0.5 * sin(2 * M_PI * 10000.0 * (phase2++) / sr);
    dsp.process(ins, outs, N);
    for (int i = 0; i < N; ++i) { jumpD3 = std::max(jumpD3, std::fabs(outL[i] - prev)); prev = outL[i]; }
  }
  double sD3 = 0;
  for (int i = 0; i < N; ++i) sD3 += outL[i] * outL[i];   // ultimo bloque procesado
  double aD3 = 20 * log10(sqrt(sD3 / N) / (0.5 / sqrt(2.0)));
  CHECK(std::fabs(aD3 - lpfMagDb(lpfHzFromKnob(0.75) / 3.0)) < 1.5,
        "10 kHz, /3 ON -> fc 1645", aD3, lpfMagDb(lpfHzFromKnob(0.75) / 3.0), 1.5);
  if (fltXfadeMs() > 0)
    CHECK(jumpD3 <= slope0 + 0.02, "/3 con LPF activo: pendiente <= regime + 0.02",
          jumpD3, slope0, 0.02);
  else
    printf("  INFO : LEGADO XXL_FLT_XFADE=0 (salto duro, click por diseño): /3 post=%.3f vs regime=%.3f\n",
           jumpD3, slope0);

  // OUT + boton = sigue OFF (plano): dial 0 con ambos botones ON
  pv[P_LPF_D3] = 1; pv[P_HPF] = 0; pv[P_LPF] = 0; pv[P_HPF_X3] = 1;
  dsp.refresh(pv);
  phase2 = 0;
  double aOut = runAt(1000.0, 4, false);
  CHECK(std::fabs(aOut) < 0.1, "OUT + x3 + /3 = plano (filtros OFF)", aOut, 0.0, 0.1);

  printf(fails ? "\nprobe_filters: HAY FALLOS\n" : "\nprobe_filters: TODO OK\n");
  return fails;
}
