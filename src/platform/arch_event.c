/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus */
/* Events and semaphores, single-threaded Asyncify edition.
 *
 * Win32 semantics: events are auto-reset (CreateEvent(NULL, 0, ...)).
 * There is only one thread, so "waiting" means: drive the emulator
 * sync timer (which presents frames and sets the sync event), poll
 * input, then suspend the WASM stack with emscripten_sleep() to yield
 * to the browser event loop until roughly the next display frame.
 */
#include <stdlib.h>
#include <emscripten.h>

#include "ArchEvent.h"
#include "web_platform.h"

typedef struct {
    int signaled;
    int isSemaphore;
    int count;
} WebEvent;

void* archEventCreate(int initState)
{
    WebEvent* e = (WebEvent*)calloc(1, sizeof(WebEvent));
    e->signaled = initState ? 1 : 0;
    return e;
}

void archEventDestroy(void* event)
{
    free(event);
}

void archEventSet(void* event)
{
    if (event) ((WebEvent*)event)->signaled = 1;
}

/* Yield to the browser until about the next 60 Hz frame boundary.
 * Sleeping in frame-sized steps keeps Asyncify suspend/resume overhead
 * low; WaitForSync measures elapsed wall time and budgets emulation
 * accordingly, so pacing stays correct. */
static void yieldToBrowser(double deadlineMs)
{
    double now = webNowMs();
    double frameMs = 1000.0 / 60.0;
    double next = now + frameMs;
    double target = next < deadlineMs ? next : deadlineMs;
    int sleepMs = (int)(target - now + 0.5);
    if (sleepMs < 1) sleepMs = 1;
    emscripten_sleep((unsigned)sleepMs);
}

void archEventWait(void* event, int timeout)
{
    WebEvent* e = (WebEvent*)event;
    double deadline = timeout < 0 ? 1e18 : webNowMs() + timeout;

    if (!e) return;
    for (;;) {
        if (e->isSemaphore) {
            if (e->count > 0) { e->count--; return; }
        } else if (e->signaled) {
            e->signaled = 0;
            return;
        }
        if (webNowMs() >= deadline) return;

        /* The sync timer callback presents the frame and sets the
         * event WaitForSync is waiting on. */
        webDriveTimers();
        webPollEvents();

        if (e->isSemaphore ? e->count > 0 : e->signaled) continue;
        if (webNowMs() >= deadline) return;
        yieldToBrowser(deadline);
    }
}

void* archSemaphoreCreate(int initCount)
{
    WebEvent* e = (WebEvent*)calloc(1, sizeof(WebEvent));
    e->isSemaphore = 1;
    e->count = initCount;
    return e;
}

void archSemaphoreDestroy(void* semaphore)
{
    free(semaphore);
}

void archSemaphoreSignal(void* semaphore)
{
    WebEvent* e = (WebEvent*)semaphore;
    if (e && e->count < 100) e->count++;
}

void archSemaphoreWait(void* semaphore, int timeout)
{
    archEventWait(semaphore, timeout);
}

int archSemaphoreWaitTimeout(void* semaphore, int timeout)
{
    WebEvent* e = (WebEvent*)semaphore;
    double deadline;
    if (!e) return 0;
    deadline = timeout < 0 ? 1e18 : webNowMs() + timeout;
    for (;;) {
        if (e->count > 0) { e->count--; return 1; }
        if (webNowMs() >= deadline) return 0;
        webDriveTimers();
        webPollEvents();
        if (e->count > 0) continue;
        if (webNowMs() >= deadline) return 0;
        yieldToBrowser(deadline);
    }
}

int archWaitForAckOrSuspend(void* ackEvent, int timeoutMs)
{
    /* Win32 modal-loop concern; on web there is no modal loop and no
     * second thread to suspend, so this is a plain timed wait. */
    WebEvent* e = (WebEvent*)ackEvent;
    archEventWait(ackEvent, timeoutMs);
    return (e && e->signaled) ? ARCH_WAIT_ACK : ARCH_WAIT_TIMEOUT;
}

void archEmuSuspendSignal(void)
{
    /* No second thread to wake. */
}
