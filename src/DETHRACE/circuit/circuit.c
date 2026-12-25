#include "car.h"
#include "constants.h"
#include "controls.h"
#include "globvars.h"
#include "globvrkm.h"
#include "harness/config.h"
#include "harness/hooks.h"
#include "input.h"
#include "sdl3_gamepad.h"
#include "view.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int gCircuitActive;
CircuitQuad circuitMesh[MAX_QUADS];
int circuitCount;
static br_material asphalt;
static br_actor chassis;
static tCar_spec* const car = &gProgram_state.current_car;
static unsigned clockMs;

static br_uint_32 Ticks(void) {
    return clockMs;
}

static br_vector3 Point(float x, float y, float z) {
    br_vector3 v = { { x, y, z } };
    return v;
}

static void Quad(br_vector3 a, br_vector3 b, br_vector3 c, br_vector3 d, Uint32 color) {
    if (circuitCount >= MAX_QUADS) {
        abort();
    }
    CircuitQuad* q = &circuitMesh[circuitCount++];
    q->v[0] = a;
    q->v[1] = b;
    q->v[2] = c;
    q->v[3] = d;
    q->color = color;
}

// Coordinates in the course and renderer are in physics units. The game
// queries triangle positions in unscaled BRender world coordinates.
int CircuitFaces(const br_bounds* bounds, tFace_ref* out, int capacity) {
    int count = 0;
    for (int i = 0; i < circuitCount && count < capacity; ++i) {
        const CircuitQuad* q = &circuitMesh[i];
        int axis;
        for (axis = 0; axis < 3; axis++) {
            float lo = bounds->min.v[axis] * WORLD_SCALE;
            float hi = bounds->max.v[axis] * WORLD_SCALE;
            int below = 0, above = 0;
            for (int j = 0; j < 4; ++j) {
                below += q->v[j].v[axis] < lo;
                above += q->v[j].v[axis] > hi;
            }
            if (below == 4 || above == 4) {
                break;
            }
        }
        if (axis != 3) {
            continue;
        }
        for (int j = 1; j <= 2 && count < capacity; j++) {
            tFace_ref* f = &out[count++];
            br_vector3 u, v;
            memset(f, 0, sizeof(*f));
            f->material = &asphalt;
            f->flags = j == 1 ? 4 : 1; // suppress the internal diagonal
            BrVector3InvScale(&f->v[0], &q->v[0], WORLD_SCALE);
            BrVector3InvScale(&f->v[1], &q->v[j], WORLD_SCALE);
            BrVector3InvScale(&f->v[2], &q->v[j + 1], WORLD_SCALE);
            BrVector3Sub(&u, &f->v[1], &f->v[0]);
            BrVector3Sub(&v, &f->v[2], &f->v[0]);
            BrVector3Cross(&f->normal, &u, &v);
            BrVector3Normalise(&f->normal, &f->normal);
            f->d = BrVector3Dot(&f->normal, &f->v[0]);
        }
    }
    return count;
}

static void Slope(float x, float width, float z, float end, float a, float b, Uint32 color) {
    Quad(Point(x, a, z), Point(x + width, a, z), Point(x + width, b, end), Point(x, b, end), color);
}

static void BuildTrack(void) {
    asphalt.identifier = "Asphalt";
    asphalt.flags = BR_MATF_TWO_SIDED;
    Slope(-180, 360, 250, -250, 0, 0, 0x394659);
    for (int side = -1; side <= 1; side += 2) {
        float r = RADIUS + side * WIDTH;
        for (int half = -1; half <= 1; half += 2) {
            float x = half * r, z = half * STRAIGHT;
            for (int j = 1; j <= 48; j++) {
                float t = j * 3.14159265f / 48;
                float nx = half * r * cosf(t), nz = half * (STRAIGHT + r * sinf(t));
                Quad(Point(x, 0, z), Point(nx, 0, nz), Point(nx, 1.4f, nz), Point(x, 1.4f, z),
                    j % 4 < 2 ? 0xf45c43 : 0xf6eee0);
                x = nx;
                z = nz;
            }
            for (int j = 0; j < 30; j++) {
                z = -STRAIGHT + j * 6;
                Quad(Point(x, 0, z), Point(x, 0, z + 6), Point(x, 1.4f, z + 6), Point(x, 1.4f, z),
                    j % 2 ? 0xc3cfda : 0x65788b);
            }
        }
    }
    // Jump on the outside lane, with a clear bypass on the right.
    Slope(-55, 9, 18, 6, 0, 2.4f, 0xff9f38);
    Slope(-55, 9, 6, 2, 2.4f, 0, 0xdf6635);
    for (int i = 0; i < 6; i++) {
        float z = 36 - 8 * i;
        Slope(46, 9, z, z - 1, 0, .13f, 0xff9f38);
        Slope(46, 9, z - 1, z - 2, .13f, 0, 0xf6eee0);
    }
}

static void Reset(float x, float z, float heading) {
    memset(car, 0, sizeof(*car));
    gNum_active_cars = 1;
    gCar_to_view = gActive_car_list[0] = car;
    gSelf = car->car_master_actor = &chassis;
    gGravity_multiplier = 1;
    gCountdown = 0;
    gFace_count = 0;
    gFace_num__car = 1;
    gLast_mechanics_time = clockMs = 0;
    car->box_face_ref = -1;
    car->driver = eDriver_local_human;
    car->water_d = 10000;
    car->water_depth_factor = 1;
    car->invulnerable = 1;
    car->engine_power_multiplier = car->grip_multiplier = 1;
    car->M = 1;
    car->I = Point(1.7f, 1.95f, .43f);
    car->cmpos = Point(0, .55f, 0);
    car->maxcurve = .18f;
    car->damping = 1;
    car->ride_height = .48f;
    car->susp_give[0] = car->susp_give[1] = .014f;
    car->mu[0] = car->mu[2] = 3.1f;
    car->mu[1] = 2.95f;
    car->rolling_r_front = car->rolling_r_back = .025f;
    car->freduction = .87f;
    car->friction_elipticity = 1.15f;
    car->down_force_speed = 110;
    car->initial_brake = car->brake_increase = 12;
    car->force_torque_ratio = 19;
    car->max_gear = 5;
    car->speed_revs_ratio = 70.f / (5 * 6000);
    car->traction_control = 1;
    memset(&car->joystick, 0xff, sizeof(car->joystick));
    car->bounds[1].min = Point(-.94f, .31f, -2.13f);
    car->bounds[1].max = Point(.94f, 1.26f, 2.13f);
    BrVector3InvScale(&car->bounds[0].min, &car->bounds[1].min, WORLD_SCALE);
    BrVector3InvScale(&car->bounds[0].max, &car->bounds[1].max, WORLD_SCALE);
    car->bounds[2] = car->bounds[0];
    for (int i = 0; i < 4; i++) {
        car->wpos[i] = Point(i % 2 ? .82f : -.82f, car->ride_height, i < 2 ? 1.37f : -1.37f);
        car->oldd[i] = car->ride_height;
    }
    SetCarSuspGiveAndHeight(car, 1, 1, 1, 0, 0);
    BrMatrix34Identity(&car->oldmat);
    car->oldmat.m[0][0] = car->oldmat.m[2][2] = cosf(heading);
    car->oldmat.m[0][2] = sinf(heading);
    car->oldmat.m[2][0] = -sinf(heading);
    car->oldmat.m[3][0] = x;
    car->oldmat.m[3][2] = z;
    chassis.t.t.mat = car->oldmat;
    BrVector3InvScale(&chassis.t.t.translate.t, &chassis.t.t.translate.t, WORLD_SCALE);
    gCurrent_race.material_modifiers[0].tyre_road_friction = 1;
    gCurrent_race.material_modifiers[0].car_wall_friction = 1;
    gCurrent_race.material_modifiers[0].down_force = 1;
    gCurrent_race.material_modifiers[0].tyre_noise_index = -1;
}

static void Drive(unsigned dt, int throttle, int brake, int left, int right, int handbrake) {
    // Feed the normal action bindings without loading a keyboard map.
    gLast_poll_keys = clockMs;
    gKey_array[46] = left;
    gKey_array[47] = right;
    gKey_array[48] = throttle;
    gKey_array[49] = brake;
    gKey_array[53] = handbrake;
    PollCarControls(dt);
    ControlOurCar(dt);
    ApplyPhysicsToCars(clockMs, dt);
    clockMs += dt;
}

static void Preset(int modern) {
    harness_game_config.modern_handling = modern;
    harness_game_config.suspension_damping = modern;
    harness_game_config.collision_response = modern;
    car->turn_speed = 0;
}

static void Restart(CircuitState* s, float x, float z, float heading) {
    Reset(x, z, heading);
    s->x = x;
    s->z = z;
    s->heading = heading;
    s->y = 0;
    s->gate = s->elapsed = 0;
    s->lap = 1;
}

static void UpdateLap(CircuitState* s, unsigned dt) {
    float lastZ = s->z;
    s->x = chassis.t.t.translate.t.v[0] * WORLD_SCALE;
    s->y = chassis.t.t.translate.t.v[1] * WORLD_SCALE;
    s->z = chassis.t.t.translate.t.v[2] * WORLD_SCALE;
    float target = atan2f(-chassis.t.t.mat.m[2][0], chassis.t.t.mat.m[2][2]);
    float delta = target - s->heading;
    s->heading += atan2f(sinf(delta), cosf(delta)) * (1 - expf(-8.f * dt / 1000));
    if (s->gate)
        s->elapsed += dt;
    if (s->x < 0 && lastZ > 55 && s->z <= 55 && (s->gate == 0 || s->gate == 4)) {
        if (s->gate == 4) {
            if (!s->best || s->elapsed < s->best)
                s->best = s->elapsed;
            s->lap++;
        }
        s->elapsed = 0;
        s->gate = 1;
    }
    if (s->gate == 1 && s->z < -STRAIGHT)
        s->gate = 2;
    if (s->gate == 2 && s->x > 0 && s->z > 0)
        s->gate = 3;
    if (s->gate == 3 && s->z > STRAIGHT)
        s->gate = 4;
    if (s->y < -5 || fabsf(s->x) > 65 || fabsf(s->z) > 155)
        Restart(s, -50, 70, 0);
}

// Exercise the same car and track as the interactive mode without a display.
static int TestDrive(void) {
    float rebound[2] = { 0 };
    for (int mode = 0; mode < 2; mode++) {
        Preset(mode);
        for (int fps = 30; fps <= 120; fps *= 2) {
            int airborne = 0, landed = 0, contact = 0;
            CircuitState lap = { 0 };
            Restart(&lap, -50, 70, 0);
            for (int i = 1; i <= 36 * fps && lap.lap == 1; i++) {
                unsigned dt = i * 1000 / fps - clockMs;
                Drive(dt, 1, 0, 0, 0, 0);
                UpdateLap(&lap, dt);
                if (car->pos.v[1] * WORLD_SCALE > 2 && !car->number_of_wheels_on_ground)
                    airborne = 1;
                if (airborne && car->number_of_wheels_on_ground == 4)
                    landed = 1;
                if (car->pos.v[2] * WORLD_SCALE < -100 && car->frame_collision_flag)
                    contact = 1;
                if (!isfinite(car->speed) || !isfinite(car->pos.v[1]))
                    return 1;
            }
            printf("%s %d fps: jump %d landing %d barrier %d\n", mode ? "Modern" : "Classic", fps, airborne, landed, contact);
            printf("Lap time %u ms\n", lap.best);
            if (!airborne || !landed || !contact || lap.lap != 2 || !lap.best)
                return 1;
        }
        Reset(-42, 70, 0);
        for (int i = 0; i < 140; i++)
            Drive(20, 1, 0, 0, i > 100, 0);
        printf("Turn x %.3f speed %.3f\n", car->pos.v[0] * WORLD_SCALE, car->speed * 1000 * WORLD_SCALE);
        if (!(car->pos.v[0] * WORLD_SCALE > -41))
            return 1;
        Reset(-38, -40, -1.57079633f);
        int hit = 0;
        for (int i = 0; i < 160; i++) {
            Drive(20, 1, 0, 0, 0, 0);
            if (car->frame_collision_flag) {
                hit = 1;
                rebound[mode] = car->v.v[0];
                printf("Impact rebound %.3f\n", rebound[mode]);
                break;
            }
        }
        if (!hit || car->v.v[0] < 0)
            return 1;
        Reset(50, -70, 3.14159265f);
        float kick = 0;
        for (int i = 0; i < 280; ++i) {
            Drive(20, 1, 0, 0, 0, 0);
            if (car->pos.v[2] * WORLD_SCALE > -10)
                kick = fmaxf(kick, car->v.v[1]);
        }
        printf("Bump peak %.3f\n", kick);
        if (kick < .1f)
            return 1;
        float speed = car->speed;
        for (int i = 0; i < 30; ++i)
            Drive(20, 0, 1, 0, 0, 0);
        if (!(car->speed < speed))
            return 1;
        Reset(-42, 70, 0);
        for (int i = 0; i < 80; i++)
            Drive(20, 0, 1, 0, 0, 0);
        printf("Reverse gear %d z %.3f\n", car->gear, car->pos.v[2] * WORLD_SCALE);
        if (car->gear != -1 || car->pos.v[2] * WORLD_SCALE <= 70)
            return 1;
    }
    return rebound[1] > rebound[0] ? 0 : 1;
}

static int HandleKey(CircuitState* s, SDL_Keycode key) {
    switch (key) {
    case SDLK_ESCAPE:
        return 0;
    case SDLK_R:
        Restart(s, -50, 70, 0);
        break;
    case SDLK_B:
        Restart(s, 50, -70, 3.14159265f);
        break;
    case SDLK_I:
        Restart(s, -38, -40, -1.57079633f);
        break;
    case SDLK_F:
        s->fps = s->fps == 120 ? 30 : s->fps * 2;
        break;
    case SDLK_C:
        Preset(0);
        break;
    case SDLK_M:
        Preset(1);
        break;
    case SDLK_1:
        harness_game_config.modern_handling ^= 1;
        car->turn_speed = 0;
        break;
    case SDLK_2:
        harness_game_config.suspension_damping ^= 1;
        break;
    case SDLK_3:
        harness_game_config.collision_response ^= 1;
        break;
    }
    return 1;
}

static void Play(void) {
    CircuitState state = { .fps = 60 };
    Restart(&state, -50, 70, 0);
    Uint64 last = SDL_GetTicks();
    Uint64 deadline = SDL_GetTicksNS();
    for (;;) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_GAMEPAD_ADDED || event.type == SDL_EVENT_GAMEPAD_REMOVED) {
                SDL3_GamepadRefresh();
            }
            if (event.type == SDL_EVENT_WINDOW_FOCUS_GAINED || event.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
                SDL3_GamepadFocus(event.type == SDL_EVENT_WINDOW_FOCUS_GAINED);
            }
            SDL3_GamepadEvent(&event);
            if (event.type == SDL_EVENT_QUIT)
                return;
            if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && !HandleKey(&state, event.key.key))
                return;
        }
        const bool* k = SDL_GetKeyboardState(NULL);
        Uint64 now = SDL_GetTicks();
        unsigned dt = (unsigned)SDL_clamp(now - last, 1, 100);
        last = now;
        Drive(dt, k[SDL_SCANCODE_W] || k[SDL_SCANCODE_UP], k[SDL_SCANCODE_S] || k[SDL_SCANCODE_DOWN],
            k[SDL_SCANCODE_A] || k[SDL_SCANCODE_LEFT], k[SDL_SCANCODE_D] || k[SDL_SCANCODE_RIGHT], k[SDL_SCANCODE_SPACE]);
        UpdateLap(&state, dt);
        DrawView(&state);
        deadline += 1000000000 / state.fps;
        now = SDL_GetTicksNS();
        if (deadline > now)
            SDL_DelayPrecise(deadline - now);
        else
            deadline = now;
    }
}

int RunCircuit(int argc, char** argv) {
    gCircuitActive = 1;
    for (int i = 0; i < (int)SDL_arraysize(gKey_mapping); ++i) {
        gKey_mapping[i] = i;
    }
    gHarness_platform.GetTicks = Ticks;
    harness_game_config.steering_sensitivity = harness_game_config.self_centring_speed = 1;
    Preset(1);
    BuildTrack();
    if (argc > 2 && !strcmp(argv[2], "--test"))
        return TestDrive();
    // The launcher passes only its handling fields. No game paths or INI required.
    if (argc == 8 && !strcmp(argv[2], "--handling")) {
        harness_game_config.modern_handling = !strcmp(argv[3], "1");
        harness_game_config.suspension_damping = !strcmp(argv[4], "1");
        harness_game_config.collision_response = !strcmp(argv[5], "1");
        float sensitivity = SDL_atof(argv[6]), centring = SDL_atof(argv[7]);
        if (sensitivity >= .05f && sensitivity <= 10)
            harness_game_config.steering_sensitivity = sensitivity;
        if (centring >= 0 && centring <= 10)
            harness_game_config.self_centring_speed = centring;
    }
    int ok = SDL_Init(SDL_INIT_VIDEO) && OpenView();
    if (ok) {
        if (SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
            GamepadDefaults(&harness_game_config.bindings);
            SDL3_GamepadHooks(&gHarness_platform);
            SDL3_GamepadRefresh();
            SDL3_GamepadFocus(true);
        }
        Play();
        SDL3_GamepadClose();
    } else {
        fprintf(stderr, "Cannot start circuit: %s\n", SDL_GetError());
    }
    CloseView();
    SDL_Quit();
    return ok ? 0 : 1;
}
