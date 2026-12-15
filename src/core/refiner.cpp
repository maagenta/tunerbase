#include "refiner.h"

#include "mathx.h"

namespace tb {

void Refiner::init(float bin_hz, int bin_count) {
    bin_hz_ = bin_hz;
    bin_count_ = bin_count;
}

float Refiner::refine(float estimate_hz, const float *mag) const {
    struct Est {
        float hz;
        float weight;
    };
    Est est[kHarmonics];
    int n = 0;
    float strongest = 0.0f;

    const float inv_bin = 1.0f / bin_hz_;
    const float span = exp2f(kSearchCents / 1200.0f) - 1.0f;  // relative search range
    for (int h = 1; h <= kHarmonics; ++h) {
        const float expected = estimate_hz * static_cast<float>(h) * inv_bin;  // in bins
        // Search range: kSearchCents, at least 1 bin, never reaching a neighbouring harmonic.
        float half = max_f(1.0f, expected * span);
        half = min_f(half, 0.4f * estimate_hz * inv_bin);
        int lo = max_i(1, static_cast<int>(floorf(expected - half)));
        int hi = min_i(bin_count_ - 2, static_cast<int>(ceilf(expected + half)));
        if (lo > hi) break;

        int k = lo;
        for (int i = lo + 1; i <= hi; ++i) {
            if (mag[i] > mag[k]) k = i;
        }
        // Must be a true local maximum, not the edge of the search range.
        if (!(mag[k] > mag[k - 1] && mag[k] >= mag[k + 1])) continue;

        // Parabolic interpolation on log magnitudes (close to exact for a
        // Hamming main lobe).
        float a = logf(max_f(mag[k - 1], kTiny));
        float b = logf(mag[k]);
        float c = logf(max_f(mag[k + 1], kTiny));
        float d = a - 2.0f * b + c;
        float delta = d < 0.0f ? clamp_f(0.5f * (a - c) / d, -0.5f, 0.5f) : 0.0f;

        est[n].hz = (static_cast<float>(k) + delta) * bin_hz_ / static_cast<float>(h);
        est[n].weight = mag[k];
        strongest = max_f(strongest, mag[k]);
        ++n;
    }

    float sum = 0.0f, wsum = 0.0f;
    for (int i = 0; i < n; ++i) {
        if (est[i].weight < kMinRelative * strongest) continue;
        sum += est[i].hz * est[i].weight;
        wsum += est[i].weight;
    }
    return wsum > 0.0f ? sum / wsum : estimate_hz;
}

}  // namespace tb
