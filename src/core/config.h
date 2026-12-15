// Config: a tb_config with every default resolved and every derived size computed.
#ifndef TB_CORE_CONFIG_H
#define TB_CORE_CONFIG_H

#include "../tunerbase.h"

namespace tb {

struct Config {
    tb_config user;      // the user's configuration, with defaults filled in

    int decimation;      // input_rate / analysis_rate, 1..6
    float rate;          // analysis rate, Hz
    int frame_size;      // analysis frame, samples (power of two)
    int fft_size;        // 2 * frame_size (zero-padded)
    int hop_size;        // samples between analyses
    float frame_rate;    // analyses per second
};

// Fills defaults into a copy of `in` and computes the derived sizes.
// Returns TB_OK or TB_ERR_INVALID_CONFIG.
tb_status resolve_config(const tb_config &in, Config *out);

tb_config default_config(float input_rate);

}  // namespace tb

#endif
