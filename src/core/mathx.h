// Small float-only math helpers shared by the core.
#ifndef TB_CORE_MATHX_H
#define TB_CORE_MATHX_H

#include <math.h>

namespace tb {

constexpr float kPi = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;
constexpr float kTiny = 1e-20f;  // divisor guard

inline float min_f(float a, float b) { return a < b ? a : b; }
inline float max_f(float a, float b) { return a > b ? a : b; }
inline int min_i(int a, int b) { return a < b ? a : b; }
inline int max_i(int a, int b) { return a > b ? a : b; }
inline float clamp_f(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline int clamp_i(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Rounds a non-negative value to the nearest integer. Much cheaper than
// lroundf on small targets, which is a library call.
inline int round_pos(float x) { return static_cast<int>(x + 0.5f); }

// Distance from a to b in cents (positive when a is above b).
inline float cents_between(float a, float b) {
    return 1200.0f * log2f(max_f(a, kTiny) / max_f(b, kTiny));
}

// Per-step smoothing factor for an exponential average with the given
// half-life, when it is updated `rate` times per second.
inline float ema_alpha(float half_life_seconds, float rate) {
    float steps = half_life_seconds * rate;
    if (steps <= 0.0f) return 1.0f;
    return 1.0f - exp2f(-1.0f / steps);
}

// Seconds to a number of analyses, at least `minimum`.
inline int seconds_to_frames(float seconds, float frame_rate, int minimum) {
    return max_i(minimum, static_cast<int>(lroundf(seconds * frame_rate)));
}

}  // namespace tb

#endif
