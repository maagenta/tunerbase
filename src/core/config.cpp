#include "config.h"

#include "mathx.h"

namespace tb {

namespace {

// Defaults. Provisional values, to be confirmed by testing.
constexpr float kDefaultWindowSeconds = 0.09f;
constexpr float kDefaultHopSeconds = 0.045f;  // about 22 analyses per second
constexpr float kDefaultMinHz = 30.0f;
constexpr float kDefaultMaxHz = 1500.0f;
constexpr float kDefaultReferenceHz = 440.0f;
constexpr float kDefaultInTuneCents = 5.0f;
constexpr float kDefaultInTuneSeconds = 0.75f;
constexpr float kDefaultStableSeconds = 0.25f;
constexpr float kDefaultNoiseHalfLife = 5.0f;

constexpr int kMinFrameSize = 256;
constexpr int kMaxFrameSize = 16384;

float or_default(float v, float d) { return v == 0.0f ? d : v; }

bool in_range(float v, float lo, float hi) { return v >= lo && v <= hi; }

// Smallest power of two that is at least 80% of n, so the real window is
// never much shorter than requested (short windows hurt low notes most).
int frame_pow2(float n) {
    int p = 1;
    while (static_cast<float>(p) < 0.8f * n) p *= 2;
    return p;
}

}  // namespace

tb_config default_config(float input_rate) {
    tb_config c;
    c.input_rate = input_rate;
    c.analysis_rate = 0.0f;
    c.window_seconds = kDefaultWindowSeconds;
    c.hop_seconds = kDefaultHopSeconds;
    c.min_hz = kDefaultMinHz;
    c.max_hz = kDefaultMaxHz;
    c.reference_hz = kDefaultReferenceHz;
    c.in_tune_cents = kDefaultInTuneCents;
    c.in_tune_seconds = kDefaultInTuneSeconds;
    c.stable_seconds = kDefaultStableSeconds;
    c.noise_half_life_seconds = kDefaultNoiseHalfLife;
    return c;
}

tb_status resolve_config(const tb_config &in, Config *out) {
    tb_config c = in;

    if (!in_range(c.input_rate, 8000.0f, 192000.0f)) return TB_ERR_INVALID_CONFIG;

    c.analysis_rate = or_default(c.analysis_rate, c.input_rate);
    c.window_seconds = or_default(c.window_seconds, kDefaultWindowSeconds);
    c.min_hz = or_default(c.min_hz, kDefaultMinHz);
    c.max_hz = or_default(c.max_hz, kDefaultMaxHz);
    c.reference_hz = or_default(c.reference_hz, kDefaultReferenceHz);
    c.in_tune_cents = or_default(c.in_tune_cents, kDefaultInTuneCents);
    c.in_tune_seconds = or_default(c.in_tune_seconds, kDefaultInTuneSeconds);
    c.stable_seconds = or_default(c.stable_seconds, kDefaultStableSeconds);
    c.noise_half_life_seconds = or_default(c.noise_half_life_seconds, kDefaultNoiseHalfLife);

    // analysis_rate must be input_rate / k for an integer k in 1..6
    float ratio = c.input_rate / c.analysis_rate;
    int k = static_cast<int>(lroundf(ratio));
    if (k < 1 || k > 6 || fabsf(ratio - static_cast<float>(k)) > 1e-3f) return TB_ERR_INVALID_CONFIG;
    float rate = c.input_rate / static_cast<float>(k);

    if (!in_range(c.window_seconds, 0.03f, 0.5f)) return TB_ERR_INVALID_CONFIG;
    int frame = frame_pow2(c.window_seconds * rate);
    frame = clamp_i(frame, kMinFrameSize, kMaxFrameSize);
    float real_window = static_cast<float>(frame) / rate;

    c.hop_seconds = or_default(c.hop_seconds, min_f(kDefaultHopSeconds, real_window * 0.5f));
    if (c.hop_seconds < 0.005f || c.hop_seconds > real_window + 1e-6f) return TB_ERR_INVALID_CONFIG;
    int hop = clamp_i(static_cast<int>(lroundf(c.hop_seconds * rate)), 1, frame);

    if (!in_range(c.min_hz, 20.0f, 20000.0f)) return TB_ERR_INVALID_CONFIG;
    if (!(c.max_hz > c.min_hz)) return TB_ERR_INVALID_CONFIG;
    if (c.max_hz >= rate * 0.5f) return TB_ERR_INVALID_CONFIG;
    if (!in_range(c.reference_hz, 400.0f, 480.0f)) return TB_ERR_INVALID_CONFIG;
    if (!in_range(c.in_tune_cents, 0.5f, 50.0f)) return TB_ERR_INVALID_CONFIG;
    if (!in_range(c.in_tune_seconds, 0.0f, 5.0f)) return TB_ERR_INVALID_CONFIG;
    if (!in_range(c.stable_seconds, 0.0f, 2.0f)) return TB_ERR_INVALID_CONFIG;
    if (!in_range(c.noise_half_life_seconds, 0.5f, 60.0f)) return TB_ERR_INVALID_CONFIG;

    if (out) {
        out->user = c;
        out->decimation = k;
        out->rate = rate;
        out->frame_size = frame;
        out->fft_size = frame * 2;
        out->hop_size = hop;
        out->frame_rate = rate / static_cast<float>(hop);
    }
    return TB_OK;
}

}  // namespace tb
