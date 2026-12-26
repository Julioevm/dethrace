#ifdef NDEBUG
#undef NDEBUG
#endif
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

static void check_cockpit_look(void) {
    tHarness_gamepad pad = { 0 };
    pad.camera_x = -12000;
    assert(GamepadCockpitLook(&pad, 0) == 0);
    pad.camera_x = -32768;
    assert(GamepadCockpitLook(&pad, 0) == -1);
    pad.camera_x = -12000;
    assert(GamepadCockpitLook(&pad, -1) == -1);
    pad.camera_x = 20000;
    assert(GamepadCockpitLook(&pad, -1) == 1);
    pad.camera_x = 9000;
    assert(GamepadCockpitLook(&pad, 1) == 1);
    pad.camera_x = 5000;
    assert(GamepadCockpitLook(&pad, 1) == 0);
    pad.camera_x = 32767;
    pad.look_back = 1;
    assert(GamepadCockpitLook(&pad, 1) == 0);
    pad.look_back = 0;
    assert(GamepadCockpitLook(&pad, 0) == 1);
    pad.camera_x = 0;
    assert(GamepadCockpitLook(&pad, -1) == 0);
}

static void check_menu(void) {
    tGamepadMenu menu;
    GamepadMenuReset(&menu, kMenuConfirm);
    GamepadMenuUpdate(&menu, kMenuConfirm, 100);
    assert(!GamepadMenuActions(&menu, 100));
    GamepadMenuUpdate(&menu, 0, 110);
    GamepadMenuUpdate(&menu, kMenuConfirm, 120);
    GamepadMenuUpdate(&menu, 0, 130);
    assert(GamepadMenuActions(&menu, 130) == kMenuConfirm);
    assert(!GamepadMenuActions(&menu, 150));

    GamepadMenuUpdate(&menu, kMenuDown | kMenuBack, 200);
    assert(GamepadMenuActions(&menu, 200) == (kMenuDown | kMenuBack));
    assert(!GamepadMenuActions(&menu, 549));
    assert(GamepadMenuActions(&menu, 550) == kMenuDown);
    assert(!GamepadMenuActions(&menu, 659));
    assert(GamepadMenuActions(&menu, 660) == kMenuDown);
    GamepadMenuReset(&menu, kMenuDown);
    GamepadMenuUpdate(&menu, kMenuDown, 700);
    assert(!GamepadMenuActions(&menu, 1100));
}

static void check_vibration(void) {
    tGamepadVibration settings = { 0, 0, 0 };
    tGamepadMotors motors = GamepadRumbleMix(&settings, 1.f, 1.f, 1.f);
    assert(!motors.low && !motors.high);
    settings.impact = 100;
    motors = GamepadRumbleMix(&settings, 1.f, 0.f, 0.f);
    assert(motors.low == 65535 && motors.high > 40000);
    settings.impact = 50;
    motors = GamepadRumbleMix(&settings, 1.f, 0.f, 0.f);
    assert(motors.low == 32767);
    settings.terrain = 100;
    motors = GamepadRumbleMix(&settings, 0.f, 1.f, 0.f);
    assert(motors.low > motors.high && motors.high);
    settings.traction = 100;
    motors = GamepadRumbleMix(&settings, 0.f, 0.f, 1.f);
    assert(motors.low < motors.high && motors.low);
}

int main(void) {
    tDriveBindings bindings;
    tHarness_gamepad state;
    GamepadDefaults(&bindings);
    GamepadPoll(&bindings, read_input, &state);
    assert(state.camera_x == -20000);
    assert(GamepadCockpitLook(&state, 0) == -1);
    assert(bindings.inputs[kLookBack] == kRightStick && !state.look_back);
    assert(bindings.inputs[kRecovery] == kBack && !state.recovery && state.repair);
    GamepadBind(&bindings, "Recovery", "LeftTrigger");
    GamepadBind(&bindings, "Repair", "None");
    GamepadPoll(&bindings, read_input, &state);
    assert(state.recovery && !state.repair);
    assert(state.brake == 16000 && state.steering == 0 && state.throttle == 0);
    GamepadBind(&bindings, "Steer", "RightX");
    GamepadBind(&bindings, "Steer", "South");
    GamepadBind(&bindings, "Accelerate", "North");
    GamepadBind(&bindings, "Brake", "None");
    GamepadBind(&bindings, "Horn", "LeftTrigger");
    GamepadBind(&bindings, "LookBack", "LeftTrigger");
    GamepadBind(&bindings, "Handbrake", "unknown");
    GamepadPoll(&bindings, read_input, &state);
    assert(state.camera_x == 0);
    assert(state.look_back);
    assert(state.steering == -20000 && state.brake == 0 && state.throttle == 32767);
    assert(state.horn && !state.handbrake && !state.change_down);
    assert(bindings.inputs[kHandbrake] == kSouth);
    GamepadBind(&bindings, "LookBack", "None");
    GamepadPoll(&bindings, read_input, &state);
    assert(!state.look_back);
    assert(GamepadCockpitLook(&state, 0) == 0);
    check_cockpit_look();
    check_menu();
    check_vibration();
    return 0;
}
