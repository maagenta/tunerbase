# API reference

> **Status: version 0.1.0.** Implemented and tested on Linux. Until version 1.0, names and signatures may still change.

Everything public is declared in a single header:

```c
#include <tunerbase.h>
```

All public names start with `tb_` (functions and types) or `TB_` (constants and macros).

## Conventions used in this reference

Each function and field states, when it applies:

| item | meaning |
|---|---|
| **Units** | Hz, seconds, cents, or the sample range |
| **Range / default** | valid values, and what `0` means |
| **Real-time safe** | can be called from an audio callback: it never allocates, locks or does I/O |
| **Threads** | what may be called concurrently |
| **Memory** | who allocates and who frees |
| **Errors** | what is returned on failure |

**General thread rule:** a `tb_t` is not thread-safe. Calls on the same handle must not overlap. Different handles are fully independent and can be used from different threads at the same time.

---

## Contents

- [Types](#types)
  - [`tb_t`](#tb_t)
  - [`tb_status`](#tb_status)
  - [`tb_config`](#tb_config)
  - [`tb_result`](#tb_result)
  - [`tb_needle`](#tb_needle)
- [Lifecycle](#lifecycle)
  - [`tb_default_config`](#tb_default_config)
  - [`tb_validate_config`](#tb_validate_config)
  - [`tb_required_memory`](#tb_required_memory)
  - [`tb_create`](#tb_create)
  - [`tb_destroy`](#tb_destroy)
  - [`tb_reset`](#tb_reset)
- [Processing](#processing)
  - [`tb_process_f32`](#tb_process_f32)
  - [`tb_process_i16`](#tb_process_i16)
  - [`tb_get_result`](#tb_get_result)
- [Runtime settings](#runtime-settings)
  - [`tb_set_tuning`](#tb_set_tuning)
  - [`tb_set_reference_hz`](#tb_set_reference_hz)
- [Needle helper](#needle-helper)
  - [`tb_needle_init`](#tb_needle_init)
  - [`tb_needle_step`](#tb_needle_step)
- [Utilities](#utilities)
  - [`tb_version`](#tb_version)
  - [`tb_status_string`](#tb_status_string)
- [Constants](#constants)

---

## Types

### `tb_t`

```c
typedef struct tb_t tb_t;
```

Opaque handle to one tuner engine. Created with [`tb_create`](#tb_create), released with [`tb_destroy`](#tb_destroy). Its contents are private; use the functions below to work with it.

---

### `tb_status`

```c
typedef enum {
    TB_OK                    =  0,
    TB_ERR_INVALID_ARGUMENT  = -1,
    TB_ERR_INVALID_CONFIG    = -2,
    TB_ERR_OUT_OF_MEMORY     = -3,
    TB_ERR_BUFFER_TOO_SMALL  = -4,
    TB_ERR_BAD_ALIGNMENT     = -5
} tb_status;
```

| value | returned when |
|---|---|
| `TB_OK` | success |
| `TB_ERR_INVALID_ARGUMENT` | a required pointer is `NULL`, or a count is negative |
| `TB_ERR_INVALID_CONFIG` | the configuration is inconsistent; see [`tb_validate_config`](#tb_validate_config) |
| `TB_ERR_OUT_OF_MEMORY` | the library could not allocate its own memory |
| `TB_ERR_BUFFER_TOO_SMALL` | the caller-provided memory block is smaller than [`tb_required_memory`](#tb_required_memory) |
| `TB_ERR_BAD_ALIGNMENT` | the caller-provided memory block is not aligned to [`TB_MEMORY_ALIGNMENT`](#constants) bytes |

Errors are always negative, so functions that return a count use `< 0` to signal failure. [`tb_status_string`](#tb_status_string) gives a readable message.

---

### `tb_config`

```c
typedef struct {
    float input_rate;
    float analysis_rate;
    float window_seconds;
    float hop_seconds;
    float min_hz;
    float max_hz;
    float reference_hz;
    float in_tune_cents;
    float in_tune_seconds;
    float stable_seconds;
    float noise_half_life_seconds;
} tb_config;
```

Engine configuration. Fixed for the life of the engine; to change it, create a new engine. Always start from [`tb_default_config`](#tb_default_config) and change only what you need. In every field except `input_rate`, **`0` means "use the default"**.

| field | units | default | range | description |
|---|---|---|---|---|
| `input_rate` | Hz | **required** | 8 000 – 192 000 | sample rate of the audio passed to `tb_process_*` |
| `analysis_rate` | Hz | = `input_rate` | `input_rate / k`, with `k` = 1–6 | rate the engine analyses at. If lower than `input_rate`, the input is low-pass filtered and decimated internally |
| `window_seconds` | s | 0.09 | 0.03 – 0.5 | length of each analysed frame. Rounded to the smallest power-of-two number of samples that is at least 80 % of it |
| `hop_seconds` | s | 0.045, or half the window if that is shorter | 0.005 – real window length | time between two analyses (about 22 per second by default). Smaller = more analyses per second = more CPU |
| `min_hz` | Hz | 30 | 20 – `max_hz` | lowest fundamental to detect |
| `max_hz` | Hz | 1500 | `min_hz` – `analysis_rate / 2` | highest fundamental to detect |
| `reference_hz` | Hz | 440 | 400 – 480 | frequency of A4. Can also be changed at runtime with [`tb_set_reference_hz`](#tb_set_reference_hz) |
| `in_tune_cents` | cents | 5 | 0.5 – 50 | maximum error for a note to count as in tune |
| `in_tune_seconds` | s | 0.75 | 0 – 5 | how long the note must stay within `in_tune_cents` before `in_tune` becomes true |
| `stable_seconds` | s | 0.25 | 0 – 2 | how long a pitch must be stable before `note_on` becomes true |
| `noise_half_life_seconds` | s | 5 | 0.5 – 60 | how fast the noise floor adapts. Longer = steadier, slower to follow changes in the room |

Details and recommended settings per platform: [configuration.md](configuration.md).

---

### `tb_result`

```c
typedef struct {
    uint32_t    sequence;
    int         note_on;
    int         pitch_locked;
    float       hz;
    float       raw_hz;
    int         midi_note;
    const char *note_name;
    int         octave;
    float       cents;
    float       target_hz;
    int         string_index;
    float       level;
    float       confidence;
    int         in_tune;
    float       in_tune_progress;
} tb_result;
```

The output of the engine after the latest analysis. Filled by [`tb_get_result`](#tb_get_result).

| field | units | range | description |
|---|---|---|---|
| `sequence` | — | 0 – 2³²−1, wraps | incremented after every analysis. Compare with the previous value to know whether the result is new |
| `note_on` | bool | 0 / 1 | a stable note is sounding. When `0`, the pitch fields keep their last values but should not be displayed as a live reading |
| `pitch_locked` | bool | 0 / 1 | the engine is locked to the current pitch and ignores other peaks (harmonics, noise) |
| `hz` | Hz | `min_hz` – `max_hz`, or 0 | smoothed fundamental frequency. **This is the value to display.** 0 before the first note |
| `raw_hz` | Hz | as above | unsmoothed fundamental of the latest analysis. Useful for debugging and graphs |
| `midi_note` | MIDI number | 0 – 127, or −1 | the note that `cents` refers to. In chromatic mode, the nearest note; in string mode, the note of the target string. −1 before the first note |
| `note_name` | — | `"C"`, `"C#"`, … `"B"`, or `"-"` | name of `midi_note`, with sharps. Points to static storage: never `NULL`, never freed |
| `octave` | — | −1 – 9 | scientific octave of `midi_note` (A4 = 440 Hz). Undefined when `midi_note` is −1 |
| `cents` | cents | chromatic: −50 – +50; string mode: unbounded | error of `hz` relative to `target_hz`. Negative = flat, positive = sharp |
| `target_hz` | Hz | — | the frequency the note should have: the nearest equal-tempered note, or the target string |
| `string_index` | — | 0 – n−1, or −1 | index of the target string in the tuning set with [`tb_set_tuning`](#tb_set_tuning). −1 in chromatic mode or when no string is detected yet |
| `level` | ratio | ≥ 0 | strength of the note relative to the noise floor (linear). Around 1 = noise; the note turns on above about 2 |
| `confidence` | — | 0 – 1 | how sure the engine is about the detected string. Rises while the same string keeps sounding and falls otherwise |
| `in_tune` | bool | 0 / 1 | the note has stayed within `in_tune_cents` for `in_tune_seconds` |
| `in_tune_progress` | — | 0 – 1 | progress towards `in_tune`. Useful to animate a "hold it…" indicator |

---

### `tb_needle`

```c
typedef struct {
    float position;
    float velocity;
    float omega;
} tb_needle;
```

State of the optional needle helper: a critically damped spring that moves a needle smoothly towards the latest reading, independently of the analysis rate. Plain data, no allocation; it does not need a `tb_t`. See [`tb_needle_init`](#tb_needle_init).

| field | units | description |
|---|---|---|
| `position` | same unit as the target (usually cents) | current needle position. Read it every display frame |
| `velocity` | units per second | current speed. Private in spirit: do not modify |
| `omega` | rad/s | spring stiffness, set by `tb_needle_init` |

---

## Lifecycle

### `tb_default_config`

```c
tb_config tb_default_config(float input_rate);
```

Returns a configuration with every field at its default value and `input_rate` set.

| parameter | units | description |
|---|---|---|
| `input_rate` | Hz | sample rate of the audio you will pass in |

- **Returns:** the configuration, by value. Never fails; an invalid `input_rate` is reported later by `tb_validate_config` or `tb_create`.
- **Real-time safe:** yes.

---

### `tb_validate_config`

```c
tb_status tb_validate_config(const tb_config *cfg);
```

Checks a configuration without creating an engine.

- **Returns:** `TB_OK`, `TB_ERR_INVALID_ARGUMENT` if `cfg` is `NULL`, or `TB_ERR_INVALID_CONFIG` if any field is out of range or the fields are inconsistent, for example:
  - `analysis_rate` is not `input_rate` divided by an integer from 1 to 6;
  - `max_hz` is above half of the analysis rate;
  - `min_hz` is not below `max_hz`;
  - `hop_seconds` is longer than `window_seconds`.
- **Real-time safe:** yes.

---

### `tb_required_memory`

```c
size_t tb_required_memory(const tb_config *cfg);
```

Number of bytes the engine needs for this configuration. Use it to provide your own memory block to [`tb_create`](#tb_create), or to check whether a configuration fits on a microcontroller.

- **Returns:** the size in bytes, or `0` if `cfg` is `NULL` or invalid.
- **Real-time safe:** yes.

---

### `tb_create`

```c
tb_t *tb_create(const tb_config *cfg, void *memory, size_t memory_size, tb_status *status);
```

Creates an engine. All memory the engine will ever use is obtained here.

| parameter | description |
|---|---|
| `cfg` | configuration. Copied; it can be discarded after the call |
| `memory` | `NULL`: the library allocates with `malloc`. Otherwise: a block of at least `tb_required_memory(cfg)` bytes, aligned to `TB_MEMORY_ALIGNMENT`, that the engine uses for everything |
| `memory_size` | size of `memory` in bytes. Ignored when `memory` is `NULL` |
| `status` | optional. If not `NULL`, receives `TB_OK` or the reason for failure |

- **Returns:** the engine, or `NULL` on failure.
- **Errors:** `TB_ERR_INVALID_ARGUMENT`, `TB_ERR_INVALID_CONFIG`, `TB_ERR_OUT_OF_MEMORY`, `TB_ERR_BUFFER_TOO_SMALL`, `TB_ERR_BAD_ALIGNMENT`.
- **Memory:** when you pass `memory`, it stays yours. The engine never frees it, and it must stay valid until `tb_destroy`.
- **Real-time safe:** **no**. It may allocate and builds internal tables. Create engines outside the audio callback.
- **Default tuning:** chromatic (no strings).

---

### `tb_destroy`

```c
void tb_destroy(tb_t *t);
```

Releases an engine. If the library allocated the memory, it is freed. If you provided it, nothing is freed and the block can be reused.

- `NULL` is accepted and ignored.
- **Real-time safe:** no.

---

### `tb_reset`

```c
tb_status tb_reset(tb_t *t);
```

Clears the analysis state as if the engine had just been created: buffered audio, note state, smoothing and in-tune progress. **Keeps** the configuration, the tuning and the reference frequency. The noise floor is reset too.

Use it after a pause in the audio, when switching microphones, or when the user picks another instrument.

- **Returns:** `TB_OK`, or `TB_ERR_INVALID_ARGUMENT` if `t` is `NULL`.
- **Real-time safe:** yes.

---

## Processing

### `tb_process_f32`

```c
int tb_process_f32(tb_t *t, const float *samples, int count);
```

Feeds mono audio to the engine. Samples are buffered internally, and one analysis runs every time `hop_seconds` worth of new audio is available. Blocks can be of any size, including 0 and sizes that change between calls.

| parameter | units | description |
|---|---|---|
| `t` | — | the engine |
| `samples` | linear, −1.0 – +1.0 | mono samples at `input_rate`. Values outside the range are accepted but distort the analysis |
| `count` | samples | number of samples in the block |

- **Returns:** the number of analyses run during this call (0 or more), or a negative `tb_status`.
- **Errors:** `TB_ERR_INVALID_ARGUMENT` if `t` is `NULL`, `samples` is `NULL` with `count > 0`, or `count < 0`.
- **Real-time safe:** **yes**. Designed to be called directly from the audio callback.
- **Stereo input:** mix or pick one channel before calling.

---

### `tb_process_i16`

```c
int tb_process_i16(tb_t *t, const int16_t *samples, int count);
```

Same as [`tb_process_f32`](#tb_process_f32) for 16-bit integer samples, which is what most microphones and audio APIs deliver. Samples are converted internally as `sample / 32768.0f`, so no conversion buffer is needed.

- **Real-time safe:** yes.

---

### `tb_get_result`

```c
tb_status tb_get_result(const tb_t *t, tb_result *out);
```

Copies the result of the latest analysis into `out`. Cheap: a plain copy of a small struct, with no computation. It can be called as often as you like; if no new analysis has run since the last call, the same result is returned with the same `sequence`.

- **Returns:** `TB_OK`, or `TB_ERR_INVALID_ARGUMENT` if either pointer is `NULL`.
- **Real-time safe:** yes.
- **Threads:** it must not overlap with `tb_process_*` on the same engine. The usual pattern is to call it from the audio thread right after `tb_process_*` and hand the copy to the UI thread. See [getting-started.md](getting-started.md#5-threads).

---

## Runtime settings

### `tb_set_tuning`

```c
tb_status tb_set_tuning(tb_t *t, const float *string_hz, int count);
```

Selects string mode or chromatic mode.

| parameter | units | description |
|---|---|---|
| `string_hz` | Hz | target frequency of each string, in any order. Copied; it can be discarded after the call |
| `count` | strings | number of strings, 1 – `TB_MAX_STRINGS`. `0` (with `string_hz` = `NULL`) returns to chromatic mode |

- **String mode:** `cents` and `target_hz` refer to the detected string, and `cents` can exceed ±50 when the string is far off.
- **Chromatic mode:** they refer to the nearest equal-tempered note.
- Frequencies are absolute. If you change `reference_hz`, recompute them yourself.
- **Returns:** `TB_OK`, `TB_ERR_INVALID_ARGUMENT` (`NULL` with `count > 0`, `count` out of range, or a frequency outside `min_hz`–`max_hz`).
- **Real-time safe:** yes. It resets the string confidence and the in-tune progress.

```c
const float guitar_standard[6] = { 82.41f, 110.00f, 146.83f, 196.00f, 246.94f, 329.63f };
tb_set_tuning(tuner, guitar_standard, 6);
```

---

### `tb_set_reference_hz`

```c
tb_status tb_set_reference_hz(tb_t *t, float a4_hz);
```

Changes the frequency of A4 used to name notes and compute `cents` in chromatic mode.

| parameter | units | range |
|---|---|---|
| `a4_hz` | Hz | 400 – 480 |

- **Returns:** `TB_OK` or `TB_ERR_INVALID_ARGUMENT`.
- **Real-time safe:** yes.

---

## Needle helper

Optional. The engine produces about 20 readings per second. Drawing the needle at exactly those positions makes it move in steps, so this helper interpolates it with a critically damped spring at the display frame rate. It is independent of `tb_t` and can be used with any value.

### `tb_needle_init`

```c
void tb_needle_init(tb_needle *n, float response_seconds, float start_position);
```

| parameter | units | description |
|---|---|---|
| `n` | — | needle state to initialise |
| `response_seconds` | s | approximate time to settle on a new value. 0.1 – 0.2 feels responsive without jitter |
| `start_position` | any | initial position, usually 0 |

- **Real-time safe:** yes.

---

### `tb_needle_step`

```c
float tb_needle_step(tb_needle *n, float target, float dt_seconds);
```

Advances the needle towards `target` by `dt_seconds`, and returns the new position. Call it once per display frame with the real elapsed time.

| parameter | units | description |
|---|---|---|
| `target` | any, usually cents | where the needle should go: typically `result.cents` while `note_on`, or 0 otherwise |
| `dt_seconds` | s | time since the previous call. Values above 0.1 s are clamped, so the needle does not jump after a pause |

- **Returns:** the new `position`.
- **Real-time safe:** yes.

```c
tb_needle needle;
tb_needle_init(&needle, 0.15f, 0.0f);

/* every display frame */
float target = r.note_on ? r.cents : 0.0f;
draw_needle(tb_needle_step(&needle, target, frame_dt));
```

---

## Utilities

### `tb_version`

```c
const char *tb_version(void);
```

The library version as a string, for example `"0.1.0"`. Static storage. The same version is available at compile time as `TB_VERSION_MAJOR`, `TB_VERSION_MINOR` and `TB_VERSION_PATCH`.

---

### `tb_status_string`

```c
const char *tb_status_string(int status);
```

A short English description of a status code, for example `"invalid configuration"`. Unknown codes return `"unknown status"`. Static storage, never `NULL`.

---

## Constants

| name | value | description |
|---|---|---|
| `TB_VERSION_MAJOR`, `TB_VERSION_MINOR`, `TB_VERSION_PATCH` | — | library version ([Semantic Versioning](https://semver.org)) |
| `TB_MAX_STRINGS` | 12 | maximum number of strings in [`tb_set_tuning`](#tb_set_tuning) |
| `TB_MEMORY_ALIGNMENT` | 16 | required alignment, in bytes, of a caller-provided memory block |
