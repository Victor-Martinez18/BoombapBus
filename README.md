# Boombap Bus

Compresor de bus estilo consola británica de los 80 (VCA), inspirado en el flujo de trabajo de The Glue.
Formatos: **VST3** (Windows y macOS), **AU** (macOS) y una versión **Standalone**.

## Controles

| Control | Rango | Qué hace |
|---|---|---|
| Threshold | -40 a 0 dB | Nivel a partir del cual empieza a comprimir |
| Ratio | 1.5, 2, 4, 10 :1 | Cuánto comprime (perilla con pasos) |
| Makeup | 0 a +24 dB | Ganancia de compensación de la señal comprimida |
| Attack | 0.01, 0.1, 0.3, 1, 3, 10, 30 ms | Qué tan rápido entra la compresión |
| Release | 0.1, 0.2, 0.4, 0.6, 0.8, 1.2 s, Auto | Qué tan rápido suelta. *Auto* depende del programa: suelta rápido en los transientes y lento en la compresión sostenida |
| Mix | 0 a 100 % | Compresión paralela (seco/procesado) |
| Range | 1 a 40 dB / Full | Límite máximo de reducción de ganancia |
| SC High Pass | Off a 2 kHz | Filtro pasa-altos del detector: evita que el bombo haga "bombear" toda la mezcla |
| Stereo Link | 0 a 100 % | 100 % = mismo GR para L y R; 0 % = canales independientes |
| Comp In | on/off | Activa el compresor (Peak Clip sigue funcionando aunque esté apagado) |
| Ext Sidechain | on/off | El detector escucha la entrada de sidechain en lugar del audio propio |
| Peak Clip | on/off | Clipper suave con techo en 0 dBFS a la salida |
| Oversampling | 1x, 2x, 4x, 8x | Calidad (menos aliasing con ataques rápidos y con Peak Clip). Clic en las flechas o en el número |

Atajos: doble clic en una perilla la regresa a su valor por defecto; la rueda del mouse también la mueve.
La ventana se puede agrandar o achicar arrastrando la esquina.

## Compilar

### Opción A: sin instalar nada (GitHub Actions)
1. Crea un repositorio en GitHub y sube esta carpeta tal cual (incluida `.github`).
2. Ve a la pestaña **Actions**: se compila solo para Windows y macOS.
3. Al terminar, descarga los artefactos `BoombapBus-Windows` / `BoombapBus-macOS`.

### Opción B: en tu computadora
Necesitas CMake 3.22+ y Git, más:
- **Windows:** Visual Studio 2022 con "Desarrollo para el escritorio con C++".
- **macOS:** Xcode (y las herramientas de línea de comandos).

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
JUCE se descarga automáticamente la primera vez. El plugin queda en
`build/BoombapBus_artefacts/Release/VST3/Boombap Bus.vst3` (y `AU/` en Mac).

## Instalar

- **Windows:** copia `Boombap Bus.vst3` a `C:\Program Files\Common Files\VST3\`
- **macOS:** copia `Boombap Bus.vst3` a `~/Library/Audio/Plug-Ins/VST3/` (y el `.component` a `~/Library/Audio/Plug-Ins/Components/`).
  Como no está firmado, abre la Terminal y ejecuta una vez:
  `xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Boombap Bus.vst3"`

## Usarlo en FL Studio

1. **Options → Manage plugins → Find more plugins** (o *Start scan*). Aparecerá como *Boombap Bus*.
2. En el **Mixer**, selecciona la pista (por ejemplo, tu bus de batería o el Master) y en un slot vacío elige *Boombap Bus*.
3. Punto de partida clásico para el bus: Ratio 4:1, Attack 10–30 ms, Release Auto, y bajar Threshold hasta que el medidor marque 2–4 dB.

### Sidechain en FL Studio
1. En el Mixer, selecciona la pista que va a **disparar** (por ejemplo, el bombo).
2. Haz clic derecho en la flecha de envío de la pista donde está Boombap Bus → **Sidechain to this track**.
3. Abre Boombap Bus, menú del wrapper (engranaje) → **Processing**: en la sección de entradas, asigna el envío de sidechain a la entrada *Sidechain* del plugin.
4. Enciende **EXT SIDECHAIN**.

Si EXT SIDECHAIN está encendido pero no llega señal al sidechain, el compresor no reduce nada (es lo esperado).

## Licencia de JUCE
Este proyecto usa JUCE 8 (AGPLv3 o licencia comercial; la licencia *Starter* es gratuita para ingresos bajos).
Para uso personal no hay problema; si piensas venderlo, revisa https://juce.com/get-juce
