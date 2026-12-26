#ifndef HARNESS_GAMEPAD_H
#define HARNESS_GAMEPAD_H

typedef enum {
    kSteer, kAccelerate, kBrake, kHandbrake, kHorn, kShiftDown, kRecovery, kRepair,
    kMap, kMirror, kCockpit, kLookBack, kActionCount
} tDriveAction;

// The standard button values match SDL_GamepadButton.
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
    int recovery;
    int repair;
    int map;
    int mirror;
    int cockpit;
    int look_back;
} tHarness_gamepad;

void GamepadPoll(const tDriveBindings* bindings, int (*read_input)(tDriveInput), tHarness_gamepad* state);
// -1 for left, 1 for right, 0 for a centred stick.
int GamepadCockpitLook(const tHarness_gamepad* state, int previous);

enum {
    kMenuUp = 1u << 0,
    kMenuDown = 1u << 1,
    kMenuLeft = 1u << 2,
    kMenuRight = 1u << 3,
    kMenuConfirm = 1u << 4,
    kMenuBack = 1u << 5,
    kMenuPause = 1u << 6,
    kMenuDirections = kMenuUp | kMenuDown | kMenuLeft | kMenuRight,
    kMenuButtons = kMenuConfirm | kMenuBack | kMenuPause,
};

typedef struct {
    unsigned int held;
    unsigned int blocked;
    unsigned int pressed;
    unsigned int last_direction_time;
    unsigned int repeat_delay;
} tGamepadMenu;

void GamepadMenuReset(tGamepadMenu* menu, unsigned int held);
void GamepadMenuUpdate(tGamepadMenu* menu, unsigned int held, unsigned int now);
unsigned int GamepadMenuActions(tGamepadMenu* menu, unsigned int now);

typedef struct {
    int impact;
    int terrain;
    int traction;
} tGamepadVibration;

typedef struct {
    unsigned short low;
    unsigned short high;
} tGamepadMotors;

tGamepadMotors GamepadRumbleMix(const tGamepadVibration* settings, float impact, float terrain, float traction);

#endif
