# Contributing

## Code rules

The core (`src/`) must build and run on microcontrollers. These rules are not optional:

1. **No allocation after `init`.** Memory comes from the `Arena` during `Engine::init`. Never use `new`, `delete`, `malloc` or STL containers in `src/core/`. The only exceptions live in the C API layer (`src/tunerbase.cpp`): one `malloc` when the caller provides no memory, and placement `new` to build the engine inside its block.
2. **`float` only.** Use `0.5f`, not `0.5`, and `sqrtf` / `cosf` / `fabsf`, not `sqrt` / `cos` / `fabs`. The build uses `-Wdouble-promotion -Wfloat-conversion`, and its warnings are errors.
3. **No exceptions and no RTTI.** The core builds with `-fno-exceptions -fno-rtti`. Return errors as values.
4. **No I/O in the core.** No files, no `printf`, no microphone access.
5. **No virtual calls on the audio path.** Platform variants, such as FFT backends, are selected at compile time.
6. **Physical units in the configuration.** Times in seconds, frequencies in Hz. Convert to samples or analyses in `init`, never in the public API.
7. **Only standard C headers in the core:** `<math.h>`, `<stdint.h>`, `<stddef.h>`, `<string.h>` (plus `<new>` and `<stdlib.h>` in the C API layer).
8. **No library calls in inner loops.** For example, use `round_pos()` from `mathx.h` instead of `lroundf`, which is a function call on small targets.
9. **FFT backends guard themselves.** Arduino compiles every file under `src/`, so each backend file must be wrapped in its own `#if` (see `fft_portable.cpp`).

## Building and testing

```sh
cmake -B build -G Ninja && cmake --build build && ctest --test-dir build
```

Before submitting a change to the core, also run the tests with the sanitizers:

```sh
CC=clang CXX=clang++ cmake -B build-asan -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_C_FLAGS="-fsanitize=address,undefined" -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined"
cmake --build build-asan && ctest --test-dir build-asan
```

A behaviour bug found with a real recording should become a test in `tests/test_behaviour.cpp`.

## Naming

| item | style | example |
|---|---|---|
| public C functions and types | `tb_` + `snake_case` | `tb_process_f32`, `tb_config` |
| public constants and macros | `TB_` + `UPPER_CASE` | `TB_MAX_STRINGS` |
| core namespace | `tb` | `tb::Engine` |
| classes | `PascalCase` | `NoiseFloor` |
| methods and variables | `snake_case` | `frame_ready()` |
| private members | trailing underscore | `floor_` |
| files | `snake_case` | `noise_floor.cpp` |

## Documentation

Documentation is plain Markdown in `docs/`, plus short comments in the code. There is no documentation generator.

| change | update |
|---|---|
| anything in `src/tunerbase.h` | `docs/api.md` **in the same commit** |
| a new `tb_config` field or a changed default | `docs/api.md` and `docs/configuration.md` |
| a new or changed internal class, member or method | `docs/architecture.md` |
| a change in the algorithm or its constants | `docs/how-it-works.md` |
| memory or CPU figures | `docs/embedded.md` |
| any user-visible change | `CHANGELOG.md` |

### Comments in the public header

Every function in `src/tunerbase.h` gets a short `/** ... */` comment: one or two lines with what it does and its key constraint. Editors show these on hover. The full description lives in `docs/api.md`.

```c
/** Feeds mono audio in [-1, 1], in blocks of any size. Real-time safe.
 *  Returns the number of analyses run, or a negative tb_status. */
int tb_process_f32(tb_t *t, const float *samples, int count);
```

### What every API entry states

When it applies, each function and field in `docs/api.md` states:

1. **Units:** Hz, seconds, cents, sample range.
2. **Range and default**, including what `0` means.
3. **Real-time safety:** whether it can be called from an audio callback.
4. **Threads:** what may be called concurrently.
5. **Memory:** who allocates and who frees.
6. **Errors:** what is returned on failure.

### Kinds of documents

| kind | purpose | file |
|---|---|---|
| tutorial | learn from scratch | `docs/getting-started.md` |
| guides | solve a specific task | `docs/configuration.md`, `docs/embedded.md` |
| reference | look things up | `docs/api.md` (public), `docs/architecture.md` (internal) |
| explanation | understand why | `docs/how-it-works.md` |

Diagrams are written in [Mermaid](https://mermaid.js.org) inside the Markdown files, which GitHub renders directly.

## Language

Code, comments, documentation, commit messages and issues are in English.

## Versions

TunerBase follows [Semantic Versioning](https://semver.org): the major number changes only when the public C API or its behaviour changes incompatibly. Until version 1.0, such a change raises the minor number instead. The current version is in `VERSION`, and every change is recorded in `CHANGELOG.md` as it is made. [docs/releasing.md](docs/releasing.md) explains how to publish a release and start the next version.
