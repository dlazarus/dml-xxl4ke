# ESPEC.md — especificación cerrada del DML XXL 4k E

Decisiones de proyecto (sesión 1, 2026-11-28). Evidencia en `docs/CIRCUITO.md`.
Formato: **CLAP 1.2 solo**, C++17 + Cairo + X11 (como `../ssl-bus-comp` y `../1073`).
Nombre visible **"DML XXL 4k E"** · id **`com.dml.xxl4ke`** · fichero **`dmlxxl4ke.clap`** ·
símbolo de render **`dml_xxl4ke_render_png`** · átomo X11 `DML_REDRAW`.

**Procedencia del nombre (para el registro)**: el proyecto nació como **«Apolo XXL 4k E»**
(id `com.apolo.xxl4ke`, fichero `xxl4ke.clap`, símbolo `apolo_xxl4ke_render_png`); el 2-dic el
titular lo renombró a **DML** con limpieza total: se eliminaron el id, el fichero instalado y
los símbolos viejos (no hay alias de compatibilidad; cualquier proyecto antiguo con el id
`com.apolo.xxl4ke` habrá que re-insertarlo).  El **estado CLAP no cambió**: la magia del
`clap.state` sigue siendo `xxl4ke2` (neutral), así que los presets de texto de la era Apolo se
cargan tal cual en el DML.  El proyecto `test-xxl4ke.rpp` se migró a mano in situ.

## 1. Controles (frontal)

Panel 1 (izquierda), panel 2 (centro), panel 3 (derecha). Cada perilla: barrido 240° por la
parte **superior**, hueco abajo (ley `knobAngleCont`; F4: barrido SSL tipo
PA.png — min a las 7h, 0 dB arriba, max a las 5h — sustituye a la ley Neve de
F0 para casar con la serigrafía de la mesa). Sin lecturas numéricas del valor
vivo; la escala serigrafiada (−15/0/+15, 1.5–16k…) es fija, como en la mesa.

### Panel 1 — ENTRADA + FILTROS + DINÁMICA

| Control | Rango / detents | Default | Color | Nota |
|---|---|---|---|---|
| TRIM | −20 … +20 dB, detent en 0 | 0 | **crema** (paso 8, 2‑dic; antes gris) | limpio, sin drive; mismo color que OUTPUT |
| DRIVE | OFF … 1 (**OFF = tope izquierdo** del pote) | 0 (OFF) | **roja** | sin botón aparte: pote a 0 = limpio |
| HPF | OUT … 20 → 500 Hz (continuo, OUT al tope antihorario) | OUT | gris | **18 dB/oct** (1.º+2.º orden) |
| LPF | **invertido**: OUT (22 kHz) al tope antihorario → 3 kHz al horario | OUT | gris | **12 dB/oct** (2.º orden). OFF→22 kHz = salto mínimo, no OFF→3 kHz |
| **x3** (bajo HPF, sesión 10) | 0/1 conmuta con LED verde | off | tecla | **×3 la frecuencia del dial SOLO en el HPF** (dial = serigrafía fija; 500→1500). OUT sigue OFF. Display del host = frecuencia real. Anti-clic: crossfade fc 6 ms (ESPEC 2.0.4) |
| **/3** (bajo LPF, sesión 10) | 0/1 conmuta con LED verde | off | tecla | **÷3 la frecuencia del dial SOLO en el LPF** (3 k→1 k). OUT sigue OFF. Mismo anti-clic |
| DYN IN | 0/1 | off | botón | mete **compresor y puerta/expander a la vez** (como en la mesa; no hay botones sueltos) |
| RATIO | 1 … ∞ (continuo; 1 = inactivo) · serigrafía **1/2/3/5/8/20/∞** | **1** (mínimo) | gris | a ∞ = limitador (param 100:1 interno, §7) |
| THRESHOLD | +10 … −20 dB (clockwise = más compresión) · serigrafía **+10/+5/0/−5/−10/−15/−20** | **+10** (7 h, mínima compresión) | gris | **aporta el make-up** (§6, con el ratio) |
| RELEASE | 0.1 … 4 s (continuo) · serigrafía **.1/.15/.2/.4/1/2/4** | **0,1 s** (7 h) | gris | ley a trozos `TAP_MAP`: pisa las 7 cifras (§7; log solo entre mandos) |
| F.ATK (comp) | 0/1 (LED) | off | botón | off = program-dependent 3–30 ms; on = **3 ms/20 dB** |
| RANGE | 0 … 40 dB (0 = inactivo) · serigrafía **0/5/10/20/30/35/40** | **0** (7 h, inactivo) | verde | gate/expander; `TAP_MAP` (pasos 5/5/10/10/5/5) |
| EXP THRESHOLD | −30 … +10 dBu · serigrafía **−30/−25/−20/−12/−4/+5/+10** | **−30** (7 h) | verde | histéresis 5 dB; eje **normal** (sube con el puntero, al revés que el del compresor) |
| EXP RELEASE | 0.1 … 4 s · serigrafía **.1/.15/.2/.4/1/2/4** (idéntica a la del compresor) | **0,1 s** (7 h; decisión sesión 6) | verde | interactúa con RANGE; `TAP_MAP`, misma ley y tabla que el release del compresor |
| EXP / GATE (`SELECT`) | EXP = 2:1 · GATE = ∞:1 | GATE | botón/LED | un solo gate (sin G2) |
| F.ATK (exp) | 0/1 (LED) | off | botón | off = 1.5 ms/40 dB; on = **100 µs/40 dB** |
| LINK | 0/1 | on | botón | detección dominante L/R |
| `DYNAMICS TO` | DYN · E · KEY | DYN | 3 botones/LED | ver §5 |

### Panel 2 — EQUALISER '242 Black

| Control | Rango | Default | Color |
|---|---|---|---|
| HF GAIN / FREQ | ±15 dB shelf / ±18 bell · **1.5–16 kHz** · serigrafía **1.5/2/5/8/10/14/16** | 0 · **8 kHz** (cifra de las 12 h) | **roja** |
| HF BELL | shelf ↔ bell (Q **1.0**, Rev.4) | shelf | botón |
| HMF GAIN / FREQ / Q | ±18 dB · **600 Hz–7 kHz** · serigrafía **.6/.8/1.5/3/4.5/6/7** · Q **0.5–4** (serig. 3, §2.2) | 0 · **3 kHz** (cifra de las 12 h) · **1.5** | **verde** |
| LMF GAIN / FREQ / Q | ±18 dB · **200 Hz–2.5 kHz** · serigrafía **.2/.3/.8/1/1.5/2/2.5** · Q **0.5–4** (serig. 3, §2.2) | 0 · **1 kHz** (cifra de las 12 h) · **1.5** | **azul** |
| LF GAIN / FREQ | ±15 dB shelf / ±18 bell · **30–450 Hz** · serigrafía **30/50/100/200/300/400/450** | 0 · **200 Hz** (cifra de las 12 h) | **gris carbón oscuro** (paso 8, 2‑dic; antes gris claro — el '242 real lleva perilla **negra** en LF) |
| LF BELL | shelf ↔ bell (Q **1.7**) | shelf | botón |

**Disposición de cada banda = la de la consola**: GANANCIA a la izquierda,
FRECUENCIA a la derecha y **Q debajo de la ganancia** (columnas fijas por banda).
El dial de Q va **invertido** como en la mesa (fondo izquierdo = Q máximo) y su
techo REAL es **Q = 4** (S2 Revival 4000 E: HMF/LMF "Q 0.5 to 4"), aunque la
serigrafía solo llegue a 3 — **como en la mesa de verdad, que serigrafa 3 y
eléctricamente llega a 4**. La ley de puntero tiene **6 puntos** (F6.4, sesión 13,
CALIBRACIÓN §46): 0.5·5h, 1·1h30, 1.5·12 h (default), 2·10h30 **sin cambios**, y abajo
3·**9h** (sin número pintado) y 4·**7h** (donde se pinta el "3", fachada). El param
va **0.5..4.0**; el techo de campana (Rev.4) interpola 15 dB en Q 0.5 → **18 dB en
Q 4** (antes 18 caía en 3.0).

*(rangos y Q = memorando SSL 82E242 **Rev.4** del 15-Nov-1985, fuente primaria en
`docs/sch/ssl_82E242_eco.pdf`, transcrito en CIRCUITO §11.1; el techo en modo shelf es
±15 dB y en bell ±18 dB — CIRCUITO §11.1)*
| EQ IN / DYN SC / PRE DYN | 0/1 | EQ IN on | botones/LED |
| EQ OVL (LED) | indicador de recorte del amp de EQ | — | LED |

### Panel 3 — SALIDA / GLOBAL

Logo **"DML XXL 4k E"** ("DML" en blanco arriba, "XXL 4k E" debajo), TRIM y DRIVE en INPUT y, en
OUTPUT, el **doble medidor de LEDs** estilo consola: dos columnas de 6 LEDs con la
escala **20 · 14 · 10 · 6 · 3 dB** impresa entre ellas — **GATE** (verde, GR de
puerta/expander) y **COMP** (rojo→ámbar→amarillo, GR del compresor) — más **OVL**
rojo (peak detector + retención 250 ms), **fader de salida** −∞ … +10 dB,
**Ø (polaridad)** y **POWER/IN** (bypass global).  El logo **"DML" es solo identitario**:
blanco, sin halo ni carteles.  Hubo un botón OS en el logo (clic = rojo + cartel "OS x4",
parámetro 36) que llegó a mandar de verdad sobre el oversampling del DRIVE, pero el titular
lo derogó el 2‑dic: **el OS es fijo ×4 con el drive encendido** y en el frontal no se pinta
nada de OS.  El parámetro 36 queda **inerte** (no se lee; su slot conserva los ids 37/38 de
x3//3 y los estados guardados).  Ver §9.

## 2. Parámetros CLAP (`clap.params`)

| id | nombre | rango | default |
|---|---|---|---|
| 0 | Input Trim | −20..+20 dB | 0 |
| 1 | Drive (0 = OFF, posición inicial del pote) | 0..1 | 0 |
| 2 | HPF Freq | 0 (=OUT/20 Hz) … 1 (500 Hz) | 0 |
| 3 | LPF Freq — **ley invertida** | 0 (=OUT/22 kHz) … 1 (3 kHz) | 0 |
| 4 | Dyn In (mete compresor **y** puerta/expander) | 0/1 | 0 |
| 5 | Ratio | **1..100** — `TAP_MAP`: 1·7h, 2·9h, 3·10h30, 5·12h, 8·1h30, 20·3h, **∞**·5h (∞ = 100:1 interno; texto del host `LIMIT` desde 50) | **1** (dial al mínimo) |
| 6 | Cmp Threshold | **−38..−8 dBFS = −20..+10 dB VU** (0 dB VU = −18 dBFS; dial invertido) | **+10 VU** |
| 7 | Cmp Release | 0.1..4 s | **0.1** (dial al mínimo) |
| 8 | Cmp Fast Attack | 0 = AUTO, 1 = FAST | 0 |
| 9 | Exp Range | 0..40 dB | 0 |
| 10 | Exp Threshold | **−48..−8 dBFS = −30..+10 dB VU** | **−30 VU** (dial al mínimo) |
| 11 | Exp Release | 0.1..4 s | **0.1** (dial al mínimo) |
| 12 | Exp Gate/Exp | 0 = GATE, 1 = EXPAND | 0 |
| 13 | Exp Fast Attack | 0 = AUTO, 1 = FAST | 0 |
| 14 | Dynamics To | 0 = DYN, 1 = E (post-EQ), 2 = KEY | 0 |
| 15 | Eq In | 0/1 | 0 |
| 16 | Eq Dyn SC | 0/1 | 0 |
| 17 | Eq Pre Dyn | 0/1 | 0 |
| 18 | Filters To Input | 0/1 | 0 |
| 19 | Filters Dyn SC | 0/1 | 0 |
| 20 | HF Gain | ±15 dB (shelf) | 0 |
| 21 | HF Freq | **1500..16000 Hz** (frontal de consola) · `TAP_MAP` con las 7 cifras | **8000** (cifra serigrafiada a las 12 h; regla EQ al centro. Antes 4900 = centro log, que caía a las 10h27) |
| 22 | HF Bell | 0 = shelf, 1 = bell | 0 |
| 23 | HMF Gain | ±18 dB | 0 |
| 24 | HMF Freq | **600..7000 Hz** · `TAP_MAP` con las 7 cifras | **3000** (cifra serigrafiada a las 12 h; antes 2050 = centro log) |
| 25 | HMF Q | **0.5..4** (dial invertido: 4 al fondo izq.; TAP_QMAP de 6 puntos: 4·7h 3·9h 2·10h30 1.5·12h 1·1h30 .5·5h; el "3" pintado es fachada) | **1.5** (las 12 h) |
| 26 | LMF Gain | ±18 dB | 0 |
| 27 | LMF Freq | **200..2500 Hz** · `TAP_MAP` con las 7 cifras | **1000** (cifra serigrafiada a las 12 h; antes 707 = centro log) |
| 28 | LMF Q | **0.5..4** (dial invertido; TAP_QMAP de 6 puntos, igual que HMF Q) | **1.5** (las 12 h) |
| 29 | LF Gain | ±15 dB (shelf) | 0 |
| 30 | LF Freq | **30..450 Hz** · `TAP_MAP` con las 7 cifras | **200** (cifra serigrafiada a las 12 h; antes 116 = centro log) |
| 31 | LF Bell | 0 = shelf, 1 = bell | 0 |
| 32 | Output Fader | **−20..+20 dB** (igual que el TRIM; sin −inf) | 0 |
| 33 | Polarity | 0/1 | 0 |
| 34 | Link | 0/1 | 1 |
| 35 | Power (bypass) | 0/1 | 1 |
| 36 | Oversample ×4 (decorativo) | 0/1 | 0 |
| 37 | **HPF x3** (sesión 10, F6.2 paso 1) | 0/1; ×3 la frecuencia del HPF | 0 |
| 38 | **LPF /3** (sesión 10) | 0/1; ÷3 la frecuencia del LPF | 0 |

**Compatibilidad de `clap.state` (`xxl4ke2`, sesión 10)**: el estado guarda SIEMPRE los 39
valores; al cargar acepta también los **37 valores** de los proyectos anteriores a x3//÷3
(lo que falta = defectos: botones OFF).  Menos de 37 o valores NaN/inf = estado rechazado
(como antes).  Comprobado: `probe_demos` (estados viejos del .rpp) y `roundtrip.sh` 39/39
byte‑idéntico.

### 2.0 Histéresis de la puerta

Ventana de **5 dB** (constante `gateHystDb()` en `dsp.h`, A/B con `XXL_GATE_HYST`):
la puerta se cierra cuando el detector baja del umbral y **no abre hasta
umbral + 5 dB**.  Medida con `probe_gate_hyst` (cierra en −24.00, abre en −19.25 para
umbral −24.00 dBFS) y sin parpadeo con nivel fijo dentro de la ventana.  Solo afecta
al **GATE**; el expansor 2:1 va continuo, sin histéresis.  Tiempos: abre en ~1 bloque
de audio y cierra con exponencial `tau = EXP RELEASE` (233 ms al 90 % con REL 0.1 s).

**Ley del expansor 2:1 (corregida sesión 9, 29‑nov)**: S2 p.11 — «a **2:1 Downwards
Expander**»: bajo el umbral la SALIDA cae 2 dB por cada 1 dB de ENTRADA ⇒ la GR crece con
pendiente **1,0 dB/dB** (`GR = min(thr − nivel, RANGE)`).  Hasta 29‑nov usábamos `GR =
below·0,5` (interpretación inicial: un **1,5:1**, la mitad de autoridad — queja del titular:
«con el umbral al máximo apenas expande»).  Defecto nuevo = spec; **`XXL_EXP_SPEC=0`**
recupera el 0,5 viejo para A/B.  El umbral sigue en spec (−30…+10 dBu) y NO se rebaja:
la dificultad de ajuste venía de la pendiente, no de la escala.  Nota de balística (medido,
CALIBRACIÓN §25): con tono puro y detector FAST (0,1 ms) el ripple del detector es ±2,1 dB
y el seguidor asimétrico sesga la GR hacia el valle (−2 dB); en balística normal (1 ms) el
sesgo es −0,3 dB y con material ancho es despreciable — física del detector rápido, no error
de umbral.

### 2.0.1 Leyes de la EQ '242 (sesión 5, MEDIDAS contra curvas trazadas)

Evidencia y tablas en `docs/CALIBRACION.md` §10 y `test/ref/README.md`.  Reglas del modelo:

1. **Campanas: pole‑Q constante.** El `Q` que se mete al biquad es **`Q_silk / A`**, con
   `A = 10^(|gain|/40)`.  Así el *pole Q* (la amortiguación real del filtro) vale lo que
   marca el dial y **no se estrecha al subir la ganancia**, que es lo que hacen las curvas
   medidas.  La ley vieja (`Q_rbj = Q_silk`) daba campanas de 1.24 oct de ancho −3 dB con
   +16 dB a Q 0.5, cuando la referencia da 2.43 → la queja «EQ demasiado agresiva».
   A/B: `XXL_EQ_PLAW=0`.
2. **Techo de campana según Q** (memo Rev.4: *«±15 dB (lowest Q) / ±18 dB (highest Q)»*) —
   solo en **LMF/HMF** (Q variable); LF/HF bell con Q fija conservan ±18 dB.
   A/B: `XXL_EQ_QGAIN=0`.
3. **Estantes de 1er orden (1 polo + 1 cero) con la esquina −3 dB en la frecuencia del
   dial** y las dos esquinas separadas en la proporción exacta de la ganancia
   (`B = 10^(|g|/20)`: LF en `fc` y `B·fc`, HF en `fc/B` y `fc`).  **Boost y corte
   comparten las mismas esquinas** (no son el espejo RBJ).  Invariantes medidas:
   meseta = ganancia pedida ±0.08 dB en todo el dial, lado lejano 0.00 dB,
   `|H(dial)|² = (1+A²)/2`.  A/B: `XXL_EQ_SHELF_1P=0`, `XXL_EQ_SHELF_K=<x>`.
4. **Pendiente del estante**: con el modelo de 1er orden ya sale suave (rms 0.37–0.52 dB
   contra las curvas LF) y el leve overshoot cerca de la esquina que ESPEC §10 pedía
   modelar aparte **sale solo**.
   **F6.7 (sesión 13) — hombro de overshoot/undershoot**: además de eso, la traza LF (S12)
   muestra un hombro de signo contrario a la ganancia (−0.7…+0.9 dB) alrededor de 2.4–3·fc.
   Modelado como peaking en serie (Q 1, −0.05·gain en 2.4·fc; HF espejo en fc/2.4): rms
   0.37→0.25 / 0.52→0.39 dB.  A/B `XXL_EQ_SHELF_OS=<frac>` (0…0.2); **defecto 0.05 = CON
   hombro, aprobado en vivo por el titular (sesión 13)**; `=0` = estante 1er orden puro.  
   Detalle, criterio de fidelidad y checks: CALIBRACIÓN §48.
   **Corrección (sesión 9, 29‑nov): la atribución a T13 era errónea.**  T13 «HF FILTER» es
   el **LPF del canal** (2º orden, 12 dB/oct, 3k–16k; SSL llama "HF filter" al pasabajo) y
   **ya está modelado** — es nuestro LPF, con la posición correcta detrás del EQ y su
   conmutación TO INPUT/SC (evidencia completa en CIRCUITO §11.2 y CALIBRACIÓN §24.3).
   En las curvas de referencia (proxy bx242) los filtros van fuera, así que la meseta
   aplanada de su curva HF **no es T13**: es la ley del estante HF que usa bx.  Decisión
   vigente: **mantener el espejo exacto del estante LF de 1er orden** (fuente primaria:
   memorando Rev.4, estantes 6 dB/oct; el proxy es una emulación) y aceptar la desviación
   documentada contra la curva HF de bx (tolerancia REF shelf HF = 5 dB).
   El techo de ganancia sigue mandándolo el memorando Rev.4 (§2.0.1.5).
5. El **techo** de ganancia lo sigue mandando el **memorando Rev.4** (shelf ±15 / bell
   ±18), **no** la ley del pote de bx (que pasa el dial 1.2–4.8 dB por encima).

### 2.0.2 Puerta: default de EXP RELEASE **0.1 s (pote al mínimo)**

*(Sesión 5 lo subió a 0.2 s por la medición de chirridos; **sesión 6: el usuario lo
devuelve a 0.1 s** — el pote al mínimo es el punto de partida de una mezcla normal.)*
La medición queda como **guía** (`probe_gate_mat`): con 0.1 s la puerta hace 148
aperturas/cierres y 17 chirridos en 30 s de mezcla completa; con 0.2 s, 50/7; con 0.5 s,
18/0. Si en una mezcla concreta chirría, **se sube el pote** (0.2–0.5) o se ensancha la
ventana (`XXL_GATE_HYST=8`). **Sin HOLD**: la decisión «E pura» lo descarta y el canal E de
la mesa no lo trae (lo traen X‑Rack/500, S11).

### 2.0.3 Anti‑pop: crossfade de coeficientes de la EQ y rampa del DRIVE (sesión 6)

Queja medida: activar **BELL** con ganancia alta en graves hacía un **pop de +20…+29 dB**
que disparaba la **protección antipico de REAPER** (muteaba la pista). Causa: los
coeficientes de los biquads se recalculaban en caliente y soltaban la energía de `z1/z2`;
solo en la dirección estante→campana. Reglas del modelo:

1. **Cambio de EQ real** (ganancia, frecuencia, Q, BELL o sr distintos a los aplicados) →
   el juego de biquads anterior se conserva **con su estado** y el nuevo arranca a cero;
   se cruzan en **6 ms** con peso smoothstep. `XXL_EQ_XFADE=<ms>`, 0 = comportamiento viejo.
2. La rampa **no** se dispara con automatización continua (solo si la config cambia de
   verdad) y se fuerza terminada mientras la EQ esté fuera (`EQ IN` off).
3. **Pote de DRIVE con rampa de 6 ms** (`XXL_DRIVE_XF`): la etapa sigue en el camino hasta
   que el valor suavizado llega a 0 (por eso apagar el drive ya no golpea).
4. **`ST_load` no resetea el DSP**: solo refresca la configuración. Instancia nueva →
   config directa y bit‑idéntica a la ajustada a mano; instancia en caliente → cruzado sin
   golpe. (`refreshCoeffs()` + `dsp.reset()` se comía la rampa anti‑pop → click.)
5. HPF/LPF ya tenían su crossfade de 2 ms para OUT↔puesto; el cambio de cutoff en caliente
   se midió sin transitorio (0.0 dB), así que no se le añadió rampa adicional.

Medido con material real (`probe_gate_mat`): con el pote al mínimo (0.1 s) la puerta hace
**148 aperturas/cierres y 17 chirridos** en 30 s de mezcla; con 0.2 s, 50/7; con 0.5 s,
18/0.  La histéresis de 5 dB está bien medida, así que el «suena raro» iba por el
release.  **Default nuevo: 0.2 s** (el que ya decía esta ESPEC).  **Sin HOLD**: la
decisión «E pura» lo descarta y el canal E de la mesa no lo trae (lo traen X‑Rack/500, S11).

### 2.0.4 Anti‑click de botones: ninguna etapa entra o sale del audio de golpe (sesión 6)

Regla general tras medir `probe_toggles` (tabla completa en CALIBRACIÓN §17): **todo
hard‑switch de etapa hace click** — fase +40 dB, `TO INPUT` +44 dB, `POWER` +37.6 dB,
`EQ IN` +31 dB, `DYN IN` +14 dB.  Modelo:

1. **Polaridad** cruzada por muestra en `XXL_POL_XFADE` (6 ms) — el signo pasa por 0.
2. **EQ dentro/fuera del audio** cruzada en `XXL_EQ_XFADE`; la EQ sigue corriendo mientras
   la mezcla no llega a 0 (estado vivo) y se aplica en **un solo sitio por muestra**.
3. **Filtros con sitio** (`fltSite`: normal / TO INPUT) y presencia `fltW` en
   `XXL_FLT_XFADE`: cambiar de sitio = salir cruzando del viejo → limpiar memoria → entrar
   cruzando en el nuevo.  Nunca se filtra dos veces.
4. **Dinámica** con presencia en `XXL_DYN_XFADE`: GR + make‑up se van cruzando con la **GR
   retenida** (la ganancia no vive dentro de `if (act)`, o quitar `DYN IN` clicka).
5. **POWER**: bypass puro (fader + polaridad) ↔ procesado, cruzado en 6 ms (`pwrWet`).
6. **DRIVE**: al entrar se ceba `xPrev` y la presencia de la etapa cruza.
7. **`reset()` arma `snapRoute`**: el siguiente `refresh()` fija ruteos y presencias **sin
   rampa** (arranque/activate).  Con audio sonando, todo lo anterior cruza; una instancia
   nueva sigue siendo bit‑idéntica a la ajustada a mano.
8. **Salto de fc por x3 // ÷3 (sesión 10)**: conmutar el botón con el filtro puesto cambia
   la cutoff un factor 3 — NO se bucea a seco (eso ES un click: la señal sin filtro entra a
   full; medido 0.60 de pendiente).  Se hace **crossfade viejo→nuevo como la EQ**: los
   biquads viejos se copian CON su estado (`hp1X/hp2X/lpX`), el camino nuevo arranca a cero
   y se cruzan en `XXL_FLT_XFADE` (6 ms, smoothstep).  Se copian SIEMPRE los dos caminos
   (si solo salta uno, el otro mezcla viejo==nuevo → sin efecto; copiar solo el que salta
   corromperia el otro durante el cruce).  Barrido continuo del dial y OUT↔ON NO cruzan por
   aquí (saltos pequeños / su propio wet).  `XXL_FLT_XFADE=0` = salto duro (legado, A/B).

### 2.1 Alineación de niveles: 0 dB VU = −18 dBFS (sesión 4)

El usuario pidió que **0 dB VU caiga en −18 dBFS** (referencia SMPTE/EBU de la
mesa) y que con "pistas algo bajas" se pueda comprime­r y gating.  Antes el pote
de umbral se serigrafiaba en dBFS puros: el dial en 0 significaba "0 dBFS", y una
pista normal (RMS −18 dBFS) no llegaba nunca al umbral.

**Decisión**: el **valor interno del parámetro sigue siendo dBFS** (toda la ley de
dinámica queda intacta), pero el recorrido del pote se desplaza 18 dB y el texto
que ve el host y la serigrafía se dan en **VU**:

| dial | valor interno (dBFS) | VU |
|---|---|---|
| Cmp THRESHOLD — 7 h / 9 h / 10h30 / 12 h / 1h30 / 3 h / 5 h | −8 / −13 / −18 / −23 / −28 / −33 / −38 | **+10 / +5 / 0 / −5 / −10 / −15 / −20** |
| Exp THRESHOLD — 7 h / 9 h / 10h30 / 12 h / 1h30 / 3 h / 5 h | −48 / −43 / −38 / −30 / −22 / −13 / −8 | **−30 / −25 / −20 / −12 / −4 / +5 / +10** |

`paramToText()` imprime `%+.1f dB VU` sumando 18; la serigrafía del frontal usa
los números VU.  El make-up se deriva del **rango del parámetro** (`PARAM_DEFS`),
no de constantes, para que el desplazamiento no rompa la ley (sigue 0 dB arriba y
`MK_FULL_DB` = +5 dB abajo).

Medido en `probe_dyn_curve`: senoidal con pico −9 dBFS (RMS −12) con el dial en
**0 VU → GR = 6.8 dB**; con el dial arriba (+10 VU = −8 dBFS) **GR = 0.26 dB** (solo
roza la rodilla).  Puerta con dial 0 VU: señal a −12 dBFS pasa sin tocarla
(−15.01 dBFS RMS), señal a −32 dBFS se cierra a −54 dBFS con RANGE 20.

### 2.2 Defaults de fábrica (sesión 4)

Petición del usuario: **todas las perillas del panel izquierdo al mínimo (las
7 h)**, **todas las del EQ al centro (las 12 h)**, TRIM 0, DRIVE OFF, SALIDA 0.
En concreto cambian: Ratio 2→**1**, Cmp Release 0.5→**0.1**, Exp Release 0.2→**0.1**,
Cmp Threshold →**+10 VU** (neutro, no comprime), Exp Threshold →**−30 VU** (puerta
cerrada del todo pero RANGE 0 = sin efecto), y las frecuencias del EQ al **centro
logarítmico** de su rango (4900 / 2050 / 707 / 116 Hz) y las Q a **1.5**, que es la
serigrafía de las **12 h** en la ley TAP_QMAP (antes 1.75, que con la ley nueva
cayía a las 11h35; corregido 1-dic, CALIBRACIÓN §31).

**Regla de los defaults del EQ (decisión del titular, 2‑dic):** *«siempre por defecto todas
las perillas de la EQ a las 12 h»*.  Al pasar los diales a leyes a trozos por la serigrafía,
eso ya **no** equivale al centro logarítmico del rango: **el default es la cifra serigrafiada
que cae a las 12 h**.  HF Freq pasa de 4900 Hz (centro log, que con la ley nueva caía a las
10h27) a **8000 Hz**, la cifra de las 12 h, y su puntero queda a 0,0° exacto.  Mientras un dial
siga con ley log (HMF 2050 / LMF 707 / LF 116 Hz), su centro log sigue cayendo a las 12 h ✓;
**al numerarlos, su default pasa a ser la cifra que quede a las 12 h**.  `probe_dials` lo
vigila en su lista de defaults de fábrica (§2g y la tabla de defaults).

### 2.3 Recorrido de salida

`Output Fader` pasa de −80..+10 dB a **−20..+20 dB**, simétrico como el TRIM, con
0 en las 12 h.  Se quita el −inf del pote (el bypass lo hace `Power`).

**37 parámetros** (antes 40). Fuera `Cmp In`, `Exp In` y `Drive On`:
en la mesa **DYN_IN mete las dos secciones de golpe** (para oír solo la puerta se
sube `Cmp Threshold` a +10; para oír solo el comp se deja `Exp Range` en 0) y el
DRIVE se apaga llevando el pote a 0 — la posición OFF es el tope izquierdo.

Rangos de frecuencia EQ = **los que imprime el frontal de consola**, no las
esquinas del potenciómetro interno: LF 30–450, LMF 200–2500, HMF 600–7000,
HF 1500–16000 Hz. Techo REAL de **Q = 4.0** en el param (F6.4, sesión 13: S2 Revival
"Q 0.5 to 4"; el frontal serigrafa 3 y en la mesa real el fondo del pote vale 4 —
CALIBRACIÓN §46); por encima de 4 una bell se convierte en silbido.

**Orden de los filtros en el panel 1**: **HPF a la izquierda, LPF a la derecha**,
como en el frontal de consola (`PA.png`: `Hz ↑HPF` en la columna izquierda,
`22 kHz ↓LPF` en la derecha).  En la sesión 4 se pidió primero al revés y luego se
corrigió a este orden; es solo geometría (`PC_L/PC_R` en la tabla `KNOBS` de
`layout.h`), el ruteo y el orden de escucha (HPF antes que LPF en la cadena DSP)
no cambian.

Leyes de dial (display ≠ valor interno; `layout.h`, `TAP_*`): THRESHOLD y Q van
**invertidos** como en la mesa (+10 dB y Q máximo a la izquierda) y los dos con ley a trozos
que pisa su serigrafía (`TAP_MAPDEC` el THRESHOLD, `TAP_QMAP` el Q — ambas con la tabla
de valores **decreciente**, `decPos/decVal`); LPF igual con la
cutoff — **OUT (22 kHz) abajo-izquierda → 3 kHz abajo-derecha**, de modo que
OFF→máxima cutoff es un salto mínimo en vez del salto brutal OFF→3 kHz.
**Regla de ingeniería que queda fijada** (y vigilada por `probe_dials`): dos mandos **no
pueden compartir tabla de serigrafía si tienen leyes distintas** — las posiciones de una ley
son falsas para la otra (fue el bug del Q, y estuvo a punto de pasar con los dos releases).
Compartirla solo es legítimo cuando comparten también la ley: es el caso de RELEASE comp/exp.

El **Q no es lineal**: usa **`TAP_QMAP`**, ley lineal a trozos que pisa los 5
números del frontal (**3**·7h, **2**·10h30, **1.5**·12h, **1**·1h30, **.5**·5h);
`qPos`/`qVal` son inversas exactas y el **default de fábrica es 1.5 = las 12 h**
(CALIBRACIÓN §31).  HPF/LPF usan `TAP_MAP` (tabla valor↔n por mando, §2.0.4).

`get_value_to_text()` devuelve dB / Hz / ms / s / OFF-ON según el parámetro.
El **make-up no es parámetro** (constante interna, ver §6).

## 3. Geometría y GUI

- Lógico **408×546** (3 paneles de 136×546), `UI_SCALE 1.5` → ventana **612×819 px**.
  Columnas fijas por panel: `PC_L(p)=p·136+38` y `PC_R(p)=p·136+98`; radio de mando 12
  (13 el fader de salida). Todo el frontal está en `src/layout.h` (tabla `KNOBS[]`).

### 3.1 El triángulo de tres mandos (regla copiada de los frontales)

En los paneles originales (UAD SSL E / foto de consola PA) **todo grupo de tres
controles forma siempre el mismo triángulo**: dos mandos en la columna izquierda
con paso vertical fijo y el tercero en la columna derecha, **a media altura
entre los dos**. Aquí se aplica igual (pitch 60–64 px lógicos):

| grupo | izquierda | derecha |
|---|---|---|
| COMPRESS | RATIO (200) · RELEASE (274) | **THRESHOLD (237)** = media altura |
| HMF | GAIN (126) · Q (200) | **FREQ (163)** |
| LMF | GAIN (274) · Q (348) | **FREQ (311)** |
| HF | GAIN (52) · (Q no existe) | **BELL (46)** y **FREQ (92)** = entre HF y HMF |
| LF | (Q no existe) · GAIN (422) | **FREQ (385)** = entre el Q de LMF y la gain de LF (sube), **BELL (436)** |

En el **EQ la columna izquierda va con pitch UNIFORME de 74 px**: HF 52, HMF 126,
HMF Q 200, LMF 274, LMF Q 348, LF 422 (las seis equidistantes). Los dos **BELL**
viven en la **columna derecha** —el de agudos arriba del selector de HF y el de
graves debajo del de LF, con su LED— como en el frontal UAD; así la columna
izquierda queda limpia y el panel se aprovecha entero hasta la fila de ruteo.

**Color de las perillas del compresor**: `KC_WHITE`, iguales que las de FILTERS
(el frontal real lleva los mandos de dinámica en claro; el rojo queda para
DRIVE/HF, verde HMF, azul LMF, gris LF y los de salida).

**Paleta final de capuchones (paso 8, 2‑dic — retoque del titular, OK en vivo)**:
`KC_GRAY` oscurecido de (92,95,98) a **carbón ~RGBA(42,43,45)** — solo lo usan las dos
perillas de **LF**, y es coherente con el '242 Black real (perilla de LF **negra**);
`TRIM` pasa de gris a **crema `KC_WHITE`**, idéntico a OUTPUT (puntero negro).  Cero DSP;
render `gui_default.png` verificado.

**Toda la columna izquierda del panel 1 lleva el mismo pitch 74 que la EQ y cae
alineada con ella**: RATIO 200 (= Q de HMF), RELEASE 274 (= gain de LMF),
RANGE 348 (= Q de LMF), RELEASE 422 (= gain de LF). En **EXPAND**, RANGE (348) y
RELEASE (422) van apilados a la izquierda y el THRESHOLD (297) a la derecha,
subido sobre la fila de RANGE; la tecla **GATE/EXP** ocupa la fila de RANGE en la
columna derecha, como el `SELECT` del frontal real, y **debajo de esa tecla van
las dos tiras de LED de reducción** (§3.4).

Dos detalles copiados de la mesa/UAD:

- **FAST / F.ATK** no son teclas horizontales: son **plaquitas verticales
  "F.A/T/K"** pegadas al canto izquierdo, cada una junto a su perilla de RELEASE
  (el frontal real las imprime ahí). Se pulsan para conmutar y la plaquita se
  aclara cuando está ON (`steps == 4` en la tabla, `drawFastPlate`).
- **COMPRESS / EXPAND** van impresos como serigrafía de grupo **entre mandos**
  (bajo RATIO y bajo RANGE, a la izquierda), como en la mesa; el panel lleva una
  sola cabecera con filete, **DYNAMICS** (y=**157** desde la sesión 10 — era 150: se
  bajó para que quepan debajo de los filtros las teclas x3//÷3 y sus LEDs sin tocar la
  cabecera; el bloque de dinámica debajo no se mueve, RATIO sigue en 200). La fila del
  pie (regla a 460, sin rótulo) es **DYN TO · DYN IN · LINK**.
- **Teclas x3 y /3 (sesión 10, F6.2 paso 1)**: teclas pequeñas (`"x3"`, `"/3"`, ancho
  auto‑ajustado) centradas bajo el HPF y el LPF respectivamente (`PC_L/PC_R(0)`,
  cy=133.5), con su LED verde debajo como el resto de teclas.  Serigrafía de los
  filtros sin cambios: los números del dial NO reflejan el botón (el dial es pintura;
  el botón es circuito).  Aprobado por el titular en vivo (29‑nov).

### 3.2 Teclas

- **Tamaño auto-ajustado al texto** (`btnWidth()` mide con `cairo_text_extents`;
  altura fija `BTN_H = 15`, suelo de ancho 22). Antes eran 40×20 fijos y sobraba
  tecla por todos lados; el tamaño de letra no ha cambiado.
- Balancín de 2 = conmutar al clic; triestado `DYN TO` = rotar DYN → E → KEY.
- Fila de ruteo al final de cada panel, con regla y rótulo: **DYNAMICS**
  (DYN IN, LINK) en el panel 1 y **EQUALIZER** (EQ IN, DYN SC, PRE DYN) en el 2.


- **LED de la tecla (sesión 4)**. El puntito de estado estaba pintado gris
  `0.16,0.17,0.16` sobre un frontal de `0.10,0.10,0.11`: prácticamente invisible,
  no se veía ni dónde estaba el LED. Ojo: la queja del usuario iba por **los LEDs
  de las teclas**, no por los de los medidores (esos ya tenían su arreglo).
  Ahora hay un helper común `drawStatusLed()` (lo usan el balancín y las placas
  verticales F.A/T/K) que dibuja el LED como uno físico sin alimentar: **calota
  negra** (el agujero del frontal, r+1.3 en `0.030`), **cuerpo casi negro con un
  punto del color de ese LED** (`color*0.12 + 0.015`) y **bisel claro**
  (`rgba(1,1,1,0.42)` a r+0.9). Encendido: mismo cuerpo en el color pleno + halo
  radial de antes y bisel bajando a 0.18 para no robar brillo.
  Los LEDS multicolor (DYN TO: verde/ámbar/rojo, GATE/EXP, POLARITY) conservan su
  color también apagados, así que el punto sigue indicando qué tecla es.
### 3.3 Zonas de hit y ley de giro

- Una zona = un parámetro: gana la **zona más cercana** (no el primer match de la
  tabla); las teclas se comprueban **antes** que las perillas también con la rueda.
- Arrastre vertical en el espacio `n` del recorrido (0 = las 7 h, 1 = las 5 h) con
  `XGrabPointer`; si llega un `MotionNotify` sin `Button1Mask` el arrastre se
  corta (así no queda "enganchado" si el release se pierde fuera de la ventana).
- **Sensibilidad del ratón** (constantes en `gui.cpp`, reequilibradas a oído del
  usuario): `DRAG_STEP = 180` px **lógicos** por recorrido completo (= 270 px en
  pantalla; antes 34 lógicos = 51 px, un escupido) y `WHEEL_STEP = 0.02` → 2 % del
  recorrido por golpe de rueda (antes 1 %). Medido en REAPER sobre HF gain
  (recorrido 36 dB): un golpe de rueda = **0.72 dB**; un arrastre de 60 px de
  pantalla = **8 dB**. Un golpe de rueda equivale a ~4 px de arrastre, así que las
  dos vías van coordinadas. Doble clic = reset al default del mando.
- Las leyes invertidas (THRESHOLD `TAP_MAPDEC`, Q `TAP_QMAP`, LPF `TAP_INVLOG`) se
  manejan en `knobPos()/knobVal()`: arrastrar hacia arriba siempre = girar a la derecha,
  aunque el valor interno baje.
- Cabeceras de sección con **línea blanca**.
- Render offscreen: `gui_default.png`, `gui_preview.png` (como en los proyectos previos).

### 3.3.1 Números del dial (arreglado en la sesión 4)

Estado anterior, que el usuario señaló como fallo: **los números de las perillas
de abajo salían desplazados, unos se perdían y otros sobraban**.  La causa era
doble:

1. `drawKnob()` trataba los extremos (`n <= 0.09` y `n >= 0.91`) con una posición
   especial: los bajaba a `cy + r + 8`, la misma línea del nombre.  En las perillas
   apretadas contra el vecino esos dos números se salían del arco y se solapaban
   con el nombre o con el dial de al lado.
2. Las tablas `DialTick` tenían posiciones **a ojo** (0.25, 0.5, 0.75…) que no
   seguían la ley real del pote.  Con leyes logarítmicas (Hz, release, ratio) los
   números se apiñaban en un lado y dejaban huecos en el otro; además faltaban
   marcas y alguna sobraba.

Ahora: **todos los números van sobre el mismo anillo**, a `r + 12.5` (justo fuera
de los puntos de la falda), en el ángulo que resulta de aplicar la **ley exacta**
del mando a ese valor.  Las tablas se han recalculado con las mismas funciones del
DSP (`hpfHzFromKnob`, `lpfHzFromKnob`, log de cada banda, `TAP_INV` de umbral y Q),
así que un número cae donde el puntero señala ese valor.  El nombre queda debajo.
**F6.2 paso 9 (2‑dic, titular: "están demasiado abajo, subirlas a la perilla")**: de
`cy + r + 18` a **`cy + r + 11.5`** — los números de las 7h/5h van AL LADO de su punto
(a la altura de ±150°, `y ≈ cy+15` con r=12), así que el centro bajo la perilla está libre
y el nombre sube sin solapar (verificado en el render mando por mando).  El extra `ldy=−4`
que HPF/LPF traían desde el 30‑nov se **puso a 0**: con la subida global quedaban demasiado
altas; ahora TODOS los nombres comparten el mismo desnivel.  Serigrafías de sección:
**EXPAND subido de 392 a 385** = punto medio entre RANGE (348) y RELEASE (422), la misma
receta que COMPRESS (238 = medio de RATIO 200 y RELEASE 274).  **Paso 10 (2‑dic)**: fuera
la etiqueta «A P O L O   X X L   4 k   E» del pie del panel 1 (el nombre ya vive en el logo
del panel 3); `paint_ui` y `layout.h`, cero DSP.  OK en vivo del titular: «ahora sí, todo
está bien».

Series, puestas **mirando el frontal de UAD** (`/tmp/uad.png`):

| mando | números (7 h → 5 h) |
|---|---|
| TRIM / OUTPUT | −20, −10, 0, +10, +20 |
| LPF (invertido) | OUT, 12k, 8k, 6k, 4k, 3k |
| HPF | OUT, 70, 120, 200, 350, 500 |
| RATIO | 1, 2, 3, 5, 8, 20, **∞** (7 posiciones; ∞ a las 5 h, medido en `uad.webp`) |
| THRESHOLD comp (VU, invertido) | **+10, +5, 0, −5, −10, −15, −20** (7 posiciones, pasos de 5 dB; dictado 1‑dic. Ojo: el «0» cae a las **10h30**, no a las 12 h — a las 12 h es «−5») |
| RELEASE comp | **.1, .15, .2, .4, 1, 2, 4** s (7 posiciones; dictado 2‑dic. NO es progresión geométrica, por eso se dejó la ley log y se pasó a `TAP_MAP`) |
| RELEASE exp | **.1, .15, .2, .4, 1, 2, 4** s (dictado 2‑dic; en la mesa los dos releases son idénticos ⇒ **comparten ley y tabla** con el del compresor) |
| THRESHOLD exp (VU) | **−30, −25, −20, −12, −4, +5, +10** (7 posiciones, dictado 2‑dic. Pasos DESIGUALES 5/5/8/8/9/5 dB — la escala del expansor se comprime arriba; `TAP_MAP`. El «−12» a las 12 h) |
| RANGE | **0, 5, 10, 20, 30, 35, 40** dB (7 posiciones, dictado 2‑dic; pasos desiguales 5/5/10/10/5/5 — arriba va apretado. El «20» sí cae a las 12 h) |
| GANANCIAS EQ | −15, −6, 0, +6, +15 |
| LF Hz | **30, 50, 100, 200, 300, 400, 450** (7 posiciones, dictado 2‑dic; `TAP_MAP`; el «200» a las 12 h = default. Antes 6 cifras con ley log) |
| LMF kHz | **.2, .3, .8, 1, 1.5, 2, 2.5** (7 posiciones, dictado 2‑dic; `TAP_MAP`; el «1» a las 12 h = default) |
| HMF kHz | **.6, .8, 1.5, 3, 4.5, 6, 7** (7 posiciones, dictado 2‑dic; no es geométrica ⇒ `TAP_MAP`; el «3» a las 12 h = default) |
| HF kHz | **1.5, 2, 5, 8, 10, 14, 16** (7 posiciones, dictado 2‑dic; no es geométrica ⇒ `TAP_MAP`) |
| Q (invertido) | 3, 2, 1.5, 1, .5 |

En el HPF se quitó el "20": 20 Hz es el fondo del recorrido y **se solapaba con
OUT** (salía `O̶U̶T̶2̶0̶` ilegible).  La lección, apuntada en CALIBRACION: dos marcas
en la misma posición `n` se pintan una encima de otra, hay que deduplicar.

### 3.4 Medidores (dos tiras)

- **Tira doble GATE | dB | COMP** — vive en el **panel 1, debajo de la tecla
  GATE/EXP** (como las `EX G1 G2` del UAD bajo su SELECT). Solo ocupa la columna
  derecha (x 74..128) para no tapar la perilla de RELEASE de 422. Cinco LEDs por
  columna con la escala serigrafiada **20/14/10/6/3 dB** (la del 82E10); la
  columna verde es la reducción del **gate/expander** (`m[1]`) y la ámbar/roja la
  del **compresor** (`m[0]`).
- **Tira LEVEL | dBFS** — en el **panel 3**, en el hueco que dejó la anterior.
  Siete LEDs **+6 / 0 / −6 / −12 / −18 / −24 / −30 dBFS** con el peak de SALIDA
  (`m[3]`): seguidor de pico con decaimiento 0.9995/muestra (~190 dB/s, cae al
  suelo −140 dB en ~0,6 s) y LED **OVL** aparte (retención 250 ms).
- **Sin recuadro oscuro (F6.2 paso 2, 30-nov — OK del titular)**: en el frontal UAD de
  referencia las tiras y la columna de salida van serigrafiadas sobre el gris del panel,
  sin caja.  Fuera el `roundRect` de fondo negro (y su filete) que llevaban ambas
  funciones desde F4; LEDs y etiquetas tal cual sobre el fondo del panel.  La
  legibilidad de los apagados la sigue dando el bisel claro de la sesión 4.
- **LEDs apagados (sesión 4)**: el tinte anterior (`color*0.22 + 0.03`) sobre el
  fondo negro del medidor era prácticamente invisible, así que las filas vacías
  desaparecían y no se leía la escala.  Ahora el LED apagado es cuerpo casi negro
  (`color*0.10 + 0.012`) con un **filete claro** alrededor (`rgba(1,1,1,0.30)` a
  r+1), que dibuja la posición de los LEDs que no llegan.  Encendido, el filete baja
  a 0.16 para no perder el brillo.
### 3.5 FAST «F.A/T/K» → LED + «F» en el canto (F6.2 paso 3, 30-nov; OK FINAL pendiente)

- Fuera la plaqueta vertical «F.A/T/K» (en la UAD eso es solo serigrafía del canto).
  En el canto izquierdo de cada RELEASE queda **LED conmutador verde + etiqueta «F»**
  (`drawFastPlate`; sigue siendo el toggle `steps==4` de `P_CMP_FATK`/`P_EXP_FATK`).
- **Altura pedida en vivo**: el conjunto se baja hasta que la «F» queda **a la altura
  del «.1»** del RELEASE (LED a `cy+11.5`, «F» a `cy+21`; el tick n=0 cae en
  `cy+(r+12.5)·cos 30° ≈ cy+21`).  El hueco a la altura del eje (`cy`) queda **reservado
  para los números de las 9h/10h30 del paso 4**.  La caja de clic (`hitButton`,
  `steps==4`) se movió con el conjunto (centro `cy+11`).
- **Pendiente de OK final**: repasar el conjunto cuando el paso 4 ponga la numeración
  (decisión del titular: el paso 3 se cierra al último, verificado contra los números).
- `UiSink::meters(double m[4])`: `m[0]` comp, `m[1]` gate, `m[2]` OVL, `m[3]`
  peak de salida en dB. El lazo X11 redibuja cuando cambia alguna tira (>0,02 dB)
  o el nivel (>0,5 dB), como mucho cada 38 ms.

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
Con `EQ DYN SC` **y** `FLT DYN SC` a la vez, los filtros **preceden a la EQ** en el camino
de key (S2/S5: *"if both, the Filters precede the EQ"*; corregido en sesión 13, CALIBRACIÓN
§47 — al ser etapas lineales conmutan en nivel: el orden es fidelidad semántica, sin efecto
audible; `probe_route` verifica que ambas etapas están en el key y ninguna en el audio).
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

## 6. Make-up automático (ley con RATIO — 1‑dic, opción B)

```
mk = MK_FULL · ratioFac(ratio) · f_knee(ref − thr) / (ref − THR_LO)   // dsp.h makeupFromThr()
ratioFac = 1 − 1/R   (1,0 en la «∞» del dial)   f_knee = rodilla over-easy W=6 dB (la del compresor)
ref = nivel de referencia = 0 dB VU = −18 dBFS (A/B XXL_MK_REF_VU)   MK_FULL = 5,0 dB (XXL_MK_FULL)
```

Es, escalada a `MK_FULL`, **la definición del '4K E' (S9)**: *«the reference level used to
calculate the auto make-up gain … the level at which the input and output levels are the
**same on the compressor gain curve**»*. O sea **mk = la GR que habría en el nivel de
referencia**, y por eso depende del **RATIO** (la pendiente de esa curva) además del umbral:
S3/S4 *«The THRESHOLD **and RATIO** controls also provide automatic make-up gain … maintaining
a steady output level regardless of the amount of compression»* · S7 (Waves E-Channel)
*«make-up, **calculated from the Ratio and Threshold settings**»* · S14 (Duality) *«in
conjunction with the Ratio setting»*. Y con **RATIO 1:1** la sección está **inactiva**
(S4/S2/S6) ⇒ **mk = 0**: mover el umbral no afecta al sonido (que es lo que el titular oía
mal en el plugin).

- **mk con el pote al fondo (−20 VU)** con MK_FULL = 5: R=1 → **0 dB** · 1,5 → 1,67 ·
  **2 → 2,50** · 4 → 3,75 · 20 → 4,75 · **∞ → 5,00 dB**. En el propio nivel de referencia
  (0 VU) mk = 0,094 dB a R=2 (la rodilla lo hace entrar suave) y es **0 por encima de +3 VU** (la rodilla no empieza hasta `ref − thr > −3`).
- **K = MK_FULL/(ref − THR_LO) = 5/20 = 0,25 → compensación PARCIAL** (decisión del titular
  1‑dic). Con `XXL_MK_FULL=20` (K = 1) se recupera el *«steady output level»* literal de
  S3/S4/S7: medido, al barrer el umbral con la señal en la referencia la salida se mueve
  **0,017 dB**. La compensación total se rechazó por oído ya en F5 (MK_FULL 15 → 5): el
  plugin se auto-compensa y sube el nivel de forma artificial.
- **Medido** (`probe_mk`, señal en la referencia −18 dBFS, R=2): el barrido +10 → −20 VU baja
  la salida **7,52 dB** (predicho `ratioFac·(span − MK_FULL)` = 7,50), monótono no creciente.
  Con la ley vieja (`XXL_MK_LAW=0`) bajaba 10,00 dB y —lo importante— **con RATIO 1:1 subía
  +5,00 dB** (make-up puro sin nada comprimido); la ley nueva lo deja en **0,00 dB**.
- **MK_FULL_DB: 15 → 5 dB** (decisión de escucha F5, 2026-11-28), vigente como tope.
- **A/B por oído sin recompilar**: `XXL_MK_LAW=0` (ley vieja, solo umbral),
  `XXL_MK_FULL=<0…40>` (tope/K), `XXL_MK_REF_VU=<−20…+10>` (nivel de referencia).
- **Estático**: depende de la **posición del umbral y del ratio**, **no del material**
  (S3–S15). Solo actúa si el **compresor** está en circuito (gate/expander solos no aportan
  make-up). *(Corregido 1‑dic: aquí ponía «depende solo de la posición del umbral», y
  S3/S4/S7/S14 dicen lo contrario.)*
- **Extras no modelados** (S9): el '4K E' trae **Auto Make-up on/off** y **Auto Make-up
  Offset** (desplaza la referencia). Apuntados como posibles pasos.
- El medidor muestra la **GR real** de cada sección (sin descontar el make-up, como en la
  mesa), en dos columnas de LEDs: GATE a la izquierda y COMP a la derecha.
- **Target de `probe_mk`**: matriz mk(umbral × ratio) exacta; **mk = 0 con RATIO 1:1** a
  cualquier umbral; saturación bajo el fondo del pote; monotonía; señal a −60 dBFS (GR = 0)
  sube exactamente mk; barrido del umbral con RATIO 1:1 = **0,00 dB**; y al nivel de
  referencia, caída del barrido = `ratioFac(R)·(span − MK_FULL)` (7,50 dB con MK_FULL=5),
  monótona no creciente; con K=1 (MK_FULL=20) la caída es ~0,02 dB. El target antiguo
  «variación ≤ ±2 dB» sigue derogado (era propiedad de k = 0,5 con MK_FULL 15 y ratio 2).

## 7. Dinámica — leyes del modelo

- **Compresor**: `GR = (1 − 1/R) · softknee(level_det − thr_ctrl)` con rodilla "over-easy"
  (suave; curvatura mayor con ratios bajos). `thr_ctrl` = thr + offset de make-up según §6.
  - **RATIO y la «∞» del fondo del dial** (F6.2 paso 4 + 1‑dic, **opción B**):
    el frontal marca **1 2 3 5 8 20 ∞** (medido en `uad.webp`). Tres fuentes dicen que el
    fondo del pote es un **limitador verdadero** (CIRCUITO §5, citas textuales):
    S4 *"giving a **true limiter** at the fully clockwise position"* · S2 Revival idem ·
    manual de consola *"a **true peak limiter** in the fully clockwise position"*; specs
    S2/S4: *"Ratio (slope) — Variable from **1 to infinity (limit)**"*.
    Como un parámetro no puede valer ∞: el valor interno sube **1..20 → 1..100** y en el
    **último punto** (param = máximo = la «∞» serigrafiada a las 5 h) el factor pasa a
    **1,0 exacto**, o sea **GR = sobre‑paso exacto**. Por debajo rige la ley continua
    `1 − 1/R`, así que el salto sólo existe en ese punto: **0,14 dB** con 14 dB de
    sobre‑paso (medido en `probe_dyn_curve`: GR 14,19 dB a 0,999·max → 14,33 dB en el max).
    Texto del host: `LIMIT` desde 50:1; escribir `"inf"`/`"limit"` = fondo del dial.
    A/B: **`XXL_CMP_TRUE_INF=0`** = opción A (tope 100:1, GR = 0,99·x) y
    **`XXL_CMP_RATIO_TOP=20`** = techo viejo (20:1, sin tramo «∞»).
- **Attack**: **rampa LINEAL en dB**, que es como lo cifra SSL (en el gate dice literalmente
  *"a controlled **linear** attack time of 1.5 ms per 40 dB"*):
  - **FAST = 3 ms por 20 dB de GR** (S2/S3/S4/S5/S9) → 6,67 dB/ms fijos.
  - **Normal = program‑dependent 3…30 ms** (S1/S6/S10): *"a steep wavefront is met with a
    correspondingly fast attack"*. Implementación: **seguidor de pendiente** como el del
    circuito (T4 BC212, CIRCUITO §11.3) — envolvente RMS rápida (`XXL_ATK_DET` 1 ms) y
    pendiente sobre ventana de 1 ms, mapeada a la tasa entre 20 dB/30 ms (`XXL_ATK_SLO` = 2 dB/ms)
    y 20 dB/3 ms (`XXL_ATK_SHI` = 20 dB/ms). `XXL_ATK_LIN=0` recupera el polo exponencial viejo.
  - **Medido (`probe_atk`, CALIBRACIÓN §20)**: FAST **3,12 ms por 20 dB** ✔; AUTO barre
    **3,5 → 23 ms/20 dB** según la empinadura del frente ✔ (antes: 30 ms clavados siempre).
  - **Balística del detector (F5.11, CALIBRACIÓN §22)**: los 10 ms de RMS eran **supuesto
    nuestro**, no un dato del esquema (en el AD536 la media la fija solo CAV, *"time constant =
    25 ms per µF"*). Con 10 ms delante, el FAST quedaba a **t90 = 9,9 ms** y sonaba igual que el
    NORMAL (el síntoma que oyó el usuario). Botadores **`XXL_CMP_DET`** (global) y
    **`XXL_CMP_DET_FAST`** (solo con el botón FAST): a 1 ms el FAST llega a **t90 = 2,1 ms** con
    la misma GR final, limitado ya por la rampa de 20 dB/3 ms. En la mesa hay UN solo detector
    (el conmutador ATTACK solo cambia la red de carga de C5), así que esto es un ajuste de
    **balística**, no una topología nueva.
  - **ADOPTADO COMO DEFECTO (29‑nov, decisión del usuario): `cmpDetFastMs()` = 1 ms**, verificado
    **por el `.clap` de verdad** (`probe_fast`: dlopen + eventos de CLAP + medida de la SALIDA).
    Con el botón FAST: **t_clamp 2,67 ms** (limitado ya por la rampa de 20 dB/3 ms) frente a
    **16,00 ms del NORMAL**, y en `kicks.wav` se come **2,25 dB más de pico** (−5,15 dB frente a
    −2,90 dB). El nivel final apenas cambia (−15,53 → −15,79 dB): la ley es la misma.
    **`XXL_CMP_DET_FAST=0`** vuelve a la balística larga de 10 ms (comportamiento legado).

- **Ataque del gate/expander (MEDIDO, CALIBRACIÓN §21, `probe_gate_atk`)**: la spec cifra
  *"a controlled **linear** attack time of 1.5 ms per 40 dB"* y **100 µs per 40 dB** en FAST.
  Implementado y medido: **26,67 dB/ms → 40 dB en 1,458 ms** (normal) y **400 dB/ms → 0,083 ms**
  (FAST). La tasa es constante y el tiempo proporcional al RANGE (se cifra por 40 dB) ✔.
  El tiempo percibido (1,65 ms / 0,17 ms) añade el detector propio de 1 ms / 0,1 ms (§8).
- **Histéresis de la puerta — spec adoptada como DEFECTO (29‑nov, decisión del usuario)**: el pote
  marca la **apertura** y el **cierre** queda más abajo (*"lower 'close' threshold"*, S2/S3/S4/S5),
  con la histéresis creciendo al bajar el pote (ventana ≈5 dB, `gateHystDb`). Medido: abre en el
  pote, cierra en pote−5 dB, 0 oscilaciones con nivel fijo en la ventana.
  El modo viejo (aprobado a oído en sesión 5‑6: abre a pote+histéresis, cierra en el pote) queda
  como A/B con **`XXL_GATE_SPEC=0`**.

- **Release — MEDIDO y conforme (F5.12, CALIBRACIÓN §23, `probe_rel`)**: S2 lo dice literal, el
  pote *"sets the **time constant**"*: **τ = 1/e de la GR en dB**, valor del pote **0.1–4 s**
  (medido 0,1000/0,2500/0,5000/1,0000/2,0000/4,0000 s, error 0,0 %). La descarga es
  **exponencial en dB** (R² de `ln GR` vs t = 1,00000; lineal solo 0,848) ⇒ ley **logarítmica**,
  con **t90 = 2,303 τ**; τ **no** depende de la profundidad (20/10/5/2 dB) ni del RATIO (2…20).
  Puerta igual (0,1–4 s) y su **interacción con RANGE** sale sola: cerrar dentro de 0,5 dB tarda
  τ·ln(RANGE/0,5) = 1,50 / 1,84 / 2,19 s para RANGE 10 / 20 / 40 (RELEASE 0,5 s) ✔.
  No modelados (no son de consola): **`LIN REL`** del rack/Revival (lineal + umbral +6 dB) y el
  **AUTO de release** de puerta del esquema (R47/R108). El pote físico es **250K LOG** → los dos
  RELEASE del panel usan `TAP_LOG` ✔.
- **Gate/Expander**: gate ∞:1 (techo = RANGE) con **histéresis 5 dB** que **aumenta** al bajar
  el umbral; expander **2:1** hacia abajo; release 0.1–4 s con interacción RANGE↔RELEASE (S2/S3/S5).
  **Detector propio de la puerta** (RMS de 1 ms; FAST 0.1 ms), NO la envolvente de 10 ms del
  compresor: una puerta SSL abre con el frente de onda. Ataque de apertura = **rampa lineal en
  dB** (26.7 dB/ms; FAST 400 dB/ms), que es la carga del condensador del circuito (mesura 1.1:
  63 % en 250 µs con R=10 k). Con el detector de 10 ms antiguo la apertura real salía a ~14 ms
  — el "gate poco agresivo" que se oía. Ahora 2–10 ms normal y 20–130 µs FAST (CALIBRACION §8).
- **Orden interno**: gate/expander y compresor comparten el VCA (mismo elemento de ganancia);
  GR total = GR_comp + GR_exp (S6/S8/S11), aplicadas en serie sobre el mismo VCA.

## 8. Previo / DRIVE — clon del limitador zener del 82E149

**Desde el 29‑nov el DRIVE es un clon del limitador de la tarjeta 82E149** (aprobado por
escucha el mismo día: se queda `zener` + mapa `norm`, sin make‑up) (previo activo de
línea; `docs/CIRCUITO.md` §11.4: par de zener **D1–D4 6V8 en antiparalelo** tras **R15/R16
15 K**, recorte duro simétrico ~±6.8 V antes del buffer). El modelo anterior
(tanh + `c2` asimétrico + estante LF) sigue disponible para A/B con `XXL_DRIVE_MODEL=tanh`.

- `TRIM` ±20 dB limpio y **DRIVE** (roja, OFF…1, OFF = pote a 0) **delante** del clipper: en
  la mesa quien empuja el previo es el LINE TRIM (±20 dB, 22K LIN), aquí el pote hace de
  "cuanto se le da al previo".
- **Ley** (`DriveStage::zenerLaw`, simétrica y C¹ en el codo), con `u = x·g`,
  `g = 10^(ZG·drive/20)`, `ZG = XXL_DRIVE_ZG` (24 dB ≈ recorrido del LINE TRIM):

  ```
  |u| <= k   ->  v = |u|                          el par NO conduce: paso exacto, THD = 0
  |u| >  k   ->  v = k + w*ln(1 + (|u| - k)/w)    V(zener) crece con ln(I); el exceso
                                                   de tension cae en la R serie de 15 K
  ```
  `k = XXL_DRIVE_ZK` (0.70, fracción del umbral) y `w = XXL_DRIVE_ZW` (0.10, pendiente
  logarítmica post‑codo; 0.005 = casi limitador ideal).
- **Simetría**: el 2.º armónico **no existe** (medido −277 dB rel H1). Reparto 3º/5º/7º
  tipo *square‑up*, no "fuzz" par.
- **Umbral DURO**: por debajo de `20·log10(k/g)` no hay distorsión **absolutamente** (medido
  THD < −239 dB con −40 dBFS y el pote a tope; umbral −27.1 dBFS). El tanh distorsionaba a
  cualquier nivel; el zener no, igual que el circuito.
- **Mapa de nivel del pote** (`XXL_DRIVE_MAP`):
  - `norm` (defecto): `y = zenerLaw(x·g)/g` → ganancia de señal pequeña = 1; el pote solo
    baja el umbral. Techo medido −21 dBFS con el pote a tope.
  - `phys`: `y = zcal·zenerLaw(x·g)` → circuito crudo (ganancia **y** limitación, como meter
    LINE TRIM en la mesa); el techo del zener sostiene ~0 dBFS. `zcal` calibra el techo a
    0 dBFS con pote a tope y entrada a 0 dBFS.
  - `XXL_DRIVE_MK` (0 dB por defecto) = make‑up proporcional al pote, para A/B por oído.
- **Sin estante LF y sin asimetría**: en el 82E149 no existen (el "peso en graves" venía del
  transformador MIC de 82E01, fuera de alcance). `XXL_DRIVE_LF` / `XXL_DRIVE_C2` quedan para
  el modelo viejo y experimentos.
- **Oversampling interno**: ×4 (`XXL_DRIVE_OS`) + 2 biquad Butterworth de 20 kHz
  (`XXL_DRIVE_LP`). **Límite medido de alias**: 10 kHz a 0 dBFS con el pote a tope → el 3.º
  armónico (30 kHz) pliega a 18 kHz a **−25.8 dB rel H1** (≈ −46 dBFS absoluto). Sube a
  −34 dB con `XXL_DRIVE_LP=3` (a costa de ~1.5 dB de techo). **Subir el OS no mejora el
  alias**: lo limita la pendiente del filtro (transición 20→24 kHz), no la tasa.
- **Color en banda con el DRIVE puesto** (igual en los dos modelos: interpolación lineal +
  LP de 20 kHz): −0.3 dB a 5 kHz, −1.6 a 10 kHz, −4.8 a 15 kHz, −10 a 20 kHz.
- Referencias de magnitud: previo limpio THD+N −103.5 dBu (Revival); el previo VHD de SSL
  admite THD+N **0.05 %…5 %** (S5); EQ −81.8 dBu y dinámica −76.9 dBu son los techos de las
  demás etapas (no saturarlas en v1, salvo el LED EQ OVL como indicador).
- Sin XFMR/MIC/LINE/PAD (alcance acordado).

## 9. Oversampling (decisión final 2‑dic: **fijo**, sin botón)

El único bloque **no lineal** de la cadena es el DRIVE (clipper zener del 82E149); EQ, filtros
y dinámica son LTI y no generan alias, así que el OS vive **dentro de DriveStage** (el FIR
polifásico global que prometía esta sección en la fase 1 nunca hizo falta):

- **Siempre ×4** mientras el pote de DRIVE esté encendido: subida por interpolación lineal,
  clipper a 4·sr, y **2 biquad Butterworth 20 kHz** (`XXL_DRIVE_LP` 2–6) antes de bajar a tasa
  base.  Con el pote en OFF la etapa entera está fuera del camino (nada que sobremuestrear).
- Medido (`probe_drive` H, 10 kHz a −0.4 dBFS, drive 1.0, sr 48 k): el 3er armónico (30 kHz)
  pliega en 18 kHz a **−27 dB rel H1**.  Subir el OS no mejora el alias: lo limita la pendiente
  del filtro (transición 20→24 kHz, ESPEC §8).  `XXL_DRIVE_OS` (2–16) sigue para A/B interno;
  con `=1` la etapa iría directa y la imagen subiría a −11 dB (16 dB, audible) — es la evidencia
  de por qué el OS va siempre.
- **Historia del botón (derogado 2‑dic)**: llegó a implementarse un toggle real — clic en
  «APOLO» (rojo + cartel «OS x4»), parámetro 36 on = ×4+anti‑alias / off = etapa directa, y
  crossfade de 3 ms desde salida congelada para conmutar sin click (+0.2 dB sobre el slew en
  `probe_toggles`; el primer intento, soltar el duck de presencia, hacía +27 dB de click).  El
  titular decidió finalmente quitarlo: **sin botón, sin rojo, sin cartel**.  El parámetro 36
  se conserva **inerte** (no lo lee el DSP ni lo pinta la GUI) para no mover los ids 37/38
  (x3//3) ni romper estados guardados; el display del host dice «OS x4 always on (retired)».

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
