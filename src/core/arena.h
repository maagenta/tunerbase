// Arena: a bump allocator over one memory block.
//
// Stages take their memory from it in init(); nothing is freed individually.
// With a null base it runs in "counting" mode: it hands out no memory and only
// measures how much would be needed, which is how Engine::required_memory works.
#ifndef TB_CORE_ARENA_H
#define TB_CORE_ARENA_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "../tunerbase.h"

namespace tb {

class Arena {
public:
    void init(void *base, size_t size) {
        base_ = static_cast<uint8_t *>(base);
        size_ = size;
        used_ = 0;
        overflow_ = false;
    }

    // count objects of type T, aligned to TB_MEMORY_ALIGNMENT and zeroed.
    // Returns nullptr in counting mode or when the block is too small.
    template <typename T>
    T *alloc(size_t count) {
        size_t start = align_up(used_);
        size_t bytes = count * sizeof(T);
        used_ = start + bytes;
        if (!base_) return nullptr;
        if (used_ > size_) {
            overflow_ = true;
            return nullptr;
        }
        uint8_t *p = base_ + start;
        memset(p, 0, bytes);
        return reinterpret_cast<T *>(p);
    }

    size_t used() const { return align_up(used_); }
    bool counting() const { return base_ == nullptr; }
    bool overflow() const { return overflow_; }

    static size_t align_up(size_t n) {
        const size_t a = TB_MEMORY_ALIGNMENT;
        return (n + a - 1) & ~(a - 1);
    }

private:
    uint8_t *base_ = nullptr;
    size_t size_ = 0;
    size_t used_ = 0;
    bool overflow_ = false;
};

}  // namespace tb

#endif
