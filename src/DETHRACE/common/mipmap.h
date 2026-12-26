#ifndef DETHRACE_MIPMAP_H
#define DETHRACE_MIPMAP_H

#include "brender.h"

// Prepare once after loading the track. Only the opaque track pass may
// temporarily substitute the prepared groups' renderer states.
void PrepareTrackMipmaps(br_actor* track, const br_uint_8* palette, int (*is_animated)(br_material*), int bilinear);
void SelectTrackMipmaps(br_camera* camera, const br_matrix34* camera_to_world, int height);
void RestoreTrackMipmaps(void);
void FreeTrackMipmaps(void);

#endif
