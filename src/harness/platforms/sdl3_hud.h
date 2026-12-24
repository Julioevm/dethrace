#ifndef SDL3_HUD_H
#define SDL3_HUD_H

#include <SDL3/SDL.h>
#include "harness/hooks.h"

typedef struct {
    int active;
    tRaceHud frame;
    SDL_Texture* message_texture;
    SDL_Rect message_bounds;
    int message_canvas_width, message_canvas_height;
} tSDL3Hud;

void SDL3_HudSetFrame(SDL_Renderer* renderer, tSDL3Hud* hud, const tRaceHud* frame, const Uint32 palette[256]);
bool SDL3_HudDraw(SDL_Renderer* renderer, const tSDL3Hud* hud, const tHudOptions* options,
    SDL_Texture* scene, int scene_width, int scene_height);

#endif
