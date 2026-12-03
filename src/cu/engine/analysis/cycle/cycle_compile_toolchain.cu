// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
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
    const char *const value = (platform_environment(name, value_text, sizeof(value_text)) != 0ULL) ? value_text : NULL;
    return ((value != NULL) && (value[0] == '1')) ? 1 : 0;
}

// a count of microseconds the environment names, or `otherwise` where it names none or one that is not a whole number
unsigned long long cycle_environment_microseconds(const char *name, unsigned long long otherwise)
{
    char value_text[PLATFORM_ENVIRONMENT_BYTES];
    const char *const value = (platform_environment(name, value_text, sizeof(value_text)) != 0ULL) ? value_text : NULL;
    // Explicit cast reads the byte as its code point
    if ((value == NULL) || !EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)value[0]))
    {
        return otherwise;
    }
    const char *end = NULL;
    const unsigned long long named =
        EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = value, .end = &end, .base = 10);
    return ((end != NULL) && (*end == '\0')) ? named : otherwise;
}

// the target's text for the device and the type of link, which names both, then the prelude
void cycle_target_source(int major, int minor, int lto, PlatformText *text)
{
    mmgr_line_put(&text->line, "// a record program's lane, for sm_");
    mmgr_line_decimal_signed(&text->line, major);
    mmgr_line_decimal_signed(&text->line, minor);
    const PlatformDeviceCompiler *const compiler = platform_device_compiler_opened();
    mmgr_line_put(&text->line, ", NVRTC ");
    mmgr_line_decimal_signed(&text->line, (compiler != NULL) ? compiler->major : 0);
    mmgr_line_put(&text->line, ".");
    mmgr_line_decimal_signed(&text->line, (compiler != NULL) ? compiler->minor : 0);
    mmgr_line_put(&text->line, ", as ");
    mmgr_line_put(&text->line, (lto != 0) ? "LTO-IR" : "relocatable cubin");
    mmgr_line_ch(&text->line, '\n');
    mmgr_line_put(&text->line, g_cycle_prelude);
}

// the `parts` texts at `part` end to end into `folder`, `bytes` of it: 1 where they fit
static int cycle_folder_joined(char *folder, size_t bytes, const char *const *part, unsigned int parts)
{
    VerbaLinea line = mmgr_line_over(folder, bytes);
    for (unsigned int at = 0u; at < parts; at += 1u)
    {
        mmgr_line_put(&line, part[at]);
    }
    return (mmgr_line_finish(&line) != 0u) && (mmgr_line_ok(&line) != 0);
}

// the folder that holds the cache of compiled programs across processes: $CYCLE_CACHE, else the cache of the user,
// then cycle
int cycle_cache_folder(char *folder, size_t bytes)
{
    char named[PLATFORM_ENVIRONMENT_BYTES];
    if ((platform_environment("CYCLE_CACHE", named, sizeof(named)) != 0ULL) && (named[0] != '\0'))
    {
        const char *const parts[1] = {named};
        return cycle_folder_joined(folder, bytes, parts, 1u);
    }
#if defined(_WIN32)
    char local[PLATFORM_ENVIRONMENT_BYTES];
    if (platform_environment("LOCALAPPDATA", local, sizeof(local)) == 0ULL)
    {
        return 0;
    }
    const char *const parts[2] = {local, "\\cycle"};
    return cycle_folder_joined(folder, bytes, parts, 2u);
#else
    char cache[PLATFORM_ENVIRONMENT_BYTES];
    if ((platform_environment("XDG_CACHE_HOME", cache, sizeof(cache)) != 0ULL) && (cache[0] != '\0'))
    {
        const char *const parts[2] = {cache, "/cycle"};
        return cycle_folder_joined(folder, bytes, parts, 2u);
    }
    char home[PLATFORM_ENVIRONMENT_BYTES];
    if (platform_environment("HOME", home, sizeof(home)) == 0ULL)
    {
        return 0;
    }
    const char *const above[2] = {home, "/.cache"};
    if (cycle_folder_joined(folder, bytes, above, 2u) != 0)
    {
        kernel_mkdir(folder, 0755);
    }
    const char *const parts[2] = {home, "/.cache/cycle"};
    return cycle_folder_joined(folder, bytes, parts, 2u);
#endif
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

// the file of a source in the cache, the image built from it (the linked cubin of a program, or an answer requested
// from NVRTC). Its name is the FNV-1a of its source in hex. The name need not be unique. The cache uses a file only
// where the source that it holds is this source, byte for byte
void cycle_cache_path(const char *folder, const char *source, unsigned long long length, char *path, size_t bytes)
{
    VerbaLinea line = mmgr_line_over(path, bytes);
    mmgr_line_put(&line, folder);
#if defined(_WIN32)
    mmgr_line_ch(&line, '\\');
#else
    mmgr_line_ch(&line, '/');
#endif
    mmgr_line_hex(&line, cycle_source_hash(source, length), 16u);
    mmgr_line_put(&line, ".image");
    (void)mmgr_line_finish(&line);
}

int cycle_image_taken(CycleImage *image, const void *from, unsigned long long count)
{
    image->bytes =
        (unsigned char *)platform_cell_taken(count + 1ULL, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    image->count = (image->bytes != NULL) ? count : 0ULL;
    if (image->bytes != NULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = image->bytes, .src = from, .bytes = (size_t)count);
        image->bytes[count] = 0u;
    }
    return (image->bytes != NULL) ? 1 : 0;
}

const void *cycle_source_cell(const void *from, unsigned long long count)
{
    const unsigned char zero = 0u;
    const void *const cell = platform_movable_taken(count + 1ULL, platform_place_g_program_owner);
    if ((cell != NULL) &&
        (!platform_movable_written(cell, 0ULL, from, count) || !platform_movable_written(cell, count, &zero, 1ULL)))
    {
        platform_movable_released(cell, platform_place_g_program_owner);
        return NULL;
    }
    return cell;
}

void cycle_image_ended(CycleImage *image)
{
    platform_cell_released(image->bytes, platform_place_g_program_owner);
    image->bytes = NULL;
    image->count = 0ULL;
}
