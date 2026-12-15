// Salience: scores every candidate fundamental by the energy of its harmonics.
#ifndef TB_CORE_SALIENCE_H
#define TB_CORE_SALIENCE_H

#include "arena.h"
#include "booster.h"
#include "salience_grid.h"

namespace tb {

class Salience {
public:
    static constexpr int kMaxHarmonics = 19;

    void init(const SalienceGrid &grid, float bin_hz, int bin_count, Arena &arena);

    // For each candidate and each harmonic below the usable band, takes the
    // minimum magnitude over 3 bins around the harmonic (sliding within half a
    // grid step for high harmonics) and adds it with the harmonic's weight.
    // The 3-bin minima of the boosted spectrum are computed once per analysis. Bands are computed on the fly. Bins are
    // read through the booster's gain.
    void compute(const float *magnitudes, const Booster &booster);

    float *values() { return values_; }
    const float *values() const { return values_; }
    int count() const { return grid_ ? grid_->count() : 0; }

private:
    const SalienceGrid *grid_ = nullptr;
    float weights_[kMaxHarmonics] = {};
    float bin_hz_ = 0.0f;
    int bin_count_ = 0;
    float max_bin_ = 0.0f;  // highest usable bin (as a fractional position)
    float *values_ = nullptr;
    float *min3_ = nullptr;  // per bin: min of the boosted magnitudes of bins k-1, k, k+1
};

}  // namespace tb

#endif
