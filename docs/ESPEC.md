# ESPEC.md — especificación cerrada del Apolo XXL 4k E

Decisiones de proyecto (sesión 1, 2026-11-28). Evidencia en `docs/CIRCUITO.md`.
Formato: **CLAP 1.2 solo**, C++17 + Cairo + X11 (como `../ssl-bus-comp` y `../1073`).
Nombre visible **"Apolo XXL 4k E"** · id `com.apolo.xxl4ke` · fichero `xxl4ke.clap`.

## 1. Controles (frontal)

Panel 1 (izquierda), panel 2 (centro), panel 3 (derecha). Cada perilla: barrido 240° por la
parte **superior**, hueco abajo (ley `knobAngleCont`; F4: barrido SSL tipo
PA.png — min a las 7h, 0 dB arriba, max a las 5h — sustituye a la ley Neve de
F0 para casar con la serigrafía de la mesa). Sin lecturas numéricas del valor
vivo; la escala serigrafiada (−15/0/+15, 1.5–16k…) es fija, como en la mesa.

### Panel 1 — ENTRADA + FILTROS + DINÁMICA

| Control | Rango / detents | Default | Color | Nota |
|---|---|---|---|---|
| TRIM | −20 … +20 dB, detent en 0 | 0 | gris | limpio, sin drive |
| DRIVE | 0 … 1 (0 = sin saturación) | 0 | **roja** | requiere DRIVE ON |
| DRIVE ON/OFF | 0/1 | off | botón | activa el camino no lineal |
| HPF | OUT … 20 → 500 Hz (continuo, OUT al tope antihorario) | OUT | gris | **18 dB/oct** (1.º+2.º orden) |
| LPF | OUT … 3 → 22 kHz (continuo, OUT al tope antihorario) | OUT | gris | **12 dB/oct** (2.º orden) |
| DYN IN | 0/1 | off | botón | habilita dinámica (comp y/o exp) |
| CMP IN | 0/1 | off | botón | compresor en circuito |
| EXP IN | 0/1 | off | botón | gate/expander en circuito |
| RATIO | 1 … ∞ (continuo; 1 = inactivo) | 2 | gris | a ∞ = limitador |
| THRESHOLD | +10 … −20 dB (clockwise = más compresión) | 0 | gris | **aporta el make-up** |
| RELEASE | 0.1 … 4 s (continuo, curva log) | 0.5 s | gris | |
| F.ATK (comp) | 0/1 (LED) | off | botón | off = program-dependent 3–30 ms; on = **3 ms/20 dB** |
| RANGE | 0 … 40 dB (0 = inactivo) | 0 | verde | gate/expander |
| EXP THRESHOLD | −30 … +10 dBu | −20 | verde | histéresis 5 dB |
| EXP RELEASE | 0.1 … 4 s | 0.2 s | verde | interactúa con RANGE |
| EXP / GATE (`SELECT`) | EXP = 2:1 · GATE = ∞:1 | GATE | botón/LED | un solo gate (sin G2) |
| F.ATK (exp) | 0/1 (LED) | off | botón | off = 1.5 ms/40 dB; on = **100 µs/40 dB** |
| LINK | 0/1 | on | botón | detección dominante L/R |
| `DYNAMICS TO` | DYN · E · KEY | DYN | 3 botones/LED | ver §5 |

### Panel 2 — EQUALISER '242 Black

| Control | Rango | Default | Color |
|---|---|---|---|
| HF GAIN / FREQ | ±18 dB (shelf ±15) · 1.5–20 kHz | 0 · 10 kHz | **roja** |
| HF BELL | shelf ↔ bell (Q **1.0**, Rev.4) | shelf | botón |
| HMF GAIN / FREQ / Q | ±18 dB · 600 Hz–10 kHz · Q 0.5–4.5 | 0 · 3 kHz · 1.4 | **verde** |
| LMF GAIN / FREQ / Q | ±18 dB · 160 Hz–2.2 kHz · Q 0.5–4.5 | 0 · 1 kHz · 1.4 | **azul** |
| LF GAIN / FREQ | ±18 dB (shelf ±15) · 40–450 Hz | 0 · 100 Hz | **negra** |
| LF BELL | shelf ↔ bell (Q **1.7**) | shelf | botón |

*(rangos y Q = memorando SSL 82E242 **Rev.4** del 15-Nov-1985, fuente primaria en
`docs/sch/ssl_82E242_eco.pdf`, transcrito en CIRCUITO §11.1; el techo en modo shelf es
±15 dB y en bell ±18 dB — CIRCUITO §11.1)*
| EQ IN / DYN SC / PRE DYN | 0/1 | EQ IN on | botones/LED |
| EQ OVL (LED) | indicador de recorte del amp de EQ | — | LED |

### Panel 3 — SALIDA / GLOBAL

Logo **"Apolo XXL 4k E"** (clic en la palabra **"Apolo"** = oversampling ×4, halo rojo),
medidor LED estéreo (escala tipo −24/−12/0/+12/+24 dBu) con **OVL**, **fader de salida** con
taper de consola (−∞ … +10 dB, 0 a ~1/3 desde arriba; nudos lineales del `layout.h` del Neve),
**Ø (polaridad)**, **POWER/IN** (bypass global), LEDs de estado (OS, ruteo).

## 2. Parámetros CLAP (`clap.params`)

| id | nombre | rango | default |
|---|---|---|---|
| 0 | Input Trim | −20..+20 dB | 0 |
| 1 | Drive | 0..1 | 0 |
| 2 | Drive On | 0/1 | 0 |
| 3 | HPF Freq | 0 (=OUT) … 1 (20→500 Hz) | 0 |
| 4 | LPF Freq | 0 (=OUT) … 1 (3→22 kHz) | 0 |
| 5 | Dyn In | 0/1 | 0 |
| 6 | Cmp In | 0/1 | 0 |
| 7 | Exp In | 0/1 | 0 |
| 8 | Ratio | 1..20 (≥16 ≈ ∞/limitador) | 2 |
| 9 | Cmp Threshold | +10..−20 dB | 0 |
| 10 | Cmp Release | 0.1..4 s | 0.5 |
| 11 | Cmp Fast Attack | 0/1 | 0 |
| 12 | Exp Range | 0..40 dB | 0 |
| 13 | Exp Threshold | −30..+10 dB | −20 |
| 14 | Exp Release | 0.1..4 s | 0.2 |
| 15 | Exp Gate/Exp | 0 = GATE, 1 = EXPAND | 0 |
| 16 | Exp Fast Attack | 0/1 | 0 |
| 17 | Dynamics To | 0 = DYN, 1 = E (post-EQ), 2 = KEY | 0 |
| 18 | Eq In | 0/1 | 1 |
| 19 | Eq Dyn SC | 0/1 | 0 |
| 20 | Eq Pre Dyn | 0/1 | 0 |
| 21 | Filters To Input | 0/1 | 0 |
| 22 | Filters Dyn SC | 0/1 | 0 |
| 23 | HF Gain | ±18 dB | 0 |
| 24 | HF Freq | 1500..20000 Hz | 10000 |
| 25 | HF Bell | 0/1 | 0 |
| 26 | HMF Gain | ±18 dB | 0 |
| 27 | HMF Freq | 600..10000 Hz | 3000 |
| 28 | HMF Q | 0.5..4.5 | 1.4 |
| 29 | LMF Gain | ±18 dB | 0 |
| 30 | LMF Freq | 160..2200 Hz | 1000 |
| 31 | LMF Q | 0.5..4.5 | 1.4 |
| 32 | LF Gain | ±18 dB | 0 |
| 33 | LF Freq | 40..450 Hz | 100 |
| 34 | LF Bell | 0/1 | 0 |
| 35 | Output Fader | −80 (=−∞) .. +10 dB | 0 |
| 36 | Polarity | 0/1 | 0 |
| 37 | Link | 0/1 | 1 |
| 38 | Power (IN) | 0/1 | 1 |
| 39 | Oversample ×4 | 0/1 (clic en "Apolo") | 0 |

`get_value_to_text()` devuelve dB / Hz / ms / s / OFF-ON según el parámetro.
El **make-up no es parámetro** (constante interna, ver §6).

## 3. Geometría y GUI

- Lógico **408×546** (3 paneles de 136×546), `UI_SCALE 1.5` → ventana **612×819 px**.
  Mismo alto que el Neve (408×819 con 2 paneles); ancho = 150 %.
- Zonas de hit: **una zona = un parámetro** (regla del Neve). En HF y LF: anillo =
  frecuencia, núcleo = gain; en HMF/LMF: anillo exterior = frecuencia, núcleo = gain,
  tercer anillo/arrastre = Q. Doble clic: el anillo de frecuencia vuelve a su default y el
  núcleo de gain a 0 dB (cada zona resetea solo lo suyo).
- Estética: grafito cepillado oscuro, tornillos en esquinas, botones rectangulares blancos
  con LED, tipografía serigrafiada tipo consola (FILTERS / DYNAMICS / COMPRESS / EXPAND /
  EQUALISER / OUTPUT), perillas con falda y puntero blanco, escala de puntos. **Sin números
  flotantes.**
- Render offscreen: `gui_default.png`, `gui_preview.png` (como en los proyectos previos).

## 4. Orden de bloques y ruteo (matriz)

Bloques: `IN(TRIM→DRIVE)`, `FLT`, `DYN`, `EQ`, `FADER/OUT`. Posiciones:
por defecto `IN → DYN → EQ → FLT → OUT` (coherente con S6/S7/S8/S2).

`DYNAMICS TO`:
- **DYN** (0): dinámica en su posición normal, **pre-EQ** → `IN → DYN → EQ → FLT → OUT`.
- **E** (1): dinámica **post-EQ** ("CH OUT") → `IN → EQ → DYN → FLT → OUT`.
- **KEY** (2): la dinámica queda **fuera del camino de audio**; el sidechain se alimenta de
  la señal procesada (EQ y/o filtros según sus botones `DYN SC`). Equivale al `MON`/key de la
  mesa y a "Dynamics to KEY".

`EQ`: `EQ IN` on + `PRE DYN` on ⇒ EQ antes de la dinámica; `EQ DYN SC` ⇒ el EQ sale del
camino de audio y alimenta el sidechain (excluye `PRE DYN`).
`FLT`: viaja con el EQ por defecto; `FILTERS TO INPUT` ⇒ filtros justo tras `IN`
(pre-dinámica), `FLT DYN SC` ⇒ filtros al sidechain (anula `TO INPUT`, como en la mesa).
Si ningún bloque está "in", la señal pasa recta (bypass de sección), con rampa ~2 ms.
`POWER` off = bypass global puro (sin drive, sin dinámica, sin EQ; fader y Ø sí actúan).

## 5. Estéreo y niveles

- **Doble cadena independiente** por canal (previo, filtros, EQ, gate, comp) con **LINK**:
  con LINK on, la GR de ambos canales la fija el **dominante** (`gr = max(grL, grR)`,
  "loudest wins", S2/S4); con LINK off cada canal actúa por su lado. El gate/expander también
  se linka (mismo mecanismo de voltages sumados).
- **Mono-in compatible**: si el host abre un solo canal de entrada, se procesa una cadena y la
  salida es mono (o se duplica si el host pide stereo-out — seguir al host como en el Neve).
- **Detección**: RMS del sidechain (E usa conversor RMS, S2/S3/S4/S5) con balística de
  integración ~10 ms para RMS; el ataque usa además el frente de onda (ver §7 attack).
- Detección y GR en **dB**, VCA con **ley dB-lineal** (los VCA dbx/THAT son dB-lineales).
- 0 dBFS ≡ 0 dBu interno; headroom interno en float, techo de salida con límite blando.

## 6. Make-up automático (decisión clave)

```
makeup_dB = MK_FULL_DB * (THR_HI - thr_set) / (THR_HI - THR_LO)
THR_HI = +10 dB   THR_LO = −20 dB   MK_FULL_DB = 5.0      // dsp.h mkFullDb()
```
- thr = +10 dB → **0 dB**; thr = 0 → **+1.67 dB**; thr = −20 dB → **+5 dB** (saturado por
  debajo de −20). Perilla a la derecha = más compresión **y** algo más de make-up
  (coherente con "rotate clockwise for more compression", S7/S8).
- **MK_FULL_DB: 15 → 5 dB** (decisión de escucha F5, 2026-11-28). Con 15 dB (k = 0.5) y
  RATIO 2 la salida quedaba *constante* al barrer THR: el usuario lo juzga excesivo (el
  plugin se auto-compensa y sube el nivel de forma artificial). Con 5 dB (k = 1/6) la
  salida cae (1 − 1/R − k)·30 = 10 dB en el barrido completo (medido 9.58): sigue
  "más a la derecha = más compresión", pero sin colchón de nivel.
- **A/B por oído sin recompilar**: `XXL_MK_FULL=<dB>` (0…40) en el entorno del host; si no
  está, 5.0.
- **Estático**: depende solo de la posición del umbral, **no del material** (unanime en S3–S15).
  Solo actúa si el **compresor** está en circuito (gate/expander solos no aportan make-up).
- El ratio **no** interviene en v1 (simplificación documentada; la alterna
  `(1 − 1/R)·(L_ref − thr)` con `L_ref = +4 dBu` queda anotada en CIRCUITO §5 por si
  quisiéramos la ley "4K E").
- El medidor de GR muestra la **GR real**, sin descontar el make-up (como en la mesa).
- Target de probe (`probe_mk`): mk exacto y lineal (0 / 1.67 / 5 dB en +10 / 0 / −20) y
  saturado bajo −20; con senoidal a nivel de referencia y RATIO 2, la salida al barrer THR
  debe ser **monótona no creciente** con caída total **(1 − 1/R − k)·30 dB**. El target
  antiguo "variación ≤ ±2 dB" queda **derogado**: era propiedad de k = 0.5 (MK_FULL 15).

## 7. Dinámica — leyes del modelo

- **Compresor**: `GR = (1 − 1/R) · softknee(level_det − thr_ctrl)` con rodilla "over-easy"
  (suave; curvatura mayor con ratios bajos). `thr_ctrl` = thr + offset de make-up según §6.
- **Attack**: modo normal program-dependent **3…30 ms** (S1/S6/S10): la constante de carga se
  acorta con la pendiente del frente de onda (implementación: medir `d|x|/dt` normalizado y
  mapear a tau entre 3 y 30 ms; documentar la ley en CALIBRACION). FAST = **3 ms por 20 dB**.
- **Release**: **logarítmico** (descarga exponencial de una constante de 0.1–4 s, S1 Rev.4).
- **Gate/Expander**: gate ∞:1 (techo = RANGE) con **histéresis 5 dB** que **aumenta** al bajar
  el umbral; expander **2:1** hacia abajo; attack de apertura 1.5 ms/40 dB (fast 100 µs/40 dB);
  release 0.1–4 s con interacción RANGE↔RELEASE (S2/S3/S5).
- **Orden interno**: gate/expander y compresor comparten el VCA (mismo elemento de ganancia);
  GR total = GR_comp + GR_exp (S6/S8/S11), aplicadas en serie sobre el mismo VCA.

## 8. Previo / DRIVE

- `TRIM` ±20 dB limpio (sin drive) y **DRIVE** (roja, 0…1) con on/off, en el camino de entrada.
- Shaper **asimétrico** con **impares dominantes** (a diferencia del 1073, donde H2 manda) y
  **dependencia frecuencial tipo transformador**: más armónicos en graves, menos en medios y
  agudos. Implementación propuesta (F2): bifurcar en vía LF (LPF ~250 Hz) con shaper de orden
  alto (impares 3.º/5.º fuertes) + vía mid/high con shaper más suave, y recombinar; la
  "crossing frequency" y la mezcla quedan como constantes ajustables en `dsp.h` y se
  documentan en `CALIBRACION.md` contra `probe_drive`.
- Referencias de magnitud: previo limpio THD+N −103.5 dBu (Revival); el previo VHD de SSL
  admite THD+N **0.05 %…5 %** (S5) → techo de distorsión del "drive" alrededor de unos % de
  THD al máximo; EQ −81.8 dBu y dinámica −76.9 dBu son los techos de las demás etapas
  (no saturarlas en v1, salvo el LED EQ OVL como indicador).
- Sin XFMR/MIC/LINE/PAD (alcance acordado).

## 9. Oversampling

×4 en las etapas no lineales (DRIVE y, si se activa, el límite de salida), reutilizando el
**FIR polifásico lineal de fase del Neve** (Blackman 256 taps, corte ~21.9 kHz, subida/bajada
con ganancia unity). Conmutación **sin clicks**: dip coseno ~2 ms + carga del FIR en silencio +
~2 ms arriba (Patrón probado en `../1073` con `probe_clicks.cpp`). Toggle: clic en la palabra
**"Apolo"** del logo; guardado en el estado y automatizable (parámetro 39).

## 10. Targets de calibración (fase 2)

| Probe | Target |
|---|---|
| `probe_eq` | Curvas por banda/Q/gain coherentes con S2/S5/S12 + memorando Rev.4 (§11.1); techos **shelf ±15 / bell ±18 dB**; Q bell HF 1.0 / LF 1.7; picos de bell en LF 80 Hz / LMF 1 k / HMF 3 k / HF 12 k con gain al máximo (S5) |
| `probe_filters` | HPF 18 dB/oct y LPF 12 dB/oct medidos; −3 dB en la frecuencia leída; OUT = plano ±0.1 dB |
| `probe_drive` | Drive 0 = plano ±0.1 dB; con drive máx: **H3/H5 > H2** y THD decreciente de 60 Hz → 5 kHz |
| `probe_mk` | make-up 0 dB @ +10 y +15 dB @ −20; salida ±2 dB constante al barrer umbral |
| `probe_dyn_curve` | GR vs umbral/ratio con rodilla suave; a ratio ∞ y umbral bajo, GR ≈ umbral−nivel |
| `probe_dyn_ar` | FAST 3 ms/20 dB; normal 3–30 ms según transitorio; release log 0.1–4 s; gate con histéresis 5 dB; EXP 2:1 vs GATE ∞:1 |
| `probe_route` | Todas las rutas de §4 sin clicks (máximo salto entre muestras ≤ pendiente estacionaria) |
| `probe_link` | LINK on: mismo GR en L y R con transitorio en un canal; LINK off: independiente |
| host | `clap_host_test`: params round-trip, state guard/load, mono-in, render PNG |
