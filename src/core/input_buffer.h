// InputBuffer: collects samples arriving in blocks of any size into
// overlapping frames.
#ifndef TB_CORE_INPUT_BUFFER_H
#define TB_CORE_INPUT_BUFFER_H

#include "arena.h"

namespace tb {

class InputBuffer {
public:
    void init(int frame_size, int hop_size, Arena &arena);
    void reset() { fill_ = 0; }

    // Copies samples until the frame is full. Returns how many were consumed.
    int write(const float *in, int count);

    bool frame_ready() const { return fill_ == frame_size_; }
    const float *frame() const { return frame_; }

    // Drops the oldest hop_size samples, making room for the next hop.
    void advance();

private:
    float *frame_ = nullptr;
    int frame_size_ = 0;
    int hop_size_ = 0;
    int fill_ = 0;
};

}  // namespace tb

#endif
