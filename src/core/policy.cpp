#include "policy.h"

#include "mathx.h"

namespace tb {

namespace {
const char *const kNoteNames[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
}  // namespace

void Policy::init(const Config &cfg) {
    max_confidence_ = seconds_to_frames(kConfidenceSeconds, cfg.frame_rate, 1);
    // in_tune_seconds = 0 means "at once": one analysis within the threshold.
    required_in_tune_frames_ = seconds_to_frames(cfg.user.in_tune_seconds, cfg.frame_rate, 1);
    in_tune_cents_ = cfg.user.in_tune_cents;
    reset();
}

void Policy::reset() {
    smoothed_hz_ = 0.0f;
    was_on_ = false;
    previous_levels_[0] = previous_levels_[1] = 0.0f;
    history_len_ = 0;
    history_pos_ = 0;
    reset_string();
}

void Policy::reset_string() {
    confidence_ = 0;
    detected_string_ = -1;
    in_tune_frames_ = 0;
}

void Policy::push(float hz, float weight) {
    history_[history_pos_] = {hz, weight};
    history_pos_ = (history_pos_ + 1) % kHistorySize;
    if (history_len_ < kHistorySize) ++history_len_;
}

float Policy::median() const {
    // Sort a copy by pitch (insertion sort; at most 7 items).
    PitchSample s[kHistorySize];
    float total = 0.0f;
    for (int i = 0; i < history_len_; ++i) {
        PitchSample x = history_[i];
        total += x.weight;
        int j = i;
        while (j > 0 && s[j - 1].hz > x.hz) {
            s[j] = s[j - 1];
            --j;
        }
        s[j] = x;
    }
    float acc = 0.0f;
    for (int i = 0; i < history_len_; ++i) {
        acc += s[i].weight;
        if (acc >= 0.5f * total) return s[i].hz;
    }
    return s[history_len_ - 1].hz;
}

void Policy::update_confidence(int string, bool note_on, float level) {
    if (!note_on) {
        if (confidence_ > 0 && --confidence_ == 0) detected_string_ = -1;
        return;
    }
    if (detected_string_ < 0) {
        detected_string_ = string;
        confidence_ = 1;
    } else if (string == detected_string_) {
        confidence_ = min_i(confidence_ + 1, max_confidence_);
    } else {
        // Another string: lose confidence, faster when the new note is clear.
        confidence_ -= (level >= 2.0f * NoteState::kOnThreshold) ? 2 : 1;
        if (confidence_ <= 0) {
            detected_string_ = string;
            confidence_ = 1;
        }
    }
}

void Policy::update(const Peak &peak, const NoteState &note, const Tuning &tuning,
                    tb_result *out) {
    const bool on = note.is_on() && peak.valid;

    out->note_on = on ? 1 : 0;
    out->pitch_locked = note.is_locked() ? 1 : 0;
    out->raw_hz = peak.valid ? peak.hz : 0.0f;
    out->level = peak.valid ? peak.level : 0.0f;

    // A new attack (note off -> on) starts fresh: the previous note's pitch
    // and string must not leak into the new one.
    const bool onset = on && !was_on_;
    // A re-pluck of the sounding string: the level jumps up while the note
    // stays on. Compared with the lower of the last two levels, because the
    // window overlaps the old note for an analysis or two.
    const float before = min_f(previous_levels_[0], previous_levels_[1]);
    const bool attack = on && was_on_ && peak.level > kAttackRatio * before;
    was_on_ = on;
    previous_levels_[1] = previous_levels_[0];
    previous_levels_[0] = peak.valid ? peak.level : 0.0f;

    if (!on) {
        history_len_ = 0;
        history_pos_ = 0;
        in_tune_frames_ = 0;
        if (!tuning.is_chromatic()) update_confidence(-1, false, 0.0f);
        out->in_tune = 0;
        out->in_tune_progress = 0.0f;
        out->string_index = detected_string_;
        out->confidence = static_cast<float>(confidence_) / static_cast<float>(max_confidence_);
        return;  // keep the last pitch fields
    }

    // Smoothing with a jump reset, over a weighted median of recent pitches.
    const bool restart = onset || attack || smoothed_hz_ <= 0.0f ||
                         fabsf(cents_between(peak.hz, smoothed_hz_)) > kResetCents;
    if (restart) {
        history_len_ = 0;
        history_pos_ = 0;
    }
    push(peak.hz, max_f(peak.level, kTiny));
    const float m = median();
    smoothed_hz_ = restart ? m : kSmoothing * smoothed_hz_ + (1.0f - kSmoothing) * m;

    Target target;
    if (tuning.is_chromatic()) {
        target = tuning.nearest_note(smoothed_hz_);
        confidence_ = max_confidence_;
        detected_string_ = -1;
    } else {
        if (onset) reset_string();
        update_confidence(tuning.nearest_string(smoothed_hz_), true, peak.level);
        target = tuning.string_target(detected_string_);
    }

    const float cents = cents_between(smoothed_hz_, target.hz);
    if (fabsf(cents) <= in_tune_cents_) {
        in_tune_frames_ = min_i(in_tune_frames_ + 1, required_in_tune_frames_);
    } else {
        in_tune_frames_ = 0;
    }

    out->hz = smoothed_hz_;
    out->midi_note = target.midi;
    out->note_name = target.midi >= 0 ? kNoteNames[target.midi % 12] : "-";
    out->octave = target.midi >= 0 ? target.midi / 12 - 1 : 0;
    out->cents = cents;
    out->target_hz = target.hz;
    out->string_index = target.string_index;
    out->confidence = static_cast<float>(confidence_) / static_cast<float>(max_confidence_);
    out->in_tune = in_tune_frames_ >= required_in_tune_frames_ ? 1 : 0;
    out->in_tune_progress =
        static_cast<float>(in_tune_frames_) / static_cast<float>(required_in_tune_frames_);
}

}  // namespace tb
