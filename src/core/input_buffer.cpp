#include "input_buffer.h"

#include <string.h>

namespace tb {

void InputBuffer::init(int frame_size, int hop_size, Arena &arena) {
    frame_size_ = frame_size;
    hop_size_ = hop_size;
    fill_ = 0;
    frame_ = arena.alloc<float>(static_cast<size_t>(frame_size));
}

int InputBuffer::write(const float *in, int count) {
    int room = frame_size_ - fill_;
    int n = count < room ? count : room;
    if (n > 0) {
        memcpy(frame_ + fill_, in, static_cast<size_t>(n) * sizeof(float));
        fill_ += n;
    }
    return n;
}

void InputBuffer::advance() {
    int keep = frame_size_ - hop_size_;
    if (keep > 0) {
        memmove(frame_, frame_ + hop_size_, static_cast<size_t>(keep) * sizeof(float));
    }
    fill_ = keep > 0 ? keep : 0;
}

}  // namespace tb
