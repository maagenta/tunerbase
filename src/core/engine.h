// Engine: owns every stage, runs the pipeline and holds the latest result.
#ifndef TB_CORE_ENGINE_H
#define TB_CORE_ENGINE_H

#include <stdint.h>

#include "../tunerbase.h"
#include "arena.h"
#include "booster.h"
#include "config.h"
#include "decimator.h"
#include "input_buffer.h"
#include "level_follower.h"
#include "noise_floor.h"
#include "note_state.h"
#include "policy.h"
#include "refiner.h"
#include "salience.h"
#include "salience_grid.h"
#include "spectrum.h"
#include "tuning.h"

namespace tb {

class Engine {
public:
    // Sizes every stage and takes their memory from `arena`. In counting mode
    // (arena without memory) it only measures. `cfg` must be resolved.
    void init(const Config &cfg, Arena &arena);

    int process(const float *samples, int count);
    int process(const int16_t *samples, int count);

    const tb_result &result() const { return result_; }
    void reset();
    tb_status set_tuning(const float *hz, int count);
    tb_status set_reference_hz(float hz);

private:
    template <typename T>
    int process_any(const T *samples, int count);
    int feed(const float *samples, int count);  // after conversion/decimation
    void analyse();
    void clear_result();

    Config cfg_ = {};
    Decimator decimator_;
    InputBuffer input_;
    Spectrum spectrum_;
    SalienceGrid grid_;
    Salience salience_;
    Booster booster_;
    Refiner refiner_;
    LevelFollower follower_;
    NoiseFloor noise_;
    NoteState note_;
    Tuning tuning_;
    Policy policy_;
    tb_result result_ = {};
};

}  // namespace tb

#endif
