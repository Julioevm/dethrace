#include "harness/gamepad.h"
#include <assert.h>

static int read_input(tDriveInput input) {
    switch (input) {
    case kRightX:
        return -20000;
    case kLeftTrigger:
        return 16000;
    case kNorth:
        return 32767;
    default:
        return 0;
    }
}

int main(void) {
    tDriveBindings bindings;
    tHarness_gamepad state;
    GamepadDefaults(&bindings);
    GamepadPoll(&bindings, read_input, &state);
    assert(state.camera_x == -20000);
    assert(state.brake == 16000 && state.steering == 0 && state.throttle == 0);
    GamepadBind(&bindings, "Steer", "RightX");
    GamepadBind(&bindings, "Steer", "South");
    GamepadBind(&bindings, "Accelerate", "North");
    GamepadBind(&bindings, "Brake", "None");
    GamepadBind(&bindings, "Horn", "LeftTrigger");
    GamepadBind(&bindings, "Handbrake", "unknown");
    GamepadPoll(&bindings, read_input, &state);
    assert(state.camera_x == 0);
    assert(state.steering == -20000 && state.brake == 0 && state.throttle == 32767);
    assert(state.horn && !state.handbrake && !state.change_down);
    assert(bindings.inputs[kHandbrake] == kSouth);
    return 0;
}
