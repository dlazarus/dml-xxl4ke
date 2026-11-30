// probe_eq_pop — el POP al conmutar BELL (y al mover ganancia de la EQ).
//
// Queja del usuario (sesion 6): con ganancia positiva generosa en GRAVES, activar y
// desactivar repetidamente el boton BELL produce un POP que hace saltar la proteccion
// antipico de REAPER y mutea la pista.  En agudos se nota algo pero no llega a saltar.
//
// Causa: `setEq()` recalcula los coeficientes de los 4 biquads AL INSTANTE.  El estado
// (z1/z2) que los biquads tenian bajo los coeficientes viejos se suelta de golpe: con un
// estante LF de +15 dB (ganancia en DC +15 dB) la energia almacenada es grande y el
// transitorio es enorme.  HPF/LPF si tienen crossfade de 2 ms; la EQ no tenia ninguno.
//
// El probe mide, en la ventana del cambio, el PEAK de la salida y el MAX SALTO entre
// muestras consecutivas (un click = salto brusco), contra el "techo legitimo"
// peak(entrada) x 10^(ganancia/20).
//
// A/B: XXL_EQ_XFADE=<ms>  (0 = sin crossfade = comportamiento viejo de la sesion 5).
#include "dsp.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <algorithm>

static int fails = 0;
static void CHECK(bool ok, const char *msg, double got, double want, double tol) {
  printf("  %s : %-52s got=%8.2f want=%8.2f (tol %.2f)\n", ok ? "ok  " : "FALLO",
         msg, got, want, tol);
  if (!ok) fails = 1;
}

static const double SR = 48000.0;
static const int N = 64;
static std::vector<double> pink;
static size_t rpos = 0;

struct Res { double peak = 0, jump = 0; };

// Tramo de `blocks` bloques; en el bloque `flipAt` se conmuta el boton dado (flipBand>=0)
// o se cambia la ganancia a `flipGain` (flipBand==-2).  Mide peak y salto maximo.
static Res run(XxlDSP &dsp, const double vIn[P_NPARAMS], int blocks,
               int flipBand, double flipTo, double flipGain, int flipAt) {
  Res r;
  double v[P_NPARAMS];
  for (int i = 0; i < P_NPARAMS; ++i) v[i] = vIn[i];
  std::vector<double> L(N), R(N), o0(N), o1(N);
  double prev = 0;
  for (int b = 0; b < blocks; ++b) {
    if (b == flipAt) {
      if (flipBand >= 0) v[flipBand] = flipTo;
      else if (flipBand == -2) v[P_LF_GAIN] = flipGain;
      dsp.refresh(v);
    }
    for (int i = 0; i < N; ++i) {
      double s = pink[rpos % pink.size()]; rpos++;
      L[i] = s; R[i] = s;
    }
    double *ins[2] = { L.data(), R.data() };
    double *outs[2] = { o0.data(), o1.data() };
    dsp.process(ins, outs, N);
    for (int i = 0; i < N; ++i) {
      r.peak = std::max(r.peak, std::fabs(o0[i]));
      r.jump = std::max(r.jump, std::fabs(o0[i] - (i ? o0[i - 1] : prev)));
    }
    prev = o0[N - 1];
  }
  return r;
}

int main() {
  printf("== probe_eq_pop :: pop al conmutar BELL / mover ganancia (LF y HF) ==\n");
  printf("   XXL_EQ_XFADE = %s\n", getenv("XXL_EQ_XFADE") ? getenv("XXL_EQ_XFADE") : "(defecto)");

  { double s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0;   // ruido rosa determinista
    unsigned st = 12345;
    auto rnd = [&]() { st = st * 1103515245u + 12345u; return ((st >> 16) & 0x7fff) / 16384.0 - 1.0; };
    for (int i = 0; i < (int)(SR * 3); ++i) {
      double w = rnd();
      s1 = 0.99886 * s1 + w * 0.0555179; s2 = 0.99332 * s2 + w * 0.0750759;
      s3 = 0.96900 * s3 + w * 0.1538520; s4 = 0.86650 * s4 + w * 0.3104856;
      s5 = 0.55000 * s5 + w * 0.5329522; s6 = -0.7616 * s6 - w * 0.0168980;
      pink.push_back((s1 + s2 + s3 + s4 + s5 + s6 + w * 0.5362) * 0.11);
    }
  }
  double pk = 0; for (double s : pink) pk = std::max(pk, std::fabs(s));
  printf("   entrada: ruido rosa determinista, peak=%.3f (%.1f dBFS)\n", pk, 20 * std::log10(pk));

  double base[P_NPARAMS];
  for (int i = 0; i < P_NPARAMS; ++i) base[i] = PARAM_DEFS[i].def;
  base[P_EQ_IN] = 1; base[P_DRIVE] = 0; base[P_DYN_IN] = 0; base[P_LINK] = 1;

  struct Case { const char *name; double v[P_NPARAMS]; double ceilDb; int flipBand; double flipTo; };
  std::vector<Case> cases;
  { Case c{ "LF shelf +15 a 116 Hz, conmutar BELL", {}, 18.0, P_LF_BELL, 1 };
    for (int i = 0; i < P_NPARAMS; ++i) c.v[i] = base[i];
    c.v[P_LF_GAIN] = 15; c.v[P_LF_FREQ] = 116; c.v[P_LF_BELL] = 0; cases.push_back(c); }
  { Case c{ "LF shelf +18 a 116 Hz, conmutar BELL", {}, 18.0, P_LF_BELL, 1 };
    for (int i = 0; i < P_NPARAMS; ++i) c.v[i] = base[i];
    c.v[P_LF_GAIN] = 18; c.v[P_LF_FREQ] = 116; c.v[P_LF_BELL] = 0; cases.push_back(c); }
  { Case c{ "LF shelf +15 a 30 Hz,  conmutar BELL", {}, 18.0, P_LF_BELL, 1 };
    for (int i = 0; i < P_NPARAMS; ++i) c.v[i] = base[i];
    c.v[P_LF_GAIN] = 15; c.v[P_LF_FREQ] = 30; c.v[P_LF_BELL] = 0; cases.push_back(c); }
  { Case c{ "LF bell +15 -> shelf (BELL off)", {}, 18.0, P_LF_BELL, 0 };
    for (int i = 0; i < P_NPARAMS; ++i) c.v[i] = base[i];
    c.v[P_LF_GAIN] = 15; c.v[P_LF_FREQ] = 116; c.v[P_LF_BELL] = 1; cases.push_back(c); }
  { Case c{ "HF shelf +15 a 10 kHz, conmutar BELL", {}, 18.0, P_HF_BELL, 1 };
    for (int i = 0; i < P_NPARAMS; ++i) c.v[i] = base[i];
    c.v[P_HF_GAIN] = 15; c.v[P_HF_FREQ] = 10000; c.v[P_HF_BELL] = 0; cases.push_back(c); }
  { Case c{ "LMF bell +18 Q0.5 -> Q 4.0 (techo 18, tope real F6.4)", {}, 18.0, P_LMF_Q, 4.0 };
    for (int i = 0; i < P_NPARAMS; ++i) c.v[i] = base[i];
    c.v[P_LMF_GAIN] = 18; c.v[P_LMF_FREQ] = 2050; c.v[P_LMF_Q] = 0.5; cases.push_back(c); }

  // Mismos mecanismos de salto en las otras etapas que reconfiguran filtros/potes:
  { Case c{ "HPF puesto 200 Hz -> 500 Hz (salto de cutoff)", {}, 18.0, P_HPF, 1.0 };
    for (int i = 0; i < P_NPARAMS; ++i) c.v[i] = base[i];
    c.v[P_HPF] = 0.715; cases.push_back(c); }                       // 200 Hz
  { Case c{ "LPF puesto 10 kHz -> 5 kHz (salto de cutoff)", {}, 18.0, P_LPF, 0.742 };
    for (int i = 0; i < P_NPARAMS; ++i) c.v[i] = base[i];
    c.v[P_LPF] = 0.395; cases.push_back(c); }                       // 10 kHz
  { Case c{ "DRIVE 0 -> 0.75 (encender la saturacion)", {}, 18.0, P_DRIVE, 0.75 };
    for (int i = 0; i < P_NPARAMS; ++i) c.v[i] = base[i];
    c.v[P_DRIVE] = 0; cases.push_back(c); }
  { Case c{ "DRIVE 0.75 -> 0 (apagar la saturacion)", {}, 18.0, P_DRIVE, 0 };
    for (int i = 0; i < P_NPARAMS; ++i) c.v[i] = base[i];
    c.v[P_DRIVE] = 0.75; cases.push_back(c); }

  for (Case &c : cases) {
    // (a) regimen estacionario ANTES del cambio
    rpos = 0;
    XxlDSP a; a.setSampleRate(SR); a.reset(); a.refresh(c.v);
    Res st = run(a, c.v, 40, -1, 0, 0, -999);

    // (a2) regimen estacionario con la config FINAL: al cambiar el pote el nivel puede
    // subir LEGITIMAMENTE (apagar la saturacion libera los picos que estaban comprimidos).
    // La referencia del pop es el maximo de los dos regimenes.
    rpos = 0;
    double vNew[P_NPARAMS];
    for (int i = 0; i < P_NPARAMS; ++i) vNew[i] = c.v[i];
    vNew[c.flipBand] = c.flipTo;
    XxlDSP n; n.setSampleRate(SR); n.reset(); n.refresh(vNew);
    Res stn = run(n, vNew, 40, -1, 0, 0, -999);

    // (b) conmutacion a mitad del tramo
    rpos = 0;
    XxlDSP b; b.setSampleRate(SR); b.reset(); b.refresh(c.v);
    Res sw = run(b, c.v, 40, c.flipBand, c.flipTo, 0, 20);

    // Referencia = regimen ESTACIONARIO de esa misma configuracion: es lo que oye el
    // oido y lo que ve la proteccion antipico del host.  Un cambio de boton no debe
    // anadir mas de 6 dB por encima de lo que ya suena.
    double ref = std::max(st.peak, stn.peak);
    double overDb = 20 * std::log10(std::max(sw.peak, 1e-12) / std::max(ref, 1e-12));
    printf("\n  %s\n    estacionario peak=%7.3f   tras conmutar peak=%7.3f   salto max=%7.4f   "
           "regimen final peak=%7.3f   TRANSITORIO %+5.1f dB sobre el mejor regimen\n",
           c.name, st.peak, sw.peak, sw.jump, stn.peak, overDb);
    CHECK(overDb <= 6.0, "transitorio <= 6 dB sobre el regimen estacionario", overDb, 0, 6);
  }

  // Barrido de ganancia con el pote (automacion arrastrada): no debe clickar
  {
    rpos = 0;
    XxlDSP dsp; dsp.setSampleRate(SR); dsp.reset();
    double v[P_NPARAMS]; for (int i = 0; i < P_NPARAMS; ++i) v[i] = base[i];
    v[P_LF_GAIN] = 0; v[P_LF_FREQ] = 116; v[P_LF_BELL] = 0;
    dsp.refresh(v);
    Res r;
    double prev = 0;
    std::vector<double> L(N), R(N), o0(N), o1(N);
    for (int b = 0; b < 120; ++b) {
      double vv[P_NPARAMS]; for (int i = 0; i < P_NPARAMS; ++i) vv[i] = v[i];
      vv[P_LF_GAIN] = 15.0 * ((b % 20) / 19.0);
      dsp.refresh(vv);
      for (int i = 0; i < N; ++i) { double s = pink[rpos % pink.size()]; rpos++; L[i] = s; R[i] = s; }
      double *ins[2] = { L.data(), R.data() }; double *outs[2] = { o0.data(), o1.data() };
      dsp.process(ins, outs, N);
      for (int i = 0; i < N; ++i) {
        r.peak = std::max(r.peak, std::fabs(o0[i]));
        r.jump = std::max(r.jump, std::fabs(o0[i] - (i ? o0[i - 1] : prev)));
      }
      prev = o0[N - 1];
    }
    rpos = 0;
    XxlDSP st; st.setSampleRate(SR); st.reset();
    double vs[P_NPARAMS]; for (int i = 0; i < P_NPARAMS; ++i) vs[i] = base[i];
    vs[P_LF_GAIN] = 15; vs[P_LF_FREQ] = 116; vs[P_LF_BELL] = 0;
    st.refresh(vs);
    Res stp = run(st, vs, 60, -1, 0, 0, -999);
    double legit = pk * pow(10.0, 15.0 / 20.0);
    printf("\n  barrido de GANANCIA LF 0..+15 (20 pasos por ciclo, como arrastrar el pote)\n"
           "    peak=%7.3f  salto max=%7.4f  estacionario(+15)=%7.3f  techo legit=%6.3f  TRANSITORIO %+5.1f dB\n",
           r.peak, r.jump, stp.peak, legit, 20 * std::log10(r.peak / std::max(stp.peak, 1e-12)));
    CHECK(20 * std::log10(r.peak / std::max(stp.peak, 1e-12)) <= 6.0,
          "barrido de ganancia sin transitorio > 6 dB",
          20 * std::log10(r.peak / std::max(stp.peak, 1e-12)), 0, 6);
  }

  printf(fails ? "\nprobe_eq_pop: HAY FALLOS\n" : "\nprobe_eq_pop: TODO OK\n");
  return fails;
}
