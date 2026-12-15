#include "decimator.h"

#include "mathx.h"

namespace tb {

namespace {
constexpr int kTapsPerFactor = 24;     // filter length = 24 * factor + 1
constexpr float kCutoffFraction = 0.8f;  // cut-off as a fraction of the new Nyquist
}  // namespace

void Decimator::init(int factor, Arena &arena) {
    factor_ = factor;
    if (factor_ <= 1) {
        taps_count_ = 0;
        return;
    }
    taps_count_ = kTapsPerFactor * factor_ + 1;
    taps_ = arena.alloc<float>(static_cast<size_t>(taps_count_));
    history_ = arena.alloc<float>(static_cast<size_t>(2 * taps_count_));
    if (!taps_) return;  // counting mode

    // Windowed-sinc low-pass with a Blackman window.
    // Cut-off in cycles per input sample.
    const float fc = kCutoffFraction * 0.5f / static_cast<float>(factor_);
    const int mid = taps_count_ / 2;
    float sum = 0.0f;
    for (int i = 0; i < taps_count_; ++i) {
        float x = static_cast<float>(i - mid);
        float sinc = (i == mid) ? 2.0f * fc : sinf(kTwoPi * fc * x) / (kPi * x);
        float w = static_cast<float>(i) / static_cast<float>(taps_count_ - 1);
        float blackman = 0.42f - 0.5f * cosf(kTwoPi * w) + 0.08f * cosf(2.0f * kTwoPi * w);
        taps_[i] = sinc * blackman;
        sum += taps_[i];
    }
    for (int i = 0; i < taps_count_; ++i) taps_[i] /= sum;  // unity gain at DC
    reset();
}

void Decimator::reset() {
    pos_ = 0;
    phase_ = 0;
    if (history_) {
        for (int i = 0; i < 2 * taps_count_; ++i) history_[i] = 0.0f;
    }
}

int Decimator::process(const float *in, int count, float *out) {
    if (factor_ <= 1) {
        for (int i = 0; i < count; ++i) out[i] = in[i];
        return count;
    }
    int written = 0;
    for (int i = 0; i < count; ++i) {
        // Store twice so that the last taps_count_ samples are always contiguous.
        history_[pos_] = in[i];
        history_[pos_ + taps_count_] = in[i];
        pos_ = (pos_ + 1 == taps_count_) ? 0 : pos_ + 1;
        if (++phase_ < factor_) continue;
        phase_ = 0;
        const float *h = history_ + pos_;  // oldest .. newest
        float acc = 0.0f;
        for (int j = 0; j < taps_count_; ++j) acc += taps_[j] * h[j];
        out[written++] = acc;
    }
    return written;
}

}  // namespace tb
