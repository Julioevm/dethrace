#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "harness/config.h"
#include "harness/hooks.h"

extern const tPlatform_bootstrap SDL3_bootstrap;

tHarness_game_config harness_game_config;
br_pixelmap* gBack_screen;

void QuitGame(void) {
    abort();
}

static void check_presentation(SDL_Renderer* renderer, int width, int height) {
    int actual_width, actual_height;
    SDL_RendererLogicalPresentation presentation;
    assert(SDL_GetRenderLogicalPresentation(renderer, &actual_width, &actual_height, &presentation));
    assert(actual_width == width && actual_height == height);
    assert(presentation == SDL_LOGICAL_PRESENTATION_LETTERBOX);
}

static bool has_colour(SDL_Renderer* renderer, SDL_Rect region, Uint8 red, Uint8 green, Uint8 blue) {
    SDL_Surface* surface = SDL_RenderReadPixels(renderer, &region);
    bool found = false;
    assert(surface);
    for (int y = 0; y < surface->h && !found; ++y) {
        for (int x = 0; x < surface->w; ++x) {
            Uint8 r, g, b, a;
            assert(SDL_ReadSurfacePixel(surface, x, y, &r, &g, &b, &a));
            if (r == red && g == green && b == blue) {
                found = true;
                break;
            }
        }
    }
    SDL_DestroySurface(surface);
    return found;
}

static bool clock_visible(SDL_Renderer* renderer) {
    return has_colour(renderer, (SDL_Rect){ 555, 22, 170, 64 }, 255, 213, 38);
}

static void push_key(SDL_WindowID window_id, Uint32 type, SDL_Scancode scancode, SDL_Keycode key, SDL_Keymod mod) {
    SDL_Event event = { 0 };
    event.key.type = type;
    event.key.windowID = window_id;
    event.key.scancode = scancode;
    event.key.key = key;
    event.key.mod = mod;
    assert(SDL_PushEvent(&event));
}

typedef struct {
    Uint16 low, high;
} tRumbleProbe;

static bool SDLCALL record_rumble(void* userdata, Uint16 low, Uint16 high) {
    tRumbleProbe* probe = userdata;
    probe->low = low;
    probe->high = high;
    return true;
}

static void send_focus(tHarness_platform* platform, SDL_WindowID window_id, bool focused) {
    SDL_Event event = { 0 };
    event.window.type = focused ? SDL_EVENT_WINDOW_FOCUS_GAINED : SDL_EVENT_WINDOW_FOCUS_LOST;
    event.window.windowID = window_id;
    assert(SDL_PushEvent(&event));
    platform->ProcessWindowMessages();
}

static void press_button(tHarness_platform* platform, SDL_Joystick* joystick, SDL_GamepadButton button, bool down) {
    assert(SDL_SetJoystickVirtualButton(joystick, button, down));
    SDL_UpdateJoysticks();
    platform->ProcessWindowMessages();
}

static void check_virtual_gamepad(tHarness_platform* platform, SDL_WindowID window_id) {
    tRumbleProbe probe = { 0 };
    SDL_VirtualJoystickDesc descriptor;
    SDL_INIT_INTERFACE(&descriptor);
    descriptor.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    descriptor.naxes = 2;
    descriptor.nbuttons = SDL_GAMEPAD_BUTTON_DPAD_RIGHT + 1;
    descriptor.userdata = &probe;
    descriptor.Rumble = record_rumble;
    SDL_JoystickID gamepad_id = SDL_AttachVirtualJoystick(&descriptor);
    assert(gamepad_id);
    platform->ProcessWindowMessages();
    SDL_Gamepad* controller = SDL_GetGamepadFromID(gamepad_id);
    assert(controller);
    SDL_Joystick* joystick = SDL_GetGamepadJoystick(controller);
    assert(joystick);

    send_focus(platform, window_id, true);
    assert(strstr(platform->GetMenuPrompt(1, 1), "ENTER"));
    press_button(platform, joystick, SDL_GAMEPAD_BUTTON_SOUTH, true);
    assert(platform->GetGamepadMenuActions() == kMenuConfirm);
    assert(platform->GetGamepadMenuHeld() == kMenuConfirm);
    assert(!strstr(platform->GetMenuPrompt(1, 1), "ENTER"));
    press_button(platform, joystick, SDL_GAMEPAD_BUTTON_SOUTH, false);
    press_button(platform, joystick, SDL_GAMEPAD_BUTTON_EAST, true);
    press_button(platform, joystick, SDL_GAMEPAD_BUTTON_EAST, false);
    assert(platform->GetGamepadMenuActions() == kMenuBack);

    GamepadDefaults(&harness_game_config.bindings);
    tHarness_gamepad pad = { 0 };
    press_button(platform, joystick, SDL_GAMEPAD_BUTTON_BACK, true);
    platform->GetGamepadState(&pad);
    assert(pad.recovery && !pad.repair);
    press_button(platform, joystick, SDL_GAMEPAD_BUTTON_BACK, false);
    press_button(platform, joystick, SDL_GAMEPAD_BUTTON_NORTH, true);
    platform->GetGamepadState(&pad);
    assert(!pad.recovery && pad.repair);
    press_button(platform, joystick, SDL_GAMEPAD_BUTTON_NORTH, false);
    platform->GetGamepadState(&pad);
    assert(!pad.recovery && !pad.repair);
    assert(!platform->GetGamepadMenuActions());

    press_button(platform, joystick, SDL_GAMEPAD_BUTTON_DPAD_UP, true);
    platform->GetGamepadState(&pad);
    assert(pad.map && !pad.mirror && !pad.cockpit);
    assert(platform->GetGamepadMenuActions() == kMenuUp);
    press_button(platform, joystick, SDL_GAMEPAD_BUTTON_DPAD_UP, false);
    press_button(platform, joystick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, true);
    platform->GetGamepadState(&pad);
    assert(!pad.map && pad.mirror && !pad.cockpit);
    assert(platform->GetGamepadMenuActions() == kMenuDown);
    press_button(platform, joystick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, false);
    press_button(platform, joystick, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, true);
    platform->GetGamepadState(&pad);
    assert(!pad.map && !pad.mirror && pad.cockpit);
    assert(platform->GetGamepadMenuActions() == kMenuRight);
    press_button(platform, joystick, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, false);
    platform->GetGamepadState(&pad);
    assert(!pad.map && !pad.mirror && !pad.cockpit);

    press_button(platform, joystick, SDL_GAMEPAD_BUTTON_RIGHT_STICK, true);
    platform->GetGamepadState(&pad);
    assert(pad.look_back);
    press_button(platform, joystick, SDL_GAMEPAD_BUTTON_RIGHT_STICK, false);
    platform->GetGamepadState(&pad);
    assert(!pad.look_back);

    assert(SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTY, -22000));
    SDL_UpdateJoysticks();
    platform->ProcessWindowMessages();
    assert(platform->GetGamepadMenuActions() == kMenuUp);
    assert(SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTY, 0));
    SDL_UpdateJoysticks();
    platform->ProcessWindowMessages();

    harness_game_config.vibration.impact = 50;
    platform->UpdateGamepadRumble(1.f, 0.f, 0.f);
    assert(probe.low == 32767 && probe.high > 0);
    press_button(platform, joystick, SDL_GAMEPAD_BUTTON_START, true);
    press_button(platform, joystick, SDL_GAMEPAD_BUTTON_START, false);
    assert(platform->GetGamepadMenuActions() == kMenuPause);
    platform->StopGamepadRumble();
    assert(!probe.low && !probe.high);

    platform->UpdateGamepadRumble(1.f, 0.f, 0.f);
    assert(probe.low > 0);
    press_button(platform, joystick, SDL_GAMEPAD_BUTTON_SOUTH, true);
    send_focus(platform, window_id, false);
    assert(!probe.low && !probe.high);
    assert(!platform->GetGamepadMenuActions());
    assert(!platform->GetGamepadMenuHeld());
    platform->UpdateGamepadRumble(1.f, 0.f, 0.f);
    assert(!probe.low && !probe.high);
    send_focus(platform, window_id, true);
    assert(!platform->GetGamepadMenuActions());
    press_button(platform, joystick, SDL_GAMEPAD_BUTTON_SOUTH, false);

    push_key(window_id, SDL_EVENT_KEY_DOWN, SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 0);
    platform->ProcessWindowMessages();
    assert(strstr(platform->GetMenuPrompt(1, 1), "ENTER"));
    push_key(window_id, SDL_EVENT_KEY_UP, SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 0);
    platform->ProcessWindowMessages();

    press_button(platform, joystick, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, true);
    assert(platform->GetGamepadMenuActions() == kMenuRight);
    platform->UpdateGamepadRumble(1.f, 0.f, 0.f);
    assert(probe.low > 0);
    assert(SDL_DetachVirtualJoystick(gamepad_id));
    platform->ProcessWindowMessages();
    assert(!SDL_GetGamepadFromID(gamepad_id));
    assert(!platform->GetGamepadMenuActions() && !platform->GetGamepadMenuHeld());
    assert(strstr(platform->GetMenuPrompt(1, 1), "ENTER"));
}

int main(void) {
    static unsigned char classic_pixels[320 * 200], scene_pixels[1280 * 720];
    br_pixelmap classic = { 0 };
    br_pixelmap scene = { 0 };
    classic.pixels = classic_pixels;
    classic.width = classic.row_bytes = 320;
    classic.height = 200;
    scene.pixels = scene_pixels;
    scene.width = scene.row_bytes = 1280;
    scene.height = 720;
    br_colour palette[256] = { 0 };
    br_uint_32 keys[8];
    tHarness_platform platform = { 0 };

    DisplayResolution(&harness_game_config.display, "1280x720");
    harness_game_config.modern_handling = 1;
    harness_game_config.controller_navigation = 1;
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    assert(SDL3_bootstrap.init(&platform) == 0);
    platform.CreateWindow_("SDL 3 smoke test", classic.width, classic.height, eWindow_type_software);
    assert(harness_game_config.display.scene_enabled);

    int count;
    SDL_Window** windows = SDL_GetWindows(&count);
    assert(windows && count == 1);
    SDL_Window* window = windows[0];
    SDL_free(windows);
    SDL_Renderer* renderer = SDL_GetRenderer(window);
    assert(renderer);

    platform.PaletteChanged(palette);
    platform.Swap(&classic);
    check_presentation(renderer, 320, 200);
    platform.Swap(&scene);
    check_presentation(renderer, 1280, 720);
    assert(!clock_visible(renderer));
    tRaceHud hud = { 0 };
    hud.timer_ms = 27000;
    hud.speed_mph = 123;
    hud.rev_fraction = .5f;
    harness_game_config.hud.scale = HUD_DEFAULT_SCALE;
    harness_game_config.hud.safe_area = HUD_DEFAULT_SAFE_AREA;
    platform.SetRaceHud(&hud);
    platform.Swap(&scene);
    check_presentation(renderer, 1280, 720);
    assert(clock_visible(renderer));
    // Sample the inside of the dial, away from the hub and the redline.
    assert(has_colour(renderer, (SDL_Rect){ 110, 571, 42, 37 }, 255, 43, 26));
    assert(has_colour(renderer, (SDL_Rect){ 175, 631, 114, 48 }, 156, 255, 45));
    assert(has_colour(renderer, (SDL_Rect){ 1133, 94, 108, 86 }, 57, 245, 139));
    platform.PaletteChanged(palette);
    assert(clock_visible(renderer));
    platform.Swap(&scene);
    assert(!clock_visible(renderer));
    platform.Swap(&classic);
    check_presentation(renderer, 320, 200);

    SDL_WindowID window_id = SDL_GetWindowID(window);
    push_key(window_id, SDL_EVENT_KEY_DOWN, SDL_SCANCODE_UNKNOWN, SDLK_UNKNOWN, 0);
    push_key(window_id, SDL_EVENT_KEY_DOWN, SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 0);
    platform.ProcessWindowMessages();
    platform.GetKeyboardState(keys);
    assert(keys[0] == 2u); // Escape is PC scancode 1.
    push_key(window_id, SDL_EVENT_KEY_UP, SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 0);
    push_key(window_id, SDL_EVENT_KEY_DOWN, SDL_SCANCODE_RETURN, SDLK_RETURN, SDL_KMOD_LALT);
    push_key(window_id, SDL_EVENT_KEY_UP, SDL_SCANCODE_RETURN, SDLK_RETURN, SDL_KMOD_LALT);
    platform.ProcessWindowMessages();
    platform.GetKeyboardState(keys);
    assert(keys[0] == 0);
    assert(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN);

    int connected_gamepads;
    SDL_JoystickID* gamepads = SDL_GetGamepads(&connected_gamepads);
    assert(gamepads);
    SDL_free(gamepads);

    if (connected_gamepads == 0) {
        check_virtual_gamepad(&platform, window_id);
    }

    platform.DestroyWindow();
    assert(!SDL_WasInit(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD));
    return 0;
}
