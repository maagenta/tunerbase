// Portable FFT backend (TB_FFT=portable): iterative radix-2 complex FFT of
// size/2 points, followed by the standard split that turns it into a real FFT
// of `size` points.
#include "fft.h"

// Arduino compiles every file under src/, so each backend guards itself.
// The portable backend is used unless another one is selected.
#if !defined(TB_FFT_ESPDSP) && !defined(TB_FFT_CMSIS)

#include "../mathx.h"

namespace tb {

void Fft::init(int size, Arena &arena) {
    size_ = size;
    const int half = size / 2;
    cos_ = arena.alloc<float>(static_cast<size_t>(half));
    sin_ = arena.alloc<float>(static_cast<size_t>(half));
    bitrev_ = arena.alloc<uint16_t>(static_cast<size_t>(half));
    if (!cos_) return;  // counting mode

    for (int k = 0; k < half; ++k) {
        float a = kTwoPi * static_cast<float>(k) / static_cast<float>(size);
        cos_[k] = cosf(a);
        sin_[k] = sinf(a);
    }
    int bits = 0;
    while ((1 << bits) < half) ++bits;
    for (int i = 0; i < half; ++i) {
        int r = 0;
        for (int b = 0; b < bits; ++b) r |= ((i >> b) & 1) << (bits - 1 - b);
        bitrev_[i] = static_cast<uint16_t>(r);
    }
}

void Fft::complex_fft(float *x) const {
    const int m = size_ / 2;  // complex points

    for (int i = 0; i < m; ++i) {
        int j = bitrev_[i];
        if (j > i) {
            float tr = x[2 * i], ti = x[2 * i + 1];
            x[2 * i] = x[2 * j];
            x[2 * i + 1] = x[2 * j + 1];
            x[2 * j] = tr;
            x[2 * j + 1] = ti;
        }
    }

    for (int len = 2; len <= m; len *= 2) {
        const int half = len / 2;
        const int stride = size_ / len;  // twiddle step in the size_-point table
        for (int i = 0; i < m; i += len) {
            for (int j = 0; j < half; ++j) {
                // w = exp(-2*pi*i*j/len)
                float wr = cos_[j * stride];
                float wi = -sin_[j * stride];
                float *u = x + 2 * (i + j);
                float *v = x + 2 * (i + j + half);
                float vr = v[0] * wr - v[1] * wi;
                float vi = v[0] * wi + v[1] * wr;
                v[0] = u[0] - vr;
                v[1] = u[1] - vi;
                u[0] += vr;
                u[1] += vi;
            }
        }
    }
}

void Fft::forward_real(float *x) const {
    const int m = size_ / 2;

    // Treat the real input as m complex points z[n] = x[2n] + i*x[2n+1].
    complex_fft(x);

    // Split: X[k] = E[k] + W^k O[k], X[m-k] = conj(E[k] - W^k O[k]),
    // with E = (Z[k] + conj(Z[m-k])) / 2, O = (Z[k] - conj(Z[m-k])) / 2i,
    // W = exp(-2*pi*i/size).
    float z0r = x[0], z0i = x[1];
    x[0] = z0r + z0i;  // DC
    x[1] = z0r - z0i;  // Nyquist

    for (int k = 1; k <= m / 2; ++k) {
        float *a = x + 2 * k;
        float *b = x + 2 * (m - k);
        float ar = a[0], ai = a[1];
        float br = b[0], bi = -b[1];  // conj(Z[m-k])

        float er = 0.5f * (ar + br);
        float ei = 0.5f * (ai + bi);
        float or_ = 0.5f * (ai - bi);
        float oi = -0.5f * (ar - br);

        float wr = cos_[k];
        float wi = -sin_[k];
        float tr = wr * or_ - wi * oi;
        float ti = wr * oi + wi * or_;

        a[0] = er + tr;
        a[1] = ei + ti;
        if (k != m - k) {
            b[0] = er - tr;
            b[1] = -(ei - ti);
        }
    }
}

}  // namespace tb

#endif  // portable backend
