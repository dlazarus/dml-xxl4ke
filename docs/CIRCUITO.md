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
  estantes del '242 llevan un realce/caída junto a la rodilla.  **Cuantificado y modelado en
  sesión 13 (F6.7, CALIBRACIÓN §48)**: contra la curva LF trazada de bx242 (S12) el hombro real
  es −0.7…+0.9 dB (signo contrario a la ganancia) alrededor de 2.4–3·fc, espejo en corte; se
  modela como peaking en serie (Q 1, −0.05·gain en 2.4·fc) con A/B `XXL_EQ_SHELF_OS`.  OJO en la
  relectura del texto completo de S1: la frase sale al describir el conmutador **E/G** de Duality
  («switch between E Series and G Series curves. This offers steeper shelving curves with…»), así
  que el literal describe sobre todo las curvas **G**; el hombro que modelamos es el **medido en
  la traza del módulo 242**, no el de la cita.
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
  (S6/S2/S3/S8). Sin marcas intermedias en el panel.  **Citas textuales (1‑dic, PDFs
  descargados + `pdftotext`; modelos E‑específicos):**
  - **S4 X‑Rack E Series Dynamics** (sección RATIO): *«RATIO – When turned to 1:1, the
    compressor/limiter section is inactive. Turning the control clockwise increases the
    compression ratio, giving a **true limiter** at the fully clockwise position. The
    compressor normally has an 'over‑easy' characteristic.»*  Y en su tabla de specs
    (L.3.3): *«Ratio (slope) — Variable from **1 to infinity (limit)**»*.
  - **S2 Revival 4000** (consola E con EQ conmutable 02/'242 Black): *«Turning the control
    clockwise increases the compression ratio to give a **true limiter** at the fully
    clockwise position»*; specs: *«Ratio — Variable from 1 to infinity (limit)»*.
  - **S6 «manual de consola»**: *«RATIO – When turned to 1:1 the section is inactive.
    Turning the control clockwise increases the compression ratio to give a **true peak
    limiter** in the fully clockwise position»*.  ⚠ **Procedencia corregida 1‑dic**: el PDF
    que teníamos por «SL4000 G/E» es en realidad el **`SL 4000 G Series Console Operator's
    Manual`** (portada l.5‑7); cubre E porque, en sus palabras, E y G *«are basically very
    similar»*.  Para lo nuestro (4000 E con '242 Black) valen sobre todo S4 y S2, que son
    E‑explícitos y dicen lo mismo.
  - **Modelo adoptado** (ESPEC §7, opción B del titular, 1‑dic): el fondo del param
    (1..100) = **factor 1,0 exacto** = GR = sobre‑paso exacto; por debajo, `1 − 1/R`.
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
- RELEASE: **0.1 – 4 s**, curva **logarítmica** normal; `LIN REL` (rack/Revival) la vuelve lineal
  y **sube el umbral 6 dB** (S2/S3/S4/S5) — no lo implementamos (la consola E no lo lleva: en el
  esquema 82E10 el release es un 250K LOG con C de integración, una sola constante).
  **Textual S2 (Revival 4000, guía v1.1, p.10)**: *"RELEASE — Sets the **time constant** (speed)
  with which the compressor returns to normal gain settings once the signal has passed its
  maximum."* y *"LIN REL — Changes the release curve from logarithmic to linear. This also raises
  the threshold by 6dB."* → **el número del pote es la CONSTANTE DE TIEMPO (1/e)**, no "tiempo
  hasta recuperar todo"; confirma la interpretación del modelo (`probe_rel`, CALIBRACIÓN §23).
- ATTACK, textual S2 (p.10): *"FAST ATT — Provides a faster attack time (**3 ms for 20 dB gain
  reduction**). When off the attack time is **slower and less aggressive (30 ms for 20 dB gain
  reduction)**."* → el **rack/Revival trae 30 ms FIJOS** en el modo normal; la **consola** (S6)
  declara program-dependent 3…30 ms. Nosotros: consola (default), y con **`XXL_ATK_SLO=40`** el
  normal se queda en 30 ms/20 dB fijos como el rack (medido 31,25 ms/20 dB con cualquier frente).
- KNEE: *"over-easy"* (soft) normal; el botón de **peak sensing** convierte a hard knee
  (S4/S5/S14). Nosotros: **solo soft-knee** (W = 6 dB).  **Comprobado 1‑dic**: la rodilla
  es un **MODO**, no una función del ratio — no hay ninguna fuente que diga que la rodilla
  se endurezca al subir el ratio hacia ∞:
  - S4: *«The compressor normally has an 'over‑easy' characteristic. Pressing the [PK]
    button switches this to peak sensing, and replaces the 'over‑easy' characteristic with
    a 'hard knee', providing an alternative for some instruments»* + specs *«Attack Slope —
    Normally 'Over Easy', switchable to 'Hard Knee'»*.
  - S2: *«The compressor ordinarily has a soft‑knee. Engaging the [PK] button changes this
    to a hard knee, providing an alternative, more aggressive character»* + specs *«Attack
    Slope — Normally 'Soft Knee', switchable to 'Hard Knee'»*.
  → **over‑easy también con el ratio en ∞ es fiel**; el `PK` (peak sensing → rodilla dura)
  queda **sin modelar y CERRADA la pregunta (sesión 13, 2‑dic)**: **el PK NO era de la mesa
  4000 E original**.  Comprobado contra la fuente primaria: el manual SL4000 G/E (S6, cap.
  1–2, módulo SL611G, p. 2‑4) **no menciona PK ni peak sensing en toda la sección Dynamics**
  (la única «peak» del capítulo es el *«true peak limiter»* del ratio y el botón «peak/BELL»
  del EQ G).  Y el Channel Strip Guide (S1) lo fechta: *«The 9000 Series dynamics introduced
  several new features, including **Peak vs. RMS (soft-knee) sensing** in the compressor and
  a HOLD control»* (9000 = 1994).  Las citas de PK (S4 X‑Rack XR418, S5 XLogic E Signature
  2005, S2 Revival 4000, S14 Duality) son **remakes y consolas posteriores**, que añaden al
  circuito E funciones del 9000/Duality.  En un modelo «E pura» NO va; no reaparece como
  candidato.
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
- **DECISIÓN 1‑dic — el make-up SÍ lleva el RATIO (opción B del titular).**  La nota de
  arriba («el ratio no interviene en v1», y en ESPEC §6 «depende solo de la posición del
  umbral») queda **derogada**.  S3 y S4 lo dicen las dos: *«The THRESHOLD **and RATIO**
  controls also provide automatic make-up gain, so as you lower the threshold and introduce
  more compression, the output level is increased, maintaining a steady output level
  regardless of the amount of compression»* (500 Series E Dynamics, l.179‑183; X-Rack E
  Dynamics, l.98‑103).  S7 (Waves E-Channel, l.105): *«make-up, **calculated from the Ratio
  and Threshold settings**, is applied by the compressor to maintain a steady output level»*.
  S14 (Duality): *«in conjunction with the **Ratio setting**»*.  Y S9 (SSL 4K E) da la
  definición operativa: *«the **reference level** used to calculate the auto make-up gain …
  the level at which the input and output levels are the **same on the compressor gain
  curve**»*.  Como S4/S2/S6 declaran que con **RATIO 1:1 «the section is inactive»**, el mk
  con ratio 1:1 tiene que ser **0**.
  **Ley adoptada** (ESPEC §6, medida en CALIBRACIÓN §35):
  `mk = MK_FULL · (1 − 1/R) · f_knee(ref − thr) / (ref − thr_lo)`, con `ref` = 0 dB VU
  (−18 dBFS, A/B `XXL_MK_REF_VU`) y la MISMA rodilla over-easy del compresor — o sea **la GR
  que habría en el nivel de referencia**, escalada a MK_FULL (K = MK_FULL/20 = 0,25 con los
  5 dB vigentes; compensación parcial).  Con `XXL_MK_FULL=20` (K = 1) se reproduce el *«steady
  output level»* literal: medido, la salida se mueve **0,017 dB** al barrer el umbral con la
  señal en la referencia.  A/B: `XXL_MK_LAW=0` = ley vieja (solo umbral; ratio 1:1 seguía
  dando +5 dB de ganancia pura).  **Extras no modelados** de S9: *Auto Make-up* on/off y
  *Auto Make-up Offset* (desplaza la referencia).

**Gate / Expander (specs)**
- Modo normal: **gate ∞:1** (S4/S5/S11); el módulo 500 dice **20:1** (S3) — mismo
  comportamiento práctico. `EXP` → **expander 2:1** (S2/S3/S4/S11).  **Ley (sesión 9,
  29‑nov)**: 2:1 = la salida cae 2 dB por cada 1 dB de entrada bajo el umbral ⇒ **GR con
  pendiente 1,0 dB/dB**, tope en RANGE (antes hacíamos 0,5 = 1,5:1; A/B `XXL_EXP_SPEC=0`;
  CALIBRACIÓN §25).  UAD (S8) documenta
  **EXP / G1 / G2**: *"Gate 1 is authentic to the gate mode on earlier hardware consoles;
  Gate 2 … derived from later versions of the SSL hardware"*.
- RANGE: **0 – 40 dB** (0 = inactivo; S2/S3/S4/S5/S8/S11); el manual de consola (S6) dice
  **hasta 50 dB**. El RELEASE *"interacts with the RANGE control"* (S2/S3/S5).
- THRESHOLD: **−30 … +10 dBu** (S2/S3/S4/S5).
- ATTACK: *"a controlled linear attack time of 1.5 ms per 40 dB"*, botón fast **100 µs por
  40 dB** (S2/S3/S4/S5; S9 dice 1.5 ms/30 dB — conflicto menor, §8). El ataque es el tiempo
  de **recuperación/apertura** tras subir el umbral (S4).
- RELEASE: **0.1 – 4 s**. Textual S2 (p.11): *"RELEASE — This determines the **time constant**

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
`OVERLOAD`), `DYNAMICS` (RATIO 1…∞ con marcas **1/2/3/5/8/20/∞** —transcripción corregida el
1‑dic mirando el recorte de `uad.webp` a 4×: antes estaba puesto 1/2/4/8/20; el «∞» ocupa
las 5 h y el 20 las 3 h—, THRESHOLD +10…−20, RELEASE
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

## 11. Lectura de esquemáticos ka-electronics — sesión 2 (2026-11-28)

PDFs en `docs/sch/` (rasterizados `pdftoppm`, sin capa de texto → lectura por visión).

### 11.1 `ssl_82E242_eco.pdf` — **no es un esquema: es el memorando SSL del 15-Nov-1985
(Trevor S, "The 82E242 Rev. 4")**. Specs primarias, citadas literal:

| Banda | Amplitud | Frecuencia | Q |
|---|---|---|---|
| HF | ±15 dB shelf / ±18 dB bell (±1 dB) | 1.5–20 kHz (±10 %) | bell **1.0** (±10 %) — bajada de 1.7 en Rev.4 |
| HMF | ±15 dB (lowest Q) / ±18 dB (highest Q) | 600 Hz–10 kHz (±10 %) | **0.5–4.5 variable** (±15 %) |
| LMF(IMF) | ±15/±18 igual | 160 Hz–2.2 kHz | 0.5–4.5 |
| LF | ±15 dB shelf / ±18 dB bell | 40–450 Hz | bell **1.7** |

> *"The Q of the HF section on bell has been decreased from approx 1.7 to 1.0, to make
> something that is felt by most people to be less extreme and more generally useful
> (the Q on the '02 is approx 0.6)."*

Cambios de componentes a Rev.4: R6,44→5K1 · R7,45→2K4 · R81→33K · R87→7K5 · R69,71→680R ·
RV1,4 (HF+LF Q pots)→10K. Set-up: *"Set Q pots for +18 dB boost with frequency pots at mid
position, and highest Q (MFs) or bell (HF, LF) selected."*
**→ Corregimos ESPEC: HF 1.5–20 k, HMF 600–10 k, LMF 160–2.2 k, LF 40–450, Q 0.5–4.5,
bell Q HF 1.0 / LF 1.7, techo shelf ±15 / bell ±18.** (La '242 de consola E es Rev.4/5,
dibujo T82242-70 "ASSY REV No 5", Rev.4 Jan-86 "CAPACITOR ADD, ADJ R3".)

### 11.2 `ssl_82E242.pdf` (2 h) — topología por banda ("EQUALISER FILTERS", T82242-70)
Notas del dibujo: *"ALL IC's 5534N"* (NE5534), *"ALL DIODES 1S44"*, resistencias *=0.5 %.
- **Arquitectura por banda = dos op-amps**: (a) filtro de la banda (T1 HF, T4 HMF, T6/T8 LMF,
  T9 LF) y (b) amplificador sumador boost/cut (T2, T5, T7, T10) con el **pote BOOST/CUT
  25K LIN** en la rama de realimentación (R11/R16 1K0*, ladder C6 220pF + R12/R13 4K75*,
  R94/R95 12K): la posición del pote de gain mete cero/polo en el lazo → shelf o bell.
- **Frecuencia**: pote doble **50K Alog/Alog** ("HF f 50K Alog/Alog", "HMF f 50K Alog Alog",
  "LMF f", "LF f 50K Alog Alog") en serie con C fijos: HF C5 2n2 (+C4 220pF), HMF C10 4n7
  (+C13 22n), LMF C12 22n (+C13 22n), LF C18 33n y C19 47n → **fc ≈ 1/(2π·Rpot·C)**: el rango
  sale (2n2·1.5k→~48k? R 50K: 1/(2π·50k·2.2n)=1.45 kHz; C5 + Rmin → 20 kHz: cuadra con el
  memorando). **Log-frecuencia real = taper Alog del pote**, no lineal.
- **Q**: RV1 10K "SET HF Q" y RV3 "SET LMF Q RV3", RV6 "SET LF Q": el pote de Q (con
  R6 5K1+R7 2K4 de tope) deriva a tierra la rama C6 100µF del amortiguamiento del filtro —
  ley de Q por división en el lazo, trimmer de calibración. En bell el C de realimentación
  pasa por J112/F2 (conmutación shelf↔bell: HF J112 "C2 2µ2/R81 33K/R82 100K/R83 10M";
  LF **SHELF/BELL por C16 33nF vs C17 40nF** — dos redes distintas, no un mismo filtro).
- **LF "filter corner"**: red T12 con RV5 "UNITY GAIN SET" y R59/R60 1K8 + 47K Alog TRIPLE
  (+SWITCH) — el LF shelf usa un conmutador triple (posiciones a/b/c).
- **Filtros del canal, LEIDOS DELIBIDO (corrección de sesión 9, 29‑nov — ver CALIBRACIÓN §24.3)**:
  SSL nombra los filtros **por la zona que atacan**: "LF FILTER" = pasaltos (HPF) y
  "HF FILTER" = pasabajos (LPF).  En el dibujo T82242‑70:
  - **T12 "LF FILTER CORNER"** (hoja 1, tras los sumadores) con R59/R60 1K8, **47K Alog
    TRIPLE +SWITCH** y RV6 "LF FILTER CORNER" 5K → **HPF 3er orden, 20–500 Hz** — 3 secciones
    del pote triple = 3 polos; el switch = in/out.  Casa con S2 Revival: "High‑Pass
    Frequency 20 Hz to 500 Hz (−3 dB Point), 18 dB/octave ('242')".
  - **T13 "HF FILTER"** (hoja 2, SEÑAL: EQ → pin 54 → S1 → R69 680R → pin 44 → doble pote
    → pin 46 → R71 680R → T13 → C46/C47 220µF → R75 10R → pin 47 = salida del módulo) con
    **10K LIN DUAL +SWITCH** (dos secciones gemelas en serie, toma media al pin 45 hacia
    C43 68n; C44 3n3 al nodo del amp) + C fijas → **LPF 2º orden, 12 dB/oct** — 2 secciones
    del dual = 2 polos; switch = in/out.  Casa con S2 Revival: "Low‑Pass Frequency 3 kHz to
    16 kHz (−3 dB Point), Low‑Pass Slope 12 dB / octave" y con Duality Delta: "a 3rd Order
    18dB/Octave high pass filter (LF) and a 2nd Order 12dB/Octave low‑pass filter (HF)".
  - La lectura anterior («DC/estante de aire post‑EQ fijo, recorte HF global») era una
    **misatribución**: no hay etapa de aire extra; los dos filtros del canal ya están los dos
    en el dibujo, y ambos van **detrás del EQ** en la posición normal (Duality: "Normally,
    the filters follow the EQ section"), con conmutación a la entrada / al SC como siempre.
    → **Nuestro HPF (18 dB/oct, 20–500) y LPF (12 dB/oct, 3k–16k con taper invertido ses. 3)
    ya son T12 y T13**, ruteados detrás del EQ con TO INPUT/SC — F6.1 queda cerrado sin tocar
    DSP.  La meseta aplanada de la curva HF de referencia (bx proxy) NO es T13 (en las
    capturas de referencia los filtros van fuera); sigue vigente la nota de §11.5/ESPEC §2.0.1.4.
- Salida: C46/C47 220µF + R75 10R; alimentación ±18 V con D1 3v3/R92 ajuste; entrada
  "EQ INPUT" pin 48 con R50 1M, C1/C22 220µF 25V.

### 11.3 `ssl_82E10.pdf` (2 h, Rev.12 Oct-84 "DYNAMICS SECTION" T82010-71)
- **Detector = AD536J (TrueRMS-DC)** — T1 "AD536J", notas *"LAW = 10 dB = 1 V"*: tras el
  conversor la ley es **logarítmica 10 dB/V** (los amps con transistores en el lazo — BC184/
  BC212/BC184 T3/T4 — son los log/anti-log). **Sidechain**: pin 25 → R1 100K (AJUST SYM) →
  C1 10µ → R2 6K2 → R3 10K → AD536; R7 36K + C (C2 3n3) fijan la balística del AD536.
  → Confirmado: detección RMS (S2/S3/S4), GR en dB lineal de tensión.
- **VCA = DBX2151** en el camino de audio (entrada pin 60 → C10 2µ2 → DBX2151 → T9 5534 →
  salida pin 61 R84 10R), con nota **"10 dB = 2 V S"** → ley dB-lineal 5 dB/V. ✔ (decisión ESPEC §5).
- **THRESHOLD "10K LIN.DUAL" y RATIO "10K LIN.DUAL"**: **potes DOBLES acoplados** → el
  segundo elemento del umbral genera la **ganancia fija ligada a la posición (make-up estático)**
  — mecanismo confirmado; el valor exacto del coeficiente (nuestro k=0.5, 15 dB al fondo)
  **no es legible a esta resolución** → queda como decisión de proyecto (ESPEC §6).
- **Attack**: conmutador "ATTACK" pin 21: **22 SLOW** (R22 1K + C5 3µ3 → τ≈3 ms), **FAST 19**
  (R19 300R + C5 3µ3 → τ≈0.3 ms… con C total efectiva), **AUTO** vía T4 BC212 (corriente de
  carga proporcional a la pendiente ⇒ ataque program-dependent: **la red es un seguidor de
  pendiente, no un τ fijo** — valida la ley d|x|/dt de ESPEC §7). C6 22µ trimmer.
- **Release**: 250K LOG con diodo D7 y C de integración (C6 22µ trimmer, "0V RELEASE"),
  R23 10K; descarga exponencial ⇒ release logarítmico ✔.
- **Gate/Expander**: segundo camino conmutado "EXPAND/GATE"; **EXPAND THRESHOLD 25K LIN**,
  **RANGE 25K LIN** (pin 31) con trimmer "*", **RELEASE 250K LOG** + **AUTO** (R47 10K/R108
  27K), C9 6µ8; diodos de conmutación (D10/D11 6V6, D13/D14, D9/D8) suman las tensiones de
  control en el VCA común (GR comp+exp en serie, ✔ ESPEC §7).
- **Histéresis**: **no hay red dedicada de histéresis** en el dibujo (no se ve +feedback en
  comparador). La "sensación de histéresis" nace de la interacción A/R + AUTO + RANGE, coherente
  con "aumenta al bajar el umbral". **Mantenemos 5 dB (dato del usuario) como comportamiento**,
  anotando que el circuito real no fija una histéresis constante.
- **LINK**: "SW 2A LINK" con C1 0.1µ y diodos (OR de tensiones de control) → **enganche por
  máximos (dominante gana)** ✔ ESPEC §5.
- Medidor: drivers de LEDs T5/T6/T7 con umbrales **3/6/10/14/20 dB** (R 3K0 + LED por escala).

### 11.4 `ssl_82E149.pdf` (previo activo) — entrada de línea
- **-20 dB PAD** (relé, R8 100K/R5,R6 1K4) y **"LINE TRIM ±20dB 22K LIN CT INO"** → nuestro
  TRIM ±20 dB coincide con el control real. **Limitación por zener D1–D4 6V8** (par de
  zener en antiparalelo tras R15/R16 15K): recorte duro simétrico ~±6.8 V antes del buffer.
  El trafo JT-115K-E está en la vía MIC (82E01, fuera de alcance) → el peso en graves de
  nuestro DRIVE es decisión de proyecto (impares + LF), no un elemento del previo de línea.
- Ganancia fija tras el buffer (T1/T2 con trimmers 5K1/2K4/5K1*) = "unity set"; fader select
  (RC1A/RC1B reed + T10) ya es la etapa de fader de canal.

### 11.5 Estado de los 5 huecos de §10
1. **Resuelto** (11.1/11.2): topología, op-amps 5534N, leyes freq (Alog+RC), Q por división,
   shelf/bell por redes distintas; overshoot del estante = consecuencia del lazo (se ajusta en F2).
2. **Parcialmente resuelto** (11.3): RMS = AD536J con balística R7 36K (+C), ataque AUTO por
   seguidor de pendiente, release log por 250K LOG; **make-up: mecanismo (LIN.DUAL acoplado)
   confirmado, constante k sigue siendo decisión propia**.
3. **Resuelto y ADOPTADO** (11.4): el recorte del previo de línea es simétrico (zener 6V8).
   El DRIVE del plugin era diseño propio (tanh+c2+estante LF); **desde el 29‑nov se sustituye
   por el clon de ese limitador shunt** (par de zener en antiparalelo tras 15 K, ley
   lineal/log simétrica C¹) y es el modelo por defecto → ESPEC §8 y CALIBRACIÓN §18. El
   peso en graves sigue siendo del trafo MIC (fuera de alcance), por eso el clon **no**
   lleva estante LF. El modelo viejo queda para A/B con `XXL_DRIVE_MODEL=tanh`.
4. **Resuelto e IMPLEMENTADO** (11.3): la red AUTO (T4 BC212) carga el condensador de ataque
   con corriente proporcional a la pendiente → **seguidor de pendiente**. Desde el 29‑nov el
   plugin lo clona: envolvente rápida de 1 ms + pendiente sobre ventana + **rampa LINEAL en dB**
   entre 20 dB/30 ms y 20 dB/3 ms (ESPEC §7, CALIBRACIÓN §20, `probe_atk`). El FAST es
   3 ms/20 dB fijos, como C5 cargando por R19 300R.
5. **Pendiente (GUI, F4)**: la ley de los pots Alog reales no es lineal; en CLAP el valor del
   parámetro ya es Hz/dB reales — solo afecta a la sensación del drag (curva de arrastre),
   se ajusta en F4.
