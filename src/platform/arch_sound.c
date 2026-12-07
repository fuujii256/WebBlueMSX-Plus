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
    UInt32 bytesPerSample; /* per channel-frame byte count factor */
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
        memset(stream + avail, 0, length - avail);
        length = (int)avail;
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

static Int32 soundWrite(void* dummy, Int16* buffer, UInt32 count)
{
    UInt32 bytes;
    (void)dummy;
    if (!snd.started) return 0;

    /* Headless proof that the mixer is producing samples. */
    {
        static UInt32 totalFrames = 0;
        static int debug = -1;
        if (debug < 0) debug = webEnvFlag("WEBMSX_DEBUG");
        totalFrames += count;
        if (debug && (totalFrames % 44100) < count)
            fprintf(stderr, "web: audio frames produced %u\n", totalFrames);
    }

    bytes = count * snd.bytesPerSample;
    if (snd.writePtr + bytes > snd.bufferSize) {
        UInt32 count1 = snd.bufferSize - snd.writePtr;
        UInt32 count2 = bytes - count1;
        memcpy(snd.buffer + snd.writePtr, buffer, count1);
        memcpy(snd.buffer, (UInt8*)buffer + count1, count2);
        snd.writePtr = count2;
    } else {
        memcpy(snd.buffer + snd.writePtr, buffer, bytes);
        snd.writePtr += bytes;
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

    snd.device = SDL_OpenAudioDevice(NULL, 0, &desired, &obtained,
                                     SDL_AUDIO_ALLOW_FREQUENCY_CHANGE);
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
    if ((UInt32)obtained.freq != sampleRate)
        mixerSetSampleRate(mixer, obtained.freq);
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
