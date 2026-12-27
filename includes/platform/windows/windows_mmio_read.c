// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_mmio_read.c: the userspace reader of the GPU's BAR0 register aperture through the kernel driver
// (transpiler_mmio_calls.h). It opens the driver's device read-only, queries the extent it mapped, and reads 32-bit
// registers from it by IOCTL. No call writes the part: the driver answers reads alone.
#include "../../compute/transpiler/transpiler_mmio/transpiler_mmio_calls.h"
#include "embed_types.h"

#if (defined(_WIN32))
#define NOMINMAX
#include <windows.h>

#include <stdint.h>
#include <winioctl.h>

// the handle that a word holds
static HANDLE mmio_handle(unsigned long long device)
{
    // Explicit cast takes the word back as the handle that it widened from
    return (HANDLE)(embed_address)device;
}

unsigned long long mmio_open(void)
{
    const HANDLE device =
        CreateFileA(MMIO_USER_PATH, GENERIC_READ, FILE_SHARE_READ, EMBED_NULL, OPEN_EXISTING, 0u, EMBED_NULL);
    // Explicit cast keeps the handle as the word that the caller holds
    return (device == INVALID_HANDLE_VALUE) ? MMIO_DEVICE_NONE : (unsigned long long)(embed_address)device;
}

void mmio_close(unsigned long long device)
{
    if ((device != 0ULL) && (device != MMIO_DEVICE_NONE))
    {
        CloseHandle(mmio_handle(device));
    }
}

int mmio_extent(unsigned long long device, unsigned long long *base, unsigned long long *size)
{
    MmioExtent extent;
    DWORD given = 0UL;
    if (!DeviceIoControl(mmio_handle(device), MMIO_IOCTL_EXTENT, EMBED_NULL, 0UL, &extent, (DWORD)EMBED_SIZEOF(extent),
                         &given, EMBED_NULL) ||
        (given != (DWORD)EMBED_SIZEOF(extent)))
    {
        return 0;
    }
    *base = extent.base;
    *size = extent.size;
    return 1;
}

int mmio_read(unsigned long long device, unsigned int offset, unsigned int words, unsigned int *out)
{
    if ((words == 0u) || (words > MMIO_READ_WORDS_MAX))
    {
        return 0;
    }
    MmioRead request;
    request.offset = offset;
    request.words = words;
    const DWORD wanted = (DWORD)(words * (unsigned int)EMBED_SIZEOF(unsigned int));
    DWORD given = 0UL;
    if (!DeviceIoControl(mmio_handle(device), MMIO_IOCTL_READ, &request, (DWORD)EMBED_SIZEOF(request), out, wanted,
                         &given, EMBED_NULL) ||
        (given != wanted))
    {
        return 0;
    }
    return 1;
}
#endif
