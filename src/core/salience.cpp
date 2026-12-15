#include "salience.h"

#include "mathx.h"

namespace tb {

namespace {
// Each harmonic is measured as the minimum over 3 adjacent bins: a real
// partial is wide enough to raise all three, a narrow spike or the skirt of a
// neighbouring partial is not.
// The 3-bin window may slide within half a grid step of the expected
// position (the worst misalignment between a candidate and the true pitch);
// this only matters for high harmonics, where that misalignment spans bins.
const float kSlideRelative = exp2f(0.5f / static_cast<float>(SalienceGrid::kStepsPerOctave)) - 1.0f;
// Harmonics above this fraction of the Nyquist frequency are ignored.
constexpr float kUsableBand = 0.95f;
}  // namespace

void Salience::init(const SalienceGrid &grid, float bin_hz, int bin_count, Arena &arena) {
    grid_ = &grid;
    bin_hz_ = bin_hz;
    bin_count_ = bin_count;
    max_bin_ = kUsableBand * static_cast<float>(bin_count - 1);
    // Weight of harmonic h: 1 / sqrt(h). Provisional.
    for (int h = 1; h <= kMaxHarmonics; ++h) weights_[h - 1] = 1.0f / sqrtf(static_cast<float>(h));
    values_ = arena.alloc<float>(static_cast<size_t>(grid.count()));
    min3_ = arena.alloc<float>(static_cast<size_t>(bin_count));
}

void Salience::compute(const float *mag, const Booster &booster) {
    // 3-bin minima of the boosted spectrum, once per analysis.
    float prev = mag[0] * booster.gain(0);
    float cur = mag[1] * booster.gain(1);
    min3_[0] = 0.0f;
    for (int k = 1; k < bin_count_ - 1; ++k) {
        float next = mag[k + 1] * booster.gain(k + 1);
        min3_[k] = min_f(prev, min_f(cur, next));
        prev = cur;
        cur = next;
    }
    min3_[bin_count_ - 1] = 0.0f;

    const int n = grid_->count();
    const float inv_bin = 1.0f / bin_hz_;
    for (int i = 0; i < n; ++i) {
        const float f0_bins = grid_->hz(i) * inv_bin;
        float acc = 0.0f;
        for (int h = 1; h <= kMaxHarmonics; ++h) {
            float center = f0_bins * static_cast<float>(h);
            float slide = center * kSlideRelative;
            if (center + slide + 1.0f > max_bin_) break;
            int lo = max_i(2, round_pos(center - slide));
            int hi = max_i(lo, round_pos(center + slide));
            float best = min3_[lo];
            for (int c = lo + 1; c <= hi; ++c) best = max_f(best, min3_[c]);
            acc += weights_[h - 1] * best;
        }
        values_[i] = acc;
    }
}

}  // namespace tb
