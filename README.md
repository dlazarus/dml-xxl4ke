# DML XXL 4k E

> [!NOTE]
> **Nota del autor:** no sé programar. Este plugin está hecho íntegramente con *vibe coding* (lo escriben agentes de IA bajo mi dirección, y yo lo pruebo a diario en REAPER). Tampoco soy un experto en GitHub: tenlo en cuenta al leer el código; si abres un issue y tardo en responder, no es desidia — estoy aprendiendo. Mi intención es compartir: como amante del software libre, quiero que cualquiera pueda usarlo, clonarlo y mejorarlo.

<table><tr>
<td width="60%" valign="top">

**DML XXL 4k E** es un *channel strip* estéreo en formato **[CLAP](https://clap.audio)** para
**Linux (x86‑64)**: C++17 + Cairo, sin frameworks. Está inspirado en el canal de la mesa
**SSL SL 4000 E** (filtro + EQ "Black EQ" 242 + dinámica E), con las leyes de la EQ ajustadas
contra curvas públicas medidas (pole‑Q constante, estantes de 1er orden) y el *drive* del
transformador con **oversampling ×4**.

Tres paneles verticales al estilo de la mesa: **FILTROS + DINÁMICA**, **EQ** y **ENTRADA/SALIDA**.
La luz roja del logo "DML" indica el oversampling activo; los medidores (GATE|COMP y nivel de
salida con OVL) trabajan igual que en la mesa.

</td>
<td width="40%" valign="top" align="center">

<img src="docs/screenshot.png" alt="Frontal del DML XXL 4k E: filtros, EQ de 4 bandas, dinámica y sección de entrada/salida con LEDs y medidores en acción" width="210">

</td>
</tr></table>

## Qué trae

- **Filtros**: HPF y LPF con ruteo **DYN SC** / **TO INPUT**, como en el canal E.
- **EQ "242" de 4 bandas** (LF/HF shelving con conmutador BELL; HMF/LMF campana con Q variable):
  ley **pole‑Q constante** (`Q_rbj = Q_serigrafía / A`), estantes de 1 polo con meseta exacta y
  techo ±15/±18 dB según el memorando del 82E242.
- **Dinámica E**: compresor (RATIO/THRESHOLD/RELEASE + FAST) y **expander/gate** (RANGE, umbral,
  release, **F.AST**), botones **DYN / DYN IN / LINK** y medidor doble GATE|COMP.
- **DRIVE**: saturación de transformador con **oversampling ×4** (conmutable clicando el logo,
  sin clics audibles; el logo se enciende en rojo).
- **TRIM** de entrada (±20), **OUTPUT** (±20), inversión de fase (**Ø**) e **IN**, medidor de
  nivel con **OVL**.
- 39 parámetros, todos automatizables; presets por `clap.state` (round‑trip probado).
- Versión visible en la esquina inferior derecha del frontal (y en el descriptor CLAP).

## Requisitos

- **Linux x86‑64** con `libcairo` y `libX11` (cualquier distro de escritorio; la GUI funciona bajo **Wayland vía XWayland**).
- Host con soporte **CLAP**: probado en **REAPER 7.84+**. Otros hosts CLAP deberían funcionar; REAPER es la referencia.

## Instalación (usuario)

1. Descarga el zip de la [última release](../../releases) (p. ej. `dmlxxl4ke-v0.1.0-linux-x86_64.zip`).
2. Descomprime y copia `dmlxxl4ke.clap` a `~/.clap/`.
3. En REAPER: **Track → FX → Add → CLAP → DML XXL 4k E**.

## Compilar desde el código

Dependencias (Arch): `cmake gcc cairo libx11 pkg-config` (Debian/Ubuntu: `build-essential cmake libcairo2-dev libx11-dev pkg-config`).

```bash
./build.sh          # → build/dmlxxl4ke.clap + build/clap_host_test + probes
./build.sh install  # además copia a ~/.clap/
```

`build.sh` clona las cabeceras CLAP 1.2.9 en `third_party/clap` si faltan, compila y ejecuta el
**mini‑host de pruebas** (39 params, ruteo, audio, estado, render de GUI). Debe terminar con
`RESULTADO: TODO OK`.

## Pruebas sin DAW

```bash
cd ~/ruta/dml-xxl4ke              # desde la RAÍZ del repo (los probes usan rutas relativas)
python3 test/make_media.py        # regenera el material de prueba (Media/, no versionado)
python3 test/extract_scenes.py    # extrae las 10 escenas de test-xxl4ke.rpp
for p in build/probe_*; do ./$p; done   # batería de probes (EQ, dinámica, filtros, drive, VU…)
./build/clap_host_test build/dmlxxl4ke.clap
```

`test/render_gui.py` pinta el frontal a PNG con cualquier juego de parámetros y medidores
(`--drive 0.6 --meters -8,-3,1,-18`) — útil para pruebas y para las capturas del README.
`test/rt/roundtrip.sh` requiere REAPER headless (ida y vuelta de presets 39/39 exactos).

## Licencia y marcas

- Código: **GPL‑3.0** (ver `LICENSE`).
- **DML XXL 4k E es un proyecto independiente, educativo y no comercial.** Está *inspirado* en el
  canal SSL SL 4000 E; no está afiliado, autorizado ni respaldado por Solid State Logic. "SSL" es
  marca de Solid State Console Labs.
