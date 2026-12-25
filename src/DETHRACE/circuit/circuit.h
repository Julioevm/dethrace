#ifndef DETHRACE_CIRCUIT_H
#define DETHRACE_CIRCUIT_H

#include "dr_types.h"

extern int gCircuitActive;
int CircuitFaces(const br_bounds* bounds, tFace_ref* out, int capacity);
int RunCircuit(int argc, char** argv);

#endif
