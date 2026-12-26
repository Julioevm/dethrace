#include "sdl3_hud.h"

#include <stdio.h>
#include <string.h>

static SDL_Rect message_bounds(const br_pixelmap* canvas) {
    int left = canvas->width;
    int right = 0;
    int top = canvas->height;
    int bottom = 0;
    const Uint8* pixels = canvas->pixels;
    for (int y = 0; y < canvas->height; ++y) {
        for (int x = 0; x < canvas->width; ++x) {
            if (pixels[x]) {
                left = SDL_min(left, x);
                right = SDL_max(right, x + 1);
                top = SDL_min(top, y);
                bottom = y + 1;
            }
        }
        pixels += canvas->row_bytes;
    }
    SDL_Rect bounds = { left, top, right - left, bottom - top };
    return bounds;
}

static void upload_messages(SDL_Renderer* renderer, tSDL3Hud* hud, const br_pixelmap* canvas,
    const Uint32 palette[256]) {
    SDL_Rect bounds = message_bounds(canvas);
    if (bounds.w <= 0 || bounds.h <= 0) {
        return;
    }
    if (hud->message_texture && (hud->message_canvas_width != canvas->width || hud->message_canvas_height != canvas->height)) {
        SDL_DestroyTexture(hud->message_texture);
        hud->message_texture = NULL;
    }
    if (!hud->message_texture) {
        hud->message_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
            SDL_TEXTUREACCESS_STREAMING, canvas->width, canvas->height);
        if (!hud->message_texture) {
            return;
        }
        SDL_SetTextureBlendMode(hud->message_texture, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(hud->message_texture, SDL_SCALEMODE_NEAREST);
        hud->message_canvas_width = canvas->width;
        hud->message_canvas_height = canvas->height;
    }

    void* pixels;
    int pitch;
    SDL_Rect upload = { 0, 0, bounds.w, bounds.h };
    if (!SDL_LockTexture(hud->message_texture, &upload, &pixels, &pitch)) {
        return;
    }
    const Uint8* source = (const Uint8*)canvas->pixels + bounds.y * canvas->row_bytes + bounds.x;
    for (int y = 0; y < bounds.h; ++y) {
        Uint32* row = (Uint32*)((Uint8*)pixels + y * pitch);
        for (int x = 0; x < bounds.w; ++x) {
            row[x] = source[x] ? palette[source[x]] : 0;
        }
        source += canvas->row_bytes;
    }
    SDL_UnlockTexture(hud->message_texture);
    hud->message_bounds = upload;
}

void SDL3_HudSetFrame(SDL_Renderer* renderer, tSDL3Hud* hud, const tRaceHud* frame, const Uint32 palette[256]) {
    hud->active = frame != NULL;
    hud->message_bounds.w = 0;
    if (frame) {
        hud->frame = *frame;
        hud->frame.messages = NULL;
        if (frame->messages) {
            upload_messages(renderer, hud, frame->messages, palette);
        }
    }
}

static void draw_panel(SDL_Renderer* renderer, SDL_FRect rect, float scale) {
    SDL_SetRenderDrawColor(renderer, 17, 22, 30, 238);
    SDL_RenderFillRect(renderer, &rect);
    rect.h = 2.f * scale;
    SDL_SetRenderDrawColor(renderer, 255, 146, 61, 255);
    SDL_RenderFillRect(renderer, &rect);
}

static void draw_text(SDL_Renderer* renderer, float x, float y, float scale, const char* value, bool label) {
    SDL_SetRenderDrawColor(renderer, label ? 184 : 246, label ? 194 : 247, label ? 209 : 250, 255);
    SDL_SetRenderScale(renderer, scale, scale);
    SDL_RenderDebugText(renderer, x / scale, y / scale, value);
    SDL_SetRenderScale(renderer, 1.f, 1.f);
}

static void draw_stat(SDL_Renderer* renderer, tHudRect box, float offset, float scale, const char* label, const char* value) {
    float x = box.x + offset * scale;
    draw_text(renderer, x, box.y + 10.f * scale, 1.4f * scale, label, true);
    float number_scale = SDL_min(2.35f, 124.f / (8.f * SDL_strlen(value))) * scale;
    draw_text(renderer, x, box.y + 26.f * scale, number_scale, value, false);
}

static void draw_status(SDL_Renderer* renderer, const tRaceHud* frame, const tHudLayout* layout) {
    tHudRect box = layout->status;
    float scale = layout->scale;
    char value[40];
    int seconds = SDL_max(0, frame->timer_ms) / 1000;
    draw_panel(renderer, (SDL_FRect){ box.x, box.y, box.w, box.h }, scale);
    snprintf(value, sizeof(value), "%02d:%02d", seconds / 60, seconds % 60);
    draw_stat(renderer, box, 12, scale, "TIME LEFT", value);
    snprintf(value, sizeof(value), "%d/%d", frame->lap, frame->laps);
    draw_stat(renderer, box, 146, scale, "LAP", value);
    snprintf(value, sizeof(value), "%d/%d", frame->checkpoint, frame->checkpoints);
    draw_stat(renderer, box, 280, scale, "CHECKPOINT", value);
    snprintf(value, sizeof(value), "%d", frame->credits);
    draw_stat(renderer, box, 416, scale, "CREDITS", value);

    if (frame->view != eHudMap) {
        if (frame->pedestrians_total > 0) {
            snprintf(value, sizeof(value), "CARS %d/%d   PEDS %d/%d", frame->cars_out, frame->cars_total,
                frame->pedestrians_hit, frame->pedestrians_total);
        } else {
            snprintf(value, sizeof(value), "CARS %d/%d", frame->cars_out, frame->cars_total);
        }
        draw_text(renderer, box.x + 12.f * scale, box.y + 49.f * scale, 1.25f * scale, value, true);
        if (frame->view == eHudCockpit || frame->view == eHudNativeCockpit) {
            snprintf(value, sizeof(value), "ARM %d  PWR %d  OFF %d",
                frame->power_up_levels[0], frame->power_up_levels[1], frame->power_up_levels[2]);
            draw_text(renderer, box.x + 328.f * scale, box.y + 49.f * scale, 1.25f * scale, value, true);
        }
    }
}

static void draw_instruments(SDL_Renderer* renderer, const tRaceHud* frame, const tHudLayout* layout) {
    tHudRect box = layout->instruments;
    float scale = layout->scale;
    char value[32];
    draw_panel(renderer, (SDL_FRect){ box.x, box.y, box.w, box.h }, scale);
    snprintf(value, sizeof(value), "%3d", SDL_clamp(frame->speed_mph, 0, 999));
    draw_text(renderer, box.x + 12.f * scale, box.y + 10.f * scale, 3.2f * scale, value, false);
    draw_text(renderer, box.x + 95.f * scale, box.y + 20.f * scale, 1.5f * scale, "MPH", true);
    if (frame->gear <= 0) {
        snprintf(value, sizeof(value), "GEAR %c", frame->gear < 0 ? 'R' : 'N');
    } else {
        snprintf(value, sizeof(value), "GEAR %d", frame->gear);
    }
    draw_text(renderer, box.x + 148.f * scale, box.y + 20.f * scale, 1.35f * scale, value, true);
    SDL_FRect rpm = { box.x + 12.f * scale, box.y + 45.f * scale, box.w - 24.f * scale, 6.f * scale };
    SDL_SetRenderDrawColor(renderer, 58, 65, 77, 255);
    SDL_RenderFillRect(renderer, &rpm);
    rpm.w *= SDL_clamp(frame->rev_fraction, 0.f, 1.f);
    SDL_SetRenderDrawColor(renderer, 255, 146, 61, 255);
    SDL_RenderFillRect(renderer, &rpm);
    snprintf(value, sizeof(value), "ARM %d  PWR %d  OFF %d",
        frame->power_up_levels[0], frame->power_up_levels[1], frame->power_up_levels[2]);
    draw_text(renderer, box.x + 12.f * scale, box.y + 62.f * scale, 1.25f * scale, value, true);
}

static void draw_messages(SDL_Renderer* renderer, const tSDL3Hud* hud, const tHudLayout* layout) {
    SDL_Rect bounds = hud->message_bounds;
    if (bounds.w <= 0) {
        return;
    }
    tHudRect area = layout->messages;
    float padding = layout->scale * 6.f;
    float scale = SDL_min(layout->message_scale * 640.f / hud->message_canvas_width,
        SDL_min((area.w - 2.f * padding) / bounds.w, (area.h - 2.f * padding) / bounds.h));
    SDL_FRect source = { 0.f, 0.f, (float)bounds.w, (float)bounds.h };
    SDL_FRect dest = { area.x + (area.w - bounds.w * scale) / 2.f, area.y + padding,
        bounds.w * scale, bounds.h * scale };
    SDL_FRect background = { dest.x - padding, dest.y - padding, dest.w + 2.f * padding, dest.h + 2.f * padding };
    draw_panel(renderer, background, layout->scale);
    SDL_RenderTexture(renderer, hud->message_texture, &source, &dest);
}

bool SDL3_HudDraw(SDL_Renderer* renderer, const tSDL3Hud* hud, const tHudOptions* options,
    SDL_Texture* scene, int scene_width, int scene_height) {
    int width, height;
    if (!hud->active || !SDL_GetRenderOutputSize(renderer, &width, &height) || width <= 0 || height <= 0
        || !SDL_SetRenderLogicalPresentation(renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED)) {
        return false;
    }
    tHudLayout layout = HudLayout(width, height, scene_width, scene_height, hud->frame.view, options);
    SDL_FRect view = { layout.scene.x, layout.scene.y, layout.scene.w, layout.scene.h };
    SDL_RenderTexture(renderer, scene, NULL, &view);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    draw_status(renderer, &hud->frame, &layout);
    draw_messages(renderer, hud, &layout);
    if (hud->frame.view == eHudChase) {
        draw_instruments(renderer, &hud->frame, &layout);
    }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    return true;
}
