#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <math.h>

#include "harness/hud.h"

static int overlap(tHudRect a, tHudRect b) {
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

static void inside(tHudRect inner, tHudRect outer) {
    const float tolerance = 0.01f;
    assert(inner.w > 0 && inner.h > 0);
    assert(inner.x >= outer.x - tolerance && inner.y >= outer.y - tolerance);
    assert(inner.x + inner.w <= outer.x + outer.w + tolerance);
    assert(inner.y + inner.h <= outer.y + outer.h + tolerance);
}

static void check_layout(int w, int h, int zoom, int inset) {
    tHudOptions options = { 1, zoom, inset };
    tHudRect output = { 0, 0, (float)w, (float)h };
    float x = w * inset / 100.f;
    float y = h * inset / 100.f;
    tHudRect safe = { x, y, w - 2 * x, h - 2 * y };
    tHudLayout chase = HudLayout(w, h, w, h, eHudChase, &options);
    tHudLayout cockpit = HudLayout(w, h, 640, 480, eHudCockpit, &options);
    tHudLayout map = HudLayout(w, h, 640, 480, eHudMap, &options);

    inside(chase.scene, output);
    assert(fabsf(chase.scene.w - w) < 0.01f && fabsf(chase.scene.h - h) < 0.01f);
    inside(chase.status, safe);
    inside(chase.messages, safe);
    inside(chase.instruments, safe);
    inside(chase.upgrades, safe);
    assert(!overlap(chase.status, chase.messages));
    assert(!overlap(chase.messages, chase.instruments));
    assert(!overlap(chase.upgrades, chase.status));
    assert(!overlap(chase.upgrades, chase.messages));
    assert(!overlap(chase.upgrades, chase.instruments));

    inside(cockpit.scene, safe);
    inside(cockpit.status, safe);
    inside(cockpit.messages, safe);
    inside(cockpit.upgrades, safe);
    assert(!overlap(cockpit.upgrades, cockpit.status));
    assert(!overlap(cockpit.upgrades, cockpit.messages));
    assert(!overlap(cockpit.upgrades, cockpit.scene));
    assert(!overlap(cockpit.status, cockpit.scene));
    assert(!overlap(cockpit.messages, cockpit.scene));
    assert(fabsf(cockpit.scene.w / cockpit.scene.h - 4.f / 3.f) < 0.001f);

    tHudLayout native = HudLayout(w, h, w, h, eHudNativeCockpit, &options);
    inside(native.scene, output);
    assert(fabsf(native.scene.w - w) < .01f && fabsf(native.scene.h - h) < .01f);
    inside(native.status, safe);
    inside(native.messages, safe);
    inside(native.upgrades, safe);
    assert(!overlap(native.upgrades, native.status));
    assert(!overlap(native.upgrades, native.messages));
    assert(!overlap(native.status, native.messages));
    assert(native.status.x >= h * .25f);
    assert(native.status.x + native.status.w <= w - h * .38f);

    inside(map.scene, safe);
    inside(map.status, safe);
    assert(map.upgrades.w == 0 && map.instruments.w == 0);
    assert(!overlap(map.status, map.scene));
    assert(fabsf(map.scene.w / map.scene.h - 4.f / 3.f) < 0.001f);
}

int main(void) {
    static const int sizes[][2] = { { 640, 400 }, { 640, 480 }, { 1280, 720 }, { 1920, 1080 }, { 3840, 2160 }, { 3440, 1440 } };
    for (unsigned int i = 0; i < sizeof(sizes) / sizeof(sizes[0]); ++i) {
        check_layout(sizes[i][0], sizes[i][1], HUD_MIN_SCALE, 0);
        check_layout(sizes[i][0], sizes[i][1], HUD_DEFAULT_SCALE, HUD_DEFAULT_SAFE_AREA);
        check_layout(sizes[i][0], sizes[i][1], HUD_MAX_SCALE, HUD_MAX_SAFE_AREA);
    }

    tHudOptions small = { 1, HUD_MIN_SCALE, 0 };
    tHudOptions large = { 1, HUD_MAX_SCALE, 0 };
    assert(HudLayout(1280, 720, 1280, 720, eHudChase, &small).status.w
        < HudLayout(1280, 720, 1280, 720, eHudChase, &large).status.w);
    assert(HudLayout(1280, 720, 640, 480, eHudMap, &small).scene.w
        < HudLayout(1280, 720, 640, 480, eHudMap, &large).scene.w);

    assert(HudParsePercent("125", 75, 150, 100) == 125);
    assert(HudParsePercent("0", 0, 15, 3) == 0);
    assert(HudParsePercent("150%", 75, 150, 100) == 100);
    assert(HudParsePercent("999999999999999999999999", 75, 150, 100) == 100);
    assert(HudParsePercent("", 75, 150, 100) == 100);
    return 0;
}
