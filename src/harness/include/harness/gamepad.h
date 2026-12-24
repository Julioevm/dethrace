#ifndef HARNESS_GAMEPAD_H
#define HARNESS_GAMEPAD_H

typedef enum {
    kSteer, kAccelerate, kBrake, kHandbrake, kHorn, kShiftDown, kActionCount
} tDriveAction;

// The first 15 standard buttons have the same indices in SDL2 and SDL3.
typedef enum {
    kUnbound = -1,
    kSouth, kEast, kWest, kNorth, kBack, kGuide, kStart,
    kLeftStick, kRightStick, kLeftShoulder, kRightShoulder,
    kPadUp, kPadDown, kPadLeft, kPadRight,
    kLeftTrigger, kRightTrigger, kLeftX, kRightX
} tDriveInput;

typedef struct {
    tDriveInput inputs[kActionCount];
} tDriveBindings;

void GamepadDefaults(tDriveBindings* bindings);
void GamepadBind(tDriveBindings* bindings, const char* action, const char* input);

typedef struct tHarness_gamepad {
    int steering; // -32768 (left) to 32767 (right)
    int camera_x;
    int throttle; // triggers range from 0 to 32767
    int brake;
    int handbrake;
    int horn;
    int change_down;
} tHarness_gamepad;

void GamepadPoll(const tDriveBindings* bindings, int (*read_input)(tDriveInput), tHarness_gamepad* state);

#endif
