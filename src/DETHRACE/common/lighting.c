#include "lighting.h"
#include <math.h>
#include <string.h>

enum { HEADLIGHT, BRAKE, FLASH, LIGHT_TYPES, LEVELS = 16 };

// Match additive RGB light to the race palette once, outside the pixel loop.
static br_uint_8 shades[LIGHT_TYPES][LEVELS + 1][256];

static void PreparePalette(const br_uint_8* palette) {
    static const int tint[LIGHT_TYPES][3] = { { 60, 83, 92 }, { 4, 10, 134 }, { 22, 96, 182 } }; // BGR
    static br_uint_8 cached[1024];
    static int valid;
    if (valid && memcmp(cached, palette, sizeof(cached)) == 0) {
        return;
    }
    memcpy(cached, palette, sizeof(cached));
    valid = 1;
    for (int type = 0; type < LIGHT_TYPES; ++type) {
        for (int level = 1; level <= LEVELS; ++level) {
            for (int i = 0; i < 256; ++i) {
                int target[3];
                for (int k = 0; k < 3; ++k) {
                    int value = palette[4 * i + k] + tint[type][k] * level / LEVELS;
                    target[k] = value > 255 ? 255 : value;
                }
                int best = 3 * 256 * 256;
                for (int j = 1; j < 256; ++j) {
                    int b = target[0] - palette[4 * j];
                    int g = target[1] - palette[4 * j + 1];
                    int r = target[2] - palette[4 * j + 2];
                    int error = b * b + g * g + r * r;
                    if (error < best) {
                        best = error;
                        shades[type][level][i] = (br_uint_8)j;
                    }
                }
            }
        }
    }
}

int BeginLighting(tLightingView* view, br_camera* camera, br_matrix34* camera_to_world,
    br_pixelmap* screen, br_pixelmap* depth, const br_uint_8* palette) {
    br_matrix4 projection;
    if (!palette || screen->type != BR_PMT_INDEX_8 || depth->type != BR_PMT_DEPTH_16
        || !screen->pixels || !depth->pixels || screen->width > depth->width || screen->height > depth->height
        || !BrMatrix34Inverse(&view->world_to_view, camera_to_world)) {
        return 0;
    }
    PreparePalette(palette);
    view->screen = screen;
    view->depth = depth;
    view->near_z = camera->hither_z;
    view->far_z = camera->yon_z;
    BrMatrix4Perspective(&projection, camera->field_of_view, camera->aspect, -view->near_z, -view->far_z);
    view->fx = .5f * screen->width * projection.m[0][0];
    view->fy = .5f * screen->height * projection.m[1][1];
    // BRender maps clip depth to 32768 - 32767 * clip_z / w.
    view->numerator = projection.m[3][2] * 32767.f;
    view->offset = 32768.f + projection.m[2][2] * 32767.f;
    return 1;
}

// Transform a unit sphere into an oriented pool of light. Only reconstruct
// visible surfaces inside the projected box and its depth interval.
static void Illuminate(tLightingView* view, br_matrix34* local_to_view, int type,
    float y, float z, float rx, float ry, float rz, float strength) {
    br_matrix34 light, inverse;
    br_pixelmap* screen = view->screen;
    br_pixelmap* depth = view->depth;
    float cx = .5f * screen->width, cy = .5f * screen->height;
    float left = screen->width, right = 0, top = screen->height, bottom = 0;
    float nearest = view->far_z, farthest = view->near_z;
    light = *local_to_view;
    BrMatrix34PreTranslate(&light, 0, y, z);
    BrMatrix34PreScale(&light, rx, ry, rz);
    for (int i = 0; i < 8; ++i) {
        br_vector3 corner, p;
        BrVector3Set(&corner, (i & 1) ? 1 : -1, (i & 2) ? 1 : -1, (i & 4) ? 1 : -1);
        BrMatrix34ApplyP(&p, &corner, &light);
        float distance = fmaxf(-p.v[2], view->near_z);
        nearest = fminf(nearest, distance);
        farthest = fmaxf(farthest, distance);
        float sx = cx + view->fx * p.v[0] / distance;
        float sy = cy - view->fy * p.v[1] / distance;
        left = fminf(left, sx);
        right = fmaxf(right, sx);
        top = fminf(top, sy);
        bottom = fmaxf(bottom, sy);
    }
    left = fmaxf(0, left);
    top = fmaxf(0, top);
    right = fminf(screen->width, right);
    bottom = fminf(screen->height, bottom);
    if (left >= right || top >= bottom || farthest <= view->near_z || nearest >= view->far_z
        || !BrMatrix34Inverse(&inverse, &light)) {
        return;
    }
    int low = (int)(view->offset - view->numerator / nearest);
    int high = (int)fminf(65534, view->offset - view->numerator / farthest + 1);
    float gain = LEVELS * fminf(1, strength);
    br_vector3 step, ray;
    for (int k = 0; k < 3; ++k) {
        step.v[k] = inverse.m[0][k] / view->fx;
    }
    for (int row = (int)top; row < bottom; ++row) {
        br_uint_8* pixels = (br_uint_8*)screen->pixels + (screen->base_y + row) * screen->row_bytes + screen->base_x;
        br_uint_16* depths = (br_uint_16*)((br_uint_8*)depth->pixels + (depth->base_y + row) * depth->row_bytes) + depth->base_x;
        float dy = (cy - row - .5f) / view->fy;
        for (int k = 0; k < 3; ++k) {
            ray.v[k] = dy * inverse.m[1][k] - inverse.m[2][k];
        }
        for (int x = (int)left; x < right; ++x) {
            if (depths[x] < low || depths[x] > high) {
                continue;
            }
            float distance = view->numerator / (view->offset - depths[x]);
            float falloff = 1;
            for (int k = 0; k < 3; ++k) {
                float p = inverse.m[3][k] + distance * (ray.v[k] + (x + .5f - cx) * step.v[k]);
                falloff -= p * p;
            }
            if (falloff > 0) {
                int level = (int)(gain * falloff * falloff + .5f);
                if (level > 0) {
                    pixels[x] = shades[type][level][pixels[x]];
                }
            }
        }
    }
}

void LightVehicle(tLightingView* view, br_matrix34* car_to_world, const br_bounds* bounds, int braking, float intensity) {
    br_matrix34 car;
    BrMatrix34Mul(&car, car_to_world, &view->world_to_view);
    // Cars face local -Z. Keep both pools close to the road at axle height.
    float y = bounds->min.v[1] + .065f;
    float width = fmaxf(.14f, (bounds->max.v[0] - bounds->min.v[0]) * .5f);
    Illuminate(view, &car, HEADLIGHT, y, bounds->min.v[2] - .8f, width + .38f, .32f, 1.15f, intensity);
    if (braking) {
        Illuminate(view, &car, BRAKE, y, bounds->max.v[2] + .12f, width + .16f, .21f, .38f, intensity);
    }
}

void LightExplosion(tLightingView* view, const br_vector3* position, float strength) {
    br_matrix34 flash = view->world_to_view;
    BrMatrix34PreTranslate(&flash, position->v[0], position->v[1], position->v[2]);
    Illuminate(view, &flash, FLASH, 0, 0, .95f, .95f, .95f, strength);
}
