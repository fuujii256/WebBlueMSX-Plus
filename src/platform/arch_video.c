/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus */
/* Video present: SDL2 window/renderer/streaming texture on the page
 * canvas. webPresentFrame flips the view frame and renders it through
 * the core's videoRender (color correction, scanlines) into the
 * texture. The JS shell integer-scales the canvas with CSS.
 *
 * Pacing: the core asks for a present from its sync timer
 * (archUpdateEmuDisplay), on a millisecond clock that has nothing to do
 * with the display's refresh. Presenting there drew two frames in some
 * display frames (one never seen) and none in others: on a 60 Hz screen
 * only about half the refreshes showed exactly one new frame. Instead
 * the request is only noted, and webPresentIfNeeded, called just before
 * the emulator yields to the browser until the next animation frame,
 * presents once, and only when the VDP finished a frame since.
 *
 * Geometry follows the old bluemsxlite port: a 320x240 logical screen
 * at zoom 2 (640x480 texture), frame centered with black borders.
 * Taller frames (interlace) fall back to zoom 1.
 *
 * FrameBuffer.maxWidth is in 272-wide units even for 512-wide modes
 * (SCREEN 7 etc.): those lines carry doubleWidth=1 and videoRender
 * expands them to maxWidth*zoom output pixels, the same width a
 * 256-wide mode occupies. So V9968 high-res modes need no special
 * texture size; the zoom-1 path must still reserve maxWidth*2
 * pixels of pitch for doubleWidth lines.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>

#include "ArchNotifications.h"
#include "FrameBuffer.h"
#include "VideoRender.h"
#include "Properties.h"
#include "romMapperV9968Cart.h"
#include "VideoManager.h"
#include "Emulator.h"
#include "web_platform.h"

#define LOGICAL_WIDTH  320
#define LOGICAL_HEIGHT 240

static SDL_Window* window = NULL;
static SDL_Renderer* renderer = NULL;
static SDL_Texture* texture = NULL;
static int texWidth = 0;
static int texHeight = 0;

/* WEBMSX_HEADLESS=1 (Node boot check): SDL's Emscripten video backend
 * touches DOM globals that do not exist under Node, so skip SDL
 * entirely and render frames into a plain buffer for checksumming. */
static int headless(void)
{
    static int value = -1;
    if (value < 0) value = webEnvFlag("WEBMSX_HEADLESS");
    return value;
}

int webVideoInit(void)
{
    if (headless()) return 1;
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "web: SDL video init failed: %s\n", SDL_GetError());
        return 0;
    }
    /* NULL title: SDL would otherwise overwrite document.title; the page
     * (web/index.html) owns the tab title. */
    window = SDL_CreateWindow(NULL,
                              SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                              LOGICAL_WIDTH * 2, LOGICAL_HEIGHT * 2,
                              SDL_WINDOW_RESIZABLE);
    if (!window) {
        fprintf(stderr, "web: SDL_CreateWindow failed: %s\n", SDL_GetError());
        return 0;
    }
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    if (!renderer)
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    if (!renderer) {
        fprintf(stderr, "web: SDL_CreateRenderer failed: %s\n", SDL_GetError());
        return 0;
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    return 1;
}

static int ensureTexture(int width, int height)
{
    if (texture && texWidth == width && texHeight == height) return 1;
    if (texture) SDL_DestroyTexture(texture);
    texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                SDL_TEXTUREACCESS_STREAMING, width, height);
    if (!texture) {
        fprintf(stderr, "web: SDL_CreateTexture %dx%d failed: %s\n",
                width, height, SDL_GetError());
        texWidth = texHeight = 0;
        return 0;
    }
    texWidth = width;
    texHeight = height;
    /* Match the canvas backing store to the texture so CSS integer
     * scaling in the shell works from a known resolution. */
    SDL_SetWindowSize(window, width, height);
    return 1;
}

void webPresentFrame(void)
{
    FrameBuffer* fb;
    void* pixels;
    int pitch;
    int zoom, width, height, borderX, borderY;
    char* dst;

    if (!webVideo) return;
    if (!renderer && !headless()) return;

    fb = frameBufferFlipViewFrame(0);
    if (!fb) fb = frameBufferGetWhiteNoiseFrame();
    if (!fb || fb->maxWidth <= 0 || fb->lines <= 0) return;

    if (fb->maxWidth <= LOGICAL_WIDTH && fb->lines <= LOGICAL_HEIGHT) {
        zoom = 2;
        width = LOGICAL_WIDTH * zoom;
        height = LOGICAL_HEIGHT * zoom;
    } else {
        /* zoom 1: reserve pitch for doubleWidth lines, which
         * videoRender expands to maxWidth*2 pixels even at zoom 1. */
        zoom = 1;
        width = fb->maxWidth * 2;
        height = fb->lines;
        if (width > FB_MAX_LINE_WIDTH * 2) width = FB_MAX_LINE_WIDTH * 2;
        if (height > FB_MAX_LINES) height = FB_MAX_LINES;
    }
    {
        /* Rendered width: maxWidth*2 at zoom 2, and at zoom 1 only
         * when some line is doubleWidth. */
        int rendered = fb->maxWidth * zoom;
        if (zoom == 1) {
            int i;
            for (i = 0; i < fb->lines; i++) {
                if (fb->line[i].doubleWidth) {
                    rendered = fb->maxWidth * 2;
                    break;
                }
            }
        }
        borderX = (width - rendered) / 2;
        if (borderX < 0) borderX = 0;
    }
    borderY = (height - fb->lines * zoom) / 2;
    if (borderY < 0) borderY = 0;

    if (headless()) {
        static char* buffer = NULL;
        pitch = width * 4;
        if (!buffer) buffer = (char*)malloc((size_t)FB_MAX_LINE_WIDTH * 2 *
                                            FB_MAX_LINES * 2 * 4);
        pixels = buffer;
    } else {
        if (!ensureTexture(width, height)) return;
        if (SDL_LockTexture(texture, NULL, &pixels, &pitch) != 0) return;
    }
    memset(pixels, 0, (size_t)pitch * height);
    dst = (char*)pixels + borderY * pitch + borderX * 4;
    /* canChangeZoom=0: pin the geometry computed above (videoRender
     * would otherwise be free to downgrade zoom 2 to 1). */
    videoRender(webVideo, fb, 32, zoom, dst, 0, pitch, 0);

    /* Headless boot proof: with WEBMSX_DEBUG set, log a frame counter
     * and an FNV-1a checksum of the rendered pixels every 120 frames.
     * A changing checksum that settles means the machine booted and
     * drew a stable screen. */
    {
        static long frameCount = 0;
        static int debug = -1;
        if (debug < 0) debug = webEnvFlag("WEBMSX_DEBUG");
        frameCount++;
        if (debug && (frameCount % 120) == 0) {
            const unsigned char* p = (const unsigned char*)pixels;
            unsigned hash = 2166136261u;
            size_t i, n = (size_t)pitch * height;
            for (i = 0; i < n; i += 16) {
                hash ^= p[i];
                hash *= 16777619u;
            }
            fprintf(stderr,
                    "web: frame %ld fb %dx%d tex %dx%d checksum %08x"
                    " v9968=%d shownMode=%d videoActive=%d/%d\n",
                    frameCount, fb->maxWidth, fb->lines,
                    width, height, hash,
                    romMapperV9968CartIsPresent(),
                    romMapperV9968CartGetShownScreenMode(),
                    videoManagerGetActive(), videoManagerGetCount());
            /* WEBMSX_DUMP=1: overwrite /frame-dump.ppm (MEMFS) with
             * the presented frame at each debug log point; the Node
             * harness copies it to the host (headless inspection). */
            if (headless() && webEnvFlag("WEBMSX_DUMP")) {
                FILE* f = fopen("/frame-dump.ppm", "wb");
                if (f) {
                    int x, y;
                    fprintf(f, "P6\n%d %d\n255\n", width, height);
                    for (y = 0; y < height; y++) {
                        const unsigned char* row =
                            (const unsigned char*)pixels + y * pitch;
                        for (x = 0; x < width; x++) {
                            /* ARGB8888 in memory: B,G,R,A (LE) */
                            fputc(row[x * 4 + 2], f);
                            fputc(row[x * 4 + 1], f);
                            fputc(row[x * 4 + 0], f);
                        }
                    }
                    fclose(f);
                }
            }
        }
    }
    if (headless()) return;
    SDL_UnlockTexture(texture);

    SDL_RenderClear(renderer);
    SDL_RenderCopy(renderer, texture, NULL, NULL);
    SDL_RenderPresent(renderer);
}

static int presentRequested = 0;

int archUpdateEmuDisplay(int synchronous)
{
    (void)synchronous;
    presentRequested = 1;
    return 1;
}

void webPresentIfNeeded(void)
{
    static UInt32 lastFramesRun = 0;
    static int debug = -1;
    static long presents = 0, fresh = 0, repeated = 0, skipped = 0;
    UInt32 framesRun = emulatorGetFramesRun();
    UInt32 delta = framesRun - lastFramesRun;

    if (debug < 0) debug = webEnvFlag("WEBMSX_DEBUG");
    if (emulatorGetState() == EMU_RUNNING && delta <= 10) {
        /* Counts per yield while running: 1 new VDP frame is smooth,
         * 0 repeats the last picture, 2+ drops pictures. A larger jump
         * is a machine restart (media inserted), not pacing. */
        if (delta == 0) repeated++;
        else { fresh++; skipped += delta - 1; }
        if (debug && ++presents % 600 == 0) {
            fprintf(stderr, "web: pacing yields=%ld new=%ld repeat=%ld dropped=%ld\n",
                    presents, fresh, repeated, skipped);
        }
    }
    if (delta == 0 && !(presentRequested && emulatorGetState() != EMU_RUNNING))
        return;
    lastFramesRun = framesRun;
    presentRequested = 0;
    webPresentFrame();
}

void archUpdateEmuDisplayConfig(void)
{
    /* Shell handles canvas sizing via CSS. */
}

void archPumpEmuDisplay(void)
{
    webPresentFrame();
}

int archGetFramesPerSecond(void)
{
    return 60;
}

void archVideoOutputChange(void)
{
}
