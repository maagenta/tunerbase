// Decimator: low-pass filter and downsample by an integer factor (1..6).
#ifndef TB_CORE_DECIMATOR_H
#define TB_CORE_DECIMATOR_H

#include "arena.h"

namespace tb {

class Decimator {
public:
    void init(int factor, Arena &arena);
    void reset();

    // Filters `count` input samples and writes the decimated ones to `out`,
    // which must hold at least count / factor + 1 samples. Returns how many
    // were written. With factor 1 the input is copied unchanged.
    int process(const float *in, int count, float *out);

    int factor() const { return factor_; }

private:
    int factor_ = 1;
    int taps_count_ = 0;
    float *taps_ = nullptr;     // symmetric FIR low-pass
    float *history_ = nullptr;  // 2 * taps_count_: each sample is stored twice
    int pos_ = 0;               // write position in history_
    int phase_ = 0;             // input samples since the last output
};

}  // namespace tb

#endif
