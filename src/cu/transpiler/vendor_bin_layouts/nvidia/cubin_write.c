// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cubin_write.c: a cubin written by the one emitter, from the layout of the ELF a CUDA toolchain writes
#include "cubin_write.h"
#include "../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#include "../../../../../includes/text/parsers/line_read.h"
#include "../container_write.h"

// the layout of a cubin, in the folder of this file in the tree that the build used, read once for each process. The
// return is EMBED_NULL where the read failed, with the reason printed
static const ContainerLayout *cubin_layout(void)
{
    static ContainerLayout s_layout;
    static int s_read = 0;
    if (s_read == 0)
    {
        const char *const file = __FILE__;
        const char *const forward =
            EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = file, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '/');
        const char *const back =
            EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = file, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\\');
        const char *const slash = (back == EMBED_NULL)                            ? forward
                                  : ((forward == EMBED_NULL) || (back > forward)) ? back
                                                                                  : forward;
        // the folder is __FILE__ up to and with its last slash, and a file named with no folder is in this one
        const int folder = (slash != EMBED_NULL) ? (int)((slash - file) + 1) : 0;
        char path[1024];
        {
            VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
            mmgr_line_put_max(&buffer_line, file, (embed_word)(folder));
            mmgr_line_put(&buffer_line, "elf64_nvidia.tsv");
            (void)mmgr_line_finish(&buffer_line);
        }
        s_read = container_layout_read(&s_layout, path) ? 1 : -1;
    }
    return (s_read == 1) ? &s_layout : EMBED_NULL;
}

int cubin_write(const CubinWrite *args, unsigned char *written, unsigned long long room, unsigned long long *size)
{
    const ContainerLayout *const layout = cubin_layout();
    if (layout == EMBED_NULL)
    {
        return 0;
    }
    const ContainerWrite container = {layout,          args->pattern,   args->pattern_size, args->kernel,    args->code,
                                      args->code_size, args->registers, args->exits,        args->exit_count};
    return container_write(&container, written, room, size);
}

int cubin_kernels_write(const CubinKernels *args, unsigned char *written, unsigned long long room,
                        unsigned long long *size)
{
    const ContainerLayout *const layout = cubin_layout();
    if (layout == EMBED_NULL)
    {
        return 0;
    }
    const ContainerParts parts = {layout, args->pattern, args->pattern_size, args->kernels, args->kernel_count};
    return container_parts_write(&parts, written, room, size);
}

int cubin_code_of(const unsigned char *pattern, unsigned long long pattern_size, const char *kernel,
                  unsigned long long *offset, unsigned long long *size)
{
    const ContainerLayout *const layout = cubin_layout();
    return (layout != EMBED_NULL) && container_part_code(layout, pattern, pattern_size, kernel, offset, size);
}

// the value of one hex digit, or 16 where `digit` is none
static unsigned int cubin_hex_digit(char digit)
{
    if ((digit >= '0') && (digit <= '9'))
    {
        return (unsigned int)(digit - '0');
    }
    if ((digit >= 'a') && (digit <= 'f'))
    {
        return (unsigned int)(digit - 'a') + 10u;
    }
    return 16u;
}

unsigned long long cubin_pattern_read(const char *path, unsigned char *pattern, unsigned long long room, char *kernel,
                                      unsigned int kernel_room)
{
    PlatformFile *const file = platform_file_open(path, "rb");
    if (file == EMBED_NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  cubin_write: ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " could not be read");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0ULL;
    }
    unsigned long long size = 0ULL;
    int fits = 1;
    kernel[0] = '\0';
    char line[512];
    while (fits && (platform_file_text_read(line, EMBED_SIZEOF(line), file) != EMBED_NULL))
    {
        char name[256];
        const char *read = line;
        if (line_characters(&read, "container ") && line_characters(&read, "kernel ") &&
            line_word(&read, name, EMBED_SIZEOF(name)))
        {
            {
                VerbaLinea buffer_line = mmgr_line_over(kernel, kernel_room);
                mmgr_line_put(&buffer_line, name);
                (void)mmgr_line_finish(&buffer_line);
            }
            continue;
        }
        if (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "container pattern ", .ci = EMBED_FALSE))
        {
            continue;
        }
        for (unsigned int at = 18u; fits && (cubin_hex_digit(line[at]) < 16u); at += 2u)
        {
            const unsigned int high = cubin_hex_digit(line[at]);
            const unsigned int low = cubin_hex_digit(line[at + 1u]);
            fits = (low < 16u) && (size < room);
            if (fits)
            {
                pattern[size] = (unsigned char)((high << 4u) | low);
                size += 1ULL;
            }
        }
    }
    platform_file_close(file);
    if (!fits || (size == 0ULL) || (kernel[0] == '\0'))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  cubin_write: ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " contains no container the system accepted that reads and fits");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0ULL;
    }
    return size;
}

unsigned int cubin_exits_find(const unsigned char *code, unsigned long long code_size, unsigned long long exit_low,
                              unsigned int *exits, unsigned int room)
{
    const ContainerLayout *const layout = cubin_layout();
    return (layout != EMBED_NULL) ? container_endings_find(layout, code, code_size, exit_low, exits, room) : 0u;
}

unsigned int cubin_exits_read(const unsigned char *pattern, unsigned long long pattern_size, const char *kernel,
                              unsigned int *exits, unsigned int room)
{
    const ContainerLayout *const layout = cubin_layout();
    return (layout != EMBED_NULL) ? container_exits_read(layout, pattern, pattern_size, kernel, exits, room) : 0u;
}

unsigned int cubin_registers_read(const unsigned char *pattern, unsigned long long pattern_size, const char *kernel)
{
    const ContainerLayout *const layout = cubin_layout();
    return (layout != EMBED_NULL) ? container_registers_read(layout, pattern, pattern_size, kernel) : 0u;
}

unsigned int cubin_code_sections(const unsigned char *cubin, unsigned long long size, unsigned long long *offsets,
                                 unsigned long long *sizes, unsigned int room)
{
    const ContainerLayout *const layout = cubin_layout();
    return (layout != EMBED_NULL) ? container_code_sections(layout, cubin, size, offsets, sizes, room) : 0u;
}

unsigned int cubin_constant_sections(const unsigned char *cubin, unsigned long long size, unsigned long long *offsets,
                                     unsigned long long *sizes, unsigned int room)
{
    const ContainerLayout *const layout = cubin_layout();
    return (layout != EMBED_NULL)
               ? container_named_sections(layout, cubin, size, "section.constant", offsets, sizes, room)
               : 0u;
}
