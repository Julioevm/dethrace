#ifndef DETHRACE_SHADOW_H
#define DETHRACE_SHADOW_H

#include "brender.h"

// Pass the depth cue table for translucent shadows or NULL for solid ones.
void DrawVehicleShadow(br_actor* body, br_matrix34* master_to_world, br_camera* camera,
    br_matrix34* camera_to_world, br_pixelmap* screen, br_pixelmap* depth,
    br_pixelmap* shades, int high_quality);

#endif
