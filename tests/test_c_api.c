/* Public API tests, written in plain C to prove the header is C-compatible. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "tunerbase.h"

static void test_defaults(void) {
    tb_config c = tb_default_config(48000.0f);
    CHECK(c.input_rate == 48000.0f, "input_rate kept");
    CHECK(c.window_seconds > 0.0f, "window default set");
    CHECK(tb_validate_config(&c) == TB_OK, "default config is valid");
    CHECK(tb_validate_config(NULL) == TB_ERR_INVALID_ARGUMENT, "NULL config");
}

static void test_invalid_configs(void) {
    tb_config c;

    c = tb_default_config(1000.0f);
    CHECK(tb_validate_config(&c) == TB_ERR_INVALID_CONFIG, "input_rate too low");

    c = tb_default_config(48000.0f);
    c.analysis_rate = 44100.0f;
    CHECK(tb_validate_config(&c) == TB_ERR_INVALID_CONFIG, "non-integer decimation");

    c = tb_default_config(48000.0f);
    c.analysis_rate = 6000.0f;
    CHECK(tb_validate_config(&c) == TB_ERR_INVALID_CONFIG, "decimation factor 8");

    c = tb_default_config(8000.0f);
    c.max_hz = 4500.0f;
    CHECK(tb_validate_config(&c) == TB_ERR_INVALID_CONFIG, "max_hz above Nyquist");

    c = tb_default_config(48000.0f);
    c.min_hz = 500.0f;
    c.max_hz = 400.0f;
    CHECK(tb_validate_config(&c) == TB_ERR_INVALID_CONFIG, "min_hz above max_hz");

    c = tb_default_config(48000.0f);
    c.hop_seconds = 1.0f;
    CHECK(tb_validate_config(&c) == TB_ERR_INVALID_CONFIG, "hop longer than window");

    c = tb_default_config(48000.0f);
    c.reference_hz = 300.0f;
    CHECK(tb_validate_config(&c) == TB_ERR_INVALID_CONFIG, "reference out of range");

    c = tb_default_config(48000.0f);
    c.analysis_rate = 16000.0f;
    CHECK(tb_validate_config(&c) == TB_OK, "48k -> 16k is valid");
}

static void test_create_destroy(void) {
    tb_config c = tb_default_config(44100.0f);
    tb_status st = TB_ERR_OUT_OF_MEMORY;
    tb_t *t = tb_create(&c, NULL, 0, &st);
    CHECK(t != NULL && st == TB_OK, "create with library memory");

    tb_result r;
    CHECK(tb_get_result(t, &r) == TB_OK, "get_result ok");
    CHECK(r.sequence == 0 && r.note_on == 0, "initial result empty");
    CHECK(r.midi_note == -1 && r.string_index == -1, "initial result has no note");
    CHECK(r.note_name != NULL && strcmp(r.note_name, "-") == 0, "initial name is '-'");

    CHECK(tb_process_f32(t, NULL, 0) == 0, "empty block accepted");
    CHECK(tb_process_f32(t, NULL, 10) == TB_ERR_INVALID_ARGUMENT, "NULL samples rejected");
    CHECK(tb_process_f32(NULL, NULL, 0) == TB_ERR_INVALID_ARGUMENT, "NULL handle rejected");
    CHECK(tb_get_result(t, NULL) == TB_ERR_INVALID_ARGUMENT, "NULL result rejected");
    CHECK(tb_reset(t) == TB_OK, "reset ok");
    tb_destroy(t);
    tb_destroy(NULL); /* must be ignored */

    c.input_rate = 5.0f;
    t = tb_create(&c, NULL, 0, &st);
    CHECK(t == NULL && st == TB_ERR_INVALID_CONFIG, "create rejects invalid config");
    CHECK(tb_create(NULL, NULL, 0, &st) == NULL && st == TB_ERR_INVALID_ARGUMENT, "NULL cfg");
}

static void test_static_memory(void) {
    tb_config c = tb_default_config(22050.0f);
    size_t need = tb_required_memory(&c);
    CHECK(need > 0, "required memory reported");
    printf("  memory at 22.05 kHz: %zu bytes\n", need);

    c.input_rate = 48000.0f;
    printf("  memory at 48 kHz:    %zu bytes\n", tb_required_memory(&c));
    c.analysis_rate = 16000.0f;
    printf("  memory at 48 -> 16 kHz: %zu bytes\n", tb_required_memory(&c));
    c = tb_default_config(22050.0f);

    unsigned char *raw = (unsigned char *)malloc(need + 2 * TB_MEMORY_ALIGNMENT);
    unsigned char *aligned =
        (unsigned char *)(((uintptr_t)raw + TB_MEMORY_ALIGNMENT - 1) & ~(uintptr_t)(TB_MEMORY_ALIGNMENT - 1));

    tb_status st;
    CHECK(tb_create(&c, aligned, need - 1, &st) == NULL && st == TB_ERR_BUFFER_TOO_SMALL,
          "too small block rejected");
    CHECK(tb_create(&c, aligned + 1, need, &st) == NULL && st == TB_ERR_BAD_ALIGNMENT,
          "misaligned block rejected");

    tb_t *t = tb_create(&c, aligned, need, &st);
    CHECK(t != NULL && st == TB_OK, "create in caller memory");
    CHECK((unsigned char *)t >= aligned && (unsigned char *)t < aligned + need,
          "engine lives inside the caller's block");

    /* run a tone through it */
    {
        static float block[512];
        int i, k, analyses = 0;
        for (k = 0; k < 60; ++k) {
            for (i = 0; i < 512; ++i)
                block[i] = 0.3f * sinf(6.2831853f * 220.0f * (float)(k * 512 + i) / 22050.0f);
            analyses += tb_process_f32(t, block, 512);
        }
        tb_result r;
        tb_get_result(t, &r);
        CHECK(analyses > 0 && r.sequence == (uint32_t)analyses, "sequence counts analyses");
        CHECK(r.note_on && strcmp(r.note_name, "A") == 0 && r.octave == 3, "220 Hz is A3 (got %s%d)",
              r.note_name, r.octave);
    }
    tb_destroy(t);
    free(raw);
}

static void test_tuning_api(void) {
    tb_config c = tb_default_config(48000.0f);
    tb_t *t = tb_create(&c, NULL, 0, NULL);
    float guitar[6] = {82.41f, 110.0f, 146.83f, 196.0f, 246.94f, 329.63f};
    float bad[1] = {5.0f};
    CHECK(tb_set_tuning(t, guitar, 6) == TB_OK, "set guitar tuning");
    CHECK(tb_set_tuning(t, NULL, 0) == TB_OK, "back to chromatic");
    CHECK(tb_set_tuning(t, NULL, 3) == TB_ERR_INVALID_ARGUMENT, "NULL strings");
    CHECK(tb_set_tuning(t, guitar, TB_MAX_STRINGS + 1) == TB_ERR_INVALID_ARGUMENT, "too many strings");
    CHECK(tb_set_tuning(t, bad, 1) == TB_ERR_INVALID_ARGUMENT, "string outside range");
    CHECK(tb_set_reference_hz(t, 442.0f) == TB_OK, "reference 442");
    CHECK(tb_set_reference_hz(t, 600.0f) == TB_ERR_INVALID_ARGUMENT, "reference out of range");
    tb_destroy(t);
}

static void test_needle(void) {
    tb_needle n;
    int i;
    float pos = 0.0f, max_pos = 0.0f;
    tb_needle_init(&n, 0.15f, 0.0f);
    for (i = 0; i < 60; ++i) { /* 1 s at 60 fps */
        pos = tb_needle_step(&n, 10.0f, 1.0f / 60.0f);
        if (pos > max_pos) max_pos = pos;
    }
    CHECK(fabsf(pos - 10.0f) < 0.01f, "needle settles on target (%f)", pos);
    CHECK(max_pos <= 10.0f + 1e-3f, "needle does not overshoot (%f)", max_pos);

    tb_needle_init(&n, 0.15f, 0.0f);
    for (i = 0; i < 9; ++i) pos = tb_needle_step(&n, 10.0f, 1.0f / 60.0f); /* 0.15 s */
    CHECK(pos > 9.5f && pos < 10.0f, "settles in about the response time (%f)", pos);

    tb_needle_init(&n, 0.15f, 0.0f);
    pos = tb_needle_step(&n, 10.0f, 5.0f); /* a long pause is clamped to 0.1 s */
    CHECK(pos < 9.9f, "long pauses are clamped (%f)", pos);
}

static void test_utilities(void) {
    CHECK(strcmp(tb_version(), TB_EXPECTED_VERSION) == 0,
          "tunerbase.h says %s, VERSION says %s", tb_version(), TB_EXPECTED_VERSION);
    CHECK(strcmp(tb_status_string(TB_ERR_INVALID_CONFIG), "invalid configuration") == 0, "status text");
    CHECK(strcmp(tb_status_string(-99), "unknown status") == 0, "unknown status");
}

int main(void) {
    test_defaults();
    test_invalid_configs();
    test_create_destroy();
    test_static_memory();
    test_tuning_api();
    test_needle();
    test_utilities();
    return CHECK_SUMMARY("test_c_api");
}
