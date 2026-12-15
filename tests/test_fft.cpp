// Checks the portable FFT against a direct DFT computed in double precision.
#include <math.h>
#include <stdio.h>

#include <vector>

#include "check.h"
#include "core/arena.h"
#include "core/fft/fft.h"
#include "signal.h"

static void check_size(int n) {
    std::vector<unsigned char> mem(1 << 20);
    tb::Arena arena;
    arena.init(mem.data(), mem.size());
    tb::Fft fft;
    fft.init(n, arena);

    sig::Noise noise;
    std::vector<float> x(static_cast<size_t>(n));
    for (auto &v : x) v = noise.next();
    std::vector<float> data = x;
    fft.forward_real(data.data());

    double max_err = 0.0, max_mag = 0.0;
    for (int k = 0; k <= n / 2; ++k) {
        double re = 0.0, im = 0.0;
        for (int i = 0; i < n; ++i) {
            double a = -2.0 * sig::kPi * static_cast<double>(k) * i / n;
            re += x[static_cast<size_t>(i)] * cos(a);
            im += x[static_cast<size_t>(i)] * sin(a);
        }
        double gr, gi;
        if (k == 0) { gr = data[0]; gi = 0.0; }
        else if (k == n / 2) { gr = data[1]; gi = 0.0; }
        else { gr = data[static_cast<size_t>(2 * k)]; gi = data[static_cast<size_t>(2 * k + 1)]; }
        max_err = fmax(max_err, hypot(gr - re, gi - im));
        max_mag = fmax(max_mag, hypot(re, im));
    }
    double rel = max_err / max_mag;
    printf("  size %5d: max error %.2e relative to the largest bin\n", n, rel);
    CHECK(rel < 1e-5, "FFT %d matches the DFT (relative error %.2e)", n, rel);
}

int main() {
    for (int n : {16, 64, 512, 2048, 8192}) check_size(n);
    return CHECK_SUMMARY("test_fft");
}
