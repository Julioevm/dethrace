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
    DisplayHud(pixels, width, height, width, ui, 640, 480, 640, snapshot, 0);
    assert(ui[0] == 42);
    ui[0] = 77;
    pixels[width * height - 1] = 123;
    DisplayHud(pixels, width, height, width, ui, 640, 480, 640, snapshot, 1);
    assert(pixels[x] == 77 && pixels[width * height - 1] == 123);
    if (x > 0) {
        assert(pixels[x - 1] == 42);
    }
}

int main(void) {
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
