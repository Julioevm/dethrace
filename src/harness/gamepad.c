#include "harness/gamepad.h"
#include <string.h>

void GamepadDefaults(tDriveBindings* bindings) {
    static const tDriveBindings defaults = { { kLeftX, kRightTrigger, kLeftTrigger, kSouth, kEast, kWest, kBack, kNorth, kPadUp, kPadDown, kPadRight, kRightStick } };
    *bindings = defaults;
}

void GamepadBind(tDriveBindings* bindings, const char* action, const char* input) {
    static const char* const actions[] = { "Steer", "Accelerate", "Brake", "Handbrake", "Horn", "ShiftDown", "Recovery", "Repair", "Map", "Mirror", "Cockpit", "LookBack" };
    static const char* const inputs[] = {
        "South", "East", "West", "North", "Back", "Guide", "Start",
        "LeftStick", "RightStick", "LeftShoulder", "RightShoulder",
        "Up", "Down", "Left", "Right", "LeftTrigger", "RightTrigger", "LeftX", "RightX"
    };
    for (int i = 0; i < kActionCount; ++i) {
        if (strcmp(action, actions[i]) != 0) {
            continue;
        }
        if (strcmp(input, "None") == 0) {
            bindings->inputs[i] = kUnbound;
        }
        for (int j = kSouth; j <= kRightX; ++j) {
            if ((i == kSteer) == (j >= kLeftX) && strcmp(input, inputs[j]) == 0) {
                bindings->inputs[i] = (tDriveInput)j;
                return;
            }
        }
        return;
    }
}

void GamepadPoll(const tDriveBindings* bindings, int (*read_input)(tDriveInput), tHarness_gamepad* state) {
    const tDriveInput* inputs = bindings->inputs;
    state->steering = read_input(inputs[kSteer]);
    state->camera_x = inputs[kSteer] == kRightX ? 0 : read_input(kRightX);
    state->throttle = read_input(inputs[kAccelerate]);
    state->brake = read_input(inputs[kBrake]);
    state->handbrake = read_input(inputs[kHandbrake]) > 1024;
    state->horn = read_input(inputs[kHorn]) > 1024;
    state->change_down = read_input(inputs[kShiftDown]) > 1024;
    state->recovery = read_input(inputs[kRecovery]) > 1024;
    state->repair = read_input(inputs[kRepair]) > 1024;
    state->map = read_input(inputs[kMap]) > 1024;
    state->mirror = read_input(inputs[kMirror]) > 1024;
    state->cockpit = read_input(inputs[kCockpit]) > 1024;
    state->look_back = read_input(inputs[kLookBack]) > 1024;
}

int GamepadCockpitLook(const tHarness_gamepad* state, int previous) {
    // Engage at half travel and release at a quarter to avoid jitter.
    int x = state->camera_x;
    if (state->look_back) {
        return 0;
    }
    if (x <= -16384 || (previous < 0 && x <= -8192)) {
        return -1;
    }
    if (x >= 16384 || (previous > 0 && x >= 8192)) {
        return 1;
    }
    return 0;
}

void GamepadMenuReset(tGamepadMenu* menu, unsigned int held) {
    memset(menu, 0, sizeof(*menu));
    menu->blocked = held;
}

void GamepadMenuUpdate(tGamepadMenu* menu, unsigned int held, unsigned int now) {
    menu->blocked &= held;
    held &= ~menu->blocked;
    if ((held ^ menu->held) & kMenuDirections) {
        menu->last_direction_time = now;
        menu->repeat_delay = 350;
    }
    menu->pressed |= held & ~menu->held;
    menu->held = held;
}

unsigned int GamepadMenuActions(tGamepadMenu* menu, unsigned int now) {
    unsigned int actions = menu->pressed;
    menu->pressed = 0;
    if ((menu->held & kMenuDirections) && now - menu->last_direction_time >= menu->repeat_delay) {
        actions |= menu->held & kMenuDirections;
        menu->last_direction_time = now;
        menu->repeat_delay = 110;
    }
    return actions;
}

static float unit_strength(float value) {
    return value > 0.f ? (value < 1.f ? value : 1.f) : 0.f;
}

tGamepadMotors GamepadRumbleMix(const tGamepadVibration* settings, float impact, float terrain, float traction) {
    tGamepadMotors motors;
    impact = unit_strength(impact) * settings->impact / 100.f;
    terrain = unit_strength(terrain) * settings->terrain / 100.f;
    traction = unit_strength(traction) * settings->traction / 100.f;
    motors.low = (unsigned short)(65535.f * unit_strength(impact + .38f * terrain + .08f * traction));
    motors.high = (unsigned short)(65535.f * unit_strength(.63f * impact + .23f * terrain + .52f * traction));
    return motors;
}
