/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus */
/* Sound: SDL2 audio device fed from a ring buffer. The core mixer
 * pushes Int16 samples via the write callback during emulation
 * slices; SDL's audio callback (main thread, runs while the WASM
 * stack is suspended in Asyncify) pulls them out. Based on the old
 * Src/Sdl/SdlSound.c design, updated to SDL2. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <SDL.h>

#include "ArchSound.h"
#include "AudioMixer.h"
#include "web_platform.h"

typedef struct {
    Mixer* mixer;
    SDL_AudioDeviceID device;
    int started;
    int suspended;
    UInt32 readPtr;
    UInt32 writePtr;
    UInt32 bytesPerSample; /* bytes per frame: channels * sizeof(Int16) */
    UInt32 bufferMask;
    UInt32 bufferSize;
    UInt8* buffer;
} WebSound;

static WebSound snd;

static void soundCallback(void* userdata, Uint8* stream, int length)
{
    UInt32 avail;
    (void)userdata;
    avail = (snd.writePtr - snd.readPtr) & snd.bufferMask;
    if ((UInt32)length > avail) {
        /* Underrun: the emulator fills the ring in bursts, once per
         * display frame. Play silence and keep what is queued, so the
         * next callback starts from a fuller ring instead of draining
         * it to empty again on every callback. */
        memset(stream, 0, length);
        return;
    }
    if (snd.readPtr + (UInt32)length > snd.bufferSize) {
        UInt32 count1 = snd.bufferSize - snd.readPtr;
        memcpy(stream, snd.buffer + snd.readPtr, count1);
        memcpy(stream + count1, snd.buffer, length - count1);
    } else {
        memcpy(stream, snd.buffer + snd.readPtr, length);
    }
    snd.readPtr = (snd.readPtr + length) & snd.bufferMask;
}

/* count is the number of Int16 values in buffer, all channels
 * interleaved (the mixer's fragment size counts both stereo samples),
 * so the byte count is count * 2 whatever the channel count. Scaling
 * it by the frame size, as this once did, wrote every fragment twice
 * as long as it is: the second half was stale mixer memory, and the
 * ring filled twice as fast as the device drained it. */
static Int32 soundWrite(void* dummy, Int16* buffer, UInt32 count)
{
    UInt32 bytes;
    UInt32 used;
    (void)dummy;
    if (!snd.started) return 0;

    /* Headless proof that the mixer is producing samples. */
    {
        static UInt32 totalFrames = 0;
        static int debug = -1;
        UInt32 frames = count / (snd.bytesPerSample / sizeof(Int16));
        if (debug < 0) debug = webEnvFlag("WEBMSX_DEBUG");
        totalFrames += frames;
        if (debug && (totalFrames % 44100) < frames)
            fprintf(stderr, "web: audio frames produced %u\n", totalFrames);
    }

    bytes = count * sizeof(Int16);
    if (bytes >= snd.bufferSize) return 0;
    if (snd.writePtr + bytes > snd.bufferSize) {
        UInt32 count1 = snd.bufferSize - snd.writePtr;
        UInt32 count2 = bytes - count1;
        memcpy(snd.buffer + snd.writePtr, buffer, count1);
        memcpy(snd.buffer, (UInt8*)buffer + count1, count2);
        snd.writePtr = count2;
    } else {
        memcpy(snd.buffer + snd.writePtr, buffer, bytes);
        snd.writePtr = (snd.writePtr + bytes) & snd.bufferMask;
    }
    /* Overrun (the device was not draining, e.g. audio not yet allowed
     * to start): drop the oldest data, keeping half the ring queued,
     * rather than letting the write pointer lap the read pointer. */
    used = (snd.writePtr - snd.readPtr) & snd.bufferMask;
    if (used < bytes) {
        UInt32 keep = (snd.bufferSize / 2) & ~(snd.bytesPerSample - 1);
        snd.readPtr = (snd.writePtr - keep) & snd.bufferMask;
    }
    return 0;
}

void archSoundCreate(Mixer* mixer, UInt32 sampleRate, UInt32 bufferSize, Int16 channels)
{
    SDL_AudioSpec desired, obtained;
    UInt16 samples = 512;

    archSoundDestroy();
    memset(&snd, 0, sizeof(snd));

    /* bufferSize is in ms in the core's convention (see SdlSound.c). */
    {
        UInt32 want = bufferSize * sampleRate / 1000 / 4;
        while (samples < want && samples < 8192) samples *= 2;
    }

    /* WEBMSX_HEADLESS=1 (Node boot check): no SDL audio device; keep
     * the mixer callback so sample production is still exercised. */
    if (webEnvFlag("WEBMSX_HEADLESS")) {
        snd.bufferSize = 1 << 18;
        snd.bufferMask = snd.bufferSize - 1;
        snd.buffer = (UInt8*)calloc(1, snd.bufferSize);
        snd.bytesPerSample = channels * sizeof(Int16);
        snd.mixer = mixer;
        snd.started = 1;
        mixerSetStereo(mixer, channels == 2);
        mixerSetWriteCallback(mixer, soundWrite, NULL, 512);
        fprintf(stderr, "web: audio headless %u Hz, %d ch\n",
                sampleRate, channels);
        return;
    }

    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "web: SDL audio init failed: %s\n", SDL_GetError());
        return;
    }

    memset(&desired, 0, sizeof(desired));
    desired.freq = (int)sampleRate;
    desired.format = AUDIO_S16LSB;
    desired.channels = (Uint8)channels;
    desired.samples = samples;
    desired.callback = soundCallback;

    /* No frequency change: SDL resamples to the AudioContext rate
     * (usually 48 kHz). The mixer could be told the device rate, but
     * most chips (AY8910's BASE_PHASE_STEP, for one) are built for a
     * fixed 44.1 kHz and register no rate callback, so everything
     * played about 9% (1.5 semitones) sharp. */
    snd.device = SDL_OpenAudioDevice(NULL, 0, &desired, &obtained, 0);
    if (!snd.device) {
        fprintf(stderr, "web: SDL_OpenAudioDevice failed: %s\n", SDL_GetError());
        return;
    }

    snd.bufferSize = 1;
    while (snd.bufferSize < 4u * obtained.size) snd.bufferSize *= 2;
    snd.bufferMask = snd.bufferSize - 1;
    snd.buffer = (UInt8*)calloc(1, snd.bufferSize);
    snd.bytesPerSample = obtained.channels * sizeof(Int16);
    snd.mixer = mixer;
    snd.started = 1;
    snd.suspended = 0;

    mixerSetStereo(mixer, channels == 2);
    mixerSetWriteCallback(mixer, soundWrite, NULL,
                          obtained.size / snd.bytesPerSample);

    SDL_PauseAudioDevice(snd.device, 0);
    fprintf(stderr, "web: audio %d Hz, %d ch, buffer %d frames\n",
            obtained.freq, obtained.channels, obtained.samples);
}

void archSoundDestroy(void)
{
    if (snd.started) {
        mixerSetWriteCallback(snd.mixer, NULL, NULL, 0);
        if (snd.device) SDL_CloseAudioDevice(snd.device);
        free(snd.buffer);
    }
    memset(&snd, 0, sizeof(snd));
}

void archSoundResume(void)
{
    if (snd.started && snd.suspended) {
        snd.suspended = 0;
        SDL_PauseAudioDevice(snd.device, 0);
    }
}

void archSoundSuspend(void)
{
    if (snd.started && !snd.suspended) {
        snd.suspended = 1;
        SDL_PauseAudioDevice(snd.device, 1);
    }
}
