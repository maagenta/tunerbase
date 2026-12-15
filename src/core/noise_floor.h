// NoiseFloor: estimates the background noise of each candidate.
#ifndef TB_CORE_NOISE_FLOOR_H
#define TB_CORE_NOISE_FLOOR_H

#include "arena.h"
#include "salience_grid.h"

namespace tb {

class NoiseFloor {
public:
    void init(const SalienceGrid &grid, float frame_rate, float half_life_seconds, Arena &arena);
    void reset();

    // Moves each estimate towards the current salience with an exponential
    // average. When note_index >= 0, candidates around the harmonics (and
    // main subharmonics) of that grid position are frozen, so a sustained
    // note is not learned as noise.
    void update(const float *values, float note_index);

    float level(int i) const { return floor_[i]; }

private:
    bool frozen(int i, float note_index) const;

    const SalienceGrid *grid_ = nullptr;
    float *floor_ = nullptr;
    float alpha_ = 0.0f;
    int count_ = 0;
    int frames_ = 0;         // updates since init/reset, for the warm-up
    int warmup_frames_ = 0;  // running mean before switching to the slow average
    static constexpr int kFreezeCount = 10;
    float freeze_offsets_[kFreezeCount] = {};  // grid steps from the note to each frozen ratio
};

}  // namespace tb

#endif
