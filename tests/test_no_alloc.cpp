// Verifies that processing never allocates: malloc and friends are wrapped
// at link time (-Wl,--wrap=...) and counted while the engine runs.
#include <stdio.h>
#include <stdlib.h>

#include <vector>

#include "check.h"
#include "signal.h"
#include "tunerbase.h"

extern "C" {
void *__real_malloc(size_t);
void *__real_calloc(size_t, size_t);
void *__real_realloc(void *, size_t);
void __real_free(void *);

static bool g_watch = false;
static int g_calls = 0;

void *__wrap_malloc(size_t n) {
    if (g_watch) ++g_calls;
    return __real_malloc(n);
}
void *__wrap_calloc(size_t a, size_t b) {
    if (g_watch) ++g_calls;
    return __real_calloc(a, b);
}
void *__wrap_realloc(void *p, size_t n) {
    if (g_watch) ++g_calls;
    return __real_realloc(p, n);
}
void __wrap_free(void *p) {
    if (g_watch && p) ++g_calls;
    __real_free(p);
}
}

int main() {
    const float rates[][2] = {{48000.0f, 0.0f}, {22050.0f, 0.0f}, {48000.0f, 16000.0f}};
    for (const auto &rate : rates) {
        tb_config c = tb_default_config(rate[0]);
        c.analysis_rate = rate[1];
        tb_t *t = tb_create(&c, nullptr, 0, nullptr);

        std::vector<float> audio;
        sig::Noise noise;
        sig::Tone tone;
        tone.hz = 110.0;
        sig::add_tone(audio, rate[0], 2.0, tone, 0.01, &noise);
        std::vector<int16_t> pcm(audio.size());
        for (size_t i = 0; i < audio.size(); ++i) pcm[i] = static_cast<int16_t>(audio[i] * 30000.0f);
        const float strings[2] = {110.0f, 220.0f};
        tb_result r;
        tb_needle needle;
        tb_needle_init(&needle, 0.15f, 0.0f);

        g_calls = 0;
        g_watch = true;
        int analyses = tb_process_f32(t, audio.data(), static_cast<int>(audio.size()));
        analyses += tb_process_i16(t, pcm.data(), static_cast<int>(pcm.size()));
        tb_get_result(t, &r);
        tb_set_tuning(t, strings, 2);
        tb_set_reference_hz(t, 441.0f);
        tb_needle_step(&needle, r.cents, 0.016f);
        tb_reset(t);
        g_watch = false;

        printf("  %.0f Hz (analysis %.0f): %d analyses, %d allocator calls\n", rate[0],
               rate[1] ? rate[1] : rate[0], analyses, g_calls);
        CHECK(analyses > 0, "no analyses ran");
        CHECK(g_calls == 0, "%d allocator calls while processing", g_calls);
        tb_destroy(t);
    }
    return CHECK_SUMMARY("test_no_alloc");
}
