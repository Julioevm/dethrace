#ifndef DETHRACE_CIRCUIT_H
#define DETHRACE_CIRCUIT_H

#include "dr_types.h"

extern int gCircuitActive;
void CircuitImpact(tCar_spec* first, tCar_spec* second, const br_vector3* impulse1, const br_vector3* impulse2);
int CircuitFaces(const br_bounds* bounds, tFace_ref* out, int capacity);
int RunCircuit(int argc, char** argv);

#endif
