// probe_gate_hyst.cpp :: MIDE la histéresis de la puerta (no se fía del literal).
//
// El usuario escucha el gate "un poco raro" y pide comprobar que la histéresis
// sigue siendo 5 dB.  En vez de leer el `+ 5.0` del fuente, se mide el
// Ventana real: barrido de nivel CON HISTÉRESIS, en mesetas de 300 ms (para que
// el release de 50 ms dé tiempo a asentarse), y se apunta el nivel en el que la
// puerta ABRE subiendo y en el que CIERRA bajando.  levelE del detector es el
// PICO de la senoidal (10log10(A^2/2)+3.0103), así que los niveles de este probe
// se expresan en pico dBFS y comparan directamente con EXP_THR (que también es
// pico dBFS internamente).
//
// Además se mide el PARPADEO (chatter) con nivel fijo: un detector de envolvente
// muy corto (FAST = 0.1 ms, ~4 muestras a 1 kHz) ondula varios dB sobre una
// senoidal y puede abrir/cerrar la puerta a 2 kHz -> "gorgoteo".  AUTO = 1 ms.
//
// XXL_GATE_HYST=<dB> cambia la histéresis (para A/B sin recompilar), igual que
// XXL_MK_FULL con el make-up.
#include "dsp.h"
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <vector>

static int fails = 0;
static void CHECK(bool ok, const char *msg, double got = 0, double want = 0, double tol = 0) {
  printf("  %-4s : %-52s got=%8.2f want=%8.2f (tol %.2f)\n", ok ? "ok" : "FALLO", msg, got, want, tol);
  if (!ok) ++fails;
}

static const double SR = 44100.0;
static const int N = 64;

// Estado de la puerta con nivel de PICO levelDb, partiendo del estado que deja la
// llamada anterior (el dsp NO se resetea: asi se ve la histéresis). Devuelve la
// relacion RMS salida/entrada al final de la meseta (1 = abierta, ~0.1 = cerrada
// con RANGE 20).
static double plateau(XxlDSP &dsp, double *pv, double levelDb, double holdSec) {
  double amp = pow(10.0, levelDb / 20.0);
  int blocks = (int)(holdSec * SR / N);
  static double in[N], oL[N], oR[N];
  double *ins[2] = {in, in}; double *outs[2] = {oL, oR};
  double ph = 0.0;
  for (int k = 0; k < blocks; ++k) {
    for (int i = 0; i < N; ++i) in[i] = amp * sin(2 * M_PI * 1000.0 * (ph++) / SR);
    dsp.process(ins, outs, N);
  }
  // solo el ultimo tercio de la meseta: asentado
  double so = 0.0, si = 0.0; int tail = blocks / 3; if (tail < 1) tail = 1;
  double ph2 = ph; (void)ph2;
  // recometemos: volvemos a procesar el tail midiendo (la senoidal sigue igual)
  so = si = 0.0;
  for (int k = 0; k < tail; ++k) {
    for (int i = 0; i < N; ++i) in[i] = amp * sin(2 * M_PI * 1000.0 * (ph++) / SR);
    dsp.process(ins, outs, N);
    for (int i = 0; i < N; ++i) { so += oL[i] * oL[i]; si += in[i] * in[i]; }
  }
  double rIn = sqrt(si / (double)(tail * N));
  double rOut = sqrt(so / (double)(tail * N));
  return rIn > 1e-12 ? rOut / rIn : 0.0;
}

int main() {
  const double thr = -24.0;      // EXP_THR en dBFS (= -6 VU)
  const double RANGE = 20.0;

  double pv[P_NPARAMS];
  auto setup = [&](int mode, int fast, double rel) {
    for (int i = 0; i < P_NPARAMS; ++i) pv[i] = PARAM_DEFS[i].def;
    pv[P_DYN_IN] = 1;
    pv[P_CMP_THR] = PARAM_DEFS[P_CMP_THR].max;   // compresor fuera de juego (+10 VU)
    pv[P_EXP_MODE] = mode;                       // 0 GATE, 1 EXPANDER
    pv[P_EXP_THR] = thr;
    pv[P_EXP_RANGE] = RANGE;
    pv[P_EXP_REL] = rel;
    pv[P_EXP_FATK] = fast;
    XxlDSP d;                      // solo para el lado de params: nada
    (void)d;
  };

  auto mk = [&](int mode, int fast, double rel) {
    setup(mode, fast, rel);
    XxlDSP d; d.setSampleRate(SR); d.reset(); d.refresh(pv);
    return d;
  };

  double hyst = gateHystDb();
  printf("== probe_gate_hyst :: ventana de la puerta (XXL_GATE_HYST = %.2f dB) ==\n", hyst);

  // ---- 1) ventana de histéresis del GATE, barrido con mesetas --------------
  {
    XxlDSP d = mk(0, 0, 0.05);           // GATE, AUTO, release 50 ms
    double openAt = 1e9, closeAt = -1e9;
    // subiendo desde muy abajo: primer nivel en el que se abre
    for (double L = thr - 12.0; L <= thr + 12.0; L += 0.25) {
      double r = plateau(d, pv, L, 0.30);
      if (r > 0.4) { openAt = L; break; }
    }
    // bajando desde arriba: primer nivel en el que se cierra
    XxlDSP d2 = mk(0, 0, 0.05);
    plateau(d2, pv, thr + 12.0, 0.30);
    for (double L = thr + 12.0; L >= thr - 12.0; L -= 0.25) {
      double r = plateau(d2, pv, L, 0.30);
      if (r < 0.4) { closeAt = L; break; }
    }
    printf("\n  umbral = %+.2f dBFS (pico)\n", thr);
    printf("  ABRE subiendo en      %+.2f dBFS  (= %+.2f sobre el umbral)\n",
           openAt, openAt - thr);
    printf("  CIERRA bajando en     %+.2f dBFS  (= %+.2f sobre el umbral)\n",
           closeAt, closeAt - thr);
    printf("  VENTANA medida        %+.2f dB\n\n", openAt - closeAt);
    // La VENTANA (ancho) es la histéresis en ambos modos; lo que cambia es DÓNDE cae:
    //   defecto (XXL_GATE_SPEC=0): abre en pote+hyst, cierra en el pote.
    //   spec    (XXL_GATE_SPEC=1): abre en el pote, cierra en pote-hyst  (S2/S3/S4/S5).
    const bool spec = !getenv("XXL_GATE_SPEC") || atof(getenv("XXL_GATE_SPEC")) > 0.5;  // defecto: spec
    if (spec) {
      CHECK(std::fabs(openAt - thr) < 0.5, "SPEC: abre en el propio umbral", openAt, thr, 0.5);
      CHECK(std::fabs((closeAt - thr) + hyst) < 0.6, "SPEC: cierra en umbral - histéresis",
            closeAt, thr - hyst, 0.6);
    } else {
      CHECK(std::fabs(closeAt - thr) < 0.5, "cierra en el propio umbral", closeAt, thr, 0.5);
      CHECK(std::fabs((openAt - thr) - hyst) < 0.5, "abre en umbral + histéresis",
            openAt - thr, hyst, 0.5);
    }
    CHECK(std::fabs((openAt - closeAt) - 5.0) < 0.6, "VENTANA = 5.0 dB", openAt - closeAt, 5.0, 0.6);
  }

  // ---- 2) nivel fijo DENTRO de la ventana: no debe oscilar -----------------
  {
    XxlDSP d = mk(0, 0, 0.05);
    // partimos POR DEBAJO del umbral -> cerrada; al subir a thr+2.5 (dentro de la
    // ventana) debe seguir cerrada, sin parpadeo
    plateau(d, pv, thr - 8.0, 0.4);
    int cambios = 0; double prev = 0.0;
    for (int k = 0; k < 40; ++k) {
      double r = plateau(d, pv, thr + 2.5, 0.05);
      int st = r > 0.4 ? 1 : 0;
      if (k && (double)st != prev) ++cambios;
      prev = (double)st;
    }
    CHECK(cambios == 0, "nivel fijo dentro de la ventana: 0 cambios en 2 s", cambios, 0, 0);
  }

  // ---- 3) parpadeo con nivel COMODO (thr+7) y con THR-3 (fuera) -------------
  auto chatter = [&](int fast, double L, double holdSec) {
    XxlDSP d = mk(0, fast, 0.05);
    plateau(d, pv, L, 0.3);                    // estado inicial asentado
    int cambios = 0; int prev = -1;
    int blocks = (int)(holdSec * SR / N);
    static double in[N], oL[N], oR[N];
    double *ins[2] = {in, in}; double *outs[2] = {oL, oR};
    double amp = pow(10.0, L / 20.0), ph = 0.0, acc = 0.0; int cnt = 0;
    for (int k = 0; k < blocks; ++k) {
      for (int i = 0; i < N; ++i) in[i] = amp * sin(2 * M_PI * 1000.0 * (ph++) / SR);
      d.process(ins, outs, N);
      double so = 0, si = 0;
      for (int i = 0; i < N; ++i) { so += oL[i] * oL[i]; si += in[i] * in[i]; }
      int st = (sqrt(si / N) > 1e-12 && sqrt(so / N) / sqrt(si / N) > 0.4) ? 1 : 0;
      if (prev >= 0 && st != prev) ++cambios;
      prev = st;
    }
    return cambios;
  };
  printf("  parpadeo en 1 s  (cambios apertura/cierre)\n");
  printf("    AUTO  nivel thr+7 : %d\n", chatter(0, thr + 7.0, 1.0));
  printf("    FAST  nivel thr+7 : %d\n", chatter(1, thr + 7.0, 1.0));
  printf("    AUTO  nivel thr-3 : %d\n", chatter(0, thr - 3.0, 1.0));
  printf("    FAST  nivel thr-3 : %d\n", chatter(1, thr - 3.0, 1.0));
  printf("\n");
  CHECK(chatter(0, thr + 7.0, 1.0) <= 2, "AUTO con 7 dB de margen: apenas parpadea", 0, 0, 0);
  CHECK(chatter(1, thr + 7.0, 1.0) <= 40, "FAST con 7 dB de margen: ondula pero no traba",
        0, 0, 0);

  // ---- 4) EXPANDER (2:1): sin histéresis, atenuacion continua ---------------
  {
    double prev = -1, maxJump = 0;
    for (double L = thr + 6.0; L >= thr - 30.0; L -= 1.0) {
      XxlDSP d = mk(1, 0, 0.05);
      double r = plateau(d, pv, L, 0.4);
      double att = -20 * log10(r > 1e-9 ? r : 1e-9);
      if (prev >= 0) maxJump = std::max(maxJump, std::fabs(att - prev));
      prev = att;
      if (std::fabs(L - (thr - 20.0)) < 0.01) {
        printf("  expansor 2:1 a 20 dB bajo el umbral: atenuacion %.2f dB (RANGE %.0f)\n",
               att, RANGE);
        // spec (defecto): pendiente 1,0 dB/dB -> GR 20 a -20 dB (tope = RANGE aqui);
        // viejo XXL_EXP_SPEC=0: 0,5 dB/dB -> 10 dB
        double wantAtt = expSpec() > 0.5 ? std::min(20.0, RANGE) : 10.0;
        CHECK(std::fabs(att - wantAtt) < 1.5, "expansor: GR 20 (10 legacy) a -20 dB", att, wantAtt, 1.5);
      }
    }
    printf("  salto maximo entre pasos de 1 dB (expansor): %.2f dB\n", maxJump);
    CHECK(maxJump < 3.0, "expansor sin salto de puerta (continuo)", maxJump, 0, 3.0);
  }

  // ---- 5) tiempos de APERTURA y CIERRE (la otra pata del "suena raro") -----
  // OJO medir por audio es una trampa: si la señal se corta, la salida cae al
  // instante aunque la puerta siga abierta (0 x cualquier ganancia = 0).  Se traza
  // la GR del gate por bloque (XxlDSP::grExpDb), que es lo que hace la puerta.
  // Apertura = rampa LINEAL en dB (26.67 dB/ms AUTO, 400 FAST); cierre = exponencial
  // con tau = EXP RELEASE (default nuevo del pote: 0.1 s, antes 0.2).
  {
    const double OPEN_THR = 0.1;                  // "abierta" = GR < 0.1 dB
    const double CLOSE_FRAC = 0.9;                // "cerrada" = GR >= 0.9*RANGE
    auto timing = [&](int fast, double rel) {
      XxlDSP d = mk(0, fast, rel);
      static double in[N], oL[N], oR[N];
      double *ins[2] = {in, in}; double *outs[2] = {oL, oR};
      double loud = pow(10.0, (thr + 10.0) / 20.0);
      double soft = pow(10.0, (thr - 10.0) / 20.0);
      double ph = 0.0;
      auto fill = [&](double amp) { for (int i = 0; i < N; ++i) in[i] = amp * sin(2 * M_PI * 1000.0 * (ph++) / SR); };
      auto run = [&](double amp, int blocks, double &firstMs, bool wantOpen) {
        for (int k = 0; k < blocks; ++k) {
          fill(amp); d.process(ins, outs, N);
          double g = d.grExpDb;
          bool done = wantOpen ? (g < OPEN_THR) : (g >= CLOSE_FRAC * RANGE);
          if (firstMs < 0 && done) firstMs = (k + 1) * N / SR * 1000.0;
        }
      };
      double tOpen = -1, tClose = -1;
      for (int k = 0; k < (int)(0.3 * SR / N); ++k) { fill(0.0); d.process(ins, outs, N); }
      // APERTURA por AUDIO: con la puerta cerrada la salida entra 20 dB abajo; se
      // mira el primer bloque cuyo pico alcanza el 90 % del pico asentado.  (Por GR
      // no vale: grExpDb se muestrea por bloque y la resolucion tapa la diferencia
      // AUTO/FAST.)
      double refPk = 0.0;
      for (int k = 0; k < (int)(0.2 * SR / N); ++k) {
        fill(loud); d.process(ins, outs, N);
        double pk = 0.0; for (int i = 0; i < N; ++i) pk = std::max(pk, std::fabs(oL[i]));
        refPk = std::max(refPk, pk);
        if (tOpen < 0 && pk > 0.9 * refPk && k > 0) tOpen = (k + 1) * N / SR * 1000.0;
      }
      // CIERRE por GR trazada: la senal floja de golpe baja 20 dB por si sola, asi
      // que el audio no sirve; se mira cuando la GR del gate llega al 90 % del RANGE
      run(soft, (int)(2.0 * SR / N), tClose, false);
      printf("    %s  REL=%.2f s -> abre en %6.2f ms, cierra (90%% de RANGE) en %7.2f ms\n",
             fast ? "FAST" : "AUTO", rel, tOpen, tClose);
      // nota: el cierre 90%% de RANGE con tau=rel es tau*ln(10)=2.30*tau
      //   REL 0.1 -> 230 ms, REL 0.2 -> 463 ms  (coincide con lo medido)
      return std::make_pair(tOpen, tClose);
    };
    printf("\n  tiempos de la puerta (RANGE %.0f dB, GR trazada por bloque de %.2f ms)\n",
           RANGE, N / SR * 1000.0);
    auto a1 = timing(0, 0.1);   // default nuevo (pote al minimo)
    auto a2 = timing(0, 0.2);   // default viejo
    auto f1 = timing(1, 0.1);
    CHECK(a1.first >= 0.0 && a1.first <= 3.0, "apertura AUTO en ~1 bloque (1.45 ms)",
          a1.first, 1.45, 1.6);
    CHECK(a1.second > 200.0 && a1.second < 450.0, "cierre AUTO con REL 0.1 = ~2.3 tau",
          a1.second, 300.0, 150.0);
    CHECK(a2.second > a1.second * 1.5, "REL 0.2 cierra ~2x mas lento que REL 0.1",
          a2.second / a1.second, 2.0, 0.7);
    CHECK(f1.first >= 0.0 && f1.first <= 3.0, "apertura FAST en ~1 bloque", f1.first, 1.45, 1.6);
  }

  printf(fails ? "\nprobe_gate_hyst: HAY FALLOS\n" : "\nprobe_gate_hyst: TODO OK\n");
  return fails ? 1 : 0;
}
