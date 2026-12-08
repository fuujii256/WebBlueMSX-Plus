/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus */
/* webBlueMSX+ entry point.
 *
 * Init sequence adapted from the old bluemsxlite main (Src/Sdl) and
 * the Win32 main, trimmed to what the web shell needs. The emulator
 * runs single-threaded: emulatorStart() blocks in boardRun() until
 * archPollEvent reports a pending media insertion, at which point we
 * insert and restart from here (never nested inside WaitForSync).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <emscripten.h>

#include "Properties.h"
#include "Emulator.h"
#include "CommandLine.h"
#include "LaunchFile.h"
#include "Actions.h"
#include "ArchFile.h"
#include "AudioMixer.h"
#include "VideoRender.h"
#include "FrameBuffer.h"
#include "Machine.h"
#include "Board.h"
#include "Language.h"
#include "MediaDb.h"
#include "JoystickPort.h"
#include "KeyMatrixInput.h"
#include "PrinterIO.h"
#include "UartIO.h"
#include "MidiIO.h"
#include "Casette.h"
#include "web_platform.h"

Properties* webProperties = NULL;
Video* webVideo = NULL;
Mixer* webMixer = NULL;

static char* pendingMedia = NULL;

int webHasPendingMedia(void)
{
    return pendingMedia != NULL;
}

char* webTakePendingMedia(void)
{
    char* p = pendingMedia;
    pendingMedia = NULL;
    return p;
}

/* Called from JS (drag & drop / ?rom=) after the file has been
 * written into MEMFS. Only queues the path; insertion happens in the
 * main loop after boardRun exits. Safe to call while the WASM stack
 * is suspended in Asyncify. */
EMSCRIPTEN_KEEPALIVE
void webInsertMedia(const char* path)
{
    free(pendingMedia);
    pendingMedia = strdup(path);
    fprintf(stderr, "web: media queued: %s\n", path);
}

static int hasExtension(const char* path, const char* ext)
{
    size_t lp = strlen(path), le = strlen(ext);
    return lp > le && strcasecmp(path + lp - le, ext) == 0;
}

static void insertMedia(const char* path)
{
    if (hasExtension(path, ".dsk") || hasExtension(path, ".di1") ||
        hasExtension(path, ".di2")) {
        insertDiskette(webProperties, 0, path, NULL, 1);
    } else if (hasExtension(path, ".cas")) {
        insertCassette(webProperties, 0, path, NULL, 1);
    } else {
        /* .rom/.mx1/.mx2/.zip and anything else: cartridge slot 1,
         * ROM type auto-detected (database + heuristics). */
        {
            FILE* f = fopen(path, "rb");
            unsigned char hdr[4] = {0, 0, 0, 0};
            long size = -1;
            if (f) {
                fseek(f, 0, SEEK_END);
                size = ftell(f);
                fseek(f, 0, SEEK_SET);
                if (fread(hdr, 1, 4, f) != 4) { /* short file */ }
                fclose(f);
            }
            fprintf(stderr, "web: inserting cartridge %s size %ld hdr %02x %02x %02x %02x\n",
                    path, size, hdr[0], hdr[1], hdr[2], hdr[3]);
        }
        int rv = insertCartridge(webProperties, 0, path, NULL,
                                 ROM_UNKNOWN, 1);
        fprintf(stderr, "web: insertCartridge %s -> %d (type %d)\n",
                path, rv, webProperties->media.carts[0].type);
    }
}

static void setDefaultPaths(void)
{
    /* MEMFS root holds preloaded /Machines and /Databases. Writable
     * dirs (SRAM, QuickSave, ...) live alongside; they vanish on
     * reload in Phase 1 (no IDBFS yet). */
    propertiesSetDirectory("/", "/");
    machineSetDirectory("/Machines");
    archCreateDirectory("/SRAM");
    boardSetDirectory("/SRAM");
    archCreateDirectory("/QuickSave");
    actionSetQuickSaveSetDirectory("/QuickSave", "");
    archCreateDirectory("/Audio Capture");
    actionSetAudioCaptureSetDirectory("/Audio Capture", "");
    archCreateDirectory("/Video Capture");
    actionSetVideoCaptureSetDirectory("/Video Capture", "");
    mediaDbLoad("/Databases");
}

int main(int argc, char** argv)
{
    int i;
    (void)argc; (void)argv;

    setDefaultPaths();

    /* useDefault=1: ignore any ini, start from built-in defaults,
     * then override what the web build needs. */
    webProperties = propCreate(1, 0, P_KBD_EUROPEAN, 0, "");
    if (!webProperties) {
        fprintf(stderr, "web: propCreate failed\n");
        return 1;
    }

    /* Default machine: turbo R (C-BIOS). */
    strcpy(webProperties->emulation.machineName, "MSXturboR - C-BIOS");
    webProperties->emulation.syncMethod = P_EMU_SYNCAUTO;
    webProperties->video.frameSkip = 0;

    /* CPU budget: the page has no rewind UI, so skip the reverse-play
     * snapshots (a state save every 50 ms, about a seventh of the
     * emulation time), and instantiate only the FM backends that are
     * heard. The desktop defaults also run the other YM2413/Y8950
     * cores in the background for instant switching; NukedOPLL alone
     * cost more than the Z80/R800. */
    webProperties->emulation.reverseEnable = 0;
    webProperties->sound.chip.ym2413BackendActive          = PROP_YM2413_BACKEND_EMU2413;
    webProperties->sound.chip.ym2413BackendOpenmsxEnabled  = 0;
    webProperties->sound.chip.ym2413BackendOpenmsx2Enabled = 0;
    webProperties->sound.chip.ym2413BackendEmu2413Enabled  = 1;
    webProperties->sound.chip.ym2413BackendNukedEnabled    = 0;
    webProperties->sound.chip.y8950BackendActive           = PROP_Y8950_BACKEND_EMU8950;
    webProperties->sound.chip.y8950BackendFmoplEnabled     = 0;
    webProperties->sound.chip.y8950BackendEmu8950Enabled   = 1;
    webProperties->sound.chip.y8950BackendOpenmsxEnabled   = 0;

    /* Default configuration: V9968 cartridge (with geo3d, 4MB VRAM)
     * in cartridge slot 2, mirroring the desktop "Insert Special ->
     * VDP cartridge -> V9968 cartridge" menu action, which is just a
     * cartridge of type ROM_V9968CART named CARTNAME_V9968CART in
     * properties. emulatorStart() copies properties carts into the
     * board device info, so setting it here inserts the cartridge at
     * every (re)start, including after a user ROM is dropped into
     * slot 1. Slot 1 stays free for the game ROM. Opt out with
     * ?v9968=0 in the page URL (the shell translates it to the
     * WEBMSX_NO_V9968 flag checked here). */
    if (!webEnvFlag("WEBMSX_NO_V9968")) {
        strcpy(webProperties->media.carts[1].fileName, CARTNAME_V9968CART);
        webProperties->media.carts[1].fileNameInZip[0] = 0;
        webProperties->media.carts[1].type = ROM_V9968CART;
        fprintf(stderr, "web: V9968 cartridge in slot 2 (default)\n");
    } else {
        fprintf(stderr, "web: V9968 cartridge disabled (WEBMSX_NO_V9968)\n");
    }

    webVideo = videoCreate();
    videoSetColors(webVideo, webProperties->video.saturation,
                   webProperties->video.brightness,
                   webProperties->video.contrast,
                   webProperties->video.gamma);
    videoSetScanLines(webVideo, webProperties->video.scanlinesEnable,
                      webProperties->video.scanlinesPct);
    videoSetColorSaturation(webVideo,
                            webProperties->video.colorSaturationEnable,
                            webProperties->video.colorSaturationWidth);

    if (!webVideoInit()) return 1;
    webInputInit();

    webMixer = mixerCreate();
    emulatorInit(webProperties, webMixer);
    actionInit(webVideo, webProperties, webMixer);
    langInit();
    langSetLanguage(webProperties->language);
    keyMatrixInputInit();
    tapeSetReadOnly(webProperties->cassette.readOnly);

    webProperties->joy1.typeId = JOYSTICK_PORT_JOYSTICK;
    strcpy(webProperties->joy1.type, "joystick");
    joystickPortSetType(0, webProperties->joy1.typeId);
    joystickPortSetType(1, webProperties->joy2.typeId);
    printerIoSetType(webProperties->ports.Lpt.type, webProperties->ports.Lpt.fileName);
    uartIoSetType(webProperties->ports.Com.type, webProperties->ports.Com.fileName);
    midiIoSetMidiOutType(webProperties->sound.MidiOut.type, webProperties->sound.MidiOut.fileName);
    midiIoSetMidiInType(webProperties->sound.MidiIn.type, webProperties->sound.MidiIn.fileName);
    ykIoSetMidiInType(webProperties->sound.YkIn.type, webProperties->sound.YkIn.fileName);

    emulatorRestartSound();
    for (i = 0; i < MIXER_CHANNEL_TYPE_COUNT; i++) {
        mixerSetChannelTypeVolume(webMixer, i, webProperties->sound.mixerChannel[i].volume);
        mixerSetChannelTypePan(webMixer, i, webProperties->sound.mixerChannel[i].pan);
        mixerEnableChannelType(webMixer, i, webProperties->sound.mixerChannel[i].enable);
    }
    mixerSetMasterVolume(webMixer, webProperties->sound.masterVolume);
    mixerEnableMaster(webMixer, webProperties->sound.masterEnable);

    videoUpdateAll(webVideo, webProperties);
    mediaDbSetDefaultRomType(webProperties->cartridge.defaultType);

    {
        Machine* machine = machineCreate(webProperties->emulation.machineName);
        if (machine != NULL) {
            boardSetMachine(machine);
            machineDestroy(machine);
        } else {
            fprintf(stderr, "web: machineCreate failed for %s\n",
                    webProperties->emulation.machineName);
        }
    }
    boardSetFdcTimingEnable(webProperties->emulation.enableFdcTiming);
    boardSetY8950Enable(webProperties->sound.chip.enableY8950);
    boardSetYm2413Enable(webProperties->sound.chip.enableYM2413);
    boardSetMoonsoundEnable(webProperties->sound.chip.enableMoonsound);
    boardSetVideoAutodetect(webProperties->video.detectActiveMonitor);

    /* Main loop: each iteration blocks inside boardRun (via
     * emulatorStart or insertCartridge's autostart) until a pending
     * media insertion makes archPollEvent exit the loop. */
    for (;;) {
        char* media = webTakePendingMedia();
        if (media) {
            insertMedia(media);
            free(media);
        } else {
            emulatorStart(NULL);
        }
    }
    return 0;
}
