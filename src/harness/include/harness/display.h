#ifndef HARNESS_DISPLAY_H
#define HARNESS_DISPLAY_H

typedef enum {
    eVehicleShadowsClassic,
    eVehicleShadowsDynamic,
    eVehicleShadowsHigh
} tVehicleShadows;

typedef enum {
    eLightingClassic,
    eLightingDynamic,
    eLightingHigh
} tLightingQuality;

typedef enum {
    eDrawClassic,
    eDraw2x = 2,
    eDraw4x = 4,
    eDraw8x = 8
} tDrawDistance;

typedef enum {
    eFilterClassic,
    eFilterMipmapped,
    eFilterBilinear
} tTextureFilter;

typedef struct {
    int monitor;
    int vsync;
    int desktop;
    int scene_enabled;
    int width;
    int height;
    tVehicleShadows vehicle_shadows;
    tLightingQuality lighting;
    tDrawDistance draw_distance;
    tTextureFilter texture_filter;
} tDisplayOptions;

float DisplayDrawScale(tDrawDistance distance, int map, int opengl);
float DisplayTrackRange(float far_plane, float factor, float scale);
float DisplayModelThreshold(float minimum_squared, float scale, int switching_to_coarser);
void DisplayResolution(tDisplayOptions* options, const char* value);
void DisplaySize(tDisplayOptions* options, int desktop_width, int desktop_height);
double FrameWait(double* deadline, double now, double fps);

// Scale a transparent cockpit overlay from the classic buffer (up to 640 pixels wide).
void DisplayCockpit(unsigned char* scene, int width, int height, int pitch,
    const unsigned char* cockpit, int w, int h, int stride);

// Sample the centre of the race view for legacy HUD drawing. Composite
// only pixels changed by the HUD back onto the full-resolution image.
// The optional upper-left region uses the scene origin at the same scale.
void DisplayHud(unsigned char* scene, int width, int height, int pitch,
    unsigned char* hud, int w, int h, int stride, unsigned char* snapshot, int composite, int corner_width, int corner_height);

#endif
