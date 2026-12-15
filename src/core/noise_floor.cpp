#include "noise_floor.h"

#include "mathx.h"

namespace tb {

namespace {
// Lowest possible floor, so digital silence does not make any sound "loud".
constexpr float kMinFloor = 1e-5f;
// Warm-up: a plain running mean over the first half second.
constexpr float kWarmupSeconds = 0.5f;
// Half-width of the frozen region around each harmonic, in grid steps (1 semitone).
constexpr float kFreezeHalfWidth = static_cast<float>(SalienceGrid::kStepsPerSemitone);
// Ratios to the note frozen while it sounds: subharmonics and harmonics.
constexpr float kFreezeRatios[] = {1.0f / 3.0f, 0.5f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f};
}  // namespace

void NoiseFloor::init(const SalienceGrid &grid, float frame_rate, float half_life_seconds,
                      Arena &arena) {
    grid_ = &grid;
    count_ = grid.count();
    alpha_ = ema_alpha(half_life_seconds, frame_rate);
    warmup_frames_ = seconds_to_frames(kWarmupSeconds, frame_rate, 1);
    for (int k = 0; k < kFreezeCount; ++k)
        freeze_offsets_[k] = SalienceGrid::steps_for_ratio(kFreezeRatios[k]);
    floor_ = arena.alloc<float>(static_cast<size_t>(count_));
    if (floor_) reset();
}

void NoiseFloor::reset() {
    frames_ = 0;
    for (int i = 0; i < count_; ++i) floor_[i] = kMinFloor;
}

bool NoiseFloor::frozen(int i, float note_index) const {
    const float x = static_cast<float>(i);
    for (int k = 0; k < kFreezeCount; ++k) {
        if (fabsf(x - (note_index + freeze_offsets_[k])) <= kFreezeHalfWidth) return true;
    }
    return false;
}

void NoiseFloor::update(const float *values, float note_index) {
    float a = alpha_;
    if (frames_ < warmup_frames_) a = max_f(a, 1.0f / static_cast<float>(frames_ + 1));
    ++frames_;

    for (int i = 0; i < count_; ++i) {
        if (note_index >= 0.0f && frozen(i, note_index)) continue;
        float f = floor_[i] + a * (values[i] - floor_[i]);
        floor_[i] = max_f(f, kMinFloor);
    }
}

}  // namespace tb
