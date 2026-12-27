// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cycle_compile_toolchain.cu: the environment, the compiler and linker, and the cache's names
#include "../../../../../includes/platform/platform.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "cycle_compile_internal.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"

int cycle_environment_set(const char *name)
{
    char value_text[PLATFORM_ENVIRONMENT_BYTES];
    const char *const value =
        (platform_environment(name, value_text, EMBED_SIZEOF(value_text)) != 0ULL) ? value_text : EMBED_NULL;
    return ((value != EMBED_NULL) && (value[0] == '1')) ? 1 : 0;
}

// a count of microseconds the environment names, or `otherwise` where it names none or one that is not a whole number
unsigned long long cycle_environment_microseconds(const char *name, unsigned long long otherwise)
{
    char value_text[PLATFORM_ENVIRONMENT_BYTES];
    const char *const value =
        (platform_environment(name, value_text, EMBED_SIZEOF(value_text)) != 0ULL) ? value_text : EMBED_NULL;
    // Explicit cast reads the byte as its code point
    if ((value == EMBED_NULL) || !EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)value[0]))
    {
        return otherwise;
    }
    const char *end = EMBED_NULL;
    const unsigned long long named =
        EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = value, .end = &end, .base = 10);
    return ((end != EMBED_NULL) && (*end == '\0')) ? named : otherwise;
}

// the target's text for the device and the type of link, which names both, then the prelude
void cycle_target_source(int major, int minor, int lto, PlatformText *text)
{
    mmgr_line_put(&text->line, "// a record program's lane, for sm_");
    mmgr_line_decimal_signed(&text->line, major);
    mmgr_line_decimal_signed(&text->line, minor);
    const PlatformDeviceCompiler *const compiler = platform_device_compiler_opened();
    mmgr_line_put(&text->line, ", NVRTC ");
    mmgr_line_decimal_signed(&text->line, (compiler != EMBED_NULL) ? compiler->major : 0);
    mmgr_line_put(&text->line, ".");
    mmgr_line_decimal_signed(&text->line, (compiler != EMBED_NULL) ? compiler->minor : 0);
    mmgr_line_put(&text->line, ", as ");
    mmgr_line_put(&text->line, (lto != 0) ? "LTO-IR" : "relocatable cubin");
    mmgr_line_ch(&text->line, '\n');
    mmgr_line_put(&text->line, cycle_prelude());
}

// a source's FNV-1a
unsigned long long cycle_source_hash(const char *source, unsigned long long length)
{
    unsigned long long hash = 0xCBF29CE484222325ULL;
    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
    {
        // the call reads a source byte as its unsigned value
        hash = (hash ^ (unsigned long long)(unsigned char)source[at]) * 0x100000001B3ULL;
    }
    return hash;
}

int cycle_image_taken(CycleImage *image, const void *from, unsigned long long count)
{
    image->bytes =
        (unsigned char *)platform_cell_taken(count + 1ULL, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    image->count = (image->bytes != EMBED_NULL) ? count : 0ULL;
    if (image->bytes != EMBED_NULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = image->bytes, .src = from, .bytes = (embed_word)count);
        image->bytes[count] = 0u;
    }
    return (image->bytes != EMBED_NULL) ? 1 : 0;
}

const void *cycle_source_cell(const void *from, unsigned long long count)
{
    const unsigned char zero = 0u;
    const void *const cell = platform_movable_taken(count + 1ULL, platform_place_g_program_owner);
    if ((cell != EMBED_NULL) &&
        (!platform_movable_written(cell, 0ULL, from, count) || !platform_movable_written(cell, count, &zero, 1ULL)))
    {
        platform_movable_released(cell, platform_place_g_program_owner);
        return EMBED_NULL;
    }
    return cell;
}

void cycle_image_ended(CycleImage *image)
{
    platform_cell_released(image->bytes, platform_place_g_program_owner);
    image->bytes = EMBED_NULL;
    image->count = 0ULL;
}
