// Runs a signal through an engine and records one result per analysis.
#ifndef TB_TESTS_RUN_H
#define TB_TESTS_RUN_H

#include <vector>

#include "tunerbase.h"

struct Frame {
    double time;  // seconds since the start of the signal, at the end of the analysis
    tb_result r;
};

inline std::vector<Frame> run(tb_t *t, const std::vector<float> &audio, double input_rate,
                              int block = 100) {
    std::vector<Frame> frames;
    uint32_t last = 0;
    tb_result r;
    tb_get_result(t, &r);
    last = r.sequence;
    for (size_t i = 0; i < audio.size(); i += static_cast<size_t>(block)) {
        int n = static_cast<int>(audio.size() - i < static_cast<size_t>(block) ? audio.size() - i
                                                                             : static_cast<size_t>(block));
        tb_process_f32(t, audio.data() + i, n);
        tb_get_result(t, &r);
        if (r.sequence != last) {
            last = r.sequence;
            frames.push_back({static_cast<double>(i + static_cast<size_t>(n)) / input_rate, r});
        }
    }
    return frames;
}

#endif
