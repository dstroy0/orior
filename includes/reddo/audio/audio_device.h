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
#include "embed_atomic.h"

typedef struct AudioDeviceCfg AudioDeviceCfg;

// The device: the mixer that it plays, the thread of the device, and the word that stops the thread. `output` is the
// output unit of macOS from the open to the close, and NULL on the other systems. `open` is 1 from an open that
// succeeds to the close. `playing` is 1 while the output of the system plays. `given` counts the frames that the device
// gave to the output, and the count wraps at 32 bits. An open sets both to 0
typedef struct
{
    AudioMixer *mixer;
    PlatformWorker worker;
    embed_atomic_u32 stopped;
    embed_atomic_u32 playing;
    embed_atomic_u32 given;
    void *output;
    unsigned int open;
} AudioDevice;

// The device `device` opened on the mixer `mixer`. The answer is AUDIO_READ, or AUDIO_NO_DEVICE where the system has
// no body, starts no thread, or gives no output unit. A thread that the system then gives no output ends, and the game
// has no sound
unsigned int audio_device_opened(const AudioDeviceCfg *args);
// The device `device` closed: its thread stops, and the call waits for its end. A device that is not open changes
// nothing. After the close, the caller can give back the cells of the sounds
void audio_device_closed(const AudioDeviceCfg *args);

struct AudioDeviceCfg
{
    AudioDevice *device;
    AudioMixer *mixer;
};

typedef struct
{
    unsigned int (*opened)(const AudioDeviceCfg *args);
    void (*closed)(const AudioDeviceCfg *args);
} AudioDeviceNs;
EMBED_TABLE_LAYOUT(AudioDeviceNs, opened, closed);
EMBED_TABLE_STORAGE AudioDeviceNs audio_device EMBED_UNUSED = {
    .opened = audio_device_opened,
    .closed = audio_device_closed,
};

#endif
