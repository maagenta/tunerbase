// C API layer: checks arguments, translates to the C++ core and back.
// No signal processing lives here.
#include "tunerbase.h"

#include <new>
#include <stdlib.h>

#include "core/arena.h"
#include "core/config.h"
#include "core/engine.h"

struct tb_t {
    tb::Engine engine;
    void *owned;  // block allocated by the library, or nullptr if the caller's
};

namespace {

// Layout of an engine's memory: the tb_t itself, then the arena contents.
size_t header_size() { return tb::Arena::align_up(sizeof(tb_t)); }

size_t measure(const tb::Config &cfg) {
    tb::Arena counter;
    counter.init(nullptr, 0);
    tb::Engine probe;
    probe.init(cfg, counter);
    return header_size() + counter.used();
}

bool is_aligned(const void *p) {
    return (reinterpret_cast<uintptr_t>(p) & (TB_MEMORY_ALIGNMENT - 1)) == 0;
}

void set_status(tb_status *out, tb_status s) {
    if (out) *out = s;
}

}  // namespace

extern "C" {

tb_config tb_default_config(float input_rate) { return tb::default_config(input_rate); }

tb_status tb_validate_config(const tb_config *cfg) {
    if (!cfg) return TB_ERR_INVALID_ARGUMENT;
    return tb::resolve_config(*cfg, nullptr);
}

size_t tb_required_memory(const tb_config *cfg) {
    if (!cfg) return 0;
    tb::Config c;
    if (tb::resolve_config(*cfg, &c) != TB_OK) return 0;
    return measure(c);
}

tb_t *tb_create(const tb_config *cfg, void *memory, size_t memory_size, tb_status *status) {
    if (!cfg) {
        set_status(status, TB_ERR_INVALID_ARGUMENT);
        return nullptr;
    }
    tb::Config c;
    tb_status s = tb::resolve_config(*cfg, &c);
    if (s != TB_OK) {
        set_status(status, s);
        return nullptr;
    }
    const size_t need = measure(c);

    void *owned = nullptr;
    void *block = memory;
    if (!block) {
        // malloc may only guarantee 8-byte alignment on small targets: over-allocate.
        owned = malloc(need + TB_MEMORY_ALIGNMENT);
        if (!owned) {
            set_status(status, TB_ERR_OUT_OF_MEMORY);
            return nullptr;
        }
        uintptr_t p = reinterpret_cast<uintptr_t>(owned);
        p = (p + TB_MEMORY_ALIGNMENT - 1) & ~static_cast<uintptr_t>(TB_MEMORY_ALIGNMENT - 1);
        block = reinterpret_cast<void *>(p);
    } else {
        if (!is_aligned(block)) {
            set_status(status, TB_ERR_BAD_ALIGNMENT);
            return nullptr;
        }
        if (memory_size < need) {
            set_status(status, TB_ERR_BUFFER_TOO_SMALL);
            return nullptr;
        }
    }

    tb_t *t = new (block) tb_t{};
    t->owned = owned;
    tb::Arena arena;
    arena.init(static_cast<uint8_t *>(block) + header_size(), need - header_size());
    t->engine.init(c, arena);
    set_status(status, TB_OK);
    return t;
}

void tb_destroy(tb_t *t) {
    if (!t) return;
    void *owned = t->owned;
    t->~tb_t();
    free(owned);  // nullptr when the caller provided the memory
}

tb_status tb_reset(tb_t *t) {
    if (!t) return TB_ERR_INVALID_ARGUMENT;
    t->engine.reset();
    return TB_OK;
}

int tb_process_f32(tb_t *t, const float *samples, int count) {
    if (!t || count < 0 || (count > 0 && !samples)) return TB_ERR_INVALID_ARGUMENT;
    return t->engine.process(samples, count);
}

int tb_process_i16(tb_t *t, const int16_t *samples, int count) {
    if (!t || count < 0 || (count > 0 && !samples)) return TB_ERR_INVALID_ARGUMENT;
    return t->engine.process(samples, count);
}

tb_status tb_get_result(const tb_t *t, tb_result *out) {
    if (!t || !out) return TB_ERR_INVALID_ARGUMENT;
    *out = t->engine.result();
    return TB_OK;
}

tb_status tb_set_tuning(tb_t *t, const float *string_hz, int count) {
    if (!t) return TB_ERR_INVALID_ARGUMENT;
    return t->engine.set_tuning(string_hz, count);
}

tb_status tb_set_reference_hz(tb_t *t, float a4_hz) {
    if (!t) return TB_ERR_INVALID_ARGUMENT;
    return t->engine.set_reference_hz(a4_hz);
}

#define TB_TEXT_(x) #x
#define TB_TEXT(x) TB_TEXT_(x)

const char *tb_version(void) {
    return TB_TEXT(TB_VERSION_MAJOR) "." TB_TEXT(TB_VERSION_MINOR) "." TB_TEXT(TB_VERSION_PATCH);
}

const char *tb_status_string(int status) {
    switch (status) {
        case TB_OK: return "ok";
        case TB_ERR_INVALID_ARGUMENT: return "invalid argument";
        case TB_ERR_INVALID_CONFIG: return "invalid configuration";
        case TB_ERR_OUT_OF_MEMORY: return "out of memory";
        case TB_ERR_BUFFER_TOO_SMALL: return "memory block too small";
        case TB_ERR_BAD_ALIGNMENT: return "memory block not aligned";
        default: return "unknown status";
    }
}

}  // extern "C"
