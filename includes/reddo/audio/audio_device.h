// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// audio_device.h: the device of the system that plays a mixer. The device opens the output of the system at AUDIO_RATE
// in AUDIO_CHANNELS of 16 bits. Each time the output asks for frames, a thread of the device mixes them and gives them
// to it. The close stops that thread and waits for its end
//
// Each system has a body of its own: WASAPI on Windows (windows_audio.c), the PCM devices of ALSA on Linux
// (linux_audio.c), and CoreAudio on macOS (macos_audio.c). The open on Windows and on Linux starts a thread of the
// device, and that thread opens the output. The open on macOS starts an output unit, and CoreAudio calls the unit on a
// thread of its own. A system with no body takes the defaults of audio_device.c, and these open no device. A game with
// no device plays with no sound
#ifndef AUDIO_DEVICE_H
#define AUDIO_DEVICE_H
#include "../../platform/platform.h"
#include "audio.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_atomic.h"

typedef struct AudioDeviceCfg AudioDeviceCfg;

// The outputs of a list at most, and the bytes of the id and of the name of one, each with its terminator
#define AUDIO_OUTPUTS 16u
#define AUDIO_OUTPUT_BYTES 128u

// An output of the system: the id that the system knows it by, and the name that it shows
typedef struct
{
    char id[AUDIO_OUTPUT_BYTES];
    char name[AUDIO_OUTPUT_BYTES];
} AudioOutput;

// The device: the mixer that it plays, the thread of the device, and the word that stops the thread. `output` is the
// output unit of macOS from the open to the close, and EMBED_NULL on the other systems. `open` is 1 from an open that
// succeeds to the close. `playing` is 1 while the output of the system plays. `given` counts the frames that the device
// gave to the output, and the count wraps at 32 bits. An open sets both to 0.
//
// `id` is the id of the output that the open names, empty for the default one
typedef struct
{
    AudioMixer *mixer;
    PlatformWorker worker;
    embed_atomic_u32 stopped;
    embed_atomic_u32 playing;
    embed_atomic_u32 given;
    void *output;
    unsigned int open;
    char id[AUDIO_OUTPUT_BYTES];
} AudioDevice;

// The device `device` opened on the mixer `mixer`. The output is that of the id `id`. The
// default one opens for EMBED_NULL, for an empty id, or where the system has the id no more. The answer is AUDIO_READ,
// or AUDIO_NO_DEVICE where the system has no body, starts no thread, or gives no output unit. A thread that the system
// then gives no output ends, and the game has no sound
unsigned int audio_device_opened(const AudioDeviceCfg *args);
// The device `device` closed: its thread stops, and the call waits for its end. A device that is not open changes
// nothing. After the close, the caller can give back the cells of the sounds
void audio_device_closed(const AudioDeviceCfg *args);
// The outputs of the system, AUDIO_OUTPUTS at most, into `outputs_out`. The answer is their count, and 0 for a system
// with no body
unsigned int audio_device_listed(const AudioDeviceCfg *args);

struct AudioDeviceCfg
{
    AudioDevice *device;
    AudioMixer *mixer;
    const char *id;
    AudioOutput *outputs_out;
};

// the id of the call put into its device, empty for the default output
EMBED_INLINE void audio_device_named(const AudioDeviceCfg *args)
{
    args->device->id[0] = '\0';
    if (args->id != EMBED_NULL)
    {
        (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->device->id, .src = args->id,
                         .cap = AUDIO_OUTPUT_BYTES);
    }
}

typedef struct
{
    unsigned int (*opened)(const AudioDeviceCfg *args);
    void (*closed)(const AudioDeviceCfg *args);
    unsigned int (*listed)(const AudioDeviceCfg *args);
} AudioDeviceNs;
EMBED_TABLE_LAYOUT(AudioDeviceNs, opened, closed, listed);
EMBED_TABLE_STORAGE AudioDeviceNs audio_device EMBED_UNUSED = {
    .opened = audio_device_opened,
    .closed = audio_device_closed,
    .listed = audio_device_listed,
};

#endif
