/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus */
/* Input: SDL2 keyboard/gamepad events mapped onto the core's
 * eventMap[EC_*] state array. Polling happens from archPollEvent
 * (called by WaitForSync each slice) and archEventWait yields.
 *
 * Mapping notes (Phase 1, fixed mapping; no key config UI):
 * - PC keyboard -> MSX keyboard by position/name (turbo R layout EC codes)
 * - Arrow keys and Space are dual-mapped to joystick port 1 as well,
 *   since most MSX games read the joystick; they still produce the
 *   keyboard events too.
 * - Gamepad (SDL_GameController): dpad/left stick -> joy1, A/B -> buttons.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include <emscripten.h>

#include "ArchInput.h"
#include "InputEvent.h"
#include "web_platform.h"

static SDL_GameController* pad = NULL;
static int keyboardJoy[EC_JOY1_BUTTON2 - EC_JOY1_UP + 1];

/* Read the browser-owned mask at the normal poll point. No JS -> WASM call
 * while Asyncify is suspended, no exported setter, no synthetic keyboard. */
EM_JS(int, webReadTouchMask, (void), {
    return Module['webTouchMask'] | 0;
});

static void mergeTouchPad(void)
{
    const unsigned mask = (unsigned)webReadTouchMask();
    eventMap[EC_JOY1_UP]      |= !!(mask & 1u);
    eventMap[EC_JOY1_DOWN]    |= !!(mask & 2u);
    eventMap[EC_JOY1_LEFT]    |= !!(mask & 4u);
    eventMap[EC_JOY1_RIGHT]   |= !!(mask & 8u);
    eventMap[EC_JOY1_BUTTON1] |= !!(mask & 16u);
    eventMap[EC_JOY1_BUTTON2] |= !!(mask & 32u);
}

/* WEBMSX_HEADLESS=1 (Node boot check): no SDL event source. */
static int headless(void)
{
    static int value = -1;
    if (value < 0) value = webEnvFlag("WEBMSX_HEADLESS");
    return value;
}

int webInputInit(void)
{
    if (headless()) return 1;
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0) {
        fprintf(stderr, "web: SDL gamecontroller init failed: %s\n", SDL_GetError());
        return 0;
    }
    return 1;
}

static void openPad(int index)
{
    if (pad) return;
    if (SDL_IsGameController(index)) {
        pad = SDL_GameControllerOpen(index);
        if (pad)
            fprintf(stderr, "web: gamepad: %s\n", SDL_GameControllerName(pad));
    }
}

/* SDL scancode -> EC code, or EC_NONE. */
static int scancodeToEc(SDL_Scancode sc)
{
    switch (sc) {
    case SDL_SCANCODE_F1: return EC_F1;
    case SDL_SCANCODE_F2: return EC_F2;
    case SDL_SCANCODE_F3: return EC_F3;
    case SDL_SCANCODE_F4: return EC_F4;
    case SDL_SCANCODE_F5: return EC_F5;
    case SDL_SCANCODE_F6: return EC_STOP;
    case SDL_SCANCODE_HOME: return EC_CLS;
    case SDL_SCANCODE_PAGEUP: return EC_SELECT;
    case SDL_SCANCODE_INSERT: return EC_INS;
    case SDL_SCANCODE_DELETE: return EC_DEL;
    case SDL_SCANCODE_ESCAPE: return EC_ESC;
    case SDL_SCANCODE_1: return EC_1;
    case SDL_SCANCODE_2: return EC_2;
    case SDL_SCANCODE_3: return EC_3;
    case SDL_SCANCODE_4: return EC_4;
    case SDL_SCANCODE_5: return EC_5;
    case SDL_SCANCODE_6: return EC_6;
    case SDL_SCANCODE_7: return EC_7;
    case SDL_SCANCODE_8: return EC_8;
    case SDL_SCANCODE_9: return EC_9;
    case SDL_SCANCODE_0: return EC_0;
    case SDL_SCANCODE_MINUS: return EC_NEG;
    case SDL_SCANCODE_EQUALS: return EC_CIRCFLX;
    case SDL_SCANCODE_BACKSLASH: return EC_BKSLASH;
    case SDL_SCANCODE_BACKSPACE: return EC_BKSPACE;
    case SDL_SCANCODE_TAB: return EC_TAB;
    case SDL_SCANCODE_Q: return EC_Q;
    case SDL_SCANCODE_W: return EC_W;
    case SDL_SCANCODE_E: return EC_E;
    case SDL_SCANCODE_R: return EC_R;
    case SDL_SCANCODE_T: return EC_T;
    case SDL_SCANCODE_Y: return EC_Y;
    case SDL_SCANCODE_U: return EC_U;
    case SDL_SCANCODE_I: return EC_I;
    case SDL_SCANCODE_O: return EC_O;
    case SDL_SCANCODE_P: return EC_P;
    case SDL_SCANCODE_GRAVE: return EC_AT;
    case SDL_SCANCODE_LEFTBRACKET: return EC_LBRACK;
    case SDL_SCANCODE_RETURN: return EC_RETURN;
    case SDL_SCANCODE_LCTRL: case SDL_SCANCODE_RCTRL: return EC_CTRL;
    case SDL_SCANCODE_A: return EC_A;
    case SDL_SCANCODE_S: return EC_S;
    case SDL_SCANCODE_D: return EC_D;
    case SDL_SCANCODE_F: return EC_F;
    case SDL_SCANCODE_G: return EC_G;
    case SDL_SCANCODE_H: return EC_H;
    case SDL_SCANCODE_J: return EC_J;
    case SDL_SCANCODE_K: return EC_K;
    case SDL_SCANCODE_L: return EC_L;
    case SDL_SCANCODE_SEMICOLON: return EC_SEMICOL;
    case SDL_SCANCODE_APOSTROPHE: return EC_COLON;
    case SDL_SCANCODE_RIGHTBRACKET: return EC_RBRACK;
    case SDL_SCANCODE_LSHIFT: return EC_LSHIFT;
    case SDL_SCANCODE_Z: return EC_Z;
    case SDL_SCANCODE_X: return EC_X;
    case SDL_SCANCODE_C: return EC_C;
    case SDL_SCANCODE_V: return EC_V;
    case SDL_SCANCODE_B: return EC_B;
    case SDL_SCANCODE_N: return EC_N;
    case SDL_SCANCODE_M: return EC_M;
    case SDL_SCANCODE_COMMA: return EC_COMMA;
    case SDL_SCANCODE_PERIOD: return EC_PERIOD;
    case SDL_SCANCODE_SLASH: return EC_DIV;
    case SDL_SCANCODE_RSHIFT: return EC_RSHIFT;
    case SDL_SCANCODE_CAPSLOCK: return EC_CAPS;
    case SDL_SCANCODE_LALT: return EC_GRAPH;
    case SDL_SCANCODE_RALT: return EC_CODE;
    case SDL_SCANCODE_SPACE: return EC_SPACE;
    case SDL_SCANCODE_PAUSE: return EC_PAUSE;
    case SDL_SCANCODE_LEFT: return EC_LEFT;
    case SDL_SCANCODE_UP: return EC_UP;
    case SDL_SCANCODE_DOWN: return EC_DOWN;
    case SDL_SCANCODE_RIGHT: return EC_RIGHT;
    case SDL_SCANCODE_KP_7: return EC_NUM7;
    case SDL_SCANCODE_KP_8: return EC_NUM8;
    case SDL_SCANCODE_KP_9: return EC_NUM9;
    case SDL_SCANCODE_KP_DIVIDE: return EC_NUMDIV;
    case SDL_SCANCODE_KP_4: return EC_NUM4;
    case SDL_SCANCODE_KP_5: return EC_NUM5;
    case SDL_SCANCODE_KP_6: return EC_NUM6;
    case SDL_SCANCODE_KP_MULTIPLY: return EC_NUMMUL;
    case SDL_SCANCODE_KP_1: return EC_NUM1;
    case SDL_SCANCODE_KP_2: return EC_NUM2;
    case SDL_SCANCODE_KP_3: return EC_NUM3;
    case SDL_SCANCODE_KP_MINUS: return EC_NUMSUB;
    case SDL_SCANCODE_KP_0: return EC_NUM0;
    case SDL_SCANCODE_KP_PERIOD: return EC_NUMPER;
    case SDL_SCANCODE_KP_PLUS: return EC_NUMADD;
    case SDL_SCANCODE_KP_ENTER: return EC_RETURN;
    default: return EC_NONE;
    }
}

/* Dual-mapped joystick equivalents for keyboard keys. */
static int joyDualMap(SDL_Scancode sc)
{
    switch (sc) {
    case SDL_SCANCODE_LEFT: return EC_JOY1_LEFT;
    case SDL_SCANCODE_RIGHT: return EC_JOY1_RIGHT;
    case SDL_SCANCODE_UP: return EC_JOY1_UP;
    case SDL_SCANCODE_DOWN: return EC_JOY1_DOWN;
    case SDL_SCANCODE_SPACE: return EC_JOY1_BUTTON1;
    default: return EC_NONE;
    }
}

static void setKey(SDL_Scancode sc, int down)
{
    int ec = scancodeToEc(sc);
    int joy = joyDualMap(sc);
    if (ec != EC_NONE) eventMap[ec] = down;
    if (joy != EC_NONE) keyboardJoy[joy - EC_JOY1_UP] = down;
}

static void pollPad(void)
{
    Sint16 x, y;
    const int dead = 8000;
    memcpy(eventMap + EC_JOY1_UP, keyboardJoy, sizeof(keyboardJoy));
    mergeTouchPad();
    if (!pad) return;
    x = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX);
    y = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY);
    eventMap[EC_JOY1_LEFT]  |= SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT)  || x < -dead;
    eventMap[EC_JOY1_RIGHT] |= SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) || x >  dead;
    eventMap[EC_JOY1_UP]    |= SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_UP)    || y < -dead;
    eventMap[EC_JOY1_DOWN]  |= SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_DOWN)  || y >  dead;
    eventMap[EC_JOY1_BUTTON1] |= SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_A) ||
                                SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_X);
    eventMap[EC_JOY1_BUTTON2] |= SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_B) ||
                                SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_Y);
}

int webPollEvents(void)
{
    SDL_Event ev;
    if (headless()) return webHasPendingMedia() ? 1 : 0;
    while (SDL_PollEvent(&ev)) {
        switch (ev.type) {
        case SDL_KEYDOWN:
            if (!ev.key.repeat) setKey(ev.key.keysym.scancode, 1);
            break;
        case SDL_KEYUP:
            setKey(ev.key.keysym.scancode, 0);
            break;
        case SDL_WINDOWEVENT:
            if (ev.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                memset(eventMap, 0, sizeof(int) * 256);
                memset(keyboardJoy, 0, sizeof(keyboardJoy));
            }
            break;
        case SDL_CONTROLLERDEVICEADDED:
            openPad(ev.cdevice.which);
            break;
        case SDL_CONTROLLERDEVICEREMOVED:
            if (pad && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad)) == ev.cdevice.which) {
                SDL_GameControllerClose(pad);
                pad = NULL;
                for (int i = 0; !pad && i < SDL_NumJoysticks(); ++i) openPad(i);
            }
            break;
        default:
            break;
        }
    }
    pollPad();
    /* Pending media insertion exits boardRun so main can insert and
     * restart without nesting emulatorStart inside WaitForSync. */
    return webHasPendingMedia() ? 1 : 0;
}

int archPollEvent(void)
{
    return webPollEvents();
}

void archPollInput(void)
{
    webPollEvents();
}

/* Mouse: not implemented in Phase 1 (MSX mouse / light gun). */
void archMouseEmuEnable(AmEnableMode mode) { (void)mode; }
void archMouseSetForceLock(int lock) { (void)lock; }
void archMouseGetState(int* dx, int* dy) { *dx = 0; *dy = 0; }
int archMouseGetButtonState(int checkAlways) { (void)checkAlways; return 0; }

/* Key configuration UI: not present on web. */
void archKeyboardSetSelectedKey(int keyCode) { (void)keyCode; }
char* archGetSelectedKey(void) { return (char*)""; }
char* archGetMappedKey(void) { return (char*)""; }
int archKeyboardIsKeyConfigured(int msxKeyCode) { (void)msxKeyCode; return 1; }
int archKeyboardIsKeySelected(int msxKeyCode) { (void)msxKeyCode; return 0; }
char* archKeyconfigSelectedKeyTitle(void) { return (char*)""; }
char* archKeyconfigMappedToTitle(void) { return (char*)""; }
char* archKeyconfigMappingSchemeTitle(void) { return (char*)"Web default"; }
