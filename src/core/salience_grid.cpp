#include "salience_grid.h"

#include "mathx.h"

namespace tb {

void SalienceGrid::init(float min_hz, float max_hz, Arena &arena) {
    min_hz_ = min_hz;
    count_ = static_cast<int>(floorf(steps_for_ratio(max_hz / min_hz))) + 1;
    hz_ = arena.alloc<float>(static_cast<size_t>(count_));
    if (!hz_) return;  // counting mode
    for (int i = 0; i < count_; ++i) hz_[i] = hz_at(static_cast<float>(i));
}

float SalienceGrid::hz_at(float index) const {
    return min_hz_ * exp2f(index / static_cast<float>(kStepsPerOctave));
}

float SalienceGrid::index_of(float hz) const {
    return steps_for_ratio(hz / min_hz_);
}

float SalienceGrid::steps_for_ratio(float ratio) {
    return static_cast<float>(kStepsPerOctave) * log2f(ratio);
}

}  // namespace tb
