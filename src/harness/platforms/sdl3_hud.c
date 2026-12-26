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

static const SDL_Color white = { 255, 253, 240, 255 };
static const SDL_Color gold = { 255, 213, 38, 255 };
static const SDL_Color green = { 156, 255, 45, 255 };
static const SDL_Color black = { 8, 6, 5, 255 };

static void draw_panel(SDL_Renderer* renderer, SDL_FRect rect) {
    SDL_SetRenderDrawColor(renderer, 12, 9, 7, 162);
    SDL_RenderFillRect(renderer, &rect);
}

// Five-bit rows for the compact block type on the race counters.
static const Uint8 glyphs['Z' + 1][7] = {
    ['-'] = { 0, 0, 0, 31, 0, 0, 0 },
    ['/'] = { 1, 1, 2, 4, 8, 16, 16 },
    ['0'] = { 14, 17, 17, 17, 17, 17, 14 },
    ['1'] = { 4, 12, 4, 4, 4, 4, 14 },
    ['2'] = { 30, 1, 1, 14, 16, 16, 31 },
    ['3'] = { 30, 1, 1, 14, 1, 1, 30 },
    ['4'] = { 2, 6, 10, 18, 31, 2, 2 },
    ['5'] = { 31, 16, 16, 30, 1, 1, 30 },
    ['6'] = { 14, 16, 16, 30, 17, 17, 14 },
    ['7'] = { 31, 1, 2, 4, 8, 8, 8 },
    ['8'] = { 14, 17, 17, 14, 17, 17, 14 },
    ['9'] = { 14, 17, 17, 15, 1, 1, 14 },
    ['A'] = { 14, 17, 17, 31, 17, 17, 17 },
    ['C'] = { 15, 16, 16, 16, 16, 16, 15 },
    ['D'] = { 30, 17, 17, 17, 17, 17, 30 },
    ['E'] = { 31, 16, 16, 30, 16, 16, 31 },
    ['F'] = { 31, 16, 16, 30, 16, 16, 16 },
    ['H'] = { 17, 17, 17, 31, 17, 17, 17 },
    ['I'] = { 14, 4, 4, 4, 4, 4, 14 },
    ['K'] = { 17, 18, 20, 24, 20, 18, 17 },
    ['L'] = { 16, 16, 16, 16, 16, 16, 31 },
    ['M'] = { 17, 27, 21, 21, 17, 17, 17 },
    ['O'] = { 14, 17, 17, 17, 17, 17, 14 },
    ['P'] = { 30, 17, 17, 30, 16, 16, 16 },
    ['R'] = { 30, 17, 17, 30, 20, 18, 17 },
    ['S'] = { 15, 16, 16, 14, 1, 1, 30 },
    ['T'] = { 31, 4, 4, 4, 4, 4, 4 },
    ['W'] = { 17, 17, 17, 21, 21, 21, 10 },
};

// Snap the bitmap lettering to output pixels so fractional HUD scales
// don't leave seams between rows.
static void draw_text(SDL_Renderer* renderer, float x, float centre_y, float pitch, float height,
    const char* text, SDL_Color colour) {
    SDL_FRect runs[7 * 3]; // At most three runs per five-bit row.
    float top = centre_y - height * .5f;
    SDL_SetRenderDrawColor(renderer, colour.r, colour.g, colour.b, 255);
    for (; *text; ++text, x += pitch) {
        int count = 0;
        unsigned char ch = *text;
        if (ch >= SDL_arraysize(glyphs)) {
            continue;
        }
        for (int row = 0; row < 7; ++row) {
            Uint8 bits = glyphs[ch][row];
            float y = SDL_roundf(top + height * row / 7);
            float bottom = SDL_roundf(top + height * (row + 1) / 7);
            for (int col = 0; col < 5;) {
                if (!(bits & (16 >> col))) {
                    ++col;
                    continue;
                }
                int start = col++;
                while (col < 5 && (bits & (16 >> col))) {
                    ++col;
                }
                float left = SDL_roundf(x + start * pitch / 6);
                float right = SDL_roundf(x + (col + .20f) * pitch / 6);
                runs[count++] = (SDL_FRect){ left, y, SDL_max(1.f, right - left), SDL_max(1.f, bottom - y) };
            }
        }
        SDL_RenderFillRects(renderer, runs, count);
    }
}

// Right-align the left bank against the timer and left-align the right bank.
// Compress long totals horizontally instead of shrinking the whole display.
static void draw_stat(SDL_Renderer* renderer, float edge, float y, float width, float scale,
    const char* label, int value, int total, bool left_bank) {
    char number[16], suffix[16] = "";
    snprintf(number, sizeof(number), "%d", value);
    if (total >= 0) {
        snprintf(suffix, sizeof(suffix), "/%d", total);
    }
    float label_width = 16.f * SDL_strlen(label);
    float number_width = 19.f * SDL_strlen(number);
    float suffix_width = 15.f * SDL_strlen(suffix);
    float length = label_width + 9 + number_width + suffix_width;
    float unit = scale * SDL_min(1.f, width / length);
    float x = edge - (left_bank ? length * unit : 0);
    float digits = x + (left_bank ? (label_width + 9) * unit : 0);
    float caption = x + (left_bank ? 0 : (number_width + suffix_width + 9) * unit);
    draw_text(renderer, caption, y, 16 * unit, 16 * scale, label, white);
    draw_text(renderer, digits, y, 19 * unit, 22 * scale, number, gold);
    if (*suffix) {
        draw_text(renderer, digits + number_width * unit, y, 15 * unit, 16 * scale, suffix, gold);
    }
}

// Untextured quads for the slanted LED segments, tachometer and needle.
static void quad(SDL_Renderer* renderer, SDL_FPoint a, SDL_FPoint b, SDL_FPoint c, SDL_FPoint d, SDL_Color colour) {
    SDL_FColor tint = { colour.r / 255.f, colour.g / 255.f, colour.b / 255.f, 1.f };
    SDL_Vertex vertices[] = { { a, tint, { 0, 0 } }, { b, tint, { 0, 0 } },
        { c, tint, { 0, 0 } }, { d, tint, { 0, 0 } } };
    static const int indices[] = { 0, 1, 2, 0, 2, 3 };
    SDL_RenderGeometry(renderer, NULL, vertices, 4, indices, 6);
}

static void draw_led(SDL_Renderer* renderer, SDL_FRect box, const char* text, SDL_Color colour, bool fixed_width) {
    // Clockwise from the top, then the centre and the two clock dots.
    static const Uint16 masks['R' + 1] = {
        ['0'] = 0x3f, ['1'] = 0x06, ['2'] = 0x5b, ['3'] = 0x4f, ['4'] = 0x66,
        ['5'] = 0x6d, ['6'] = 0x7d, ['7'] = 0x07, ['8'] = 0x7f, ['9'] = 0x6f,
        [':'] = 0x180, ['N'] = 0x37, ['R'] = 0x50,
    };
    static const SDL_FRect segments[] = {
        { 1, 0, 11, 3 }, { 10, 1, 3, 10 }, { 10, 13, 3, 10 }, { 1, 21, 11, 3 },
        { 0, 13, 3, 10 }, { 0, 1, 3, 10 }, { 1, 10.5f, 11, 3 },
        { 0, 5, 3, 4 }, { 0, 15, 3, 4 },
    };
    float length = 2;
    for (const char* p = text; *p; ++p) {
        length += *p == ':' ? 7 : 17;
    }
    // Centre a narrow leading 1, but keep the speedometer columns fixed.
    float bearing = !fixed_width && *text == '1' ? 10.f : 0.f;
    float sy = box.h / 24;
    float sx = SDL_min(box.w / (length - bearing), sy * 1.32f);
    float x = box.x + (box.w - (length + bearing) * sx) / 2;
    SDL_Color shade = { colour.r / 2, colour.g / 3, colour.b / 4, 255 };
    for (; *text; ++text) {
        unsigned char ch = *text;
        int mask = ch < SDL_arraysize(masks) ? masks[ch] : 0;
        for (int i = 0; i < (int)SDL_arraysize(segments); ++i) {
            if (!(mask & (1 << i))) {
                continue;
            }
            SDL_FRect s = segments[i];
            float left = x + (s.x + 6 - s.y * .25f) * sx;
            float right = left + s.w * sx;
            float top = box.y + s.y * sy;
            float bottom = top + s.h * sy;
            float lean = s.h * sx * .25f;
            quad(renderer, (SDL_FPoint){ left, top + sy }, (SDL_FPoint){ right, top + sy },
                (SDL_FPoint){ right - lean, bottom + sy }, (SDL_FPoint){ left - lean, bottom + sy }, shade);
            quad(renderer, (SDL_FPoint){ left, top }, (SDL_FPoint){ right, top },
                (SDL_FPoint){ right - lean, bottom }, (SDL_FPoint){ left - lean, bottom }, colour);
        }
        x += (*text == ':' ? 7 : 17) * sx;
    }
}

static void draw_status(SDL_Renderer* renderer, const tRaceHud* frame, const tHudLayout* layout) {
    tHudRect box = layout->status;
    float s = layout->scale;
    float centre = box.x + box.w / 2;
    float left = centre - 106 * s;
    float right = centre + 106 * s;
    bool lower_row = frame->view != eHudMap;
    bool kills = lower_row && frame->pedestrians_total > 0;
    float top = box.y + (lower_row ? 0 : 17 * s);
    float y = top + 15 * s;
    float second = box.y + 49 * s;
    draw_panel(renderer, (SDL_FRect){ centre - 98 * s, box.y, 196 * s, box.h });
    draw_panel(renderer, (SDL_FRect){ box.x, top, 254 * s, 30 * s });
    draw_panel(renderer, (SDL_FRect){ right, top, 254 * s, 30 * s });
    draw_stat(renderer, left - 132 * s, y, 114, s, "CP", frame->checkpoint, frame->checkpoints, true);
    draw_stat(renderer, left - 8 * s, y, 116, s, "LAP", frame->lap, frame->laps, true);
    draw_stat(renderer, right + 8 * s, y, 238, s, "PROFIT", frame->credits, -1, false);
    if (lower_row) {
        draw_panel(renderer, (SDL_FRect){ box.x, box.y + 34 * s, 254 * s, 30 * s });
        draw_stat(renderer, left - 8 * s, second, 238, s, "WASTED", frame->cars_out, frame->cars_total, true);
    }
    if (kills) {
        draw_panel(renderer, (SDL_FRect){ right, box.y + 34 * s, 254 * s, 30 * s });
        draw_stat(renderer, right + 8 * s, second, 238, s, "KILLS", frame->pedestrians_hit, frame->pedestrians_total, false);
    }

    char clock[16];
    int seconds = SDL_max(0, frame->timer_ms) / 1000;
    snprintf(clock, sizeof(clock), "%d:%02d", seconds / 60, seconds % 60);
    draw_led(renderer, (SDL_FRect){ centre - 88 * s, box.y + 7 * s, 176 * s, 48 * s }, clock, gold, false);
}

static void draw_upgrades(SDL_Renderer* renderer, const tRaceHud* frame, const tHudLayout* layout) {
    static const char* labels[] = { "A", "P", "O" };
    static const SDL_Color colours[] = { { 255, 227, 71, 255 }, { 57, 245, 139, 255 }, { 255, 46, 34, 255 } };
    tHudRect box = layout->upgrades;
    float s = layout->scale;
    for (int i = 0; i < 3; ++i) {
        float x = box.x + (frame->view == eHudChase ? 0 : 112 * i * s);
        float y = box.y + (frame->view == eHudChase ? 30 * i * s : 0);
        draw_panel(renderer, (SDL_FRect){ x, y, 108 * s, 26 * s });
        draw_text(renderer, x + 85 * s, y + 13 * s, 18 * s, 16 * s, labels[i], white);
        // Two illuminated ticks for the base car, two more per upgrade.
        int lit = 2 + 2 * SDL_clamp(frame->power_up_levels[i], 0, 4);
        for (int j = 0; j < 10; ++j) {
            SDL_Color colour = j < lit ? colours[i] : black;
            SDL_SetRenderDrawColor(renderer, colour.r, colour.g, colour.b, 255);
            SDL_FRect tick = { x + (73 - j * 7) * s, y + 5 * s, SDL_max(1.f, 3 * s), 16 * s };
            SDL_RenderFillRect(renderer, &tick);
        }
    }
}

// The dial sweeps from the lower left through twelve o'clock to the redline.
static SDL_FPoint dial_point(SDL_FPoint centre, float scale, float fraction, float radius) {
    float angle = (145.f + 215.f * fraction) * (SDL_PI_F / 180.f);
    return (SDL_FPoint){ centre.x + SDL_cosf(angle) * radius * scale, centre.y + SDL_sinf(angle) * radius * scale * .8f };
}

static void dial_arc(SDL_Renderer* renderer, SDL_FPoint centre, float scale,
    float start, float end, float inner, float outer, SDL_Color colour) {
    quad(renderer, dial_point(centre, scale, start, inner), dial_point(centre, scale, start, outer),
        dial_point(centre, scale, end, outer), dial_point(centre, scale, end, inner), colour);
}

static void draw_instruments(SDL_Renderer* renderer, const tRaceHud* frame, const tHudLayout* layout) {
    tHudRect box = layout->instruments;
    float s = layout->scale;
    SDL_FPoint centre = { box.x + 106 * s, box.y + 86 * s };
    SDL_Color red = { 255, 43, 26, 255 };
    for (int i = 0; i < 24; ++i) {
        float start = i / 24.f;
        float end = (i + 1) / 24.f;
        SDL_Color colour = i >= 21 ? red : i >= 18 ? gold : white;
        float inner = i % 3 == 0 ? 74 : 81;
        dial_arc(renderer, centre, s, start, end, inner - 2, 106, black);
        dial_arc(renderer, centre, s, start, end, 92, 103, colour);
        dial_arc(renderer, centre, s, start + .014f, start + .027f, inner, 96, colour);
    }
    float rev = SDL_clamp(frame->rev_fraction, 0.f, 1.f);
    SDL_FPoint tip = dial_point(centre, s, rev, 87);
    float dx = (tip.y - centre.y) / 78;
    float dy = (centre.x - tip.x) / 78;
    for (int layer = 1; layer >= 0; --layer) {
        float base = 2.5f + layer;
        float end = 1.5f + layer;
        quad(renderer, (SDL_FPoint){ centre.x + base * dx, centre.y + base * dy },
            (SDL_FPoint){ tip.x + end * dx, tip.y + end * dy },
            (SDL_FPoint){ tip.x - end * dx, tip.y - end * dy },
            (SDL_FPoint){ centre.x - base * dx, centre.y - base * dy }, layer ? black : red);
    }
    SDL_FRect hub = { centre.x - 3 * s, centre.y - 3 * s, 6 * s, 6 * s };
    SDL_SetRenderDrawColor(renderer, red.r, red.g, red.b, 255);
    SDL_RenderFillRect(renderer, &hub);

    char value[16];
    float y = box.y + 96 * s;
    draw_panel(renderer, (SDL_FRect){ box.x + 94 * s, y, 40 * s, 48 * s });
    draw_panel(renderer, (SDL_FRect){ box.x + 138 * s, y, 114 * s, 48 * s });
    if (frame->gear <= 0) {
        snprintf(value, sizeof(value), "%c", frame->gear < 0 ? 'R' : 'N');
    } else {
        snprintf(value, sizeof(value), "%d", frame->gear);
    }
    draw_led(renderer, (SDL_FRect){ box.x + 99 * s, y + 6 * s, 30 * s, 34 * s }, value, gold, false);
    snprintf(value, sizeof(value), "%03d", SDL_clamp(frame->speed_mph, 0, 999));
    draw_led(renderer, (SDL_FRect){ box.x + 143 * s, y + 6 * s, 75 * s, 34 * s }, value, green, true);
    draw_text(renderer, box.x + 222 * s, y + 33 * s, 9 * s, 10 * s, "MPH", white);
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
    draw_panel(renderer, background);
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
    if (hud->frame.view != eHudMap) {
        draw_upgrades(renderer, &hud->frame, &layout);
    }
    draw_messages(renderer, hud, &layout);
    if (hud->frame.view == eHudChase) {
        draw_instruments(renderer, &hud->frame, &layout);
    }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    return true;
}
