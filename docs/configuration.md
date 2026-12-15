# Configuration

> **Status: version 0.1.0.** Defaults are provisional and will be adjusted with testing on real recordings.

An engine is configured once, when it is created, with a `tb_config`. Always start from the defaults and change only what you need:

```c
tb_config cfg = tb_default_config(48000.0f);
cfg.window_seconds = 0.15f; /* e.g. a bass: longer window, bass range */
cfg.min_hz = 28.0f;
cfg.max_hz = 400.0f;
tb_t *tuner = tb_create(&cfg, NULL, 0, NULL);
```

In every field except `input_rate`, `0` means "use the default". The full field list with units and ranges is in the [API reference](api.md#tb_config). This page explains how the fields interact.

---

## Two sample rates

| field | what it is | who decides |
|---|---|---|
| `input_rate` | the rate of the audio you pass in | your platform: the OS, the microphone, the I2S driver |
| `analysis_rate` | the rate the engine works at internally | you |

If `analysis_rate` is lower than `input_rate`, the engine filters and decimates the input internally, so your code keeps passing audio exactly as it arrives. Only integer factors from 1 to 6 are allowed (48 → 24 → 16 → 8 kHz, 44.1 → 22.05 kHz), because they need only a cheap filter. Converting between unrelated rates, such as 44.1 to 48 kHz, gives a tuner nothing.

**Why lower the analysis rate?** Less memory and less CPU. A tuner only needs frequencies up to a few kHz, so 16–24 kHz analyses as well as 48 kHz. At 16 kHz the engine can still see up to 8 kHz.

**Does a higher rate help?** Not for tuning. Pitch resolution depends on how long the engine listens (`window_seconds`), not on how many samples per second it takes. On phones and in browsers, use the rate the system delivers; on microcontrollers, use a low one.

## Window and hop

- `window_seconds` (default 0.09 s): how much audio each analysis looks at. Longer windows resolve pitch better, especially for low notes, but react more slowly.
- `hop_seconds` (default 0.045 s): time between analyses, about 22 per second. It does not change with the window, so a longer window does not make the tuner update less often.

The window length in samples becomes the **smallest power of two that is at least 80 % of the requested length**, so the real window is never much shorter than asked for. The FFT is twice that size (the frame is zero-padded). With the default 0.09 s:

| analysis rate | window | real window length | FFT size | resolution per bin |
|---|---|---|---|---|
| 48 kHz | 4096 samples | 85 ms | 8192 | 5.9 Hz |
| 44.1 kHz | 4096 samples | 93 ms | 8192 | 5.4 Hz |
| 24 kHz | 2048 samples | 85 ms | 4096 | 5.9 Hz |
| 22.05 kHz | 2048 samples | 93 ms | 4096 | 5.4 Hz |
| 16 kHz | 2048 samples | 128 ms | 4096 | 3.9 Hz |

The engine interpolates between bins and combines several harmonics, so its accuracy is far finer than the bin resolution: under 1 cent in testing at every rate above.

**Low notes need a longer window.** Below about 60 Hz (the low strings of a bass), a 0.09 s window holds only a few periods of the note. The default window still reads them within 1 cent in testing, but with less margin; for a bass tuner use `window_seconds = 0.15`. In testing that brought the worst bass error down to 0.36 cents. It doubles the memory at 22.05 kHz and above (see [embedded.md](embedded.md#memory)).

## Note range

`min_hz` and `max_hz` limit which fundamentals are considered. A narrower range:
- avoids false detections outside the instrument;
- uses less memory and CPU, because there are fewer candidates to score.

`max_hz` must be below half of the analysis rate. Harmonics above that limit are ignored automatically.

| instrument | `min_hz` | `max_hz` | `window_seconds` |
|---|---|---|---|
| guitar, standard and drop tunings | 60 | 1400 | default |
| 4-string bass | 38 | 400 | 0.15 |
| 5-string bass (low B) | 28 | 400 | 0.15 |
| ukulele | 250 | 1000 | default |
| violin | 180 | 3000 | default |
| chromatic, general use | 30 | 1500 (default) | default |

## Behaviour

| field | default | raise it to… | lower it to… |
|---|---|---|---|
| `stable_seconds` | 0.25 s | ignore attacks and noise better | show notes sooner |
| `in_tune_cents` | 5 cents | make "in tune" easier to reach | demand more precision |
| `in_tune_seconds` | 0.75 s | require a steadier note | confirm faster |
| `noise_half_life_seconds` | 5 s | ignore short noises better | adapt faster when the room changes |

## Recommended settings per platform

| platform | `input_rate` | `analysis_rate` | notes |
|---|---|---|---|
| Android / iOS | what the system gives, usually 48000 | 0 | lower to 24000 to save battery |
| Web (Web Audio) | `audioContext.sampleRate`, usually 48000 | 0 | — |
| Desktop | 44100 or 48000 | 0 | — |
| ESP32 classic | 22050 | 0 | or 48000 with `analysis_rate` 16000 |
| ESP32-S3 with PSRAM | any | 0 | — |
| Arduino Nano 33 BLE (PDM mic) | 16000 | 0 | — |

Memory figures per configuration are in [embedded.md](embedded.md#memory). `tb_required_memory` gives the exact value for any configuration.
