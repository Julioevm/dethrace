#ifdef NDEBUG
#undef NDEBUG
#endif
#include "shadow.h"
#include "formats.h"
#include <assert.h>
#include <string.h>

int main(void) {
    br_vector3 points[] = { { { -.5f, .2f, -.5f } }, { { .5f, .2f, -.5f } }, { { 0, .2f, .5f } } };
    br_vector3_u16 face = { { 0, 1, 2 } };
    struct v11group group = { 0 };
    struct v11model prepared = { 0 };
    br_model model = { 0 };
    br_actor body = { 0 };
    br_camera camera = { 0 };
    br_matrix34 view, master;
    br_pixelmap screen = { 0 }, depth = { 0 }, shades = { 0 };
    br_uint_8 pixels[66][66], table[9][256];
    br_uint_16 distances[66][66];

    group.position = points;
    group.vertex_numbers = &face;
    group.nfaces = 1;
    group.nvertices = 3;
    prepared.groups = &group;
    prepared.ngroups = 1;
    model.prepared = &prepared;
    body.model = &model;
    body.t.type = BR_TRANSFORM_IDENTITY;

    // Look straight down at a surface one unit away with a 90 degree field of view.
    BrMatrix34RotateX(&view, BR_ANGLE_DEG(-90));
    view.m[3][1] = 1;
    camera.field_of_view = BR_ANGLE_DEG(90);
    camera.aspect = 1;
    camera.hither_z = .5f;
    camera.yon_z = 3;
    screen.width = screen.height = depth.width = depth.height = 64;
    screen.base_x = screen.base_y = depth.base_x = depth.base_y = 1;
    screen.row_bytes = sizeof(pixels[0]);
    depth.row_bytes = sizeof(distances[0]);
    screen.pixels = pixels;
    depth.pixels = distances;
    shades.pixels = table;
    shades.row_bytes = sizeof(table[0]);
    for (int i = 0; i < 9; ++i) {
        memset(table[i], i, sizeof(table[i]));
    }
    for (int y = 0; y < 66; ++y) {
        for (int x = 0; x < 66; ++x) {
            distances[y][x] = 39321;
        }
    }
    distances[35][40] = 0xffff; // Sky
    distances[36][40] = 1;      // Raised surface above the caster
    for (int high = 0; high <= 1; ++high) {
        memset(pixels, 0, sizeof(pixels));
        BrMatrix34Identity(&master);
        DrawVehicleShadow(&body, &master, &camera, &view, &screen, &depth, &shades, high);
        assert(pixels[37][40] > 0);
        assert(!pixels[35][40] && !pixels[36][40]);
        assert(!pixels[48][52]); // Inside the projected box, outside the triangle

        // Deforming the tip changes the footprint even with the same model bounds.
        assert(pixels[44][40] > 0);
        points[2].v[2] = 0;
        memset(pixels, 0, sizeof(pixels));
        DrawVehicleShadow(&body, &master, &camera, &view, &screen, &depth, &shades, high);
        assert(!pixels[44][40]);
        points[2].v[2] = .5f;

        memset(pixels, 255, sizeof(pixels));
        DrawVehicleShadow(&body, &master, &camera, &view, &screen, &depth, NULL, high);
        assert(pixels[37][40] == 0 && pixels[35][40] == 255);
        memset(pixels, 0, sizeof(pixels));
        for (int side = -1; side <= 1; side += 2) {
            BrMatrix34Translate(&master, .9f * side, 0, .9f * side);
            DrawVehicleShadow(&body, &master, &camera, &view, &screen, &depth, &shades, high);
            for (int i = 0; i < 66; ++i) {
                assert(!pixels[0][i] && !pixels[65][i] && !pixels[i][0] && !pixels[i][65]);
            }
        }
    }
    return 0;
}
