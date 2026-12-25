#include "traffic.h"
#include "constants.h"
#include "globvars.h"
#include "globvrkm.h"
#include "view.h"
#include <math.h>
#include <string.h>

DriveSession session = { Oval, 0, 1, 60 };

typedef struct {
    tCar_spec car;
    br_actor actor;
    int waypoint, target;
    unsigned stuck, reverse, chase, stranded;
} Rival;
static Rival bots[MAX_RIVALS];
static unsigned cooldown[MAX_RIVALS + 1][MAX_RIVALS + 1];

typedef struct {
    float x, z;
} Target;
static Target route[256];
static int nodes;

static Target Position(const tCar_spec* c) {
    const float* p = c->car_master_actor->t.t.translate.t.v;
    return (Target){ p[0] * WORLD_SCALE, p[2] * WORLD_SCALE };
}

static float Distance(Target a, Target b) {
    return hypotf(a.x - b.x, a.z - b.z);
}

// Alternating lobes have opposite winding. Keep the route index through
// the shared intersection so drivers don't switch lobes prematurely.
static void MakeRoute(void) {
    nodes = 0;
    for (int s = -1; s <= 1; s += 2) {
        if (session.course == Eight) {
            for (int j = 0; j < 48; j++) {
                float a = PI_F * (.25f + 1.5f * j / 48);
                route[nodes++] = (Target){ s * (LOOP_OFFSET - LOOP_RADIUS * cosf(a)), LOOP_RADIUS * sinf(a) };
            }
            for (int j = 0; j < 20; j++) {
                float t = LOOP_OFFSET * (.5f - j / 20.f);
                route[nodes++] = (Target){ s * t, -t };
            }
        } else {
            for (int j = 0; j < 45; j++)
                route[nodes++] = (Target){ s * RADIUS, -s * (STRAIGHT - 4 * j) };
            for (int j = 0; j < 36; j++) {
                float a = j * PI_F / 36;
                route[nodes++] = (Target){ s * RADIUS * cosf(a), s * (STRAIGHT + RADIUS * sinf(a)) };
            }
        }
    }
}

void SpawnRivals(void) {
    memset(bots, 0, sizeof(bots));
    memset(cooldown, 0, sizeof(cooldown));
    session.hits = 0;
    session.flash = 0;
    session.remaining = session.rivals;
    session.health[0] = 100;
    MakeRoute();
    for (int i = 0; i < session.rivals; i++) {
        Rival* b = &bots[i];
        float x, z, heading;
        if (session.course == Derby) {
            float angle = (i + 1) * 2 * PI_F / (session.rivals + 1);
            // Stagger the first charge so the entire field doesn't arrive
            // at the exact same point on the same physics tick.
            float radius = 28 + (i * 5) % 9;
            x = radius * sinf(angle);
            z = radius * cosf(angle);
            heading = -angle;
        } else {
            int start = session.course == Eight ? 24 : 5;
            int n = (start + (i + 1) * nodes / (session.rivals + 1)) % nodes;
            // The two branches share a crossing. Check actual distance
            // from every grid slot, not just spacing along the route.
            for (int step = 0; step < nodes; step++) {
                int clear = 1;
                for (int j = 0; j < gNum_active_cars; j++) {
                    if (Distance(route[n], Position(gActive_car_list[j])) < 8)
                        clear = 0;
                }
                if (clear)
                    break;
                n = (n + 1) % nodes;
            }
            Target p = route[n], q = route[(n + 1) % nodes];
            heading = atan2f(q.x - p.x, p.z - q.z);
            x = p.x;
            z = p.z;
            b->waypoint = n;
        }
        SetupChassis(&b->car, &b->actor, x, z, heading);
        b->car.driver = eDriver_oppo;
        b->car.index = i + 1;
        session.health[i + 1] = 100;
        gActive_car_list[gNum_active_cars++] = &b->car;
    }
}

static Target Chase(Rival* b, Target p, unsigned dt) {
    if (b->chase <= dt || !session.health[b->target]) {
        float best = 1e6f;
        for (int i = 0; i < gNum_active_cars; i++) {
            tCar_spec* c = gActive_car_list[i];
            if (c == &b->car || !session.health[c->index])
                continue;
            Target q = Position(c);
            float dx = q.x - p.x, dz = q.z - p.z;
            float* back = b->actor.t.t.mat.m[2];
            float score = hypotf(dx, dz) + .7f * (dx * back[0] + dz * back[2]);
            if (!i && b->car.index == 1)
                score = 0;
            else if (!i && session.pace == 2)
                score *= .5f;
            if (score < best) {
                best = score;
                b->target = c->index;
            }
        }
        b->chase = 1500 + b->car.index * 143;
    } else
        b->chase -= dt;
    tCar_spec* target = b->target ? &bots[b->target - 1].car : &gProgram_state.current_car;
    Target q = Position(target);
    float lead = fminf(.65f, Distance(p, q) / 32.f);
    q.x += lead * target->v.v[0];
    q.z += lead * target->v.v[2];
    return q;
}

static Target Follow(Rival* b, Target p) {
    int nearest = b->waypoint;
    float best = Distance(p, route[nearest]);
    for (int j = -3; j <= 8; j++) {
        int n = (b->waypoint + j + nodes) % nodes;
        float d = Distance(p, route[n]);
        if (d < best) {
            best = d;
            nearest = n;
        }
    }
    b->waypoint = nearest;
    return route[(nearest + 4) % nodes];
}

void DriveRivals(unsigned dt) {
    session.flash = session.flash > dt ? session.flash - dt : 0;
    for (int i = 0; i <= session.rivals; i++) {
        for (int j = 0; j < i; j++) {
            unsigned* timer = &cooldown[i][j];
            *timer = *timer > dt ? *timer - dt : 0;
        }
    }
    for (int i = 0; i < session.rivals; i++) {
        Rival* b = &bots[i];
        tCar_spec* c = &b->car;
        if (!session.health[i + 1])
            continue;
        Target p = Position(c);
        Target q = session.course == Derby ? Chase(b, p, dt) : Follow(b, p);
        float dx = q.x - p.x, dz = q.z - p.z;
        br_matrix34* m = &b->actor.t.t.mat;
        float side = dx * m->m[0][0] + dz * m->m[0][2];
        float ahead = -dx * m->m[2][0] - dz * m->m[2][2];
        float speed = hypotf(c->v.v[0], c->v.v[2]);
        float angle = atan2f(side, ahead);
        float curve = SDL_clamp(-2 * side / fmaxf(12, dx * dx + dz * dz), -.17f, .17f);
        if (ahead < 0)
            curve = side > 0 ? -.17f : .17f;
        float limit = 13 + session.pace * 5 + (i % 3);
        if (session.course != Derby)
            limit = fminf(limit, sqrtf((8 + session.pace * 2) / fmaxf(.01f, fabsf(curve))));
        if (fabsf(angle) > 1.1f)
            limit = 7;
        if (speed < 1 || m->m[1][1] < 0)
            b->stranded += dt;
        else
            b->stranded = 0;
        if (b->stranded > 5000) {
            if (session.course == Derby) {
                session.health[i + 1] = 0;
            } else {
                int n = (b->waypoint + 4) % nodes;
                Target start = route[n], next = route[(n + 1) % nodes];
                int clear = 1;
                for (int j = 0; j < gNum_active_cars; j++) {
                    if (Distance(Position(gActive_car_list[j]), start) < 7)
                        clear = 0;
                }
                if (clear) {
                    SetupChassis(c, &b->actor, start.x, start.z, atan2f(next.x - start.x, start.z - next.z));
                    c->driver = eDriver_oppo;
                    c->index = i + 1;
                    b->waypoint = n;
                    b->stranded = b->stuck = b->reverse = 0;
                }
            }
            continue;
        }
        if (speed < 1.6f && !b->reverse)
            b->stuck += dt;
        else
            b->stuck = 0;
        if (b->stuck > 1100) {
            b->reverse = 1750;
            b->stuck = 0;
        }
        c->curvature = b->reverse ? -curve : curve;
        memset(&c->keys, 0, sizeof(c->keys));
        c->keys.acc = !b->reverse && speed < limit;
        c->keys.dec = b->reverse || speed > limit + 2;
        b->reverse = b->reverse > dt ? b->reverse - dt : 0;
    }
}

// Impulses are in each chassis's local frame. A nose-first attack gets
// a reinforced bumper, while side and rear contacts cost full health.
static void ImpactDamage(int slot, const br_vector3* impulse, float force) {
    float front = SDL_clamp(impulse->v[2] / force, 0.f, 1.f);
    int damage = (int)fminf(38, force * 2.15f * (1 - .48f * front));
    session.health[slot] = SDL_max(0, session.health[slot] - damage);
    if (slot && force > 4) {
        Rival* b = &bots[slot - 1];
        b->reverse = 1400 + slot * 75;
        b->chase = 0;
    }
}

void CircuitImpact(tCar_spec* first, tCar_spec* second, const br_vector3* impulse1, const br_vector3* impulse2) {
    float force = BrVector3Length(impulse1);
    int a = first->index, b = second->index;
    unsigned* timer = &cooldown[SDL_max(a, b)][SDL_min(a, b)];
    if (*timer || force < 1.6f || !isfinite(force))
        return;
    *timer = 500;
    if (!a || !b) {
        session.hits++;
        session.flash = 350;
    }
    if (session.course != Derby)
        return;
    ImpactDamage(a, impulse1, force);
    ImpactDamage(b, impulse2, force);
}

// Only compact the active list after the engine finishes all contact passes.
void FinishContacts(void) {
    if (session.course != Derby)
        return;
    gNum_active_cars = 1;
    for (int i = 0; i < session.rivals; i++) {
        if (session.health[i + 1])
            gActive_car_list[gNum_active_cars++] = &bots[i].car;
    }
    session.remaining = gNum_active_cars - 1;
}

int RoundOver(void) {
    return session.course == Derby && (!session.health[0] || (session.rivals && !session.remaining));
}
