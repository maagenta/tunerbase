# TunerBase

**Motor portable de afinación de instrumentos.**

> Este archivo es la traducción al español de [README.md](README.md). El resto de la documentación está en inglés.

TunerBase detecta la nota que suena y cuántos cents está desafinada, con una lectura **estable y fluida**: no parpadea, no salta a la octava y responde rápido cuando cambias de cuerda. Está escrita en C++17 con una API en C, para usar el mismo motor en web, móvil, escritorio y microcontroladores.

> **Estado:** el núcleo y la API en C están implementados y probados en Linux con señales sintéticas. Todavía no se han probado en microcontroladores ni con grabaciones reales, y faltan los bindings para otros lenguajes. La API puede cambiar hasta la versión 1.0.

---

## Características

- **Detección por saliencia armónica.** Cada nota candidata se puntúa sumando sus armónicos, así que el afinador no se confunde con la octava ni con la quinta.
- **Suelo de ruido adaptativo.** Aprende el ruido de fondo y lo ignora.
- **Refuerzo de graves.** Compensa los micrófonos pequeños, que captan mal las cuerdas graves de la guitarra y del bajo.
- **Estabilidad de la nota:**
  - histéresis de encendido y apagado;
  - tiempo mínimo de estabilidad antes de mostrar una nota;
  - bloqueo del tono mientras la cuerda decae;
  - ruptura rápida al tocar otra cuerda.
- **Política de afinado:**
  - suavizado del tono;
  - mediana ponderada de las últimas lecturas;
  - confianza en la cuerda;
  - estado "afinado" solo tras mantenerse un tiempo dentro del umbral.
- **Independiente de la frecuencia de muestreo.** Todos los tiempos van en segundos y todas las frecuencias en Hz, así que se comporta igual a 16, 22.05, 44.1 o 48 kHz.
- **Apta para microcontroladores:**
  - sin reservar memoria mientras procesa;
  - solo `float`;
  - sin excepciones, sin RTTI y sin STL en el núcleo.

## Plataformas

| plataforma | cómo se usa | estado |
|---|---|---|
| Linux / macOS / Windows | librería C/C++ (`libtunerbase.so` / `.dylib` / `.dll`) | implementado, probado en Linux |
| Python | binding con `ctypes` | previsto |
| Web | WebAssembly (Emscripten) + paquete npm | previsto |
| Android | JNI + clase Kotlin | previsto |
| iOS / macOS | el header C se usa directamente desde Swift | previsto |
| ESP32 (ESP-IDF) | componente ESP-IDF | estructura preparada |
| Arduino / PlatformIO | librería Arduino | estructura preparada |

Los microcontroladores necesitan un **procesador de 32 bits con FPU** y unos **75–145 KB de RAM libres**, según la configuración. Ver [docs/embedded.md](docs/embedded.md).

---

## Ejemplo rápido

```c
#include <tunerbase.h>
#include <stdio.h>

int main(void) {
    tb_config cfg = tb_default_config(48000.0f);   // solo es obligatoria la frecuencia de entrada
    tb_t *tuner = tb_create(&cfg, NULL, 0, NULL);  // NULL = la librería reserva la memoria

    /* en el callback de audio: */
    tb_process_f32(tuner, samples, n);              // bloques de cualquier tamaño

    /* cuando quieras dibujar: */
    tb_result r;
    tb_get_result(tuner, &r);
    if (r.note_on)
        printf("%s%d  %+.1f cents%s\n", r.note_name, r.octave, r.cents,
               r.in_tune ? "  (afinado)" : "");

    tb_destroy(tuner);
    return 0;
}
```

---

## Pruébalo desde la terminal

`tuner-cli` es un pequeño afinador para la terminal que se compila con la librería. Escucha tu micrófono:

```
$ ./build/tuner-cli guitar
> A2  +1.2 cents
```

Ver [cli/README.md](cli/README.md) (en inglés).

## Documentación

La documentación está en inglés.

| documento | para qué |
|---|---|
| [Getting started](docs/getting-started.md) | tu primer afinador, paso a paso |
| [Configuration](docs/configuration.md) | cada campo de `tb_config` y configuraciones recomendadas por plataforma |
| [API reference](docs/api.md) | cada función, tipo y campo públicos |
| [Embedded guide](docs/embedded.md) | ESP32 y Arduino: memoria, CPU, memoria estática |
| [How it works](docs/how-it-works.md) | el algoritmo, y por qué la lectura es estable |
| [Architecture](docs/architecture.md) | clases internas con sus miembros públicos y privados, para quien modifica la librería |
| [Contributing](CONTRIBUTING.md) | convenciones de código y de documentación |
| [Changelog](CHANGELOG.md) | cambios en cada versión |
| [Releasing](docs/releasing.md) | números de versión y cómo publicar una nueva |

## El diseño en un párrafo

Por dentro, TunerBase es C++ orientado a objetos: cada etapa del procesado es una clase con su propio estado privado, y una clase `Engine` se compone de todas ellas. No hay herencia profunda ni llamadas virtuales en el camino del audio; la FFT se elige al compilar. Por fuera, la API es en C sobre un objeto opaco (`tb_t`), porque C es el único lenguaje que Python, JavaScript, Kotlin, Swift y Arduino pueden llamar directamente. Cada binding la envuelve en una clase propia de su lenguaje.

## Estructura del repositorio

```
tunerbase/
  src/tunerbase.h           API pública en C (en src/ porque Arduino solo busca ahí)
  src/tunerbase.cpp         capa de la API en C
  src/core/                 núcleo C++17
    fft/                    implementaciones de la FFT
  tests/                    pruebas con tonos sintéticos y escenarios
  cli/                      tuner-cli, un afinador para la terminal
  examples/
    desktop/wav_tuner.c     pasa el motor por un archivo WAV
    arduino/BasicTuner/     ejemplo Arduino
  docs/                     documentación (Markdown)
  scripts/                  comprobación de la versión
  VERSION                   el número de versión
  CMakeLists.txt            compilación de escritorio y componente ESP-IDF
  idf_component.yml         componente ESP-IDF
  library.properties        librería Arduino
  library.json              PlatformIO
```

Previsto: `bindings/` (Python, WebAssembly, Android) y un ejemplo para ESP-IDF.

## Compilación

```sh
cmake -B build
cmake --build build
ctest --test-dir build                      # ejecuta las pruebas
./build/wav_tuner grabacion.wav guitar      # pruébalo con una grabación
./build/tuner-cli guitar                    # o en vivo, con el micrófono
```

Necesita CMake 3.16 o superior y un compilador de C++17 (probado con GCC 16 y Clang 23).

## Hoja de ruta

- [x] Núcleo en C++ con la configuración y la API en C
- [x] Pruebas con tonos sintéticos: precisión, estabilidad y tiempo de respuesta
- [x] Compilación con las restricciones de microcontrolador y prueba de "cero reservas al procesar"
- [x] Ayuda opcional para animar la aguja (muelle amortiguado)
- [x] Herramienta para probar con grabaciones WAV
- [ ] Ajustar las constantes provisionales con grabaciones reales de guitarra y bajo
- [ ] Binding de Python y prueba en vivo con micrófono
- [ ] WebAssembly + paquete npm
- [ ] Android e iOS
- [ ] Port a ESP32 y Arduino: captura I2S/PDM y FFT optimizada

## Licencia

Copyright 2026 TunerBase contributors.

Publicado bajo la [Licencia Apache, versión 2.0](LICENSE).

`cli/miniaudio.h` es un archivo de terceros, de David Reid, disponible como dominio público o bajo MIT-0; conserva su propia licencia.
