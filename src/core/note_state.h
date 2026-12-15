// NoteState: decides whether a note is sounding, at which pitch, and whether
// that pitch is locked.
#ifndef TB_CORE_NOTE_STATE_H
#define TB_CORE_NOTE_STATE_H

#include "noise_floor.h"
#include "salience_grid.h"

namespace tb {

struct Peak {
    bool valid = false;  // there is any salience at all
    float index = -1.0f; // fractional grid position
    float hz = 0.0f;
    float value = 0.0f;  // salience at the peak
    float level = 0.0f;  // value / noise floor
    bool jump = false;   // pitch jumped versus the previous analysis
    bool transient = false;  // a one-analysis glitch while a note is held: ignore it
};

class NoteState {
public:
    // Thresholds. Provisional values, to be tuned with testing.
    static constexpr float kOnThreshold = 2.0f;        // x noise floor to start a note
    static constexpr float kOffThreshold = 1.3f;       // x noise floor to keep it
    static constexpr float kRelativeThreshold = 0.4f;  // x level follower to start a note
    static constexpr float kLockRangeOctaves = 1.0f / 3.0f;  // search range while locked
    static constexpr float kLockHold = 0.8f;           // locked peak vs global peak
    static constexpr float kBreakRatio = 0.04f;        // relative pitch jump that breaks a note

    void init(float frame_rate, float stable_seconds);
    void reset();

    // Picks the peak to follow (restricted around the locked pitch while
    // locked), refines it and updates the note state.
    //
    // A jump while a note is on is first treated as a transient (the attack
    // of a re-plucked string is broadband for one analysis): the note is held
    // and the peak is marked `transient`. Only if the next analysis does not
    // return to the held pitch is the note released.
    Peak update(const float *values, const SalienceGrid &grid, const NoiseFloor &noise,
                float follower);

    bool is_on() const { return on_; }
    bool is_locked() const { return locked_; }
    int stable_frames() const { return stable_frames_; }
    float locked_index() const { return locked_index_; }

private:
    bool on_ = false;
    bool locked_ = false;
    float locked_index_ = -1.0f;
    int stable_frames_ = 0;
    int min_stable_frames_ = 1;
    float previous_hz_ = 0.0f;  // 0 when there was no usable peak
    int lock_range_steps_ = 0;
    bool holding_ = false;      // the previous analysis was treated as a transient
};

}  // namespace tb

#endif
