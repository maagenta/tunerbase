#include "tuning.h"

#include "mathx.h"

namespace tb {

void Tuning::init(float reference_hz, float min_hz, float max_hz) {
    reference_hz_ = reference_hz;
    min_hz_ = min_hz;
    max_hz_ = max_hz;
    count_ = 0;
}

tb_status Tuning::set_strings(const float *hz, int count) {
    if (count < 0 || count > TB_MAX_STRINGS) return TB_ERR_INVALID_ARGUMENT;
    if (count > 0 && !hz) return TB_ERR_INVALID_ARGUMENT;
    for (int i = 0; i < count; ++i) {
        if (!(hz[i] >= min_hz_ && hz[i] <= max_hz_)) return TB_ERR_INVALID_ARGUMENT;
    }
    for (int i = 0; i < count; ++i) strings_hz_[i] = hz[i];
    count_ = count;
    return TB_OK;
}

tb_status Tuning::set_reference(float hz) {
    if (!(hz >= 400.0f && hz <= 480.0f)) return TB_ERR_INVALID_ARGUMENT;
    reference_hz_ = hz;
    return TB_OK;
}

int Tuning::midi_of(float hz) const {
    float m = 69.0f + 12.0f * log2f(max_f(hz, kTiny) / reference_hz_);
    return clamp_i(static_cast<int>(lroundf(m)), 0, 127);
}

Target Tuning::nearest_note(float hz) const {
    Target t;
    t.midi = midi_of(hz);
    t.hz = reference_hz_ * exp2f(static_cast<float>(t.midi - 69) / 12.0f);
    return t;
}

int Tuning::nearest_string(float hz) const {
    int best = -1;
    float best_dist = 0.0f;
    for (int i = 0; i < count_; ++i) {
        float d = fabsf(cents_between(hz, strings_hz_[i]));
        if (best < 0 || d < best_dist) {
            best = i;
            best_dist = d;
        }
    }
    return best;
}

Target Tuning::string_target(int index) const {
    Target t;
    if (index < 0 || index >= count_) return t;
    t.hz = strings_hz_[index];
    t.midi = midi_of(t.hz);
    t.string_index = index;
    return t;
}

}  // namespace tb
