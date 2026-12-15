#include "engine.h"

namespace tb {

namespace {
// Samples converted/decimated per step, on the stack. Keeps process() free of
// heap buffers while accepting blocks of any size.
constexpr int kChunk = 64;

inline float to_float(float x) { return x; }
inline float to_float(int16_t x) { return static_cast<float>(x) * (1.0f / 32768.0f); }
}  // namespace

void Engine::init(const Config &cfg, Arena &arena) {
    cfg_ = cfg;
    decimator_.init(cfg.decimation, arena);
    input_.init(cfg.frame_size, cfg.hop_size, arena);
    spectrum_.init(cfg.frame_size, cfg.fft_size, cfg.rate, arena);
    grid_.init(cfg.user.min_hz, cfg.user.max_hz, arena);
    booster_.init(spectrum_.bin_hz(), spectrum_.bin_count(), arena);
    salience_.init(grid_, spectrum_.bin_hz(), spectrum_.bin_count(), arena);
    refiner_.init(spectrum_.bin_hz(), spectrum_.bin_count());
    follower_.init(cfg.frame_rate);
    noise_.init(grid_, cfg.frame_rate, cfg.user.noise_half_life_seconds, arena);
    note_.init(cfg.frame_rate, cfg.user.stable_seconds);
    tuning_.init(cfg.user.reference_hz, cfg.user.min_hz, cfg.user.max_hz);
    policy_.init(cfg);
    clear_result();
}

void Engine::clear_result() {
    result_ = tb_result{};
    result_.midi_note = -1;
    result_.note_name = "-";
    result_.string_index = -1;
}

void Engine::reset() {
    decimator_.reset();
    input_.reset();
    follower_.reset();
    noise_.reset();
    note_.reset();
    policy_.reset();
    uint32_t seq = result_.sequence;
    clear_result();
    result_.sequence = seq;  // keep counting, so readers still see new results
}

tb_status Engine::set_tuning(const float *hz, int count) {
    tb_status s = tuning_.set_strings(hz, count);
    if (s == TB_OK) policy_.reset_string();
    return s;
}

tb_status Engine::set_reference_hz(float hz) {
    tb_status s = tuning_.set_reference(hz);
    if (s == TB_OK) policy_.reset_string();
    return s;
}

int Engine::process(const float *samples, int count) { return process_any(samples, count); }
int Engine::process(const int16_t *samples, int count) { return process_any(samples, count); }

template <typename T>
int Engine::process_any(const T *samples, int count) {
    float in[kChunk];
    float out[kChunk];
    int analyses = 0;
    for (int done = 0; done < count;) {
        int n = count - done < kChunk ? count - done : kChunk;
        for (int i = 0; i < n; ++i) in[i] = to_float(samples[done + i]);
        int m = decimator_.process(in, n, out);
        analyses += feed(out, m);
        done += n;
    }
    return analyses;
}

int Engine::feed(const float *samples, int count) {
    int analyses = 0;
    while (count > 0) {
        int used = input_.write(samples, count);
        samples += used;
        count -= used;
        if (input_.frame_ready()) {
            analyse();
            input_.advance();
            ++analyses;
        }
    }
    return analyses;
}

void Engine::analyse() {
    spectrum_.compute(input_.frame());
    salience_.compute(spectrum_.magnitudes(), booster_);
    float *values = salience_.values();

    // The noise floor is read by the note state, then updated with this frame,
    // freezing the harmonics of the note that is sounding or stabilising, so a
    // note that is already ringing when the engine starts is not learned as noise.
    Peak peak = note_.update(values, grid_, noise_, follower_.value());
    if (peak.valid) follower_.update(peak.value);
    if (peak.transient) {
        // A one-analysis glitch (e.g. a pick attack) while a note is held:
        // keep the held note frozen in the noise floor and leave the result as is.
        noise_.update(values, note_.locked_index());
        ++result_.sequence;
        return;
    }
    const bool tracking = note_.is_on() || note_.stable_frames() > 0;
    noise_.update(values, tracking ? peak.index : -1.0f);

    // The salience chose the note; the spectrum gives its exact frequency.
    if (peak.valid) peak.hz = refiner_.refine(peak.hz, spectrum_.magnitudes());

    policy_.update(peak, note_, tuning_, &result_);
    ++result_.sequence;
}

}  // namespace tb
