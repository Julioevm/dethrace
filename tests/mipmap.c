#ifdef NDEBUG
#undef NDEBUG
#endif
#include "mipmap.h"
#include "formats.h"
#include <assert.h>
#include <string.h>

void BR_CALLBACK _BrBeginHook(void) {
    struct br_device* BR_EXPORT BrDrv1SoftPrimBegin(char* arguments);
    struct br_device* BR_EXPORT BrDrv1SoftRendBegin(char* arguments);
    BrDevAddStatic(NULL, BrDrv1SoftPrimBegin, NULL);
    BrDevAddStatic(NULL, BrDrv1SoftRendBegin, NULL);
}

void BR_CALLBACK _BrEndHook(void) {
}

static int Animated(br_material* mat) {
    return mat != NULL;
}

static int Sample(br_actor* world, br_actor* camera, br_pixelmap* colour, br_pixelmap* depth) {
    BrPixelmapFill(colour, 0);
    BrPixelmapRectangleFill(depth, 0, 0, 128, 128, 0xffffffff);
    BrZbSceneRender(world, camera, colour, depth);
    return ((br_uint_8*)colour->pixels)[64 * colour->row_bytes + 63];
}

static void CheckTexture(int size) {
    br_actor* world = BrActorAllocate(BR_ACTOR_NONE, NULL);
    br_actor* camera = BrActorAdd(world, BrActorAllocate(BR_ACTOR_CAMERA, NULL));
    br_actor* track = BrActorAdd(world, BrActorAllocate(BR_ACTOR_MODEL, NULL));
    br_camera* data = camera->type_data;
    camera->t.type = BR_TRANSFORM_MATRIX34;
    data->type = BR_CAMERA_PERSPECTIVE_FOV;
    data->field_of_view = BrDegreeToAngle(90);
    data->hither_z = .1f;
    data->yon_z = 100;
    data->aspect = 1;
    br_pixelmap* colour = BrPixelmapAllocate(BR_PMT_INDEX_8, 128, 128, NULL, 0);
    br_pixelmap* depth = BrPixelmapMatch(colour, BR_PMMATCH_DEPTH_16);
    colour->origin_x = colour->origin_y = 64;
    depth->origin_x = depth->origin_y = 0;

    // Indices 1 and 2 are black and white. Their RGB average is index 99.
    br_uint_8 palette[256][4] = { { 0 } };
    memset(palette[2], 255, 3);
    memset(palette[99], 128, 3);
    br_pixelmap* map = BrPixelmapAllocate(BR_PMT_INDEX_8, size, size, NULL, 0);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            ((br_uint_8*)map->pixels)[y * map->row_bytes + x] = 1 + ((x + y) & 1);
        }
    }
    BrMapAdd(map);
    br_material* mat = BrMaterialAllocate(NULL);
    mat->colour_map = map;
    mat->flags = BR_MATF_PERSPECTIVE | BR_MATF_TWO_SIDED;
    BrMaterialAdd(mat);
    br_model* model = BrModelAllocate(NULL, 3, 1);
    BrVector3Set(&model->vertices[0].p, -1, -1, 0);
    BrVector3Set(&model->vertices[1].p, 1, -1, 0);
    BrVector3Set(&model->vertices[2].p, 0, 1, 0);
    BrVector2Set(&model->vertices[0].map, 0, 0);
    // Keep the same texel density so both textures switch at the same distances.
    float span = 64.f / size;
    BrVector2Set(&model->vertices[1].map, span, 0);
    BrVector2Set(&model->vertices[2].map, .5f * span, span);
    model->faces[0].vertices[0] = 0;
    model->faces[0].vertices[1] = 1;
    model->faces[0].vertices[2] = 2;
    model->faces[0].material = mat;
    track->model = BrModelAdd(model);
    struct v11group* group = ((struct v11model*)model->prepared)->groups;
    group->user = mat;
    PrepareTrackMipmaps(track, palette[0], NULL, 0);
    BrMatrix34Translate(&camera->t.t.mat, 0, 0, 1.5f);
    SelectTrackMipmaps(data, &camera->t.t.mat, 128);
    assert(group->stored == mat->stored);
    int near_pixel = Sample(world, camera, colour, depth);
    assert(near_pixel == 1 || near_pixel == 2);
    RestoreTrackMipmaps();
    BrMatrix34Translate(&camera->t.t.mat, 0, 0, 5);
    SelectTrackMipmaps(data, &camera->t.t.mat, 128);
    void* first = group->stored;
    assert(first && first != mat->stored);
    assert(Sample(world, camera, colour, depth) == 99);
    RestoreTrackMipmaps();
    assert(group->stored == mat->stored);
    assert(Sample(world, camera, colour, depth) != 99);
    SelectTrackMipmaps(data, &camera->t.t.mat, 512);
    assert(group->stored == mat->stored);
    RestoreTrackMipmaps();
    BrMatrix34Translate(&camera->t.t.mat, 0, 0, 20);
    SelectTrackMipmaps(data, &camera->t.t.mat, 128);
    assert(group->stored != first && group->stored != mat->stored);
    assert(Sample(world, camera, colour, depth) == 99);
    RestoreTrackMipmaps();

    PrepareTrackMipmaps(track, palette[0], NULL, 1);
    // At 8 pixels per texel the original sampler shows only black or white.
    // Bilinear sampling also produces grey pixels at the checkerboard edges.
    BrMatrix34Translate(&camera->t.t.mat, 0, 0, .25f);
    SelectTrackMipmaps(data, &camera->t.t.mat, 128);
    assert(group->stored != mat->stored);
    Sample(world, camera, colour, depth);
    int grey = 0, solid = 0;
    for (int y = 16; y < 112; ++y) {
        for (int x = 16; x < 112; ++x) {
            int pixel = ((br_uint_8*)colour->pixels)[y * colour->row_bytes + x];
            grey += pixel == 99;
            solid += pixel == 1 || pixel == 2;
        }
    }
    assert(grey > 0 && solid > 0);
    assert(grey + solid == 96 * 96);
    // Existing closer geometry must survive the filtered pass.
    BrPixelmapFill(colour, 17);
    BrPixelmapRectangleFill(depth, 0, 0, 128, 128, 1);
    BrZbSceneRender(world, camera, colour, depth);
    assert(((br_uint_8*)colour->pixels)[64 * colour->row_bytes + 63] == 17);
    RestoreTrackMipmaps();
    assert(group->stored == mat->stored);
    BrMatrix34Translate(&camera->t.t.mat, 0, 0, 5);
    SelectTrackMipmaps(data, &camera->t.t.mat, 128);
    assert(Sample(world, camera, colour, depth) == 99);
    RestoreTrackMipmaps();

    // Exercise a distant level after drawing the full-size texture.
    BrMatrix34Translate(&camera->t.t.mat, 0, 0, 80);
    SelectTrackMipmaps(data, &camera->t.t.mat, 128);
    assert(Sample(world, camera, colour, depth) == 99);
    RestoreTrackMipmaps();

    PrepareTrackMipmaps(track, palette[0], Animated, 1);
    SelectTrackMipmaps(data, &camera->t.t.mat, 128);
    assert(group->stored == mat->stored);
    ((br_uint_8*)map->pixels)[0] = 0;
    PrepareTrackMipmaps(track, palette[0], NULL, 1);
    SelectTrackMipmaps(data, &camera->t.t.mat, 128);
    assert(group->stored == mat->stored);
    FreeTrackMipmaps();
    BrActorFree(world);
    BrModelRemove(model);
    BrModelFree(model);
    BrMaterialRemove(mat);
    BrMaterialFree(mat);
    BrMapRemove(map);
    BrPixelmapFree(map);
    BrPixelmapFree(colour);
    BrPixelmapFree(depth);
}

int main(void) {
    BrBegin();
    BrZbBegin(BR_PMT_INDEX_8, BR_PMT_DEPTH_16);
    CheckTexture(64);
    CheckTexture(256);
    BrZbEnd();
    BrEnd();
    return 0;
}
