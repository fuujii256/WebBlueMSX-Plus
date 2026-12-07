/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus */
/* Explicit stubs for Arch API surface the web build does not
 * implement in Phase 1: desktop dialogs/menus/themes, CD-ROM,
 * ethernet, MIDI, printer, UART, video-in, screen capture/recording.
 * Each returns a benign "unavailable/cancelled" result. Anything the
 * core actually needs for boot/play is implemented for real in the
 * other arch_*.c files; if a stub here turns out to matter, it will
 * show up as a missing feature, not a crash. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ArchBitmap.h"
#include "ArchCdrom.h"
#include "ArchDialog.h"
#include "ArchEth.h"
#include "ArchMenu.h"
#include "ArchMidi.h"
#include "ArchNotifications.h"
#include "ArchPrinter.h"
#include "ArchText.h"
#include "ArchUart.h"
#include "ArchVideoIn.h"

/* --- ArchBitmap (theme/OSD bitmaps; dimensions only) --- */
struct ArchBitmap { int width; int height; };
static ArchBitmap* bitmapNew(int w, int h)
{
    ArchBitmap* bm = (ArchBitmap*)calloc(1, sizeof(ArchBitmap));
    bm->width = w; bm->height = h;
    return bm;
}
ArchBitmap* archBitmapCreate(int width, int height) { return bitmapNew(width, height); }
ArchBitmap* archBitmapCreateFromFile(const char* filename) { (void)filename; return bitmapNew(0, 0); }
ArchBitmap* archBitmapCreateFromId(int id) { (void)id; return bitmapNew(0, 0); }
ArchBitmap* archBitmapCreateScaledCopy(ArchBitmap* src, int dstWidth, int dstHeight)
{ (void)src; return bitmapNew(dstWidth, dstHeight); }
ArchBitmap* archBitmapCreateScaledCopySmooth(ArchBitmap* src, int dstWidth, int dstHeight)
{ (void)src; return bitmapNew(dstWidth, dstHeight); }
void archBitmapDestroy(ArchBitmap* bm) { free(bm); }
int archBitmapGetWidth(ArchBitmap* bm) { return bm ? bm->width : 0; }
int archBitmapGetHeight(ArchBitmap* bm) { return bm ? bm->height : 0; }
void archBitmapDraw(ArchBitmap* bm, void* dc, int xd, int yd, int xs, int ys, int w, int h)
{ (void)bm; (void)dc; (void)xd; (void)yd; (void)xs; (void)ys; (void)w; (void)h; }
void archBitmapCopy(ArchBitmap* dst, int xd, int yd, ArchBitmap* src, int xs, int ys, int w, int h)
{ (void)dst; (void)xd; (void)yd; (void)src; (void)xs; (void)ys; (void)w; (void)h; }
void archBitmapDrawMark(void* dc, int x, int y, int w, int h, int cx, int cy, int cw, int ch)
{ (void)dc; (void)x; (void)y; (void)w; (void)h; (void)cx; (void)cy; (void)cw; (void)ch; }
int archRGB(int r, int g, int b) { return (r << 16) | (g << 8) | b; }

/* --- ArchCdrom (no CD-ROM on web) --- */
ArchCdrom* archCdromCreate(CdromXferCompCb cb, void* ref) { (void)cb; (void)ref; return NULL; }
void archCdromDestroy(ArchCdrom* c) { (void)c; }
void archCdromHwReset(ArchCdrom* c) { (void)c; }
void archCdromBusReset(ArchCdrom* c) { (void)c; }
void archCdromDisconnect(ArchCdrom* c) { (void)c; }
int archCdromExecCmd(ArchCdrom* c, const UInt8* cdb, UInt8* buf, int size)
{ (void)c; (void)cdb; (void)buf; (void)size; return 0; }
int archCdromIsXferComplete(ArchCdrom* c, int* len) { (void)c; if (len) *len = 0; return 1; }
UInt8 archCdromGetStatusCode(ArchCdrom* c) { (void)c; return 0; }
int archCdromGetSenseKeyCode(ArchCdrom* c) { (void)c; return 0; }
void archCdromLoadState(ArchCdrom* c) { (void)c; }
void archCdromSaveState(ArchCdrom* c) { (void)c; }
void* archCdromBufferMalloc(size_t size) { return malloc(size); }
void archCdromBufferFree(void* ptr) { free(ptr); }

/* --- ArchDialog (no desktop dialogs; messages go to console) --- */
void archShowPropertiesDialog(PropPage page) { (void)page; }
void archShowLanguageDialog(void) {}
void archShowHelpDialog(void) {}
void archShowAboutDialog(void) {}
void archShowCassettePosDialog(void) {}
void archShowShortcutsEditor(void) {}
void archShowKeyboardEditor(void) {}
void archShowMixer(void) {}
void archShowDebugger(void) {}
void archShowTrainer(void) {}
void archShowMachineEditor(void) {}
void archShowNoRomInZipDialog(void) { fprintf(stderr, "web: no ROM in zip\n"); }
void archShowNoDiskInZipDialog(void) { fprintf(stderr, "web: no disk in zip\n"); }
void archShowNoCasInZipDialog(void) { fprintf(stderr, "web: no cassette in zip\n"); }
void archShowUnknownFileTypeDialog(const char* fileName)
{ fprintf(stderr, "web: unknown file type: %s\n", fileName ? fileName : "?"); }
void archShowStartEmuFailDialog(const char* machineName)
{ fprintf(stderr, "web: failed to start machine: %s\n", machineName ? machineName : "?"); }
void archShowDirDiskSkippedDialog(int a, int b, int c) { (void)a; (void)b; (void)c; }
void archShowDirUnreadable(const char* directory)
{ fprintf(stderr, "web: unreadable directory: %s\n", directory ? directory : "?"); }
int archDirUnattended(void) { return 1; }
void archReportDirUnattended(const char* directory, int written)
{ (void)directory; (void)written; }
int archAskDirChanges(const char* d, int a, int b, int c, int e, int f)
{ (void)d; (void)a; (void)b; (void)c; (void)e; (void)f; return 1; }
int archAskDirInvalid(const char* directory) { (void)directory; return 1; }
int archAskDirHostError(const char* directory) { (void)directory; return 1; }
void archShowDirStateLoaded(void) {}
void archShowDirWriteFailed(int failed, const char* session)
{ (void)failed; (void)session; }
void archShowGameReaderUnavailableDialog(int reason, int cartSlot)
{ (void)reason; (void)cartSlot; }
void archMaximizeWindow(void) {}
void archMinimizeWindow(void) {}
void archCloseWindow(void) {}

/* --- ArchEth (no ethernet) --- */
void archEthGetMacAddress(UInt8* macAddress) { memset(macAddress, 0, 6); }
void archEthCreate(void) {}
void archEthDestroy(void) {}
int archEthSendPacket(UInt8* buffer, UInt32 length) { (void)buffer; (void)length; return 0; }
int archEthRecvPacket(UInt8** buffer, UInt32* length)
{ (void)buffer; if (length) *length = 0; return 0; }

/* --- ArchMenu (shell has its own minimal UI) --- */
void archUpdateMenu(int show) { (void)show; }
void archShowMenuSpecialCart1(int x, int y) { (void)x; (void)y; }
void archShowMenuSpecialCart2(int x, int y) { (void)x; (void)y; }
void archShowMenuReset(int x, int y) { (void)x; (void)y; }
void archShowMenuHelp(int x, int y) { (void)x; (void)y; }
void archShowMenuRun(int x, int y) { (void)x; (void)y; }
void archShowMenuFile(int x, int y) { (void)x; (void)y; }
void archShowMenuCart1(int x, int y) { (void)x; (void)y; }
void archShowMenuCart2(int x, int y) { (void)x; (void)y; }
void archShowMenuHarddisk(int x, int y) { (void)x; (void)y; }
void archShowMenuDiskA(int x, int y) { (void)x; (void)y; }
void archShowMenuDiskB(int x, int y) { (void)x; (void)y; }
void archShowMenuCassette(int x, int y) { (void)x; (void)y; }
void archShowMenuPrinter(int x, int y) { (void)x; (void)y; }
void archShowMenuZoom(int x, int y) { (void)x; (void)y; }
void archShowMenuOptions(int x, int y) { (void)x; (void)y; }
void archShowMenuTools(int x, int y) { (void)x; (void)y; }
void archShowMenuJoyPort1(int x, int y) { (void)x; (void)y; }
void archShowMenuJoyPort2(int x, int y) { (void)x; (void)y; }
int archMenuStripHeight(void) { return 0; }
void archSetDpiOverride(unsigned int dpi) { (void)dpi; }

/* --- ArchMidi (no MIDI devices) --- */
void archMidiEnable(int enable) { (void)enable; }
int archMidiGetNoteOn(void) { return 0; }
void archMidiUpdateVolume(int left, int right) { (void)left; (void)right; }
void archMidiLoadState(void) {}
void archMidiSaveState(void) {}
ArchMidi* archMidiInCreate(int device, ArchMidiInCb cb, void* ref)
{ (void)device; (void)cb; (void)ref; return NULL; }
void archMidiInDestroy(ArchMidi* m) { (void)m; }
int archMidiInGetNoteOn(ArchMidi* m, int note) { (void)m; (void)note; return 0; }
ArchMidi* archMidiOutCreate(int device) { (void)device; return NULL; }
void archMidiOutDestroy(ArchMidi* m) { (void)m; }
void archMidiOutTransmit(ArchMidi* m, UInt8 value) { (void)m; (void)value; }

/* --- ArchNotifications (capture/record/theme/window: stubs;
 *     display present lives in arch_video.c) --- */
void* archScreenCapture(ScreenCaptureType type, int* bitmapSize, int onlyBmp)
{ (void)type; (void)onlyBmp; if (bitmapSize) *bitmapSize = 0; return NULL; }
void archScreenCaptureAs(void) {}
int archScreenCaptureToFile(ScreenCaptureType type, const char* fname)
{ (void)type; (void)fname; return 0; }
void archDiskQuickChangeNotify(void) {}
void archEmulationStartNotification(void) { fprintf(stderr, "web: emulation started\n"); }
void archEmulationStopNotification(void) { fprintf(stderr, "web: emulation stopped\n"); }
void archEmulationStartFailure(void) { fprintf(stderr, "web: emulation start failed\n"); }
void archReplaySaveFailure(const char* fileName)
{ fprintf(stderr, "web: replay save failed: %s\n", fileName ? fileName : "?"); }
void archReplayMissing(const char* fileName)
{ fprintf(stderr, "web: replay missing: %s\n", fileName ? fileName : "?"); }
void archRecordVideoStart(const char* overrideFilename) { (void)overrideFilename; }
void archRecordVideoStop(void) {}
int archRecordVideoIsActive(void) { return 0; }
void archCaptureToastSaved(const char* savedPath)
{ fprintf(stderr, "web: saved %s\n", savedPath ? savedPath : "?"); }
void archCaptureToastInfo(const char* message)
{ fprintf(stderr, "web: %s\n", message ? message : ""); }
void archQuit(void) {}
void archThemeSetNext(void) {}
void archThemeUpdate(struct Theme* theme) { (void)theme; }
void archUpdateWindow(void) {}
void archMinimizeMainWindow(void) {}
void* archWindowCreate(struct Theme* theme, int childWindow)
{ (void)theme; (void)childWindow; return NULL; }
void archWindowApplyOwnership(void* hwnd) { (void)hwnd; }
void archWindowApplyOwnershipAll(void) {}
void archWindowStartMove(void) {}
void archWindowMove(void) {}
void archWindowEndMove(void) {}

/* --- ArchPrinter / ArchText / ArchUart / ArchVideoIn --- */
void archPrinterWrite(UInt8 value) { (void)value; }
int archPrinterCreate(void) { return 0; }
void archPrinterDestroy(void) {}
void archForceFormFeed(void) {}

struct ArchText { int height; };
ArchText* archTextCreate(int height, int color, int rightAligned)
{
    ArchText* t = (ArchText*)calloc(1, sizeof(ArchText));
    (void)color; (void)rightAligned;
    t->height = height;
    return t;
}
void archTextDestroy(ArchText* text) { free(text); }
void archTextDraw(ArchText* text, void* dc, int x, int y, int w, int h, char* string)
{ (void)text; (void)dc; (void)x; (void)y; (void)w; (void)h; (void)string; }

void archUartTransmit(UInt8 value) { (void)value; }
int archUartCreate(void (*archUartReceiveCallback)(UInt8))
{ (void)archUartReceiveCallback; return 0; }
void archUartDestroy(void) {}

int archVideoInIsVideoConnected(void) { return 0; }
UInt16* archVideoInBufferGet(int width, int height)
{ (void)width; (void)height; return NULL; }
void archVideoCaptureSave(void) {}
