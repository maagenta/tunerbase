// Accuracy: synthetic tones at many pitches, detunings and sample rates.
// Reports the worst error per configuration and fails above the tolerance.
#include <math.h>
#include <stdio.h>

#include <vector>

#include "check.h"
#include "run.h"
#include "signal.h"
#include "tunerbase.h"

namespace {

constexpr double kToleranceCents = 1.0;
// With the default 0.09 s window, notes below 60 Hz fit only a few periods in
// a frame; they get a looser limit. A bass configuration (longer window) is
// tested separately with the normal limit.
constexpr double kLowNoteHz = 60.0;
constexpr double kLowNoteToleranceCents = 2.0;

double tolerance_for(double hz) { return hz < kLowNoteHz ? kLowNoteToleranceCents : kToleranceCents; }

struct Rates {
    float input;
    float analysis;  // 0 = same
    const char *name;
    float window = 0.0f;  // 0 = default
    float min_hz = 0.0f;
    float max_hz = 0.0f;
};

int midi_of(double hz) { return static_cast<int>(lround(69.0 + 12.0 * log2(hz / 440.0))); }

// Plays a tone and returns the error in cents of the mean reading over the
// second half of the note. Sets *ok to false on a wrong note or no note.
double measure(const Rates &rates, double hz, double fundamental_gain, double inharmonicity,
               bool *ok, int *got_midi) {
    tb_config c = tb_default_config(rates.input);
    c.analysis_rate = rates.analysis;
    c.window_seconds = rates.window;
    c.min_hz = rates.min_hz;
    c.max_hz = rates.max_hz;
    tb_t *t = tb_create(&c, nullptr, 0, nullptr);

    std::vector<float> audio;
    sig::Noise noise;
    sig::add_noise(audio, rates.input, 0.5, 0.002, noise);  // room noise first
    sig::Tone tone;
    tone.hz = hz;
    tone.fundamental_gain = fundamental_gain;
    tone.inharmonicity = inharmonicity;
    sig::add_tone(audio, rates.input, 1.5, tone, 0.002, &noise);

    auto frames = run(t, audio, rates.input);
    tb_destroy(t);

    double sum = 0.0;
    int n = 0;
    *ok = true;
    *got_midi = -1;
    for (const Frame &f : frames) {
        if (f.time < 1.25) continue;  // second half of the note
        if (!f.r.note_on) {
            *ok = false;
            continue;
        }
        *got_midi = f.r.midi_note;
        if (f.r.midi_note != midi_of(hz)) *ok = false;
        sum += 1200.0 * log2(static_cast<double>(f.r.hz) / hz);
        ++n;
    }
    if (n == 0) *ok = false;
    return n ? sum / n : 0.0;
}

}  // namespace

int main() {
    const Rates configs[] = {
        {48000.0f, 0.0f, "48 kHz"},
        {44100.0f, 0.0f, "44.1 kHz"},
        {22050.0f, 0.0f, "22.05 kHz"},
        {16000.0f, 0.0f, "16 kHz"},
        {48000.0f, 16000.0f, "48 -> 16 kHz"},
        {44100.0f, 22050.0f, "44.1 -> 22.05 kHz"},
    };
    // Bass and guitar open strings plus some high notes.
    const double notes[] = {41.20, 55.00, 82.41, 110.00, 146.83, 196.00,
                            246.94, 329.63, 440.00, 659.26, 1046.50, 1318.51};
    const double detune[] = {-40.0, -12.0, 0.0, 7.0, 30.0};

    for (const Rates &rates : configs) {
        double worst = 0.0;
        int wrong = 0;
        for (double base : notes) {
            for (double d : detune) {
                double hz = base * sig::cents_to_ratio(d);
                bool ok;
                int got;
                double err = measure(rates, hz, 1.0, 0.0, &ok, &got);
                if (!ok) {
                    ++wrong;
                    printf("  %s: %.2f Hz -> wrong or missing note (midi %d, expected %d)\n",
                           rates.name, hz, got, midi_of(hz));
                }
                worst = fmax(worst, fabs(err));
                CHECK(ok && fabs(err) < tolerance_for(hz), "%s %.2f Hz: error %.2f cents", rates.name, hz, err);
            }
        }
        printf("  %-18s worst error %.3f cents, wrong notes %d\n", rates.name, worst, wrong);
    }

    // Bass configuration: longer window, bass range. Normal tolerance.
    {
        for (float rate : {48000.0f, 22050.0f, 16000.0f}) {
            Rates r = {rate, 0.0f, "bass", 0.15f, 28.0f, 400.0f};
            double worst = 0.0;
            for (double base : {30.87, 41.20, 55.0, 73.42, 98.0}) {
                for (double d : {-40.0, -12.0, 0.0, 7.0, 30.0}) {
                    double hz = base * sig::cents_to_ratio(d);
                    bool ok;
                    int got;
                    double err = measure(r, hz, 1.0, 0.0, &ok, &got);
                    worst = fmax(worst, fabs(err));
                    CHECK(ok && fabs(err) < kToleranceCents, "bass %.0f Hz, %.2f Hz: error %.2f cents",
                          rate, hz, err);
                }
            }
            printf("  bass config at %.0f Hz (window 0.15 s): worst error %.3f cents\n", rate, worst);
        }
    }

    // Weak fundamental (small microphones): the note must not jump an octave.
    {
        const Rates r = {48000.0f, 0.0f, "48 kHz"};
        for (double hz : {41.20, 55.0, 82.41, 110.0}) {
            for (double g : {0.3, 0.1}) {
                bool ok;
                int got;
                double err = measure(r, hz, g, 0.0, &ok, &got);
                printf("  weak fundamental %.2f Hz x%.1f: midi %d (expected %d), error %.2f cents\n",
                       hz, g, got, midi_of(hz), err);
                CHECK(ok && fabs(err) < kToleranceCents, "weak fundamental %.2f Hz x%.1f", hz, g);
            }
        }
    }

    // Stiff strings: partials slightly sharp. Reported, with a looser limit.
    {
        const Rates r = {48000.0f, 0.0f, "48 kHz"};
        for (double hz : {41.20, 82.41, 110.0, 329.63}) {
            bool ok;
            int got;
            double err = measure(r, hz, 1.0, 1e-4, &ok, &got);
            printf("  inharmonic B=1e-4 %.2f Hz: error %.2f cents\n", hz, err);
            CHECK(ok && fabs(err) < 3.0, "inharmonic %.2f Hz: %.2f cents", hz, err);
        }
    }

    return CHECK_SUMMARY("test_detection");
}
