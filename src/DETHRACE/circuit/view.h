#ifndef DETHRACE_CIRCUIT_VIEW_H
#define DETHRACE_CIRCUIT_VIEW_H

#include "circuit.h"
#include <SDL3/SDL.h>

#define RADIUS 46.f
#define STRAIGHT 90.f
#define WIDTH 12.f
#define MAX_QUADS 1024

typedef struct {
    br_vector3 v[4];
    Uint32 color;
} CircuitQuad;

typedef struct {
    int fps, lap, gate;
    unsigned elapsed, best;
    float x, y, z, heading;
} CircuitState;

extern CircuitQuad circuitMesh[MAX_QUADS];
extern int circuitCount;
int OpenView(void);
void DrawView(const CircuitState* state);
void CloseView(void);

#endif
