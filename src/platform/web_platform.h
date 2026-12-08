/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus */
/* Shared declarations for the Emscripten platform layer.
 *
 * The core runs single-threaded on the browser main thread
 * (SINGLE_THREADED + Asyncify): boardRun() blocks, and WaitForSync's
 * archEventWait() suspends the WASM stack to yield to the browser.
 * GitHub Pages cannot set COOP/COEP headers, so pthreads are not an
 * option; see docs/phase0-spike-report.md.
 */
#ifndef WEB_PLATFORM_H
#define WEB_PLATFORM_H

#include "MsxTypes.h"

struct Properties;
struct Video;
struct Mixer;

extern struct Properties* webProperties;
extern struct Video* webVideo;
extern struct Mixer* webMixer;

/* Drive registered arch timers (the emulator sync timer). Called from
 * archEventWait while waiting; the callback presents frames and sets
 * the sync event. */
void webDriveTimers(void);

/* Poll SDL events (keyboard/gamepad/quit). Returns non-zero when the
 * emulator loop should exit boardRun (pending media insertion). */
int webPollEvents(void);

/* Pending media path queued by webInsertMedia() from JS, or NULL.
 * Takes ownership of the returned string. */
char* webTakePendingMedia(void);
int webHasPendingMedia(void);

/* Present the current framebuffer to the canvas (archUpdateEmuDisplay). */
void webPresentFrame(void);
/* Present once if the VDP finished a frame since the last present;
 * called right before yielding to the browser. */
void webPresentIfNeeded(void);
int webVideoInit(void);
int webInputInit(void);

/* Monotonic milliseconds (performance.now based). */
double webNowMs(void);
/* The emulation clock (archGetSystemUpTime) stands still while the
 * emulator runs and moves only when it resumes from a yield: to the
 * display frame's timestamp after an animation frame, else to now.
 * Each display frame then gets one frame's worth of emulated time,
 * however long emulating it took, so the VDP frame that is presented
 * keeps a steady phase against the display. */
void webSetEmuClock(double ms);

/* Runtime flag check: process.env under Node, ?NAME=1 in the page URL
 * in the browser. (getenv() sees neither.) Used for WEBMSX_HEADLESS
 * (Node boot check, no SDL video/audio/input) and WEBMSX_DEBUG
 * (frame checksum + audio counter logging). */
int webEnvFlag(const char* name);

#endif
