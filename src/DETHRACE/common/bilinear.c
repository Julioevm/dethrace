#include "bilinear.h"
#include "priminfo.h"
#include "pentprim/work.h"
#include "pentprim/match.h"
#include <math.h>

// BRender clips and projects the track triangles. Only replace the last
// (indexed, opaque, depth-tested) sampling stage of the software driver.
static struct prim_work buffers;
static const br_uint_8* colours;
static const br_uint_8* nearest;

static inline br_uint_8 Sample(const struct render_buffer* texture, float u, float v) {
    // Texel centres are at half-integers. All eligible maps wrap and have
    // power-of-two dimensions, including at the seam of negative UVs.
    u -= .5f;
    v -= .5f;
    int x = (int)floorf(u), y = (int)floorf(v);
    int mx = texture->width_p - 1, my = texture->height - 1;
    const br_uint_8* top = (const br_uint_8*)texture->base + (y & my) * texture->stride_b;
    const br_uint_8* bottom = (const br_uint_8*)texture->base + ((y + 1) & my) * texture->stride_b;
    int a = top[x & mx], b = top[(x + 1) & mx];
    int c = bottom[x & mx], d = bottom[(x + 1) & mx];
    if (a == b && a == c && a == d) {
        return a;
    }
    float tx = u - x, ty = v - y;
    int key = 0;
    for (int k = 2; k >= 0; --k) {
        float p = colours[4 * a + k], q = colours[4 * c + k];
        p += (colours[4 * b + k] - p) * tx;
        q += (colours[4 * d + k] - q) * tx;
        key = (key << 5) | ((int)(p + (q - p) * ty) >> 3);
    }
    return nearest[key];
}

typedef struct {
    float x, y, z, q, u, v;
} Vertex;

static Vertex Project(const brp_vertex* vertex) {
    const float* p = vertex->comp_f;
    float q = 1.f / p[C_W];
    // The driver's screen offsets include +0.5. Shift by one so that
    // integer scan coordinates correspond to the centres of output pixels.
    Vertex result = { p[C_SX] - 1.f, p[C_SY] - 1.f, p[C_SZ] + 32768.f,
        q, p[C_U] * q, p[C_V] * q };
    return result;
}

static inline float EdgeX(const Vertex* a, const Vertex* b, float y) {
    return a->x + (b->x - a->x) * ((y - a->y) / (b->y - a->y));
}

static void BR_ASM_CALL DrawTriangle(brp_block* block, brp_vertex* v0, brp_vertex* v1, brp_vertex* v2,
    br_uint_16* vertices, br_uint_16* edges, br_vector4* equation, struct temp_face* face) {
    (void)block;
    (void)vertices;
    (void)edges;
    (void)equation;
    (void)face;
    if (!buffers.depth.base || buffers.depth.type != BR_PMT_DEPTH_16
        || buffers.colour.type != BR_PMT_INDEX_8 || buffers.texture.type != BR_PMT_INDEX_8
        || buffers.depth.width_p < buffers.colour.width_p || buffers.depth.height < buffers.colour.height) {
        return;
    }
    Vertex a = Project(v0), b = Project(v1), c = Project(v2), tmp;
    if (b.y < a.y) {
        tmp = a;
        a = b;
        b = tmp;
    }
    if (c.y < b.y) {
        tmp = b;
        b = c;
        c = tmp;
    }
    if (b.y < a.y) {
        tmp = a;
        a = b;
        b = tmp;
    }
    float bx = b.x - a.x, by = b.y - a.y, cx = c.x - a.x, cy = c.y - a.y;
    float area = bx * cy - cx * by;
    if (!(fabsf(area) > 1.e-6f)) {
        return;
    }
    // Interpolate depth, reciprocal W and UV/W across the scanline.
    float db = cy / area, dc = -by / area;
    float dz = db * (b.z - a.z) + dc * (c.z - a.z);
    float dq = db * (b.q - a.q) + dc * (c.q - a.q);
    float du = db * (b.u - a.u) + dc * (c.u - a.u);
    float dv = db * (b.v - a.v) + dc * (c.v - a.v);
    int top = (int)ceilf(fmaxf(0, a.y));
    int bottom = (int)ceilf(fminf(buffers.colour.height, c.y));
    for (int y = top; y < bottom; ++y) {
        float x0 = EdgeX(&a, &c, y);
        float x1 = y < b.y ? EdgeX(&a, &b, y) : EdgeX(&b, &c, y);
        int start = (int)ceilf(fmaxf(0, fminf(x0, x1)));
        int end = (int)ceilf(fminf(buffers.colour.width_p, fmaxf(x0, x1)));
        br_uint_8* row = (br_uint_8*)buffers.colour.base + y * buffers.colour.stride_b;
        br_uint_16* depth = (br_uint_16*)((br_uint_8*)buffers.depth.base + y * buffers.depth.stride_b);
        float wb = ((start - a.x) * cy - (y - a.y) * cx) / area;
        float wc = ((y - a.y) * bx - (start - a.x) * by) / area;
        float z_start = a.z + wb * (b.z - a.z) + wc * (c.z - a.z);
        float q = a.q + wb * (b.q - a.q) + wc * (c.q - a.q);
        float u = a.u + wb * (b.u - a.u) + wc * (c.u - a.u);
        float v = a.v + wb * (b.v - a.v) + wc * (c.v - a.v);
        for (int x = start; x < end; ++x, q += dq, u += du, v += dv) {
            // Avoid accumulating rounding error in 16-bit depth across wide roads.
            float z = z_start + (x - start) * dz;
            if (z >= 0 && z < depth[x] && q > 0) {
                float w = 1.f / q;
                row[x] = Sample(&buffers.texture, u * w, v * w);
                depth[x] = (br_uint_16)z;
            }
        }
    }
}

br_token_value* BilinearPrimitive(const br_uint_8* palette, const br_uint_8* rgb555) {
    static struct local_block primitive;
    static br_token_value tokens[2];
    colours = palette;
    nearest = rgb555;
    primitive.p.render = DrawTriangle;
    primitive.p.identifier = "Bilinear indexed track";
    primitive.p.type = BRT_TRIANGLE;
    primitive.p.vertex_components = CM_SX | CM_SY | CM_SZ | CM_U | CM_V | CM_W;
    primitive.p.convert_mask_f = (1 << C_SX) | (1 << C_SY) | (1 << C_SZ) | (1 << C_U) | (1 << C_V) | (1 << C_W);
    primitive.texture_type = BR_PMT_INDEX_8;
    primitive.work = &buffers;
    tokens[0].t = BRT_PRIMITIVE_BLOCK_P;
    tokens[0].v.p = &primitive;
    return tokens;
}
