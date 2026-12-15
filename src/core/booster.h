// Booster: a gain curve over the low part of the spectrum, compensating for
// small microphones, which pick up low frequencies poorly.
//
// The gain is applied to spectrum bins as the salience reads them, not to the
// salience of low candidates: boosting candidates would also boost false
// subharmonics, whose salience comes from higher partials. The spectrum itself
// stays unmodified, because the slope of the gain would shift the peaks the
// Refiner measures.
#ifndef TB_CORE_BOOSTER_H
#define TB_CORE_BOOSTER_H

#include "arena.h"

namespace tb {

class Booster {
public:
    void init(float bin_hz, int bin_count, Arena &arena);

    // Gain of FFT bin k (1 above the boosted range).
    float gain(int k) const { return k < count_ ? gains_[k] : 1.0f; }

private:
    float *gains_ = nullptr;  // one per boosted bin
    int count_ = 0;           // bins with a gain noticeably above 1
};

}  // namespace tb

#endif
