# TunerBase

**A portable instrument tuning engine.**

[Español](README-ES.md)

TunerBase detects which note is sounding and how many cents it is off. Its readings are **stable and smooth**: no flickering, no octave jumps, and a fast response when you move to another string. It is written in C++17 behind a C API, so the same engine runs on the web, on mobile, on the desktop and on microcontrollers.

> **Status:** the core and the C API are implemented and tested on Linux with synthetic signals. Not yet tested on microcontrollers or with real recordings; bindings for other languages are not written yet. The API may change until version 1.0.

---

## Features

- **Harmonic salience detection.** Every candidate note is scored by the sum of its harmonics, so the tuner does not lock onto the octave or the fifth.
- **Adaptive noise floor.** Learns the background noise and ignores it.
- **Low-note boost.** Compensates for small microphones, which pick up the low strings of guitars and basses poorly.
- **Note stability:**
  - on/off hysteresis;
  - a minimum stable time before a note is shown;
  - pitch locking while the string decays;
  - a fast break when another string is played.
- **Tuning policy:**
  - pitch smoothing;
  - a weighted median of recent readings;
  - string confidence;
  - "in tune" only after staying inside the threshold for a while.
- **Sample-rate independent.** All times are in seconds and all frequencies in Hz, so it behaves the same at 16, 22.05, 44.1 or 48 kHz.
- **Microcontroller friendly:**
  - no memory allocation while processing;
  - `float` only;
  - no exceptions, no RTTI and no STL in the core.

## Platforms

| platform | how it is used | status |
|---|---|---|
| Linux / macOS / Windows | C/C++ library (`libtunerbase.so` / `.dylib` / `.dll`) | implemented, tested on Linux |
| Python | `ctypes` binding | planned |
| Web | WebAssembly (Emscripten) + npm package | planned |
| Android | JNI + Kotlin class | planned |
| iOS / macOS | the C header is used directly from Swift | planned |
| ESP32 (ESP-IDF) | ESP-IDF component | structure ready |
| Arduino / PlatformIO | Arduino library | structure ready |

Microcontrollers need a **32-bit CPU with an FPU** and roughly **75–145 KB of free RAM**, depending on the configuration. See [docs/embedded.md](docs/embedded.md).

---

## Quick example

```c
#include <tunerbase.h>
#include <stdio.h>

int main(void) {
    tb_config cfg = tb_default_config(48000.0f);   // only the input rate is required
    tb_t *tuner = tb_create(&cfg, NULL, 0, NULL);  // NULL = the library allocates

    /* in your audio callback: */
    tb_process_f32(tuner, samples, n);              // blocks of any size

    /* whenever you want to draw: */
    tb_result r;
    tb_get_result(tuner, &r);
    if (r.note_on)
        printf("%s%d  %+.1f cents%s\n", r.note_name, r.octave, r.cents,
               r.in_tune ? "  (in tune)" : "");

    tb_destroy(tuner);
    return 0;
}
```

---

## Try it from the command line

`tuner-cli` is a small tuner for the terminal, built with the library. It listens to your microphone:

```
$ ./build/tuner-cli guitar
> A2  +1.2 cents
```

See [cli/README.md](cli/README.md).

## Documentation

| document | for |
|---|---|
| [Getting started](docs/getting-started.md) | your first tuner, step by step |
| [Configuration](docs/configuration.md) | every `tb_config` field and recommended settings per platform |
| [API reference](docs/api.md) | every public function, type and field |
| [Embedded guide](docs/embedded.md) | ESP32 and Arduino: memory, CPU, static allocation |
| [How it works](docs/how-it-works.md) | the algorithm, and why the readings are stable |
| [Architecture](docs/architecture.md) | internal classes, public and private members, for contributors |
| [Contributing](CONTRIBUTING.md) | code and documentation conventions |
| [Changelog](CHANGELOG.md) | changes per version |
| [Releasing](docs/releasing.md) | version numbers, and how to publish a release |

## Design in one paragraph

Internally, TunerBase is object-oriented C++: each stage of the pipeline is a class with its own private state, and an `Engine` class is composed of them. There is no deep inheritance and there are no virtual calls on the audio path; the FFT backend is chosen at compile time. The public surface is a C API around an opaque handle (`tb_t`), because C is the one language that Python, JavaScript, Kotlin, Swift and Arduino can all call. Each binding wraps it in an idiomatic class for its language.

## Repository layout

```
tunerbase/
  src/tunerbase.h           public C API (in src/ because Arduino only searches there)
  src/tunerbase.cpp         C API layer
  src/core/                 C++17 core
    fft/                    FFT backends
  tests/                    synthetic-tone and scenario tests
  cli/                      tuner-cli, a command-line tuner
  examples/
    desktop/wav_tuner.c     runs the engine over a WAV file
    arduino/BasicTuner/     Arduino example
  docs/                     documentation (Markdown)
  scripts/                  version check
  VERSION                   the version number
  CMakeLists.txt            desktop build and ESP-IDF component
  idf_component.yml         ESP-IDF component
  library.properties        Arduino library
  library.json              PlatformIO
```

Planned: `bindings/` (Python, WebAssembly, Android) and an ESP-IDF example.

## Building

```sh
cmake -B build
cmake --build build
ctest --test-dir build                      # run the tests
./build/wav_tuner recording.wav guitar      # try it on a recording
./build/tuner-cli guitar                    # or live, with the microphone
```

Requires CMake 3.16+ and a C++17 compiler (tested with GCC 16 and Clang 23).

## Roadmap

- [x] C++ core with the configuration and the C API
- [x] Synthetic-tone tests: accuracy, stability and response time
- [x] Build with microcontroller restrictions and a "zero allocations while processing" test
- [x] Optional needle animation helper (damped spring)
- [x] WAV file tool for testing with real recordings
- [ ] Tune the provisional constants with real guitar and bass recordings
- [ ] Python binding and live microphone testing
- [ ] WebAssembly + npm package
- [ ] Android and iOS
- [ ] ESP32 and Arduino ports: I2S/PDM capture and optimized FFT

## License

Copyright 2026 TunerBase contributors.

Licensed under the [Apache License, Version 2.0](LICENSE).

`cli/miniaudio.h` is a third-party file by David Reid, available as public domain or under MIT-0; it keeps its own license.
