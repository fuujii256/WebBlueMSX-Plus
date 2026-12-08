/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus */
/* Threads: there are none. The emulator runs on the main thread
 * (SINGLE_THREADED); archThreadCreate is only reached by subsystems
 * that are stubbed out on web, so it logs and returns NULL rather
 * than silently pretending a thread exists. */
#include <stdio.h>
#include <emscripten.h>

#include "ArchThread.h"
#include "web_platform.h"

void* archThreadCreate(void (*entryPoint)(), int priority)
{
    (void)entryPoint; (void)priority;
    fprintf(stderr, "web: archThreadCreate called (no threads on web)\n");
    return NULL;
}

void* archThreadCreateEx(void (*entryPoint)(), int priority, int stacksize)
{
    (void)stacksize;
    return archThreadCreate(entryPoint, priority);
}

void archThreadJoin(void* thread, int timeout)
{
    (void)thread; (void)timeout;
}

void archThreadDestroy(void* thread)
{
    (void)thread;
}

void archThreadSleep(int milliseconds)
{
    if (milliseconds > 0) {
        emscripten_sleep((unsigned)milliseconds);
        webSetEmuClock(webNowMs());
    }
}

void archMemoryBarrier(void)
{
    __sync_synchronize();
}

void* archThreadBeginEmulationProfile(int enable)
{
    (void)enable;
    return NULL;
}

void archThreadEndEmulationProfile(void* handle)
{
    (void)handle;
}
