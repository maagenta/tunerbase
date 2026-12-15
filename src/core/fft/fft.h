// Fft: forward real FFT of a fixed power-of-two size.
//
// One implementation file per backend (fft_portable.cpp, ...). The build
// compiles exactly one of them, selected with TB_FFT, so there is no
// virtual dispatch.
//
// Output layout of forward_real(), in place over `size` floats:
//   data[0]          real part of bin 0 (DC)
//   data[1]          real part of bin size/2 (Nyquist)
//   data[2k], [2k+1] real and imaginary parts of bin k, for 1 <= k < size/2
#ifndef TB_CORE_FFT_H
#define TB_CORE_FFT_H

#include <stdint.h>

#include "../arena.h"

namespace tb {

class Fft {
public:
    void init(int size, Arena &arena);
    void forward_real(float *data) const;
    int size() const { return size_; }

private:
    void complex_fft(float *data) const;  // in place, size_/2 complex points

    int size_ = 0;
    float *cos_ = nullptr;       // cos(2*pi*k/size), k < size/2
    float *sin_ = nullptr;       // sin(2*pi*k/size), k < size/2
    uint16_t *bitrev_ = nullptr;  // bit-reversal permutation of size/2 points
};

}  // namespace tb

#endif
