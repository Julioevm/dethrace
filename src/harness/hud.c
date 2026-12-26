#include "harness/hud.h"

#include <stdlib.h>

int HudParsePercent(const char* value, int minimum, int maximum, int fallback) {
    char* end;
    long percent = strtol(value, &end, 10);
    if (end == value || *end != '\0' || percent < minimum || percent > maximum) {
        return fallback;
    }
    return (int)percent;
}

static float minimum(float a, float b) {
    return a < b ? a : b;
}

static tHudRect fit_scene(tHudRect area, int width, int height, float zoom) {
    tHudRect scene;
    float scale = minimum(area.w / width, area.h / height) * zoom;
    scene.w = width * scale;
    scene.h = height * scale;
    scene.x = area.x + (area.w - scene.w) / 2;
    scene.y = area.y + (area.h - scene.h) / 2;
    return scene;
}

tHudLayout HudLayout(int width, int height, int scene_width, int scene_height,
    tHudView view, const tHudOptions* options) {
    tHudLayout layout = { 0 };
    tHudRect output;
    tHudRect safe;
    float inset;
    float scale;
    float status_width;
    float message_width;
    int percent;

    if (width <= 0 || height <= 0 || scene_width <= 0 || scene_height <= 0) {
        return layout;
    }
    output.w = (float)width;
    output.h = (float)height;
    output.x = output.y = 0;
    layout.scene = fit_scene(output, scene_width, scene_height, 1.f);
    safe = view == eHudChase || view == eHudNativeCockpit ? layout.scene : output;
    inset = options->safe_area / 100.f;
    safe.x += safe.w * inset;
    safe.y += safe.h * inset;
    safe.w *= 1.f - 2.f * inset;
    safe.h *= 1.f - 2.f * inset;

    percent = options->scale ? options->scale : HUD_DEFAULT_SCALE;
    layout.message_scale = minimum(output.w / 640.f, output.h / 480.f) * percent / 100.f;
    if (view == eHudNativeCockpit) {
        // The portrait and mirror scale with scene height, even on ultrawide.
        float artwork = minimum(layout.scene.w, layout.scene.h * 4.f / 3.f);
        float left = layout.scene.x + artwork * .22f;
        float right = layout.scene.x + layout.scene.w - artwork * .30f;
        right = minimum(right, safe.x + safe.w);
        if (left > safe.x) {
            safe.x = left;
        }
        safe.w = right - safe.x;
    }
    status_width = safe.w * (view == eHudChase ? .62f : 1.f);
    scale = minimum(output.h / 720.f * percent / 100.f, status_width / 560.f);
    scale = minimum(scale, safe.h / 240.f);
    layout.scale = scale;
    layout.status.w = 560.f * scale;
    layout.status.h = 64.f * scale;
    layout.status.x = safe.x + (safe.w - layout.status.w) / 2;
    layout.status.y = safe.y;

    message_width = minimum(safe.w, 760.f * scale);
    layout.messages.x = safe.x + (safe.w - message_width) / 2;
    layout.messages.y = safe.y + 72.f * scale;
    layout.messages.w = message_width;
    layout.messages.h = 92.f * scale;
    if (view == eHudChase) {
        layout.instruments.x = safe.x;
        layout.instruments.y = safe.y + safe.h - 84.f * scale;
        layout.instruments.w = 232.f * scale;
        layout.instruments.h = 84.f * scale;
    } else if (view != eHudNativeCockpit) {
        float header = (view == eHudCockpit ? 172.f : 72.f) * scale;
        float zoom = view == eHudMap ? minimum(1.f, .8f * percent / 100.f) : 1.f;
        safe.y += header;
        safe.h -= header;
        layout.scene = fit_scene(safe, scene_width, scene_height, zoom);
    }
    return layout;
}
