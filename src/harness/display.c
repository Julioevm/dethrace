#include "harness/display.h"
#include <stdio.h>
#include <string.h>

float DisplayDrawScale(tDrawDistance distance, int map, int opengl) {
    if (map || opengl) {
        return 1.f;
    }
    switch (distance) {
    case eDraw2x:
    case eDraw4x:
    case eDraw8x:
        return (float)distance;
    default:
        return 1.f;
    }
}

float DisplayTrackRange(float far_plane, float factor, float scale) {
    // The camera already includes the distance scale. Classic can stop
    // submitting whole track columns well before its clipping plane.
    return scale > 1.f ? far_plane : far_plane * factor;
}

float DisplayModelThreshold(float minimum_squared, float scale, int switching_to_coarser) {
    if (scale <= 1.f || minimum_squared <= 0.f) {
        return minimum_squared;
    }
    // Hold the finer model for another 10% on the way out. This prevents
    // repeated swaps when the camera oscillates around a detail boundary.
    float range = switching_to_coarser ? scale * 1.1f : scale;
    return minimum_squared * range * range;
}

void DisplayResolution(tDisplayOptions* options, const char* value) {
    int w, h;
    char extra;
    options->desktop = strcmp(value, "Desktop") == 0;
    options->width = options->height = 0;
    if (sscanf(value, "%4dx%4d%c", &w, &h, &extra) == 2 &&
        w >= 640 && w <= 5120 && h >= 480 && h <= 2160 && w >= h && w % 4 == 0) {
        options->width = w;
        options->height = h;
    }
}

void DisplaySize(tDisplayOptions* options, int desktop_width, int desktop_height) {
    if (options->desktop && desktop_width >= 640 && desktop_width <= 5120 &&
        desktop_height >= 480 && desktop_height <= 2160 && desktop_width >= desktop_height) {
        options->width = desktop_width & ~3;
        options->height = desktop_height;
    }
}

// Use absolute deadlines so fractional milliseconds survive across frames.
// After a missed interval restart the clock instead of presenting a burst.
double FrameWait(double* deadline, double now, double fps) {
    double period;
    double wait;
    if (fps <= 0.) {
        *deadline = 0.;
        return 0.;
    }
    period = 1. / fps;
    if (*deadline == 0. || now >= *deadline + period) {
        *deadline = now;
    }
    wait = *deadline - now;
    *deadline += period;
    return wait > 0. ? wait : 0.;
}

// Expand the spaces between the corner artwork and the instruments.
// Above the dash, leave room for the portrait and rear-view mirror.
static int cockpit_span(int x, int start, int end, int extra) {
    if (x <= start) {
        return 0;
    }
    if (x >= end) {
        return extra;
    }
    return (x - start) * extra / (end - start);
}

void DisplayCockpit(unsigned char* scene, int width, int height, int pitch,
    const unsigned char* cockpit, int w, int h, int stride) {
    int roof[641], dash[641], transition[641];
    int extra = width - height * w / h;
    if (w > 640) {
        return;
    }
    for (int x = 0; x <= w; ++x) {
        int base = x * height / h;
        if (extra <= 0) {
            roof[x] = dash[x] = x * width / w;
        } else {
            roof[x] = base + cockpit_span(x, w / 5, w * 2 / 5, extra / 2)
                + cockpit_span(x, w * 3 / 5, w * 7 / 10, extra - extra / 2);
            dash[x] = base + cockpit_span(x, 0, w / 5, extra / 2)
                + cockpit_span(x, w * 13 / 20, w * 17 / 20, extra - extra / 2);
        }
    }
    for (int y = 0; y < h; ++y) {
        int y0 = y * height / h;
        int y1 = (y + 1) * height / h;
        // Blend the two projections across the glass so pillars stay continuous.
        int start = h * 27 / 100;
        int end = h * 72 / 100;
        int* edges = y <= start ? roof : dash;
        if (extra > 0 && y > start && y < end) {
            for (int x = 0; x <= w; ++x) {
                transition[x] = (roof[x] * (end - y) + dash[x] * (y - start)) / (end - start);
            }
            edges = transition;
        }
        for (int x = 0; x < w; ++x) {
            // Zero is transparent in the original cockpit strip images.
            if (cockpit[x]) {
                for (int row = y0; row < y1; ++row) {
                    memset(scene + row * pitch + edges[x], cockpit[x], edges[x + 1] - edges[x]);
                }
            }
        }
        cockpit += stride;
    }
}

void DisplayHud(unsigned char* scene, int width, int height, int pitch,
    unsigned char* hud, int w, int h, int stride, unsigned char* snapshot, int composite, int corner_width, int corner_height) {
    int scaled_w = height * w / h;
    int scaled_h = height;
    int left, top, x, y;
    if (scaled_w > width) {
        scaled_w = width;
        scaled_h = width * h / w;
    }
    left = (width - scaled_w) / 2;
    top = (height - scaled_h) / 2;
    for (y = 0; y < h; ++y) {
        int y0 = y * scaled_h / h;
        int y1 = (y + 1) * scaled_h / h;
        for (x = 0; x < w; ++x) {
            int corner = x < corner_width && y < corner_height;
            int origin_x = corner ? 0 : left;
            int origin_y = corner ? 0 : top;
            int x0 = origin_x + x * scaled_w / w;
            int x1 = origin_x + (x + 1) * scaled_w / w;
            if (!composite) {
                hud[x] = snapshot[x] = scene[(origin_y + (y0 + y1) / 2) * pitch + (x0 + x1) / 2];
            } else if (snapshot[x] != hud[x]) {
                int row;
                for (row = y0; row < y1; ++row) {
                    memset(scene + (origin_y + row) * pitch + x0, hud[x], x1 - x0);
                }
            }
        }
        hud += stride;
        snapshot += w;
    }
}
