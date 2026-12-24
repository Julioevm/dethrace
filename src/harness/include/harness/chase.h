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
    float orbit;
    float hold;
    int initialized;
} tChaseState;

void ChaseUpdate(tChaseState* state, tChasePreset preset, float yaw_radians,
    float speed_mps, float seconds, int manual);

float ChaseOrbit(tChaseState* state, int axis, float seconds);
float ChaseLookAhead(float steering, float speed_mps, float degrees);
float ChaseAimHeight(float car_height, float camera_height, float distance);

#endif
