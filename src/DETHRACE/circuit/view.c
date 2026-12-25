#include "view.h"
#include "constants.h"
#include "globvars.h"
#include "globvrkm.h"
#include "harness/config.h"
#include "traffic.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

// Flat-shaded, depth-buffered triangles. All geometry, including the car,
// is generated locally. SDL supplies the window, presentation and bitmap text.
enum { W = 800,
    H = 450 };
static SDL_Window* window;
static SDL_Renderer* renderer;
static SDL_Texture* screen;
static Uint32 pixels[H][W];
static float depth[H][W];
static float eyeX, eyeY, eyeZ, sn, cs;
static const tCar_spec* car;
static const Uint32 paint[] = { 0xffb02c, 0x33bfff, 0xff4a61, 0xb38bff, 0xa4e950, 0x31e1bf, 0xff78c1, 0xf4f3df };

typedef struct {
    float x, y, z;
} Vertex;

static Vertex V(float x, float y, float z) {
    Vertex p = { x, y, z };
    return p;
}

static Vertex Camera(Vertex p) {
    float dx = p.x - eyeX, dy = p.y - eyeY, dz = p.z - eyeZ;
    float along = dx * sn - dz * cs;
    return V(dx * cs + dz * sn, dy * .978f + along * .208f, along * .978f - dy * .208f);
}

static Vertex Project(Vertex p) {
    float iz = 1.f / p.z;
    return V(W / 2 + 460 * p.x * iz, H / 2 - 460 * p.y * iz, iz);
}

static Vertex Mix(Vertex a, Vertex b, float t) {
    return V(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t);
}

static void Triangle(Vertex a, Vertex b, Vertex c, Uint32 color) {
    Vertex tmp;
    if (b.y < a.y) {
        tmp = b;
        b = a;
        a = tmp;
    }
    if (c.y < a.y) {
        tmp = c;
        c = a;
        a = tmp;
    }
    if (c.y < b.y) {
        tmp = b;
        b = c;
        c = tmp;
    }
    int start = (int)ceilf(fmaxf(0, a.y));
    int end = (int)ceilf(fminf(H, c.y));
    for (int y = start; y < end; y++) {
        Vertex l = Mix(a, c, (y - a.y) / (c.y - a.y));
        Vertex r = y < b.y ? Mix(a, b, (y - a.y) / (b.y - a.y)) : Mix(b, c, (y - b.y) / (c.y - b.y));
        if (l.x > r.x) {
            tmp = l;
            l = r;
            r = tmp;
        }
        int x = (int)ceilf(fmaxf(0, l.x));
        int stop = (int)ceilf(fminf(W, r.x));
        if (x >= stop)
            continue;
        float dz = (r.z - l.z) / (r.x - l.x);
        float z = l.z + (x - l.x) * dz;
        for (; x < stop; x++, z += dz) {
            if (z > depth[y][x]) {
                depth[y][x] = z;
                pixels[y][x] = color;
            }
        }
    }
}

static void Face(Vertex a, Vertex b, Vertex c, Vertex d, Uint32 color) {
    const float near = .4f;
    Vertex points[] = { Camera(a), Camera(b), Camera(c), Camera(d) };
    Vertex clipped[6];
    int n = 0;
    for (int i = 0; i < 4; i++) {
        Vertex p = points[i], q = points[(i + 1) % 4];
        if (p.z >= near)
            clipped[n++] = Project(p);
        if ((q.z >= near) != (p.z >= near)) {
            clipped[n++] = Project(Mix(p, q, (near - p.z) / (q.z - p.z)));
        }
    }
    for (int i = 2; i < n; i++)
        Triangle(clipped[0], clipped[i - 1], clipped[i], color);
}

static Vertex Body(float x, float y, float z) {
    const br_matrix34* m = &car->car_master_actor->t.t.mat;
    float p[3];
    for (int i = 0; i < 3; i++) {
        p[i] = m->m[3][i] * WORLD_SCALE + x * m->m[0][i] + y * m->m[1][i] + z * m->m[2][i];
    }
    return V(p[0], p[1], p[2]);
}

static void Box(float x, float y, float z, float w, float h, float l, Uint32 top, Uint32 side, Uint32 rear) {
    Vertex p[8];
    for (int i = 0; i < 8; i++) {
        p[i] = Body(x + (i & 1 ? w : -w), y + (i & 2 ? h : 0), z + (i & 4 ? l : -l));
    }
    Face(p[0], p[1], p[3], p[2], side);
    Face(p[4], p[5], p[7], p[6], rear);
    Face(p[0], p[4], p[6], p[2], side);
    Face(p[1], p[5], p[7], p[3], side);
    Face(p[2], p[3], p[7], p[6], top);
    Face(p[0], p[1], p[5], p[4], 0x141a29);
}

static void DrawCar(void) {
    Uint32 body = paint[car->index], side = (body >> 1) & 0x7f7f7f;
    Box(0, .23f, 0, .94f, .58f, 2.12f, body, side, car->index ? body : 0xec6819);
    Box(0, .19f, 0, .96f, .15f, 2.16f, 0x384051, 0x192132, 0x22283b);
    Box(0, .81f, -.06f, .78f, .5f, .97f, body, 0x224357, 0x142a43);
    Face(Body(-.78f, 1.31f, .91f), Body(.78f, 1.31f, .91f),
        Body(.81f, .81f, 1.44f), Body(-.81f, .81f, 1.44f), 0x294962);
    Box(0, .46f, 2.12f, .88f, .24f, .03f, 0x303144, 0x161e2d, 0x161e2d);
    Box(0, .38f, 2.16f, .19f, .12f, .01f, 0xf0edde, 0xf0edde, 0xf0edde);
    for (int s = -1; s <= 1; s += 2) {
        Box(s * .57f, .51f, -2.14f, .22f, .14f, .025f, 0xffedcd, 0xffedcd, 0xffedcd);
        Uint32 light = car->keys.dec || car->keys.brake ? 0xffe6bd : 0xff3345;
        Box(s * .57f, .51f, 2.16f, .24f, .14f, .02f, 0xfb5450, 0x991926, light);
        Box(s * .68f, .8f, 1.9f, .04f, .19f, .09f, 0x20283b, 0x20283b, 0x20283b);
        Box(s * .16f, 1.31f, -.06f, .1f, .01f, .97f, 0x1e2b40, 0x1e2b40, 0x1e2b40);
    }
    Box(0, .99f, 1.9f, 1.02f, .065f, .14f, 0x303649, 0x111921, 0x111921);
    for (int i = 0; i < 4; i++) {
        Box(car->wpos[i].v[0], car->ride_height - car->oldd[i], car->wpos[i].v[2],
            .18f, .64f, .33f, 0x303440, 0x131926, 0x121825);
    }
}

static void RoadMark(float x, float z, float w, float l, Uint32 color) {
    Face(V(x, .018f, z), V(x + w, .018f, z), V(x + w, .018f, z + l), V(x, .018f, z + l), color);
}

// A row of alternating pine silhouettes gives a sense of speed beside the straights.
static void Pine(float x, float z, float size) {
    float w = size * .29f, y = size * .18f;
    Vertex top = V(x, size, z);
    Face(V(x - .22f, 0, z), V(x + .22f, 0, z), V(x + .22f, y, z), V(x - .22f, y, z), 0x4d4540);
    Vertex p[] = { V(x - w, y, z), V(x, y, z + w), V(x + w, y, z), V(x, y, z - w) };
    Uint32 colors[] = { 0x317568, 0x215561, 0x1b4a57, 0x39836b };
    for (int j = 0; j < 4; j++)
        Face(p[j], p[(j + 1) % 4], top, top, colors[j]);
}

static void Scenery(void) {
    RoadMark(-34, -90, 68, 180, 0x78a577);
    for (int side = -1; side <= 1; side += 2) {
        RoadMark(side == 1 ? 58 : -180, -250, 122, 500, 0x78a577);
        RoadMark(-58, side == 1 ? 148 : -250, 116, 102, 0x78a577);
        for (int i = -10; i <= 10; i++) {
            Pine(side * (67 + i * i % 17), i * 12, 6 + i * i % 7);
            Pine(side * (22 - i * i % 9), i * 9, 5 + i * i % 5);
        }
        for (int i = 0; i < 48; i++) {
            float t = i * 3.14159265f / 48, u = (i + 1) * 3.14159265f / 48;
            float z = side * STRAIGHT;
            Vertex a = V(34 * cosf(t), .02f, z + side * 34 * sinf(t));
            Vertex b = V(34 * cosf(u), .02f, z + side * 34 * sinf(u));
            Face(a, b, V(0, .02f, z), V(0, .02f, z), 0x78a577);
            a = V(58 * cosf(t), .02f, z + side * 58 * sinf(t));
            b = V(58 * cosf(u), .02f, z + side * 58 * sinf(u));
            Face(a, b, V(b.x, .02f, z + side * 58), V(a.x, .02f, z + side * 58), 0x78a577);
            if (i % 2 == 0)
                Pine(71 * cosf(t), z + side * 71 * sinf(t), 6 + i % 7);
            if (i % 4 == 2) {
                // Yellow direction boards mark the outside of each right turn.
                float x = 59 * cosf(t), y = z + side * 59 * sinf(t);
                float dx = -sinf(t) * side, dz = cosf(t);
                Face(V(x - 2 * dx, 1, y - 2 * dz), V(x + 2 * dx, 1, y + 2 * dz),
                    V(x + 2 * dx, 4, y + 2 * dz), V(x - 2 * dx, 4, y - 2 * dz), 0x192331);
                x -= cosf(t) * .05f;
                y -= side * sinf(t) * .05f;
                for (int j = -1; j <= 1; j += 2) {
                    Face(V(x - dx, 2.5f + j, y - dz), V(x, 2.5f + j, y), V(x + dx, 2.5f, y + dz), V(x, 2.5f, y), 0xffc635);
                }
            }
        }
    }
}

static void Shadow(void) {
    Vertex p[4];
    for (int i = 0; i < 4; i++) {
        p[i] = Body(i < 2 ? -1.05f : 1.05f, 0, i == 1 || i == 2 ? 2.28f : -2.28f);
        p[i].y = .035f;
    }
    Face(p[0], p[1], p[2], p[3], 0x232e40);
}

static void Ring(float r, float y, float width, Uint32 color) {
    for (int i = 0; i < 64; i++) {
        float a = i * PI_F / 32, b = (i + 1) * PI_F / 32;
        Face(V(r * cosf(a), y, r * sinf(a)), V(r * cosf(b), y, r * sinf(b)),
            V((r + width) * cosf(b), y, (r + width) * sinf(b)), V((r + width) * cosf(a), y, (r + width) * sinf(a)), color);
    }
}

static void Bowl(void) {
    Ring(6, .03f, .42f, 0xf5dfb3);
    Ring(23, .03f, .26f, 0xffac3d);
    Ring(39, .03f, 1.3f, 0xf08839);
    RoadMark(-40, -.12f, 80, .24f, 0xf5dfb3);
    RoadMark(-.12f, -40, .24f, 80, 0xf5dfb3);
    for (int i = 0; i < 64; i++) {
        float a = i * PI_F / 32, b = (i + 1) * PI_F / 32;
        for (int j = 0; j < 7; j++) {
            float r = 43 + j * 1.6f, h = 2 + j * 1.05f;
            Uint32 col = j == 6 ? 0x192331 : j % 2 ? 0x654958
                                                   : 0x99544b;
            Face(V(r * cosf(a), h, r * sinf(a)), V(r * cosf(b), h, r * sinf(b)),
                V((r + 1.6f) * cosf(b), h + 1.05f, (r + 1.6f) * sinf(b)), V((r + 1.6f) * cosf(a), h + 1.05f, (r + 1.6f) * sinf(a)), col);
        }
        if (i % 4 == 0) {
            float x = 48 * cosf(a), z = 48 * sinf(a);
            float dx = sinf(a), dz = -cosf(a);
            Face(V(x, 2, z), V(x + .4f * dx, 2, z + .4f * dz), V(x + .4f * dx, 14, z + .4f * dz), V(x, 14, z), 0x212535);
            Face(V(x - 3 * dx, 12, z - 3 * dz), V(x + 3 * dx, 12, z + 3 * dz), V(x + 3 * dx, 14, z + 3 * dz), V(x - 3 * dx, 14, z - 3 * dz), 0xffedb5);
        }
    }
}

static void Crossing(void) {
    for (int side = -1; side <= 1; side += 2) {
        float x = side * LOOP_OFFSET;
        for (int j = 0; j < 48; j += 2) {
            float a = PI_F * (.25f + 1.5f * j / 48), b = a + PI_F / 32;
            float r = LOOP_RADIUS;
            Face(V(x - side * r * cosf(a), .02f, r * sinf(a)), V(x - side * r * cosf(b), .02f, r * sinf(b)),
                V(x - side * (r + .3f) * cosf(b), .02f, (r + .3f) * sinf(b)), V(x - side * (r + .3f) * cosf(a), .02f, (r + .3f) * sinf(a)), 0xffefcf);
        }
        for (int i = 0; i < 64; i++) {
            float a = i * PI_F / 32, b = (i + 1) * PI_F / 32;
            Face(V(x, .02f, 0), V(x + 22 * cosf(a), .02f, 22 * sinf(a)), V(x + 22 * cosf(b), .02f, 22 * sinf(b)), V(x, .02f, 0), 0x769a76);
            if (i % 8 == 0)
                Pine(x + 14 * cosf(a), 14 * sinf(a), 8);
        }
        for (int i = -5; i <= 5; i++) {
            float t = i * 4.f;
            Face(V(t, .03f, side * t), V(t + 2, .03f, side * (t + 2)), V(t + 2.35f, .03f, side * (t + 2)), V(t + .35f, .03f, side * t), 0xffc156);
        }
        for (int i = -8; i <= 8; i++)
            Pine(i * 12, side * (53 + i * i % 9), 8 + i * i % 5);
    }
    for (int i = 0; i < 20; i++)
        RoadMark(-LOOP_OFFSET - LOOP_RADIUS - 10 + i, -7, 1, 1, i % 2 ? 0xffefcf : 0x192331);
}

static void Landscape(float heading) {
    memset(depth, 0, sizeof(depth));
    for (int x = 0; x < W; x++) {
        float a = heading + atanf((x - W / 2) / 460.f);
        int ridge = 86 + 16 * sinf(7 * a) + 10 * sinf(17 * a) + 5 * cosf(41 * a);
        int hills = 107 + 9 * sinf(11 * a) + 4 * sinf(33 * a);
        for (int y = 0; y < H; y++) {
            Uint32 sky = (94 + y) * 65536 + (163 + y / 2) * 256 + 218;
            pixels[y][x] = y > 126 ? 0x7d9e86 : y > hills ? 0x527f89
                : y > ridge                               ? 0x81a8b7
                                                          : sky;
        }
    }
    for (int j = 0; j < circuitCount; j++) {
        Vertex p[4];
        for (int k = 0; k < 4; k++) {
            const float* v = circuitMesh[j].v[k].v;
            p[k] = V(v[0], v[1], v[2]);
        }
        Face(p[0], p[1], p[2], p[3], circuitMesh[j].color);
    }
    if (session.course == Derby) {
        Bowl();
        return;
    }
    if (session.course == Eight) {
        Crossing();
        return;
    }
    for (int s = -1; s <= 1; s += 2) {
        for (int j = -90; j < 90; j += 6) {
            RoadMark(s * RADIUS, j, .18f, 3, 0xd8e3de);
            for (int side = -1; side <= 1; side += 2) {
                float x = s * RADIUS + side * (WIDTH - 1.2f);
                RoadMark(x - .5f, j, 1, 6, j % 12 ? 0xf2674a : 0xf5eddb);
            }
        }
        for (int j = 0; j < 48; j++) {
            float t = j * 3.14159265f / 48, u = (j + 1) * 3.14159265f / 48;
            float z = s * STRAIGHT;
            for (int side = -1; side <= 1; side += 2) {
                float r = RADIUS + side * (WIDTH - 1.2f);
                Face(V(r * cosf(t), .02f, z + s * r * sinf(t)), V((r + 1) * cosf(t), .02f, z + s * (r + 1) * sinf(t)),
                    V((r + 1) * cosf(u), .02f, z + s * (r + 1) * sinf(u)), V(r * cosf(u), .02f, z + s * r * sinf(u)),
                    j % 2 ? 0xf2674a : 0xf5eddb);
            }
        }
    }
    for (int i = 0; i < 24; ++i) {
        for (int j = 0; j < 2; ++j)
            RoadMark(-58 + i, 54 + j, 1, 1, (i + j) % 2 ? 0xf7eedf : 0x151c29);
    }
    // Start gantry and direction arrows.
    for (int i = 0; i < 2; ++i) {
        float x = -58 + i * 23.5f;
        Face(V(x, 0, 55), V(x + .5f, 0, 55), V(x + .5f, 7, 55), V(x, 7, 55), 0x1e2639);
    }
    Face(V(-58, 5.6f, 55), V(-34, 5.6f, 55), V(-34, 7, 55), V(-58, 7, 55), 0x1e2639);
    for (int i = 0; i < 12; i++) {
        float x = -57.7f + 2 * i;
        Face(V(x, 6, 55.05f), V(x + 1.4f, 6, 55.05f), V(x + 1.7f, 6.6f, 55.05f), V(x + .3f, 6.6f, 55.05f), 0x46efd2);
    }
}

static void Ink(Uint32 c) {
    SDL_SetRenderDrawColor(renderer, c >> 16, (c >> 8) & 255, c & 255, 255);
}

static void Rect(float x, float y, float w, float h, Uint32 color) {
    SDL_FRect r = { x, y, w, h };
    Ink(color);
    SDL_RenderFillRect(renderer, &r);
}

static void Label(int x, int y, const char* text, int scale, Uint32 color) {
    Ink(color);
    SDL_SetRenderScale(renderer, scale, scale);
    SDL_RenderDebugText(renderer, (float)x / scale, (float)y / scale, text);
    SDL_SetRenderScale(renderer, 1, 1);
}

static void Hud(const CircuitState* s) {
    char text[96];
    const Uint32 panel = 0x111d2e, mint = 0x50edd2, ivory = 0xf9f6ec;
    if (session.course == Derby) {
        for (int i = 1; i < gNum_active_cars; i++) {
            const tCar_spec* bot = gActive_car_list[i];
            Vertex at = Camera(V(bot->pos.v[0] * WORLD_SCALE, bot->pos.v[1] * WORLD_SCALE + 1.4f, bot->pos.v[2] * WORLD_SCALE));
            if (at.z < 3)
                continue;
            Vertex point = Project(at);
            float width = SDL_clamp(660 / at.z, 18, 55);
            Rect(point.x - width * .5f - 1, point.y - 1, width + 2, 5, panel);
            Rect(point.x - width * .5f, point.y, width * session.health[bot->index] / 100, 3, paint[bot->index]);
        }
    }
    Rect(16, 16, 196, 74, panel);
    Rect(16, 16, 4, 74, mint);
    Label(30, 27, session.course == Derby ? "DERBY BOWL" : session.course == Eight ? "FIGURE EIGHT"
                                                                                   : "TEST OVAL",
        1, mint);
    if (session.course == Derby) {
        snprintf(text, sizeof(text), "HP %03d", session.health[0]);
        Label(30, 42, text, 2, ivory);
        Rect(30, 62, 165, 5, 0x394659);
        Rect(30, 62, 1.65f * session.health[0], 5, session.health[0] > 30 ? mint : 0xff5457);
        snprintf(text, sizeof(text), "RIVALS %d   HITS %d", session.remaining, session.hits);
        Label(30, 73, text, 1, session.flash ? 0xffad33 : ivory);
        snprintf(text, sizeof(text), "%d FPS", s->fps);
        Label(142, 27, text, 1, 0xa2b9cb);
        if (RoundOver()) {
            Rect(240, 97, 320, 72, panel);
            Label(264, 114, !session.health[0] ? session.remaining ? "WRECKED" : "DRAW" : "LAST CAR STANDING", 2, ivory);
            Label(264, 145, "R  RESTART ROUND", 1, mint);
        }
    } else {
        snprintf(text, sizeof(text), "LAP %02d", s->lap);
        Label(30, 45, text, 2, ivory);
        snprintf(text, sizeof(text), "%02u:%02u.%02u", s->elapsed / 60000, s->elapsed / 1000 % 60, s->elapsed / 10 % 100);
        Label(135, 49, text, 1, ivory);
        if (s->best)
            snprintf(text, sizeof(text), "BEST %02u:%02u.%02u", s->best / 60000, s->best / 1000 % 60, s->best / 10 % 100);
        else
            strcpy(text, "BEST --:--.--");
        Label(30, 72, text, 1, 0xa2b9cb);
        snprintf(text, sizeof(text), "%d FPS", s->fps);
        Label(142, 72, text, 1, 0xa2b9cb);

        if (session.rivals) {
            snprintf(text, sizeof(text), "RIVALS %d    HITS %d", session.rivals, session.hits);
            Rect(16, 90, 196, 20, panel);
            Label(30, 92, text, 1, session.flash ? 0xffad33 : mint);
        }
    }
    if (session.course == Oval) {
        Rect(704, 16, 80, 148, panel);
        Ink(0xb9cbd6);
        for (int i = -1; i <= 1; i += 2) {
            SDL_RenderLine(renderer, 744 + i * 21, 49, 744 + i * 21, 131);
            for (int j = 0; j < 36; j++) {
                float t = j * .08726646f, u = t + .08726646f;
                SDL_RenderLine(renderer, 744 + 21 * cosf(t), 90 + i * (41 + 21 * sinf(t)), 744 + 21 * cosf(u), 90 + i * (41 + 21 * sinf(u)));
            }
        }
        Rect(721, 92, 4, 7, 0xff9f38);
        Rect(763, 89, 4, 17, 0xff9f38);
        Rect(719, 114, 9, 2, ivory);
    } else {
        Rect(616, 16, 168, session.course == Derby ? 154 : 96, panel);
        Ink(0xb9cbd6);
        for (int i = 1; i < circuitCount; i++) {
            const CircuitQuad* q = &circuitMesh[i];
            float scale = session.course == Derby ? 1.6f : .84f;
            int y = session.course == Derby ? 93 : 64;
            SDL_RenderLine(renderer, 700 + scale * q->v[0].v[0], y + scale * q->v[0].v[2], 700 + scale * q->v[1].v[0], y + scale * q->v[1].v[2]);
        }
    }
    for (int i = gNum_active_cars - 1; i >= 0; i--) {
        tCar_spec* c = gActive_car_list[i];
        float scale = session.course == Derby ? 1.6f : session.course == Eight ? .84f
                                                                               : .456f;
        int x = session.course == Oval ? 744 : 700, y = session.course == Oval ? 90 : session.course == Derby ? 93
                                                                                                              : 64;
        float px = x + c->car_master_actor->t.t.translate.t.v[0] * WORLD_SCALE * scale;
        float py = y + c->car_master_actor->t.t.translate.t.v[2] * WORLD_SCALE * scale;
        if (!i)
            Rect(px - 5, py - 5, 11, 11, ivory);
        Rect(px - 3, py - 3, 7, 7, paint[c->index]);
    }

    Rect(16, 326, 202, 84, panel);
    snprintf(text, sizeof(text), "%03d", (int)(car->speed * WORLD_SCALE * 2250));
    Label(26, 337, text, 4, ivory);
    Label(132, 357, "MPH", 1, 0xa2b9cb);
    snprintf(text, sizeof(text), "%c", car->gear < 0 ? 'R' : car->gear ? '0' + car->gear
                                                                       : 'N');
    Label(181, 340, text, 3, mint);
    for (int j = 0; j < 20; j++)
        Rect(28 + j * 9, 375, 7, 5, car->revs > j * 350 ? (j > 16 ? 0xff794a : mint) : 0x344256);
    snprintf(text, sizeof(text), "CONTACT %d/4   %s", car->number_of_wheels_on_ground,
        !car->number_of_wheels_on_ground ? "AIRBORNE" : car->wheel_slip ? "SLIDING"
                                                                        : "GRIP");
    Label(28, 391, text, 1, ivory);
    Rect(616, 336, 168, 74, panel);
    const char* options[] = { "1  STEERING", "2  DAMPING", "3  IMPACTS" };
    int flags[] = { harness_game_config.modern_handling, harness_game_config.suspension_damping, harness_game_config.collision_response };
    for (int i = 0; i < 3; i++) {
        Label(627, 348 + i * 21, options[i], 1, ivory);
        Label(723, 348 + i * 21, i ? (flags[i] ? "ON" : "OFF") : (flags[i] ? "MODERN" : "CLASSIC"), 1, flags[i] ? mint : 0xffb577);
    }
    Rect(0, 424, W, 26, panel);
    if (session.course != Oval)
        Label(18, 433, "WASD/ARROWS  SPACE HANDBRAKE  R RESTART  F FPS  C CLASSIC  M MODERN  ESC EXIT", 1, ivory);
    else
        Label(18, 433, "WASD/ARROWS  SPACE HANDBRAKE  R RESET  B BUMPS  I IMPACT  F FPS  C CLASSIC  M MODERN  ESC EXIT", 1, ivory);
}

int OpenView(void) {
    if (!SDL_CreateWindowAndRenderer("Dethrace  /  Test circuit", 1280, 720, SDL_WINDOW_RESIZABLE, &window, &renderer))
        return 0;
    SDL_SetRenderLogicalPresentation(renderer, W, H, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    screen = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, W, H);
    if (screen)
        SDL_SetTextureScaleMode(screen, SDL_SCALEMODE_NEAREST);
    return screen != NULL;
}

void DrawView(const CircuitState* s) {
    sn = sinf(s->heading);
    cs = cosf(s->heading);
    eyeX = s->x - sn * 7.8f;
    eyeZ = s->z + cs * 7.8f;
    eyeY = fmaxf(3.75f, s->y + 3.2f);
    Landscape(s->heading);
    if (session.course == Oval)
        Scenery();
    for (int i = gNum_active_cars - 1; i >= 0; i--) {
        car = gActive_car_list[i];
        Shadow();
        DrawCar();
    }
    SDL_UpdateTexture(screen, NULL, pixels, W * sizeof(Uint32));
    Ink(0);
    SDL_RenderClear(renderer);
    SDL_RenderTexture(renderer, screen, NULL, NULL);
    Hud(s);
    SDL_RenderPresent(renderer);
}

void CloseView(void) {
    SDL_DestroyTexture(screen);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
}
