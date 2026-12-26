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
    int match_insets;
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

typedef struct {
    int x, y, w, h; // Classic coordinates
    int width, height, pitch;
    const unsigned char* pixels;
} tDisplayInset;

// Sample the live view before the legacy instruments or map markers are drawn.
void DisplaySampleInset(const tDisplayInset* inset, unsigned char* ui, int w, int h, int stride);
void DisplayOverlay(unsigned char* scene, int width, int height, int pitch,
    const unsigned char* ui, int w, int h, int stride, int map, const tDisplayInset* inset);

// Sample the centre of the race view for legacy HUD drawing. Composite
// only pixels changed by the HUD back onto the full-resolution image.
// The optional upper-left region uses the scene origin at the same scale.
void DisplayHud(unsigned char* scene, int width, int height, int pitch,
    unsigned char* hud, int w, int h, int stride, unsigned char* snapshot, int composite, int corner_width, int corner_height);

#endif
