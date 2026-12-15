// Policy: turns a stable pitch into the values the user sees.
#ifndef TB_CORE_POLICY_H
#define TB_CORE_POLICY_H

#include "../tunerbase.h"
#include "config.h"
#include "note_state.h"
#include "tuning.h"

namespace tb {

class Policy {
public:
    // Provisional values, to be tuned with testing.
    static constexpr float kSmoothing = 0.75f;       // weight of the previous value
    static constexpr float kResetCents = 70.0f;      // jump that restarts smoothing
    static constexpr int kHistorySize = 7;           // pitches in the weighted median
    static constexpr float kConfidenceSeconds = 0.5f;  // time to reach full confidence
    static constexpr float kAttackRatio = 2.0f;      // level rise (over 2 analyses) that marks a re-pluck

    void init(const Config &cfg);
    void reset();
    void reset_string();  // after a tuning change

    // Updates smoothing, history, string confidence and in-tune progress and
    // writes the user-facing fields of `out`.
    void update(const Peak &peak, const NoteState &note, const Tuning &tuning, tb_result *out);

private:
    struct PitchSample {
        float hz;
        float weight;
    };

    float median() const;
    void push(float hz, float weight);
    void update_confidence(int string, bool note_on, float level);

    float smoothed_hz_ = 0.0f;
    PitchSample history_[kHistorySize] = {};
    int history_len_ = 0;
    int history_pos_ = 0;
    int confidence_ = 0;
    int max_confidence_ = 1;
    int detected_string_ = -1;
    int in_tune_frames_ = 0;
    int required_in_tune_frames_ = 1;
    float in_tune_cents_ = 5.0f;
    bool was_on_ = false;  // note was on in the previous analysis
    float previous_levels_[2] = {};  // levels of the last two analyses
};

}  // namespace tb

#endif
