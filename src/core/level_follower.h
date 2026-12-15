// LevelFollower: remembers how strong recent notes have been. Rises at once
// with a stronger peak and decays slowly otherwise.
#ifndef TB_CORE_LEVEL_FOLLOWER_H
#define TB_CORE_LEVEL_FOLLOWER_H

#include "mathx.h"

namespace tb {

class LevelFollower {
public:
    // Provisional: the follower halves every 1.5 s.
    static constexpr float kHalfLifeSeconds = 1.5f;

    void init(float frame_rate) {
        decay_ = 1.0f - ema_alpha(kHalfLifeSeconds, frame_rate);
        reset();
    }
    void reset() { value_ = 0.0f; }
    void update(float peak) { value_ = max_f(peak, value_ * decay_); }
    float value() const { return value_; }

private:
    float value_ = 0.0f;
    float decay_ = 1.0f;
};

}  // namespace tb

#endif
