# CALIBRACION.md — números medidos por los probes (solo append)

## F2.1 — Filtros + EQ '242 (2026-11-28, sesión 2)

Cadena: `./build.sh && build/probe_filters && build/probe_eq` (sr=44100).
Modelo: RBJ Audio-EQ-Cookbook EXACTO (tabla oficial `Audio-EQ-Cookbook.txt`,
musicdsp.org) — `A=10^(dB/40)`; peaking con `a0=1+alpha/A`; LF=lowShelf,
HF=highShelf; S=1. HPF = 1.er orden + 2.º orden **Q=1** en cascada (prototipo
(s+1)(s²+s+1) = 3er Butterworth → −3 dB exactos en fc y 18 dB/oct). LPF =
2.º Butterworth (Q=0.7071).

### probe_filters (TODO OK)
| Check | Medido | Target |
|---|---|---|
| HPF −3 dB en fc (100 Hz) | **−3.01** | −3.0 ±0.3 |
| HPF pendiente 18 dB/oct (12.5→25 y 25→50 Hz) | **18.06 / 18.00** | 18 ±1.5 |
| HPF 3.er orden −60 dB/década (fc/10) | **−60.00** | −60 ±4 |
| LPF −3 dB en fc (1 kHz) | **−3.01** | −3.0 ±0.3 |
| LPF −12 dB/oct (octava 2×→4× fc) | **−12.0** | 12 ±1.5 |
| knobs: HPF t=1→500 Hz, t=0→OUT; LPF t=1→22 kHz | exactos | ESPEC §2 |
| HPF/LPF en OUT = plano | **0.00 dB** err | ±0.1 |
| Conmutar HPF OUT→100 Hz (crossfade 2 ms) | salto máx **0.01** | <0.05 |
| 60 Hz con HPF 100 (sine RMS, régimen) | **−12.96** | −13.5 ±1.5 (3er Butterworth) |

Notas: la pendiente LPF se mide en la octava 2×→4× fc; a 4×→8× sale −13.6 por
**warping del BLT cerca de Nyquist** (el filtro digital real también la tiene:
`ω_a ∝ tan(πf/sr)`; no es defecto). Señal de prueba SIEMPRE continua entre
bloques (seno de 512 muestras con periodo no entero = clic artificial en cada
frontera — lo detectamos así).

### probe_eq (TODO OK)
| Check | Medido | Target (Rev.4 §11.1) |
|---|---|---|
| gain 0 = plano 30 Hz–20 kHz | **0.00** | ±0.05 |
| LF bell +18 pico en 80 Hz (Q 1.7) | **18.00** | ±0.3 |
| LF bell simetría log (40 vs 160 Hz) | **0.00** | ±0.5 |
| LF bell espejo ±18 en 120 Hz | **−0.00** | ±0.3 |
| LF shelf pide +18 → techo | **15.00** (meseta 4 Hz) | +15 ±1.2 |
| LF shelf arriba (4 kHz) | **0.00** | ±0.3 |
| LF shelf en fc (media de la meseta) | **7.50** | 7.5 ±2 |
| HF bell +18 pico en 12 kHz (Q 1.0) | **18.00** | ±0.3 |
| HF shelf +15 meseta en 10× fc | **15.00** | ±1.2 |
| HF shelf abajo (150 Hz) | **0.00** | ±0.3 |
| HMF +12 pico @3k (Q 1.4 / 4.5 / 0.5) | **12.00** | ±0.3 |
| HMF: la banda se estrecha con Q (3333 Hz) | Q4.5 cae >2 dB más que Q1.4 | — |
| LMF picos en extremos 160 Hz y 2.2 kHz | **15.00** | ±0.3 |
| LF+15 shelf y HF+15 shelf: centro 1 kHz | **0.00** | ±1.0 |

Decisiones registradas:
- **LMF/HMF siempre bell** (el '242 no tiene shelf en los medios); LF/HF
  conmutan shelf↔bell. Forzado en `plugin.cpp` (`bell[] = {LF, true, true, HF}`).
- Techo **shelf ±15 / bell ±18** implementado en `EqBand::update()` (clamp).
- Pico de bell = ganancia pedida EXACTA en f0 y espejo boost/cut perfecto:
  propiedad del prototipo RBJ (A·Q clásico) — coincide con la "simetría
  log" documentada de SSL (S5/S8).
- **Overshoot del estante del '242 real NO modelado todavía**: los targets
  Rev.4 se cumplen sin él; si en la escucha F5 se pide la "caricia" extra
  del estante, añadir cero/polo extra por banda (constante en dsp.h) — es lo
  que ya anticipa ESPEC §10.
- Bug histórico cazado por el probe: `Biquad::response()` dividía por |d|² en
  vez de |d|⁴ (división compleja) y las fórmulas de shelf/peaking se habían
  escrito "de memoria" — ahora copiadas de la tabla oficial del cookbook.

## F2.2 — dinámica E (probes `probe_mk/_dyn_curve/_dyn_ar/_probe_link` + host)

Ley implementada (dsp.h `Dyn`): RMS one-pole τ=10 ms → level(dBFS); comp
over-easy W=6 dB `GR=(1−1/R)·f(x)`; ataque FAST 3 ms / AUTO 3–30 ms por
pendiente (≥3 dB/ms→3 ms); release exponencial; gate ∞:1 / expander 2:1 con
histéresis de apertura 5 dB (apertura=ATAQUE 1.5 ms/100 µs, cierre=release);
make-up estático `MK_FULL·(10−thr)/30` ligado al umbral (solo si el comp está in);
LINK dominante a nivel de muestra. **MK_FULL = 5 dB** desde la escucha de F5
(sesión 3; antes 15 dB). A/B sin recompilar: `XXL_MK_FULL=<dB>` en el entorno del host.

| Target (ESPEC §6/§7/§10) | Medido | Target |
|---|---|---|
| mk(thr +10 / 0 / −20) | **0.00 / 1.67 / 5.00** | 0 / MK_FULL⁄3 / MK_FULL (=5) |
| mk saturado con thr −40 | **5.00** | MK_FULL |
| Señal +10 dBFS, barrido thr +10→−20: caída total salida | **9.58 dB** | (1−1/R−k)·30 = 10 (R=2, k=1/6) |
| Ídem, monotonicidad (nunca sube) | **0.00 dB de subida** | 0 |
| GR x=+7 dB: ratios 1/2/4/10/20 | **0.00/3.52/5.28/6.33/6.68** | 0/3.5/5.25/6.3/6.65 |
| Rodilla: x=0, R=2 (over-easy) | **0.38** | 0.375 |
| Bajo rodilla (x=−4): GR | **0.00** | 0 |
| Limitador R=20, x=+14 | **13.33** | 13.30 |
| FAST: 63% del GR (incluye balística RMS 10 ms) | **11.6 ms** | 8–16 ms |
| AUTO frente empinado: GR a 50 ms | **4.83** | >4.5 |
| AUTO rampa lenta (300 ms): GR a 50 ms | **0.00** | ≪ empinado |
| Release 0.5 s: GR cae a 1/e | **0.51 s** | 0.50 ±0.25 |
| Gate: silencio → GR=RANGE (30) | **29.2** | 30 ±1.5 |
| Gate: burst −14 dBFS abre (c/ RMS) | **20.7 ms** | <40 ms |
| Gate: −17 dBFS (dentro de histéresis) sigue cerrado | **30.0** | ≥25 |
| Expander 2:1, 10 dB bajo thr → GR | **4.98** | 5 ±1.2 |
| LINK on: GR_R = GR_L | **5.31 = 5.31** | igualdad ±0.3 |
| LINK off: R independiente | **GR_R=0.04** | ~0 |
| Host: DYN on, −3 dBFS/thr −12/R8 → ganancia neta | **−4.23 dB** | −4.21 = mk(3.67) − GR(7.875) |

Notas:
- La balística RMS de 10 ms va EN SERIE con el ataque: los tiempos medidos de
  subida la incluyen (el "3 ms/20 dB" del FAST es la etapa VCA; el detector
  AD536 real también integra). Target de probe reformulado a 8–16 ms.
- `makeupFromThr` solo se aplica si el **compresor** está en circuito; un gate
  solo no añade make-up (en la mesa el LIN.DUAL va con el umbral de comp).
- Con MK_FULL=15 y R=2 la ley k=0.5 hacía la salida **constante** al barrer THR
  (target histórico del probe: ≤2 dB). Con MK_FULL=5 (k=1/6) la salida cae
  ~0.83 dB por cada 2.5 dB de umbral: el usuario sigue teniendo "más compresión
  a la derecha" pero sin que el plugin se auto-compense. Tabla del barrido
  (señal +10 dBFS, R=2), salida dBFS: +10→6.61, 0→3.67, −10→0.35, −20→−2.97.
- LINK se aplica a nivel de muestra sobre la tensión de control (max), como el
  OR de diodos del 82E10; los envoltorios locales siguen corriendo por canal.

## F2.3 — DRIVE (diseño propio; probe `probe_drive`)

Modelo documentado arriba en `dsp.h`: estante LF +6·drive dB a 150 Hz antes
del clipper + curvatura asimétrica `x+c₂x²` (c₂=0.22·drive) + `tanh(k·x)/k`
(k=1+5·drive) + DC-blocker 8 Hz; **OS×4** con 2×Butterworth 20 kHz a 176.4 kHz
(LP2 a 20 kHz = −30 dB a 35 kHz). No es un clon del zener 6V8 simétrico del
82E149 (eso iría sin par); el carácter "impares + graves" buscado sale de:

| Target (ESPEC §2.2) | Medido (100 Hz, A=0.3, drive 1) | Target |
|---|---|---|
| 3er armónico dominante | **H3 = −12.2 dB** | ≥−20 dB |
| Impares > par (H3−H2) | **+37 dB** (H2=−49.3) | ≥+6 dB |
| 5º armónico presente | **−21.0 dB** | ≥−40 dB |
| Par presente pero moderado | **−49.3 dB** | −60..−18 dB |
| Peso en graves: THD 100 Hz − THD 5 kHz | **+10.0 dB** (−8.4 vs −18.5) | ≥+4 dB |
| Ganancia señal pequeña (solo estante LF) | **+4.7 dB** | ~+5 dB (=1 con estante) |
| Alias del 7º arm. de 5 kHz (bin coherente 3378) | **−61.8 dB** rel H1 | ≤−28 dB |
| Componente DC tras DC-blocker | **−232 dB** | despreciable |
| drive=0 con botón ON | **lineal exacto** (THD −265 dB) | pasamano |

Lección de banco (apuntada para futuros probes): el DC "−40 dB" que daban los
primeros probes era **falso**: reciclaba el mismo buffer de entrada bloque tras
bloque reiniciando la fase del seno (señal discontinua = DC real). Con stream
continuo + bloque final re-alineado (fase = múltiplo entero de periodos en la
frontera) el DC real es −232 dB. Los probes miden sobre stream continuo.

OS global (`P_OS`): la cadena lineal (bilinear) no se beneficia; el drive ya
va SIEMPRE a ×4 (donde nace el alias). El botón queda como indicador/ajuste
de fase UI — su comportamiento real es el de la etapa de drive.

## F3 — matriz de ruteo y medidor (probe `probe_route`, 12 checks)

Implementado en `XxlDSP::process` (ESPEC §4): `DYN_TO` DYN (pre-EQ, defecto) /
E (post-EQ, "CH OUT") / KEY (dinámica fuera del audio, solo medidor); `EQ IN` +
`PRE DYN` + `EQ to DYN SC` (el EQ sale del audio y alimenta el sidechain,
excluye PRE DYN); `FILTERS TO INPUT` (filtros justo tras IN) y `FLT to DYN SC`
(filtros SOLO al sidechain; anula TO INPUT). Sidechain con **estados
independientes** (`hp1s/hp2s/lps`, `slf/slmf/shmf/shf` con los mismos
coeficientes). LINK dominante a nivel de muestra (probe_link). Medidor `grDb` =
GR aplicada (o la del SC en KEY), ya cableado a la aguja de la GUI (`needle()`).

Salida pico (dBFS) con senoidal 80 Hz a −3 dBFS, LF bell +18 @80, comp
thr −12 / R 8 / FAST / **mk +3.67** (MK_FULL=5; con el MK_FULL viejo de 15 era +11):

| Ruteo predicho (ESPEC §4) | Teoría | Medido |
|---|---|---|
| Todo fuera | −3.00 | **−3.17** |
| Solo EQ | +15.00 | **+14.83** |
| DYN_TO=DYN (comp ve −3: GR 7.88; EQ después) | +10.79 | **+10.30** |
| DYN_TO=E (comp ve +15: GR 23.6) | −4.93 | **−5.45** |
| DYN_TO=DYN + PRE DYN (= E) | −4.93 | **−5.45** |
| EQ to SC (audio sin EQ, SC bombeado) | −22.93 | **−23.45** |
| KEY (audio solo EQ, sin GR/mk) | +15.00 | **+14.83** |
| KEY medidor (SC post-EQ) | 23.6 | **23.95** |
| FLT to SC (audio sin filtro; SC −6.8 dB, GR 1.93) | +16.74 | **+16.26** |
| FLT to IN (filtro antes de todo) | +9.94 | **+9.40** |
| Meter regimen DYN_TO=DYN | 7.88 | **8.20** |
| Meter gate cerrado (RANGE 30) | 30.0 | **30.00** |

- Desfase sistemático de niveles −0.2…−0.6 dB: ripple del detector RMS (τ 10 ms)
  a 80 Hz + convexidad de la rodilla (media del `f(x)` ondulada > `f` de la
  media). Tolerancias de probe 0.4–1.0 dB documentadas; a 1 kHz es < 0.1 dB
  (probes de dinámica).
- El `probe_meter` previsto se cubre dentro de `probe_route` (meter regimen,
  KEY solo-medidor y gate=RANGE).


## F5 (sesión 3) — frontal de consola, puerta rápida y bugs del embed

### 8.1 LPF con ley invertida (probe_filters)

El pote va **OUT (22 kHz) en las 7 h → 3 kHz en las 5 h** para que OFF→mínima
afectación sea un salto mínimo (el usuario pidió no oír el salto brutal
OFF→3 kHz). `lpfHzFromKnob(t) = 22000·(3000/22000)^t`:

| t del pote | 0 (OUT) | 0.304 | 0.687 | 0.854 | 1.0 |
|---|---|---|---|---|---|
| cutoff | 22 kHz (off) | 12 kHz | 6 kHz | 4 kHz | 3 kHz |

Mesurado: `knob LPF t=1 -> 3000 Hz` (tol 1 Hz) y **nada más salir de OUT,
21.14 kHz** (sin salto). Pendencia −12 dB/oct intacta (12.16 dB/oct medido).

### 8.2 Q y rangos EQ (probe_eq)

Techo **Q = 3.0** (antes 4.5) y dial **invertido** (3 a las 7 h, 0.5 a las 5 h),
como el frontal. Rangos = serigrafía de consola: LF 30–450 · LMF 200–2500 ·
HMF 600–7000 · HF 1500–16000 Hz. El probe barre los cuatro extremos y el techo
de Q; sigue pasando todo (±0.5 dB en la campana, estantes ±15, bells ±18).

### 8.3 Puerta con detector propio (probe_dyn_ar)

Cambio de diseño pedido por escucha: el gate **no** usa la envolvente de 10 ms
del compresor; tiene **RMS propio de 1 ms (AUTO) / 0.1 ms (FAST)** y ataque en
**rampa lineal de dB** (26.7 dB/ms; FAST 400 dB/ms).

| caso | antes (detector 10 ms) | ahora |
|---|---|---|
| gate AUTO, burst −14 dB | ~14 ms | **2.18 ms** |
| gate FAST, burst | ~1.5–3 ms | **<0.05 ms** (probe: 0.00 con tol 1.5) |
| silencio → GR | −RANGE | −29.2 dB (RANGE 30) ✓ |
| −17 dB (dentro de histéresis de −20+5) | cerrado | **cerrado** ✓ |

El compresor no se tocó: FAST 63 % de GR en 11.6 ms, AUTO program-dependent
sigue como en F2.2.

### 8.4 Make-up (recap de la decisión de esta sesión)

`MK_FULL_DB = 5` (antes 15). Al barrer THR de +10 a −20 con RATIO 8 la salida
cae **9.58 dB** frente a los 10 dB de la ley `(1−1/R−k)·30` y **no sube en
ningún punto** (monotonicidad ✓). Ojo: la vieja meta de «±2 dB de variación»
era propiedad del k=0.5 de la sesión 2 y queda **derogada**.

### 8.5 Bugs encontrados probando en REAPER (evidencia en `/tmp/xxl_run.log`)

1. **`test/make_rpp.py` escribía los estados desalineados**: su lista `NAMES`
   estaba a mano y le faltaba `P_DYN_TO` en la posición 5 → todo lo posterior
   se desplazaba un id (DYN TO acababa en KEY, HF Gain = 8000 clampado, EXP
   MODE = −20…). En REAPER eso se ve como «perillas enganchadas / botones que
   no hacen nada». Arreglo: el generador **parsea `src/params.h`** (enum +
   `PARAM_DEFS`) y verifica 37 ids contiguos; imposible que vuelva a descuadrar.
2. **Desbordamiento de pila en el hilo GUI**: `paint()` declaraba `double mm[2]`
   y `UiSink::meters()` escribe 3 doubles (`meters[2]`) → corrompía vecinos de
   pila (`dragKnob`, etc.). Ahora `mm[3]` y la firma de `paint_ui` en `gui.h`
   dice `meters[3]` (la definición decía `[2]`: ambas decaden a puntero y
   compilaba sin avisar).
3. **Arrastre «enganchado»**: sin `XGrabPointer`, si el botón se soltaba fuera
   de la ventana embebida no llegaba `ButtonRelease` y la perilla seguía al
   ratón. Ahora hay grab en el press + `ungrab` en el release + **corte del
   drag si `MotionNotify` llega sin `Button1Mask`**.
4. **Zonas que se robaban el clic**: el hit-test devolvía el primer match del
   array; ahora gana el **más cercano** y las teclas se comprueban **antes**
   que las perillas también en la rueda.

Verificación viva en REAPER 7.84 (`XXL_DEBUG=1`), instancia de pista 1
`inst=0x40f4a750`: clic en DYN IN→`param 4=1`, GATE/EXP→`10=1`, DYN TO→`5=1`,
TO INPUT→`19=1`, CMP FAST→`9=1`, Ø→`34=1`, logo APOLO→`36=1`, EQ IN→`16=0`;
rueda sobre HF Gain `21: 6→7.08`; doble clic `21→0`; arrastre de THRESH
`7: 0.9→−20` y **tras soltar, mover 70 px no produce ningún cambio** (bug 3
cerrado). Lista de parámetros de REAPER: **37 entradas, sin duplicados**.

## Medidores y tira de salida (probe_meter)

Nueva tira de nivel de salida en el panel 3 y tiras de GR bajadas al panel 1.
Medido con `./build/probe_meter` (15 checks, TODO OK):

| comprobación | resultado |
|---|---|
| seno −12 dBFS → peak de la tira | **−12.00 dBFS** (±0.6) |
| mapeo LEDs (on = peak ≥ umbral) | −140→0, −25→1, −12→4, −5→5, +8→7 ✓ |
| decaimiento | −12 → **−30.9 dB** en 100 ms (esperado −31.2; ~190 dB/s) |
| tras 1 s de silencio | ≤ −60 dB, 0 LEDs ✓ |
| gate cerrado (tono −40, umbral −20) | **−77.8 dB** → tira apagada ✓ (mide SALIDA, no entrada) |
| gate abierto (tono −6 > umbral −20) | **−6.00 dBFS** ✓ |
| trim +18 sin DRIVE | **+18 dBFS** y **OVL encendido** ✓ (el plugin no recorta duro; OVL avisa) |
| **DRIVE al máximo con trim +18** | el tanh limita la salida a **−10.7 dBFS** |

Nota de diseño que sale de ahí: **el tope del DRIVE saturado no es 0 dBFS sino
≈ −11 dBFS**. Es una propiedad real del diseño (tanh + asimetría), no un bug del
medidor; conviene tenerla en cuenta si algún día se añade make-up al DRIVE.

Verificación en vivo (REAPER 7.84, pista 1 con ruido rosa, `XXL_DEBUG=1`): con
TRIM +20 el log dice `pk=+0.03 dBFS, ovl=1` y la tira LEVEL se ve encendida hasta
la fila 0; con RATIO al máximo y umbral −12, `comp=3.4 dB` y se enciende el LED de
**3 dB de la columna COMP** bajo la tecla GATE/EXP. La columna GATE queda apagada
(ese scene no dispara el expansor) ✓.

## Sesión 4 — alineación VU, defaults, números de dial y contraste de LEDs

Cinco ajustes pedidos tras escuchar/ver el plugin en REAPER (28-nov). Todos con
check en sondeo; `probe_mk` y `probe_dyn_curve` reexpresados en el dominio nuevo.

### 0 dB VU = −18 dBFS (probe_dyn_curve)

El pote de umbral se serigrafiaba en dBFS: "0" quería decir 0 dBFS y una pista
normal nunca lo alcanzaba (queja: "cuesta que empiece a comprimir pistas bajas").
Se desplazan 18 dB **solo la lectura**, no la física:

| dial | interno dBFS | VU serigrafiado |
|---|---|---|
| comp arriba | −8 | +10 |
| comp centro | −23 | −5 |
| comp abajo | −38 | −20 |
| exp | −48…−8 | −30…+10 |

```
  ok : texto del host: -18 dBFS se lee "+0.0 dB VU" (comp y gate)
  ok : rango del pote de umbral: -38..-8 dBFS = -20..+10 VU
  ok : 0 VU: una pista con RMS -12 dBFS comprimimos      got=  6.78 dB de GR
  ok : dial al maximo (+10 VU = -8 dBFS): casi no comprime got= 0.26 dB
  ok : gate 0 VU: senal por encima pasa SIN tocarla       got=-15.01 dBFS RMS
  ok : gate 0 VU: senal 17 dB bajo el umbral se cierra    got=-53.98 dBFS
```

El make-up se calcula ahora sobre `PARAM_DEFS[P_CMP_THR].min/max` en vez de las
constantes ±: con el desplazamiento habría dado 3.67 dB donde tocan 0.67 (el
`host.cpp` lo detectó: medido −7.23 dB frente al −4.21 previsto con la formula
vieja; la física estaba bien, la fórmula del test estaba en el dominio viejo).

Ojo con las trampas de medida al escribir estos checks:
- una senoidal de **pico** −12 dBFS tiene **RMS** −15.01 dBFS (−3.01 dB); comparar
  el RMS con el nivel de pico da un "gate cierra" falso de 3 dB;
- con el umbral 4 dB por encima de la señal la rodilla over‑easy (W = 6 dB) aún
  da ~0.26 dB de GR: "no comprime" tiene que ser "< 0.6 dB", no "< 0.05".

### Defaults (sesión 4)

Panel izquierdo al mínimo, EQ al centro, TRIM/OUT 0, DRIVE OFF. Las frecuencias al
**centro logarítmico** (lo que cae en las 12 h de un pote log no es la media
aritmética): HF 4900, HMF 2050, LMF 707, LF 116 Hz; Q 1.75 (centro de 0.5..3).
Ratio 1, releases 0.1 s, Cmp THR +10 VU (neutro), Exp THR −30 VU.

### Salida −20..+20 dB

Antes −80..+10. Simétrico como el TRIM; el −inf lo hace `Power` (bypass).

### Números de dial (bug visual)

Los extremos se bajaban a la línea del nombre (`cy + r + 8`) y las tablas `DialTick`
iban "a ojo" (0.25/0.5/0.75). Con leyes log los números se apiñaban/asimétricos y
los de las perillas bajas se solapaban. Solución: un solo anillo a `r + 12.5` y
posiciones calculadas con **la ley real del mando**. Detalle y series, en ESPEC §3.3.1.

Tropezón: en el HPF, "20" y "OUT" caían exactamente en n = 0 → se pintaban
encima (`OUT20`). Marcas en la misma posición, fuera.

### LEDs apagados

`color*0.22+0.03` sobre el negro del medidor = invisible (no se leía la escala de
filas vacías). Ahora `color*0.10+0.012` + filete blanco 0.30 a r+1. Se comprueba
en `gui_preview.png` (columna GATE con 2 LEDs encendidos de 5, las tres de arriba
se ven ahora como círculos vacíos).

### Sondeos tocados

- `probe_mk`: barre `PARAM_DEFS[P_CMP_THR].max..min` (−8…−38 dBFS) y pinta VU; la
  caída total del barrido sigue siendo `(1−1/R−k)·30 = 10 dB` porque el recorrido
  mide lo mismo.
- `host.cpp`: `wantNet` derivado del rango (mk = full·(hi−thr)/(hi−lo)).
- `probe_dyn_curve`: +6 checks de alineación VU.

### LEDs de las TECLAS (aclaración del usuario, 2ª pasada)

El primer arreglo de contraste se aplicó a los LEDs de los **medidores**; al
usuario seguían sin verse los de los **botones**. Mismo diagnóstico y receta:
el punto apagado era `0.16,0.17,0.16` contra un frontal `0.10,0.10,0.11`, sin
bisel, radio 2.2 → ilegible.

Nuevo helper `drawStatusLed()` en `gui.cpp`, usado por `drawButton()` (balancines)
y `drawFastPlate()` (placas F.A/T/K): calota negra + cuerpo apagado
`color*0.12+0.015` + filete `rgba(1,1,1,0.42)`. Comprobado en `gui_default.png`
(DYN y LINK encendidos, DYN IN apagado → el LED apagado se ve como un círculo
verde muy oscuro dentro de su agujero) y en REAPER en vivo sobre la fila
EQ IN / DYN SC / PRE DYN.

## Histéresis de la puerta: MEDIDA, no leída (sondeo `probe_gate_hyst`)

El gate sonaba "raro" y la pregunta era si la histéresis seguía en 5 dB. En vez de
confiar en el literal `+ 5.0` del fuente, se mide la ventana con **mesetas de 300 ms**
a nivel fijo (para que el release dé tiempo a asentarse) barriendo el nivel en pasos
de 0.25 dB, subiendo y bajando.  `levelE` del detector es el **pico** de la senoidal
(`10log10(A²/2)+3.0103`), así que los niveles del sondeo son pico dBFS y comparan
directo con `EXP_THR`.

```
  umbral = -24.00 dBFS (pico)
  ABRE subiendo en   -19.25 dBFS  (= +4.75 sobre el umbral)
  CIERRA bajando en  -23.75 dBFS  (= +0.25 sobre el umbral)
  VENTANA medida      +4.50 dB          <- 5 dB a la resolucion del barrido (0.25 dB)
```

**SÍ, sigue siendo 5 dB**: cierra en el propio umbral y abre en umbral + 5.  Y no hay
parpadeo: con nivel fijo **dentro** de la ventana la puerta no cambia de estado en 2 s
(0 transiciones), ni a 7 dB por encima del umbral en 1 s, en AUTO ni en FAST.
El expansor (2:1) no lleva histéresis y es continuo: a 20 dB bajo el umbral atenúa
9.84 dB (media del RANGE 20) y el salto entre pasos de 1 dB es 0.5 dB.

### Tiempos de la puerta (mismo sondeo)

Trampa de medida: **por audio no se puede medir el cierre** — si la señal se corta,
la salida cae al instante aunque la puerta siga abierta (0 × cualquier ganancia = 0).
Se traza la GR del gate por bloque (`XxlDSP::grExpDb`):

| modo | REL | abre | cierra (90 % del RANGE) |
|---|---|---|---|
| AUTO | 0.10 s (default nuevo) | ~1 bloque (1.45–2.9 ms) | **233 ms** |
| AUTO | 0.20 s (default viejo) | igual | **463 ms** |
| FAST | 0.10 s | ~1 bloque | 231 ms |

El cierre es exponencial con `tau = EXP RELEASE`, o sea **tau·ln(10) ≈ 2.3 tau** para
llegar al 90 % del RANGE.  Como en la sesión 4 se puso el pote al mínimo (0.1 s), la
puerta ahora **cierra 2× más rápido** que con el default anterior (0.2 s).  Eso, y que
el '242 real usa HOLD para que la puerta se abra de forma musical (nosotros no tenemos
HOLD: son 37 parámetros y la mesa lo trae aparte), es lo más probable de "suena raro" —
la histéresis está bien.

### A/B sin recompilar: `XXL_GATE_HYST`

La histéresis era un `+ 5.0` perdido en la condición; ahora es
`gateHystDb()` en `dsp.h`, con `XXL_GATE_HYST=<0..20>` igual que `XXL_MK_FULL`:

```
XXL_GATE_HYST=0  -> ventana medida +0.25 dB (sin histéresis: chirria)
XXL_GATE_HYST=3  -> +2.50 dB
XXL_GATE_HYST=5  -> +4.50 dB  (default)
XXL_GATE_HYST=8  -> +7.50 dB  (puerta más perezosa, menos "mordida")
```

(La lectura del sondeo va ~0.5 dB por debajo del valor ajustado: son los pasos de
0.25 dB del barrido, no un error de la ley.)

---

# Sesión 5 (28-nov) — EQ medida contra curvas, DRIVE characterization, presets y puerta

Verdad de campo de esta sesión (última corrida, 29-nov 00:1x):

```
timeout 240 ./build.sh
11/11 probes en verde (filters eq mk dyn_curve dyn_ar link drive route meter gate_hyst gate_mat)
./build/clap_host_test xxl4ke.clap  -> RESULTADO: TODO OK  (70 checks)
```

## 10. EQ '242 contra curvas trazadas (proxy bx_console) — `test/ref/bx242_fit.py`

Método (nuevo): se **trazan pixel a pixel** las curvas públicas del módulo 82E242
(midi-audio-expert.com / Bertom EQ Curve Analyzer sobre brainworx bx_console SSL 4000 E)
y se **ajustan modelos** contra ellas. Calibración de ejes detectando rejillas
(13 horizontales = +24…−20 dB; verticales = rejilla log, px/década ajustados).
Los PNG no van al repo; la herramienta los descarga y saca `fit`/`law`/`shelf`.
**Proxy, no la mesa.** El techo de ganancia sigue mandado por el memorando Rev.4.

### 10.1 Campanas: ley de **pole-Q constante** (`Q_rbj = Q_silk / A`)

| curva trazada | Q_fit | `Q_fit·A` | Q serigrafiada / memo |
|---|---|---|---|
| HMF 1 kHz +6 dB (Q 0.5) | 0.36 | **0.51** | 0.5 ✔ |
| HMF 1 kHz +16 dB (Q 0.5) | 0.20 | **0.50** | 0.5 ✔ |
| LMF 250 Hz −16 dB (Q media) | 0.43 | **1.09** | ~1.1 ✔ |
| HMF 1 kHz −18 dB (Q “sharp”) | 1.52 | **4.35** | memo: Q máx **4.5** ✔ |
| LF bell 100 Hz +19 dB | 0.68 | **2.06** | memo: bell LF **1.7** ~✔ |

Error RMS total: **ley vieja `Q_rbj = Q_silk` 21.56 dB → `Q_rbj = Q_silk/A` 11.59 dB**.
Con la ley vieja el *pole Q* era `A·Q_silk`: la campana **se estrechaba al subir la
ganancia** (+16 dB a Q 0.5 → 1.24 oct de ancho −3 dB; la mesa 2.43).  Mecanismo de la
queja «EQ demasiado agresiva».  Anchos tras el cambio (`probe_eq`, checks `REF …`):

| banda (dial) | ancho −3 dB ref | nosotros (antes) |
|---|---|---|
| HMF Q0.5 +15 | 2.43 oct | **2.62** (antes 1.24) |
| HMF Q0.5 +6 | 3.04 | **3.29** |
| LMF Q1.1 −15 | 1.27 | **1.32** |
| LF bell Q1.7 +15 | 0.74 | **0.89** |
| HF bell Q1.0 +15 | 1.56 | **1.15** |
| HMF Q3.0 −15 | 0.35 (su Q real ≈4.5) | **0.52** |

Techo de campana según Q (memo Rev.4: *«±15 dB (lowest Q) / ±18 dB (highest Q)»*):
`eqBellCeilForQ()` interpola 15 dB en Q 0.5 → 18 dB en Q 3.0, **solo en LMF/HMF**
(Q variable); LF/HF bell con Q fija mantienen ±18.  Comprobado también “por dentro”:
`DSP: HMF Q0.5 +18 pedido -> 15 dB real`.

### 10.2 Estantes: **1er orden** con la esquina en el dial

| curva | ajuste 2º orden (S=1) | ajuste **1er orden** | con la ganancia del dial (±15) |
|---|---|---|---|
| LF shelf 100 Hz +15 | rms 3.13 dB | **rms 0.37** (gain 16.25) | rms 0.86 dB |
| LF shelf 100 Hz −15 | rms 3.12 dB | **rms 0.52** (gain −16.25) | rms 0.94 dB |
| HF shelf 10 kHz +15 | rms 3.41 dB | no casa (rms 13.7) | — |

Hallazgos:

- **Boost y corte comparten las MISMAS esquinas** (la transición cuelga siempre hacia el
  lado contrario de la meseta).  El RBJ clásico espeja también las esquinas → curva falsa.
- Implementado en `setShelf1P()`.  Invariantes nuevas (`probe_eq`): **meseta = ganancia
  pedida ±0.08 dB en todo el dial**, lado lejano 0.00 dB, `|H(dial)|² = (1+A²)/2` exacto,
  y boost/cut espejos.  Consecuencia visible: **fc es ahora la esquina −3 dB** de la
  meseta (antes, con S=1, fc daba media meseta).
- La **curva HF de referencia no es un estante puro**: no casa con el espejo del LF y su
  meseta se aplana arriba — coincide con la etapa **«HF FILTER» T13 (C43 68 n + C44 3n3 +
  doble pote 10 K LIN + conmutador, CIRCUITO §11.2)** que va detrás del EQ.  Trabajo
  futuro modelar T13; mientras, el estante HF es el espejo exacto del LF.
- El ajuste de bx pide **16.2–19.8 dB donde el pote dice 15** (su ley de pote).  Como
  nosotros acotamos a ±15/±18 (memo), la transición sale proporcionalmente más estrecha:
  por eso las tolerancias `REF … shelf` son 2.5 dB (5 dB en HF) y no 1 dB.

### 10.3 Perillas de A/B de la EQ (sin recompilar)

`XXL_EQ_PLAW=0` (ley pole-Q off) · `XXL_EQ_SHELF_1P=0` (estante RBJ 2º orden) ·
`XXL_EQ_SHELF_K=<x>` (esquina = K·frecuencia del dial) · `XXL_EQ_BELL_DB`,
`XXL_EQ_SHELF_DB` (techos) · `XXL_EQ_QGAIN=0` (techo según Q off) · `XXL_EQ_BW=<0..1>`
(ensancha con la ganancia; **sin base en el memorando**, solo oreja).
Con las leyes apagadas los checks `REF …` fallan **a propósito**: es la prueba de que la
ley medida es la otra.

## 11. DRIVE: nivel y perfil armónico medidos (`probe_drive`, secciones G y H)

> **⚠️ Obsoleto desde el 29‑nov**: estas tablas son del modelo `tanh+c2+estante LF`, que hoy
> solo se obtiene con `XXL_DRIVE_MODEL=tanh`. El modelo por defecto (clon del zener del
> 82E149) está medido en **§18**.

Nivel del **fundamental** (seno 100 Hz coherente), entrada fija en dBFS:

| entrada | drive 0 | 0.25 | 0.50 | 0.75 | 1.00 |
|---|---|---|---|---|---|
| −18 dBFS | −18.00 | −17.01 | −16.23 | −15.86 | −15.96 |
| −12 dBFS | −12.00 | −11.63 | −11.89 | −12.83 | −14.11 |
| −6 dBFS | −6.00 | −7.56 | −9.63 | −11.77 | −13.63 |

**A nivel bajo el DRIVE SUBE el nivel** (el estante LF +6 dB·drive antes del clipper
manda, hasta +2.0 dB aquí); **a nivel alto lo BAJA** (comprime el tanh, −7.6 dB a
−6 dBFS).  No es un defecto: es el modelo de “grueso de graves y luego saturación”.  Los
checks: acotado a 3 dB a nivel bajo, caída monótona y > 3 dB a nivel alto.

Perfil armónico (100 Hz, entrada −12 dBFS):

| drive | THD | H2 | H3 | H5 | impares−par |
|---|---|---|---|---|---|
| 0.25 | −27.9 dB | −44.6 | −29.8 | −58.0 | +15.1 |
| 0.50 | −19.4 | −42.9 | −21.3 | −40.6 | +22.5 |
| 0.75 | −13.8 | −49.9 | −16.2 | −29.9 | +35.4 |
| 1.00 | −9.9 | −55.0 | −13.2 | −23.4 | +44.2 |

Lectura: **impares dominantes** (H3 ~22 dB por encima del par a drive 0.5) y **THD 4 % ya
con el pote en 0.25** — para una mesa de línea (THD típico 0.02–0.1 %) el carácter llega
pronto.  Por eso hay perilla de ley: **`XXL_DRIVE_EXP=<1..4>`** (`k = 1 + K·drive^EXP`;
con EXP=2: drive 0.25 → THD −37 dB ≈ 1.4 %, drive 0.5 → −25.8 ≈ 5.1 %).  Defecto 1
(lineal) hasta que el oído elija.  Otras: `XXL_DRIVE_K`, `XXL_DRIVE_C2`, `XXL_DRIVE_LF`,
y **`XXL_DRIVE_MK=<0..14>`** (make-up proporcional al pote, para A/B honesto de nivel;
defecto 0 porque en la mesa la caída de nivel es parte del sonido; el SSL 4K E de software
hace lo contrario — “gain compensation”, ESPEC S9).  Con MK≠0 los checks de nivel fallan
a propósito (suben ~MK dB).

## 12. Presets del host, probados **sin REAPER** (`clap_host_test`, 15 checks nuevos)

Qué se cubre ya (lo que REAPER hace con `.RPP`/`.fxb`):

- `save → load → save` da el **mismo string** (idempotencia: si no, un preset guardado
  dos veces cambiaría de sonido).
- Tag viejo `xxl4ke1`, estado **truncado** y **NaN** en un parámetro → **rechazados**; los
  parámetros siguen finitos y el audio sigue sonando.  (El clamp de rango **no** basta:
  NaN no pasa ninguna comparación y envenena el audio para siempre → `ST_load` rechaza.)
- **Carga en una instancia nueva ANTES de `activate()`** (sr todavía sin saber), activar a
  44.1 k y procesar: **bit-idéntico** a la instancia ajustada parámetro a parámetro
  (`err max = 0.00e+00`, 4 bloques).

Dos **bugs reales** cazados por ese test (estado que no se limpiaba al cargar/cargar
preset, `reset()`):

1. `XxlChannel::hpWet/lpWet` (rampa del crossfade de filtros) quedaba **a medias** → al
   cargar un preset el filtro “crecía” ~2 ms.  Arreglado con `snapWet` en `setCrossovers`.
2. `DriveStage::reset()` no limpiaba la memoria de sus biquads (estante LF + anti-alias a
   tasa OS) → la instancia nueva sonaba **distinta** (`err max` era 1.1e-01 = 11 dB de
   diferencia).  Ahora `shelf/lpA/lpB.reset()`.

Queda pendiente **en vivo**: preset de REAPER (`.fxr`/`fxb`) y reapertura entre sesiones.

## 13. Puerta con material real (`probe_gate_mat`, nuevo)

Mezcla completa (`mix-billie.wav`), `DYN IN` + **GATE**, THR −30 dBFS, RANGE 24 dB:

| EXP RELEASE | tiempo cerrado | GR media cerrado | aperturas/cierres | chirridos (<30 ms) |
|---|---|---|---|---|
| 0.10 s (default anterior) | 12.6 % | 18.7 dB | **148** | **17** |
| 0.20 s | 7.1 % | 17.3 dB | 50 | 7 |
| 0.50 s | 1.8 % | 13.4 dB | 18 | 0 |

En `kicks.wav` y `room-tail.wav`: 1–3 transiciones, 0 chirridos a cualquier REL.  **La
histéresis de 5 dB no es el problema** (probe_gate_hyst): con el pote de RELEASE al
mínimo la puerta **chirría sobre material de mezcla**, y eso es lo más probable de la
queja «suena raro».  **Default de `EXP RELEASE` cambiado 0.1 → 0.2 s** (además es el
default que ya decía ESPEC; el pote sigue cerca de las 7 h: 19 % del recorrido log).
**HOLD no se añade**: la decisión “E pura” de ESPEC lo descarta y el canal E de la mesa
no lo trae (lo traen X-Rack/500 §S11).  Si aun así suena raro con 0.2 s, subirse a
`XXL_GATE_HYST=8` y INCREASE de REL a 0.3–0.5.

---

# Sesión 6 (29-nov) — audición aprobada + el POP del botón BELL

## 14. Audición de la sesión 5 (usuario)

> «A nivel de sonido lo veo todo genial, gran avance en esta sesión.»

Aprobado de oído: la **EQ nueva** (pole‑Q + estante de 1er orden), el **DRIVE** con su ley
actual (`XXL_DRIVE_EXP=1`, sin make‑up) y la **puerta**. Se compró en REAPER 7.84 con la
UMC1820 (había estado apagada → REAPER no abría `hw:UMC1820` y no salía sonido; con la
interfaz encendida, 0 errores ALSA). Helper nuevo para el A/B: **`./ab.sh XXL_VAR=...`**
(relanza REAPER y comprueba `/proc/<pid>/environ`).

**Decisión del usuario revirtiendo la sesión 5**: `EXP RELEASE` vuelve a **0.1 s (pote al
mínimo)** — es el punto de partida de una mezcla normal. La tabla de chirridos de §13 se
queda como **guía** (si en una mezcla concreta la puerta chirría: subir el pote a
0.2–0.5 o `XXL_GATE_HYST=8`), no como default.

## 15. El POP al activar BELL con ganancia alta en graves (`test/probe_eq_pop.cpp`)

**Queja**: con ganancia positiva generosa en GRAVES, activar/desactivar repetidamente el
botón **BELL** produce un pop que hace **saltar la protección antipico de REAPER** (mutea
la pista). En AGUDOS se nota algo pero no llega a saltar.

**Causa**: `refresh()` recalculaba los coeficientes de los 4 biquads de la EQ **al
instante**. Un cambio de coeficientes suelta la energía almacenada en `z1/z2` del filtro.
Solo pasa en la dirección **estante → campana** (el estante LF guarda mucha energía: su
ganancia en DC es la ganancia del pote), que es exactamente «activar BELL». HPF/LPF sí
tenían crossfade de 2 ms; la EQ no tenía ninguno.

**Medido** (ruido rosa determinista, 48 k; referencia = el mayor de los dos regímenes
estacionarios, que es lo que oye el oído y ve el medidor del host). Con
`XXL_EQ_XFADE=0` (comportamiento viejo) vs default (6 ms):

| cambio | antes (sin rampa) | ahora (6 ms) |
|---|---|---|
| LF estante +15 a 116 Hz → activar BELL | **+20.1 dB** | **−0.2 dB** |
| LF estante +18 a 116 Hz → activar BELL | **+19.5 dB** | **0.0 dB** |
| LF estante +15 a 30 Hz → activar BELL | **+28.5 dB** | **−0.4 dB** |
| LF campana +15 → desactivar BELL (shelf) | −0.1 dB | −0.4 dB |
| HF estante +15 a 10 kHz → activar BELL | 0.0 dB (por eso solo «se notaba») | −0.4 dB |
| LMF +18, Q 0.5 → Q 3.0 | 0.0 dB | 0.0 dB |
| HPF 200 → 500 Hz (cutoff en caliente) | 0.0 dB | 0.0 dB |
| LPF 10 k → 5 kHz | 0.0 dB | 0.0 dB |
| DRIVE 0 → 0.75 / 0.75 → 0 | −0.8 dB | −1.6 dB |
| barrido de ganancia LF 0..+15 (arrastrar el pote) | −1.7 dB | −2.5 dB |

**Arreglo** (`XxlChannel`): al cambiar la configuración de cualquier banda se guarda el
juego de biquads **anterior con su estado** (`lfX/lmfX/hmfX/hfX`) y el nuevo arranca **sin
energía almacenada**; los dos caminos se cruzan en `XXL_EQ_XFADE` ms (defecto **6 ms**)
con peso *smoothstep*. La EQ solo cruza si el cambio es **real** (se compara la config
pedida con la aplicada: ganancia, frecuencia, Q, BELL y sr), así que la automatización
suave no dispara rampas inútiles. Con la EQ fuera (`EQ IN` off) la rampa se fuerza a
terminada para que el estado viejo no suelte nada al re‑activar.

**Extra, mismo familia**: el pote de **DRIVE** ahora va con **rampa de 6 ms**
(`XXL_DRIVE_XF`): persigue el valor pedido muestra a muestra y la etapa no sale del camino
hasta que el valor suavizado llega a 0. No era un pop de coeficientes (el tanh no tiene
memoria) pero al apagar el drive se soltaba el estante LF (+4.8 dB de transitorio). Ojo:
gran parte de esa subida de nivel al apagar DRIVE es **legítima** (la saturación comprimía
los picos) — de ahí que la métrica compare contra el mejor de los dos regímenes.

**Tercer bug de la familia (presets)**: `ST_load` hacía `refreshCoeffs()` + `dsp.reset()`,
y el **reset se comía la rampa** que el propio refresh acababa de armar (y tiraba a cero
la energía del camino viejo) → cargar un preset con audio sonando **clickaba**. Ahora
`ST_load` solo refresca la configuración. Consecuencias medidas (`clap_host_test`):

```
preset en caliente (load con audio sonando):  regimen A=3.9092  regimen B=3.7695
    al cargar=3.8062  (-0.2 dB)          <- con la rampa
    al cargar=82.8895 (+26.5 dB)         <- con XXL_EQ_XFADE=0   => FALLO
cross-instancia (load antes de activate): err max = 0.00e+00 (bit-identico)
```

Es decir: **instancia nueva** (REAPER carga el state antes de `activate()`) = config
aplicada directa y determinista, bit‑idéntica a ajustarla a mano; **cambio de preset en
caliente** = cruzado sin golpe. El estado interno (envolventes, memoria de filtros) ya no
se tira al cargar: no forma parte del state y es lo que hace falta para un A/B sin pop.

## 16. DRIVE desigual entre canales L/R (regresión mía, misma sesión 6)

**Queja del usuario**: «funciona bien en el canal izquierdo, pero no en el derecho;
comportamiento desigual entre ambos canales».

**Causa — regresión introducida 20 minutos antes por el arreglo anti‑pop**: la rampa del
pote de DRIVE se llamaba así

```cpp
bool dOn = ch[0].drive.advance(sr) || ch[1].drive.advance(sr);   // MAL
```

`advance()` **tiene efecto secundario** (avanza el valor suavizado del canal y reconfigura
su estante LF/tanh).  El `||` de C++ **corta en corto**: si el canal 0 devolvía `true`, el
canal 1 **no se evaluaba nunca** → su rampa no avanzaba y se quedaba clavado en el valor
anterior del pote.  Por eso el síntoma era "L bien, R no": el canal 0 sí seguía el pote y
el 1 se quedaba como estaba (típicamente sin drive).

**Por qué los probes anteriores no lo veían**: `configure()` fija el valor **sin rampa** la
primera vez (`driveKnown == false`), y las secciones A–H de `probe_drive` configuran **una
sola vez antes de procesar**.  La asimetría solo aparece al mover el pote **con audio
sonando**, que es precisamente lo que se hace al mezclar.  Lección: un probe que configura
y luego procesa no cubre el caso de automatación en caliente.

**Arreglo**: llamar a los dos `advance()` **sin cortocircuitar** (`dOn0`, `dOn1`) y
comprobar después `dOn = dOn0 || dOn1`.  Comentario en el código prohibiendo la forma
corta.  Comprobado además que no hay ningún otro `||`/`&&` con llamadas de efecto
secundario en `dsp.h`.

**Medido** (sección I nueva en `probe_drive`, misma señal en L y R, pote movido en
caliente, diferencia `max|L−R|` tras asentar 172 ms):

| pote pedido (de uno al siguiente) | con el bug | arreglado |
|---|---|---|
| 0 → 0.75 | 0.27 | **0.00** |
| 0.75 → 0.40 | 0.18 | **0.00** |
| 0.40 → 1.00 | 0.31 | **0.00** |
| 1.00 → 0.20 | 0.25 | **0.00** |
| 0.20 → 0.00 | 0.04 | **0.00** |
| 0 → 0.90 | 0.30 | **0.00** |

Y con el pote subido en caliente (0 → 0.90 sonando), el tercer armónico medido por
Goertzel con la misma señal: **H3(L) = H3(R) = −13.79 dB** (antes el canal derecho no
llegaba a saturar).  Añadidos también dos checks de invariantes: el drive **no mezcla
canales** (R en silencio sigue dando exactamente 0 con el drive puesto) y la simetría
bit‑a‑bit L=R para cualquier sucesión de potes.

## 17. CLICKS de los BOTONES (fase, EQ IN, TO INPUT, DYN IN, POWER) — `test/probe_toggles.cpp`

**Queja del usuario (sesión 6)**: al activar/desactivar repetidamente el botón de
**inversión de polaridad/fase** con una senoide sonando se oye un CLICK.

**Diagnóstico**: la inversión se aplicaba como `if (invert) g = -g` — girar el signo **en
mitad de un ciclo** = salto de hasta 2× la amplitud instantánea.  Al medir toda la familia
de botones resultó que **no era el único**: cualquier etapa que entra o sale del camino de
audio de golpe hace lo mismo.

**Métrica**: un click es un **salto entre muestras consecutivas**, no un pico.  Se compara
el salto máximo en la ventana del cambio con el **slew natural** de la señal en régimen
estacionario (senoide 100 Hz continua; se excluyen los bloques de arranque: filtros
entrando, comp atacando y DC‑blocker asentando no son clicks).

| botón / cambio | antes (duro) | ahora (cruzado 6 ms) |
|---|---|---|
| **POLARIDAD off → on** | **+40.1 dB** | **−4.6 dB** |
| **POLARIDAD on → off** | **+40.1 dB** | **−4.6 dB** |
| EQ IN on → off (estante LF +15) | +31.0 dB | +1.7 dB |
| EQ IN off → on | +2.7 dB | −3.8 dB |
| DYN IN on → off (con make‑up) | +14.1 dB | −0.6 dB |
| DYN IN off → on | +8.3 dB | +1.2 dB |
| TO INPUT off → on (filtros cambian de sitio) | **+44.0 dB** | **−1.5 dB** |
| TO INPUT on → off | +33.8 dB | −2.6 dB |
| EQ AL SC (la EQ sale del audio) | +31.0 dB | +1.7 dB |
| FLT AL SC (los filtros salen del audio) | +44.0 dB | −4.5 dB |
| **POWER off (bypass)** | **+37.6 dB** | **−4.1 dB** |
| **POWER on** | **+21.0 dB** | **0.0 dB** |
| DRIVE 0 → 0.9 (pote subido en caliente) | +10.9 dB | +1.5 dB |
| GATE ↔ EXPANDER, PRE DYN, DYN TO | −0.0 dB | −0.0 dB (no hacían click) |

Reproducibles con `XXL_POL_XFADE=0 XXL_EQ_XFADE=0 XXL_FLT_XFADE=0 XXL_DYN_XFADE=0
XXL_DRIVE_XF=0` (comportamiento viejo: la tabla de la izquierda; `probe_toggles` da 12
FALLO y el `clap_host_test`, 2).

**Arreglos** (regla general: *ninguna etapa entra o sale del camino de audio de golpe*):

1. **Polaridad** con rampa por muestra (`XxlChannel::stepPolarity`, `XXL_POL_XFADE`, 6 ms)
   — el signo cruza por 0 (un duck de 6 ms, inaudible).  La usa también el camino bypass de
   POWER vía `XxlDSP::stepPolarity/polGain`.
2. **EQ dentro/fuera del audio** (`eqMix`): la mezcla dry↔EQ cruza en `XXL_EQ_XFADE` y la
   EQ **sigue corriendo** mientras la mezcla no está a 0, así que su estado queda vivo en
   los dos sentidos (antes, al volver a meterla, venía con el estado congelado).
   La EQ se aplica en **un único sitio por muestra** (`eqSite`) para no avanzar su estado
   dos veces.
3. **Filtros con sitio propio** (`fltRoute`, `XXL_FLT_XFADE`): `fltSite` (normal / TO INPUT)
   + presencia `fltW`.  Cambiar de sitio = **salida cruzada en el sitio viejo** y, al llegar
   a 0, **entrada cruzada en el nuevo**, limpiando la memoria de los filtros al mudarse
   (nada de filtrar dos veces ni de soltar memoria vieja).  `FLT AL SC` usa la misma salida
   cruzada.
4. **Dinámica** (`stepDynW`, `XXL_DYN_XFADE`): la GR y el **make‑up** se van cruzando; la
   ganancia se aplica **fuera del `if (act)`** con la **GR retenida** (`grHeld0/1`), que es
   lo que faltaba — mientras la ganancia vivía dentro del `if (act)`, quitar `DYN IN` la
   hacía desaparecer de golpe (+14.1 dB).  En `DYN TO = KEY` la presencia objetivo es 0
   (la dinámica no va al audio) y la que hubiera se va cruzando.
5. **POWER/bypass** (`pwrWet` en `plugin.cpp`): las dos salidas —procesado y bypass
   puro (fader + polaridad)— se cruzan en 6 ms; durante la transición se corre el DSP y se
   guarda la señal cruda para el camino bypass.
6. **DRIVE**: al entrar se **ceba `xPrev`** con la muestra actual (el interpolador ×4
   arrancaba desde 0) y la **presencia** de la etapa cruza (`drivePresence`) → el pote
   subido desde 0 con la pista sonando deja de saltar (+10.9 → +1.5 dB).

**Arranque determinista**: `XxlDSP::reset()` arma `snapRoute`, y el siguiente `refresh()`
**fija** ruteo/presencias (`fltSite/fltW/eqAudW/driveW/dynW`) **sin rampa** — en el arranque
no hay señal que cruzar y los probes miden la respuesta desde el primer bloque.  Una
instancia nueva sigue siendo bit‑idéntica a una ajustada a mano (`err max = 0.00e+00` en
`clap_host_test`).

---

## 18. DRIVE nuevo = **clon del zener 6V8 del 82E149** (29‑nov, sustituye al tanh de §11)

Petición del usuario: el shaper tanh+c2+estante LF "no acaba de convencer". El dato de campo
ya estaba en `CIRCUITO.md` §11.4 (`ssl_82E149.pdf`, previo activo de línea): **par de zener
D1–D4 6V8 en antiparalelo tras R15/R16 15 K → recorte duro SIMÉTRICO ~±6.8 V**. Se modela
ese limitador shunt con su ley física y pasa a ser el **modelo por defecto** (`src/dsp.h`,
`DriveStage::zenerLaw`):

```
u = x * g              g = 10^(ZG*drive/20)          ZG = 24 dB (recorrido del LINE TRIM)
|u| <= k               v = |u|                       el par no conduce: paso EXACTO
|u| >  k               v = k + w*ln(1 + (|u|-k)/w)   V(zener) ~ ln(I); el exceso cae en 15K
y = v / g   (mapa `norm`, defecto)   |   y = zcal*v  (mapa `phys`, circuito crudo)
```

Codo `k = 0.70` (`XXL_DRIVE_ZK`), pendiente `w = 0.10` (`XXL_DRIVE_ZW`). **Sin estante LF y
sin `c2`**: en el 82E149 no existen (el peso en graves era del trafo MIC, 82E01). El modelo
viejo queda a un `XXL_DRIVE_MODEL=tanh`.

### 18.1 Comparativa medida (`probe_drive` H, seno 100 Hz, entrada −12 dBFS)

| pote | **ZENER** THD | H2 | H3 | H5 | impares‑par | RMS | **TANH** THD | H2 | H3 | H5 | RMS |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 0.25 | **−264** (no recorta) | −269 | −274 | — | — | −15.04 | −27.9 | −44.6 | −29.8 | −58.0 | −14.64 |
| 0.50 | −21.1 | −272 | −23.8 | −33.8 | +∞ | −15.85 | −19.4 | −42.9 | −21.3 | −40.6 | −14.86 |
| 0.75 | −11.4 | −275 | −13.8 | −24.6 | +∞ | −19.70 | −13.8 | −49.9 | −16.2 | −29.9 | −15.73 |
| 1.00 | **−6.9** (20 %) | −280 | **−11.7** | **−18.1** | +∞ | −24.51 | −9.9 | −55.0 | −13.2 | −23.4 | −16.89 |

- **El 2.º armónico desaparece** (−277 dB = ruido numérico): el par es simétrico. El tanh
  tenía H2 a −55 dB por el término `c2`.
- El zener es **más sucio arriba** (THD 20 % vs 10 % al pote a tope) y con 5.º armónico
  fuerte (−18 dB vs −23 dB): perfil *square‑up*, filo en vez de "fuzz".
- **El tercio inferior del pote apenas hace nada**: el umbral es `20·log10(k/g)`; con
  −12 dBFS de entrada el recorte empieza hacia **pote 0.37** (umbral −12 dBFS). Es el
  comportamiento del circuito: hay que **meterle señal** (o subir TRIM, que va delante).

### 18.2 Nivel del fundamental (seno 100 Hz, mapa `norm` defecto)

| entrada | drive 0 | 0.25 | 0.50 | 0.75 | 1.00 |
|---|---|---|---|---|---|
| −18 dBFS | −18.00 | −18.03 | −18.03 | −18.86 | **−22.89** |
| −12 dBFS | −12.00 | −12.03 | −12.86 | −16.89 | **−21.87** |
| −6 dBFS  | −6.00  | −6.86  | −10.89 | −15.87 | **−21.16** |

Caída **monótona** (el limitador se come el fundamental y mueve la energía a los armónicos);
es mayor que con el tanh. Para A/B por oído sin que baje el nivel: `XXL_DRIVE_MK=10`.
Con el mapa `phys` la tabla se invierte (el pote **sube** el nivel hasta el techo del zener):
−18 → −0.5 dBFS, −12 → +0.5, −6 → +1.2 dBFS.

### 18.3 Techo y umbral (seno 100 Hz a 0 dBFS, mapa `norm`)

| pote | k | peak | RMS |
|---|---|---|---|
| 0.25 | 2.0 | −6.2 dBFS | −7.7 |
| 0.50 | 3.2 | −11.4 | −12.5 |
| 0.75 | 5.0 | −16.8 | −17.7 |
| 1.00 | 15.8 | **−22.2** | −23.0 |

**Umbral duro**: con el pote a tope el umbral queda a **−27.1 dBFS**; por debajo no hay
distorsión (THD medida **< −239 dB** a −40 dBFS; el tanh daba THD en cualquier nivel).

### 18.4 Alias y techo en banda (lo que limita es el filtro, no el OS)

Caso peor medido: **10 kHz a 0 dBFS, pote a tope** → el 3.º armónico (30 kHz) pliega al
diezmar a 48 kHz y aparece en 18 kHz:

| config | alias peor (rel H1) | resp. en banda 5 k / 10 k / 15 k / 20 k |
|---|---|---|
| OS×4 LP×2 (defecto) | **−25.8 dB @18 kHz** (≈ −46 dBFS abs.) | −0.3 / −1.6 / −4.8 / −10.0 dB |
| OS×8 LP×2 | −24.8 dB (igual, 2× CPU) | igual |
| OS×4 LP×3 | −34.4 dB | −0.4 / −2.0 / −6.5 / −14.4 |
| OS×4 LP×4 | −31.7…−34.3 dB | −0.4 / −2.1 / −7.2 / −17.3 |

Lección: **subir el OS no arregla el alias** (la transición 20→24 kHz es de 0.26 octava; eso
solo lo arregla un filtro elíptico o tasas altas). El color en banda (−1.6 dB a 10 kHz,
−4.8 a 15 kHz) viene de la **interpolación lineal** (sinc²) + los LP de 20 kHz, y es **el
mismo en los dos modelos**.

### 18.5 Perillas del DRIVE (sin recompilar)

| variable | qué hace | defecto |
|---|---|---|
| `XXL_DRIVE_MODEL` | `zener` (clon 82E149) o `tanh` (modelo viejo) | `zener` |
| `XXL_DRIVE_ZK` | codo del zener (fracción del umbral) | 0.70 |
| `XXL_DRIVE_ZW` | pendiente logarítmica post‑codo (0.005 ≈ limitador ideal) | 0.10 |
| `XXL_DRIVE_ZG` | cuánto se empuja el previo con el pote a tope (dB) | 24 |
| `XXL_DRIVE_MAP` | `norm` (pote = cantidad de recorte) o `phys` (circuito crudo) | `norm` |
| `XXL_DRIVE_MK` | make‑up proporcional al pote (dB al pote a tope) | 0 |
| `XXL_DRIVE_OS` / `XXL_DRIVE_LP` | sobre‑muestreo interno / nº de stages del LP de 20 kHz | 4 / 2 |
| `XXL_DRIVE_EXP` / `XXL_DRIVE_LF` / `XXL_DRIVE_C2` | ley del pote / estante LF / asimetría (solo tanh o experimentos) | 1 / 0 / 0 |
| `XXL_DRIVE_XF` | rampa anti‑click del pote (ms) | 6 |

### 18.6 Tests

`probe_drive` ahora es **consciente del modelo** (mismos source para las dos leyes): sección B
(H2 < −80 dB en el zener), C (recorte **sin sesgo LF**), F (ganancia de señal pequeña = 0 dB
en `norm`; = ganancia del previo en `phys`), G (caída monótona en `norm` / techo ~0 dBFS en
`phys`), J nueva (**umbral duro**: THD < −100 dB bajo el umbral, > −20 dB sobre él, salto
> 60 dB). `probe_meter` comprueba el techo según el modelo (−21 / 0 / −11 dBFS).
Verde en las **cuatro** combinaciones (`zener+norm` defecto, `zener+phys`, `tanh`, `tanh+phys`);
`XXL_DRIVE_LP` y `XXL_DRIVE_OS` probadas arriba.

**Decisión del usuario (29‑nov, aprobada por escucha): se deja como está** — modelo `zener`
con mapa `norm` y `MK=0`. Es decir: el pote = cantidad de recorte, ganancia de señal pequeña
unity, y **la caída de nivel forma parte del sonido** (coherente con la decisión de no hacer
"gain compensation" del plugin SSL, ESPEC S9). `phys`, `MK`, `ZG`, `ZW`, `LP` y `OS` quedan
documentados arriba como knobs de A/B, no como defaults.

---

## 19. Tiempo de ATAQUE del compresor, medido (`test/probe_atk.cpp`, 29‑nov)

Petición del usuario («mide el ataque, lento y rápido»). Se mide la **GR muestra a muestra**
del bloque `Dyn` aislado y se coteja con el paso **end‑to‑end** por `XxlDSP::process()`
(GR por bloques de 16 muestras = 0,33 ms). Señal: seno 1 kHz, umbral −30 dBFS, estado previo
−50 dBFS, RATIO 4, RELEASE 0,5 s.

Métricas (sin suponer modelo): `t10/t50/t90` = ms desde el escalón hasta el 10/50/90 % de la
**GR final**; `tau` = regresión de `ln(1 − GR/GRfinal)` en el tramo 20…95 % de la subida
(constante dominante real); `retardo` = máx(del objetivo instantáneo − GR), con el objetivo
calculado replicando el detector.

### 19.1 Escalón brusco de +20 dB sobre el umbral

| modo | GR final | t10 | t50 | t90 | **tau dominante** | retardo máx | recupera |
|---|---|---|---|---|---|---|---|
| **FAST** | 15,02 dB | 1,08 ms | 4,40 ms | **14,46 ms** | **6,56 ms** | 6,4 dB | 11,5 ms |
| **AUTO (lento)** | 15,02 dB | 1,31 ms | 16,52 ms | **63,94 ms** | **29,50 ms** | 7,98 dB | 75,9 ms |

End‑to‑end por el plugin: FAST t90 = 14,67 ms, AUTO t90 = 61,67 ms → coincide con el bloque
aislado (±2 ms).

### 19.2 Tamaño del escalón (aquí está el hallazgo)

| paso sobre el umbral | tau FAST | tau AUTO | t90 FAST | t90 AUTO |
|---|---|---|---|---|
| +6 dB | 9,15 ms | **30,18 ms** | 24,6 ms | 77,4 ms |
| +10 dB | 8,15 ms | 29,84 ms | 19,9 ms | 72,0 ms |
| +20 dB | 6,56 ms | 29,50 ms | 14,5 ms | 63,9 ms |
| +30 dB | 5,58 ms | **29,19 ms** | 12,0 ms | 60,0 ms |

- **FAST**: tau 5,6…9,2 ms (no es fija en la práctica: depende de lo grande que sea el paso,
  porque la cola la marca el detector).
- **AUTO**: 29,2…30,2 ms **sea cual sea el frente** → la ley *program‑dependent* (ESPEC §7,
  `tauA = 30 − 27·min(s/3,1)`) **casi nunca se activa**. Causa (leída en `Dyn::update`): `s` se
  calcula como `(level − levelPrev)·sr/1000`, o sea la pendiente de la **salida del propio
  detector RMS de 10 ms**, no la del frente de onda. Ese frente ya está suavizado: da >3 dB/ms
  solo durante ~1 ms al principio y decae a 0 → `tauA` sube al techo de 30 ms y se queda ahí.
  Diferencia medida entre paso suave y bruto: **1,0 ms** (la ley promise 27 ms).

### 19.3 Frentes lentos (nivel subiendo en rampa)

| rampa | tau FAST | tau AUTO | retardo FAST | retardo AUTO | AUTO recupera |
|---|---|---|---|---|---|
| 5 ms (≈4 dB/ms) | 6,59 | 29,52 | 6,16 dB | 7,84 dB | 79,9 ms |
| 20 ms | 6,96 | 29,61 | 4,04 dB | 7,07 dB | 91,4 ms |
| 60 ms | 10,32 | 29,69 | 1,56 dB | 7,40 dB | 129,4 ms |

### 19.4 Lo que significa (lectura)

- **El "3 ms" de la ficha es la constante del integrador, no el tiempo que tarda la GR.** Con
  el detector RMS de 10 ms delante, lo que se oye en FAST es: mitad de la GR en **4,4 ms** y
  90 % en **14,5 ms**.
- **AUTO hoy = 30 ms fijos** (t90 ≈ 64 ms). No "3…30 ms según el programa" como dice la spec.
- El RATIO cambia la profundidad pero **no** la constante (tau 6,56 ms con R 2, 4 y 10) ✔.
- La batería bloquea estos números (`CHECK`) y grita las desviaciones de spec como
  `AVISO` (3 avisos hoy), así que una regresión se pilla pero la deuda de diseño queda visible.

### 19.5 Opciones abiertas (decisión del usuario, no tocado)

1. **Parche mínimo**: que `s` se mida sobre un detector rápido del frente (p. ej. el RMS de
   1 ms que ya usa la puerta, o `|x|` suavizado 1 ms), no sobre el de 10 ms → entonces la ley
   3…30 ms sí abriría. Coste: una línea en `Dyn::update` + volver a medir `probe_atk`.
2. **Recalibrar la ley**: mantener el detector de 10 ms y cambiar el mapeo (p. ej. techo 10 ms
   en vez de 30, umbral de pendiente 30 dB/ms en vez de 3) para que el AUTO caiga en el rango
   medible 5…30 ms.
3. **Dejarlo** y corregir solo la documentación/etiqueta: "AUTO ≈ 30 ms, FAST ≈ 6,5 ms
   (t90 14 ms)". Si el usuario oye el compresor "lento/perezoso" respecto a una SSL real, esto
   es lo que está oyendo.

---

## 20. ATAQUE del compresor corregido a la spec real (29‑nov, F5.9) — `probe_atk`

### 20.1 Qué decía la fuente (y qué estábamos haciendo mal)

- **S6 (consola)**: *"programme controlled (3 ms–30 ms)… a steep wavefront is met with a
  correspondingly fast attack; attack time decreases to meet gentler level changes"*.
- **S2/S3/S4/S5/S9**: **FAST = 3 ms por 20 dB de GR**; el rack/Revival normal = 30 ms por 20 dB
  fijo, y el program‑dependent de la mesa se recupera con el link **LK1 "Auto Attack"** (S5).
- **CIRCUITO §11.3**: C5 3µ3 se carga por **R19 300R (FAST)** o **R22 1K (SLOW)**, y en AUTO
  **T4 BC212 inyecta una corriente proporcional a la pendiente** → *seguidor de pendiente*, no τ fijo.
- Fíjate en la forma de cifrarlo: SSL da **tiempo por bloque de 20 dB de GR** (en el gate dice
  literalmente *"a controlled **linear** attack time of 1.5 ms per 40 dB"*). O sea: **rampa
  lineal en dB**, no constante de tiempo exponencial.

El modelo viejo (CALIBRACIÓN §19) usaba **un polo exponencial** y además tomaba la pendiente de
la **salida del detector RMS de 10 ms**, que decae a ~0 en 1 ms → el AUTO se clavaba en el techo
de 30 ms (solo 1 ms de diferencia entre un frente suave y uno brutal).

### 20.2 Implementación nueva (`src/dsp.h`, `Dyn::update`)

```
seguidor:  envolvente RMS RAPIDA (tau XXL_ATK_DET = 1 ms) y pendiente sobre VENTANA de 1 ms
           s = (levelF(t) - levelF(t-1ms)) / 1ms        en dB/ms, solo subidas, suavizada 1 ms
rampa:     rateA = 20/30 dB/ms .. 20/3 dB/ms  segun  t = (s - SLO)/(SHI - SLO)   [0..1]
           FAST  = 20/3 dB/ms fijo
           grC += rateA·1000/sr   (se para al tocar el objetivo)      <- RAMPA LINEAL en dB
release:   sigue exponencial (0,1–4 s), como la descarga del circuito  <- sin tocar
```
`XXL_ATK_SLO = 2 dB/ms` (frente suave → 30 ms) y `XXL_ATK_SHI = 20 dB/ms` (frente empinado → 3 ms).
**`XXL_ATK_LIN=0`** recupera la ley vieja para A/B; `XXL_ATK_FAST_MS`, `XXL_ATK_SLOW_MS`,
`XXL_ATK_DET`, `XXL_ATK_SLO`, `XXL_ATK_SHI` son regulables sin recompilar.

### 20.3 Medido (sonde 1 kHz, umbral −30 dBFS, RATIO 4, RELEASE 0,5 s)

Escalón brusco de **+20 dB** sobre el umbral:

| modo | 10 % | 50 % | 90 % | **tasa aplicada** | **ms por 20 dB** | retardo |
|---|---|---|---|---|---|---|
| **FAST nuevo** | 0,35 ms | 1,25 ms | **9,88 ms** | 6,40 dB/ms | **3,12 ms** ✔ spec 3 ms | 3,27 dB |
| **AUTO nuevo** | 0,62 ms | 1,54 ms | **9,88 ms** | 6,40 dB/ms | **3,12 ms** ✔ | 4,45 dB |
| FAST viejo | 1,08 | 4,40 | 14,46 | 1,99 dB/ms | 10,04 ms ✘ | 6,40 dB |
| AUTO viejo | 1,31 | 16,52 | 63,94 | 1,40 dB/ms | 14,27 ms ✘ | 7,98 dB |

Ley program‑dependent — salida **asentada** en umbral+2 y subiendo +20 dB (RATIO 10 para que la
demanda sea más empinada que la rampa y el ataque sea el cuello):

| frente (subida de +20 dB en…) | tasa AUTO | **ms/20 dB** | AUTO t90 |
|---|---|---|---|
| 1 ms | 5,68 dB/ms | **3,52** | 9,9 ms |
| 2 ms | 5,57 | 3,59 | 10,8 |
| 5 ms | 4,45 | 4,50 | 13,3 |
| 10 ms | 1,69 | **11,85** | 17,3 |
| 20 ms | 0,86 | **23,26** | 25,8 |

→ barre **3,5 → 23 ms por 20 dB** según la empinadura (spec 3…30 ms), monótono, sin pasarse del
techo rápido ni bajar del suelo lento. Antes: 30 ms clavados con cualquier frente.

### 20.4 Lo que NO se puede arreglar (y no hace falta)

El **90 %** de la GR sigue tardando ~10 ms incluso en FAST: eso lo pone el **detector RMS de
10 ms** (average responding: AD536J + R7 36 K + C en la mesa real), que va **delante** del VCA.
La cifra de 3 ms de SSL es la **red de carga** del VCA, no el tiempo total de respuesta; la sonda
lo deja como `AVISO` informativo. Bajar el detector de 10 ms cambiaría la **sensibilidad/ley de
nivel** del compresor (y los targets de `probe_dyn_curve`/`mk`), así que queda como está.

### 20.5 Tests

`probe_atk` (nuevo) + `probe_dyn_ar` actualizado (el 63 % en FAST pasa de 8–16 ms a **5–10 ms**,
medido 7,62). Batería completa: **14/14 probes + `clap_host_test` TODO OK** con la ley nueva, y
`XXL_ATK_LIN=0` reproduce la vieja (FAST t90 14,46 / AUTO 63,94) — o sea los tests siguen
midiendo de verdad.

---

## 21. ATAQUE del GATE/EXPANDER medido contra la spec + matiz de histéresis (29‑nov, F5.10) — `probe_gate_atk`

### 21.1 Spec (S2/S3/S4/S5, S9; CIRCUITO §11.1/§11.5)

- *"a controlled **LINEAR** attack time of **1.5 ms per 40 dB**"* → **26,67 dB/ms**.
- Botón **FAST**: *"**100 µs per 40 dB**"* → **400 dB/ms**.
- El ataque del gate es el **tiempo de apertura** (recuperación) al cruzar el umbral (S4).
- Histéresis: *"For any given **'open'** setting, the Exp/Gate will have a **lower 'close'
  threshold**.  The hysteresis value is increased as the Threshold is lowered"* (S2/S3/S5).

### 21.2 Medido (`probe_gate_atk`; gate ∞:1, RANGE 40 dB, pote −20 dBFS, burst 1 kHz, RELEASE 0,2 s)

| caso | lag (detección) | **tasa de la rampa** | **t_rampa** (lo que cifra SSL) | t_abre total |
|---|---|---|---|---|
| **normal** | 0,19 ms | **26,67 dB/ms** | **1,458 ms** ✔ spec 1,5 ms | **1,65 ms** |
| **FAST** | 0,08 ms | **400,00 dB/ms** | **0,083 ms** ✔ spec 100 µs | **0,167 ms** |

Rampa con RANGE 10/20/40 dB: tasa **constante** 26,67 dB/ms y tiempo **proporcional** al RANGE
(0,354 / 0,729 / 1,458 ms) — exactamente "por 40 dB", no "por RANGE" ✔.
Expander 2:1 usa la misma rampa (a pote−5 dBFS → GR final 2,33 dB ✔).
End‑to‑end por el plugin (bloques de 8 muestras = 0,167 ms): 1,33 ms normal, 0,33 ms FAST.

**Veredicto: la ley del gate ya estaba bien** (a diferencia del compresor, que había que
reescribirla). El tiempo *percibido* (1,65 ms / 0,17 ms) es rampa + **detector propio de 1 ms /
0,1 ms** (CALIBRACIÓN §8), igual que en la mesa, donde la detección va delante del VCA.

Detalle de medida que hay que respetar: el pre‑asentado tiene que dar **~3 τ del polo de cierre**
(0,2 s → 0,6 s) o la GR no llega a RANGE y la rampa sale falsamente corta (así salió 0,94 ms la
primera vez).

### 21.3 Desvío encontrado: hacia dónde mira la histéresis

En el modo implementado (aprobado a oído en sesión 5‑6) el pote funciona como umbral de **cierre**
y hay que superar **pote + histéresis** para abrir. La spec dice al revés: el pote es el umbral de
**apertura** y el cierre queda en **pote − histéresis**. El ancho de la ventana (≈5 dB, creciente
al bajar el pote, `gateHystDb`) es el mismo; lo que cambia es la **sensibilidad** (la spec abre
 unos dB antes).

**ADOPTADO COMO DEFECTO el 29‑nov por decisión del usuario** (`gateSpec()` = 1). El modo viejo,
que fue el aprobado a oído en sesión 5‑6, queda como A/B con **`XXL_GATE_SPEC=0`**.

| XXL_GATE_SPEC | burst pote+2 | burst pote+8 | a pote−2 (abierto antes) |
|---|---|---|---|
| **1 (defecto, spec)** | **abre** | abre | **sigue abierta** (GR 0 dB) hasta pote−hyst |
| 0 (viejo) | cierra | abre | cierra (GR 39,9 dB) |

Medida de la ventana con el defecto nuevo (`probe_gate_hyst`, pote −24 dBFS): **abre en el propio
pote** (−24,25 con paso de barrido de 0,25 dB) y **cierra en pote − 5 dB** (−28,75); ventana 4,5 dB
y 0 oscilaciones en 2 s con nivel fijo dentro de la ventana.

Consecuencia con material real (`probe_gate_mat`, kicks/…): la puerta se cierra **menos** (a
RELEASE 0,2 s: 4,4 % cerrada / GR media 16,8 dB, frente a 7,1 % / 17,3 dB en el modo viejo) y en
ese paso **desaparecen los chirridos** (0 frente a 7 en ventana de 30 ms). No hay falsos triggers
en ninguno de los dos modos.

`probe_gate_hyst` y `probe_dyn_ar` son **conscientes del modo** (la ventana de 5 dB se verifica
igual; lo que cambia es dónde caen los dos umbrales) — batería **15/15 verde con el knob a 1 (sin
env) y también con 0**. `probe_gate_atk` además comprueba que **sin variable de entorno** cae en
la semántica spec (protege el cambio de defecto).

---

## 22. FAST del compresor: la **balística del detector** tapaba los 3 ms (29‑nov, F5.11)

### 22.1 El síntoma y la causa

El usuario oye el **FAST demasiado lento** y, con compresión agresiva, **NORMAL y FAST suenan
igual**. Medido antes de tocar nada (`probe_atk` §A): **FAST t90 = 9,88 ms y AUTO t90 = 9,88 ms**
— idénticos. La rampa sí iba a 3 ms/20 dB; lo que faltaba era que **la demanda llegara tarde**:
el detector RMS (`kRms`) estaba **hardcodeado a 10 ms** y es el que alimenta la ley. Con 10 ms de
media, antes de ~5 ms el objetivo de GR todavía no existe, y una rampa de 6,67 dB/ms no puede
recuperar ese retardo.

### 22.2 Qué dice el circuito (y qué era supuesto nuestro)

- **Esquema 82E10 (CIRCUITO §11.3)**: hay **UN solo detector** (AD536J true‑RMS) antes de la red
  de ataque; el conmutador ATTACK (pin 21) **solo** cambia la carga de C5 (R19 300R FAST /
  R22 1K SLOW / T4 AUTO). O sea: **en la mesa el FAST comparte el detector** — no existe un
  "detector rápido" para FAST como sí lo hay en la puerta (que ahí la spec de 100 µs lo exige).
- **Pero la balística no está trazada**: lo que dice el dibujo es *"R7 36K + C2 3n3 fijan la
  balística del AD536"*, y el **datasheet del AD536A** fija la regla: la media la pone solo el
  condensador CAV, **"time constant = 25 ms per µF"**. Con 3n3 serían **0,08 ms** (improbable como
  CAV: será una capacidad de compensación, y la CAV real no es legible a esta resolución).
  **Los 10 ms que usábamos eran suposición nuestra**, nunca un valor sacado del esquema.
  Para 1 ms de balística haría falta CAV ≈ 40 nF; para 10 ms, ≈ 0,4 µF.
- Spec de la mesa (SSL 500‑Series E Dynamics, ficha): *"Attack **30 ms for 20 dB gain reduction;
  3 ms with FAST ATT**"*. El 3 ms es una cifra **total percibida**, no "de red de carga" — así
  que una media de 10 ms delante la incumple en la práctica.

### 22.3 Experimento: `XXL_CMP_DET_FAST` (solo con el botón FAST; `XXL_CMP_DET` para el global)

`probe_atk` §G, escalón brusco +20 dB sobre el umbral, RATIO 4 (la **GR final no cambia** en
ningún caso: 15,03 dB — la ley en régimen permanente es la misma, solo cambia *cuándo* llega):

| balística con FAST | **FAST t90** | FAST ms/20 dB | FAST retardo | AUTO t90 (sin tocar) |
|---|---|---|---|---|
| **10 ms (defecto actual)** | **9,88 ms** | 3,12 | 3,27 dB | 9,88 ms |
| 4 ms | 4,21 ms | 3,12 | 3,02 | 9,88 |
| 2 ms | 2,21 ms | 3,12 | 2,88 | 9,88 |
| **1 ms** | **2,10 ms** | 3,12 | 2,74 | 9,88 |
| 0,3 ms | 2,15 ms | 3,12 | 2,60 | 9,88 |

A 1 ms el FAST ya está **limitado por la rampa** (de 0,3 a 1 ms no mejora: 2,15 → 2,10 ms) — que
es exactamente lo que significa "3 ms por 20 dB". **El NORMAL conserva sus 10 ms** (el modo
"average responding" de la mesa no se toca). El retardo máximo ~2,7 dB es el déficit propio de una
rampa de 6,67 dB/ms ante un escalón, no un fallo.

End‑to‑end por el plugin (bloques de 16 muestras): con `XXL_CMP_DET_FAST=1` la GR llega al 90 %
en **~2,2 ms** (antes 10 ms), con la misma GR final 15,03 dB.

### 22.4 Efecto secundario honesto

Acortar el detector **no cambia la ley en régimen permanente** pero sí en señales moduladas: con
`XXL_CMP_DET_FAST=1` la GR media sube ~2 dB en material con cresta (por eso `probe_route` informa
en vez de fallar esos chequeos de nivel bajo el knob). Con `XXL_CMP_DET` (global) se desplazan
también los targets de `dyn_curve`/`dyn_ar`/`route`: ese es un botón de experimento, la batería
está anclada en el defecto.

### 22.5 `probe_fast` — el botón FAST verificado **por el `.clap` de verdad** (29‑nov)

Como el usuario seguía oyendo "casi igual", se montó un sondeo que **no usa el DSP interno**:
`dlopen` del `build/xxl4ke.clap` (el mismo camino que REAPER), params metidos por **eventos de
CLAP** (`clap.params` de este plugin no trae `set_value`; el botón F.ATK de la GUI mueve el mismo
param 9) y **se mide la SALIDA**, no el GR interno. Se lee de vuelta el param por la extensión.

Escalón −45 → 0 dBFS (umbral −20, RATIO 8, RELEASE 0,5 s, bloques de 64):

| modo | nivel final de salida | **t_clamp** (salida dentro de +1 dB del régimen) |
|---|---|---|
| NORMAL (sin env) | −15,53 dBFS | **16,00 ms** |
| NORMAL con `det_fast=0` | −15,53 | 16,00 ms (el knob no afecta al NORMAL ✔) |
| FAST con `det_fast=0` (balística larga) | −15,53 | **16,00 ms** ← FAST ≡ NORMAL: la queja oída, medida |
| FAST con `det_fast=4 ms` | −15,57 | 6,67 ms |
| **FAST con `det_fast=1 ms`** | −15,79 | **2,67 ms** |
| **FAST sin env (DEFECTO nuevo)** | −15,79 | **2,67 ms** ✔ equivale a 1 ms |

`kicks.wav` por el plugin (reducción de **pico**, cuanto se come el golpe):

| modo | pico de entrada | pico de salida | **reducción** | RMS salida |
|---|---|---|---|---|
| NORMAL (defecto) | 0,00 dBFS | −2,90 dBFS | **−2,90 dB** | −24,83 dB |
| FAST con `det_fast=0` | 0,00 | −2,90 | −2,90 dB (idéntico al NORMAL) | −24,83 |
| **FAST defecto (1 ms)** | 0,00 | −5,15 | **−5,15 dB** | **−27,45** |

→ **2,25 dB más de pico comido y 2,6 dB menos de RMS** con el FAST de defecto. Eso es lo que el
oído pedía ("aplasta más bombo y caja"). El nivel final en régimen apenas cambia (−15,53 → −15,79,
0,26 dB): la **ley** sigue siendo la misma, lo que cambia es la transitoria.

### 22.6 ADOPTADO: `cmpDetFastMs()` = **1 ms de defecto** (decisión del usuario, 29‑nov)

El binario ya no necesita variable de entorno: **FAST = balística de 1 ms → 3 ms/20 dB reales**
(spec). `XXL_CMP_DET_FAST=0` iguala otra vez el detector al del NORMAL (comportamiento legado de
sesión 5‑6). Consecuencia en los tests: `probe_route` **ancla** `det_fast=0` al empezar (sus
niveles de referencia son los de la balística larga; lo que prueba es el ruteo), `probe_dyn_ar` es
consciente del modo y `probe_fast` comprueba que **sin env** el comportamiento es el de 1 ms.
**Batería: 16/16 probes + `clap_host_test` TODO OK sin env y con `XXL_CMP_DET_FAST=0`.**

---

## 23. RELEASE medido contra la spec (29‑nov, F5.12) — `probe_rel`

### 23.1 Spec, ahora con texto literal (S2 Revival 4000, guía v1.1, p.10–11)

- Compresor: *"RELEASE — Sets the **time constant** (speed) with which the compressor returns to
  normal gain settings once the signal has passed its maximum."* → **el número del pote es la
  constante de tiempo (1/e)**, no "tiempo hasta recuperar del todo". Curva **logarítmica**; el
  `LIN REL` del rack/Revival la pone lineal y **sube el umbral 6 dB** (no es de consola: en
  82E10 el release es un 250K LOG con C de integración, una sola constante).
- Puerta: *"RELEASE — This determines the **time constant** (speed), variable from 0.1 – 4 seconds
  … Note that this control **interacts with the RANGE control**."*
- Esquema 82E10 (CIRCUITO §11.3): *"250K LOG con diodo D7 y C de integración … descarga
  exponencial ⇒ release logarítmico"*.

### 23.2 Medido (compresor: GR inicial 20 dB; puerta: desde abierta hasta RANGE)

| pote RELEASE | **τ medida** | error | t90 | **R² exponencial** | R² lineal |
|---|---|---|---|---|---|
| 0,10 s | 0,1000 s | 0,0 % | 0,2303 s | **1,00000** | 0,848 |
| 0,25 | 0,2500 | 0,0 % | 0,5757 | 1,00000 | 0,848 |
| 0,50 | 0,5000 | 0,0 % | 1,1513 | 1,00000 | 0,848 |
| 1,00 | 1,0000 | 0,0 % | 2,3027 | 1,00000 | 0,848 |
| 2,00 | 2,0000 | 0,0 % | 4,6052 | 1,00000 | 0,848 |
| 4,00 | 4,0000 | 0,0 % | 9,2103 | 1,00000 | 0,848 |

- **t90 / τ = 2,3033** (la exponencial pura pide 2,3026) y **R² de `ln(GR)` vs t = 1,00000** frente
  a R² lineal 0,848 → la descarga es **exponencial en dB = ley LOGARÍTMICA** ✔ y **no** lineal.
- **τ no depende de la profundidad** (GR inicial 20 / 10 / 5 / 2 dB → 0,5000 s en los cuatro casos)
  ni del **RATIO** (2 / 4 / 8 / 20 → 0,2500 s en los cuatro) → una sola constante, como el circuito.
- Puerta: misma tabla (τ = pote, R² = 1,00000) y pote 0,1…4 s ✔.

### 23.3 La interacción RANGE ↔ RELEASE de la mesa sale sola

Con RELEASE 0,5 s, tiempo hasta cerrar **dentro de 0,5 dB**: RANGE 10 → **1,498 s**, RANGE 20 →
**1,844 s**, RANGE 40 → **2,191 s**; predicción teórica τ·ln(RANGE/0,5) = 1,498 / 1,844 / 2,191 s
(coincidencia exacta). Con el mismo pote, RANGE 40 tarda **×1,46** más que RANGE 10 — eso es el
*"interacts with the RANGE control"* de S2/S3/S5, consecuencia natural de una constante de tiempo
fija en dB. No hace falta ninguna ley extra.

### 23.4 End‑to‑end y finales

Por el plugin (XxlDSP, umbral −20, RATIO 4, RELEASE 0,5 s): GR asentada 7,53 dB → a los 3 s
(6 τ) **0,02 dB**, sin GR colgada; la constante del plugin es la del bloque aislado (0,5000 s).

### 23.5 Veredicto y lo que NO está modelado

**El release está conforme con la spec**: constante de tiempo = pote (0,1–4 s), ley logarítmica
(exponencial en dB), independiente de profundidad y ratio, y la interacción RANGE↔RELEASE se
reproduce. No están modelados, y **no son de consola**:
- **`LIN REL`** (rack/Revival): release lineal + umbral +6 dB. Si se quisiera A/B, se haría como
  botador de entorno, no como param nuevo (la mesa no lo lleva).
- **AUTO de release de la puerta** que aparece en el esquema (R47 10K / R108 27K): ninguna fuente
  de panel lo describe; queda como trabajo futuro.

**Nota de ataque relacionada** (texto S2 p.10 citado en CIRCUITO §11.1): el rack/Revival trae
**30 ms/20 dB fijos** en el modo normal; la consola es program‑dependent. En nuestro modelo
`XXL_ATK_SLO=40` fija el normal en **31,25 ms/20 dB** con cualquier frente — útil si se quiere el
"NORMAL menos agresivo" del rack y separar aún más FAST de NORMAL.

**Batería: 17/17 probes + `clap_host_test` TODO OK.**

---

## 24. Sesión 9 (2026‑11‑29) — round‑trip headless, las 10 demos por el .clap y T13 corregido

### 24.1 Round‑trip de presets por REAPER, medido sin GUI (`test/rt/roundtrip.sh`)

Descubrimiento: REAPER acepta `-saveas` por línea de comandos — abre un proyecto (el plugin
hace `clap.state` LOAD) y lo guarda (SAVE) sin tocar la GUI.  Procedimiento:

1. `test/make_rt_rpp.py` escribe `test/rt/rt.rpp`: 1 pista, plugin con **36 valores
   no‑default** y referencia `rt_vals.txt`.
2. REAPER #1 abre rt.rpp y guarda `rt_out1.rpp`; REAPER #2 (proceso nuevo) abre rt_out1 y
   guarda `rt_out2.rpp`.
3. Se decodifica el `<STATE>` base64 (REAPER lo parte en varias líneas al guardar; hay que
   concatenar antes de decodificar).

**Resultado: RT1 EXACTO 37/37 contra la referencia; RT2 == RT1 byte a byte.**  El round‑trip
del host es fiel y **estable** (no deriva en la segunda pasada).  Esta es exactamente la ruta
de persistencia que REAPER usa para proyecto/cadenas/biblioteca de presets; la gestión de
presets es del DAW (decisión del usuario: nada interno en el plugin).

### 24.2 Las 10 demos del proyecto por el `.clap` de verdad (`probe_demos`, 18º probe)

`test/extract_scenes.py` saca de `test-xxl4ke.rpp` los 10 estados `<STATE>` + wav + duración
+ **vol de ITEM** (ojo: el VOLPAN de la pista es 1 en todas; el que escala es el del ítem).
`probe_demos` monta por pista lo que hace REAPER al abrir: `create → init → state LOAD
(antes de activate) → activate → process`, y mide la SALIDA:

| demo (vol ítem) | pico | RMS | clips |
|---|---|---|---|
| 1 EQ pink (1.0) | −14,13 dBFS | −27,32 | 0 |
| 2 EQ sweep bells extremas (0.8) | **−0,55** | −11,04 | 0 |
| 3 Filtros blanco (1.0) | −9,06 | −23,01 | 0 |
| 4 CMP AUTO kicks (0.8) | −2,24 | −18,57 | 0 |
| 5 CMP FAST kicks (0.8) | −4,50 | −20,80 | 0 |
| 6 GATE sala (0.7) | −3,10 | −35,62 | 0 |
| 7 EXPANDER sala (0.7) | −3,10 | −35,46 | 0 |
| 8 DRIVE 70 % bajo (0.8) | −15,10 | −18,24 | 0 |
| 9 MEZCLA Billie (0.7) | −6,85 | −21,77 | 0 |
| 10 MAKE‑UP sine (0.8) | −8,73 | −16,32 | 0 |

**0 clips; pico global −0,55 dBFS** → el máster no clippea y la protección antipico del host
(Automute) no tiene motivo para saltar.  Nota histórica del probe: con vol 1.0 (ignorando el
del ítem) la demo 2 clippea a **+1,39 dBFS** con 13.570 muestras recortadas — los VOLS de
`make_rpp.py` son los que mantienen el máster limpio.  La carga de preset antes de `activate`
no produce pop (aplicación directa sin rampas; cubierto ya por `host.cpp` bit‑idéntico y
`probe_eq_pop`).

### 24.3 T12/T13 releídos del dibujo: no hay etapa de aire oculta (cierra F6.1)

Rasterizando T82242‑70 a 400–600 dpi (hojas 1 y 2) y cruzando con S2 (Revival 4000 v1.1) y
Duality Delta:

- La nomenclatura SSL de filtros es **por la zona que atacan**: "LF FILTER" = HPF, "HF
  FILTER" = LPF.  Duality Delta, literal: *«a 3rd Order 18dB/Octave high pass filter (LF)
  and a 2nd Order 12dB/Octave low‑pass filter (HF)»*; y *«Normally, the filters follow the
  EQ section… the Filter to Inp button… to s/ch routes the filter section to the dynamics
  sidechain»*.
- **T12 "LF FILTER CORNER"**: R59/R60 1K8 + **47K Alog TRIPLE +SWITCH** + RV6 5K → 3 polos,
  20–500 Hz = nuestro HPF 18 dB/oct.  **T13 "HF FILTER"** (señal: EQ → pin 54 → S1 →
  R69 680R → 44 → dual 10K LIN → 46 → R71 680R → T13 → 47 salida): **10K LIN DUAL +SWITCH**
  (dos secciones gemelas en serie con toma media al pin 45, C43 68n/C44 3n3 fijas) → 2 polos,
  12 dB/oct, y Revival da el rango: **3 kHz–16 kHz (−3 dB)**.  Las revisiones encajan: Rev.2
  (4.85) «FILTER VALUES CHANGED» y Rev.4 «CAPACITOR ADD, ADJ R3» en la hoja 2.
- Conclusión: **T13 ya está modelado — es nuestro LPF** (2º 12 dB/oct; taper invertido con
  OUT suave 22k→3k decidido en sesión 3), situado detrás del EQ con TO INPUT/SC como el
  canal real.  La meseta aplanada de la curva HF de referencia (bx242) no es T13: en las
  capturas de referencia los filtros van fuera; es la ley del estante HF de bx.  Se mantiene
  el espejo de 1er orden del LF (fuente primaria Rev.4) con la desviación documentada.
- **F6.1 queda cerrado sin cambios de DSP.**  El "estante de aire post‑EQ fijo" que decía
  §11.2 era una misatribución de lectura (corregida en CIRCUITO §11.2 y ESPEC §2.0.1.4).

### 24.4 Batería

**18/18 probes** (nuevo `probe_demos`) **+ `clap_host_test` TODO OK**; build sin warnings;
`.clap` instalado hash único.  Sin cambios en DSP/params: el estado `xxl4ke2` sigue vigente.

---

## 25. Expansor 2:1: la pendiente corregida (sesión 9, 29‑nov — queja de escucha del titular)

**Queja**: con EXP activado, «muchas veces llevo el threshold al máximo y aún así no llega a
expandir mucho la señal; como si le costara actuar» (con el GATE, en cambio, funciona perfecto).

**Diagnóstico contra la fuente** — S2 Revival p.11, literal: *«The Expander/Gate section can
act either as a ∞:1 Gate or, when the EXP switch is pressed, a **2:1 Downwards Expander**»* y
*«RANGE determines the depth of gating or expansion… a range of 40 dB can be obtained»*.
En un expansor 2:1 la SALIDA cae 2 dB por cada 1 dB que la ENTRADA cae bajo el umbral:

    out = thr − 2·(thr − in)   ⇒   GR = in − out… = (thr − in)·1,0 dB/dB,  tope en RANGE

Nosotros teníamos `dE = below·0.5` — pendiente 0,5 dB/dB, o sea un **1,5:1**: la mitad de
autoridad.  No era error del umbral (−30…+10 dBu es spec, S2/S3/S4/S5) ni del ruteo: la
sensación venía de la pendiente.  **Corregido el defecto a 1,0 dB/dB** (`expSpec()=1`);
`XXL_EXP_SPEC=0` recupera el 0,5 viejo para A/B.  Los probes llevaban el 0,5 embebido como
«2:1» (`probe_dyn_ar` «GR 5 a −10 dB», `probe_gate_atk` §D «GR ~2.5 a −5 dB», `probe_gate_hyst`
§4 «mitad de RANGE a −20 dB») — ahora son conscientes del modo y `probe_dyn_curve` añade la
medida directa de la pendiente.

**Medida tras la corrección** (senoidal 997 Hz, umbral 0 VU = −18 dBFS, RANGE 40, REL 0.05,
detector normal 1 ms; la GR media dentro de una ventana de 1 s):

| nivel bajo el umbral | GR vieja (0,5) | **GR nueva (spec 2:1)** |
|---|---|---|
| −5 dB  | 2,5 dB  | **4,67 dB** (5 − 0,33 ripple) |
| −10 dB | 5,0 dB  | **9,67 dB** |
| −15 dB | 7,5 dB  | **14,67 dB** |
| −20 dB | 10,0 dB | **19,67 dB** |
| −90 dB | 40 (tope) | **40 (tope RANGE)** |

Pendiente medida por regresión entre −5 y −12 dB: **1,000 dB/dB** (0,500 con `XXL_EXP_SPEC=0`).

**Sesgo del seguidor con detector FAST (hallazgo colateral, sin acción)**: durante la
depuración se vio que la GR medida con FAST (detector 0,1 ms) baja ~2,1 dB respecto al ideal
con TONO PURO. No es un bug de umbral ni del tap (el tap verificado idéntico a la entrada):
con 0,1 ms el detector ondula ±2,1 dB a 2·f, y el seguidor asimétrico del gate/expander
(sube la GR por release exponencial, la baja por la rampa de apertura de 26,7/400 dB/ms)
sigue el **valle** de la demanda.  Con balística normal (1 ms) el sesgo es −0,33 dB y con
material ancho, despreciable.  Es física de un detector rápido (el AD536 real también ondula
a 2·f); se deja y queda anotado.  Por eso los checks absolutos del expansor se miden en
balística normal y la pendiente se comprueba por diferencia (inmune al sesgo).

**Batería: 18/18 probes + `clap_host_test` TODO OK sin env y con `XXL_EXP_SPEC=0`.**

## 26. x3 // ÷3 de los filtros (sesión 10, 29‑nov — F6.2 paso 1, último cambio DSP) — `probe_filters`

Decisión del titular: teclas **x3 bajo el HPF** (×3 su frecuencia) y **/3 bajo el LPF**
(÷3), como en la mesa pero cada botón SOLO con su filtro; el dial es serigrafía fija (no
se re‑escala); dial en OUT ⇒ filtro OFF con el botón pulsado o sin él.  Referencia del
frontal: **UAD** (ya no PA/bx).  Aprobado en vivo a la primera («funciona perfectamente»).

**Mapeos** (`hpfHzFromKnob`/`lpfHzFromKnob` × ÷3 en `setCrossovers`):

| dial | sin botón | con botón |
|---|---|---|
| HPF 0.5 | 100.0 Hz | **300.0 Hz** (x3) |
| LPF 0.75 | 4935.6 Hz | **1645.6 Hz** (/3) |
| OUT | OFF | OFF |

**Atenuación medida por el DSP completo** (tono a régimen, RMS del último bloque; el
esperado sale de la **respuesta digital de los propios biquads**, no de la fórmula
analógica — a 10 kHz con sr=44.1k la BLT se desvía ~2.5 dB de la analógica):

| caso | medido | esperado (biquads) |
|---|---|---|
| 100 Hz, HPF 100, x3 OFF | −2.54 dB | −3.01 |
| 100 Hz, HPF x3 (fc 300) | **−29.17 dB** | **−28.64** |
| aporte del x3 a 100 Hz | **−26.6 dB** | ~−25.6 |
| 10 kHz, LPF 4935, /3 OFF | −15.01 dB | −15.01 |
| 10 kHz, LPF /3 (fc 1645) | **−34.62 dB** | **−34.61** |

**Anti‑clic del conmutado (ESPEC 2.0.4 punto 8)**: bucear el wet a seco es UN click
(se midió 0.60 de pendiente: la señal sin filtro entra a full).  El modelo correcto es el
crossfade viejo→nuevo de la EQ: copiar los biquads viejos CON estado (SIEMPRE los dos
caminos; si solo salta uno, el otro mezcla viejo==nuevo), el nuevo arranca a cero,
smoothstep en `XXL_FLT_XFADE` (6 ms).  Medida de clic **relativa**: un tono de 10 kHz tiene
por sí mismo pendiente por muestra ~0.12 — un umbral absoluto (0.05) no vale; se compara
la pendiente post‑conmutado contra la del régimen pre‑conmutado (+0.02).  Con crossfade:
post ≤ regime + 0.02 en ambos botones.  `XXL_FLT_XFADE=0` = salto duro legado (INFO en el
probe; los clicks del modo legado en `probe_toggles` son previos y documentados, §17).

**Estado**: ids nuevos **37/38 AL FINAL** de `PARAM_DEFS` (el array va en orden de id —
insertar en mitad desplaza todo: cazado y corregido, daba salida de 3·10⁵ y volcados);
`xxl4ke2` guarda 39 y **carga los 37 viejos** (faltantes = defectos; rechazado <37).
Round‑trip REAPER: **RT1/RT2 EXACTOS 39/39 y byte‑idéntico**; `probe_demos` (estados
viejos de 37 del .rpp) TODO OK.  Regla de `make_rt_rpp.py`: los ids con dígitos
(`P_HPF_X3`) exigen `[A-Z0-9_]+` en el regex.

## 27. F6.2 paso 2 — fuera el recuadro oscuro de los medidores (30-nov, GUI pura)

Cambio **solo estético** (`src/gui.cpp`, sin tocar DSP ni layout de LEDs): eliminado
el `roundRect` de fondo negro `rgb(0.05,0.05,0.055)` + filete `rgba(1,1,1,0.18)` que
desde F4 enmarcaba `drawMeterDouble` (tiras GATE|COMP, panel 1) y `drawMeterLevel`
(LEVEL|dBFS, panel 3).  En la referencia UAD (`docs/ref/uad.webp`) las tiras EX/G1/G2
y la columna 10…8 del OUTPUT van serigrafiadas sobre el gris del panel, sin caja.
La legibilidad de los LEDs apagados sobre gris la sigue dando el bisel de la sesión 4
(cuerpo casi negro + filete claro).  **OK del titular en vivo** (REAPER, 30-nov:
«está perfecto, me vale»).

**Verificación** (sin cambios de código DSP, batería íntegra): `build.sh` sin warnings;
17 probes + `probe_fast` = 18 × «TODO OK»; `clap_host_test` TODO OK;
`roundtrip.sh` 39/39 y byte-idéntico; `install` hash único.  Renders:
`gui_default.png`, `gui_preview.png` (medidores −6/−12 GR, OVL, pico −16 dBFS) con el
nuevo botador reutilizable **`test/render_gui.py [png] [--meters comp,gate,ovl,pkdB]`**
(ctypes → `apolo_xxl4ke_render_png`, params por defecto si no se pasan).

## 28. F6.2 paso 3 — FAST: fuera plaqueta, LED + «F» en el canto (30-nov, GUI pura)

`drawFastPlate` (toggle `steps==4` de `P_CMP_FATK`/`P_EXP_FATK`): fuera la plaqueta
vertical (caja negra + tecla clara + letras F/A/T/K); queda **LED conmutador verde +
«F»** en el canto izquierdo de cada RELEASE.  **Ajuste pedido en vivo (30-nov):** el
conjunto **bajado** -- LED a `cy+11.5`, «F» a `cy+21`, es decir **la «F» a la altura
del «.1»** del RELEASE (tick n=0: `cy+(r+12.5)·cos30° ≈ cy+21`); así el hueco a la
altura del eje (`cy`) queda libre para los números de las 9h/10h30 que traerá el paso 4.
Caja de clic `hitButton` `steps==4` re-centrada con el conjunto (offset `cy+11`, 19×38).
**OK final pendiente**: repasar con la numeración del paso 4 puesta (paso 3 al último).

**Verificación** (sin tocar DSP): `build.sh` sin warnings; 17 probes + `probe_fast` =
18 × «TODO OK» (con `probe_toggles`, que ejerce los FAST); `clap_host_test` TODO OK;
`roundtrip.sh` TODO OK; `install` hash único; renders `gui_default.png`/`gui_preview.png`
y zoom de los cantos (`/tmp/fa1.png`, `/tmp/fa2.png`) confirmando la alineación con «.1».

## 29. F6.2 paso 6 y tornillos fuera (30-nov, GUI pura)

**Paso 6 — una sola etiqueta en el panel central** (OK del titular en vivo, 30-nov:
«me vale»): `paint_ui` llevaba DOS rótulos de EQ — `sectionHeader` «EQUALISER '242»
arriba y «EQUALIZER» centrado a `Y_EQ_ROUTING` (470) sobre la fila EQ IN / DYN SC /
PRE DYN.  Queda **uno solo: «EQUALIZER» arriba** (grafía UAD); sobre la fila de ruteo
se mantiene la **regla sin rótulo**, como el pie de ruteo del panel 1.

**Tornillos fuera por defecto** (petición del titular: «los tornillos molestan un
poco»; en la UAD de referencia no se ven): los 4 `drawScrew` de las esquinas de la
ventana se dibujan solo con **`XXL_GUI_SCREWS=1`** (lectura única al arrancar el GUI;
A/B con `./ab.sh XXL_GUI_SCREWS=1`).  OK del titular en vivo (30-nov): «me convence, lo puedes dar por cerrado».

Verificación de ambos (sin tocar DSP): `build.sh` sin warnings; 17 probes +
`probe_fast` = 18 × «TODO OK»; host TODO OK; round-trip TODO OK; `install` hash único;
comparativa de esquina con/sin tornillos (`/tmp/screws_cmp.png`).

## 30. F6.2 paso 4 (I) — patron de diales UAD: 11 puntos + numeracion (30-nov, GUI pura)

Todo aprobado en vivo por el titular.  Cero DSP: `src/gui.cpp` (drawKnob/txtA) y
`src/layout.h` (tablas DialTick, leyes de puntero, KNOBS).

**Anillo**: 11 puntos de -150 a +150 cada 30° (medido blob a blob sobre
docs/ref/uad.webp; antes 13 cada 25°); diametro ~2.7 (titular: «gordotes»).

**Colocacion de numeros** (regla por angulo |a| desde las 12h):
- |a| > 120 (las 7h/5h): al lado del punto, a su altura, borde a 4.15 px del centro.
- 75 < |a| <= 120 (las 9h/3h): idem pero gap 2.85 («acerca el 20 y el 300»).
- 20 < |a| <= 75 (las 10h30/1h30, 8h/4h): CENTRADO sobre la linea radial del angulo,
  radio r+5.5+gap+0.2 (dos iteraciones: 3.6 -> 1.5 -> 0.2, «un pelin mas»).
- |a| <= 20 (las 12h): encima del punto, centro en dy-dotr-3.1 (bajado: el «0» del HF
  tocaba la linea del encabez EQUALIZER).

**3 valores**: D_GAIN = -15@7h, 0@12h, +15@5h (la ref y la mesa marcan ±15; ley del
param ±18 intacta -- el titular pidio ±20 y se le mostro la cita de la referencia:
acepto ±15).  D_TRIM/D_OUT = -20/0/+20.  **Cuidado con `nticks` en KNOBS**: es la
cuenta REAL de la tabla; con 5 fijos sobre una tabla de 3 leia basura de la tabla
vecina (el HF gain sacaba «OFF» del DRIVE).

**Q HMF/LMF**: 3/2/1.5/1/.5 en 7h/10h30/12h/1h30/5h (n = 0/.35/.5/.65/1).  Ley de
puntero nueva **TAP_QMAP** = lineal a trozos por esos 5 puntos (qPos/qVal): solo
curva angulo<->valor; el param (0.5..3) y el DSP, intactos.  Default 1.75 -> entre
1.5 y 2 (correcto).

**HPF** (patron de 7, titular): OUT(7h) 20(9h) 70(10h30) 120(12h, encima) 200(1h30)
300(3h) 350(5h).  Ley generica nueva **TAP_MAP**: cada mando lleva su tabla
(mapv/mapn/nmap en KnobUI; interpFwd) y el puntero pisa exacto la serigrafia.
HPF_T/HPF_N con t(Hz)=ln(Hz/20)/ln25 (hpfHzFromKnob NO cambia).  OUT ocupa 7h-9h
(t<=1e-4).  Consecuencia aceptada por el titular: **tope del dial 350 Hz** (antes
500); el param 0..1 por host/automation y el boton x3 (hasta 1050) siguen.

**LPF**: OUT/12/8/5/4/3.5/3 SIN «k» (numeros tal cual los dicto el titular), mismo
patron; LPF_T/N con t(Hz)=ln(22000/Hz)/ln(22000/3000); recorrido 22k->3k completo
(3k = las 5h = t=1 exacto).  Etiquetas «HPF - Hz» / «LPF - KHz» con campo nuevo `ldy`
en KnobUI (-4 solo en ellas): ya no pegan con las teclas x3 // /3.

Verificacion (cero DSP): build sin warnings; probe_fast + clap_host_test + roundtrip
(39/39) TODO OK tras cada tandas; install hash unico; renders con test/render_gui.py.

**Quedan del paso 4**: RATIO, THRESHOLD comp/exp, RANGE, DRIVE, frecuencias HF/HMF/
LMF/LF.  Y el repaso final del paso 3 (el «.1» subio al anillo cy+15; la «F» del FAST
esta en cy+21).

## 31. Bug en la ley del puntero de Q + default a las 12 h (1-dic, queja del titular)

Queja en vivo: **las perillas de Q del EQ arrancan con «algo menos de recorrido»**
en vez de estar exactas a las 12 h.  Dos causas, las dos solo GUI (`layout.h`,
`params.h`; cero DSP de ley):

**1) `qPos` estaba mal (bug real, no de calibración).**  La tabla del frontal es
DECRECIENTE (`QMAP_V = {3, 2, 1.5, 1, .5}`) y el bucle probaba `if (v <= V[i])`:
para cualquier v ≤ 3 entraba en el **tramo 0 (3→2)** y devolvía una recta de
pendiente 0.35/unidad.  Consecuencias medidas (comprobador aparte, mismo criterio
que un probe):

| Q | n que daba (mal) | n de la serigrafía | ángulo |
|---|---|---|---|
| 2.0 | 0.3500 | 0.35 | –45° (10h30) ✓ por casualidad |
| 1.5 | 0.5250 | 0.50 | +7,5° (12h15) ✗ |
| 1.0 | 0.7000 | 0.65 | +60° (1h40) ✗ |

Además `qPos` y `qVal` **no eran inversas** (qVal(qPos(1.0)) = 0.928): al arrastrar
el puntero se iba respecto del número.  Arreglo: entrar en el tramo cuando
`v >= V[i+1]`.  Verificado con un programa aparte (mismo criterio que un probe):
los 5 números caen exactos (n = 0/.35/.5/.65/1 ↔ –150/–45/0/+45/+150°) y el
ida-y-vuelta valor↔puntero es identidad (**máx 6,7e-16**).

**2) El default seguía en 1.75.**  Con la ley arreglada, 1.75 = n 0.425 = **−12,75°
(≈ las 11h35)**: de ahí el «menos recorrido».  El default de fábrica pasa a **1.5**,
que es el número serigrafiado a las 12 h y el centro del rango 0.5–3 (más cerca
además del Q 1.4 del memorando Rev.4, ESPEC §2.1, que el 1.75 viejo).

**Qué toca sí el DSP**: el Q inicial de HMF/LMF en modo campana pasa de 1.75 a 1.5
(más ancho de banda al abrir el plugin).  Los probes pasan Q explícitos, así que
ninguna medida cambia.

Probe nuevo **`probe_dials`** (19.º de la batería, `layout.h` puro, cero DSP) deja
vigiladas las leyes de los mandos: los 5 números del Q caen exactos y coinciden con
la tabla `D_Q` que se pinta; `qPos`/`qVal` inversas exactas; en TODOS los mandos
continuos el puntero se queda en 0..1, es monotono (la dirección la fijan sus
propios extremos: QMAP, LPF y THRESHOLD van al revés) y el ida-y-vuelta es
identidad; HPF/LPF pisaron su tabla `TAP_MAP`; y los defaults de fábrica caen en el
ángulo de ESPEC §2.2 (EQ a las 12 h con las Q en 1.5, TRIM/SALIDA 0 a las 12 h,
DRIVE/HPF/LPF/RATIO/RELEASES a las 7 h).  Nota: el HPF satura a las 5 h con el param
1.0 del host (500 Hz) y el dial lee 350 Hz — tope aceptado en el paso 4, el probe lo
verifica como comportamiento conocido.

Verificación (1-dic): build limpio sin warnings; **19/19 probes TODO OK** (desde la
raíz del repo, que `probe_fast`/`probe_demos` abren `build/xxl4ke.clap` y
`test/rt/...` en relativo), `clap_host_test` TODO OK, `roundtrip.sh` **39/39** y
RT2 == RT1 byte a byte, `./build.sh install` con hash único
(`b1658f13…` build == `~/.clap`); `gui_default.png` regenerado: los dos Q miran a las
12 h sobre el «1.5».

## 33. RATIO: cifras 1 2 3 5 8 20 «∞» y techo interno 100:1 (1-dic, F6.2 paso 4)

El titular dicta las cifras del RATIO: **1, 2, 3, 5, 8, 20 y «8 tumbado» (∞)**.  Contra
la referencia: recorte de `docs/ref/uad.webp` a 4x (zona `DYNAMICS`) confirma el patron
de 7 posiciones, igual que HPF/LPF -- **1(7h) 2(9h) 3(10h30) 5(12h) 8(1h30) 20(3h)
∞(5h)**.  Con la ley LOG vieja (1..20) el 20 caia a las **5 h** y el 8 rozaba las 2 h,
asi que se pasa a **TAP_MAP** con `RAT_V = {1,2,3,5,8,20,100}` / `RAT_N =
{0,.2,.35,.5,.65,.8,1}` (misma mecanica que HPF/LPF; `probe_dials` imprime la tabla:
`Ratio : 1@-150 2@-90 3@-45 5@+0 8@+45 20@+90 ∞@+150`).

**Hallazgo documentado**: la transcripcion que teniamos en CIRCUITO §9 decia «marcas
1/2/4/8/20»; mirando el recorte son **1/2/3/5/8/20/∞**.  CIRCUITO corregido.

**Que es el «∞» dentro del DSP.**  CIRCUITO §5 pide «tope horario = limitador
verdadero», pero un param no puede valer infinito.  Se hace como con la puerta (su
«∞:1» de S4/S5/S11 se modela con techo interno): **∞ = `RATIO_TOP` = 100:1**, y la ley
SIGUE siendo `GR = (1 - 1/R) * f`, continua y monotona, sin mesetas.  Error frente al
limitador ideal = 1 % del sobre-paso:

| sobre-paso x | GR con 100:1 (nuestro ∞) | limitador ideal | error |
|---|---|---|---|
| 14 dB (medido en `probe_dyn_curve`) | 13,86 dB | 14,00 dB | 0,14 dB |
| 40 dB | 39,60 dB | 40,00 dB | 0,40 dB |
| 10 dB | 9,90 dB | 10,00 dB | 0,10 dB |

Consecuencias: el **param pasa de 1..20 a 1..100** (host/automation; los estados viejos
siguen validos -- el state guarda valores).  El **texto del host**: `20` ya NO dice
`LIMIT` (dice `20.0 : 1`); `LIMIT` desde **50:1** (`RATIO_LIM_TXT`), y escribir
`"inf"`/`"limit"` sigue dando el fondo del dial.  A/B por entorno:
**`XXL_CMP_RATIO_TOP=20`** recupera el techo viejo (20:1 = LIMIT); `probe_dyn_curve` es
consciente del modo (en legacy omite los checks del 100:1 y pisa INFO).

**El glifo «∞» no existia en la GUI.**  `txt()` usa la API *toy* de cairo
(`cairo_select_font_face("sans-serif")`), que selecciona UNA fuente y **no hace
fallback de glifos**: en este equipo `fc-match sans-serif` = **Noto Sans**, que no trae
U+221E, y la cifra salia como un toldo (□).  No depende de la fuente de la maquina:
`txtInf()` en gui.cpp **dibuja el glifo** (dos arcos `cairo_arc` con `new_sub_path`,
ancho 4·r, grosor 0.135·size) con la misma ancora y color que `txtA`; `txtTick()`
dispatchea por el UTF-8 `E2 88 9E`.

Verificacion (1-dic): build sin warnings; **19/19 probes TODO OK en el modo de defecto y
con `XXL_CMP_RATIO_TOP=20`**; `clap_host_test` TODO OK (checks nuevos: `20.0 : 1`,
fondo = `LIMIT`, `"inf"` = param max, `"20"` = 20:1); `roundtrip.sh` **39/39** con
`P_RATIO = 64` (tramo ∞, fuera del rango viejo) y RT2 == RT1 byte a byte -- ademas
`make_rt_rpp.py` ya resuelve constantes nombradas (`RATIO_TOP`) al leer params.h;
`./build.sh install` hash unico (`2e727493…`); renders regenerados: el RATIO mira a las
7 h (defecto 1:1) y sus 7 cifras quedan en su angulo.

## 34. El «∞» del RATIO pasa a ser LIMITADOR VERDADERO (1‑dic, opcion B del titular)

El titular pidio comprobar como funcionaba el original en los dos puntos abiertos del
paso 33 (rodilla arriba y techo del ratio).  Fuentes descargadas y pasadas por
`pdftotext` (temporales en `/tmp/sslsrc`: `xrack_dyn.pdf` = S4, `revival.pdf` = S2,
`console_g_e.pdf` = S6).  Citas textuales, ya volcadas en CIRCUITO §5:

**Rodilla (no cambia nada).**  S4: *«The compressor normally has an 'over‑easy'
characteristic. Pressing the [PK] button switches this to peak sensing, and replaces the
'over‑easy' characteristic with a 'hard knee'»* + specs *«Attack Slope — Normally 'Over
Easy', switchable to 'Hard Knee'»*.  S2: *«The compressor ordinarily has a soft‑knee.
Engaging the [PK] button changes this to a hard knee»*.  → **la rodilla es un MODO (PK),
no una funcion del ratio**: no hay fuente que endurezca la rodilla al subir el ratio.
Nuestro W = 6 dB tambien con ∞ es fiel.  El conmutador PK (peak sensing → rodilla dura)
sigue **sin modelar** y queda como candidato a paso futuro.

**Ratio (aqui sí había diferencia).**  S4: *«…giving a **true limiter** at the fully
clockwise position»* y specs *«Ratio (slope) — Variable from 1 to infinity (limit)»*; S2
Revival idem; S6 *«a true peak limiter in the fully clockwise position»*.  El techo
anterior (100:1 = factor 0,99) se quedaba a 1 % del limitador.  **Correccion (opcion B)**:
en `dsp.h`, con el param en su maximo (que es la «∞» serigrafiada a las 5 h, `knobVal(1)=
RATIO_TOP`) el factor pasa a **1,0 exacto**; por debajo sigue `1 − 1/R` continua:

```
double R = ratio; if (R < 1) R = 1;
double rTop = cmpRatioTop();
double kInf;
if (R >= rTop && cmpTrueInf()) kInf = 1.0;    // «∞» del dial = true limiter
else { if (R > rTop) R = rTop; kInf = 1.0 - 1.0 / R; }
dC = kInf * f;
```

**Medido** (`probe_dyn_curve`, seno 1 kHz, thr 0, x = 14 dB sobre el umbral, x fuera de
rodilla; el +0,3 dB del modo ∞ es el sesgo del seguidor con tono puro, ya documentado en
§25):

| modo | GR en el fondo del dial | GR a 0,999·max | salto en el ultimo punto |
|---|---|---|---|
| defecto (∞ = true limiter) | **14,33 dB** (ideal 14,00) | 14,19 dB | **0,14 dB = 14/100 exacto** |
| `XXL_CMP_TRUE_INF=0` (opcion A) | 14,19 dB (0,99·x) | 14,19 dB | 0,00 dB |
| `XXL_CMP_RATIO_TOP=20` (legacy) | 13,62 dB (0,95·x, R=20) | — | sin tramo «∞» (pisa INFO) |

Monotonia intacta: 20:1 → 50:1 suma 0,43 dB de GR y el fondo sigue por encima, **sin
mesetas**.  A/B: `XXL_CMP_TRUE_INF=0` recupera la opcion A y `XXL_CMP_RATIO_TOP=20` el
techo viejo (en legacy `cmpTrueInf()` devuelve false: la «∞» solo existe si el techo cae
en el tramo serigrafiado, >= 50:1).

**Anotacion de procedencia**: el PDF que en CIRCUITO pasamos por «manual SL4000 G/E» es el
**`SL 4000 G Series Console Operator's Manual`** (portada l.5‑7); dice que E y G *«are
basically very similar»*, pero para nuestro objetivo (4000 **E** con '242 Black) mandan
S4 (X‑Rack **E** Series Dynamics) y S2 (Revival 4000, consola E con EQ 02/'242), que son
E‑explícitos y coinciden.

Verificacion (1‑dic): build sin warnings; **19/19 probes TODO OK en los TRES modos**
(defecto, `XXL_CMP_TRUE_INF=0`, `XXL_CMP_RATIO_TOP=20`); `clap_host_test` TODO OK;
`roundtrip.sh` 39/39 con `P_RATIO=64` y RT2==RT1; `./build.sh install` hash unico
(`d0b33043…` build == `~/.clap`); renders regenerados (la GUI no cambia: el ∞ ya estaba).  Queda
apuntado en PLAN el **F6.4: techo real de Q = 4 en el DSP manteniendo 3 en la GUI**
(specs '242 de S2: Q «0.5 to 4») y la decision de que **x3 // ÷3 se quedan** pese a que el
E original no los llevaba.


## 35. Make-up automático: la ley entra del **umbral Y del ratio** (1‑dic)

**Lo que planteó el titular:** «el make‑up debería depender más del ratio que del
threshold — ¿cómo funciona en una SSL 4000 E?».  Tenía razón, y las fuentes lo dicen con
las dos.

**Ley que había (sesión 3, ESPEC §6 de entonces):** `mk = MK_FULL·(thr_hi − thr)/30`,
**solo umbral**, con MK_FULL = 5 dB.  El propio ESPEC admitía «el ratio no interviene en v1
(simplificación documentada)».  Medido antes del cambio (señal −6 dBFS, umbral +10 VU →
−20 VU): con R=1 la salida **subía +5,00 dB** (make‑up puro sin nada comprimido), con R=2
bajaba 8,17 dB y con R=∞ 21,33 dB: el mk era el mismo 5 dB en los tres casos, o sea la
sensación de «el umbral manda más que el ratio».

**Fuentes (descargadas y leídas en `/tmp/sslsrc/`; citas completas en CIRCUITO §5):**

| Fuente | Pasaje |
|---|---|
| **S3** 500 Series E Dynamics (l.179‑183) | «The THRESHOLD **and RATIO** controls also provide automatic make‑up gain, so as you lower the threshold and introduce more compression, the output level is increased, maintaining a **steady output level regardless of the amount of compression**» |
| **S4** X‑Rack E Dynamics (l.98‑103) | idéntico, literal |
| **S7** Waves SSL E‑Channel (l.105) | «make‑up, **calculated from the Ratio and Threshold settings**, is applied by the compressor to maintain a steady output level» |
| **S9** SSL 4K E (plugin, l.132‑135, 155‑158) | «**Auto Make‑up** … provides gain compensation based on the compressor settings … the **reference level** … is the level at which the input and output levels are the **same on the compressor gain curve**» |
| **S14** Duality (l.1369) | «the Compressor output level can be maintained in conjunction with the **Ratio setting**» |
| **S4/S2/S6** | con **RATIO 1:1** «the section is **inactive**» ⇒ sin GR ⇒ **mk = 0** |

**Ley adoptada (opción B, elección del titular):**

```
mk = MK_FULL · ratioFac(ratio) · f_knee(ref − thr) / (ref − thr_lo)
ratioFac = 1 − 1/R   (1,0 en la «∞» del dial, la misma del compresor)
f_knee   = rodilla over-easy W = 6 dB  (la MISMA función del compresor)
ref      = nivel de referencia = 0 dB VU = −18 dBFS   (A/B XXL_MK_REF_VU)
MK_FULL  = 5 dB (tope con pote al fondo y ∞; A/B XXL_MK_FULL)
```

Es literalmente la definición de S9: **mk = la GR que habría en el nivel de referencia**,
escalada a MK_FULL.  `K = MK_FULL/(ref − thr_lo) = 5/20 = 0,25` ⇒ compensación **parcial**.

**mk resultante (medido, `probe_mk`), MK_FULL = 5:**

| thr \ R | 1 | 1,5 | 2 | 4 | 20 | ∞ (100) |
|---|---|---|---|---|---|---|
| **+10 VU** | 0 | 0 | 0 | 0 | 0 | 0 |
| **+5 VU** | 0 | 0 | 0 | 0 | 0 | 0 |   ← debajo de **+3 VU** no arranca (rodilla) |
| **0 VU** (ref) | 0 | 0,063 | 0,094 | 0,141 | 0,178 | 0,188 |
| **−3 VU** | 0 | 0,250 | 0,375 | 0,562 | 0,713 | 0,750 |
| **−10 VU** | 0 | 0,833 | 1,250 | 1,875 | 2,375 | 2,500 |
| **−20 VU** | **0** | 1,667 | **2,500** | 3,750 | 4,750 | **5,000** |

Los valores vienen de `mk = 5·(1−1/R)·f_knee(ref−thr)/20`: **por encima de +3 VU la rodilla
aún no empieza** (f_knee = 0 mientras `ref − thr ≤ −3`), a 0 VU f = 0,75 y a partir de
−3 VU la curva ya es lineal, o sea `mk = 0,75·(VU_del_umbral_al_revés)·(1−1/R)` hasta el tope.

**Medición de salida — barrido del umbral (+10 → −20 VU), tres modos** (señal senoidal
1 kHz; `probe_mk`):

| Modo | RATIO 1:1 | RATIO 2 (caída del barrido) | Notes |
|---|---|---|---|
| **Ley nueva, MK_FULL=5** (VIGENTE) | **+0,00 dB** | **7,52 dB** (predicho 7,50) | compensación parcial K=0,25 |
| Ley nueva, `XXL_MK_FULL=20` (K=1) | +0,00 dB | **0,017 dB** | «steady output level» literal de S3/S4/S7 |
| Ley vieja, `XXL_MK_LAW=0` | **+5,00 dB** | 10,00 dB | ratio 1:1 = ganancia pura sin comprimir (artefacto) |

Con la señal puesta **en la referencia (−18 dBFS = 0 VU)**, la ley nueva con K=1 deja la
salida prácticamente constante al mover el umbral: eso es exactamente lo que prometen S3/S4/S7
y ninguna de las dos leyes anteriores lo hacía.

**Decisión de K (por qué 0,25 y no 1):** el titular ya rechazó por oído la compensación
total en F5 (MK_FULL 15 → 5 dB: «el plugin se auto‑compensa y sube el nivel de forma
artificial»).  Se mantiene MK_FULL = 5 y, por tanto, K = 0,25; con `XXL_MK_FULL=20` quien
quiera la mesa literal la tiene sin recompilar.

**Referencia = 0 dB VU:** es la interpretación de S9 («nivel en el que entrada y salida son
iguales sobre la curva») alineada con la mesa: 0 VU = 0 dBu = +4 dBu nominal − 4 dB de margen
= −18 dBFS en nuestro mapa.  `XXL_MK_REF_VU=<−20…+10>` permite moverla por oído (con
ref = +10 VU la ley vuelve a cubrir todo el recorrido del pote).

**Verificado:** 19 probes en **4 modos** (defecto, `XXL_MK_LAW=0`, `XXL_MK_FULL=20`,
`XXL_MK_LAW=0 XXL_MK_FULL=15`) → 19/19 en los cuatro; host TODO OK (neta −8,17 dB = mk−GR,
con mk recalculado por ratio); RT 39/39 exacto; instalado `ed6276…` idéntico build/​~/.clap.

**Pendiente (apuntado en PLAN):** *Auto Make‑up* **on/off** y *Auto Make‑up Offset* (S9 los
trae como controles); sensing Peak+RMS (F3) — con Peak la curva cambia y el mk debería seguir;
y reverificación por oído en REAPER del mk con ratio (ahora 0 dB en 1:1: el canal ya no
"engorda" solo por bajar el umbral).


## 36. THRESHOLD del compresor: las 7 cifras VU del frontal (1‑dic)

**Dictado del titular:** «vamos a por la perilla de threshold del compresor. Los valores
son: **+10, +5, 0, −5, −10, −15, −20**».  Son pasos iguales de 5 dB — pero el patrón de 7
posiciones (7h/9h/10h30/12h/1h30/3h/5h) **no está equiespaciado** (n = 0 / .20 / .35 / .50 /
.65 / .80 / 1), así que una ley lineal no puede poner las 7 cifras en sus puntos.

**Lo que hacía la ley lineal invertida (`TAP_INV`, la vigente hasta ahora).** Medido con el
propio `knobPos` (programa de comparación, mismo `layout.h`):

| VU del frontal | param (dBFS) | n **antes** | ángulo antes | n **ahora** | ángulo ahora |
|---|---|---|---|---|---|
| +10 | −8 | 0.0000 | −150,0° (7 h) ✓ | 0.0000 | −150,0° ✓ |
| +5 | −13 | 0.1667 | −100,0° = **8h40** | 0.2000 | −90,0° = **9 h** |
| 0 | −18 | 0.3333 | −50,0° = **10h20** | 0.3500 | −45,0° = **10h30** |
| −5 | −23 | 0.5000 | 0,0° (12 h) ✓ | 0.5000 | 0,0° ✓ |
| −10 | −28 | 0.6667 | +50,0° = **1h40** | 0.6500 | +45,0° = **1h30** |
| −15 | −33 | 0.8333 | +100,0° = **3h20** | 0.8000 | +90,0° = **3 h** |
| −20 | −38 | 1.0000 | +150,0° (5 h) ✓ | 1.0000 | +150,0° ✓ |

O sea: acertaba los extremos y el centro, y se desviaba **10° (20 min de reloj)** en las
otras cuatro; además la serigrafía vieja (`D_THR`, 5 cifras) no tenía «−5» ni «−15».

**Solución: taper nuevo `TAP_MAPDEC`** — interpolación lineal a trozos con la tabla de
valores **decreciente** (el eje va al revés), exactamente el caso del Q.  Para no duplicar
código, `qPos/qVal` se han generalizado a **`decPos(v,V,N,n)/decVal(p,V,N,n)`** y `qPos/qVal`
son ahora llamadas a esas dos (matemática idéntica; `probe_dials` sigue exigiendo inversas
exactas al 1e‑16 y pasa).  Tablas en `layout.h`: `THR_VU` (VU del frontal), `THR_V` = VU − 18
(param dBFS), `THR_N` (posiciones del patrón) y `D_THR` con las 7 cifras pintadas.

**Qué NO cambia (importante):** el **valor del parámetro** sigue siendo **dBFS −38…−8**
con default **−8 = +10 VU** (mínima compresión, puntero a las 7 h).  `TAP_MAPDEC` es solo la
curva **ángulo ↔ valor del mando** (GUI: puntero, arrastre, rueda) — el DSP, lo que manda el
host y la ley del make-up (§35) no se tocan.  Consecuencia visual nueva: el «0» cae a las
**10h30**, no a las 12 h; **a las 12 h lo serigrafiado es «−5»**.

**Verificado** (`probe_dials`, sección 2b nueva): las 7 cifras pisan n = 0/.2/.35/.5/.65/.8/1
y sus ángulos −150/−90/−45/0/+45/+90/+150 exactos (<1e‑9); los textos pintados son
exactamente `+10 +5 0 -5 -10 -15 -20`; `THR_V == THR_VU − 18` en los 7 puntos;
`knobPos∘knobVal` inversa exacta (0 en 400 muestras); extremos del param en 7h/5h; a las 12 h
el dial lee −23 dBFS (−5 VU) y a las 10h30 −18 dBFS (0 VU).  Batería completa **19/19**, host
TODO OK, roundtrip 39/39 exacto.  Render: las 7 cifras caben sin solaparse (3 caracteres con
la talla reducida del pintor, `txtTick`).


## 37. RELEASE del compresor: .1 · .15 · .2 · .4 · 1 · 2 · 4 s (2‑dic)

**Dictado del titular:** «vamos con el release del compresor: **.1, .15, .2, .4, 1, 2, 4**».

**Por qué esta no podía ser log.** Las cifras no son progresión geométrica: .1→.15 es ×1,5,
.15→.2 es ×1,33, .2→.4 y 2→4 son ×2, pero .4→1 es ×2,5.  Con la ley log exacta que usábamos
(`TAP_LOG`, 0,1…4 s) el puntero solo acertaba los extremos; medido con el propio `knobPos`:

| s | param | n log | ángulo log | hora | n nueva | ángulo nuevo |
|---|---|---|---|---|---|---|
| .1 | 0,10 | 0.0000 | −150,0° | **7 h** ✓ | 0.0000 | −150,0° ✓ |
| .15 | 0,15 | 0.1099 | −117,0° | **8h06** | 0.2000 | −90,0° = **9 h** |
| .2 | 0,20 | 0.1879 | −93,6° | **8h53** | 0.3500 | −45,0° = **10h30** |
| .4 | 0,40 | 0.3758 | −37,3° | **10h45** | 0.5000 | 0,0° = **12 h** |
| 1 | 1,00 | 0.6242 | +37,3° | **1h15** | 0.6500 | +45,0° = **1h30** |
| 2 | 2,00 | 0.8121 | +93,6° | **3h07** | 0.8000 | +90,0° = **3 h** |
| 4 | 4,00 | 1.0000 | +150,0° | **5 h** ✓ | 1.0000 | +150,0° ✓ |

**Hecho**: `TAP_MAP` con `REL_V = {.1,.15,.2,.4,1,2,4}` y `REL_N = {0,.2,.35,.5,.65,.8,1}`
(valores **crecientes**, como RATIO/HPF; el otro caso, eje invertido, es `TAP_MAPDEC` del
THRESHOLD).  Lineal a trozos entre las 7 cifras y exacto en ellas.  El **param no cambia**:
0,1…4 s con default **0,1 s a las 7 h**; solo es la curva ángulo↔valor del mando, o sea que
ataque/release reales del DSP y lo que manda el host siguen intactos.

**Trampa evitada (y vigilada en el probe):** `D_REL` la usaban **los dos** releases (comp y
expansor).  Al cambiar la tabla para el compresor, el release del expansor —que sigue con
`TAP_LOG`— se habría pintado las cifras en posiciones falsas (la misma clase de bug del Q).
Se le ha dado **tabla propia `D_EXPREL`** (.1/.5/1/2/4 en las posiciones log exactas) y
`probe_dials` comprueba que **no comparten puntero de tabla**.  El release del expansor queda
**pendiente del dictado** del titular; cuando se numere, se le pasa `REL_V/REL_N` + `TAP_MAP`.

**Verificado** (`probe_dials` §2c): las 7 cifras pisan n y ángulos exactos (<1e‑9), textos
pintados `​.1 .15 .2 .4 1 2 4`, `knobPos∘knobVal` inversa exacta en 400 muestras, 0,1 s en 7 h
y 4 s en 5 h, a las 12 h lee **.4 s** y a las 1h30 lee **1 s**; release del expansor con
`TAP_LOG` + `D_EXPREL` de 5 puntos.  Batería **19/19** (y `probe_mk` en los modos legacy y
K=1), host TODO OK, roundtrip 39/39.  Render: las 7 cifras caben; la «F» del FAST y su LED no
se solapan con el «.1».


## 38. THRESHOLD del expansor: −30 · −25 · −20 · −12 · −4 · +5 · +10 VU (2‑dic)

**Dictado del titular:** «el threshold del expansor: **−30, −25, −20, −12, −4, +5, +10**».
Pasos **desiguales** (5, 5, 8, 8, 9, 5 dB) — fiel a la mesa, donde la escala del expansor se
comprime en la parte alta.  Con la ley lineal (`TAP_LIN`, −30…+10 VU) el puntero solo
acertaba los extremos y el «−4»; medido con el propio `knobPos`:

| VU | param (dBFS) | n lineal | ángulo antes | hora | n nueva | ángulo nuevo |
|---|---|---|---|---|---|---|
| −30 | −48 | 0.0000 | −150,0° | **7 h** ✓ | 0.0000 | −150,0° ✓ |
| −25 | −43 | 0.1250 | −112,5° | **8h15** | 0.2000 | −90,0° = **9 h** |
| −20 | −38 | 0.2500 | −75,0° | **9h30** | 0.3500 | −45,0° = **10h30** |
| −12 | −30 | 0.4500 | −15,0° | **11h30** | 0.5000 | 0,0° = **12 h** |
| −4 | −22 | 0.6500 | +45,0° | **1h30** ✓ | 0.6500 | +45,0° ✓ |
| +5 | −13 | 0.8750 | +112,5° | **3h45** | 0.8000 | +90,0° = **3 h** |
| +10 | −8 | 1.0000 | +150,0° | **5 h** ✓ | 1.0000 | +150,0° ✓ |

**Hecho**: `TAP_MAP` con `EXPTH_V = {−48,−43,−38,−30,−22,−13,−8}` dBFS (= VU − 18) y
`EXPTH_N = {0,.2,.35,.5,.65,.8,1}`, más `D_EXPTHR` con las 7 cifras.  **El param no cambia**
(−48…−8 dBFS, default −48 = −30 VU a las 7 h, la ley de puerta/expansor y la histéresis de
5 dB intactas); solo la curva ángulo↔valor del mando.

**Ojo con la dirección del eje** — y por eso hay un check explícito: este THRESHOLD va en el
sentido **normal** (−30 VU a las 7 h y +10 VU a las 5 h, sube con el puntero), mientras el del
**compresor** va **invertido** (+10 VU a las 7 h).  `probe_dials` comprueba los dos sentidos
con la ley de cada mando, porque los dos mandos se llaman «THRESHOLD» y es fácil liarlos.

**Verificado** (`probe_dials` §2d): las 7 cifras pisan n y ángulos exactos (<1e‑9), textos
pintados `−30 −25 −20 −12 −4 +5 +10`, `EXPTH_V == EXPTH_VU − 18`, inversas exactas en 400
muestras, extremos en 7h/5h, a las 12 h lee **−12 VU (−30 dBFS)** y a las 10h30 **−20 VU
(−38 dBFS)**; default −30 VU = 7 h añadido a la lista de defaults de fábrica.  Batería
**19/19**, host TODO OK, roundtrip 39/39.  Render: las 7 cifras caben sin solaparse.


## 39. RANGE del expansor: 0 · 5 · 10 · 20 · 30 · 35 · 40 dB (2‑dic)

**Dictado del titular:** «el range del expansor: **0, 5, 10, 20, 30, 35, 40**».  Pasos
desiguales (5, 5, 10, 10, 5, 5 dB): la parte alta —el cierre casi total tipo gate— va más
apretada, como en la mesa.

**Lo que hacía `TAP_LIN` (0…40 dB).** Medido con el propio `knobPos`, acertaba 0, 20 y 40 y
fallaba las otras cuatro:

| dB | n lineal | ángulo antes | hora | n nueva | ángulo nuevo |
|---|---|---|---|---|---|
| 0 | 0.0000 | −150,0° | **7 h** ✓ | 0.0000 | −150,0° ✓ |
| 5 | 0.1250 | −112,5° | **8h15** | 0.2000 | −90,0° = **9 h** |
| 10 | 0.2500 | −75,0° | **9h30** | 0.3500 | −45,0° = **10h30** |
| 20 | 0.5000 | 0,0° | **12 h** ✓ | 0.5000 | 0,0° ✓ |
| 30 | 0.7500 | +75,0° | **2h30** | 0.6500 | +45,0° = **1h30** |
| 35 | 0.8750 | +112,5° | **3h45** | 0.8000 | +90,0° = **3 h** |
| 40 | 1.0000 | +150,0° | **5 h** ✓ | 1.0000 | +150,0° ✓ |

**Hecho**: `TAP_MAP` con `RNG_V = {0,5,10,20,30,35,40}` y `RNG_N = {0,.2,.35,.5,.65,.8,1}`, y
`D_RANGE` con las 7 cifras.  El **param no cambia** (0…40 dB, default **0 = inactivo a las
7 h**): la ley de cierre del gate/expansor, la histéresis y el resto del DSP intactos; solo
la curva ángulo↔valor del mando.

**Verificado** (`probe_dials` §2e): las 7 cifras pisan n y ángulos exactos (<1e‑9), textos
pintados `0 5 10 20 30 35 40`, inversas exactas en 400 muestras, 0 dB en 7 h y 40 dB en 5 h,
a las 12 h lee **20 dB** y a las 10h30 **10 dB**; default añadido a la lista de defaults de
fábrica («RANGE 0 dB (inactivo) = 7 h»).  Batería **19/19**, host TODO OK, roundtrip 39/39.
Render: las 7 cifras caben sin solaparse.


## 40. RELEASE del expansor: las mismas 7 cifras (y el caso de la tabla compartida, 2‑dic)

**Dictado del titular:** release del expansor «**.1, .15, .2, .4, 1, 2, 4**» — idéntico al del
compresor.  En la mesa los dos potenciômetros de release son el mismo componente (0,1…4 s),
así que el frontal y la ley deben ser los mismos: `TAP_MAP` con **`REL_V/REL_N`** y la tabla
**`D_REL`** del compresor.  Se ha **borrado `D_EXPREL`** (la tabla log de 5 cifras .1/.5/1/2/4
que tenía el expansor).

**Por qué había que borrarla y no solo cambiarla.** `D_REL` la compartían los dos releases
con **leyes distintas** (`TAP_LOG` el expansor, `TAP_MAP` el compresor) desde el paso anterior.
Eso ya pintaba las cifras del expansor en ángulos ajenos a su ley — la misma clase de bug del
Q (§31).  Con las 7 cifras nuevas y la ley log, medido con `knobPos`, «.15» habría caído a las
**8h06**, «.4» a las **10h45** y «1» a las **1h15** (lo imprime el probe como dato).  Ahora los
dos mandos llevan **la misma ley con la misma tabla**, que es lo único coherente.

**Regla que queda fijada y vigilada** (nuevo check general en `probe_dials`):
> dos mandos **no pueden compartir tabla de serigrafía si tienen leyes distintas**;
> compartirla solo es legítimo cuando comparten también la ley.

El check recorre toda la tabla `KNOBS` y cuenta los pares que comparten puntero `ticks` con
`taper` distinto — ahora da **0**.  Y se comprueba explícitamente que los dos releases usan
`taper`, `ticks`, `mapv` y `mapn` idénticos, para que si alguien separa las leyes en el
futuro, el probe avise antes de pintar cifras falsas.

**Verificado** (`probe_dials` §2f): las 7 cifras del expansor pisan n y ángulos exactos
(<1e‑9), 0,1 s en 7 h y 4 s en 5 h, a las 12 h lee **.4 s**, inversas exactas en 400 muestras;
default 0,1 s = 7 h (ya estaba en la lista de fábrica).  El param no cambia (0,1…4 s): la
balística del expansor y su interacción con RANGE quedan intactas.  Batería **19/19**, host
TODO OK, roundtrip 39/39.  Render: caben las 7 cifras y la «F» del FAST del expansor no se
solapa con el «.1».


## 41. Frecuencia de AGUDOS (perilla roja): 1.5 · 2 · 5 · 8 · 10 · 14 · 16 kHz (2‑dic)

**Dictado del titular:** «la de agudos (la roja): **1.5, 2, 5, 8, 10, 14, 16**».

**La serigrafía de la mesa no es geométrica** (1,5→2 es ×1,33; 2→5 ×2,5; 5→8 ×1,6; 10→14
×1,4), así que la ley `TAP_LOG` exacta (1500…16000 Hz) no podía pisar esas 7 cifras.  Medido
con el propio `knobPos` (lo imprime `probe_dials`):

| kHz | n log | ángulo antes | hora | n nueva | ángulo nuevo |
|---|---|---|---|---|---|
| 1.5 | 0.0000 | −150,0° | **7 h** ✓ | 0.0000 | −150,0° ✓ |
| 2 | 0.1215 | −113,5° | **8h13** | 0.2000 | −90,0° = **9 h** |
| 5 | 0.5086 | +2,6° | **12h05** | 0.3500 | −45,0° = **10h30** |
| 8 | 0.7072 | +62,2° | **2h04** | 0.5000 | 0,0° = **12 h** |
| 10 | 0.8014 | +90,4° | **3h01** | 0.6500 | +45,0° = **1h30** |
| 14 | 0.9436 | +133,1° | **4h26** | 0.8000 | +90,0° = **3 h** |
| 16 | 1.0000 | +150,0° | **5 h** ✓ | 1.0000 | +150,0° ✓ |

**Hecho**: `TAP_MAP` con `HFF_V = {1500, 2000, 5000, 8000, 10000, 14000, 16000}` Hz y
`HFF_N` del patrón; `D_HFF` con las 7 cifras.  El **param sigue en Hz** (1500…16000) y el DSP
come Hz reales: la ley del estante de agudos no se toca; solo la curva ángulo↔valor del mando.

**Efecto colateral en el DEFAULT (avisado y fijado en el probe).** El default histórico es
**4900 Hz = centro LOGARÍTMICO** del rango, que con la ley log caía justo a las 12 h (era la
convención de §2.2: «todas las perillas del EQ al centro»).  Con la ley a trozos, 4900 Hz →
n = 0,2 + 0,15·(4900−2000)/3000 = **0,345 → −46,5° = 10h27**, porque a las 12 h ahora hay una
cifra serigrafiada: **8 kHz**.  No hemos movido el default (no cambia el sonido de apertura),
pero **queda pendiente de decisión del titular**: default en la cifra de las 12 h (8 kHz) o
dejar 4,9 kHz.  `probe_dials` fija −46,5° en dos sitios (sección 2g y la lista de defaults)
para que cualquier cambio sea intencional y visible.

**Verificado** (`probe_dials` §2g): las 7 cifras pisan n y ángulos exactos (<1e‑9), textos
pintados `1.5 2 5 8 10 14 16`, `knobPos∘knobVal` inversa exacta en 400 muestras, extremos 1,5
kHz en 7 h y 16 kHz en 5 h, a las 12 h lee **8 kHz** y a las 10h30 **5 kHz**.  Batería
**19/19**, host TODO OK, roundtrip 39/39.  Render: las 7 cifras caben; el puntero del default
se ve entre «5» y las 10h30, coherente con 10h27.


## 42. Default de HF Freq: **8 kHz** (regla: toda la EQ arranca a las 12 h) — 2‑dic

Cierre de la pregunta abierta en §41.  **Dictado del titular:** «default 8 kHz, siempre por
defecto todas las perillas de la EQ a las 12 h».  Ese queda como criterio general del proyecto:

> **El default de cada mando del EQ es la cifra serigrafiada que cae a las 12 h.**  Con leyes
> log coincidía con el centro logarítmico del rango; con las leyes a trozos (`TAP_MAP` /
> `TAP_QMAP`) coincide con la marca serigrafiada del centro del dial.

**Cambio**: `PARAM_DEFS["HF Freq"].def` **4900 → 8000 Hz** (`src/params.h`).  8 kHz es la cifra
de las 12 h de la ley nueva (1.5/2/5/**8**/10/14/16), así que el puntero del default cae a
**0,0° exacto** (con 4900 Hz se iba a −46,5° = 10h27).

**Consecuencia audible** (la única del cambio): con GAIN 0 la respuesta sigue siendo plana,
así que al abrir el plugin no suena distinto; pero en cuanto se mueve la ganancia de agudos,
el estante/campana actúa centrado en **8 kHz** — una octava más arriba que antes, que es además
lo que espera quien mira el frontal.

**Resto de la EQ** con la misma regla: HMF 2050 / LMF 707 / LF 116 Hz siguen con ley log y
caen a las 12 h (desvío <0,04°) ✓; **al numerarlos se les pondrá el default en la cifra de sus
12 h**.  GANANCIAS 0 dB = 12 h ✓ y Q **1.5** = 12 h ✓ (cifra serigrafiada, §31).

**Verificado**: `probe_dials` §2g imprime `default 8000 Hz -> 12h00 (+0.00 deg)` y comprueba
que el default es la cifra de las 12 h; la lista de defaults de fábrica exige `HF freq 8 kHz =
12 h` con tolerancia 1e‑9.  **Ningún probe dependía del valor 4900**: batería **19/19**, host
TODO OK, roundtrip 39/39, instalado idéntico en build y `~/.clap`.  Render: el puntero rojo
apunta exacto al «8» de las 12 h.


## 43. Frecuencia de MEDIOS ALTOS (verde): .6 · .8 · 1.5 · 3 · 4.5 · 6 · 7 kHz (2‑dic)

**Dictado del titular:** la de medios altos «**.6, .8, 1.5, 3, 4.5, 6, 7**».  Tampoco es
progresión geométrica (.6→.8 ×1,33; .8→1.5 ×1,875; 1.5→3 ×2; 3→4.5 ×1,5; 6→7 ×1,17), así que
la `TAP_LOG` de 600…7000 Hz solo acertaba los extremos.  Medido con `knobPos` (lo imprime
`probe_dials` con la columna «log antigua»):

| kHz | n log | ángulo antes | hora | n nueva | ángulo nuevo |
|---|---|---|---|---|---|
| .6 | 0.0000 | −150,0° | **7 h** ✓ | 0.0000 | −150,0° ✓ |
| .8 | 0.1171 | −114,9° | **8h10** | 0.2000 | −90,0° = **9 h** |
| 1.5 | 0.3730 | −38,1° | **10h44** | 0.3500 | −45,0° = **10h30** |
| 3 | 0.6551 | +46,5° | **1h33** | 0.5000 | 0,0° = **12 h** |
| 4.5 | 0.8202 | +96,0° | **3h12** | 0.6500 | +45,0° = **1h30** |
| 6 | 0.9373 | +131,2° | **4h22** | 0.8000 | +90,0° = **3 h** |
| 7 | 1.0000 | +150,0° | **5 h** ✓ | 1.0000 | +150,0° ✓ |

**Hecho**: `TAP_MAP` con `HMFV_V = {600, 800, 1500, 3000, 4500, 6000, 7000}` Hz y `HMFV_N` del
patrón; `D_HMF` con las 7 cifras (.6/.8/1.5/3/4.5/6/7).  Param en Hz intacto (600…7000).

**Default por la regla de §42**: **3 kHz**, la cifra serigrafiada a las 12 h.  El anterior,
2050 Hz (centro log), con la ley nueva se habría ido a **−28,50° = 11h03** — medido —, o sea
una posición sin cifra en el frontal.  Con 3 kHz el puntero del default cae a **0,00° exacto**.  Audible: con GAIN 0 sigue sonando plano; al mover la ganancia
de medios-altos la campana arranca centrada en 3 kHz en vez de 2,05 kHz (≈ ½ octava más arriba).

**Reutilización de la verificación** (novedad de esta sesión): las comprobaciones de un dial de
7 cifras se han factorizado en **`check7Marks()`** dentro de `probe_dials` — pisa las 7
posiciones, números pintados = dictados, text→valor, inversas exactas, extremos y la cifra de
las 12 h — y sirve ya para HMF y para los que faltan (LMF/LF).  Imprime además dónde habrían
caído las cifras con la ley log, que es la prueba de por qué había que cambiar la ley.

**Verificado**: `probe_dials` §2h (todo exacto, `default 3000 Hz -> 12h00 (+0.00 deg)`) + la
lista de defaults de fábrica (`HMF freq 3 kHz = 12 h`, tol 1e‑9).  Batería **19/19** (ningún
probe dependía de 2050), host TODO OK, roundtrip 39/39, instalado idéntico.  Render: el puntero
verde apunta al «3» de las 12 h y las 7 cifras caben.


## 44. Frecuencia de MEDIOS BAJOS (azul): .2 · .3 · .8 · 1 · 1.5 · 2 · 2.5 kHz (2‑dic)

**Dictado del titular:** LMF «**.2, .3, .8, 1, 1.5, 2, 2.5**».  Sin progresión geométrica
(.2→.3 ×1,5; .3→.8 ×2,67; 1→1.5 ×1,5; 2→2.5 ×1,25), así que la `TAP_LOG` de 200…2500 Hz solo
acertaba los extremos.  Medido con `knobPos` (columna «log antigua» de `probe_dials`):

| kHz | n log | ángulo antes | hora | n nueva | ángulo nuevo |
|---|---|---|---|---|---|
| .2 | 0.0000 | −150,0° | **7 h** ✓ | 0.0000 | −150,0° ✓ |
| .3 | 0.1605 | −101,8° | **8h36** | 0.2000 | −90,0° = **9 h** |
| .8 | 0.5489 | +14,7° | **12h29** | 0.3500 | −45,0° = **10h30** |
| 1 | 0.6372 | +41,2° | **1h22** | 0.5000 | 0,0° = **12 h** |
| 1.5 | 0.7978 | +89,3° | **2h59** | 0.6500 | +45,0° = **1h30** |
| 2 | 0.9117 | +123,5° | **4h07** | 0.8000 | +90,0° = **3 h** |
| 2.5 | 1.0000 | +150,0° | **5 h** ✓ | 1.0000 | +150,0° ✓ |

**Hecho**: `TAP_MAP` con `LMFF_V = {200,300,800,1000,1500,2000,2500}` Hz y `LMFF_N` del patrón;
`D_LMF` con las 7 cifras.  Param en Hz intacto (200…2500).  La verificación es la helper
`check7Marks()` (§43), que además imprime la columna log.

**Default por la regla de §42**: **1 kHz** (antes 707 Hz = centro log, que con la ley nueva se
iba a +8,4° ≈ 12h17, sin cifra en el frontal).  Con 1 kHz el puntero cae a **0,00° exacto**.
Audible: con GAIN 0 sigue plano; al mover la ganancia de medios-bajos la campana arranca en
1 kHz en vez de 707 Hz (≈ ⅖ octava más arriba).

**DRIVE**: el titular decide **no tocarlo** («ya está bien como está») — queda cerrado en el
paso 4 sin cambios; su dial sigue OFF (7 h) → 100 %, con la ley y el modelo que están en
ESPEC/CIRCUITO.

**Verificado**: `probe_dials` §2i (`default 1000 Hz -> 12h00 (+0.00 deg)`, todo exacto <1e‑9) +
lista de defaults (`LMF freq 1 kHz = 12 h`, tol 1e‑9).  Batería **19/19** (ningún probe dependía
de 707), host TODO OK, roundtrip 39/39, instalado idéntico.  Render: el puntero azul apunta al
«1» de las 12 h y las 7 cifras caben.


## 45. Frecuencia de GRAVES (gris): 30 · 50 · 100 · 200 · 300 · 400 · 450 Hz — **cierra el paso 4** (2‑dic)

**Dictado del titular:** LF «**30, 50, 100, 200, 300, 400, 450**» — el último dial por numerar.
Antes tenía 6 cifras con `TAP_LOG`; la nueva serie tampoco es geométrica (30→50 ×1,67; 50→100
×2; 100→200 ×2; 200→300 ×1,5; 400→450 ×1,125) y añade el **400**, que no estaba serigrafiado.
Medido con `knobPos` (columna «log antigua» de `probe_dials`):

| Hz | n log | ángulo antes | hora | n nueva | ángulo nuevo |
|---|---|---|---|---|---|
| 30 | 0.0000 | −150,0° | **7 h** ✓ | 0.0000 | −150,0° ✓ |
| 50 | 0.1886 | −93,4° | **8h53** | 0.2000 | −90,0° = **9 h** |
| 100 | 0.4446 | −16,6° | **11h27** | 0.3500 | −45,0° = **10h30** |
| 200 | 0.7005 | +60,2° | **2h00** | 0.5000 | 0,0° = **12 h** |
| 300 | 0.8503 | +105,1° | **3h30** | 0.6500 | +45,0° = **1h30** |
| 400 | 0.9565 | +137,0° | **4h34** | 0.8000 | +90,0° = **3 h** |
| 450 | 1.0000 | +150,0° | **5 h** ✓ | 1.0000 | +150,0° ✓ |

**Hecho**: `TAP_MAP` con `LFF_V = {30,50,100,200,300,400,450}` Hz y `LFF_N` del patrón; `D_LFF`
con las 7 cifras.  Param en Hz intacto (30…450).  Verificación con `check7Marks()` (§43).

**Default por la regla de §42**: **200 Hz** (antes 116 Hz = centro log, √(30·450) = 116,19, que
con la ley nueva se habría ido a +34,5° ≈ 1h09, sin cifra en el frontal).  Con 200 Hz el puntero
cae a **0,00° exacto**.  Audible: con GAIN 0 sigue plano; al mover la ganancia de graves el
estante/campana arranca en 200 Hz en vez de 116 Hz (≈ ¾ octava más arriba).

**Con esto queda CERRADO el paso 4** (numeración de todos los diales contra la referencia UAD):
HPF, LPF, RATIO, THRESHOLD comp/exp, RELEASE comp/exp, RANGE, los Q y las cuatro frecuencias del
EQ.  El único frente abierto del paso 4 era el **DRIVE**, y el titular lo ha **cerrado sin
cambios** («ya está bien como está»).  Queda, del paso 3, el repaso de la «F» del FAST contra la
numeración nueva (en los renders recientes se ve correcto; comprobar al cerrar el paso 3).

---

## 46. F6.4 — Techo REAL de Q = 4: param 0.5..4.0, ley de 6 puntos, serigrafía intacta (sesión 13)

Dictado del titular: «la mesa real llegaba a un factor Q de 4 aunque el número pintado
era 3; la idea es simular la mesa original lo mejor posible: mínimo .5 y máximo 4, sin
retocar interfaz». Fuentes: S2 Revival 4000 E, specs HMF/LMF **«Q 0.5 to 4»**; el memo
Rev.4 da ±18 dB en la «highest Q» — la Q máxima real es 4, no la pintada 3.

**Ley del puntero** (`QMAP_V/QMAP_N` en `layout.h`): de 5 puntos a **6**. El tramo
0.5…2 queda **intacto** (lo pedido por el titular: «dejar que la perilla actúe
correctamente entre .5 y 2 y concentrar en la parte baja el 3 y el 4 final»):

| n | ángulo | hora | Q real | frontal |
|---|---|---|---|---|
| 0.00 | −150° | **7 h** | **4.0** | pintado «3» → fachada |
| 0.20 | −90°  | **9 h** | **3.0** | sin número pintado |
| 0.35 | −45°  | 10h30 | 2.0 | «2» ✓ |
| 0.50 | 0°    | 12 h  | 1.5 (default de fábrica) | «1.5» ✓ |
| 0.65 | +45°  | 1h30  | 1.0 | «1» ✓ |
| 1.00 | +150° | 5 h   | 0.5 | «.5» ✓ |

La serigrafía `D_Q` **no cambia una coma** (UAD: 3/2/1.5/1/.5). El «3» de las 7 h es
**fachada**: al fondo del pote el Q real es 4 — exactamente lo que hace la mesa
(serigrafa 3, llega eléctricamente a 4). El 3 real cae a las 9 h, donde solo hay punto.

- **Param** (`params.h`): 0.5..**4.0** (HMF Q y LMF Q). El host/automation pone valores
  intermedios exactos; `text_to_value` acepta «4» y rechaza «4.5» (host.cpp).
- **Techo de campana** (Rev.4): 15 dB en Q 0.5 → 18 dB en **Q 4** (`eqBellCeilForQ` lee
  el min/max del param; antes el 18 caía en 3.0). Medido en `probe_eq`: Q0.5→15.00,
  Q1.75→**16.07**, Q3→**17.14**, Q4→**18.00**; monótono 0.5..4; espejo −15 (Q0.5);
  end-to-end (+18 pedido): 17.1 dB en Q3 y 18.0 en Q4. Ancho de campana HMF −15 dB:
  BW−3 Q3→0.52 oct y **Q4 más estrecho** (check nuevo).
- `probe_dials` (checks nuevos): el puntero pisa los 6 puntos exactos; los números
  pintados 2/1.5/1/.5 pisan su posición exacta; y el **desvío conocido** «fondo del pote
  (pintado '3') = Q real 4; el 3 cae a las 9 h» se comprueba explícitamente para que no
  se cuele como bug de la ley (misma filosofía que el HPF 350 Hz de dial / 500 Hz param).
- **GUI: cero cambios**. Audio: solo afecta a Q>3 (antes inalcanzable) y al escalado
  15→18 (para un Q dado <4 el techo queda algo más bajo que antes: Q3 17.1 vs 18).
  Batería 19/19 + host + RT 39/39 byte-idéntico; install hash único.

---

## 47. Orden EQ/FLT en el sidechain cuando ambos van al SC (sesión 13)

Hallazgo al explicar el ruteo al titular: con `EQ DYN SC` + `FLT DYN SC` a la vez, nuestro
`scOf()` (dsp.h) aplicaba **EQ→FLT**, y las fuentes dicen lo contrario — S2 Revival / S5
XLogic: *"Filters and/or EQ can be assigned to the side-chain; if both, the **Filters
precede the EQ**"*.

- **Corregido**: `scOf` aplica ahora **FLT→EQ**.
- **Honestidad física**: ambas etapas del key son LTI en cascada → conmutan (transferencia
  idéntica); el cambio **no altera el sonido**. Se corrige para que el código diga lo que
  dicen los manuales de la mesa.
- `probe_route` (check nuevo): senoidal 80 Hz a −3 dBFS con HPF fc=100 **al SC** y LF bell
  +18 **al SC** ⇒ el key ve −6.8 dB (HPF) → +18 dB (bell, Q fija, techo 18) = **+8.2 dBFS**;
  x = +20.2 (lineal) → GR = 0.875·20.2 = **17.68**; audio recta (ambos fuera, MK = 0 porque
  el umbral +6 VU queda por encima de la referencia): out = −3 + MK − 17.68.  Medido −21.2
  (≈0.5 dB de GR extra por el ripple RMS del detector con tono a 80 Hz, el mismo sesgo que
  en «FLT to SC»).  El check discrimina que **ambas** etapas estén en el key (sin EQ: GR
  1.93 → out ~16 dB más alto; sin FLT: GR 23.6 → out ~6 dB más bajo) y que ninguna toque el
  audio.  El ORDEN en sí no es medible por nivel (conmutatividad LTI): se vigila la
  presencia y se documenta el orden.

---

## 48. F6.7 — Hombro de overshoot/undershoot del estante (sesión 13; A/B XXL_EQ_SHELF_OS)

Petición del titular: implementar el «overshoot/undershoot at the turnover frequency» que
SSL cita para los estantes de la familia '242 (S1 Channel Strip Guide / ORIGIN / Duality).

**Contexto honesto**: al releer S1 entero, la frase sale al describir el conmutador E/G de
Duality («…switch between E Series and G Series curves. **This offers** steeper shelving
curves with undershoot/overshoot…»), o sea describe sobre todo las curvas **G**.  Lo que sí
es medible del 242: la **traza bx242 (S12)** de la curva LF (100 Hz ±15 dB) muestra frente a
nuestro estante de 1er orden un **hombro de signo contrario a la ganancia**:

| curva (dial 100 Hz, ajuste +16.25) | residuo traza−1P en la zona 200–300 Hz |
|---|---|
| boost +15 | **−0.6…−0.8 dB** |
| corte −15 | **+0.7…+0.9 dB** (espejo) |

**Modelo implementado** (`dsp.h`, segunda etapa por banda `EqBand::bqOs`): un **peaking RBJ
(Q = 1) en serie** con el estante, en `2.4·fc` (LF) o `fc/2.4` (HF), con ganancia
`−FRAC·gain` (FRAC = 0.05 → ∓0.75 dB con el pote a 15 dB).  Etapa siempre en el camino
(identidad con BELL, FRAC=0 o gain=0) → la conmutación shelf↔bell entra en el crossfade de
6 ms existente sin pasos extra; `probe_eq_pop` (transitorios ≤6 dB) pasa con el A/B puesto.
La **SC usa la misma cadena** (`eqS`), y el crossfade de reconfigura copia también las
etapas OS (`lfXo…`).

**rms contra la traza** (con el ajuste de ganancia de bx, como en §10): boost **0.37 → 0.25**,
corte **0.52 → 0.39** dB; máx. desvío en la zona de esquina 0.6 dB.  La falda del peaking
sesga la meseta ~0.4 dB dentro de la zona de transición del propio estante (incluido en el
ajuste).  **HF**: sin traza útil (ley del dial de bx, §24.3); espejo por simetría, anotado
como supuesto.

**A/B**: `XXL_EQ_SHELF_OS=<frac>` (0…0.2).  **DEFECTO = 0.05 (CON hombro) — aprobado en vivo
por el titular el 2‑dic (sesión 13) tras oirlo en REAPER con `XXL_EQ_SHELF_OS=0.05 ./ab.sh`**.
`XXL_EQ_SHELF_OS=0` recupera el estante de 1er orden puro (el comportamiento aprobado en F5).
Criterio de fidelidad que decidió el cambio: el hombro es lo que muestran **la única curva
medida del '242** (traza bx242, S12) y el **manual de consola S6** (estantes 12 dB/oct = red
de 2º orden, que es la clase de red con rodilla real); el memo Rev.4 (1er orden) describe la
pendiente, no la forma junto a la rodilla, y está en conflicto documentado con S6 (§8).  La
cautela sigue de pie: la traza es un proxy y el conflicto 6 vs 12 dB/oct solo lo cerraría el
esquema a nivel de circuito.

Checks nuevos en `probe_eq` (se ejecutan solos según el modo): con OS=0 la etapa es
identidad exacta; con el defecto 0.05 el hombro pisa −0.75 dB en 2.4·fc (LF boost), +0.75
espejo (corte), −0.75 en fc/2.4 (HF), mesetas ~intactas (tol 0.5) y BELL sin tocar.  Batería
completa verde en defecto (con hombro) **y** con `XXL_EQ_SHELF_OS=0` (viejo) + host + RT
39/39 byte-idéntico + install hash único.

---

## 49. OS conmutable de verdad + subida de etiquetas (sesión 13, 2-dic; OK en vivo)

**OS (opción 2 del titular)**. Hallazgo previo: el parámetro `P_OS` (id 36, clic en el logo
APOLO) **no lo leía el DSP** — el OS ×4 del DRIVE corría siempre por dentro y el cartel
"OS x4" era decorativo (la ESPEC §9 vieja prometía además un FIR polifásico global que nunca
existió). Ahora el botón manda:

| P_OS | camino del DRIVE | imagen 18 kHz (10 kHz @ −0.4 dBFS, drive 1.0, sr 48 k) |
|---|---|---|
| 1 (DEFECTO) | ×4 interp. lineal + clipper + 2×Butterworth 20 kHz | **−27.1 dB rel H1** |
| 0 | etapa directa a tasa base, sin interpolador ni LP | **−11.0 dB rel H1** |

El **defecto es ON** para conservar el sonido aprobado; con off el alias es audible (16 dB de
diferencia). Conmutar en caliente: crossfade 3 ms desde la salida congelada de la ruta vieja
(`osX/osHold`, técnica de la polaridad). **Trampa medida**: soltar el duck de presencia
(`driveW=0`) en lugar del crossfade da **+27 dB de click** (el paso a raw de golpe es mayor
que el propio cambio de OS); `probe_toggles` vigila los dos sentidos del toggle (ahora
+0.2 dB sobre el slew). `probe_drive` sección H mide la tabla de arriba (Goertzel bins 1000/1800,
estéreo: ojo, `XxlDSP::process` lee siempre 2 entradas — el primer intento con 1 vía voló el
proceso). GUI: "OS x4" solo pintado con OS on (rojo); apagado = logo blanco sin cartel.

**Etiquetas (pasos 9 y 10 de F6.2, solo GUI)**: nombres de mando de `cy+r+18` a
**`cy+r+11.5`** (los números 7h/5h van a los lados, el centro está libre); `ldy=−4` de
HPF/LPF a **0** (con la subida global doblegaban y quedaban altas); serigrafía **EXPAND
392→385** (punto medio RANGE/RELEASE, espejo de COMPRESS=238); fuera la etiqueta «APOLO XXL
4k E» del pie del panel 1.  Render mando a mando + OK en vivo del titular: «ahora sí, todo
está bien».  (Lección de protocolo: tras el último retoque **no instalé** antes de reiniciar
REAPER y el titular no vio nada — `./build.sh install` + hash único antes del visto bueno.)

### 49.1 Addendum mismo 2-dic — el botón OS se DEROGA: OS fijo ×4, logo sin rojo ni cartel

Mismo día, cambio de idea del titular: el oversampling va **siempre** (mientras DRIVE esté
encendido) y desaparecen el halo rojo del logo, el cartel "OS x4" y el clic del logo.  Estado
final:

- `DriveStage::configure` → `os = driveOs()` sin conmutación; LP anti-alias siempre en el
  camino; borrados `osEnable/osWas/osX/osHold/osRamp` y el bloque de crossfade del process.
- GUI: "APOLO" siempre blanco; fuera el handler del clic del logo; fuera el cartel.
- **P_OS (id 36) se conserva INERTE**: no lo lee el DSP; `value_to_text` = "OS x4 always on
  (retired)".  Se mantiene el slot a propósito: borrarlo correría los ids 37/38 (x3//3) y
  rompería estados guardados (`roundtrip.sh` y presets del proyecto de prueba).
- Tests: fuera los dos casos del toggle de `probe_toggles`; `probe_drive` H se queda midiendo
  la imagen de 18 kHz del OS fijo (≤ −20 dB; con ×1 directo subía a −11 dB — evidencia
  guardada).  Batería 19/19 + host + RT 39/39 (P_OS sigue viaja y vuelve en el estado,
  inerte) + install hash único.
- Toda la maquinaria del toggle (crossfade congelado, mediciones) queda descrita arriba y en
  ESPEC §9: si algún día se quisiera revivir un "ON/SAFE" honesto, está el camino trazado.
