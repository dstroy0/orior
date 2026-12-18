// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// macos_audio.c: the device of macOS (audio_device.h). It plays through CoreAudio. The open starts the default output
// unit, with PCM of 16 bits in two channels at AUDIO_RATE, interleaved. The unit converts it to the format of the
// output. CoreAudio calls the unit on a thread of its own, and each call mixes the frames that the output asks for
//
// The stop of the unit waits for the end of a call that runs. The close then gives the unit back, and no call comes
// after it. A system that gives no output unit refuses the open, and the game goes on with no sound
#if defined(__APPLE__)
#include "../../../reddo/audio/audio_device.h"
#include <AudioToolbox/AudioToolbox.h>

// The bytes of one frame of the mixer
#define MACOS_AUDIO_FRAME_BYTES (AUDIO_CHANNELS * (unsigned int)sizeof(embed_i16))

// A call of the unit: `frames` frames mixed into the first buffer of `buffers`, at most the frames that it has room for
static OSStatus macos_audio_rendered(void *context, AudioUnitRenderActionFlags *flags, const AudioTimeStamp *time,
                                     UInt32 bus, UInt32 frames, AudioBufferList *buffers)
{
    (void)flags;
    (void)time;
    (void)bus;
    AudioDevice *const device = (AudioDevice *)context;
    const UInt32 room = buffers->mBuffers[0].mDataByteSize / MACOS_AUDIO_FRAME_BYTES;
    const UInt32 count = (frames < room) ? frames : room;
    EMBED_CALL(audio.mixed, AudioCfg, .mixer = device->mixer, .out = (embed_i16 *)buffers->mBuffers[0].mData,
               .count = count);
    (void)EMBED_ATOMIC_ADD_32(&device->given, count);
    return noErr;
}

// the unit `unit` stopped and given back. A unit that did not start takes the stop and gives back the same
static void macos_audio_ended(AudioComponentInstance unit)
{
    (void)AudioOutputUnitStop(unit);
    (void)AudioUnitUninitialize(unit);
    (void)AudioComponentInstanceDispose(unit);
}

unsigned int audio_device_opened(const AudioDeviceCfg *args)
{
    AudioDevice *const device = args->device;
    device->mixer = args->mixer;
    device->output = NULL;
    device->open = 0u;
    (void)EMBED_ATOMIC_EXCHANGE_32(&device->stopped, 0u);
    (void)EMBED_ATOMIC_EXCHANGE_32(&device->given, 0u);
    (void)EMBED_ATOMIC_EXCHANGE_32(&device->playing, 0u);
    const AudioComponentDescription description = {
        .componentType = kAudioUnitType_Output,
        .componentSubType = kAudioUnitSubType_DefaultOutput,
        .componentManufacturer = kAudioUnitManufacturer_Apple,
    };
    const AudioComponent component = AudioComponentFindNext(NULL, &description);
    AudioComponentInstance unit = NULL;
    if ((component == NULL) || (AudioComponentInstanceNew(component, &unit) != noErr))
    {
        return AUDIO_NO_DEVICE;
    }
    const AudioStreamBasicDescription format = {
        .mSampleRate = AUDIO_RATE,
        .mFormatID = kAudioFormatLinearPCM,
        .mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked,
        .mBytesPerPacket = MACOS_AUDIO_FRAME_BYTES,
        .mFramesPerPacket = 1u,
        .mBytesPerFrame = MACOS_AUDIO_FRAME_BYTES,
        .mChannelsPerFrame = AUDIO_CHANNELS,
        .mBitsPerChannel = 16u,
    };
    const AURenderCallbackStruct callback = {.inputProc = macos_audio_rendered, .inputProcRefCon = device};
    const int started = (AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0u, &format,
                                              (UInt32)sizeof(format)) == noErr) &&
                        (AudioUnitSetProperty(unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0u,
                                              &callback, (UInt32)sizeof(callback)) == noErr) &&
                        (AudioUnitInitialize(unit) == noErr) && (AudioOutputUnitStart(unit) == noErr);
    if (!started)
    {
        macos_audio_ended(unit);
        return AUDIO_NO_DEVICE;
    }
    device->output = unit;
    device->open = 1u;
    (void)EMBED_ATOMIC_EXCHANGE_32(&device->playing, 1u);
    return AUDIO_READ;
}

void audio_device_closed(const AudioDeviceCfg *args)
{
    AudioDevice *const device = args->device;
    if (device->open == 0u)
    {
        return;
    }
    (void)EMBED_ATOMIC_EXCHANGE_32(&device->stopped, 1u);
    macos_audio_ended((AudioComponentInstance)device->output);
    (void)EMBED_ATOMIC_EXCHANGE_32(&device->playing, 0u);
    device->output = NULL;
    device->open = 0u;
}
#endif
