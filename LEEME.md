# Cumbre Maximizer v2

Procesador todo-en-uno para el bus master (VST3 + programa Standalone): **12 modos de clipper / limitador / maximizador**, sección de graves, tono, saturación ("Sauce"), estéreo, sobremuestreo hasta 16x, dither, visualizadores y medición LUFS con objetivos por plataforma.

Está hecho con [JUCE](https://juce.com), el framework que usan la mayoría de las marcas de plugins.

---

## Cadena de señal

```
In → DC filter → Tono → Low-End / Bass Enhance → Mono Bass → Balance M/S + Stereo Enhance
   → MAXIMIZAR → [sobremuestreado: Sauce → modo (clip / limitador / maximizador)] → limitador final (techo)
   → Out → Auto Trim → Mix / Delta → Mono → Dither → salida
```

## Controles

**Cabecera**
| Control | Qué hace |
|---|---|
| **Preset < >** | 9 presets de fábrica (Streaming transparente, Rock/Metal, Pop brillante, Hip-hop, EDM, Acústico, Clipper de batería, Multibanda). También aparecen en la lista de presets del DAW. |
| **Oversampling** 1x–16x | Más = menos aliasing (más limpio) pero más CPU. 2x o 4x alcanza casi siempre; 16x para el render final. |
| **Dither** Off / 8–24 bits | Activalo sólo al exportar a menos bits (por ejemplo 16 bits para CD). |
| **DC** | Filtro que saca el corrimiento de continua (DC offset). |
| **MONO** | Escuchá la salida en mono para chequear compatibilidad. |
| **BYPASS** | Compara con la señal original (con la misma latencia). |

**Centro**
| Control | Qué hace |
|---|---|
| **MAXIMIZAR** (0 a -30 dB) | El umbral: cuanto más lo girás, más fuerte suena. También lo podés cambiar **arrastrando la línea blanca** en la forma de onda. |
| **Modo** | *Clippers:* suave, duro, analógico (asimétrico, más cálido), multibanda. *Limitadores:* transparente, punch, suave, multibanda. *Maximizadores:* multi-etapa (clip + 2 limitadores), inteligente (pre-compresión + release automático), auto-release y agresivo. |
| **Carácter** (duro ↔ suave) | Duro = clip más filoso y release rápido (más punch). Suave = curva redondeada y release lento (más limpio). |
| **Techo** | Pico máximo de salida. -1 dB es seguro para streaming. Nunca se supera (salvo que subas OUT). |
| **AUTO TRIM** | Baja la salida para que suene igual de fuerte que la entrada: así comparás el *sonido* sin que te engañe el volumen. Apagalo para exportar. |

**Izquierda**
| Control | Qué hace |
|---|---|
| **Low-End** (normal ↔ tight) + XOVER | Comprime sólo los graves por debajo de la frecuencia XOVER: bajo y bombo más parejos y controlados. |
| **Tono** (oscuro ↔ brillante) + XOVER | Inclina el balance tonal alrededor de la frecuencia XOVER (±3 dB a cada lado). |
| **Sauce** + tipo | Saturación: *Inflar* (más densidad sin subir picos), *Tubo* (armónicos pares, cálido), *Cinta* (redondea), *Excitador* (brillo en agudos). |
| **Mono Bass** (Off–300 Hz) | Deja en mono todo lo que esté por debajo de esa frecuencia. 100–150 Hz es típico. |
| **Bass Enhance** | Agrega armónicos a los graves para que se escuchen más en parlantes chicos. |

**Derecha**
| Control | Qué hace |
|---|---|
| **IN / OUT** (±32 dB) | Ganancia de entrada y de salida. |
| **OPTIMIZAR** | Escucha 5 s de la entrada y ajusta IN para que la mezcla entre a un nivel ideal (-18 LUFS). Dale play a la parte más fuerte antes de apretarlo. |
| **LINK** | OUT compensa automáticamente lo que subas con IN. |
| **MIX** | Mezcla procesado con original (procesamiento en paralelo). |
| **DELTA** | Escuchás sólo lo que el plugin le está *sacando o agregando* (procesado − original). Muy útil para detectar distorsión. |
| **Balance** (mid ↔ side) | Más centro o más costados. |
| **Stereo Enhance** | Abre la imagen estéreo (sólo por encima de 150 Hz, los graves no se tocan). |

**Visualizador** (menú abajo a la izquierda): *Forma de onda* (en rojo lo que se está recortando), *Espectro* (entrada gris / salida verde), *Lissajous*, *Polar muestras* y *Polar nivel* (imagen estéreo y correlación). El recuadro **Dinámica** muestra pico menos sonoridad (PLR): menos de 5 = aplastado, 5–8 comprimido, 8–11 equilibrado, más de 11 dinámico.

**Panel de medidores:** IN, GR (reducción total), PEAK (pico de salida) y LUFS. El botón **M / S / I** cambia el LUFS entre momentáneo, corto plazo e integrado. La línea naranja es el objetivo.

**Objetivo + IGUALAR:** elegí la plataforma (Spotify -14, Apple Music -16, YouTube -14, Deezer -15, etc.), dale play a la canción y apretá **IGUALAR**: el plugin va moviendo MAXIMIZAR durante unos segundos hasta llegar a ese nivel. Debajo ves cuánto falta (en LU). **RESET** reinicia el integrado. Los valores de cada plataforma son referencias habituales y pueden cambiar.

**Cómo arrancar:** preset "Por defecto" → OPTIMIZAR con la parte más fuerte → elegí un modo → girá MAXIMIZAR hasta que el GR marque 3–6 dB en los golpes → ajustá Carácter de oído → prendé AUTO TRIM y DELTA un momento para escuchar qué está haciendo → apagalos y usá IGUALAR para llegar al objetivo.

---

## Cómo conseguir el plugin para Windows

Hay dos caminos. **El A es el más fácil**: no tenés que instalar nada de programación.

### Opción A — Que GitHub lo compile por vos (recomendado)

1. Creá una cuenta gratis en <https://github.com> (si no tenés).
2. Arriba a la derecha tocá **+** → **New repository**. Ponele de nombre `CumbreMaximizer`, dejalo en **Private** y tocá **Create repository**.
3. En la página del repositorio nuevo, tocá el enlace **uploading an existing file**.
4. Descomprimí el zip que te pasé, abrí la carpeta `CumbreMaximizer` y **arrastrá todo su contenido** (las carpetas `Source`, `tests`, `.github` y los archivos `CMakeLists.txt` y `LEEME.md`) a la página. Tocá **Commit changes**.
   - Ojo: la carpeta `.github` está oculta en Windows. En el Explorador andá a **Vista → Mostrar → Elementos ocultos** para verla. Sin esa carpeta GitHub no compila nada.
   - Si en el paso 5 la pestaña Actions aparece vacía, es que la carpeta `.github` no se subió. Solución: en el repositorio tocá **Add file → Create new file**, escribí como nombre `.github/workflows/build-windows.yml`, pegá adentro el contenido de ese archivo (abrilo con el Bloc de notas) y tocá **Commit changes**.
5. Andá a la pestaña **Actions**. Vas a ver "Compilar para Windows" corriendo (tarda unos 10–15 minutos la primera vez).
6. Cuando tenga la tilde verde ✔, entrá y abajo de todo, en **Artifacts**, descargá **CumbreMaximizer-Windows**.
7. Descomprimí ese zip. Adentro está la carpeta **`Cumbre Maximizer.vst3`**. Copiala (la carpeta entera) a:
   ```
   C:\Program Files\Common Files\VST3\
   ```
8. Abrí tu DAW y hacé que vuelva a escanear los plugins. Va a aparecer como **Cumbre Maximizer** (fabricante "Cumbre Audio").

También viene un `Cumbre Maximizer.exe` (en la carpeta Standalone) para probarlo sin DAW.

### Opción B — Compilarlo en tu PC

1. Instalá **Visual Studio Community** (gratis): <https://visualstudio.microsoft.com/es/vs/community/>
   En el instalador marcá **"Desarrollo para el escritorio con C++"**. Eso ya incluye CMake.
2. Instalá **Git para Windows**: <https://git-scm.com/download/win> (siguiente, siguiente, finalizar).
3. Descomprimí el zip, por ejemplo en `C:\plugins\CumbreMaximizer`.
4. Abrí el menú Inicio y buscá **"Developer PowerShell for VS"**. Abrilo.
5. Escribí estos comandos, uno por uno (Enter después de cada uno):
   ```
   cd C:\plugins\CumbreMaximizer
   cmake -B build -A x64
   cmake --build build --config Release --target CumbreMaximizer_VST3
   ```
   El segundo comando descarga JUCE (tarda un par de minutos). El tercero compila (5–10 minutos la primera vez).
6. El plugin queda en:
   ```
   C:\plugins\CumbreMaximizer\build\CumbreMaximizer_artefacts\Release\VST3\Cumbre Maximizer.vst3
   ```
   Copiá esa carpeta a `C:\Program Files\Common Files\VST3\` y volvé a escanear en tu DAW.

Si algo falla, copiá el mensaje de error (las últimas 20 líneas) y pasámelo.

---

## Cómo está armado (para cuando quieras modificarlo)

```
Source/
  PluginProcessor.cpp   la cadena de audio, parámetros, presets, Optimizar e Igualar
  PluginEditor.cpp      la interfaz (perillas, visualizadores, medidores, colores)
  dsp/Engine.h          los 12 modos (clip, limitadores, multibanda, maximizadores)
  dsp/FrontEnd.h        tono, low-end, bass enhance, mono bass, estéreo y dither
  dsp/Saturation.h      curvas de clip y de "Sauce"
  dsp/Limiter.h         el limitador con lookahead (release fijo o automático)
  dsp/Compressor.h      compresor (low-end y modo inteligente)
  dsp/Filters.h         biquads y crossovers Linkwitz-Riley
  dsp/LoudnessMeter.h   la medición LUFS (ITU-R BS.1770 / EBU R128)
tests/test_dsp.cpp      pruebas automáticas del DSP
```

- **Latencia:** entre 3 y 4,5 ms según el oversampling. El plugin se la informa al DAW, que la compensa sola (también al cambiar el oversampling).
- **Medición de pico:** es de muestra (sample peak), no *true peak*. Con el techo en -1 dB alcanza para la mayoría de los casos.
- **Pruebas:** los 12 modos nunca superan el techo en 44,1 / 48 / 96 kHz y con cualquier oversampling; la latencia es idéntica en todos los modos; un seno de 1 kHz a -23 dBFS mide -23,0 LUFS (prueba de referencia de la EBU).

**Licencia de JUCE:** para uso personal no tenés que hacer nada. Si algún día lo vendés o lo distribuís, JUCE pide o bien publicar el código (licencia AGPLv3) o bien comprar una licencia comercial.
