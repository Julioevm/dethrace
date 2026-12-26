#include "mipmap.h"
#include "bilinear.h"
#include "brddi.h"
#include "formats.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define MAX_LEVELS 7

typedef struct MipChain {
    struct MipChain* next;
    br_material* source;
    br_pixelmap* original;
    br_material* levels[MAX_LEVELS + 1];
    int count;
} MipChain;

typedef struct MipGroup {
    struct MipGroup* next;
    struct v11group* group;
    MipChain* chain;
    br_bounds bounds;
    float density_squared;
    int level;
    void* saved;
} MipGroup;

static MipChain* chains;
static MipGroup* groups;
static br_token_value* bilinear_tokens;

// Cache exact RGB matches during track loading. Index zero is the colour key.
static br_uint_32 matches[32768];

static int MatchColour(const br_uint_8* palette, int b, int g, int r) {
    unsigned int rgb = (r << 16) | (g << 8) | b;
    unsigned int slot = ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3);
    if (matches[slot] && (matches[slot] >> 8) == rgb) {
        return matches[slot] & 255;
    }
    int best = 1, error = 3 * 256 * 256;
    for (int i = 1; i < 256; ++i) {
        int db = b - palette[i * 4], dg = g - palette[i * 4 + 1], dr = r - palette[i * 4 + 2];
        int d = db * db + dg * dg + dr * dr;
        if (d < error) {
            best = i;
            error = d;
        }
    }
    matches[slot] = (rgb << 8) | best;
    return best;
}

static const br_uint_8* TextureRow(const br_pixelmap* map, int y) {
    return (const br_uint_8*)map->pixels + (map->base_y + y) * map->row_bytes + map->base_x;
}

static int Eligible(br_material* mat) {
    br_pixelmap* map = mat->colour_map;
    if (!map || !map->pixels || map->type != BR_PMT_INDEX_8 || map->width != map->height
        || map->width < 32 || map->width > 512 || (map->width & (map->width - 1))
        || mat->index_blend || mat->screendoor || mat->opacity != 255
        || (mat->flags & (BR_MATF_ENVIRONMENT_I | BR_MATF_ENVIRONMENT_L | BR_MATF_QUAD_MAPPING))) {
        return 0;
    }
    for (int y = 0; y < map->height; ++y) {
        if (memchr(TextureRow(map, y), 0, map->width)) {
            return 0;
        }
    }
    return 1;
}

// BRender's unlit 128x128 perspective path (TriangleRender_ZPT_I8_D16_128)
// calls BrAbort. Keep the 128-level detail by repeating each texel 2x2 in
// a supported 256x256 map. Sub-32 levels likewise use the 32x32 rasterizer.
static br_pixelmap* Downsample(br_pixelmap* src, int size, const br_uint_8* palette, int bilinear) {
    // The custom sampler supports native level sizes and needs the actual texel spacing.
    int width = size;
    if (!bilinear) {
        width = size == 128 ? 256 : size < 32 ? 32 : size;
    }
    int repeat = width / size;
    int step = src->width / (size * 2);
    br_pixelmap* dst = BrPixelmapAllocate(BR_PMT_INDEX_8, width, width, NULL, 0);
    for (int y = 0; y < size; ++y) {
        const br_uint_8* a = TextureRow(src, 2 * y * step);
        const br_uint_8* b = TextureRow(src, (2 * y + 1) * step);
        br_uint_8* row = (br_uint_8*)dst->pixels + y * repeat * dst->row_bytes;
        for (int x = 0; x < size; ++x) {
            int u = x * 2 * step;
            int p = a[u], q = a[u + step], s = b[u], t = b[u + step];
            int colour = p;
            if (p != q || p != s || p != t) {
                int rgb[3];
                for (int k = 0; k < 3; ++k) {
                    rgb[k] = (palette[4 * p + k] + palette[4 * q + k]
                        + palette[4 * s + k] + palette[4 * t + k] + 2) / 4;
                }
                colour = MatchColour(palette, rgb[0], rgb[1], rgb[2]);
            }
            memset(row + x * repeat, colour, repeat);
        }
        for (int i = 1; i < repeat; ++i) {
            memcpy(row + i * dst->row_bytes, row, width);
        }
    }
    return dst;
}

static br_material* MakeLevel(br_material* source, br_pixelmap* map, br_token_value* filter) {
    br_material* level = BrMaterialAllocate(NULL);
    *level = *source;
    level->identifier = NULL;
    level->stored = NULL;
    level->colour_map = map;
    if (filter) {
        level->extra_prim = filter;
    }
    BrMaterialAdd(level);
    return level;
}

static MipChain* FindChain(br_material* mat, const br_uint_8* palette, int (*is_animated)(br_material*)) {
    for (MipChain* chain = chains; chain; chain = chain->next) {
        if (chain->source == mat) {
            return chain;
        }
    }
    MipChain* chain = calloc(1, sizeof(*chain));
    if (!chain) {
        return NULL;
    }
    chain->next = chains;
    chains = chain;
    chain->source = mat;
    chain->original = mat->colour_map;
    if ((is_animated && is_animated(mat)) || !Eligible(mat)) {
        return chain;
    }
    br_pixelmap* src = chain->original;
    // Leave specialised shading and blending to the stock primitives.
    int shaded = mat->flags & (BR_MATF_LIGHT | BR_MATF_PRELIT | BR_MATF_DECAL);
    br_token_value* filter = shaded || mat->extra_prim || mat->index_fog ? NULL : bilinear_tokens;
    if (filter) {
        chain->levels[0] = MakeLevel(mat, src, filter);
    }
    for (int size = src->width / 2; size >= 4 && chain->count < MAX_LEVELS; size /= 2) {
        src = Downsample(src, size, palette, filter != NULL);
        BrMapAdd(src);
        chain->levels[++chain->count] = MakeLevel(mat, src, filter);
    }
    return chain;
}

static void PrepareGroup(struct v11group* group, MipChain* chain, br_matrix34* transform) {
    // Estimate texels per world unit from the total UV and surface areas.
    // Use the nearest point of the group's box so nearby road stays sharp.
    float area = 0, uv_area = 0;
    br_bounds bounds;
    BrVector3Set(&bounds.min, FLT_MAX, FLT_MAX, FLT_MAX);
    BrVector3Set(&bounds.max, -FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (int i = 0; i < group->nfaces; ++i) {
        br_vector3 p[3], a, b, normal;
        br_vector2 uv[3];
        for (int j = 0; j < 3; ++j) {
            int index = group->vertex_numbers[i].v[j];
            BrMatrix34ApplyP(&p[j], &group->position[index], transform);
            BrMatrix23ApplyP(&uv[j], &group->map[index], &chain->source->map_transform);
            for (int k = 0; k < 3; ++k) {
                bounds.min.v[k] = fminf(bounds.min.v[k], p[j].v[k]);
                bounds.max.v[k] = fmaxf(bounds.max.v[k], p[j].v[k]);
            }
        }
        BrVector3Sub(&a, &p[1], &p[0]);
        BrVector3Sub(&b, &p[2], &p[0]);
        BrVector3Cross(&normal, &a, &b);
        area += BrVector3Length(&normal);
        uv_area += fabsf((uv[1].v[0] - uv[0].v[0]) * (uv[2].v[1] - uv[0].v[1])
            - (uv[2].v[0] - uv[0].v[0]) * (uv[1].v[1] - uv[0].v[1]));
    }
    if (!(area > 0 && uv_area > 0)) {
        return;
    }
    MipGroup* entry = calloc(1, sizeof(*entry));
    if (entry) {
        entry->group = group;
        entry->chain = chain;
        entry->bounds = bounds;
        entry->density_squared = uv_area * chain->original->width * chain->original->height / area;
        entry->next = groups;
        groups = entry;
    }
}

static void PrepareActor(br_actor* actor, br_matrix34* parent, const br_uint_8* palette, int (*is_animated)(br_material*)) {
    // Movable props and camera-facing sprites do not have static track bounds.
    if (actor->identifier && (actor->identifier[0] == '&' || actor->identifier[0] == '%')) {
        return;
    }
    br_matrix34 local, transform;
    BrTransformToMatrix34(&local, &actor->t);
    BrMatrix34Mul(&transform, &local, parent);
    struct v11model* model = actor->model ? actor->model->prepared : NULL;
    for (int i = 0; model && i < model->ngroups; ++i) {
        struct v11group* group = &model->groups[i];
        br_material* mat = group->user;
        if (mat && group->stored && group->stored == mat->stored && group->map) {
            MipChain* chain = FindChain(mat, palette, is_animated);
            if (chain && chain->count) {
                PrepareGroup(group, chain, &transform);
            }
        }
    }
    for (br_actor* child = actor->children; child; child = child->next) {
        PrepareActor(child, &transform, palette, is_animated);
    }
}

void PrepareTrackMipmaps(br_actor* track, const br_uint_8* palette, int (*is_animated)(br_material*), int bilinear) {
    br_matrix34 identity;
    FreeTrackMipmaps();
    memset(matches, 0, sizeof(matches));
    bilinear_tokens = NULL;
    if (bilinear) {
        static br_uint_8 rgb555[32768];
        for (int i = 0; i < 32768; ++i) {
            rgb555[i] = MatchColour(palette, (i & 31) * 8 + 4, ((i >> 5) & 31) * 8 + 4, (i >> 10) * 8 + 4);
        }
        bilinear_tokens = BilinearPrimitive(palette, rgb555);
    }
    BrMatrix34Identity(&identity);
    PrepareActor(track, &identity, palette, is_animated);
}

void SelectTrackMipmaps(br_camera* camera, const br_matrix34* camera_to_world, int height) {
    br_matrix4 projection;
    BrMatrix4Perspective(&projection, camera->field_of_view, camera->aspect, -camera->hither_z, -camera->yon_z);
    float focal = .5f * height * projection.m[1][1];
    for (MipGroup* entry = groups; entry; entry = entry->next) {
        MipChain* chain = entry->chain;
        if (chain->source->colour_map != chain->original || entry->group->stored != chain->source->stored) {
            continue;
        }
        float distance_squared = 0;
        for (int k = 0; k < 3; ++k) {
            float x = camera_to_world->m[3][k];
            float delta = fmaxf(0, fmaxf(entry->bounds.min.v[k] - x, x - entry->bounds.max.v[k]));
            distance_squared += delta * delta;
        }
        // Hysteresis around each power-of-two boundary prevents level chatter.
        float ratio = distance_squared * entry->density_squared / (focal * focal);
        while (entry->level < chain->count && ratio > 3.f * (1 << (2 * entry->level))) {
            ++entry->level;
        }
        while (entry->level > 0 && ratio < .5f * (1 << (2 * entry->level))) {
            --entry->level;
        }
        if (chain->levels[entry->level]) {
            entry->saved = entry->group->stored;
            entry->group->stored = chain->levels[entry->level]->stored;
        }
    }
}

void RestoreTrackMipmaps(void) {
    // The software driver's stateDefault does not reset custom_block.
    // Avoid leaking the track sampler into subsequently created materials.
    if (bilinear_tokens) {
        br_value clear;
        clear.p = NULL;
        br_renderer* renderer = BrV1dbRendererQuery();
        RendererPartSet(renderer, BRT_PRIMITIVE, 0, BRT_PRIMITIVE_BLOCK_P, clear);
    }
    for (MipGroup* entry = groups; entry; entry = entry->next) {
        if (entry->saved) {
            entry->group->stored = entry->saved;
            entry->saved = NULL;
        }
    }
}

void FreeTrackMipmaps(void) {
    bilinear_tokens = NULL;
    while (groups) {
        MipGroup* entry = groups;
        groups = entry->next;
        free(entry);
    }
    while (chains) {
        MipChain* chain = chains;
        chains = chain->next;
        if (chain->levels[0]) {
            BrMaterialRemove(chain->levels[0]);
            BrMaterialFree(chain->levels[0]);
        }
        for (int i = 1; i <= chain->count; ++i) {
            br_material* level = chain->levels[i];
            br_pixelmap* map = level->colour_map;
            BrMaterialRemove(level);
            BrMaterialFree(level);
            BrMapRemove(map);
            BrPixelmapFree(map);
        }
        free(chain);
    }
}
