#include "booster.h"

#include "mathx.h"

namespace tb {

namespace {
// Provisional: gain = sqrt(1 + (corner / f)^2), capped. About 1.6x at 82 Hz
// and 2.6x at 41 Hz; below 1.01x above about 700 Hz, where it stops.
constexpr float kCornerHz = 100.0f;
constexpr float kMaxGain = 3.0f;
constexpr float kMinGain = 1.01f;

float gain_at(float hz) {
    float r = kCornerHz / max_f(hz, 1.0f);
    return min_f(kMaxGain, sqrtf(1.0f + r * r));
}
}  // namespace

void Booster::init(float bin_hz, int bin_count, Arena &arena) {
    count_ = 0;
    while (count_ < bin_count && gain_at(static_cast<float>(count_) * bin_hz) >= kMinGain) ++count_;
    gains_ = arena.alloc<float>(static_cast<size_t>(count_));
    if (!gains_) return;  // counting mode
    for (int k = 0; k < count_; ++k) gains_[k] = gain_at(static_cast<float>(k) * bin_hz);
}

}  // namespace tb
