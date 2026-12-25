#ifndef CIRCUIT_TRAFFIC_H
#define CIRCUIT_TRAFFIC_H

#include "circuit.h"

#define MAX_RIVALS 7
#define BOWL_RADIUS 42.f
#define LOOP_RADIUS 34.f
#define LOOP_OFFSET 48.08326f
#define PI_F 3.14159265f

typedef enum { Oval,
    Eight,
    Derby } Course;
typedef struct {
    Course course;
    int rivals, pace, fps;
    int health[MAX_RIVALS + 1];
    int hits, remaining;
    unsigned flash;
} DriveSession;

extern DriveSession session;
void SetupChassis(tCar_spec* vehicle, br_actor* actor, float x, float z, float heading);
void SpawnRivals(void);
void DriveRivals(unsigned dt);
void FinishContacts(void);
int RoundOver(void);
#endif
