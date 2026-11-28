# CIRCUITO.md — SSL 4000 E channel strip: evidencias para el modelado

Investigación de la **sesión 1 (2026-11-28)**. Cada afirmación lleva su fuente.
Faltan por leer los esquemáticos escaneados (fase F1, sesión 2): están marcados en §9.

## 0. Fuentes leídas íntegramente (todas en 2026-11-28)

| # | Fuente | URL | Qué aporta |
|---|---|---|---|
| S1 | SSL **Channel Strip Guide** (2025) | solidstatelogic.com/channel-strip-guide | Historia y topología: VCA Aphex Class A feed-forward, attack program-dependent, revisiones EQ ('02/'132/'242/'292), Jensen JT-115K-E, dbx 202 "gold can" del fader |
| S2 | SSL **Revival 4000 User Guide v1.1** (oct 2025) | solidstatelogic.com/assets/uploads/downloads/Revival%204000%20User%20Guide%20V1.1.pdf | Hardware actual con los circuitos originales: **tablas de specs completas** + diagramas de ruteo |
| S3 | SSL **500 Series E Dynamics** guide v2.1 (2021) | solidstatelogic.com/assets/uploads/downloads/500_Series_E_DYN_Module_User_guide_1.pdf | Spec panel: umbral +4…−26; gate 20:1; RMS; make-up |
| S4 | SSL **X-Rack E Series Dynamics (XR418)** guide (82S6XR0L0A) | support.download.solidstatelogic.com/Legacy/User%20Manuals/82S6XR0L0A%20-%20X-Rack%20E%20Series%20Dynamics.pdf | Spec +4…−30; **procedimiento de calibración** (anclas de ley RMS/VCA/gate) |
| S5 | SSL **XLogic E Signature Channel** manual (82S6XL090A, 2005) | solid-state-logic.co.jp/docs/XLogic_E_Signature_Channel.pdf | Previo Jensen + VHD; **calibración EQ con cifras (+15/+18 dB)**; link LK1 "Auto Attack"; ruteo |
| S6 | SSL **SL4000 G/E console Operator's Manual** cap. 1–2 | funkwerkes.com/web/wp-content/techdocs/MixedProAudio/SSL/SSL_console_manual_chapter_1-2.pdf | Ruteo de consola (CH IN/CH OUT/MON/FLT DYN SC/SPLIT), pull-switches, overload, insert, colores de perillas EQ |
| S7 | Waves **SSL E-Channel / G-Channel** manual | assets.wavescdn.com/pdf/plugins/ssl-e-channel.pdf | E-Channel = '242 Black; rangos; Q 0.1–3.5; HPF/LPF; make-up "calculado desde Ratio y Threshold" |
| S8 | **UAD SSL 4000 E Channel Strip** manual (2025) | help.uaudio.com/hc/en-us/articles/30847477384212 | Flujo de señal, PRE DYN/DYN SC, EXP/G1/G2, LINK, preamp/THD, fader VCA, pan law −4.5 dB |
| S9 | SSL **4K E plug-in User Guide** (2023+) | support.solidstatelogic.com/hc/en-gb/articles/14959276554525 | Modelado a nivel de componente; "Auto Make-up" + "Auto Make-up Offset"; aviso sobre PluginDoctor |
| S10 | SOS **SSL XLogic SuperAnalogue Channel** (Robjohns, feb 2004) | soundonsound.com/reviews/ssl-xlogic-superanalogue-channel | "el make-up lo aporta el propio Threshold"; attack 3–30 ms; Hold en X-Rack; EQ E vs G |
| S11 | SOS **SSL XLogic X-Rack** (oct 2007) | soundonsound.com/reviews/ssl-xlogic-x-rack | Dynamics módulo: peak/RMS, fast 3 ms, gate 2:1/∞:1, hold 0–4 s |
| S12 | midi-audio-expert **bx_console SSL 4000 E EQ curve analysis** | midi-audio-expert.com/bx-console-ssl-4000-e-eq-curve-analysis | Curvas cualitativas 242 vs 02 (imágenes), filtros idénticos entre ambos según esa página |
| S13 | **gyraf.dk** SSL mixbus clone | gyraf.dk/gy_pd/ssl/ssl.htm | Topología VCA/dummy/feedback y valores (bus comp; referencia de estilo de circuito) |
| S14 | SSL **Duality Operator's Manual** | thehistoryofrecording.com/Manuals/SSL/SSL_Duality_Operators_Manual.pdf | Comp 9000K: "Threshold **in conjunction with the Ratio** provides automatic make-up"; PK mode |
| S15 | SSL **SiX User Guide** | solidstatelogic.com/assets/uploads/downloads/six/SSL_SiX_User_Guide%20V1.0%20March_2019.pdf | Comp de canal con "automatic make-up gain to maintain signal level for the full range of threshold settings"; LMC = +20 dB fijos |
| S16 | ka-electronics **SSL drawings index** | ka-electronics.com/images/SSL/ssl_drawings_index.htm | `82E01` prev. trafo/línea, `82E02` EQ, `82E10` dinámicas, `82E242` + `82E242_eco` (EQ con boost/cut, freq y Q), `82E132` Pultec-EQ, `82E149` prev. activo, `82E26/82E27` bus, `611V` block diagram. **PDFs sin capa de texto → rasterizar + visión** |

## 1. Orden de señal y ruteo original

**Consola (S6)** — el módulo SL611G tiene dos caminos independientes (CHANNEL / MONITOR) y
**todo es conmutable**:

- Dynamics: `CH IN` (PRE EQ) · `CH OUT` (POST EQ) · `MON`. *"If both the CH IN (or CH OUT)
  and the MON button are selected, the Dynamics section is switched into the Channel and the
  side chain can be accessed from the Monitor signal path."*
- EQ + Filtros (4 botones): `CH` (filtros **POST** el EQ) · `FLT DYN SC` (filtros al
  sidechain; el EQ puede ir a otro camino) · `MON` · `SPLIT` (filtros justo tras el Channel
  Input). *"FLT DYN SC overrides the SPLIT function"* y *"the Equaliser is completely
  bypassed when none of the routing buttons are pressed"*.
- Insert: *"switchable PRE or (normally) post the EQ before the fader"*; el send siempre
  lleva señal (0 dB rel. +4 dBu); links de tarjeta `CHANNEL` vs `FOLLOW EQ`.
- Overload: vigila **3 puntos** (post-channel-fader, post-insert, front-end) y avisa cuando
  está a **4 dB de recortar**.

**Hardware actual con circuitos originales (S2 Revival 4000)** — por defecto:
`input → insert → dynamics → EQ → filters → output trim`; botones `DYN (POST EQ)`,
`FILTERS TO INPUT`, `INSERT OP`, `EXT (DYN S/C)`, `LINK`, y `DYN S/C` en EQ y filtros.
*"DYN S/C overrides the INPUT function"*; *"Filters and/or EQ can be assigned to the
side-chain; if both, the Filters precede the EQ"* (S5 idéntico).

**Waves (S7)**: *"Dynamics can be switched to pre-equalizer (default) or post-equalizer
(CH OUT)"*; *"Normally, low pass and high pass filters follow the same path as the entire EQ
section. However, when **Split** is selected, the LPF and HPF are placed before the dynamics
processors"*; *"EQ → **Dyn S-C**"*; *"selecting Bypass does not result in a flat signal, but
one which mimics the flat response of the SSL channel strip hardware"*.

**UAD (S8)**: flujo por defecto `preamp → dynamics → EQ → filters → output`; cada módulo
(EQ y Filters) tiene `PRE DYN` (adelantar el módulo) y `DYN SC` (sacar el módulo del camino
de audio y mandarlo al sidechain; `PRE DYN` indisponible con `DYN SC`).

**Equivalencia práctica (decisión de proyecto en ESPEC §5)**: el silk de bx_console
`DYNAMICS TO: DYN | E | KEY` y `EQUALISER TO: EQ | DYN SC | PRE DYN` = consola:
`DYN` = dinámica en su posición normal (pre-EQ), `E` = dinámica post-EQ ("CH OUT"),
`KEY` = sidechain desde la señal procesada (EQ/filtros); `EQ` = EQ normal,
`DYN SC` = EQ al sidechain, `PRE DYN` = EQ antes de la dinámica.

## 2. Previo de entrada

- **Mayoría de 4000 E: previos electrónicos equilibrados, sin transformador**, ganancia
  continuamente variable y **pad de 20 dB** (S1: *"Most 4000 E consoles were equipped with
  electronically-balanced preamps, which removed the transformer from the signal path
  entirely … included a 20dB pad"*).
- Las primeras E llevaban **Jensen JT-115K-E**: *"produced more even-order harmonics at
  moderate saturation levels, resulting in a noticeably less coloured sonic character
  compared to the B Series"* (S1). El 4000 B usaba JE-115K-E, más colorido (impares/graves).
- UAD (S8) modela *"the SSL E preamp and its full-of-character Jensen input transformer (can
  be defeated)"* y distingue **LINE** (sin trafo) de **MIC** (con trafo). Rangos UAD:
  Line Gain ±20.5 dB; Mic Gain −20.1…+70 dB; pad −20; Ø; OVERLOAD LED (1 s de retención).
- SSL 4K E (S9): mic pre **Jensen T-115K-E** con **gain-compensation** (añade armónicos sin
  cambiar el nivel) y **fader VCA dbx 202 "gold can"** que puede driving **hasta +12 dB** +
  trim limpio ±20. *(Referencia de lo que hoy se considera "fiel", no obligatoria aquí.)*
- **Cifras de ruido/THD (S2 Revival)** — previo micro→insert send: gain +20…+70 típico, pad
  20 dB, Zin 1.3 kΩ, max input >23.2 dBu (con pad), ruido <94.5 dBu unweighted,
  EIN <−130.6 dBu(A) @70 dB, **FR ±0.175 dB 20 Hz–20 kHz a cualquier ganancia**,
  **THD+N <−103.5 dBu (0.00067 %)** @−25 dBu in / 45 dB gain / +20 dBu out, CMRR >100.9 dB
  @50 Hz y >98.9 dB @1 kHz. Línea: trim −20…+20 con **detent central**, Zin 10 kΩ,
  max input >27.6 dBu, ruido <−94.9 dBu, FR ±0.035 dB, **THD+N <−109.6 dBu (0.00033 %)**
  @+20 dBu unity. Salida: trim ±20 con detent, **Zout 70 Ω**, headroom >+27.4 dBu.
- XLogic E Signature (S5): mic1 con trafo THD+N <0.025 % @−12 dBu/36 dB; mic2 VHD
  electrónicamente equilibrado con **THD+N ajustable entre 0.05 % y 5 %** (referencia útil
  para el rango del "drive"); línea THD+N <0.005 % @+24 dBu.

## 3. EQ — '242 "Black Knob" (nuestro objetivo)

- Historia (S1/S2/S5/S8): 1983, con **George Martin para AIR Studios**; **±18 dB en vez de
  ±15 dB**, **ley de control distinta** ("different control law") y **HPF más pendiente
  18 dB/oct**. Es el EQ "E Series" que sigue vivo en X-Rack/Duality/AWS/ORIGIN. El '02
  "Brown" (pre-1985) es ±15 dB y se describe como *"grit/agresivo"*; el '292 "Pink" (G) es
  **Q variable** (mejillas suaves, corte más suave) mientras el '242 es de **Q constante**
  ("the '242 EQ, with its constant Q design, was often preferred for more surgical tasks",
  S1). S6 (manual de consola): SSL indica el tipo de EQ **por el color del capuchón LF**:
  BROWN (pre-verano 1985), ORANGE (EQP/Pultec), **BLACK (última versión del EQ E estándar)**,
  BLACK/G (G Series, con ×3 y ÷3).
- **Rangos (S2 Revival, idénticos en S5 E Signature)**:

  | Banda | Frecuencia | Ganancia '242 | Q |
  |---|---|---|---|
  | HF | 1.5 kHz – 16 kHz | ±18 dB | **1.3** en BELL |
  | HMF | 600 Hz – 7 kHz | ±18 dB | **0.5 – 4** |
  | LMF | 200 Hz – 2.5 kHz | ±18 dB | **0.5 – 4** |
  | LF | 30 Hz – 450 Hz | ±18 dB | **1.3** en BELL |

  ('02: ±15 dB, Q medios 0.5–2.5, Q bell 0.8.) Waves (S7) da **±18 dB bell / ±16.5 dB
  shelf** y **Q 0.1–3.5** con *"gain ±18 dB @ Q=3.5, ±15 dB @ Q=0.1"* → conflicto en la
  escala de Q y en el techo de gain (ver §8).
- **Forma de las bandas**: los medios son paramétricos y en el '02 presentan
  *"classic logarithmically symmetric design that ensures that the ±3 dB up/down points
  retain the same musical interval from the centre frequency regardless of frequency and
  amplitude"* (S5/S8) → boost y cut son espejo log-simétricos (propiedad que RBJ "peaking"
  cumple bien). Los **estantes** del '02 son *"traditional 6 dB/octave designs with an option
  for a fixed Q parametric response (Bell)"* (S5); el manual de consola (S6) describe los
  estantes como **12 dB/oct**; y la guía Duality/ORIGIN (S1) dice que los estantes E tienen
  *"steeper shelving curves with undershoot/overshoot at the turnover frequency"* → los
  estantes del '242 llevan un realce/caída junto a la rodilla (a cuantificar con visión del
  82E242 y con las curvas de S12).
- **Puntos de anclaje de ganancia máxima** (S5, procedimiento de calibración): con gain al
  máximo y **BELL**, el pico debe dar **+15 dBu** ('02) y **+18 dBu** ('242) a
  **LF 80 Hz**, **LMF 1 kHz**, **HMF 3 kHz**, **HF 12 kHz** → nos da el techo de gain y
  dónde cae el pico de cada banda con las perillas al máximo.
- Curvas de referencia cualitativas (S12, bx_console 242 vs 02): shelf 100 Hz ±15 dB,
  bell LF 100 Hz +15, LMF 250 Hz −15 (Q media), HMF 1 kHz +6 y +15 (Q ancha), HMF 1 kHz −15
  (Q estrecha), HF 8 kHz bell +15, HF 10 kHz shelf +15. Sirven para comparar forma general.
- **Circuito**: EQ in — ruido −81.5 dBu típico, **THD+N −81.8 dBu** @0 dB, 0 dBu out, 1 kHz
  (S2). UAD (S8) añade **EQ OVERLOAD LED** (recorte del amp de EQ).

## 4. Filtros HPF/LPF

- Pendientes: **HPF 18 dB/oct con '242**, **12 dB/oct con '02** (S2, S5); UAD (S8) dice
  6 dB/oct en Brown (conflicto, §8). **LPF 12 dB/oct en ambos** (S2/S5/S7/S10/S12).
- Rangos (punto −3 dB): LPF **3–16 kHz** (S2, S5) / 3–22 kHz (S7) / 3–35 kHz (S10);
  HPF **20–500 Hz** (S2) / 20–350 Hz (S5) / 16–350 Hz (S7).
- Bypass: *"turned fully anticlockwise to the detented OUT position"* (S6/S2/S5) → el
  filtro queda fuera al tope antihorario y un LED indica "en circuito".
- Orden: 18 dB/oct = **3.er orden** (1.º+2.º, como implementamos el HPF del Neve);
  12 dB/oct = 2.º orden.
- **Los filtros viajan con el EQ** salvo `SPLIT`/`TO INPUT` (S6/S7/S2) o `DYN SC`.
- Circuito: filtros in — ruido −97.8 dBu, **THD+N −97.1 dBu** @0 dBu out 1 kHz (S2).

## 5. Dinámica de canal (compresor + gate/expander)

**Topología**
- E Series: **VCA discreto Class A (Aphex) con arquitectura feed-forward**, sustituido luego
  por dbx; el 4000 B compartía el VCA del bus con lazo de feedback (S1). Revival/500/X-Rack:
  *"A true RMS converter is used in the side chain whilst the gain element is an all discrete
  design identical to the Class A VCA chip used in the original unit"* (S2/S3/S4/S5).
- **Compresor y expansor comparten el mismo elemento de ganancia** (S6/S8/S11) y pueden
  operar a la vez.
- **"Revision 4"** = referencia definitiva: *soft-knee, FAST/SLOW attack, curva de release
  logarítmica* (S1, S9).

**Compresor (specs)**
- RATIO: **1 → ∞** (a 1 la sección está inactiva; tope horario = limitador verdadero)
  (S6/S2/S3/S8). Sin marcas intermedias en el panel.
- THRESHOLD: panel **de +10 a −20 dB** (S6/S7/S8/S9); specs de módulo **+10…−30 dB**
  (S4/S5) y **+4…−26 dB** (S2/S3). Ver §8.
- ATTACK: consola *"programme controlled (3ms–30ms)… a steep wavefront is met with a
  correspondingly fast attack; attack time decreases to meet gentler level changes"* (S6);
  botón/pull **FAST = 3 ms por 20 dB de GR** (S2/S3/S4/S5/S9). En Revival/X-Rack el modo
  normal es **30 ms por 20 dB fijo** y el program-dependent se recupera con un link interno:
  **S5 `LK1 "Compressor 'Auto Attack'"`** — *"Normally not fitted. Fitting across pins 1&2
  makes the compressor attack time program dependent when 'Linear Release' is selected…"*
  → **la mesa usaba attack program-dependent; el rack lo desactivó**. Nosotros:
  program-dependent 3–30 ms (default) + FAST 3 ms.
- RELEASE: **0.1 – 4 s**, curva **logarítmica** normal; `LIN REL` (rack) la vuelve lineal y
  **sube el umbral 6 dB** (S2/S3/S4/S5) — no lo implementamos (extra moderno).
- KNEE: *"over-easy"* (soft) normal; el botón de **peak sensing** convierte a hard knee
  (S4/S5/S14). Nosotros: **solo soft-knee**.
- **AUTO MAKE-UP**: no hay perilla; lo aporta el propio Threshold. Textuales:
  S6 *"This control also provides automatic gain make-up, i.e. as you lower the threshold and
  introduce more compression, the output level is increased. This effectively maintains a
  steady output level regardless of the amount of compression."* ·
  S10 *"There is no need for a gain make-up control, as this function is provided
  automatically by the Threshold control — the lower the threshold, the more make-up gain is
  applied to keep the average level constant."* ·
  S3/S4 *"The THRESHOLD **and RATIO** controls also provide automatic make-up gain…"* ·
  S7 *"Automatic gain make-up, **calculated from the Ratio and Threshold settings**"* ·
  S14 *"This control, **in conjunction with the Ratio setting**, provides automatic make-up
  gain"* · S15 *"The circuit has automatic make-up gain to maintain signal level **for the
  full range of threshold settings**"* · S9 *"the Threshold also applies an automatic
  gain-make-up"* + Advanced Settings **"Auto Make-up"** (on/off) y **"Auto Make-up Offset —
  the offset applies an offset to the reference level used to calculate the auto make-up
  gain. The reference level is the level at which the input and output levels are the same on
  the compressor gain curve."*
  → **Mecanismo confirmado: ganancia fija por posición de control, independiente del
  material.** **La cifra en dB no aparece publicada en ninguna fuente** (búsqueda explícita
  con `source_check` = *missing-evidence*). Derivación adoptada (ver ESPEC §6): barrido de
  umbral de 30 dB (+10→−20) con enganche 1:2 ⇒ **0…+15 dB**, coherente además con una GR de
  ~15 dB a ratio 2:1 y nivel nominal +4 dBu. Analogía de SSL hablando de cifra fija: LMC
  *"adds an additional +20 dB of make-up gain"* (S15).

**Gate / Expander (specs)**
- Modo normal: **gate ∞:1** (S4/S5/S11); el módulo 500 dice **20:1** (S3) — mismo
  comportamiento práctico. `EXP` → **expander 2:1** (S2/S3/S4/S11). UAD (S8) documenta
  **EXP / G1 / G2**: *"Gate 1 is authentic to the gate mode on earlier hardware consoles;
  Gate 2 … derived from later versions of the SSL hardware"*.
- RANGE: **0 – 40 dB** (0 = inactivo; S2/S3/S4/S5/S8/S11); el manual de consola (S6) dice
  **hasta 50 dB**. El RELEASE *"interacts with the RANGE control"* (S2/S3/S5).
- THRESHOLD: **−30 … +10 dBu** (S2/S3/S4/S5).
- ATTACK: *"a controlled linear attack time of 1.5 ms per 40 dB"*, botón fast **100 µs por
  40 dB** (S2/S3/S4/S5; S9 dice 1.5 ms/30 dB — conflicto menor, §8). El ataque es el tiempo
  de **recuperación/apertura** tras subir el umbral (S4).
- RELEASE: **0.1 – 4 s**.
- **HISTÉRESIS**: *"Variable hysteresis is incorporated in the Threshold circuitry. For any
  given 'open' setting, the Exp/Gate will have a lower 'close' threshold. The hysteresis value
  is **increased as the Threshold is lowered**"* (S2/S3/S5/S6/S7). Dato del usuario:
  **≈5 dB** en la mesa (memoria) → implementar 5 dB de base creciente con el umbral; verificar
  contra el 82E10.
- **LINK**: *"the control voltages of each section sum together, so that whichever section has
  the most gain reduction will control the other (loudest signal wins)"* (S2/S4/S5) — y
  *"when the Dynamics section is not in circuit, its sidechain input is also bypassed"* (S6).
- **HOLD** existe solo en X-Rack/9000/Duality (0–4 s) (S10/S11/S14) → **no lo hacemos**.
- Metering: LEDs de GR en **3 / 6 / 10 / 14 / 20 dB** (S5/S10); verdes para gate/exp,
  ámbar+rojo para compresor (S8).
- **Cifras de circuito** (S2 Revival, dyn in): ruido −76.7 dBu, **THD+N −76.9 dBu** @0 dBu,
  +20 dBu out 1 kHz. X-Rack (S4): THD+N <0.05 % @+20 dBu, headroom >+26 dBu,
  FR ±0.25 dB 20 Hz–20 kHz (−3 dB a 130 kHz), ruido <−75 dBu.
- **Anclas de calibración del fabricante** (útiles para fijar leyes nuestras):
  S4: unity 0 dBu→0 dBu; *"set oscillator +24 dBu, RATIO fully clockwise and pressed in,
  adjust VR9 (COMP LAW) for −4 dBu"*; gate: *"oscillator +14 dBu, gate range/threshold fully
  clockwise, adjust VR7 so that the gate just switches on"*. S5: *"oscillator −3.2 dBu → TP30
  = −1.7 V"* (ganancia del conversor RMS-DC) y *"oscillator 0 dBu → TP22 = −3.0 V"* (offset).

## 6. Salida, metering y detalles globales

- Fader de salida de la mesa = VCA (dbx 202 "gold can" en el 4K E, con saturación al subirlo,
  S1/S9); UAD: fader **∞…+10 dB** + "Output" ±20 dB (este trim **no existía** en la mesa) y
  *"pushing the fader will affect the sonic characteristics"*.
- Medidor Revival: 5 LEDs **+24 / +12 / 0 / −12 / −24 dBu**, `MTR INP` para medir tras el
  input (S2). E Signature: 7 segmentos −24…+24 (S5).
- **Pan law SSL: −4.5 dB** en el centro (S8 UAD y S15 SiX: *"a traditional SSL compromise
  between −3 and −6 dB"*) → irrelevante aquí (no hay pan), pero define el 0 dB interno.
- Niveles: nominal **+4 dBu**; 0 dBFS de nuestra DAW ≡ 0 dBu en el plugin (decisión ESPEC §7).

## 7. Lo que modelamos y lo que NO

Modelamos (E pura): TRIM ±20 · DRIVE con on/off · HPF/LPF con sus 3 posiciones de ruteo ·
EQ '242 4 bandas con BELL en LF/HF y Q en HMF/LMF · gate/expander (EXP/GATE) + compresor con
FAST ATK + make-up fijo 15 dB · Ø · LINK · POWER/bypass · fader de salida + medidor.

**No** modelamos: pad −20/48V/MIC-LINE/XFMR (el usuario pidió previo sencillo), de-esser
(es del 4000 B), hold, hard-knee, LIN REL, peak/RMS switch, mix paralelo, sidechain externo,
insert, VARIA/sweep, "Random channel", "Stereo mode", 36 canales, automatización de mesa.

## 8. Conflictos entre fuentes y decisión tomada

| Tema | Versiones encontradas | Decisión |
|---|---|---|
| Umbral del compresor | panel +10…−20 dB (S6/S7/S8/S9) · spec +10…−30 (S4/S5) · +4…−26 (S2/S3) | **Panel +10…−20 dB** (lo que ve el ingeniero; el extra de spec es headroom de circuito) |
| Attack normal | program-dependent 3–30 ms (S1/S6/S10) · 30 ms/20 dB fijo (S2/S3/S4/S5) | **program-dependent 3–30 ms** (mesa; S5 `LK1` explica la diferencia rack/mesa). FAST = **3 ms/20 dB** |
| Rangos HPF/LPF | HPF 20–500 (S2) / 20–350 (S5) / 16–350 (S7) · LPF 3–16 k (S2/S5) / 3–22 k (S7) | **HPF 20–500 Hz 18 dB/oct · LPF 3–22 kHz 12 dB/oct** (barrido amplio, pendiente consensuada) |
| Pendiente HPF '02 | 12 dB/oct (S2/S5) vs 6 dB/oct (S8) | Irrelevante (solo hacemos '242 → 18 dB/oct) |
| Q de los medios | SSL 0.5–4 (S2/S5) vs Waves 0.1–3.5 con gain acoplado ±15…±18 (S7) | **Q 0.5–4, ganancia ±18 dB constante** (specs SSL; el acople de Waves no tiene respaldo en SSL) |
| Shelves | 6 dB/oct '02 (S5) · 12 dB/oct (S6) · E "overshoot/undershoot" (S1) | Estante con **rodilla suave tipo Baxandall + overshoot/undershoot** calibrado contra S12 y el esquema |
| Gate ratio | ∞:1 (S4/S5/S11) · 20:1 (S3) | **∞:1 con techo interno 40 dB** (= lo que hace RANGE) |
| Gate modes | G1/G2 (S8) | **un solo gate** (G1 = "earlier hardware"); sin G2 en v1 |
| Expander attack | 1.5 ms/40 dB (S2/S3/S4/S5) · 1.5 ms/30 dB (S9) | **1.5 ms/40 dB**; fast **100 µs/40 dB** |
| RANGE | 0–40 dB (S2…S5) · hasta 50 dB (S6 consola) | **0–40 dB** |
| Histéresis gate | "variable, crece al bajar umbral" (todas) · valor no publicado · **5 dB** (usuario) | **5 dB de base**, escalando con el umbral |
| Make-up | mecanismo unánime; **cifra no publicada** | **fijo 0…+15 dB** (k=0.5 sobre 30 dB de umbral), constante interna `MK_FULL_DB` |

## 9. Referentes visuales leídos (útiles para programar la GUI; sesión 1)

**`PA.png` = Brainworx bx_console SSL 4000 E** — la estética que queremos replicar. Tres
paneles verticales sobre grafito cepillado oscuro, tornillos en las esquinas, serigrafía
blanca (`FILTERS`, `COMPRESS`, `EXPAND`, `DYNAMICS to`, `EQUALISER to`, `HF/HMF/LMF/LF`,
`EQUALISER`, `STEREO MODE`), botones rectangulares blancos con texto negro y LED redondo al
lado (`DYN SC`, `LINK`, `EXP`, `NORM`, `SHELF`, `EQ TYPE`, `BELL`, `MUTE`), escala de puntos
con números alrededor de cada perilla (el puntero blanco sobre la falda gris **es** la
lectura → coincide con nuestra regla de no mostrar números). Colores de perilla: **roja** (HF
y THRESHOLD de expand), **verde** (HMF y todo EXPAND), **azul** (LMF), **gris** (filtros,
compresor, IN GAIN), **negra/gris muy oscuro** (LF y su frecuencia). Medidor central: dos
lecturas L/R, `OVL` rojo, barra naranja `VU … dBu` de −20 a +24, escalera de LEDs
`EXP / dB / L-C` (20/14/10/6/3, verde→ámbar→rojo) y fador blanco con escala
10/5/0/5/10/20/30/40/∞. **Controles de esa imagen que NO hacemos**: MIX, trims HPF/REL2,
`x3`/`/3`, LINK+ANALOG+ONE+ALL+MUTE, dos perillas IN GAIN/V GAIN, `TMT inside`, THD,
múltiples canales.

**`uad.webp` = UAD SSL 4000 E Channel Strip (SL678G)** — referencia de serigrafía y de
agrupación de secciones: `LINE` (0, ±20, `FLIP`, `XFMR`, Ø rojo, `−20`), `MIC` (+20…+70,
`OVERLOAD`), `DYNAMICS` (RATIO 1…∞ con marcas 1/2/4/8/20, THRESHOLD +10…−20, RELEASE
.1/1/4, rótulo vertical `F·A·T·K`, `LINK`; EXPAND THRESHOLD −30…+10, RANGE 0…40, RELEASE,
`SELECT`, LEDs `EX G1 G2` 20/14/10/6/3, botones `DYN IN`/`EXP IN`/`CMP IN` con LED),
`FILTERS` (`DYN SC`, HPF 20–350, LPF 3–12 kHz, posición `OUT`, `PRE DYN`), EQ con
`BLK / BRN`, `EQ IN`/`DYN SC`/`PRE DYN`, medidor vertical con `OL 0 -3 -6 -12 -18 -27 -36
status`, `HOLD`, fador 10/5/0/5/10/20/30/40/∞ y `OUTPUT ±20`.

**`waves.jpg`**: el fichero es en realidad **AVIF** (cabecera `ftypavif`) y no se pudo ver en
esta sesión → en F0 renombrar a `waves.avif` (o convertir a PNG) y revisar. La referencia de
Waves es su manual (S7), que sí está leído íntegro.

## 10. Huecos abiertos para F1 (sesión 2)

1. `82E242` + `82E242_eco`: topología exacta por banda, op-amp usado (NE5534/TL071?), redes
   R/C → verificar fc máx/mín reales, Q de las bells (¿1.3 exacto?), **overshoot del estante**
   y la "different control law" del '242.
2. `82E10`: red del conversor RMS-DC (constante de tiempo → balística del detector), forma de
   la curva over-easy, red de release (log), **enganche del make-up al pote de THRESHOLD**
   (¿divide la tensión por 2? → valida nuestro k=0.5), valor real de histéresis del gate y
   diferencia G1/G2 si aparece.
3. `82E01` / `82E149`: etapa de entrada, trafo JT-115K-E (impedancias, punto de saturación),
   dónde recorta el previo → forma y peso frecuencial del DRIVE (impares en graves).
4. Ataque program-dependent: qué red lo produce (S6: "wavefront steep → attack fast") y cómo
   escalar 3…30 ms con la pendiente del frente de onda.
5. Escala angular/leyes de las perillas (taper) para que las etiquetas del frontal (0/±15/±18,
   Hz, kHz, ms, s) caigan donde deben en la GUI.
