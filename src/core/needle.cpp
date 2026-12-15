// Needle helper: a critically damped spring, solved exactly for each step so
// it is stable for any frame time.
#include "../tunerbase.h"
#include "mathx.h"

namespace {
constexpr float kMaxStep = 0.1f;  // seconds; avoids a jump after a pause
// A critically damped spring is within 2% of its target after about 5.8 / omega.
constexpr float kSettleFactor = 5.8f;
}  // namespace

extern "C" {

void tb_needle_init(tb_needle *n, float response_seconds, float start_position) {
    if (!n) return;
    if (!(response_seconds > 0.0f)) response_seconds = 0.15f;
    n->position = start_position;
    n->velocity = 0.0f;
    n->omega = kSettleFactor / response_seconds;
}

float tb_needle_step(tb_needle *n, float target, float dt) {
    if (!n) return 0.0f;
    if (!(dt > 0.0f)) return n->position;
    if (dt > kMaxStep) dt = kMaxStep;

    const float w = n->omega;
    const float d = n->position - target;
    const float c = n->velocity + w * d;
    const float e = expf(-w * dt);

    n->position = target + (d + c * dt) * e;
    n->velocity = (n->velocity - w * c * dt) * e;
    return n->position;
}

}  // extern "C"
