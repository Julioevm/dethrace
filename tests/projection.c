// Render BRender's default cube without game assets. Link with the software
// renderer, primitive library and BRender core using the game's build flags.
#include "brender.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

void BR_CALLBACK _BrBeginHook(void) {
    struct br_device* BR_EXPORT BrDrv1SoftPrimBegin(char* arguments);
    struct br_device* BR_EXPORT BrDrv1SoftRendBegin(char* arguments);
    BrDevAddStatic(NULL, BrDrv1SoftPrimBegin, NULL);
    BrDevAddStatic(NULL, BrDrv1SoftRendBegin, NULL);
}

void BR_CALLBACK _BrEndHook(void) {
}

static int render_cube(br_actor* world, br_actor* camera, int width, int height) {
    br_pixelmap* colour = BrPixelmapAllocate(BR_PMT_INDEX_8, width, height, NULL, 0);
    br_pixelmap* depth = BrPixelmapMatch(colour, BR_PMMATCH_DEPTH_16);
    int left = width, right = 0, top = height, bottom = 0;

    ((br_camera*)camera->type_data)->aspect = (float)width / height;
    colour->origin_x = width / 2;
    colour->origin_y = height / 2;
    depth->origin_x = depth->origin_y = 0;
    BrPixelmapFill(colour, 123);
    BrPixelmapRectangleFill(depth, 0, 0, width, height, 0xffffffff);
    BrZbSceneRender(world, camera, colour, depth);
    for (int y = 0; y < height; ++y) {
        unsigned char* row = (unsigned char*)colour->pixels + y * colour->row_bytes;
        for (int x = 0; x < width; ++x) {
            if (row[x] != 123) {
                if (x < left) left = x;
                if (x > right) right = x;
                if (y < top) top = y;
                if (y > bottom) bottom = y;
            }
        }
    }
    printf("%dx%d cube %dx%d\n", width, height, right - left + 1, bottom - top + 1);
    assert(right > left && abs((right - left) - (bottom - top)) <= 2);
    BrPixelmapFree(colour);
    BrPixelmapFree(depth);
    return bottom - top + 1;
}

int main(void) {
    BrBegin();
    BrZbBegin(BR_PMT_INDEX_8, BR_PMT_DEPTH_16);
    br_actor* world = BrActorAllocate(BR_ACTOR_NONE, NULL);
    br_actor* camera = BrActorAdd(world, BrActorAllocate(BR_ACTOR_CAMERA, NULL));
    br_camera* data = camera->type_data;
    camera->t.type = BR_TRANSFORM_MATRIX34;
    BrMatrix34Translate(&camera->t.t.mat, 0, 0, 6);
    data->type = BR_CAMERA_PERSPECTIVE_FOV;
    data->field_of_view = BrDegreeToAngle(60);
    data->hither_z = .1f;
    data->yon_z = 300;
    BrActorAdd(world, BrActorAllocate(BR_ACTOR_MODEL, NULL));
    int baseline = render_cube(world, camera, 960, 720);
    int wide = render_cube(world, camera, 1280, 720);
    int ultrawide = render_cube(world, camera, 1680, 720);
    assert(baseline == wide && wide == ultrawide);
    render_cube(world, camera, 1920, 1080);
    render_cube(world, camera, 3440, 1440);
    render_cube(world, camera, 3840, 2160);
    BrZbEnd();
    BrEnd();
    return 0;
}
