#ifdef NDEBUG
#undef NDEBUG
#endif
#include "harness/display.h"
#include <assert.h>
#include <math.h>
#include <string.h>

static void timing(double fps) {
    double deadline = 0., now = 1.;
    int i;
    for (i = 0; i < fps; i++) {
        double wait = FrameWait(&deadline, now, fps);
        now += floor(wait * 1000. + 0.5) / 1000.;
        assert(fabs(now - (1. + i / fps)) <= 0.000501);
        now += 0.002;
    }
    assert(FrameWait(&deadline, 10., fps) == 0.);
    assert(FrameWait(&deadline, 10.001, 0.) == 0. && deadline == 0.);
}

static void hud(int width, int height) {
    static unsigned char pixels[3440 * 1440], ui[640 * 480], snapshot[640 * 480];
    int x = (width - height * 4 / 3) / 2;
    memset(pixels, 42, sizeof(pixels));
    DisplayHud(pixels, width, height, width, ui, 640, 480, 640, snapshot, 0, 0, 0);
    assert(ui[0] == 42);
    ui[0] = 77;
    pixels[width * height - 1] = 123;
    DisplayHud(pixels, width, height, width, ui, 640, 480, 640, snapshot, 1, 0, 0);
    assert(pixels[x] == 77 && pixels[width * height - 1] == 123);
    if (x > 0) {
        assert(pixels[x - 1] == 42);
    }
    memset(pixels, 42, sizeof(pixels));
    int sample = (height / 480) / 2;
    pixels[sample * width + sample] = 15;
    DisplayHud(pixels, width, height, width, ui, 640, 480, 640, snapshot, 0, 120, 110);
    assert(ui[0] == 15);
    ui[0] = 77;
    ui[120] = 88;
    DisplayHud(pixels, width, height, width, ui, 640, 480, 640, snapshot, 1, 120, 110);
    assert(pixels[0] == 77);
    assert(pixels[x + 120 * height / 480] == 88);
    if (x > 0) {
        assert(pixels[x] == 42);
    }
}

static void draw_distance(void) {
    float classic = DisplayDrawScale(eDrawClassic, 0, 0);
    assert(classic == 1.f);
    assert(DisplayTrackRange(30.f, .25f, classic) == 7.5f);
    assert(DisplayModelThreshold(100.f, classic, 1) == 100.f);
    const tDrawDistance modes[] = { eDraw2x, eDraw4x, eDraw8x };
    for (int i = 0; i < 3; ++i) {
        float scale = DisplayDrawScale(modes[i], 0, 0);
        assert(scale == (float)(2 << i));
        assert(DisplayDrawScale(modes[i], 1, 0) == classic);
        assert(DisplayDrawScale(modes[i], 0, 1) == classic);
        assert(DisplayTrackRange(30.f * scale, .25f, scale) == 30.f * scale);
        // A 10-unit boundary at 4x switches at 40 on approach and 44 when receding.
        assert(DisplayModelThreshold(100.f, scale, 0) == 100.f * scale * scale);
        assert(fabsf(DisplayModelThreshold(100.f, scale, 1) - 121.f * scale * scale) < .002f);
        assert(DisplayModelThreshold(0.f, scale, 1) == 0.f);
        assert(DisplayModelThreshold(-1.f, scale, 1) == -1.f);
    }
}

int main(void) {
    draw_distance();
    tDisplayOptions options = { 0 };
    DisplayResolution(&options, "Desktop");
    DisplaySize(&options, 1920, 1080);
    assert(options.width == 1920 && options.height == 1080);
    DisplayResolution(&options, "9999x9999");
    assert(options.width == 0);
    DisplayResolution(&options, "1280x720");
    assert(options.width == 1280 && options.height == 720);
    timing(60);
    timing(120);
    timing(144);
    hud(1024, 768);
    hud(1920, 1080);
    hud(3440, 1440);
    return 0;
}
