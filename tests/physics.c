#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>

#include "vehicle_physics.h"

// One sprung mass, initially at equilibrium, with a landing velocity
// or a sudden rise in road height. Compare the first kick and rebound.
typedef struct {
    float first_acceleration;
    float peak_rebound;
    int steps;
} Landing;

static Landing simulate(int fps, int damping, float velocity, float compression) {
    Landing result = { 0 };
    const float dt = MODERN_PHYSICS_STEP_TIME / 1000.0f;
    float previous = 0.0f;
    for (int frame = 1; frame <= fps; frame++) {
        int end = frame * 1000 / fps;
        while (result.steps * MODERN_PHYSICS_STEP_TIME < end) {
            float speed = (previous - compression) / dt;
            float acceleration = 100.0f * compression - 8.0f * (damping ? DamperSpeed(speed) : speed);
            if (!result.steps) {
                result.first_acceleration = acceleration;
            }
            previous = compression;
            velocity += acceleration * dt;
            compression -= velocity * dt;
            if (velocity > result.peak_rebound) {
                result.peak_rebound = velocity;
            }
            result.steps++;
        }
    }
    return result;
}

int main(void) {
    for (int options = 0; options < 8; options++) {
        assert(!UseModernPhysicsStep(0, options & 1, options & 2, options & 4));
        assert(UseModernPhysicsStep(1, options & 1, options & 2, options & 4) == (options != 0));
    }
    assert(DamperSpeed(0) == 0 && DamperSpeed(-1) == -1);
    assert(DamperSpeed(1) > 1);
    for (int fps = 30; fps <= 120; fps *= 2) {
        Landing curb = simulate(fps, 1, 0, 0.08f);
        Landing landing = simulate(fps, 1, -3, 0);
        assert(curb.steps == 50 && landing.steps == 50);
        // Guard both goals. A very soft compression curve alone can
        // reduce the curb kick while making the landing bounce worse.
        assert(curb.first_acceleration < 0.9f * simulate(fps, 0, 0, 0.08f).first_acceleration);
        assert(landing.peak_rebound < 0.9f * simulate(fps, 0, -3, 0).peak_rebound);
        assert(landing.peak_rebound == simulate(30, 1, -3, 0).peak_rebound);
        assert(curb.peak_rebound == simulate(30, 1, 0, 0.08f).peak_rebound);
    }
    // Equal masses approaching at 6 each share the normal impulse.
    float impulse = ImpactTarget(12, 0) / 2;
    assert(6 - impulse == -0.5f && -6 + impulse == 0.5f);
    assert(ImpactTarget(100, 0) == 103);
    assert(ImpactTarget(12, 1) == 12 && ImpactTarget(12, -1) == 12);
    assert(ImpactTarget(-4, 0) == -4 && ImpactTarget(2, 0) == 2);
    return 0;
}
