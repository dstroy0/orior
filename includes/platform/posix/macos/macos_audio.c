// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// macos_audio.c: the device of macOS (audio_device.h). It plays through CoreAudio. The open starts the default output
// unit, or the unit of the output of the id of the device. The unit plays with PCM of 16 bits in two channels at
// AUDIO_RATE, interleaved. The unit converts it to the format of the output. CoreAudio calls the unit on a thread of
// its own, and each call mixes the frames that the output asks for
//
// The stop of the unit waits for the end of a call that runs. The close then gives the unit back, and no call comes
// after it. A system that gives no output unit refuses the open, and the game goes on with no sound
#if defined(__APPLE__)
#include "../../../reddo/audio/audio_device.h"
#include <AudioToolbox/AudioToolbox.h>
#include <CoreAudio/CoreAudio.h>

// The bytes of one frame of the mixer
#define MACOS_AUDIO_FRAME_BYTES (AUDIO_CHANNELS * (unsigned int)EMBED_SIZEOF(embed_i16))
// the devices that a list reads at most
#define MACOS_AUDIO_DEVICES 64u

// The property `selector` of the whole object `object`, a text, into the AUDIO_OUTPUT_BYTES bytes at `text`. The answer
// is 1, or 0 where the object has no such text or it is longer
static int macos_audio_text(AudioObjectID object, AudioObjectPropertySelector selector, char *text)
{
    const AudioObjectPropertyAddress address = {selector, kAudioObjectPropertyScopeGlobal, 0u};
    CFStringRef read = EMBED_NULL;
    UInt32 bytes = (UInt32)EMBED_SIZEOF(read);
    if ((AudioObjectGetPropertyData(object, &address, 0u, EMBED_NULL, &bytes, &read) != noErr) || (read == EMBED_NULL))
    {
        return 0;
    }
    const int whole = CFStringGetCString(read, text, AUDIO_OUTPUT_BYTES, kCFStringEncodingUTF8) != 0;
    CFRelease(read);
    return whole;
}

// The devices of the system, MACOS_AUDIO_DEVICES at most, into `devices`. The answer is their count
static unsigned int macos_audio_devices(AudioObjectID *devices)
{
    const AudioObjectPropertyAddress address = {kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal, 0u};
    UInt32 bytes = MACOS_AUDIO_DEVICES * (UInt32)EMBED_SIZEOF(AudioObjectID);
    const int read =
        AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0u, EMBED_NULL, &bytes, devices) == noErr;
    return read ? (bytes / (UInt32)EMBED_SIZEOF(AudioObjectID)) : 0u;
}

// The device whose id is `id`, or kAudioObjectUnknown
static AudioObjectID macos_audio_found(const char *id)
{
    AudioObjectID devices[MACOS_AUDIO_DEVICES];
    const unsigned int count = (id[0] != '\0') ? macos_audio_devices(devices) : 0u;
    AudioObjectID found = kAudioObjectUnknown;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        char own[AUDIO_OUTPUT_BYTES];
        const int same = macos_audio_text(devices[at], kAudioDevicePropertyDeviceUID, own) &&
                         EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = own, .other = id, .cap = AUDIO_OUTPUT_BYTES);
        found = same ? devices[at] : found;
    }
    return found;
}

unsigned int audio_device_listed(const AudioDeviceCfg *args)
{
    const AudioObjectPropertyAddress streams = {kAudioDevicePropertyStreams, kAudioObjectPropertyScopeOutput, 0u};
    AudioObjectID devices[MACOS_AUDIO_DEVICES];
    const unsigned int most = macos_audio_devices(devices);
    unsigned int count = 0u;
    for (unsigned int at = 0u; (at < most) && (count < AUDIO_OUTPUTS); at += 1u)
    {
        // a device with no stream of output records only
        UInt32 bytes = 0u;
        AudioOutput *const output = &args->outputs_out[count];
        const int plays =
            (AudioObjectGetPropertyDataSize(devices[at], &streams, 0u, EMBED_NULL, &bytes) == noErr) && (bytes != 0u);
        const int whole = plays && macos_audio_text(devices[at], kAudioDevicePropertyDeviceUID, output->id) &&
                          macos_audio_text(devices[at], kAudioObjectPropertyName, output->name);
        count += whole ? 1u : 0u;
    }
    return count;
}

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
    audio_device_named(args);
    // the unit of one output is another kind of unit than that of the default one
    const AudioObjectID own = macos_audio_found(device->id);
    const int named = own != kAudioObjectUnknown;
    device->output = EMBED_NULL;
    device->open = 0u;
    (void)EMBED_ATOMIC_EXCHANGE_32(&device->stopped, 0u);
    (void)EMBED_ATOMIC_EXCHANGE_32(&device->given, 0u);
    (void)EMBED_ATOMIC_EXCHANGE_32(&device->playing, 0u);
    const AudioComponentDescription description = {
        .componentType = kAudioUnitType_Output,
        .componentSubType = named ? kAudioUnitSubType_HALOutput : kAudioUnitSubType_DefaultOutput,
        .componentManufacturer = kAudioUnitManufacturer_Apple,
    };
    const AudioComponent component = AudioComponentFindNext(EMBED_NULL, &description);
    AudioComponentInstance unit = EMBED_NULL;
    if ((component == EMBED_NULL) || (AudioComponentInstanceNew(component, &unit) != noErr))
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
    const int started =
        (!named || (AudioUnitSetProperty(unit, kAudioOutputUnitProperty_CurrentDevice, kAudioUnitScope_Global, 0u, &own,
                                         (UInt32)EMBED_SIZEOF(own)) == noErr)) &&
        (AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0u, &format,
                              (UInt32)EMBED_SIZEOF(format)) == noErr) &&
        (AudioUnitSetProperty(unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0u, &callback,
                              (UInt32)EMBED_SIZEOF(callback)) == noErr) &&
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
    device->output = EMBED_NULL;
    device->open = 0u;
}
#endif
