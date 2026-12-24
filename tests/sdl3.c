#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdlib.h>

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

static bool panel_visible(SDL_Renderer* renderer) {
    SDL_Surface* surface = SDL_RenderReadPixels(renderer, NULL);
    Uint8 r, g, b, a;
    assert(surface);
    assert(SDL_ReadSurfacePixel(surface, 635, 22, &r, &g, &b, &a));
    SDL_DestroySurface(surface);
    return r == 255 && g == 146 && b == 61;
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
    assert(!panel_visible(renderer));
    tRaceHud hud = { 0 };
    hud.timer_ms = 27000;
    harness_game_config.hud.scale = HUD_DEFAULT_SCALE;
    harness_game_config.hud.safe_area = HUD_DEFAULT_SAFE_AREA;
    platform.SetRaceHud(&hud);
    platform.Swap(&scene);
    check_presentation(renderer, 1280, 720);
    assert(panel_visible(renderer));
    platform.PaletteChanged(palette);
    assert(panel_visible(renderer));
    platform.Swap(&scene);
    assert(!panel_visible(renderer));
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

    SDL_VirtualJoystickDesc joystick;
    SDL_INIT_INTERFACE(&joystick);
    joystick.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    joystick.naxes = 1;
    joystick.nbuttons = 1;
    SDL_JoystickID gamepad_id = SDL_AttachVirtualJoystick(&joystick);
    assert(gamepad_id);
    platform.ProcessWindowMessages();
    if (connected_gamepads == 0) {
        assert(SDL_GetGamepadFromID(gamepad_id));
    }
    assert(SDL_DetachVirtualJoystick(gamepad_id));
    platform.ProcessWindowMessages();
    assert(!SDL_GetGamepadFromID(gamepad_id));

    platform.DestroyWindow();
    assert(!SDL_WasInit(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD));
    return 0;
}
