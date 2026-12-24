// Shared by the SDL2 and SDL3 translation units after loading their symbol tables.
#define SDLX(name) STR_JOIN(SYMBOL_PREFIX, name)

static SDL_Texture* scene_texture;
static int classic_width, classic_height;
static double frame_deadline;

static void limit_fps(void) {
    double frequency = (double)SDLX(GetPerformanceFrequency)();
    double now = SDLX(GetPerformanceCounter)() / frequency;
    double wait = FrameWait(&frame_deadline, now, harness_game_config.fps);
    if (wait > 0.) {
        SDLX(Delay)((Uint32)(wait * 1000. + 0.5));
    }
}

static SDL_Rect display_bounds(void) {
    SDL_Rect bounds = { 0 };
    int index = harness_game_config.display.monitor;
#if SDL_MAJOR_VERSION == 2
    if (SDL2_GetDisplayBounds(index, &bounds) != 0) {
        SDL2_GetDisplayBounds(0, &bounds);
    }
#else
    int count = 0;
    SDL_DisplayID* ids = SDL3_GetDisplays(&count);
    if (ids && count > 0) {
        SDL3_GetDisplayBounds(ids[index < count ? index : 0], &bounds);
    }
    SDL3_free(ids);
#endif
    return bounds;
}

static void configure_window(SDL_Rect bounds, int w, int h) {
    if (bounds.w && bounds.h) {
        SDLX(SetWindowPosition)(window, bounds.x + (bounds.w - w) / 2, bounds.y + (bounds.h - h) / 2);
    }
    if (harness_game_config.start_full_screen) {
#if SDL_MAJOR_VERSION == 2
        SDL2_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN_DESKTOP);
#else
        SDL3_SetWindowFullscreen(window, true);
#endif
    }
}

static void create_scene_texture(void) {
    tDisplayOptions* options = &harness_game_config.display;
    classic_width = render_width;
    classic_height = render_height;
    if (options->width) {
        scene_texture = SDLX(CreateTexture)(renderer, SDL_PIXELFORMAT_ARGB8888,
            SDL_TEXTUREACCESS_STREAMING, options->width, options->height);
        options->scene_enabled = scene_texture != NULL;
        if (!scene_texture) {
            LOG_WARN2("Using classic resolution: %s", SDLX(GetError)());
            options->width = options->height = 0;
        }
    }
}

static void present_software(br_pixelmap* buffer) {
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
#if SDL_MAJOR_VERSION == 2
        SDL2_RenderSetLogicalSize(renderer, w, h);
#else
        SDL3_SetRenderLogicalPresentation(renderer, w, h, SDL_LOGICAL_PRESENTATION_LETTERBOX);
#endif
    }
#if SDL_MAJOR_VERSION == 2
    if (SDL2_LockTexture(texture, NULL, &pixels, &pitch) != 0) {
#else
    if (!SDL3_LockTexture(texture, NULL, &pixels, &pitch)) {
#endif
        return;
    }
    for (int y = 0; y < h; ++y) {
        const Uint8* src = (Uint8*)buffer->pixels + y * buffer->row_bytes;
        Uint32* dst = (Uint32*)((Uint8*)pixels + y * pitch);
        for (int x = 0; x < w; ++x) {
            dst[x] = converted_palette[src[x]];
        }
    }
    SDLX(UnlockTexture)(texture);
    SDLX(RenderClear)(renderer);
#if SDL_MAJOR_VERSION == 2
    SDL2_RenderCopy(renderer, texture, NULL, NULL);
#else
    SDL3_RenderTexture(renderer, texture, NULL, NULL);
#endif
    limit_fps();
    SDLX(RenderPresent)(renderer);
    last_screen_src = buffer;
}

#undef SDLX
