/*
 * TunerBase - a portable instrument tuning engine.
 *
 * Public C API. Full reference: docs/api.md
 *
 * General rules:
 *  - A tb_t is not thread-safe: calls on the same handle must not overlap.
 *    Different handles are independent.
 *  - Functions marked "real-time safe" never allocate, lock or do I/O and
 *    can be called from an audio callback.
 */
#ifndef TUNERBASE_H
#define TUNERBASE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Repeats the number in VERSION: see docs/releasing.md. */
#define TB_VERSION_MAJOR 0
#define TB_VERSION_MINOR 1
#define TB_VERSION_PATCH 0

/** Maximum number of strings accepted by tb_set_tuning(). */
#define TB_MAX_STRINGS 12

/** Required alignment, in bytes, of a memory block passed to tb_create(). */
#define TB_MEMORY_ALIGNMENT 16

/** Opaque handle to one tuner engine. */
typedef struct tb_t tb_t;

/** Status codes. Errors are always negative. */
typedef enum {
    TB_OK = 0,
    TB_ERR_INVALID_ARGUMENT = -1,
    TB_ERR_INVALID_CONFIG = -2,
    TB_ERR_OUT_OF_MEMORY = -3,
    TB_ERR_BUFFER_TOO_SMALL = -4,
    TB_ERR_BAD_ALIGNMENT = -5
} tb_status;

/** Engine configuration. Start from tb_default_config(). In every field
 *  except input_rate, 0 means "use the default". Units: Hz and seconds. */
typedef struct {
    float input_rate;              /**< Hz. Rate of the audio passed in. Required. */
    float analysis_rate;           /**< Hz. input_rate / k, k = 1..6. Default: input_rate. */
    float window_seconds;          /**< s. Analysis frame length. Default 0.09. */
    float hop_seconds;             /**< s. Time between analyses. Default: half the window. */
    float min_hz;                  /**< Hz. Lowest fundamental. Default 30. */
    float max_hz;                  /**< Hz. Highest fundamental. Default 1500. */
    float reference_hz;            /**< Hz. Frequency of A4. Default 440. */
    float in_tune_cents;           /**< cents. In-tune threshold. Default 5. */
    float in_tune_seconds;         /**< s. Time within the threshold before in_tune. Default 0.75. */
    float stable_seconds;          /**< s. Stable time before note_on. Default 0.25. */
    float noise_half_life_seconds; /**< s. Noise floor adaptation half-life. Default 5. */
} tb_config;

/** Result of the latest analysis. Filled by tb_get_result(). */
typedef struct {
    uint32_t sequence;      /**< Incremented after every analysis; wraps. */
    int note_on;            /**< 1 while a stable note is sounding. */
    int pitch_locked;       /**< 1 while the engine is locked to the current pitch. */
    float hz;               /**< Hz. Smoothed fundamental: the value to display. 0 before the first note. */
    float raw_hz;           /**< Hz. Unsmoothed fundamental of the latest analysis. */
    int midi_note;          /**< MIDI note that cents refers to, or -1. */
    const char *note_name;  /**< "C" ... "B", or "-". Static storage, never NULL. */
    int octave;             /**< Scientific octave of midi_note (A4 = 440 Hz). */
    float cents;            /**< cents. Error of hz relative to target_hz. Negative = flat. */
    float target_hz;        /**< Hz. Nearest note (chromatic) or target string. */
    int string_index;       /**< Target string, or -1 in chromatic mode / not detected. */
    float level;            /**< Note strength relative to the noise floor (linear). */
    float confidence;       /**< 0..1. Confidence in the detected string. */
    int in_tune;            /**< 1 after staying within in_tune_cents for in_tune_seconds. */
    float in_tune_progress; /**< 0..1. Progress towards in_tune. */
} tb_result;

/** State of the optional needle helper (a critically damped spring). */
typedef struct {
    float position; /**< Current position, in the unit of the target. */
    float velocity; /**< Units per second. Do not modify. */
    float omega;    /**< rad/s. Set by tb_needle_init(). */
} tb_needle;

/* ---- Lifecycle ---------------------------------------------------------- */

/** Returns a configuration with every default set and input_rate filled in.
 *  Real-time safe. */
tb_config tb_default_config(float input_rate);

/** Checks a configuration without creating an engine.
 *  Returns TB_OK, TB_ERR_INVALID_ARGUMENT or TB_ERR_INVALID_CONFIG. */
tb_status tb_validate_config(const tb_config *cfg);

/** Bytes needed by an engine with this configuration, or 0 if it is invalid. */
size_t tb_required_memory(const tb_config *cfg);

/** Creates an engine. memory = NULL: the library allocates. Otherwise a block of
 *  at least tb_required_memory() bytes aligned to TB_MEMORY_ALIGNMENT, owned by
 *  the caller and valid until tb_destroy(). status is optional.
 *  Returns NULL on failure. Not real-time safe. */
tb_t *tb_create(const tb_config *cfg, void *memory, size_t memory_size, tb_status *status);

/** Releases an engine. Frees memory only if the library allocated it. NULL is ignored. */
void tb_destroy(tb_t *t);

/** Clears the analysis state, keeping configuration, tuning and reference.
 *  Real-time safe. */
tb_status tb_reset(tb_t *t);

/* ---- Processing --------------------------------------------------------- */

/** Feeds mono audio in [-1, 1], in blocks of any size. Real-time safe.
 *  Returns the number of analyses run, or a negative tb_status. */
int tb_process_f32(tb_t *t, const float *samples, int count);

/** Same as tb_process_f32() for 16-bit samples (sample / 32768). Real-time safe. */
int tb_process_i16(tb_t *t, const int16_t *samples, int count);

/** Copies the result of the latest analysis. Cheap; real-time safe. */
tb_status tb_get_result(const tb_t *t, tb_result *out);

/* ---- Runtime settings --------------------------------------------------- */

/** String mode with count target frequencies (Hz), or chromatic mode with
 *  string_hz = NULL and count = 0. Real-time safe. */
tb_status tb_set_tuning(tb_t *t, const float *string_hz, int count);

/** Sets the frequency of A4, 400..480 Hz. Real-time safe. */
tb_status tb_set_reference_hz(tb_t *t, float a4_hz);

/* ---- Needle helper ------------------------------------------------------ */

/** Initialises a needle that settles on a new value in about response_seconds. */
void tb_needle_init(tb_needle *n, float response_seconds, float start_position);

/** Moves the needle towards target by dt_seconds (clamped to 0.1 s).
 *  Returns the new position. Call once per display frame. */
float tb_needle_step(tb_needle *n, float target, float dt_seconds);

/* ---- Utilities ---------------------------------------------------------- */

/** Library version, e.g. "0.1.0". Static storage. */
const char *tb_version(void);

/** Short English description of a status code. Static storage, never NULL. */
const char *tb_status_string(int status);

#ifdef __cplusplus
}
#endif

#endif /* TUNERBASE_H */
