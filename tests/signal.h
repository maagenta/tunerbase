// Synthetic test signals: plucked-string-like tones, noise and silence.
#ifndef TB_TESTS_SIGNAL_H
#define TB_TESTS_SIGNAL_H

#include <math.h>
#include <stdint.h>

#include <vector>

namespace sig {

constexpr double kPi = 3.14159265358979323846;

// Deterministic white noise in [-1, 1].
struct Noise {
    uint32_t state = 12345u;
    float next() {
        state = state * 1664525u + 1013904223u;
        return static_cast<float>(state >> 8) / 8388608.0f - 1.0f;
    }
};

struct Tone {
    double hz = 110.0;
    double amplitude = 0.3;
    int harmonics = 12;
    double rolloff = 1.0;            // amplitude of harmonic h = 1 / h^rolloff
    double fundamental_gain = 1.0;   // < 1 simulates a weak fundamental (small mics)
    double decay_seconds = 0.0;      // 0 = sustained; otherwise exponential decay time
    double inharmonicity = 0.0;      // string stiffness B: f_h = h f0 sqrt(1 + B h^2)
};

// Appends `seconds` of a tone (plus optional noise) to `out`.
inline void add_tone(std::vector<float> &out, double rate, double seconds, const Tone &t,
                     double noise_amplitude = 0.0, Noise *noise = nullptr) {
    const size_t n = static_cast<size_t>(seconds * rate);
    const size_t start = out.size();
    out.resize(start + n, 0.0f);
    for (int h = 1; h <= t.harmonics; ++h) {
        double fh = h * t.hz * sqrt(1.0 + t.inharmonicity * h * h);
        if (fh >= rate * 0.45) break;
        double a = t.amplitude / pow(h, t.rolloff);
        if (h == 1) a *= t.fundamental_gain;
        double phase = 0.37 * h;  // fixed, non-zero phases
        for (size_t i = 0; i < n; ++i) {
            double time = static_cast<double>(i) / rate;
            double env = t.decay_seconds > 0.0 ? exp(-time / t.decay_seconds) : 1.0;
            out[start + i] += static_cast<float>(a * env * sin(2.0 * kPi * fh * time + phase));
        }
    }
    if (noise_amplitude > 0.0 && noise) {
        for (size_t i = 0; i < n; ++i) out[start + i] += static_cast<float>(noise_amplitude) * noise->next();
    }
}

inline void add_noise(std::vector<float> &out, double rate, double seconds, double amplitude,
                      Noise &noise) {
    const size_t n = static_cast<size_t>(seconds * rate);
    for (size_t i = 0; i < n; ++i) out.push_back(static_cast<float>(amplitude) * noise.next());
}

inline void add_silence(std::vector<float> &out, double rate, double seconds) {
    out.resize(out.size() + static_cast<size_t>(seconds * rate), 0.0f);
}

inline double cents_to_ratio(double cents) { return pow(2.0, cents / 1200.0); }

}  // namespace sig

#endif
