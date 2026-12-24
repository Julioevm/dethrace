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
    return 0;
}
