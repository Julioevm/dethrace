#ifndef SDL3_GAMEPAD_H
#define SDL3_GAMEPAD_H

#include <SDL3/SDL.h>
#include "harness/hooks.h"

void SDL3_GamepadHooks(tHarness_platform* platform);
void SDL3_GamepadRefresh(void);
void SDL3_GamepadClose(void);
void SDL3_GamepadFocus(bool focused);
void SDL3_GamepadEvent(const SDL_Event* event);
void SDL3_GamepadKeyboardOrMouseUsed(void);

#endif
