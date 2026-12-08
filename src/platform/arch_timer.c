/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus */
/* Timers. archCreateTimer only records the callback; it is driven
 * from archEventWait (webDriveTimers) because there is no timer
 * thread. The emulator sync timer callback self-paces using
 * archGetSystemUpTime, so driving it on every wait is sufficient. */
#include <stdlib.h>
#include <emscripten.h>

#include "ArchTimer.h"
#include "web_platform.h"

double webNowMs(void)
{
    return emscripten_get_now();
}

EM_JS(int, webEnvFlag, (const char* name), {
    var key = UTF8ToString(name);
    if (typeof process !== 'undefined' && process.env && process.env[key])
        return 1;
    if (typeof location !== 'undefined' && location.search) {
        var params = new URLSearchParams(location.search);
        if (params.has(key)) return 1;
    }
    return 0;
})

static double emuClockMs = -1.0;

void webSetEmuClock(double ms)
{
    if (ms > emuClockMs) emuClockMs = ms;
}

UInt32 archGetSystemUpTime(UInt32 frequency)
{
    double ms = emuClockMs >= 0.0 ? emuClockMs : webNowMs();
    return (UInt32)(ms * (double)frequency / 1000.0);
}

UInt32 archGetHiresTimer(void)
{
    return (UInt32)(webNowMs() * 1000.0);
}

#define MAX_TIMERS 8
typedef struct {
    int period;
    int (*callback)(void*);
    int active;
} WebTimer;
static WebTimer timers[MAX_TIMERS];

void* archCreateTimer(int period, int (*timerCallback)(void*))
{
    int i;
    for (i = 0; i < MAX_TIMERS; i++) {
        if (!timers[i].active) {
            timers[i].period = period;
            timers[i].callback = timerCallback;
            timers[i].active = 1;
            return &timers[i];
        }
    }
    return NULL;
}

void archTimerDestroy(void* timer)
{
    WebTimer* t = (WebTimer*)timer;
    if (t) t->active = 0;
}

void webDriveTimers(void)
{
    int i;
    for (i = 0; i < MAX_TIMERS; i++) {
        if (timers[i].active && timers[i].callback) {
            timers[i].callback(&timers[i]);
        }
    }
}

/* Profiling timers (rdtsc): not used for pacing; return elapsed us. */
static unsigned long long rdtscStart[RDTSC_MAX_TIMERS];
static unsigned long long rdtscTotal[RDTSC_MAX_TIMERS];

void rdtsc_start_timer(int timer)
{
    if (timer >= 0 && timer < RDTSC_MAX_TIMERS)
        rdtscStart[timer] = (unsigned long long)(webNowMs() * 1000.0);
}

void rdtsc_end_timer(int timer)
{
    if (timer >= 0 && timer < RDTSC_MAX_TIMERS)
        rdtscTotal[timer] += (unsigned long long)(webNowMs() * 1000.0) - rdtscStart[timer];
}

unsigned long long rdtsc_get_timer(int timer)
{
    if (timer >= 0 && timer < RDTSC_MAX_TIMERS)
        return rdtscTotal[timer];
    return 0;
}
