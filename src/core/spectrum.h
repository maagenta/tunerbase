// Spectrum: windows a frame, transforms it and computes the magnitude spectrum.
#ifndef TB_CORE_SPECTRUM_H
#define TB_CORE_SPECTRUM_H

#include "arena.h"
#include "fft/fft.h"

namespace tb {

class Spectrum {
public:
    void init(int frame_size, int fft_size, float rate, Arena &arena);

    // Windows, zero-pads, transforms and stores the magnitudes.
    // Returns the RMS of the frame. A sine of amplitude A gives a peak
    // magnitude of about A.
    float compute(const float *frame);

    const float *magnitudes() const { return magnitudes_; }
    int bin_count() const { return fft_size_ / 2 + 1; }
    float bin_hz() const { return bin_hz_; }

private:
    Fft fft_;
    float *window_ = nullptr;
    float *buffer_ = nullptr;
    float *magnitudes_ = nullptr;
    int frame_size_ = 0;
    int fft_size_ = 0;
    float bin_hz_ = 0.0f;
    float scale_ = 1.0f;
};

}  // namespace tb

#endif
