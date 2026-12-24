#include "harness/gamepad.h"
#include <string.h>

void GamepadDefaults(tDriveBindings* bindings) {
    static const tDriveBindings defaults = { { kLeftX, kRightTrigger, kLeftTrigger, kSouth, kEast, kWest } };
    *bindings = defaults;
}

void GamepadBind(tDriveBindings* bindings, const char* action, const char* input) {
    static const char* const actions[] = { "Steer", "Accelerate", "Brake", "Handbrake", "Horn", "ShiftDown" };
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
}
