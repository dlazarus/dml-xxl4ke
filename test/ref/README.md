# `test/ref/` — curvas de referencia del EQ '242 (trazado + ajuste)

**Qué es.** Herramienta de RE para decidir las *leyes* de la EQ con evidencia.
Traza pixel a pixel las curvas públicas del módulo **SSL 82E242** y ajusta modelos
(biquad RBJ peak / estante de 1er orden) contra ellas.

**Fuente de las curvas** (no son la mesa; son la emulación publicada más accesible
con curvas medidas — se usan como **proxy**):

- <https://midi-audio-expert.com/bx-console-ssl-4000-e-eq-curve-analysis>
  (capturas de **Bertom EQ Curve Analyzer** sobre **brainworx bx_console SSL 4000 E**,
  módulo 242). Los PNG se descargan a `img/` y **no van al repo** (`.gitignore`).

Requisitos: `python3` + `Pillow` + `numpy` (en este equipo: `~/.local/lib/.../python3.14`).

```sh
python3 test/ref/bx242_fit.py trace 1khz_boost_15db 100hz_boost_15db   # trazado + anchos
python3 test/ref/bx242_fit.py fit                                      # ajuste RBJ (f0, gain, Q)
python3 test/ref/bx242_fit.py law                                      # Q=q  vs  Q=q/A
python3 test/ref/bx242_fit.py shelf                                    # modelo de estante
```

## Hallazgos de la sesión 5 (2026-11-28) — implementados en `src/dsp.h`

### 1) Las campanas mantienen el **POLE-Q constante**: `Q_rbj = Q_silk / A`

Ajustando un biquad RBJ a cada curva, el `Q_RBJ` que reproduce la curva real **no** es
el número de la serigrafía, sino `Q_silk / A` con `A = 10^(|gain|/40)`:

| curva trazada | Q_fit | `Q_fit·A` | Q de serigrafía / memo |
|---|---|---|---|
| HMF 1 kHz **+6 dB** (Q 0.5) | 0.36 | **0.51** | 0.5 ✔ |
| HMF 1 kHz **+16 dB** (Q 0.5) | 0.20 | **0.50** | 0.5 ✔ |
| LMF 250 Hz **−16 dB** (Q media) | 0.43 | **1.09** | ~1.1 ✔ |
| HMF 1 kHz **−18 dB** (Q "sharp") | 1.52 | **4.35** | memo Rev.4: Q máx **4.5** ✔ |
| LF bell 100 Hz **+19 dB** | 0.68 | **2.06** | memo Rev.4: bell LF **1.7** ~✔ |

Error RMS total contra las 6 curvas: **ley vieja `Q=q` 21.56 dB → `Q=q/A` 11.59 dB**.

Con la ley vieja el *pole Q* valía `A·Q_silk`, o sea **la campana se estrechaba al subir
la ganancia**: +16 dB a Q 0.5 daba 1.24 oct de ancho (−3 dB) cuando la mesa da **2.43**.
Ese es el mecanismo de la queja de escucha «EQ demasiado agresiva» (picos altos y
punteados).  Con pole-Q constante el ancho solo cae un poco con la ganancia, como en las
curvas.  Anchos tras el cambio (`probe_eq`, checks `REF …`):

| banda | ancho −3 dB **referencia** | **nosotros** (antes) |
|---|---|---|
| HMF Q0.5 +15 | 2.43 oct | 2.62 (antes 1.24) |
| HMF Q0.5 +6 | 3.04 oct | 3.29 |
| LMF Q1.1 −15 | 1.27 oct | 1.32 |
| LF bell Q1.7 +15 | 0.74 oct | 0.89 |
| HF bell Q1.0 +15 | 1.56 oct | 1.15 |
| HMF Q3.0 −15 | 0.35 oct (su Q real ≈4.5) | 0.52 |

### 2) El estante es de **1er orden** y su esquina está en la frecuencia del dial

Ajuste RBJ de 2º orden: rms **3.1–3.4 dB**.  Estante de 1 polo + 1 cero con las esquinas
en `fc` y `B·fc` (LF) / `fc/B` y `fc` (HF), `B = 10^(|g|/20)`:

| curva | mejor ajuste | con la ganancia del dial |
|---|---|---|
| LF shelf 100 Hz **+15** | gain 16.25, **rms 0.37 dB** | rms 0.86 dB |
| LF shelf 100 Hz **−15** | gain −16.25, **rms 0.52 dB** | rms 0.94 dB |
| HF shelf 10 kHz +15 | no casa (rms 13.7) | — |

Detalles que salieron del trazado:

- **Boost y corte comparten las MISMAS esquinas** (la transición cuelga siempre hacia el
  lado contrario de la meseta).  Un estante RBJ clásico espeja también las esquinas y por
  eso su curva no casa.  Implementado en `setShelf1P()`: meseta = ganancia pedida **exacta**
  (±0.08 dB en todo el dial), lado lejano 0.00 dB, y `|H(dial)|² = (1+A²)/2`.
- **La curva HF de referencia no es un estante puro**: no casa con el espejo del LF y su
  meseta se aplana arriba.  Coincide con que el '242 lleva **detrás del EQ una etapa
  "HF FILTER" (T13: C43 68 n + C44 3n3 + doble pote 10 K LIN + conmutador**, CIRCUITO
  §11.2).  Trabajo futuro modelar T13; por ahora el estante HF es el espejo exacto del LF.
- **La ley del pote de bx pasa el dial por encima** (16.2–19.8 dB donde el pote dice 15).
  Es su ley, no la forma: **nosotros mantenemos el techo del memorando Rev.4**
  (shelf ±15 / bell ±18), que es la fuente primaria.  Por eso las tolerancias de los
  checks `REF … shelf` son 2.5 dB (5 dB en el HF) y no 1 dB.

### 3) Techo de campana según Q (memo Rev.4, cita literal)

`82E242 Rev.4` (transcrito en `docs/CIRCUITO.md` §11.1): *«HMF/IMF: ±15 dB (lowest Q) /
±18 dB (highest Q)»*.  Antes dábamos ±18 dB a cualquier Q.  Ahora el tope de las bandas de
Q variable (LMF/HMF) interpola **15 dB en Q 0.5 → 18 dB en Q 3.0** (`eqBellCeilForQ`).

## Perillas de A/B por entorno (sin recompilar, mismo esquema que `XXL_MK_FULL`)

| variable | qué hace | defecto |
|---|---|---|
| `XXL_EQ_PLAW=0` | apaga la ley pole-Q (vuelve a `Q_rbj = Q_silk`) | 1 (activa) |
| `XXL_EQ_BELL_DB=<6..24>` | techo de las campanas | 18 |
| `XXL_EQ_SHELF_DB=<6..24>` | techo de los estantes | 15 |
| `XXL_EQ_QGAIN=0` | apaga el techo según Q del Rev.4 | 1 (activa) |
| `XXL_EQ_BW=<0..1>` | ensancha la banda con la ganancia (sin base en el memo; solo ajuste por oído) | 0 |
| `XXL_EQ_SHELF_1P=0` | vuelve al estante RBJ de 2º orden | 1 (1er orden) |
| `XXL_EQ_SHELF_K=<0.1..10>` | esquina = K × frecuencia del dial | 1.0 |
