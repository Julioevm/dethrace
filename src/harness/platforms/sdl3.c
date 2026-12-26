#include <SDL3/SDL.h>
#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>

#include "harness.h"
#include "harness/config.h"
#include "harness/hooks.h"
#include "harness/trace.h"
#include "sdl3_gamepad.h"
#include "sdl3_hud.h"
#include "sdl3_scancode_map.h"

SDL_COMPILE_TIME_ASSERT(sdl3_platform_requires_SDL3, SDL_MAJOR_VERSION == 3);

static SDL_Window* window;
static SDL_Renderer* renderer;
static SDL_Texture* screen_texture;
static SDL_Texture* scene_texture;
static uint32_t converted_palette[256];
static br_pixelmap* last_screen_src;
static const tRaceHud* next_race_hud;
static tSDL3Hud race_hud;

static SDL_GLContext gl_context;

static int render_width, render_height;
static int classic_width, classic_height;
static double frame_deadline;

static void (*gKeyHandler_func)(void);

// 32 bytes, 1 bit per key. Matches dos executable behavior
static br_uint_32 key_state[8];

static struct {
    int x, y;
    float scale_x, scale_y;
} viewport;

// Callbacks back into original game code
extern void QuitGame(void);
extern br_pixelmap* gBack_screen;

static void limit_fps(void) {
    double frequency = (double)SDL_GetPerformanceFrequency();
    double now = SDL_GetPerformanceCounter() / frequency;
    double wait = FrameWait(&frame_deadline, now, harness_game_config.fps);
    if (wait > 0.) {
        SDL_Delay((Uint32)(wait * 1000. + 0.5));
    }
}

static SDL_Rect display_bounds(void) {
    SDL_Rect bounds = { 0 };
    int index = harness_game_config.display.monitor;
    int count = 0;
    SDL_DisplayID* ids = SDL_GetDisplays(&count);
    if (ids && count > 0) {
        SDL_GetDisplayBounds(ids[index >= 0 && index < count ? index : 0], &bounds);
    }
    SDL_free(ids);
    return bounds;
}

static void configure_window(SDL_Rect bounds, int w, int h) {
    if (bounds.w && bounds.h) {
        SDL_SetWindowPosition(window, bounds.x + (bounds.w - w) / 2, bounds.y + (bounds.h - h) / 2);
    }
    if (harness_game_config.start_full_screen) {
        SDL_SetWindowFullscreen(window, true);
    }
}

static void create_scene_texture(void) {
    tDisplayOptions* options = &harness_game_config.display;
    classic_width = render_width;
    classic_height = render_height;
    if (options->width) {
        scene_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
            SDL_TEXTUREACCESS_STREAMING, options->width, options->height);
        if (scene_texture && SDL_SetTextureScaleMode(scene_texture, SDL_SCALEMODE_NEAREST)) {
            options->scene_enabled = 1;
        } else {
            LOG_WARN2("Using classic resolution: %s", SDL_GetError());
            if (scene_texture) {
                SDL_DestroyTexture(scene_texture);
                scene_texture = NULL;
            }
            options->width = options->height = 0;
        }
    }
}

static void present_software(br_pixelmap* buffer, const tRaceHud* hud, bool palette_refresh) {
    int w = buffer->width;
    int h = buffer->height;
    int pitch;
    void* pixels;
    SDL_Texture* texture = screen_texture;
    if (scene_texture && w == harness_game_config.display.width && h == harness_game_config.display.height) {
        texture = scene_texture;
    } else if (w != classic_width || h != classic_height) {
        return;
    }
    if (render_width != w || render_height != h) {
        render_width = w;
        render_height = h;
        SDL_SetRenderLogicalPresentation(renderer, w, h, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    }
    if (!SDL_LockTexture(texture, NULL, &pixels, &pitch)) {
        return;
    }
    for (int y = 0; y < h; ++y) {
        const Uint8* src = (Uint8*)buffer->pixels + y * buffer->row_bytes;
        Uint32* dst = (Uint32*)((Uint8*)pixels + y * pitch);
        for (int x = 0; x < w; ++x) {
            dst[x] = converted_palette[src[x]];
        }
    }
    SDL_UnlockTexture(texture);
    if (!palette_refresh) {
        SDL3_HudSetFrame(renderer, &race_hud, hud, converted_palette);
    }
    SDL_RenderClear(renderer);
    bool drew_hud = SDL3_HudDraw(renderer, &race_hud, &harness_game_config.hud, texture, w, h);
    if (!drew_hud) {
        SDL_RenderTexture(renderer, texture, NULL, NULL);
    }
    limit_fps();
    SDL_RenderPresent(renderer);
    if (drew_hud) {
        // Keep the game-coordinate transform available between frames for input.
        SDL_SetRenderLogicalPresentation(renderer, w, h, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    }
    last_screen_src = buffer;
}

static void calculate_viewport(int window_width, int window_height) {
    int vp_width, vp_height;
    float target_aspect_ratio;
    float aspect_ratio;

    if (!gBack_screen || window_width <= 0 || window_height <= 0) {
        return;
    }
    aspect_ratio = (float)window_width / window_height;
    target_aspect_ratio = (float)gBack_screen->width / gBack_screen->height;

    vp_width = window_width;
    vp_height = window_height;
    if (aspect_ratio != target_aspect_ratio) {
        if (aspect_ratio > target_aspect_ratio) {
            vp_width = window_height * target_aspect_ratio + .5f;
        } else {
            vp_height = window_width / target_aspect_ratio + .5f;
        }
    }
    viewport.x = (window_width - vp_width) / 2;
    viewport.y = (window_height - vp_height) / 2;
    viewport.scale_x = (float)vp_width / gBack_screen->width;
    viewport.scale_y = (float)vp_height / gBack_screen->height;
}

static int SDL3_Harness_SetWindowPos(void* hWnd, int x, int y, int nWidth, int nHeight) {
    // SDL_SetWindowPosition(hWnd, x, y);
    if (nWidth == 320 && nHeight == 200) {
        nWidth = 640;
        nHeight = 400;
    }
    SDL_SetWindowSize(hWnd, nWidth, nHeight);
    return 0;
}

static void SDL3_Harness_DestroyWindow(void) {
    if (gl_context) {
        SDL_GL_DestroyContext(gl_context);
        gl_context = NULL;
    }
    if (renderer) {
        SDL_DestroyRenderer(renderer);
        renderer = NULL;
        screen_texture = NULL;
        scene_texture = NULL;
        last_screen_src = NULL;
        next_race_hud = NULL;
        memset(&race_hud, 0, sizeof(race_hud));
    }
    if (window != NULL) {
        SDL_DestroyWindow(window);
    }
    SDL3_GamepadClose();
    SDL3_GamepadFocus(false);
    SDL_Quit();
    window = NULL;
    memset(key_state, 0, sizeof(key_state));
}

// Checks whether the `flag_check` is the only modifier applied.
static int is_only_key_modifier(SDL_Keymod modifier_flags, SDL_Keymod flag_check) {
    return (modifier_flags & flag_check) && (modifier_flags & (SDL_KMOD_CTRL | SDL_KMOD_SHIFT | SDL_KMOD_ALT | SDL_KMOD_GUI)) == (modifier_flags & flag_check);
}

static void SDL3_Harness_ProcessWindowMessages(void) {
    SDL_Event event;

    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        case SDL_EVENT_GAMEPAD_ADDED:
        case SDL_EVENT_GAMEPAD_REMOVED:
            SDL3_GamepadRefresh();
            break;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        case SDL_EVENT_GAMEPAD_BUTTON_UP:
        case SDL_EVENT_GAMEPAD_AXIS_MOTION:
            SDL3_GamepadEvent(&event);
            break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            if (event.window.windowID == SDL_GetWindowID(window)) {
                SDL3_GamepadFocus(event.type == SDL_EVENT_WINDOW_FOCUS_GAINED);
                if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
                    memset(key_state, 0, sizeof(key_state));
                    if (gKeyHandler_func) {
                        gKeyHandler_func();
                    }
                }
            }
            break;
        case SDL_EVENT_MOUSE_MOTION:
            if (event.motion.windowID == SDL_GetWindowID(window) && (event.motion.xrel || event.motion.yrel)) {
                SDL3_GamepadKeyboardOrMouseUsed();
            }
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            if (event.button.windowID == SDL_GetWindowID(window)) {
                SDL3_GamepadKeyboardOrMouseUsed();
            }
            break;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            if (event.key.windowID != SDL_GetWindowID(window)) {
                continue;
            }
            if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
                SDL3_GamepadKeyboardOrMouseUsed();
            }
            if (event.key.key == SDLK_RETURN) {
                if (event.key.type == SDL_EVENT_KEY_DOWN) {
                    if (event.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_SHIFT | SDL_KMOD_ALT | SDL_KMOD_GUI)) {
                        // Ignore keydown of RETURN when used together with some modifier
                        break;
                    }
                } else if (is_only_key_modifier(event.key.mod, SDL_KMOD_ALT)) {
                    SDL_SetWindowFullscreen(window, !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN));
                }
            }

            // Map incoming SDL scancode to PC scan code as used by game code
            unsigned int scancode = event.key.scancode;
            if (scancode >= SDL_SCANCODE_COUNT || sdl_scancode_map[scancode] == 0) {
                break;
            }
            int dethrace_scancode = sdl_scancode_map[scancode];
            br_uint_32 key_mask = 1u << (dethrace_scancode & 0x1F);
            if (event.type == SDL_EVENT_KEY_DOWN) {
                key_state[dethrace_scancode >> 5] |= key_mask;
            } else {
                key_state[dethrace_scancode >> 5] &= ~key_mask;
            }
            if (gKeyHandler_func) {
                gKeyHandler_func();
            }
            break;

        case SDL_EVENT_WINDOW_RESIZED:
            calculate_viewport(event.window.data1, event.window.data2);
            break;

        case SDL_EVENT_QUIT:
            QuitGame();
        }
    }
}

static void SDL3_Harness_SetKeyHandler(void (*handler_func)(void)) {
    gKeyHandler_func = handler_func;
}

static void SDL3_Harness_GetKeyboardState(br_uint_32* buffer) {
    memcpy(buffer, key_state, sizeof(key_state));
}

static int SDL3_Harness_GetMouseButtons(int* pButton1, int* pButton2) {
    if (SDL_GetMouseFocus() != window) {
        *pButton1 = 0;
        *pButton2 = 0;
        return 0;
    }
    SDL_MouseButtonFlags state = SDL_GetMouseState(NULL, NULL);
    *pButton1 = state & SDL_BUTTON_LMASK;
    *pButton2 = state & SDL_BUTTON_RMASK;
    return 0;
}

static int SDL3_Harness_GetMousePosition(int* pX, int* pY) {
    float fWX, fWY;
    float fX, fY;

    if (SDL_GetMouseFocus() != window) {
        return 0;
    }
    SDL_GetMouseState(&fWX, &fWY);
    if (renderer != NULL) {
        // software renderer
        if (!SDL_RenderCoordinatesFromWindow(renderer, fWX, fWY, &fX, &fY)) {
            return 0;
        }
    } else {
        // Map the stretched OpenGL window to the game's coordinate space.
        int window_width, window_height;
        if (!SDL_GetWindowSize(window, &window_width, &window_height) || window_width <= 0 || window_height <= 0) {
            return 0;
        }
        fX = fWX * (640.0f / window_width);
        fY = fWY * (480.0f / window_height);
    }
    *pX = (int)fX;
    *pY = (int)fY;
    return 0;
}

static int SDL3_Harness_ShowErrorMessage(char* title, char* message) {
    fprintf(stderr, "%s", message);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title, message, window);
    return 0;
}

static void SDL3_Harness_CreateWindow(const char* title, int width, int height, tHarness_window_type window_type) {
    int window_width, window_height;
    SDL_Rect bounds;
    tDisplayOptions* options = &harness_game_config.display;
    SDL_WindowFlags extra_window_flags = SDL_WINDOW_RESIZABLE;

    render_width = width;
    render_height = height;

    window_width = width;
    window_height = height;

    // special case lores and make a bigger window
    if (width == 320 && height == 200) {
        window_width = 640;
        window_height = 480;
    }

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        LOG_PANIC2("SDL_INIT_VIDEO error: %s", SDL_GetError());
    }

    options->scene_enabled = 0;
    bounds = display_bounds();
    DisplaySize(options, bounds.w, bounds.h);
    if (options->width && !harness_game_config.start_full_screen && window_type == eWindow_type_software) {
        window_width = options->width;
        window_height = options->height;
    }
    frame_deadline = 0.;
    last_screen_src = NULL;
    scene_texture = NULL;
    gl_context = NULL;
    renderer = NULL;

    if (window_type == eWindow_type_opengl) {
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);

        window = SDL_CreateWindow(title,
            window_width, window_height,
            extra_window_flags | SDL_WINDOW_OPENGL);

        if (window == NULL) {
            LOG_PANIC2("Failed to create window: %s", SDL_GetError());
        }
        configure_window(bounds, window_width, window_height);
        gl_context = SDL_GL_CreateContext(window);

        if (gl_context == NULL) {
            // FIXME: recreate window (perhaps first create a hidden window)
            LOG_WARN2("Failed to create OpenGL core profile: %s. Trying OpenGLES...", SDL_GetError());
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
            gl_context = SDL_GL_CreateContext(window);
        }
        if (gl_context == NULL) {
            LOG_PANIC2("Failed to create OpenGL context: %s", SDL_GetError());
        }
        SDL_GL_SetSwapInterval(options->vsync);

    } else {
        window = SDL_CreateWindow(title,
            window_width, window_height,
            extra_window_flags);
        if (window == NULL) {
            LOG_PANIC2("Failed to create window: %s", SDL_GetError());
        }

        configure_window(bounds, window_width, window_height);
        renderer = SDL_CreateRenderer(window, NULL);
        if (renderer == NULL) {
            LOG_PANIC2("Failed to create renderer: %s", SDL_GetError());
        }
        SDL_SetRenderVSync(renderer, options->vsync);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
        SDL_SetRenderLogicalPresentation(renderer, render_width, render_height, SDL_LOGICAL_PRESENTATION_LETTERBOX);

        screen_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, width, height);
        if (screen_texture == NULL) {
            const SDL_PixelFormat* renderer_formats = NULL;
            SDL_PropertiesID renderer_props = SDL_GetRendererProperties(renderer);
            if (renderer_props) {
                renderer_formats = SDL_GetPointerProperty(renderer_props, SDL_PROP_RENDERER_TEXTURE_FORMATS_POINTER, NULL);
                if (renderer_formats) {
                    for (Uint32 i = 0; renderer_formats[i] != SDL_PIXELFORMAT_UNKNOWN; i++) {
                        LOG_INFO2("%s\n", SDL_GetPixelFormatName(renderer_formats[i]));
                    }
                }
            }
            LOG_PANIC2("Failed to create renderer texture (%s)", SDL_GetError());
        }
        if (!SDL_SetTextureScaleMode(screen_texture, SDL_SCALEMODE_NEAREST)) {
            LOG_PANIC2("Failed to set texture scale mode: %s", SDL_GetError());
        }
        create_scene_texture();
    }

    if ((harness_game_config.controller_navigation || harness_game_config.modern_handling
            || harness_game_config.bindings.inputs[kLookBack] != kUnbound
            || harness_game_config.vibration.impact || harness_game_config.vibration.terrain || harness_game_config.vibration.traction
            || (harness_game_config.chase_preset != eChaseClassic && harness_game_config.chase_orbit))
        && SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
        SDL3_GamepadRefresh();
    }
    SDL3_GamepadFocus((SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) != 0);
    SDL_HideCursor();

    viewport.x = 0;
    viewport.y = 0;
    viewport.scale_x = 1;
    viewport.scale_y = 1;
    if (SDL_GetWindowSize(window, &window_width, &window_height)) {
        calculate_viewport(window_width, window_height);
    }
}

static void SDL3_Harness_SetRaceHud(const tRaceHud* hud) {
    next_race_hud = hud;
}

static void SDL3_Harness_Swap(br_pixelmap* back_buffer) {
    const tRaceHud* hud = next_race_hud;
    next_race_hud = NULL;
    SDL3_Harness_ProcessWindowMessages();
    if (gl_context != NULL) {
        limit_fps();
        SDL_GL_SwapWindow(window);
    } else {
        present_software(back_buffer, hud, false);
    }
}

static void SDL3_Harness_PaletteChanged(br_colour entries[256]) {
    for (int i = 0; i < 256; i++) {
        converted_palette[i] = (0xffu << 24 | BR_RED(entries[i]) << 16 | BR_GRN(entries[i]) << 8 | BR_BLU(entries[i]));
    }
    if (last_screen_src != NULL) {
        SDL3_Harness_ProcessWindowMessages();
        present_software(last_screen_src, NULL, true);
    }
}

static void SDL3_Harness_GetViewport(int* x, int* y, float* width_multipler, float* height_multiplier) {
    *x = viewport.x;
    *y = viewport.y;
    *width_multipler = viewport.scale_x;
    *height_multiplier = viewport.scale_y;
}

static uint32_t SDL3_Harness_GetTicks(void) {
    return SDL_GetTicks();
}

static int SDL3_Harness_ShowCursor(int show) {
    if (show) {
        SDL_ShowCursor();
    } else {
        SDL_HideCursor();
    }
    return 0;
}

static void* SDL3_Harness_GL_GetProcAddress(const char* name) {
    return (void*)SDL_GL_GetProcAddress(name);
}

static int SDL3_Harness_Platform_Init(tHarness_platform* platform) {
    SDL_SetMainReady();
    platform->ProcessWindowMessages = SDL3_Harness_ProcessWindowMessages;
    platform->Sleep = SDL_Delay;
    platform->GetTicks = SDL3_Harness_GetTicks;
    platform->ShowCursor = SDL3_Harness_ShowCursor;
    platform->SetWindowPos = SDL3_Harness_SetWindowPos;
    platform->DestroyWindow = SDL3_Harness_DestroyWindow;
    platform->SetKeyHandler = SDL3_Harness_SetKeyHandler;
    SDL3_GamepadHooks(platform);
    platform->GetKeyboardState = SDL3_Harness_GetKeyboardState;
    platform->GetMousePosition = SDL3_Harness_GetMousePosition;
    platform->GetMouseButtons = SDL3_Harness_GetMouseButtons;
    platform->ShowErrorMessage = SDL3_Harness_ShowErrorMessage;

    platform->CreateWindow_ = SDL3_Harness_CreateWindow;
    platform->Swap = SDL3_Harness_Swap;
    platform->SetRaceHud = SDL3_Harness_SetRaceHud;
    platform->PaletteChanged = SDL3_Harness_PaletteChanged;
    platform->GL_GetProcAddress = SDL3_Harness_GL_GetProcAddress;
    platform->GetViewport = SDL3_Harness_GetViewport;
    return 0;
}

const tPlatform_bootstrap SDL3_bootstrap = {
    "sdl3",
    "SDL3 video backend (libsdl.org)",
    ePlatform_cap_software | ePlatform_cap_opengl,
    SDL3_Harness_Platform_Init,
};
