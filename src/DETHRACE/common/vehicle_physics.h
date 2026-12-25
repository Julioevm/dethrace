#ifndef DETHRACE_VEHICLE_PHYSICS_H
#define DETHRACE_VEHICLE_PHYSICS_H

#define MODERN_PHYSICS_STEP_TIME 20

static inline int UseModernPhysicsStep(int single_player, int modern_handling, int damping, int collisions) {
    return single_player && (modern_handling || damping || collisions);
}

// Positive travel speed is extension. Resist rebound more firmly, but
// soften the high-speed part of compression when a wheel hits a step.
static inline float DamperSpeed(float speed) {
    if (speed > 0.0f) {
        return speed * 1.6f;
    }
    if (speed < -1.0f) {
        return -1.0f + (speed + 1.0f) * 0.8f;
    }
    return speed;
}

// Add restitution to the solver's normal velocity target. Leave resting
// contacts alone and cap the extra separation speed in severe crashes.
static inline float ImpactTarget(float closing_speed, int pass) {
    if (pass != 0 || closing_speed <= 2.0f) {
        return closing_speed;
    }
    float rebound = (closing_speed - 2.0f) * 0.1f;
    return closing_speed + (rebound < 3.0f ? rebound : 3.0f);
}

#endif
