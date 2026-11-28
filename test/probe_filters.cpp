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

  printf(fails ? "\nprobe_filters: HAY FALLOS\n" : "\nprobe_filters: TODO OK\n");
  return fails;
}
