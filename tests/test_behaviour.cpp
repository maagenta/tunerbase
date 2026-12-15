// Behaviour: stability, response time, string mode and in-tune logic.
#include <math.h>
#include <stdio.h>
#include <string.h>

#include <vector>

#include "check.h"
#include "run.h"
#include "signal.h"
#include "tunerbase.h"

namespace {

constexpr double kRate = 48000.0;

tb_t *make(const float *strings = nullptr, int count = 0) {
    tb_config c = tb_default_config(static_cast<float>(kRate));
    tb_t *t = tb_create(&c, nullptr, 0, nullptr);
    if (count) tb_set_tuning(t, strings, count);
    return t;
}

int count_on_transitions(const std::vector<Frame> &frames) {
    int n = 0;
    int prev = 0;
    for (const Frame &f : frames) {
        if (f.r.note_on && !prev) ++n;
        prev = f.r.note_on;
    }
    return n;
}

double first_time(const std::vector<Frame> &frames, double after, bool (*pred)(const tb_result &)) {
    for (const Frame &f : frames) {
        if (f.time >= after && pred(f.r)) return f.time;
    }
    return -1.0;
}

void noise_never_triggers() {
    tb_t *t = make();
    std::vector<float> audio;
    sig::Noise noise;
    sig::add_noise(audio, kRate, 4.0, 0.05, noise);
    auto frames = run(t, audio, kRate);
    int on = 0;
    for (const Frame &f : frames) on += f.r.note_on;
    CHECK(on == 0, "white noise produced %d note_on frames", on);
    tb_destroy(t);
}

void silence_never_triggers() {
    tb_t *t = make();
    std::vector<float> audio;
    sig::add_silence(audio, kRate, 2.0);
    auto frames = run(t, audio, kRate);
    int on = 0;
    for (const Frame &f : frames) on += f.r.note_on;
    CHECK(on == 0 && !frames.empty(), "silence produced %d note_on frames", on);
    tb_destroy(t);
}

void plucked_note_is_steady() {
    tb_t *t = make();
    std::vector<float> audio;
    sig::Noise noise;
    sig::add_noise(audio, kRate, 0.5, 0.002, noise);
    sig::Tone tone;
    tone.hz = 110.0;
    tone.amplitude = 0.5;
    tone.decay_seconds = 1.5;  // a plucked string fading out
    sig::add_tone(audio, kRate, 5.0, tone, 0.002, &noise);
    auto frames = run(t, audio, kRate);

    int transitions = count_on_transitions(frames);
    double on_time = 0.0, start = -1.0;
    double sum = 0.0, sum2 = 0.0;
    int n = 0;
    for (const Frame &f : frames) {
        if (!f.r.note_on) continue;
        if (start < 0) start = f.time;
        on_time = f.time - start;
        if (f.time > start + 0.3 && f.time < start + 2.0) {
            sum += f.r.cents;
            sum2 += f.r.cents * f.r.cents;
            ++n;
        }
    }
    double sd = n ? sqrt(fmax(0.0, sum2 / n - (sum / n) * (sum / n))) : 99.0;
    printf("  plucked 110 Hz: on after %.2f s, lasted %.2f s, %d on-transitions, jitter %.3f cents\n",
           start - 0.5, on_time, transitions, sd);
    CHECK(transitions == 1, "note flickered: %d on-transitions", transitions);
    CHECK(start - 0.5 < 0.45, "note took %.2f s to appear", start - 0.5);
    CHECK(on_time > 2.5, "note lasted only %.2f s while fading", on_time);
    CHECK(sd < 0.5, "reading jitter %.3f cents", sd);
    tb_destroy(t);
}

bool is_d3(const tb_result &r) { return r.note_on && r.midi_note == 50; }

void string_change_is_fast() {
    tb_t *t = make();
    std::vector<float> audio;
    sig::Noise noise;
    sig::Tone a;
    a.hz = 110.0;
    a.decay_seconds = 2.0;
    sig::add_tone(audio, kRate, 1.5, a, 0.002, &noise);
    sig::Tone d;
    d.hz = 146.83;
    d.decay_seconds = 2.0;
    sig::add_tone(audio, kRate, 1.5, d, 0.002, &noise);
    auto frames = run(t, audio, kRate);

    double when = first_time(frames, 1.5, is_d3);
    printf("  A2 -> D3: new note shown after %.2f s\n", when - 1.5);
    CHECK(when > 0 && when - 1.5 < 0.5, "string change took %.2f s", when - 1.5);
    tb_destroy(t);
}

bool in_tune(const tb_result &r) { return r.in_tune != 0; }
bool note_on(const tb_result &r) { return r.note_on != 0; }

void in_tune_needs_time() {
    const float guitar[6] = {82.41f, 110.0f, 146.83f, 196.0f, 246.94f, 329.63f};

    tb_t *t = make(guitar, 6);
    std::vector<float> audio;
    sig::Noise noise;
    sig::Tone g;
    g.hz = 196.0 * sig::cents_to_ratio(2.0);  // G string, 2 cents sharp
    sig::add_tone(audio, kRate, 2.5, g, 0.002, &noise);
    auto frames = run(t, audio, kRate);
    double on = first_time(frames, 0.0, note_on);
    double tuned = first_time(frames, 0.0, in_tune);
    const tb_result &last = frames.back().r;
    printf("  G +2 cents: on at %.2f s, in tune at %.2f s, string %d, cents %+.2f\n", on, tuned,
           last.string_index, last.cents);
    CHECK(tuned > 0 && tuned - on >= 0.7 && tuned - on < 1.2, "in tune %.2f s after note on",
          tuned - on);
    CHECK(last.string_index == 3 && fabs(last.cents - 2.0) < 1.0, "string %d, %.2f cents",
          last.string_index, last.cents);
    tb_destroy(t);

    t = make(guitar, 6);
    audio.clear();
    g.hz = 196.0 * sig::cents_to_ratio(-30.0);  // 30 cents flat: never in tune
    sig::add_tone(audio, kRate, 2.5, g, 0.002, &noise);
    frames = run(t, audio, kRate);
    tuned = first_time(frames, 0.0, in_tune);
    const tb_result &flat = frames.back().r;
    CHECK(tuned < 0, "30 cents flat reported in tune");
    CHECK(flat.string_index == 3 && fabs(flat.cents + 30.0) < 1.0, "flat G: string %d, %.2f cents",
          flat.string_index, flat.cents);
    CHECK(strcmp(flat.note_name, "G") == 0 && flat.octave == 3, "target note %s%d", flat.note_name,
          flat.octave);
    tb_destroy(t);
}

void far_off_string_in_string_mode() {
    const float guitar[6] = {82.41f, 110.0f, 146.83f, 196.0f, 246.94f, 329.63f};
    tb_t *t = make(guitar, 6);
    std::vector<float> audio;
    sig::Noise noise;
    sig::Tone e;
    e.hz = 82.41 * sig::cents_to_ratio(-150.0);  // low E tuned down 1.5 semitones
    sig::add_tone(audio, kRate, 2.0, e, 0.002, &noise);
    auto frames = run(t, audio, kRate);
    const tb_result &r = frames.back().r;
    printf("  low E -150 cents: string %d, cents %+.1f\n", r.string_index, r.cents);
    CHECK(r.string_index == 0 && fabs(r.cents + 150.0) < 2.0, "string %d, %.1f cents", r.string_index,
          r.cents);
    tb_destroy(t);
}

// Re-plucking the same string after tuning it: the note must not drop out,
// and the reading must follow the new pitch at once.
void repluck_is_seamless() {
    tb_t *t = make();
    std::vector<float> audio;
    sig::Noise noise;
    sig::add_noise(audio, kRate, 0.4, 0.003, noise);
    sig::Tone a;
    a.hz = 110.0 * sig::cents_to_ratio(-18.0);
    a.decay_seconds = 1.2;
    a.amplitude = 0.6;
    sig::add_tone(audio, kRate, 2.0, a, 0.003, &noise);  // pluck ends at 2.4 s
    a.hz = 110.0 * sig::cents_to_ratio(-3.0);
    sig::add_tone(audio, kRate, 2.0, a, 0.003, &noise);
    auto frames = run(t, audio, kRate);

    int dropouts = 0;
    double settled = -1.0;
    bool was_on = false;
    for (const Frame &f : frames) {
        if (was_on && !f.r.note_on && f.time < 4.0) ++dropouts;
        was_on = was_on || f.r.note_on;
        if (settled < 0 && f.time > 2.4 && f.r.note_on && fabs(f.r.cents + 3.0) < 1.0) settled = f.time;
    }
    printf("  re-pluck: %d dropouts, new pitch read %.2f s after the pluck\n", dropouts, settled - 2.4);
    CHECK(dropouts == 0, "the note dropped out %d times on a re-pluck", dropouts);
    CHECK(settled > 0 && settled - 2.4 < 0.15, "re-pluck reading took %.2f s", settled - 2.4);
    tb_destroy(t);
}

// Moving to another string in string mode must never show the new note
// against the old string (a reading hundreds of cents off).
void string_switch_never_misreports() {
    const float guitar[6] = {82.41f, 110.0f, 146.83f, 196.0f, 246.94f, 329.63f};
    tb_t *t = make(guitar, 6);
    std::vector<float> audio;
    sig::Noise noise;
    sig::Tone x;
    x.decay_seconds = 1.2;
    for (double hz : {110.0, 146.83 * sig::cents_to_ratio(25.0), 82.41, 329.63, 196.0}) {
        x.hz = hz;
        sig::add_tone(audio, kRate, 1.5, x, 0.003, &noise);
    }
    auto frames = run(t, audio, kRate);
    int bad = 0;
    for (const Frame &f : frames) {
        if (f.r.note_on && fabs(f.r.cents) > 60.0) ++bad;
    }
    CHECK(bad == 0, "%d frames showed a reading more than 60 cents off its string", bad);
    tb_destroy(t);
}

void reset_clears_state() {
    tb_t *t = make();
    std::vector<float> audio;
    sig::Tone a;
    a.hz = 220.0;
    sig::add_tone(audio, kRate, 1.0, a);
    run(t, audio, kRate);
    tb_result before, after;
    tb_get_result(t, &before);
    tb_reset(t);
    tb_get_result(t, &after);
    CHECK(before.note_on == 1, "note on before reset");
    CHECK(after.note_on == 0 && after.midi_note == -1 && after.sequence == before.sequence,
          "reset clears the result but keeps the sequence");
    tb_destroy(t);
}

void reference_changes_naming() {
    tb_t *t = make();
    tb_set_reference_hz(t, 432.0f);
    std::vector<float> audio;
    sig::Tone a;
    a.hz = 432.0;
    sig::add_tone(audio, kRate, 1.0, a);
    auto frames = run(t, audio, kRate);
    const tb_result &r = frames.back().r;
    CHECK(r.midi_note == 69 && fabs(r.cents) < 1.0, "432 Hz with A4=432: midi %d, %.2f cents",
          r.midi_note, r.cents);
    tb_destroy(t);
}

void block_size_does_not_matter() {
    std::vector<float> audio;
    sig::Tone a;
    a.hz = 146.83;
    sig::add_tone(audio, kRate, 1.0, a);
    float results[3];
    int blocks[3] = {1, 37, 4096};
    for (int i = 0; i < 3; ++i) {
        tb_t *t = make();
        auto frames = run(t, audio, kRate, blocks[i]);
        results[i] = frames.back().r.hz;
        tb_destroy(t);
    }
    CHECK(results[0] == results[1] && results[1] == results[2],
          "different block sizes give different results: %f %f %f", results[0], results[1],
          results[2]);
}

void int16_matches_float() {
    std::vector<float> audio;
    sig::Tone a;
    a.hz = 196.0;
    sig::add_tone(audio, kRate, 1.0, a);
    std::vector<int16_t> pcm(audio.size());
    std::vector<float> quantised(audio.size());
    for (size_t i = 0; i < audio.size(); ++i) {
        pcm[i] = static_cast<int16_t>(lrintf(audio[i] * 32767.0f));
        quantised[i] = static_cast<float>(pcm[i]) / 32768.0f;
    }
    tb_t *a1 = make();
    tb_t *a2 = make();
    tb_process_i16(a1, pcm.data(), static_cast<int>(pcm.size()));
    tb_process_f32(a2, quantised.data(), static_cast<int>(quantised.size()));
    tb_result r1, r2;
    tb_get_result(a1, &r1);
    tb_get_result(a2, &r2);
    CHECK(r1.hz == r2.hz && r1.sequence == r2.sequence, "int16 and float paths differ");
    tb_destroy(a1);
    tb_destroy(a2);
}

}  // namespace

int main() {
    noise_never_triggers();
    silence_never_triggers();
    plucked_note_is_steady();
    string_change_is_fast();
    in_tune_needs_time();
    far_off_string_in_string_mode();
    repluck_is_seamless();
    string_switch_never_misreports();
    reset_clears_state();
    reference_changes_naming();
    block_size_does_not_matter();
    int16_matches_float();
    return CHECK_SUMMARY("test_behaviour");
}
