# tuner-cli

A minimal command-line tuner built on TunerBase. It listens to the default microphone and keeps rewriting one line with the note and how far it is from the target:

```
tuner-cli  guitar, 48000 Hz  (Ctrl+C to quit)
> A2  +1.2 cents
```

## Usage

```sh
tuner-cli [chromatic|guitar|bass] [--plain]
```

| mode | target |
|---|---|
| `chromatic` (default) | the nearest note, 30–1500 Hz |
| `guitar` | the nearest string of standard tuning (E2 A2 D3 G3 B3 E4) |
| `bass` | the nearest string of a 4-string bass (E1 A1 D2 G2), with a longer analysis window |

- The reading turns **green** within ±5 cents.
- `> --` means no note is sounding.
- `--plain` disables colours; they are also disabled when the output is not a terminal.
- **Ctrl+C** quits.

## Building

It is built with the library (CMake option `TB_BUILD_CLI`, on by default):

```sh
cmake -B build
cmake --build build
./build/tuner-cli guitar
```

Audio capture uses [miniaudio](https://github.com/mackron/miniaudio) v0.11.26 (`miniaudio.h`, public domain or MIT-0), which works with PulseAudio, PipeWire and ALSA on Linux, Core Audio on macOS and WASAPI on Windows. Nothing else needs to be installed.

## Files

| file | contents |
|---|---|
| `tuner_cli.c` | the whole program: options, microphone, engine and display |
| `miniaudio.h` | third-party audio capture library, unmodified |
