#include "shadow.h"
#include "formats.h"
#include <float.h>
#include <math.h>

// In light space a ray travels straight down, keeping X and Z constant.
// Share the height buffer across cars in the serial software rendering pass.
#define MAP_SIZE 192
#define MAX_DROP 1.0f
static float heights[MAP_SIZE][MAP_SIZE];

static void RasterTriangle(br_vector3* a, br_vector3* b, br_vector3* c, int size) {
    br_vector3* temp;
    if (a->v[2] > b->v[2]) {
        temp = a;
        a = b;
        b = temp;
    }
    if (b->v[2] > c->v[2]) {
        temp = b;
        b = c;
        c = temp;
    }
    if (a->v[2] > b->v[2]) {
        temp = a;
        a = b;
        b = temp;
    }
    // Intersect each scanline with the long edge and one of the short edges.
    for (int z = (int)ceilf(a->v[2]); z < c->v[2] && z < size; ++z) {
        br_vector3* p = z < b->v[2] ? a : b;
        br_vector3* q = z < b->v[2] ? b : c;
        float t = (z - a->v[2]) / (c->v[2] - a->v[2]);
        float s = (z - p->v[2]) / (q->v[2] - p->v[2]);
        float x0 = a->v[0] + t * (c->v[0] - a->v[0]);
        float x1 = p->v[0] + s * (q->v[0] - p->v[0]);
        float y0 = a->v[1] + t * (c->v[1] - a->v[1]);
        float y1 = p->v[1] + s * (q->v[1] - p->v[1]);
        if (z < 0 || x0 == x1) {
            continue;
        }
        float slope = (y1 - y0) / (x1 - x0);
        int start = (int)ceilf(fminf(x0, x1));
        int end = (int)fminf(fmaxf(x0, x1), size - 1);
        for (int x = start < 0 ? 0 : start; x <= end; ++x) {
            float y = y0 + (x - x0) * slope;
            if (y > heights[z][x]) {
                heights[z][x] = y;
            }
        }
    }
}

// Measure the current mesh first, then rasterize it with the fitted transform.
// Prepared vertices already include the model pivot and damage deformation.
static void ProjectActor(br_actor* actor, br_matrix34* parent, br_bounds* bounds, int size) {
    br_matrix34 local, transform;
    BrTransformToMatrix34(&local, &actor->t);
    BrMatrix34Mul(&transform, &local, parent);
    struct v11model* mesh = actor->model ? actor->model->prepared : NULL;
    for (int i = 0; mesh && i < mesh->ngroups; ++i) {
        struct v11group* group = &mesh->groups[i];
        if (bounds) {
            for (int j = 0; j < group->nvertices; ++j) {
                br_vector3 point;
                BrMatrix34ApplyP(&point, &group->position[j], &transform);
                for (int k = 0; k < 3; ++k) {
                    if (point.v[k] < bounds->min.v[k]) {
                        bounds->min.v[k] = point.v[k];
                    }
                    if (point.v[k] > bounds->max.v[k]) {
                        bounds->max.v[k] = point.v[k];
                    }
                }
            }
        } else {
            for (int j = 0; j < group->nfaces; ++j) {
                br_vector3 triangle[3];
                for (int k = 0; k < 3; ++k) {
                    int vertex = group->vertex_numbers[j].v[k];
                    BrMatrix34ApplyP(&triangle[k], &group->position[vertex], &transform);
                }
                RasterTriangle(&triangle[0], &triangle[1], &triangle[2], size);
            }
        }
    }
    for (br_actor* child = actor->children; child; child = child->next) {
        if (child->render_style != BR_RSTYLE_NONE) {
            ProjectActor(child, &transform, bounds, size);
        }
    }
}

static float SampleShadow(float u, float v, float y) {
    int x = (int)u;
    int z = (int)v;
    float a = heights[z][x] > y;
    float b = heights[z][x + 1] > y;
    float c = heights[z + 1][x] > y;
    float d = heights[z + 1][x + 1] > y;
    float top = a + (b - a) * (u - x);
    float bottom = c + (d - c) * (u - x);
    return top + (bottom - top) * (v - z);
}

void DrawVehicleShadow(br_actor* body, br_matrix34* master_to_world, br_camera* camera,
    br_matrix34* camera_to_world, br_pixelmap* screen, br_pixelmap* depth,
    br_pixelmap* shades, int high_quality) {
    int size = high_quality ? MAP_SIZE : MAP_SIZE / 2;
    br_matrix34 light, master_to_light, view_to_light, light_to_view;
    br_matrix4 projection;
    br_bounds bounds;
    BrMatrix34Identity(&light);
    light.m[1][0] = 1.15f;
    light.m[1][2] = 0.65f;
    BrMatrix34Mul(&master_to_light, master_to_world, &light);
    BrVector3Set(&bounds.min, FLT_MAX, FLT_MAX, FLT_MAX);
    BrVector3Set(&bounds.max, -FLT_MAX, -FLT_MAX, -FLT_MAX);
    ProjectActor(body, &master_to_light, &bounds, size);
    float span = fmaxf(bounds.max.v[0] - bounds.min.v[0], bounds.max.v[2] - bounds.min.v[2]);
    if (!(span > 0.0001f)) {
        return;
    }
    // Leave an empty border for filtered samples.
    float scale = (size - 9) / span;
    BrMatrix34PostTranslate(&light, -bounds.min.v[0], 0, -bounds.min.v[2]);
    BrMatrix34PostScale(&light, scale, 1, scale);
    BrMatrix34PostTranslate(&light, 4, 0, 4);
    BrMatrix34Mul(&view_to_light, camera_to_world, &light);
    if (!BrMatrix34Inverse(&light_to_view, &view_to_light)) {
        return;
    }
    BrMatrix4Perspective(&projection, camera->field_of_view, camera->aspect, -camera->hither_z, -camera->yon_z);
    float cx = screen->width * .5f;
    float cy = screen->height * .5f;
    float fx = cx * projection.m[0][0];
    float fy = cy * projection.m[1][1];

    // Restrict depth reconstruction to the projected shadow volume.
    float left = screen->width, right = 0, top = screen->height, bottom = 0;
    float nearest = camera->yon_z, farthest = camera->hither_z;
    for (int i = 0; i < 8; ++i) {
        br_vector3 corner, view;
        BrVector3Set(&corner, (i & 1) ? size : 0,
            (i & 2) ? bounds.max.v[1] : bounds.min.v[1] - MAX_DROP, (i & 4) ? size : 0);
        BrMatrix34ApplyP(&view, &corner, &light_to_view);
        float distance = fmaxf(-view.v[2], camera->hither_z);
        nearest = fminf(nearest, distance);
        farthest = fmaxf(farthest, distance);
        float x = cx + fx * view.v[0] / distance;
        float y = cy - fy * view.v[1] / distance;
        left = fminf(left, x);
        right = fmaxf(right, x);
        top = fminf(top, y);
        bottom = fmaxf(bottom, y);
    }
    left = fmaxf(0, left);
    top = fmaxf(0, top);
    right = fminf(screen->width, right);
    bottom = fminf(screen->height, bottom);
    if (left >= right || top >= bottom || farthest <= camera->hither_z || nearest >= camera->yon_z) {
        return;
    }
    for (int z = 0; z < size; ++z) {
        for (int x = 0; x < size; ++x) {
            heights[z][x] = -FLT_MAX;
        }
    }
    BrMatrix34Mul(&master_to_light, master_to_world, &light);
    ProjectActor(body, &master_to_light, NULL, size);

    // Invert BRender's unsigned depth mapping (32768 - 32767 * clip_z / w).
    float numerator = projection.m[3][2] * 32767.f;
    float offset = 32768.f + projection.m[2][2] * 32767.f;
    int min_depth = (int)(offset - numerator / nearest);
    int max_depth = (int)fminf(65534, offset - numerator / farthest + 1);
    // Rays across a scanline differ only in their horizontal component.
    br_vector3 step, ray;
    for (int k = 0; k < 3; ++k) {
        step.v[k] = view_to_light.m[0][k] / fx;
    }
    for (int row = (int)top; row < bottom; ++row) {
        br_uint_8* colour = (br_uint_8*)screen->pixels + (screen->base_y + row) * screen->row_bytes + screen->base_x;
        br_uint_16* depths = (br_uint_16*)((br_uint_8*)depth->pixels + (depth->base_y + row) * depth->row_bytes) + depth->base_x;
        float dy = (cy - row - .5f) / fy;
        for (int k = 0; k < 3; ++k) {
            ray.v[k] = dy * view_to_light.m[1][k] - view_to_light.m[2][k];
        }
        for (int x = (int)left; x < right; ++x) {
            if (depths[x] < min_depth || depths[x] > max_depth) {
                continue;
            }
            float distance = numerator / (offset - depths[x]);
            float dx = x + .5f - cx;
            float u = view_to_light.m[3][0] + distance * (ray.v[0] + dx * step.v[0]);
            float v = view_to_light.m[3][2] + distance * (ray.v[2] + dx * step.v[2]);
            if (!(u >= 1 && v >= 1 && u < size - 2 && v < size - 2)) {
                continue;
            }
            float y = view_to_light.m[3][1] + distance * (ray.v[1] + dx * step.v[1]);
            if (y > bounds.max.v[1] || y <= bounds.min.v[1] - MAX_DROP) {
                continue;
            }
            if (!shades) {
                if (heights[(int)(v + .5f)][(int)(u + .5f)] > y) {
                    colour[x] = 0;
                }
                continue;
            }
            float coverage;
            if (high_quality) {
                coverage = .25f * (SampleShadow(u - .8f, v - .5f, y) + SampleShadow(u + .8f, v + .5f, y)
                    + SampleShadow(u - .5f, v + .8f, y) + SampleShadow(u + .5f, v - .8f, y));
            } else {
                coverage = SampleShadow(u, v, y);
            }
            float drop = fmaxf(0, bounds.min.v[1] - y);
            int shade = (int)(coverage * (1 - drop / MAX_DROP) * 6 + .5f);
            if (shade > 0) {
                colour[x] = ((br_uint_8*)shades->pixels)[shade * shades->row_bytes + colour[x]];
            }
        }
    }
}
