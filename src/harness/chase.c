#include "harness/chase.h"
#include <math.h>

// Exact critically damped spring for a constant target over this frame.
static void Spring(float* value, float* velocity, float target, float rate, float seconds) {
    float error = *value - target;
    float impulse = *velocity + rate * error;
    float decay = expf(-rate * seconds);

    *value = target + (error + impulse * seconds) * decay;
    *velocity = (*velocity - rate * impulse * seconds) * decay;
}

void ChaseUpdate(tChaseState* state, tChasePreset preset, float yaw_radians,
    float speed_mps, float seconds, int manual) {
    int cinematic = preset == eChaseCinematic;
    float fraction = (speed_mps - 8.f) / 32.f;
    float target;
    float delta;

    if (fraction < 0.f) {
        fraction = 0.f;
    } else if (fraction > 1.f) {
        fraction = 1.f;
    }
    target = fraction * (cinematic ? 10.f : 6.f);
    if (!state->initialized || seconds >= 0.5f || preset == eChaseClassic) {
        state->initialized = 1;
        state->yaw = yaw_radians;
        state->yaw_rate = 0.f;
        state->extra_degrees = preset == eChaseClassic ? 0.f : target;
        state->fov_rate = 0.f;
        return;
    }
    Spring(&state->extra_degrees, &state->fov_rate, target, cinematic ? 5.f : 8.f, seconds);
    if (manual) {
        state->yaw = yaw_radians;
        state->yaw_rate = 0.f;
        return;
    }
    // Keep the spring on the short arc across the +/- pi boundary.
    delta = state->yaw - yaw_radians;
    state->yaw = yaw_radians + atan2f(sinf(delta), cosf(delta));
    Spring(&state->yaw, &state->yaw_rate, yaw_radians, cinematic ? 10.f : 18.f, seconds);
}
