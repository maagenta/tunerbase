# Architecture

> **Status: version 0.1.0, in development.** This page describes the code as it is. Keep it in step with every internal change (see [CONTRIBUTING.md](../CONTRIBUTING.md)).

This page is for people who **modify** TunerBase. To **use** the library, see the [API reference](api.md), which covers only the public C API.

---

## Layers

```
┌──────────────────────────────────────────────────────────┐
│  Bindings: Python · JavaScript · Kotlin · Swift          │  (planned) idiomatic classes
├──────────────────────────────────────────────────────────┤
│  C API: src/tunerbase.h, src/tunerbase.cpp               │  opaque handle tb_t, tb_* functions
├──────────────────────────────────────────────────────────┤
│  Core: src/core/, namespace tb (C++17)                   │  Engine and the pipeline classes
├──────────────────────────────────────────────────────────┤
│  FFT backend: src/core/fft/ (chosen at compile time)     │  portable (espdsp, cmsis: future)
└──────────────────────────────────────────────────────────┘
```

- **The core** knows nothing about the C API, the bindings or the platform.
- **The C API** checks arguments, places the engine in memory and converts between C and C++ types. It contains no signal processing.
- **The bindings** will only call the C API.

The public header lives in `src/` and not in `include/`, because the Arduino build system only adds `src/` to the include path.

## Object-oriented design

The core is object-oriented, with restrictions that keep it fast and fit for microcontrollers:

| feature | used? | why |
|---|---|---|
| classes and encapsulation | ✅ | each stage owns its state; other stages cannot touch it |
| composition | ✅ | `Engine` is made of the stage objects |
| constructors and destructors | ✅ | but they never allocate: memory comes from an `Arena` |
| deep inheritance | ❌ | adds nothing here |
| virtual methods | ❌ | the FFT backend is selected at compile time, so there is no per-call dispatch |
| `new` / `delete`, STL containers | ❌ in the core | no allocation after creation; many embedded toolchains lack a full STL. The only exception is placement `new` in the C API, which builds the engine inside its memory block |
| exceptions, RTTI | ❌ | errors are returned as values; builds with `-fno-exceptions -fno-rtti` |
| templates | sparingly | `Arena::alloc<T>` and the sample-type overloads of `Engine::process` |

### Lifecycle of every stage

1. **`init(...)`**, called once from `Engine::init`: takes its memory from the arena and precomputes what it needs. May be slow.
2. **Per-analysis methods** (`compute`, `update`, `refine`…): real-time safe. They never allocate, lock or perform I/O.
3. **`reset()`** where the stage has state: returns it to its state right after `init`, without touching memory.

### Memory layout

`tb_create` measures the engine with a **counting arena** (an arena with no memory, that only adds up the requests), then lays out one block:

```
┌────────────┬──────────────────────────────────────────────────────┐
│  tb_t      │  arena: buffers of every stage, in init order        │
│ (Engine +  │  (decimator taps and history, frame, window, FFT     │
│  owned ptr)│   tables and buffer, magnitudes, grid, salience, …)  │
└────────────┴──────────────────────────────────────────────────────┘
```

The block is either the caller's memory or one `malloc` made by the library. `tb_required_memory` runs the same measurement, so it always matches what `tb_create` uses.

---

## Class diagram

```mermaid
classDiagram
    direction LR

    class Engine {
        -Config cfg_
        -Decimator decimator_
        -InputBuffer input_
        -Spectrum spectrum_
        -SalienceGrid grid_
        -Booster booster_
        -Salience salience_
        -Refiner refiner_
        -LevelFollower follower_
        -NoiseFloor noise_
        -NoteState note_
        -Tuning tuning_
        -Policy policy_
        -tb_result result_
        +init(cfg, arena) void
        +process(samples, count) int
        +result() tb_result
        +reset() void
        +set_tuning(hz, count) tb_status
        +set_reference_hz(hz) tb_status
        -process_any~T~(samples, count) int
        -feed(samples, count) int
        -analyse() void
    }

    class Arena {
        -uint8_t* base_
        -size_t size_
        -size_t used_
        -bool overflow_
        +init(base, size) void
        +alloc~T~(count) T*
        +used() size_t
        +counting() bool
    }

    class Decimator {
        -int factor_
        -int taps_count_
        -float* taps_
        -float* history_
        -int pos_
        -int phase_
        +init(factor, arena) void
        +process(in, count, out) int
        +reset() void
    }

    class InputBuffer {
        -float* frame_
        -int frame_size_
        -int hop_size_
        -int fill_
        +init(frame_size, hop_size, arena) void
        +write(in, count) int
        +frame_ready() bool
        +frame() float*
        +advance() void
        +reset() void
    }

    class Spectrum {
        -Fft fft_
        -float* window_
        -float* buffer_
        -float* magnitudes_
        -int frame_size_
        -int fft_size_
        -float bin_hz_
        -float scale_
        +init(frame_size, fft_size, rate, arena) void
        +compute(frame) float
        +magnitudes() float*
        +bin_count() int
        +bin_hz() float
    }

    class Fft {
        -int size_
        -float* cos_
        -float* sin_
        -uint16_t* bitrev_
        +init(size, arena) void
        +forward_real(data) void
        -complex_fft(data) void
    }

    class SalienceGrid {
        -float min_hz_
        -int count_
        -float* hz_
        +init(min_hz, max_hz, arena) void
        +count() int
        +hz(i) float
        +hz_at(index) float
        +index_of(hz) float
        +steps_for_ratio(ratio)$ float
    }

    class Booster {
        -float* gains_
        -int count_
        +init(bin_hz, bin_count, arena) void
        +gain(k) float
    }

    class Salience {
        -const SalienceGrid* grid_
        -float weights_[19]
        -float bin_hz_
        -int bin_count_
        -float max_bin_
        -float* values_
        -float* min3_
        +init(grid, bin_hz, bin_count, arena) void
        +compute(magnitudes, booster) void
        +values() float*
    }

    class Refiner {
        -float bin_hz_
        -int bin_count_
        +init(bin_hz, bin_count) void
        +refine(estimate_hz, magnitudes) float
    }

    class LevelFollower {
        -float value_
        -float decay_
        +init(frame_rate) void
        +update(peak) void
        +value() float
        +reset() void
    }

    class NoiseFloor {
        -const SalienceGrid* grid_
        -float* floor_
        -float alpha_
        -int count_
        -int frames_
        -int warmup_frames_
        -float freeze_offsets_[10]
        +init(grid, frame_rate, half_life, arena) void
        +update(values, note_index) void
        +level(i) float
        +reset() void
        -frozen(i, note_index) bool
    }

    class NoteState {
        -bool on_
        -bool locked_
        -float locked_index_
        -int stable_frames_
        -int min_stable_frames_
        -float previous_hz_
        -int lock_range_steps_
        -bool holding_
        +init(frame_rate, stable_seconds) void
        +update(values, grid, noise, follower) Peak
        +is_on() bool
        +is_locked() bool
        +stable_frames() int
        +locked_index() float
        +reset() void
    }

    class Tuning {
        -float strings_hz_[12]
        -int count_
        -float reference_hz_
        -float min_hz_
        -float max_hz_
        +init(reference_hz, min_hz, max_hz) void
        +set_strings(hz, count) tb_status
        +set_reference(hz) tb_status
        +is_chromatic() bool
        +nearest_note(hz) Target
        +nearest_string(hz) int
        +string_target(index) Target
    }

    class Policy {
        -float smoothed_hz_
        -PitchSample history_[7]
        -int history_len_
        -int history_pos_
        -int confidence_
        -int max_confidence_
        -int detected_string_
        -int in_tune_frames_
        -int required_in_tune_frames_
        -float in_tune_cents_
        -bool was_on_
        -float previous_levels_[2]
        +init(cfg) void
        +update(peak, note, tuning, out) void
        +reset() void
        +reset_string() void
        -median() float
        -push(hz, weight) void
        -update_confidence(string, note_on, level) void
    }

    Engine *-- Decimator
    Engine *-- InputBuffer
    Engine *-- Spectrum
    Engine *-- SalienceGrid
    Engine *-- Booster
    Engine *-- Salience
    Engine *-- Refiner
    Engine *-- LevelFollower
    Engine *-- NoiseFloor
    Engine *-- NoteState
    Engine *-- Tuning
    Engine *-- Policy
    Spectrum *-- Fft
    Salience --> SalienceGrid
    Salience ..> Booster
    NoiseFloor --> SalienceGrid
    Engine ..> Arena
```

`*--` is composition (the engine owns the object). `-->` is a stored reference to an object it does not own. `..>` is a use during a call. `-` is private, `+` is public, `$` is static.

## Processing sequence

`Engine::process` converts samples to `float` (and from `int16_t` if needed) in chunks of 64 on the stack, passes them through the decimator and feeds them to the input buffer. For every complete frame, `analyse()` runs:

```
Spectrum.compute ─► Salience.compute (reads the spectrum through Booster.gain)
                          │
                          ▼
NoteState.update ─► peak transient? ── yes ─► NoiseFloor.update (held note frozen), result unchanged
      │                   │
      │                   no
      ▼                   ▼
LevelFollower.update   NoiseFloor.update (note on or stabilising: frozen)
                          │
                          ▼
              Refiner.refine (exact frequency) ─► Policy.update ─► result_ (+ sequence)
```

The noise floor is read by `NoteState` **before** it is updated with the same frame, so a note is always compared with the floor learned before it.

## Source files

```
src/tunerbase.h               public C API
src/tunerbase.cpp             C API: struct tb_t, memory layout, argument checks
src/core/mathx.h              float-only helpers (min/max, cents, smoothing factors)
src/core/arena.h              Arena
src/core/config.h / .cpp      Config: defaults, validation, derived sizes
src/core/engine.h / .cpp      Engine
src/core/decimator.h / .cpp   Decimator
src/core/input_buffer.h/.cpp  InputBuffer
src/core/spectrum.h / .cpp    Spectrum
src/core/fft/fft.h            internal FFT interface
src/core/fft/fft_portable.cpp TB_FFT=portable
src/core/salience_grid.h/.cpp SalienceGrid
src/core/booster.h / .cpp     Booster
src/core/salience.h / .cpp    Salience
src/core/refiner.h / .cpp     Refiner
src/core/level_follower.h     LevelFollower (header only)
src/core/noise_floor.h / .cpp NoiseFloor
src/core/note_state.h / .cpp  NoteState, Peak
src/core/tuning.h / .cpp      Tuning, Target
src/core/policy.h / .cpp      Policy
src/core/needle.cpp           tb_needle_* (plain C functions, no class)
```

---

## Class reference

Each class is described with:
- **Responsibility:** what it is for, in one sentence.
- **Collaborates with:** the other classes it uses or that use it.
- **Real-time:** which methods are safe on the audio path.
- **Properties** and **methods**, public and private.

Constants marked *provisional* are starting values, to be confirmed or changed by testing with real recordings.

### Config

A plain struct (`src/core/config.h`): the user's `tb_config` with every default filled in, plus the derived sizes.

| field | type | description |
|---|---|---|
| `user` | `tb_config` | the configuration, with defaults resolved |
| `decimation` | `int` | `input_rate / analysis_rate`, 1 – 6 |
| `rate` | `float` | analysis rate, Hz |
| `frame_size` | `int` | frame length in samples: the smallest power of two that is at least 80 % of `window_seconds` |
| `fft_size` | `int` | `2 × frame_size` (the frame is zero-padded) |
| `hop_size` | `int` | samples between analyses |
| `frame_rate` | `float` | analyses per second |

`resolve_config(in, out)` fills it and validates every field; `default_config(rate)` gives the defaults.

---

### Engine

Owns every stage, runs the pipeline and holds the latest result. It lives inside `tb_t`.

**Responsibility:** turn audio into results.
**Collaborates with:** every other class; the C API calls only `Engine`.
**Real-time:** `process`, `result`, `reset`, `set_tuning` and `set_reference_hz` are safe; `init` is not.

#### Properties

| visibility | name | type | description |
|---|---|---|---|
| private | `cfg_` | `Config` | resolved configuration |
| private | `decimator_` … `policy_` | one per stage | see the class diagram |
| private | `result_` | `tb_result` | latest result, copied out by the C API |

#### Methods

##### `+ init(cfg, arena) : void`
Calls `init` on every stage in pipeline order. With a counting arena it only measures.

##### `+ process(samples, count) : int`
Overloads for `float` and `int16_t`, both forwarding to `process_any<T>`. Returns the number of analyses run.

##### `- process_any<T>(samples, count) : int`
Converts and decimates in chunks of 64 samples on the stack, so blocks of any size need no heap buffer.

##### `- feed(samples, count) : int`
Writes into the input buffer and runs `analyse()` for every complete frame.

##### `- analyse() : void`
One analysis: the processing sequence above, then `result_.sequence++`.

##### `+ reset() : void`
Calls `reset()` on every stateful stage and clears the result, but keeps `sequence` counting.

##### `+ set_tuning(hz, count)` / `+ set_reference_hz(hz) : tb_status`
Forward to `Tuning`, then `Policy::reset_string()`.

---

### Arena

A bump allocator over one memory block (`src/core/arena.h`).

**Responsibility:** give stages memory during `init`, and nothing after.
**Collaborates with:** every stage's `init`; `tb_create` and `tb_required_memory`.
**Real-time:** not used on the audio path.

#### Properties

| visibility | name | type | description |
|---|---|---|---|
| private | `base_` | `uint8_t*` | start of the block; `nullptr` in counting mode |
| private | `size_` | `size_t` | size of the block |
| private | `used_` | `size_t` | bytes handed out so far, including alignment padding |
| private | `overflow_` | `bool` | a request did not fit |

#### Methods

##### `+ alloc<T>(count) : T*`
`count` objects of type `T`, aligned to `TB_MEMORY_ALIGNMENT` and zeroed. In counting mode, or when the block is too small, returns `nullptr` and only advances `used_`. Stages skip their precomputation when they get `nullptr`.

---

### Decimator

**Responsibility:** low-pass filter and downsample by an integer factor.
**Collaborates with:** `Engine`.
**Real-time:** `process` and `reset` are safe.

#### Properties

| visibility | name | type | description |
|---|---|---|---|
| private | `factor_` | `int` | 1 – 6. With 1 the input is copied unchanged and no memory is used |
| private | `taps_count_` | `int` | `24 × factor + 1` |
| private | `taps_` | `float*` | windowed-sinc low-pass (Blackman window), cut-off at 80 % of the new Nyquist frequency, unity gain at DC |
| private | `history_` | `float*` | `2 × taps_count_`: every sample is stored twice, so the last `taps_count_` samples are always contiguous |
| private | `pos_`, `phase_` | `int` | write position, and input samples since the last output |

#### Methods

##### `+ process(in, count, out) : int`
Filters and writes one output every `factor_` inputs; returns how many were written. Only output samples are computed.

---

### InputBuffer

**Responsibility:** collect samples arriving in arbitrary blocks into overlapping frames.
**Collaborates with:** `Engine` (writer), `Spectrum` (reader).
**Real-time:** all methods except `init` are safe.

#### Properties

| visibility | name | type | description |
|---|---|---|---|
| private | `frame_` | `float*` | the frame being filled |
| private | `frame_size_`, `hop_size_` | `int` | from `Config` |
| private | `fill_` | `int` | samples currently in `frame_` |

#### Methods

##### `+ write(in, count) : int`
Copies samples until the frame is full; returns how many were consumed.

##### `+ advance() : void`
Moves the newest `frame_size_ − hop_size_` samples to the front.

---

### Spectrum

**Responsibility:** window a frame, transform it and compute the magnitude spectrum.
**Collaborates with:** `Fft` (owned), `Salience` and `Refiner` (readers).
**Real-time:** `compute` is safe.

#### Properties

| visibility | name | type | description |
|---|---|---|---|
| private | `fft_` | `Fft` | the FFT backend |
| private | `window_` | `float*` | Hamming window (`0.54 − 0.46·cos`) |
| private | `buffer_` | `float*` | FFT input/output, `fft_size_` values |
| private | `magnitudes_` | `float*` | `fft_size_ / 2 + 1` magnitudes. Never modified after `compute` |
| private | `bin_hz_` | `float` | width of one bin |
| private | `scale_` | `float` | `2 / Σ window`, so a sine of amplitude A peaks at about A |

#### Methods

##### `+ compute(frame) : float`
Windows, zero-pads to `fft_size_`, transforms and stores magnitudes. Returns the RMS of the frame.

---

### Fft

**Responsibility:** a forward real FFT of a fixed power-of-two size.
**Collaborates with:** `Spectrum`.
**Real-time:** `forward_real` is safe.

The class is declared once in `src/core/fft/fft.h`, with one implementation file per backend. CMake compiles the one named by `TB_FFT`. Arduino compiles every file under `src/`, so each backend file is also wrapped in a preprocessor guard (`TB_FFT_ESPDSP`, `TB_FFT_CMSIS`; the portable one is used when neither is defined).

Output layout, in place over `size` floats: `data[0]` = DC, `data[1]` = Nyquist (both real), then real and imaginary parts of bins 1 … size/2 − 1.

#### Properties (portable backend)

| visibility | name | type | description |
|---|---|---|---|
| private | `size_` | `int` | transform size |
| private | `cos_`, `sin_` | `float*` | `cos/sin(2πk/size)`, `k < size/2`, shared by the complex FFT and the real split |
| private | `bitrev_` | `uint16_t*` | bit-reversal permutation of `size/2` points |

#### Methods

##### `+ forward_real(data) : void`
Treats the input as `size/2` complex points, runs an iterative radix-2 complex FFT and splits the result into the spectrum of the real input. Matches a double-precision DFT to about 3·10⁻⁷ relative error.

---

### SalienceGrid

**Responsibility:** define the candidate fundamentals.
**Collaborates with:** `Salience`, `NoiseFloor`, `NoteState`.
**Real-time:** read-only after `init`.

`kStepsPerSemitone = 5`: candidates are 20 cents apart. The grid only **chooses the note**; the `Refiner` measures the frequency, so a finer grid would only cost time. The default range (30 – 1500 Hz) has 339 candidates.

#### Methods

##### `+ hz_at(index)` / `+ index_of(hz) : float`
Frequency at a fractional grid position and the inverse.

##### `+ steps_for_ratio(ratio) : float` (static)
Grid steps spanned by a frequency ratio. Used for the lock range and the noise-floor freeze offsets.

---

### Booster

**Responsibility:** compensate for weak low frequencies in small microphones.
**Collaborates with:** `Salience`, which reads the spectrum through it.
**Real-time:** `gain` is safe.

The gain is `sqrt(1 + (100 Hz / f)²)`, capped at 3 (*provisional*): about 1.6× at 82 Hz, 2.6× at 41 Hz. It is stored only for bins where it exceeds 1.01.

The gain is applied to **spectrum bins as the salience reads them**, not to the salience of low candidates. Boosting low candidates would also boost false subharmonics, whose salience comes from higher partials: in testing, that turned a 220 Hz tone into D1 (36.7 Hz). The spectrum itself is not modified, because the slope of the gain would shift the peaks the `Refiner` measures.

#### Properties

| visibility | name | type | description |
|---|---|---|---|
| private | `gains_` | `float*` | gain per boosted bin |
| private | `count_` | `int` | number of boosted bins |

---

### Salience

**Responsibility:** score every candidate by the energy of its harmonics, to choose the note.
**Collaborates with:** `SalienceGrid`, `Booster`, `Spectrum` (input); `NoteState`, `NoiseFloor` (consumers).
**Real-time:** `compute` is safe.

#### Properties

| visibility | name | type | description |
|---|---|---|---|
| private | `grid_` | `const SalienceGrid*` | not owned |
| private | `weights_` | `float[19]` | weight of harmonic h: `1/√h` (*provisional*) |
| private | `max_bin_` | `float` | highest usable bin: 95 % of the Nyquist frequency |
| private | `values_` | `float*` | one salience per candidate |
| private | `min3_` | `float*` | per bin: minimum of the boosted magnitudes of bins k−1, k, k+1 |

#### Methods

##### `+ compute(magnitudes, booster) : void`
1. Computes `min3_` once over the boosted spectrum.
2. For each candidate and each harmonic h ≤ 19 below `max_bin_`, takes the largest `min3_` within half a grid step of the expected position, and adds it with weight `1/√h`.

Why a minimum over 3 bins: a real partial is wide enough (the Hamming main lobe spans ±4 bins after zero-padding) to raise all three; a narrow spike or the skirt of a neighbouring partial is not. Why the slide: a candidate can be up to half a grid step (10 cents) from the true pitch, and for high harmonics that offset spans several bins. Bands are computed on the fly; a stored table would cost tens of KB.

---

### Refiner

**Responsibility:** measure the exact fundamental frequency.
**Collaborates with:** `Spectrum` (input), `Engine` (replaces the peak's frequency).
**Real-time:** `refine` is safe.

Constants (*provisional*): `kHarmonics = 6`, `kSearchCents = 60`, `kMinRelative = 0.05`.

#### Methods

##### `+ refine(estimate_hz, magnitudes) : float`
For each of the first 6 harmonics, finds the highest bin within ±60 cents of `h × estimate` (at least 1 bin, never reaching a neighbouring harmonic), requires a true local maximum, and interpolates its position with a parabola through the **log** magnitudes of the three bins around it (close to exact for a Hamming main lobe). Each gives an estimate `f/h`; harmonics weaker than 5 % of the strongest are dropped, and the rest are averaged weighted by magnitude. Returns `estimate_hz` if no harmonic qualifies.

---

### LevelFollower

**Responsibility:** remember how strong recent notes have been.
**Collaborates with:** `NoteState`.
**Real-time:** all methods except `init` are safe.

Rises at once with a stronger peak and halves every 1.5 s (*provisional*) otherwise. Header only.

---

### NoiseFloor

**Responsibility:** estimate the background noise of each candidate.
**Collaborates with:** `SalienceGrid`, `Salience` (input), `NoteState` (reads it).
**Real-time:** `update`, `level` and `reset` are safe.

#### Properties

| visibility | name | type | description |
|---|---|---|---|
| private | `floor_` | `float*` | estimate per candidate, never below `1e-5` so digital silence does not make everything "loud" |
| private | `alpha_` | `float` | smoothing factor per analysis, from `noise_half_life_seconds` |
| private | `frames_`, `warmup_frames_` | `int` | the first 0.5 s use a running mean, so the floor settles quickly at start |
| private | `freeze_offsets_` | `float[10]` | grid offsets of the frozen ratios: ⅓, ½, 1, 2 … 8 times the note |

#### Methods

##### `+ update(values, note_index) : void`
Exponential average towards the current salience. When `note_index ≥ 0`, candidates within a semitone of the note's harmonics and main subharmonics are not updated.

---

### NoteState

**Responsibility:** decide whether a note is sounding, at which pitch, and whether that pitch is locked.
**Collaborates with:** `Salience`, `NoiseFloor`, `LevelFollower` (inputs); `Engine`, `Policy` (consumers).
**Real-time:** all methods except `init` are safe.

Constants (*provisional*): on at 2.0× the noise floor and 0.4× the level follower, off below 1.3×, lock range ⅓ octave, lock hold 0.8, break at a 4 % jump.

#### Properties

| visibility | name | type | description |
|---|---|---|---|
| private | `on_`, `locked_` | `bool` | a note is sounding / the search is restricted around `locked_index_` |
| private | `locked_index_` | `float` | grid position of the locked pitch |
| private | `stable_frames_` | `int` | consecutive stable analyses |
| private | `min_stable_frames_` | `int` | `stable_seconds` in analyses |
| private | `previous_hz_` | `float` | pitch of the last usable analysis, for jump detection |
| private | `lock_range_steps_` | `int` | ⅓ octave in grid steps |
| private | `holding_` | `bool` | the previous analysis was treated as a transient |

#### Methods

##### `+ update(values, grid, noise, follower) : Peak`
1. **Pick:** the global maximum, or, while locked, the maximum within ⅓ octave of the locked pitch if it is at least 0.8× the global one.
2. **Measure:** refine its grid position with a parabola, compute its level against the noise floor, and flag a **jump** if it moved more than 4 % from the previous pitch.
3. **Transient hold:** on the first jump while a note is on, return the peak marked `transient` and change nothing. A pick attack is broadband for about one analysis; without this, every re-pluck dropped the note for 0.25 s.
4. **State:** while on, a weak level releases the note, and a second consecutive jump releases it and starts counting the new note. While off, strong analyses without jumps count towards `min_stable_frames_`.

`Peak` holds `valid`, `index`, `hz`, `value`, `level`, `jump` and `transient`.

---

### Tuning

**Responsibility:** know what the note should be.
**Collaborates with:** `Policy`.
**Real-time:** all methods are safe.

#### Methods

##### `+ nearest_note(hz) : Target`
The nearest equal-tempered note relative to `reference_hz_`.

##### `+ nearest_string(hz) : int` / `+ string_target(index) : Target`
In string mode, the nearest string by distance in cents, and its target. `Target` holds the frequency, the MIDI note and the string index.

---

### Policy

**Responsibility:** turn a stable pitch into the values the user sees.
**Collaborates with:** `NoteState`, `Tuning` (inputs); writes into the engine's `tb_result`.
**Real-time:** all methods except `init` are safe.

Constants (*provisional*): smoothing 0.75, reset at 70 cents, median of 7, full confidence after 0.5 s, re-pluck at a 2× level rise.

#### Properties

| visibility | name | type | description |
|---|---|---|---|
| private | `smoothed_hz_` | `float` | displayed pitch |
| private | `history_`, `history_len_`, `history_pos_` | ring of 7 `PitchSample {hz, weight}` | recent pitches, weighted by level |
| private | `confidence_`, `max_confidence_` | `int` | string confidence, in analyses |
| private | `detected_string_` | `int` | current string, or −1 |
| private | `in_tune_frames_`, `required_in_tune_frames_` | `int` | in-tune progress and target |
| private | `was_on_` | `bool` | note was on in the previous analysis |
| private | `previous_levels_` | `float[2]` | levels of the last two analyses, for re-pluck detection |

#### Methods

##### `+ update(peak, note, tuning, out) : void`
1. **Note off:** clear history and in-tune progress, let the string confidence decay, keep the last pitch fields.
2. **Restart** when this is a new note (off → on), a re-pluck (level above 2× the lower of the last two levels), or a jump of more than 70 cents: clear the history and, for a new note, the string detection.
3. Push the pitch with its level as weight; take the **weighted median** of the history; **smooth** it (`0.75 × previous + 0.25 × median`, or take it directly on a restart).
4. **Target:** nearest note, or the detected string, updated by `update_confidence`.
5. **In tune:** count analyses within `in_tune_cents`; `in_tune` when the count reaches `in_tune_seconds`.

##### `- update_confidence(string, note_on, level) : void`
Raises the confidence while the same string sounds, lowers it by 1 (by 2 when the new note is clearly strong) when another string sounds, and switches string when it reaches zero. Without a note it decays by 1 per analysis.

---

## The C API layer

`src/tunerbase.cpp` defines `struct tb_t { tb::Engine engine; void *owned; }` and every `tb_*` function:

1. checks its arguments and returns `TB_ERR_INVALID_ARGUMENT` on `NULL` or out-of-range values;
2. calls the matching `Engine` method;
3. converts statuses and copies the result.

`tb_create` builds the `tb_t` with placement `new` at the start of the memory block and gives the rest to the arena. `tb_destroy` calls its destructor and frees the block only if the library allocated it.

The needle helper (`tb_needle_*`, `src/core/needle.cpp`) is a few plain C functions with no hidden state: an exact solution of a critically damped spring, so it is stable for any frame time.
