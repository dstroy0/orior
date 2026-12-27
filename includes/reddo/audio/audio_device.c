// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// audio_device.c: the weak defaults of the device (audio_device.h), for a system with no body. The open opens no
// device, the close changes nothing, and the list of the outputs is empty. The body of a system defines the names, and
// the linker takes its definitions in place of these
#include "audio_device.h"
#include "embed_compiler_directives.h"

EMBED_WEAK_DEFAULT(audio_device_opened)
EMBED_WEAK unsigned int EMBED_WEAK_NAME(audio_device_opened)(const AudioDeviceCfg *args)
{
    args->device->mixer = args->mixer;
    args->device->output = EMBED_NULL;
    args->device->open = 0u;
    return AUDIO_NO_DEVICE;
}

EMBED_WEAK_DEFAULT(audio_device_closed)
EMBED_WEAK void EMBED_WEAK_NAME(audio_device_closed)(const AudioDeviceCfg *args)
{
    args->device->open = 0u;
}

EMBED_WEAK_DEFAULT(audio_device_listed)
EMBED_WEAK unsigned int EMBED_WEAK_NAME(audio_device_listed)(const AudioDeviceCfg *args)
{
    (void)args;
    return 0u;
}
