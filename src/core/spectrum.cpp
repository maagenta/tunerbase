#include "spectrum.h"

#include <string.h>

#include "mathx.h"

namespace tb {

void Spectrum::init(int frame_size, int fft_size, float rate, Arena &arena) {
    frame_size_ = frame_size;
    fft_size_ = fft_size;
    bin_hz_ = rate / static_cast<float>(fft_size);
    fft_.init(fft_size, arena);
    window_ = arena.alloc<float>(static_cast<size_t>(frame_size));
    buffer_ = arena.alloc<float>(static_cast<size_t>(fft_size));
    magnitudes_ = arena.alloc<float>(static_cast<size_t>(fft_size / 2 + 1));
    if (!window_) return;  // counting mode

    // Hamming window.
    float sum = 0.0f;
    for (int i = 0; i < frame_size; ++i) {
        float w = 0.54f - 0.46f * cosf(kTwoPi * static_cast<float>(i) /
                                       static_cast<float>(frame_size - 1));
        window_[i] = w;
        sum += w;
    }
    scale_ = 2.0f / sum;
}

float Spectrum::compute(const float *frame) {
    float energy = 0.0f;
    for (int i = 0; i < frame_size_; ++i) {
        energy += frame[i] * frame[i];
        buffer_[i] = frame[i] * window_[i];
    }
    memset(buffer_ + frame_size_, 0,
           static_cast<size_t>(fft_size_ - frame_size_) * sizeof(float));

    fft_.forward_real(buffer_);

    const int half = fft_size_ / 2;
    magnitudes_[0] = fabsf(buffer_[0]) * scale_ * 0.5f;
    magnitudes_[half] = fabsf(buffer_[1]) * scale_ * 0.5f;
    for (int k = 1; k < half; ++k) {
        float re = buffer_[2 * k], im = buffer_[2 * k + 1];
        magnitudes_[k] = sqrtf(re * re + im * im) * scale_;
    }
    return sqrtf(energy / static_cast<float>(frame_size_));
}

}  // namespace tb
