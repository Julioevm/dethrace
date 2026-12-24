#ifndef HARNESS_CHASE_H
#define HARNESS_CHASE_H

typedef enum {
    eChaseClassic,
    eChaseModern,
    eChaseCinematic
} tChasePreset;

typedef struct {
    float yaw;
    float yaw_rate;
    float extra_degrees;
    float fov_rate;
    int initialized;
} tChaseState;

void ChaseUpdate(tChaseState* state, tChasePreset preset, float yaw_radians,
    float speed_mps, float seconds, int manual);

#endif
