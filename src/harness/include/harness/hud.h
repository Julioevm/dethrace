#ifndef HARNESS_HUD_H
#define HARNESS_HUD_H

#define HUD_DEFAULT_SCALE 100
#define HUD_MIN_SCALE 75
#define HUD_MAX_SCALE 150
#define HUD_DEFAULT_SAFE_AREA 3
#define HUD_MAX_SAFE_AREA 15

typedef struct {
    int modern;
    int scale;
    int safe_area;
} tHudOptions;

typedef enum {
    eHudChase,
    eHudCockpit,
    eHudMap,
    eHudNativeCockpit,
} tHudView;

typedef struct {
    float x, y, w, h;
} tHudRect;

typedef struct {
    tHudRect scene;
    tHudRect status;
    tHudRect messages;
    tHudRect instruments;
    tHudRect upgrades;
    float scale;
    float message_scale;
} tHudLayout;

// Invalid or missing settings fall back to the supplied default.
int HudParsePercent(const char* value, int minimum, int maximum, int fallback);

tHudLayout HudLayout(int width, int height, int scene_width, int scene_height,
    tHudView view, const tHudOptions* options);

#endif
