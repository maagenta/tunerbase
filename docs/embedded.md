# Embedded guide

> **Status: version 0.1.0.** The library has **not been built or run on any microcontroller yet**. Memory figures are measured (they do not depend on the CPU); CPU figures for microcontrollers are estimates. The core is built on the desktop with the same restrictions a microcontroller imposes.

TunerBase is designed so that running it on a microcontroller needs no changes to the core: only an audio capture routine and, optionally, an optimized FFT backend.

## Requirements

- a **32-bit CPU with a hardware FPU** (single precision is enough);
- about **75–145 KB of free RAM**, depending on the configuration;
- a digital microphone (I2S or PDM) or an ADC.

| board | suitable? | notes |
|---|---|---|
| ESP32, ESP32-S3, Arduino Nano ESP32 | ✅ | dual core: run the tuner on one core and Wi-Fi or the display on the other |
| Arduino Nano 33 BLE / Sense (nRF52840) | ✅ | 256 KB RAM; the Sense has a built-in PDM microphone |
| Arduino Portenta H7, Giga R1 | ✅ | plenty of headroom |
| Raspberry Pi Pico / RP2040 | ⚠️ | no FPU: floating point is emulated and slow |
| ESP32-C3 | ⚠️ | no FPU: same problem |
| Arduino Uno, Nano, Mega (AVR), Uno R4 | ❌ | not enough RAM |

## Memory

Measured with `tb_required_memory`:

| configuration | frame | FFT | memory |
|---|---|---|---|
| 44.1 / 48 kHz, defaults | 4096 | 8192 | 141 KB |
| 22.05 kHz, defaults | 2048 | 4096 | 73 KB |
| 22.05 kHz, guitar range (60–1400 Hz) | 2048 | 4096 | 72 KB |
| 16 kHz, defaults | 2048 | 4096 | 73 KB |
| 48 kHz input, 16 kHz analysis | 2048 | 4096 | 74 KB |
| 16 kHz, bass (0.15 s window, 28–400 Hz) | 2048 | 4096 | 72 KB |
| 22.05 kHz, bass (0.15 s window, 28–400 Hz) | 4096 | 8192 | 140 KB |

Most of it is proportional to the FFT size: the analysis frame, the FFT buffer and tables, the window, the magnitude spectrum and a per-bin buffer of the salience. The rest depends on the note range.

The harmonic bands used to score each candidate are **computed on the fly** instead of being stored in a table, which would cost tens of KB more.

### Static allocation

On a microcontroller you can give the engine its own memory and avoid the heap entirely:

```c
static uint8_t tuner_memory[76 * 1024] __attribute__((aligned(TB_MEMORY_ALIGNMENT)));

tb_config cfg = tb_default_config(22050.0f);
size_t need = tb_required_memory(&cfg);          /* about 75 000 bytes for this config */

tb_status st;
tb_t *tuner = tb_create(&cfg, tuner_memory, sizeof tuner_memory, &st);
```

If the block is too small, `tb_create` fails with `TB_ERR_BUFFER_TOO_SMALL` instead of running out of memory later. After `tb_create`, the engine never allocates again; a test checks this by counting every `malloc`, `calloc`, `realloc` and `free` while processing.

### ESP32 specifics

- **Wi-Fi and Bluetooth** use 50–100 KB of RAM. With them enabled on a classic ESP32, use 16–22.05 kHz and a narrow note range.
- The heap of the classic ESP32 is split into regions, so the largest single block is often around 100 KB. A static buffer avoids that problem.
- On the **ESP32-S3**, keep the engine memory in internal RAM. PSRAM is much slower and would slow down the FFT.

## CPU

Measured on a desktop (Intel Core i3-6100U, 2.3 GHz, one core), per analysis:

| step | 48 kHz | 22.05 kHz |
|---|---|---|
| window + FFT + magnitudes | 0.11 ms | 0.05 ms |
| harmonic salience | 0.14 ms | 0.11 ms |
| pitch refinement, noise floor, note state, policy | < 0.02 ms | < 0.02 ms |
| **total** | **~0.27 ms** | **~0.18 ms** |

A 240 MHz ESP32 has no SIMD and runs at a tenth of the clock, so the same work should take somewhere in the range of **5–20 ms per analysis**. At about 22 analyses per second that is roughly 10–45 % of one core. **This is an estimate and must be measured on the device.**

If the load needs to drop:
- raise `hop_seconds` (fewer analyses per second; with the needle helper 12–15 per second still looks smooth);
- narrow `min_hz` / `max_hz` (fewer candidates to score);
- lower `analysis_rate`.

### Rules the core follows so this holds

- **`float` only.** The ESP32 FPU has no double precision; a single accidental `double` is emulated in software and runs tens of times slower. The core is compiled with `-Wdouble-promotion -Wfloat-conversion -Werror`, and the built library references no double-precision math function.
- **No allocation, no locks and no I/O** while processing.
- **No exceptions and no RTTI**, so it builds with `-fno-exceptions -fno-rtti`, the default of many Arduino cores.
- **No library calls in inner loops**, such as `lroundf`, which is a function call on small targets.

## FFT backends

| `TB_FFT` | target | status |
|---|---|---|
| `portable` | everywhere (default) | implemented |
| `espdsp` | ESP32 family, using Espressif's `esp-dsp` | future |
| `cmsis` | ARM Cortex-M, using CMSIS-DSP | future |

With CMake the backend is selected with `-DTB_FFT=...`. Arduino compiles every file under `src/`, so each backend file is also wrapped in a preprocessor guard (`TB_FFT_ESPDSP`, `TB_FFT_CMSIS`); the portable one is used when neither is defined. See [architecture.md](architecture.md#fft).

## Audio capture

The core never touches the microphone: capture is the application's job. A port only has to read samples and pass them on:

```c
/* ESP-IDF, I2S microphone (sketch) */
int16_t block[256];
size_t bytes;
for (;;) {
    i2s_channel_read(rx, block, sizeof block, &bytes, portMAX_DELAY);
    tb_process_i16(tuner, block, bytes / sizeof block[0]);
}
```

Many I2S microphones (INMP441, ICS-43434) deliver 24-bit samples inside 32-bit words. Shift them to 16 bits, or convert to `float`, before calling the engine.

## Packaging

The repository is, at the same time (structure only; none of these has been tried yet):

| file | makes it |
|---|---|
| `CMakeLists.txt` | an ESP-IDF component (detected through `ESP_PLATFORM`) and a regular CMake project |
| `idf_component.yml` | installable with the ESP-IDF component manager |
| `library.properties` | an Arduino library |
| `library.json` | a PlatformIO library |

The Arduino example is in `examples/arduino/BasicTuner/`. It plays a test tone in software, so it runs without a microphone. It has been compiled on the desktop against a stand-in for the Arduino core, not on a board.
