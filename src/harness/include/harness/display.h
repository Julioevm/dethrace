#ifndef HARNESS_DISPLAY_H
#define HARNESS_DISPLAY_H

typedef enum {
    eVehicleShadowsClassic,
    eVehicleShadowsDynamic,
    eVehicleShadowsHigh
} tVehicleShadows;

typedef struct {
    int monitor;
    int vsync;
    int desktop;
    int scene_enabled;
    int width;
    int height;
    tVehicleShadows vehicle_shadows;
} tDisplayOptions;

void DisplayResolution(tDisplayOptions* options, const char* value);
void DisplaySize(tDisplayOptions* options, int desktop_width, int desktop_height);
double FrameWait(double* deadline, double now, double fps);

// Sample the centre of the race view for legacy HUD drawing. Composite
// only pixels changed by the HUD back onto the full-resolution image.
void DisplayHud(unsigned char* scene, int width, int height, int pitch,
    unsigned char* hud, int w, int h, int stride, unsigned char* snapshot, int composite);

#endif
