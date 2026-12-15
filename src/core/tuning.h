// Tuning: knows what the note should be (nearest note, or a target string).
#ifndef TB_CORE_TUNING_H
#define TB_CORE_TUNING_H

#include "../tunerbase.h"

namespace tb {

struct Target {
    float hz = 0.0f;
    int midi = -1;
    int string_index = -1;  // -1 in chromatic mode
};

class Tuning {
public:
    void init(float reference_hz, float min_hz, float max_hz);

    tb_status set_strings(const float *hz, int count);
    tb_status set_reference(float hz);

    bool is_chromatic() const { return count_ == 0; }
    int string_count() const { return count_; }
    float reference() const { return reference_hz_; }

    // Nearest equal-tempered note.
    Target nearest_note(float hz) const;
    // Nearest string (by distance in cents). Only valid in string mode.
    int nearest_string(float hz) const;
    // Target for a given string.
    Target string_target(int index) const;

    int midi_of(float hz) const;  // nearest MIDI note

private:
    float strings_hz_[TB_MAX_STRINGS] = {};
    int count_ = 0;
    float reference_hz_ = 440.0f;
    float min_hz_ = 0.0f;
    float max_hz_ = 0.0f;
};

}  // namespace tb

#endif
