#include "note_state.h"

#include "mathx.h"

namespace tb {

namespace {

int argmax(const float *v, int lo, int hi) {  // inclusive range
    int best = lo;
    for (int i = lo + 1; i <= hi; ++i) {
        if (v[i] > v[best]) best = i;
    }
    return best;
}

// Offset in [-0.5, 0.5] of the vertex of the parabola through three points.
float parabolic_offset(float a, float b, float c) {
    float d = a - 2.0f * b + c;
    if (d >= 0.0f) return 0.0f;  // not a maximum
    return clamp_f(0.5f * (a - c) / d, -0.5f, 0.5f);
}

}  // namespace

void NoteState::init(float frame_rate, float stable_seconds) {
    min_stable_frames_ = seconds_to_frames(stable_seconds, frame_rate, 1);
    lock_range_steps_ = static_cast<int>(
        lroundf(kLockRangeOctaves * static_cast<float>(SalienceGrid::kStepsPerOctave)));
    reset();
}

void NoteState::reset() {
    holding_ = false;
    on_ = false;
    locked_ = false;
    locked_index_ = -1.0f;
    stable_frames_ = 0;
    previous_hz_ = 0.0f;
}

Peak NoteState::update(const float *values, const SalienceGrid &grid, const NoiseFloor &noise,
                       float follower) {
    const int n = grid.count();
    Peak p;

    int global = argmax(values, 0, n - 1);
    int idx = global;
    if (locked_) {
        int center = static_cast<int>(lroundf(locked_index_));
        int lo = max_i(0, center - lock_range_steps_);
        int hi = min_i(n - 1, center + lock_range_steps_);
        int local = argmax(values, lo, hi);
        // Keep following the locked region unless something much stronger
        // appeared elsewhere.
        if (values[local] >= kLockHold * values[global]) idx = local;
    }

    if (values[idx] <= 0.0f) {
        reset();
        return p;  // silence: invalid peak
    }

    float offset = 0.0f;
    if (idx > 0 && idx < n - 1) offset = parabolic_offset(values[idx - 1], values[idx], values[idx + 1]);

    p.valid = true;
    p.index = static_cast<float>(idx) + offset;
    p.hz = grid.hz_at(p.index);
    p.value = values[idx];
    p.level = p.value / max_f(noise.level(idx), kTiny);
    p.jump = previous_hz_ > 0.0f && fabsf(p.hz / previous_hz_ - 1.0f) > kBreakRatio;

    const bool strong = p.level >= kOnThreshold && p.value >= kRelativeThreshold * follower;
    const bool sustained = p.level >= kOffThreshold;

    // First jump while a note is on: hold the note for one analysis.
    if (on_ && p.jump && !holding_) {
        holding_ = true;
        p.transient = true;
        return p;  // state, lock and previous pitch unchanged
    }
    holding_ = false;

    if (on_) {
        if (!sustained) {
            on_ = false;
            stable_frames_ = 0;
        } else if (p.jump) {
            // Still away from the held pitch: another note. Release it and
            // count this analysis towards the new one.
            on_ = false;
            stable_frames_ = strong ? 1 : 0;
        } else {
            ++stable_frames_;
        }
    } else {
        if (strong) {
            stable_frames_ = (p.jump || stable_frames_ == 0) ? 1 : stable_frames_ + 1;
        } else {
            stable_frames_ = 0;
        }
        if (stable_frames_ >= min_stable_frames_) on_ = true;
    }

    locked_ = on_;
    locked_index_ = on_ ? p.index : -1.0f;
    previous_hz_ = sustained ? p.hz : 0.0f;
    return p;
}

}  // namespace tb
