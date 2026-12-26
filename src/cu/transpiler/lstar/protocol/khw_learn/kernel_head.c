// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kernel_head.c: the head of the kernel blob, the encoding of a place, and a path beside the machine file
// (kernel_head.h)
#include "kernel_head.h"
#include "../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_scribo.h"

int khw_kernel_head_read(const unsigned char *kernel, unsigned long long size, KernelBlobHead *head)
{
    if (size < sizeof(*head))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = head, .src = kernel, .bytes = sizeof(*head));
    return (head->places != 0u) && (head->places <= KHW_PLACES) && (head->registers != 0u) &&
           (head->from < head->places) &&
           ((size - sizeof(*head)) >= ((unsigned long long)head->places * KHW_INSTRUCTION));
}

unsigned int khw_kernel_head_probe(const KernelBlobHead *head)
{
    return ((head->place != KERNEL_BLOB_PLACE_NONE) && (head->place >= head->from) && (head->place < head->places))
               ? (head->place - head->from)
               : (head->places - head->from);
}

void khw_place_read(const unsigned char *text, unsigned int place, unsigned long long *low, unsigned long long *high)
{
    const unsigned char *const at = &text[place * KHW_INSTRUCTION];
    *low = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = at, .width = MMGR_ENDIAN_64);
    *high = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = at + 8u, .width = MMGR_ENDIAN_64);
}

void khw_path_beside(const char *machine_path, const char *extension, char *path, size_t room)
{
    const size_t whole =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = machine_path, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const int named = (whole > 4u) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = machine_path + whole - 4u,
                                                  .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".khw",
                                                  .ci = EMBED_FALSE));
    VerbaLinea buffer_line = mmgr_line_over(path, room);
    mmgr_line_put_max(&buffer_line, machine_path, whole - (named ? 4u : 0u));
    mmgr_line_put(&buffer_line, extension);
    (void)mmgr_line_finish(&buffer_line);
}
