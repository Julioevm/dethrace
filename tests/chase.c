#include "harness/chase.h"
#include <assert.h>
#include <math.h>

static tChaseState simulate(tChasePreset preset, int fps) {
    tChaseState state = { 0 };
    int frame;
    ChaseUpdate(&state, preset, 0.f, 8.f, 0.f, 0);
    for (frame = 0; frame < fps / 5; frame++) {
        ChaseUpdate(&state, preset, 1.f, 40.f, 1.f / fps, 0);
    }
    return state;
}

static float orbit_cycle(int fps) {
    tChaseState state = { 0 };
    int frame;
    float dt = 1.f / fps;
    float angle;
    assert(ChaseOrbit(&state, 4000, dt) == 0.f);
    for (frame = 0; frame < fps / 2; ++frame) {
        ChaseOrbit(&state, 32767, dt);
    }
    angle = state.orbit;
    assert(angle < -1.56f && angle > -1.58f);
    for (frame = 0; frame < fps / 2; ++frame) {
        assert(ChaseOrbit(&state, 0, dt) == angle);
    }
    for (frame = 0; frame < fps / 2; ++frame) {
        ChaseOrbit(&state, 0, dt);
    }
    assert(state.orbit > angle && state.orbit < 0.f);
    angle = state.orbit;
    assert(ChaseOrbit(&state, 0, 1.f) == 0.f);
    return angle;
}

int main(void) {
    tChaseState a = simulate(eChaseModern, 30);
    tChaseState b = simulate(eChaseModern, 60);
    tChaseState c = simulate(eChaseModern, 120);
    tChaseState slow = simulate(eChaseCinematic, 60);
    tChaseState classic = simulate(eChaseClassic, 60);

    assert(classic.yaw == 1.f && classic.extra_degrees == 0.f);
    assert(slow.yaw > 0.f && slow.yaw < b.yaw && b.yaw < 1.f);
    assert(b.extra_degrees > 0.f && b.extra_degrees < 6.f);
    assert(fabsf(a.yaw - b.yaw) < 0.00001f && fabsf(c.yaw - b.yaw) < 0.00001f);
    assert(fabsf(a.extra_degrees - b.extra_degrees) < 0.00001f);
    assert(fabsf(c.extra_degrees - b.extra_degrees) < 0.00001f);

    ChaseUpdate(&a, eChaseModern, 3.13f, 90.f, 1.f, 0);
    assert(a.yaw == 3.13f && a.extra_degrees == 6.f);
    ChaseUpdate(&a, eChaseModern, -3.13f, 90.f, 0.016f, 0);
    assert(cosf(a.yaw) < -0.999f);
    ChaseUpdate(&a, eChaseModern, 0.3f, 0.f, 0.016f, 1);
    assert(a.yaw == 0.3f && a.yaw_rate == 0.f);
    ChaseUpdate(&slow, eChaseCinematic, 0.f, 90.f, 1.f, 0);
    assert(slow.extra_degrees == 10.f);
    assert(fabsf(orbit_cycle(30) - orbit_cycle(120)) < 0.00001f);
    assert(fabsf(orbit_cycle(60) - orbit_cycle(120)) < 0.00001f);
    assert(ChaseLookAhead(1.f, 0.f, 10.f) == 0.f);
    assert(ChaseLookAhead(-1.f, 20.f, 10.f) == -ChaseLookAhead(1.f, 8.f, 10.f));
    assert(ChaseLookAhead(1.f, 20.f, 0.f) == 0.f);
    assert(fabsf(ChaseAimHeight(1.f, 0.f, 2.f) - 0.84f) < 0.00001f);
    assert(fabsf(ChaseAimHeight(0.f, 0.1f, 2.f) - 0.07f) < 0.00001f);
    return 0;
}
