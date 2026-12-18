// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_audio.c: the device of Linux (audio_device.h). It plays on the PCM devices of ALSA in the kernel, with no
// library. The thread of the device opens the first device for output, /dev/snd/pcmC0D0p, then the next card where one
// refuses. Its parameters ask for PCM of 16 bits in two channels at AUDIO_RATE, interleaved, with a buffer of 50 ms at
// most. The kernel picks the rest
//
// The thread mixes LINUX_AUDIO_PERIOD frames at a time and writes them. Each write waits for room. A write that comes
// after the buffer ran out prepares the device again and goes on. An output that another program holds, as a sound
// server can, refuses the open, and the game goes on with no sound
#if defined(__linux__)
#include "../../../reddo/audio/audio_device.h"
#include "../posix_kernel.h"
#include "memoria_operor/memoria_operor.h"
#include <stddef.h>

// The cards that the open tries, and the frames of one write, 10 ms. Then the longest buffer of the output, in
// microseconds
#define LINUX_AUDIO_CARDS 8u
#define LINUX_AUDIO_PERIOD 480u
#define LINUX_AUDIO_BUFFER_MOST_US 50000u

// The path of the output of card 0, and the place of the digit of its card
#define LINUX_AUDIO_PATH "/dev/snd/pcmC0D0p"
#define LINUX_AUDIO_PATH_CARD 13u

// The parameters of a PCM device, as asound.h of Linux lays them out. Each mask holds 256 bits. The masks are the
// access, the format and the subformat, and five more are kept for the kernel. The intervals run from the bits of a
// sample to the time of a tick, and nine more are kept for the kernel
#define LINUX_AUDIO_MASK_WORDS 8u
#define LINUX_AUDIO_MASKS 3u
#define LINUX_AUDIO_MASKS_KEPT 5u
#define LINUX_AUDIO_INTERVALS 12u
#define LINUX_AUDIO_INTERVALS_KEPT 9u
#define LINUX_AUDIO_ACCESS 0u
#define LINUX_AUDIO_FORMAT 1u
#define LINUX_AUDIO_SUBFORMAT 2u
#define LINUX_AUDIO_CHANNELS 2u
#define LINUX_AUDIO_RATE 3u
#define LINUX_AUDIO_BUFFER_TIME 8u
// the interleaved access to read and to write, the format of 16 bits with the low byte first, and the plain subformat
#define LINUX_AUDIO_INTERLEAVED 3u
#define LINUX_AUDIO_S16_LE 2u
#define LINUX_AUDIO_SUBFORMAT_STANDARD 0u
// the bit of an interval that holds it to whole numbers
#define LINUX_AUDIO_INTEGER 4u

// A mask of the parameters: a bit for each value that the device takes
typedef struct
{
    unsigned int bits[LINUX_AUDIO_MASK_WORDS];
} LinuxAudioMask;

// An interval of the parameters: its least and its most, then its bits. The open ends are bits 0 and 1, the whole
// numbers bit 2, and an empty interval bit 3
typedef struct
{
    unsigned int least;
    unsigned int most;
    unsigned int bits;
} LinuxAudioInterval;

// The parameters of the hardware: the masks and the intervals, then the masks that the caller asks for. The kernel
// fills the rest
typedef struct
{
    unsigned int flags;
    LinuxAudioMask masks[LINUX_AUDIO_MASKS];
    LinuxAudioMask masks_kept[LINUX_AUDIO_MASKS_KEPT];
    LinuxAudioInterval intervals[LINUX_AUDIO_INTERVALS];
    LinuxAudioInterval intervals_kept[LINUX_AUDIO_INTERVALS_KEPT];
    unsigned int asked;
    unsigned int changed;
    unsigned int info;
    unsigned int bits_used;
    unsigned int rate_numerator;
    unsigned int rate_denominator;
    unsigned long fifo_frames;
    unsigned char kept[64];
} LinuxAudioParams;

// A write of frames: the frames written, which the kernel gives back, the frames and their count
typedef struct
{
    long written;
    const void *frames;
    unsigned long count;
} LinuxAudioTransfer;

_Static_assert(sizeof(LinuxAudioInterval) == 12u, "an interval of asound.h is two bounds and a word of bits");
_Static_assert((sizeof(long) != 8u) || (offsetof(LinuxAudioParams, fifo_frames) == 536u),
               "the parameters lay out as asound.h lays them out on a 64-bit system");

// The ioctls of a PCM device, as asound.h makes them. Each has a direction, type 'A', a number and the bytes of its
// argument. The direction is 1 for a write, 2 for a read, and 3 for both
#define LINUX_AUDIO_IOCTL(direction_, number_, size_)                                                                  \
    (((unsigned long)(direction_) << 30u) | ((unsigned long)(size_) << 16u) | ((unsigned long)'A' << 8u) |             \
     (unsigned long)(number_))
#define LINUX_AUDIO_HW_PARAMS LINUX_AUDIO_IOCTL(3u, 0x11u, sizeof(LinuxAudioParams))
#define LINUX_AUDIO_PREPARE LINUX_AUDIO_IOCTL(0u, 0x40u, 0u)
#define LINUX_AUDIO_WRITE LINUX_AUDIO_IOCTL(1u, 0x50u, sizeof(LinuxAudioTransfer))

// The parameters `params` set to take any value, then kept to the format of the mixer and a short buffer
static void linux_audio_asked(LinuxAudioParams *params)
{
    *params = (LinuxAudioParams){0};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = params->masks, .val = 0xffu, .bytes = sizeof(params->masks));
    for (unsigned int interval = 0u; interval < LINUX_AUDIO_INTERVALS; interval += 1u)
    {
        params->intervals[interval] = (LinuxAudioInterval){0u, 0xffffffffu, 0u};
    }
    params->masks[LINUX_AUDIO_ACCESS] = (LinuxAudioMask){{1u << LINUX_AUDIO_INTERLEAVED}};
    params->masks[LINUX_AUDIO_FORMAT] = (LinuxAudioMask){{1u << LINUX_AUDIO_S16_LE}};
    params->masks[LINUX_AUDIO_SUBFORMAT] = (LinuxAudioMask){{1u << LINUX_AUDIO_SUBFORMAT_STANDARD}};
    params->intervals[LINUX_AUDIO_CHANNELS] = (LinuxAudioInterval){AUDIO_CHANNELS, AUDIO_CHANNELS, LINUX_AUDIO_INTEGER};
    params->intervals[LINUX_AUDIO_RATE] = (LinuxAudioInterval){AUDIO_RATE, AUDIO_RATE, LINUX_AUDIO_INTEGER};
    params->intervals[LINUX_AUDIO_BUFFER_TIME] = (LinuxAudioInterval){0u, LINUX_AUDIO_BUFFER_MOST_US, 0u};
    params->asked = 0xffffffffu;
}

// The first output of the cards that takes the parameters, opened and prepared. The answer is its descriptor, or -1
// where no card takes them
static int linux_audio_opened(void)
{
    char path[] = LINUX_AUDIO_PATH;
    for (unsigned int card = 0u; card < LINUX_AUDIO_CARDS; card += 1u)
    {
        // a card below LINUX_AUDIO_CARDS is one decimal digit
        path[LINUX_AUDIO_PATH_CARD] = (char)('0' + card);
        const int descriptor = kernel_open(path, KERNEL_O_RDWR | KERNEL_O_CLOEXEC, 0);
        if (descriptor < 0)
        {
            continue;
        }
        LinuxAudioParams params;
        linux_audio_asked(&params);
        if ((kernel_ioctl(descriptor, LINUX_AUDIO_HW_PARAMS, &params) == 0) &&
            (kernel_ioctl(descriptor, LINUX_AUDIO_PREPARE, NULL) == 0))
        {
            return descriptor;
        }
        (void)kernel_close(descriptor);
    }
    return -1;
}

// The `count` frames at `frames` written to the output `descriptor`. Each write waits for room. A write after the
// buffer ran out prepares the output again. The answer is the frames written, or -1 where the output fails
static long linux_audio_written(int descriptor, const embed_i16 *frames, unsigned long count)
{
    unsigned long done = 0u;
    while (done < count)
    {
        LinuxAudioTransfer transfer = {0, frames + (done * AUDIO_CHANNELS), count - done};
        if (kernel_ioctl(descriptor, LINUX_AUDIO_WRITE, &transfer) == 0)
        {
            // the kernel writes no more frames than the count, which a period bounds
            done += (unsigned long)transfer.written;
            continue;
        }
        const int error = kernel_error_last();
        const int again = (error == KERNEL_EINTR) || (error == KERNEL_EAGAIN);
        if (!again && ((error != KERNEL_EPIPE) || (kernel_ioctl(descriptor, LINUX_AUDIO_PREPARE, NULL) != 0)))
        {
            return -1;
        }
    }
    // the frames of one write are LINUX_AUDIO_PERIOD at most
    return (long)done;
}

// the thread of the device: the output opened, then fed from the mixer. The word or a write that fails stops it
static void linux_audio_run(void *context)
{
    AudioDevice *const device = (AudioDevice *)context;
    const int descriptor = linux_audio_opened();
    if (descriptor < 0)
    {
        return;
    }
    embed_i16 frames[LINUX_AUDIO_PERIOD * AUDIO_CHANNELS];
    (void)EMBED_ATOMIC_EXCHANGE_32(&device->playing, 1u);
    long written = 0;
    while ((written >= 0) && (EMBED_ATOMIC_LOAD(&device->stopped) == 0u))
    {
        EMBED_CALL(audio.mixed, AudioCfg, .mixer = device->mixer, .out = frames, .count = LINUX_AUDIO_PERIOD);
        written = linux_audio_written(descriptor, frames, LINUX_AUDIO_PERIOD);
        // the frames of one write are LINUX_AUDIO_PERIOD at most
        (void)EMBED_ATOMIC_ADD_32(&device->given, (written > 0) ? (unsigned int)written : 0u);
    }
    (void)EMBED_ATOMIC_EXCHANGE_32(&device->playing, 0u);
    (void)kernel_close(descriptor);
}

unsigned int audio_device_opened(const AudioDeviceCfg *args)
{
    AudioDevice *const device = args->device;
    device->mixer = args->mixer;
    device->output = NULL;
    (void)EMBED_ATOMIC_EXCHANGE_32(&device->stopped, 0u);
    (void)EMBED_ATOMIC_EXCHANGE_32(&device->given, 0u);
    (void)EMBED_ATOMIC_EXCHANGE_32(&device->playing, 0u);
    device->open = platform_worker_started(&device->worker, linux_audio_run, device) ? 1u : 0u;
    return (device->open != 0u) ? AUDIO_READ : AUDIO_NO_DEVICE;
}

void audio_device_closed(const AudioDeviceCfg *args)
{
    AudioDevice *const device = args->device;
    if (device->open == 0u)
    {
        return;
    }
    (void)EMBED_ATOMIC_EXCHANGE_32(&device->stopped, 1u);
    platform_worker_joined(&device->worker);
    device->open = 0u;
}
#endif
