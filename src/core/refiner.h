// Refiner: measures the exact fundamental frequency from the spectrum.
//
// The salience grid chooses the note; its resolution (1/15 semitone) is too
// coarse for tuning. The refiner finds the spectral peak of each of the first
// harmonics near their expected positions, interpolates it, and combines the
// per-harmonic estimates of the fundamental, weighted by their magnitude.
#ifndef TB_CORE_REFINER_H
#define TB_CORE_REFINER_H

namespace tb {

class Refiner {
public:
    // Provisional values, to be tuned with testing.
    static constexpr int kHarmonics = 6;           // harmonics used
    static constexpr float kSearchCents = 60.0f;   // search range around each expected harmonic
    static constexpr float kMinRelative = 0.05f;   // ignore harmonics weaker than this x the strongest

    void init(float bin_hz, int bin_count);

    // Returns the refined fundamental, or `estimate_hz` when no harmonic peak is found.
    float refine(float estimate_hz, const float *magnitudes) const;

private:
    float bin_hz_ = 0.0f;
    int bin_count_ = 0;
};

}  // namespace tb

#endif
