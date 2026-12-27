// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// hdf5_io.c: errors, the cursor, checksums and file access
#include "../../base/error_frame/error_note.h"
#include "../../platform/platform.h"
#include "embed_types.h"
#include "hdf5_internal.h"
#include "memoria_operor/memoria_operor.h"

int hdf5_error(Hdf5File *file, const char *reason)
{
    if (file->reason[0u] == '\0')
    {
        VerbaLinea formed_line_1 = mmgr_line_over(file->reason, EMBED_SIZEOF(file->reason));
        mmgr_line_put(&formed_line_1, reason);
        (void)mmgr_line_finish(&formed_line_1);
        (void)(int)formed_line_1.at;
    }
    return 0;
}

int hdf5_error_number(Hdf5File *file, const char *reason, unsigned long long number)
{
    if (file->reason[0u] == '\0')
    {
        VerbaLinea formed_line_2 = mmgr_line_over(file->reason, EMBED_SIZEOF(file->reason));
        mmgr_line_put(&formed_line_2, reason);
        mmgr_line_put(&formed_line_2, " ");
        mmgr_line_decimal(&formed_line_2, number, 1u);
        (void)mmgr_line_finish(&formed_line_2);
        (void)(int)formed_line_2.at;
    }
    return 0;
}

Hdf5Walk hdf5_walk_error(Hdf5File *file, const char *reason)
{
    (void)hdf5_error(file, reason);
    return HDF5_WALK_FAILED;
}

void hdf5_report(const Hdf5File *file)
{
    EngineNote engine_note;
    engine_note_begun(&engine_note);
    mmgr_line_put(&engine_note.line, "hdf5: ");
    mmgr_line_put(&engine_note.line, (file->path != EMBED_NULL) ? file->path : "(no path)");
    mmgr_line_put(&engine_note.line, ": ");
    mmgr_line_put(&engine_note.line, (file->reason[0u] != '\0') ? file->reason : "a malformed file");
    mmgr_line_ch(&engine_note.line, '\n');
    engine_note_written(&engine_note);
}

unsigned long long hdf5_take(Hdf5Cursor *cursor, unsigned int width)
{
    const int fits = !cursor->broken && (width <= 8u) && ((cursor->length - cursor->at) >= width);
    cursor->broken = !fits;
    const unsigned long long value = fits
                                         ? EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &cursor->bytes[cursor->at],
                                                      .width = (mmgr_endian_width)width)
                                         : 0ULL;
    cursor->at += fits ? width : 0u;
    return value;
}

const unsigned char *hdf5_span(Hdf5Cursor *cursor, unsigned long long width)
{
    const int fits = !cursor->broken && ((unsigned long long)(cursor->length - cursor->at) >= width);
    cursor->broken = !fits;
    const unsigned char *const span = fits ? &cursor->bytes[cursor->at] : EMBED_NULL;
    cursor->at += fits ? (embed_word)width : 0u;
    return span;
}

unsigned int hdf5_log2(unsigned long long value)
{
    unsigned int bits = 0u;
    while ((value >> bits) > 1ULL)
    {
        bits += 1u;
    }
    return bits;
}

int hdf5_power_of_two(unsigned long long value)
{
    return (value != 0ULL) && ((value & (value - 1ULL)) == 0ULL);
}

unsigned long long hdf5_all_ones(unsigned int width)
{
    return (width >= 8u) ? ~0ULL : ((1ULL << (8u * width)) - 1ULL);
}

int hdf5_undefined(const Hdf5File *file, unsigned long long address)
{
    return address == hdf5_all_ones(file->offset_bytes);
}

int hdf5_product(const unsigned long long *values, unsigned int count, unsigned long long start,
                 unsigned long long *product)
{
    unsigned long long total = start;
    for (unsigned int place = 0u; place < count; place += 1u)
    {
        if ((values[place] != 0ULL) && (total > (~0ULL / values[place])))
        {
            return 0;
        }
        total *= values[place];
    }
    *product = total;
    return 1;
}

static embed_u32 hdf5_rotate(embed_u32 value, unsigned int turn)
{
    return (value << turn) | (value >> (32u - turn));
}

embed_u32 hdf5_lookup3(const unsigned char *bytes, embed_word length)
{
    embed_u32 first = 0xDEADBEEFu + (embed_u32)length;
    embed_u32 second = first;
    embed_u32 third = first;
    embed_word at = 0u;
    while ((length - at) > 12u)
    {
        first += (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &bytes[at], .width = MMGR_ENDIAN_32);
        second +=
            (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &bytes[at + 4u], .width = MMGR_ENDIAN_32);
        third += (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &bytes[at + 8u], .width = MMGR_ENDIAN_32);
        first -= third;
        first ^= hdf5_rotate(third, 4u);
        third += second;
        second -= first;
        second ^= hdf5_rotate(first, 6u);
        first += third;
        third -= second;
        third ^= hdf5_rotate(second, 8u);
        second += first;
        first -= third;
        first ^= hdf5_rotate(third, 16u);
        third += second;
        second -= first;
        second ^= hdf5_rotate(first, 19u);
        first += third;
        third -= second;
        third ^= hdf5_rotate(second, 4u);
        second += first;
        at += 12u;
    }
    if (length == at)
    {
        return third;
    }
    unsigned char tail[12u];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = tail, .bytes = EMBED_SIZEOF(tail), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = tail, .src = &bytes[at], .bytes = length - at);
    first += (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &tail[0u], .width = MMGR_ENDIAN_32);
    second += (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &tail[4u], .width = MMGR_ENDIAN_32);
    third += (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &tail[8u], .width = MMGR_ENDIAN_32);
    third ^= second;
    third -= hdf5_rotate(second, 14u);
    first ^= third;
    first -= hdf5_rotate(third, 11u);
    second ^= first;
    second -= hdf5_rotate(first, 25u);
    third ^= second;
    third -= hdf5_rotate(second, 16u);
    first ^= third;
    first -= hdf5_rotate(third, 4u);
    second ^= first;
    second -= hdf5_rotate(first, 14u);
    third ^= second;
    third -= hdf5_rotate(second, 24u);
    return third;
}

int hdf5_sealed(const unsigned char *bytes, embed_word length)
{
    return (length >= HDF5_SEAL_BYTES) &&
           ((embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &bytes[length - HDF5_SEAL_BYTES],
                                  .width = MMGR_ENDIAN_32) == hdf5_lookup3(bytes, length - HDF5_SEAL_BYTES));
}

embed_u32 hdf5_fletcher32(const unsigned char *bytes, embed_word length)
{
    embed_u32 low = 0u;
    embed_u32 high = 0u;
    embed_word remaining = length / 2u;
    embed_word at = 0u;
    while (remaining > 0u)
    {
        const embed_word run = (remaining > 360u) ? 360u : remaining;
        remaining -= run;
        for (embed_word step = 0u; step < run; step += 1u)
        {
            low += ((embed_u32)bytes[at] << 8u) | (embed_u32)bytes[at + 1u];
            high += low;
            at += 2u;
        }
        low = (low & 0xFFFFu) + (low >> 16u);
        high = (high & 0xFFFFu) + (high >> 16u);
    }
    if ((length % 2u) != 0u)
    {
        low += (embed_u32)bytes[at] << 8u;
        high += low;
        low = (low & 0xFFFFu) + (low >> 16u);
        high = (high & 0xFFFFu) + (high >> 16u);
    }
    low = (low & 0xFFFFu) + (low >> 16u);
    high = (high & 0xFFFFu) + (high >> 16u);
    return (high << 16u) | low;
}

unsigned long long hdf5_bytes_remaining(const Hdf5File *file, unsigned long long address)
{
    const unsigned long long start = file->base + address;
    return ((start < file->base) || (start > file->file_bytes)) ? 0ULL : (file->file_bytes - start);
}

int hdf5_fetch(Hdf5File *file, unsigned long long address, unsigned long long bytes, unsigned char *out)
{
    if ((bytes == 0ULL) || (bytes > hdf5_bytes_remaining(file, address)))
    {
        return hdf5_error(file, "a structure that lies past the end of the file");
    }
    const EngineFileRange range = {file->path, file->base + address, bytes, out};
    if (file->tools->read(&range) != (long long)bytes)
    {
        return hdf5_error(file, "a file read that came back short");
    }
    return 1;
}

unsigned char *hdf5_load(Hdf5File *file, unsigned long long address, unsigned long long bytes)
{
    const embed_word length = (embed_word)bytes;
    if (file->budget == 0ULL)
    {
        (void)hdf5_error(file, "more reads than any sane file needs");
        return EMBED_NULL;
    }
    file->budget -= 1ULL;
    if (((unsigned long long)length != bytes) || (bytes == 0ULL) || (bytes > hdf5_bytes_remaining(file, address)))
    {
        (void)hdf5_error(file, "a structure that lies past the end of the file");
        return EMBED_NULL;
    }
    // the caller gives the structure back before its call returns: a cell of the temporary tier
    unsigned char *const buffer =
        (unsigned char *)platform_cell_taken(length, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (buffer == EMBED_NULL)
    {
        (void)hdf5_error(file, "no memory for a structure");
        return EMBED_NULL;
    }
    if (!hdf5_fetch(file, address, bytes, buffer))
    {
        platform_cell_released(buffer, platform_place_g_program_owner);
        return EMBED_NULL;
    }
    return buffer;
}
