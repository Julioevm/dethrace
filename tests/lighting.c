#ifdef NDEBUG
#undef NDEBUG
#endif
#include "lighting.h"
#include <assert.h>
#include <string.h>

int main(void) {
    br_camera camera = { 0 };
    br_matrix34 pose, car;
    br_pixelmap screen = { 0 }, depth = { 0 };
    br_uint_8 pixels[66][66], palette[256][4] = { { 0 } };
    br_uint_16 distances[66][66];
    br_bounds bounds = { { { -.15f, -.065f, -.3f } }, { { .15f, .15f, .3f } } };
    br_vector3 origin = { { 0, 0, 0 } };
    tLightingView view;

    // Overhead view of a level road three units below the camera.
    BrMatrix34RotateX(&pose, BR_ANGLE_DEG(-90));
    pose.m[3][1] = 3;
    BrMatrix34Identity(&car);
    camera.field_of_view = BR_ANGLE_DEG(90);
    camera.aspect = 1;
    camera.hither_z = .5f;
    camera.yon_z = 6;
    screen.width = screen.height = depth.width = depth.height = 64;
    screen.base_x = screen.base_y = depth.base_x = depth.base_y = 1;
    screen.row_bytes = sizeof(pixels[0]);
    depth.row_bytes = sizeof(distances[0]);
    screen.pixels = pixels;
    depth.pixels = distances;
    screen.type = BR_PMT_INDEX_8;
    depth.type = BR_PMT_DEPTH_16;
    for (int i = 0; i < 256; ++i) {
        memset(palette[i], i, 3);
    }
    assert(!BeginLighting(&view, &camera, &pose, &screen, &depth, NULL));
    screen.type = BR_PMT_RGB_565;
    assert(!BeginLighting(&view, &camera, &pose, &screen, &depth, palette[0]));
    screen.type = BR_PMT_INDEX_8;
    assert(BeginLighting(&view, &camera, &pose, &screen, &depth, palette[0]));
    for (int i = 0; i < 66; ++i) {
        for (int j = 0; j < 66; ++j) {
            distances[i][j] = (br_uint_16)(view.offset - view.numerator / 3.f);
        }
    }
    distances[21][32] = 65535;
    distances[21][34] = 1;
    memset(pixels, 10, sizeof(pixels));
    LightVehicle(&view, &car, &bounds, 0, 1);
    assert(pixels[21][33] > pixels[21][36] && pixels[21][36] > 10);
    assert(pixels[21][32] == 10 && pixels[21][34] == 10);
    assert(pixels[37][33] == 10 && pixels[21][45] == 10);
    LightVehicle(&view, &car, &bounds, 1, 1);
    assert(pixels[37][33] > 10);

    memset(pixels, 10, sizeof(pixels));
    BrMatrix34RotateY(&car, BR_ANGLE_DEG(180));
    LightVehicle(&view, &car, &bounds, 0, 1);
    assert(pixels[44][33] > 10 && pixels[21][33] == 10);
    LightExplosion(&view, &origin, 1);
    assert(pixels[33][33] > pixels[33][39] && pixels[33][39] > 10);
    assert(pixels[0][0] == 10 && pixels[65][65] == 10);

    // Replacing a palette in place must refresh the cached colour matches.
    memset(palette, 0, sizeof(palette));
    palette[2][2] = 134; // red
    palette[3][2] = 182;
    palette[3][1] = 96; // orange
    palette[4][0] = 60;
    palette[4][1] = 83;
    palette[4][2] = 92; // warm white
    assert(BeginLighting(&view, &camera, &pose, &screen, &depth, palette[0]));
    memset(pixels, 1, sizeof(pixels));
    BrMatrix34Identity(&car);
    LightVehicle(&view, &car, &bounds, 1, 1);
    assert(pixels[21][33] == 4 && pixels[37][33] == 2);
    LightExplosion(&view, &origin, 1);
    assert(pixels[33][33] == 3);
    return 0;
}
