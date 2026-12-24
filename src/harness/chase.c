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
        state->orbit = state->hold = 0.f;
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

// Integrate horizontal stick travel independently of the automatic follow spring.
float ChaseOrbit(tChaseState* state, int axis, float seconds) {
    float magnitude = fabsf((float)axis);
    float remaining;

    if (seconds >= 0.5f) {
        state->orbit = state->hold = 0.f;
    } else if (magnitude > 4915.f) {
        float speed = (magnitude - 4915.f) / (32768.f - 4915.f);
        state->orbit -= copysignf(speed * 3.14159265f * seconds, (float)axis);
        state->orbit = atan2f(sinf(state->orbit), cosf(state->orbit));
        state->hold = 0.65f;
    } else {
        remaining = seconds - state->hold;
        state->hold = remaining < 0.f ? -remaining : 0.f;
        if (remaining > 0.f) {
            state->orbit *= expf(-5.f * remaining);
        }
    }
    return state->orbit;
}

float ChaseLookAhead(float steering, float speed_mps, float degrees) {
    // At speed the steering model restricts available wheel travel.
    float turn = steering * speed_mps / 8.f;
    if (turn > 1.f) {
        turn = 1.f;
    } else if (turn < -1.f) {
        turn = -1.f;
    }
    return turn * degrees * (3.14159265f / 180.f);
}

float ChaseAimHeight(float car_height, float camera_height, float distance) {
    // Follow the filtered camera base over bumps, limiting error on jumps.
    float offset = (camera_height - car_height) * 0.7f;
    float limit = distance * 0.08f;
    if (offset > limit) {
        offset = limit;
    } else if (offset < -limit) {
        offset = -limit;
    }
    return car_height + offset;
}
