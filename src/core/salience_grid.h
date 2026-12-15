// SalienceGrid: the candidate fundamentals, 5 per semitone (20 cents apart)
// from min_hz to max_hz. The grid only chooses the note; the Refiner measures
// the exact frequency, so a finer grid would only cost time.
#ifndef TB_CORE_SALIENCE_GRID_H
#define TB_CORE_SALIENCE_GRID_H

#include "arena.h"

namespace tb {

class SalienceGrid {
public:
    static constexpr int kStepsPerSemitone = 5;
    static constexpr int kStepsPerOctave = 12 * kStepsPerSemitone;

    void init(float min_hz, float max_hz, Arena &arena);

    int count() const { return count_; }
    float hz(int i) const { return hz_[i]; }

    // Frequency at a fractional grid position, and the inverse.
    float hz_at(float index) const;
    float index_of(float hz) const;

    // Number of grid steps that span a frequency ratio.
    static float steps_for_ratio(float ratio);

private:
    float min_hz_ = 0.0f;
    int count_ = 0;
    float *hz_ = nullptr;
};

}  // namespace tb

#endif
