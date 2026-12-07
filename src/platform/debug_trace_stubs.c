/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus */
/* DebugTrace is excluded from the web build (its implementation is
 * Win32-specific). These no-op definitions keep the core linking;
 * debugTraceArmed stays 0 so all DEBUG_TRACE macro sites short-circuit
 * and there is no runtime cost beyond the flag test. */
#include <string.h>
#include "DebugTrace.h"
#include "MsxTypes.h"

volatile UInt32 debugTraceArmed = 0;
volatile UInt8 debugTracePorts[DEBUG_TRACE_PORT_BYTES];

void debugTraceEmit(UInt16 source, UInt16 kind, UInt32 time, UInt32 link, UInt32 a, UInt32 b)
{ (void)source; (void)kind; (void)time; (void)link; (void)a; (void)b; }
UInt32 debugTraceNewLink(void) { return 0; }
int debugTraceIsWriter(void) { return 0; }
void debugTraceTick(UInt32 now) { (void)now; }
UInt16 debugTraceSourceRegister(int classId, const DebugTraceClassDesc* desc, const char* name)
{ (void)classId; (void)desc; (void)name; return 0; }
void debugTraceSourceUnregister(UInt16 source) { (void)source; }
int debugTraceSourceGet(UInt16 source, DebugTraceSource* out)
{ (void)source; (void)out; return 0; }
void debugTraceArm(UInt32 classMask, int on) { (void)classMask; (void)on; }
void debugTraceSetArmCb(DebugTraceArmCb cb) { (void)cb; }
void debugTracePortsHold(UInt8* held, const UInt8* want) { (void)held; (void)want; }
void debugTracePortsRelease(UInt8* held) { (void)held; }
void debugTraceBreak(int reason) { (void)reason; }
void debugTraceResume(int reason, UInt32 now, int ownThread)
{ (void)reason; (void)now; (void)ownThread; }
UInt32 debugTraceSeq(void) { return 0; }
UInt32 debugTraceEpoch(void) { return 0; }
int debugTraceRead(UInt32 afterSeq, DebugTraceRecord* out, int max,
                   UInt32* firstSeq, UInt32* dropped)
{
    (void)afterSeq; (void)out; (void)max;
    if (firstSeq) *firstSeq = 0;
    if (dropped) *dropped = 0;
    return 0;
}
int debugTraceFormat(const DebugTraceSource* src, const DebugTraceRecord* rec,
                     const DebugTraceRecord* cont, char* out, int size)
{
    (void)src; (void)rec; (void)cont;
    if (out && size > 0) out[0] = 0;
    return 0;
}
int debugTraceHasCont(const DebugTraceSource* src, const DebugTraceRecord* rec)
{ (void)src; (void)rec; return 0; }

/* R800 debug trap hook (Win32/Sdl mains defined it as a no-op too). */
void archTrap(UInt8 value) { (void)value; }
