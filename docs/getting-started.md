# Getting started

> **Status: version 0.1.0.** Built and tested on Linux. Bindings for other languages are not available yet.

This guide builds a minimal chromatic tuner on a desktop computer, then shows the changes for string mode, for drawing a smooth needle and for using the engine from an audio callback.

## 1. Add the library

TunerBase is one header and a set of C++ sources.

```sh
git clone <repository> tunerbase
cmake -S tunerbase -B tunerbase/build
cmake --build tunerbase/build
```

Then add `tunerbase/src` to your include path and link `libtunerbase`. The build also produces the tests (run them with `ctest --test-dir tunerbase/build`) and `wav_tuner`, a small program that runs the engine over a WAV file:

```sh
tunerbase/build/wav_tuner recording.wav guitar
```

With CMake, as a subdirectory:

```cmake
add_subdirectory(tunerbase)
target_link_libraries(my_app PRIVATE tunerbase)
```

## 2. Create an engine

```c
#include <tunerbase.h>

tb_config cfg = tb_default_config(48000.0f);   /* the rate your microphone delivers */

tb_status st;
tb_t *tuner = tb_create(&cfg, NULL, 0, &st);
if (!tuner) {
    fprintf(stderr, "tunerbase: %s\n", tb_status_string(st));
    return 1;
}
```

`tb_default_config` fills every field with a sensible default. The only value you must know is the sample rate of your audio.

## 3. Feed audio

Pass audio as it arrives, in blocks of any size:

```c
/* float samples in [-1, 1] */
tb_process_f32(tuner, block, block_size);

/* or 16-bit integers, as many microphones deliver them */
tb_process_i16(tuner, block16, block_size);
```

The engine keeps its own buffer and runs an analysis roughly every 45 ms. If your audio is stereo, mix it to mono or pass one channel.

## 4. Read the result

```c
tb_result r;
tb_get_result(tuner, &r);

if (r.note_on) {
    printf("%s%d  %6.1f Hz  %+5.1f cents%s\n",
           r.note_name, r.octave, r.hz, r.cents,
           r.in_tune ? "  IN TUNE" : "");
} else {
    printf("--\n");
}
```

Display `hz` and `cents`, not `raw_hz`: they are already smoothed. Show a reading only while `note_on` is 1.

## 5. Threads

Audio usually arrives on a real-time thread and is drawn on a UI thread. A `tb_t` is not thread-safe, so do all engine calls on the audio thread and pass a **copy** of the result to the UI:

```c
/* audio thread */
void on_audio(const float *in, int n) {
    if (tb_process_f32(tuner, in, n) > 0) {
        tb_result r;
        tb_get_result(tuner, &r);
        publish_to_ui(&r);      /* e.g. a lock-free single-slot buffer */
    }
}
```

`tb_process_f32` returns the number of analyses it ran, so the result is only copied when there is something new.

## 6. String mode

By default the tuner is chromatic: it names the nearest note. To tune an instrument, give it the target strings:

```c
const float guitar_standard[6] = { 82.41f, 110.00f, 146.83f, 196.00f, 246.94f, 329.63f };
tb_set_tuning(tuner, guitar_standard, 6);
```

Now `string_index` says which string is being played, and `cents` is the error relative to that string. It can be well beyond ±50 when the string is far off. To return to chromatic mode:

```c
tb_set_tuning(tuner, NULL, 0);
```

## 7. A smooth needle

The engine produces about 20 readings per second; a screen refreshes at 60 or more. Drawing the needle only at the readings makes it move in steps. The needle helper fills the gaps:

```c
tb_needle needle;
tb_needle_init(&needle, 0.15f, 0.0f);   /* settles in about 0.15 s */

/* every display frame, with the real elapsed time */
float target = latest.note_on ? latest.cents : 0.0f;
float pos = tb_needle_step(&needle, target, frame_dt);
draw_needle(pos);
```

## 8. Clean up

```c
tb_destroy(tuner);
```

## Next steps

- Tune the engine for your platform: [configuration.md](configuration.md)
- Run it on a microcontroller: [embedded.md](embedded.md)
- Understand what the engine does: [how-it-works.md](how-it-works.md)
- Look up any function: [api.md](api.md)
