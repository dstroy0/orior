// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// interface_sass_probe_cubin.c: a cubin written from text. The probe learns what the part holds by a read of its
// tools. This is the other direction: it puts own instructions of the interface into a cubin that the part will load
// and run. A cubin that the toolchain built serves as the pattern for everything that an ELF carries and no
// instruction states
#include "../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../includes/platform/platform.h"
#include "../cubin_write.h"
#include "../sass_assemble.h"
#include "interface_sass_probe.h"
#include "memoria_operor/memoria_operor.h"

// the max bytes a cubin, its code and its text take
#define SASS_CUBIN_BYTES 262144u
#define SASS_CODE_BYTES 65536u
#define SASS_TEXT_BYTES 262144u
#define SASS_EXITS 256u

static unsigned char s_pattern[SASS_CUBIN_BYTES];
static unsigned char s_cubin[SASS_CUBIN_BYTES];
static unsigned char s_code[SASS_CODE_BYTES];
static char s_text[SASS_TEXT_BYTES];
static unsigned int s_exits[SASS_EXITS];

// `path` read whole into `bytes`, which has room for `room` of them. Where the run holds a stream of the file, the
// call reads the stream (qry_member_tool_path). The return is how many the call read, 0 where the read failed
static unsigned long long sass_file_read(const char *path, unsigned char *bytes, unsigned long long room)
{
    char resolved[1024];
    PlatformFile *const file =
        qry_member_tool_path(path, resolved, EMBED_SIZEOF(resolved)) ? platform_file_open(resolved, "rb") : EMBED_NULL;
    if (file == EMBED_NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  cubin: ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " could not be read");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0ULL;
    }
    const unsigned long long read = (unsigned long long)platform_file_read_items(bytes, 1u, (embed_word)room, file);
    platform_file_close(file);
    return read;
}

// `size` bytes at `bytes`, written as the file at `path` that a tool reads: a stream in a run, the disk's file with no
// run (qry_member_tool_written). The return is 1, or 0 where the write failed
static int sass_file_write(const char *path, const unsigned char *bytes, unsigned long long size)
{
    char read[1024];
    const int written = (qry_member_tool_written(path, bytes, size, read, EMBED_SIZEOF(read)) != 0ULL);
    if (!written)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  cubin: ");
        mmgr_line_put(output_line, path);
        mmgr_line_put(output_line, " could not be written");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return written;
}

unsigned int sass_cubin_text(const char *folder, const char *name, char *text, unsigned int room)
{
    char path[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, folder);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_put(&buffer_line, name);
        mmgr_line_put(&buffer_line, ".sass");
        (void)mmgr_line_finish(&buffer_line);
    }
    static unsigned char s_listing[SASS_TEXT_BYTES];
    const unsigned long long listing_size = sass_file_read(path, s_listing, EMBED_SIZEOF(s_listing) - 1u);
    if (listing_size == 0ULL)
    {
        return 0u;
    }
    s_listing[listing_size] = '\0';
    const unsigned int text_size = sass_text_read((const char *)s_listing, "interface_probe", text, room);
    // The text that the listing turned back into goes beside the listing for a reader. A later program reads it on the
    // disk (interface_sass_unprinted.sh). Thus it goes through the run as a file and not as a stream
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, folder);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_put(&buffer_line, name);
        mmgr_line_put(&buffer_line, ".text");
        (void)mmgr_line_finish(&buffer_line);
    }
    (void)qry_member_written(path, text, text_size);
    return text_size;
}

int sass_cubin_code(const SassMachine *machine, const char *folder, const char *pattern, const unsigned char *code,
                    unsigned long long code_size, const char *into, const char *kernel)
{
    char path[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, folder);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_put(&buffer_line, pattern);
        mmgr_line_put(&buffer_line, ".cubin");
        (void)mmgr_line_finish(&buffer_line);
    }
    const unsigned long long pattern_size = sass_file_read(path, s_pattern, EMBED_SIZEOF(s_pattern));
    if (pattern_size == 0ULL)
    {
        return 0;
    }
    CubinWrite written;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &written, .bytes = EMBED_SIZEOF(written), .val = 0);
    written.pattern = s_pattern;
    written.pattern_size = pattern_size;
    written.kernel = kernel;
    written.code = code;
    written.code_size = code_size;
    written.registers = cubin_registers_read(s_pattern, pattern_size, kernel);
    written.exit_count = cubin_exits_find(code, code_size, sass_exit_encoding(machine), s_exits, SASS_EXITS);
    written.exits = s_exits;
    unsigned long long size = 0ULL;
    if (!cubin_write(&written, s_cubin, EMBED_SIZEOF(s_cubin), &size))
    {
        return 0;
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, folder);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_put(&buffer_line, into);
        mmgr_line_put(&buffer_line, ".cubin");
        (void)mmgr_line_finish(&buffer_line);
    }
    return sass_file_write(path, s_cubin, size);
}

int sass_cubin_kernel(const SassMachine *machine, const char *folder, const char *pattern, const char *text,
                      const char *into, const char *kernel)
{
    const unsigned int instructions =
        sass_assemble_lines(machine, text, SASS_CONTROL_SAFE, s_code, EMBED_SIZEOF(s_code));
    if (instructions == 0u)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  cubin: ");
        mmgr_line_put(output_line, into);
        mmgr_line_put(output_line, " assembled nothing");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0;
    }
    return sass_cubin_code(machine, folder, pattern, s_code, 16ULL * instructions, into, kernel);
}

int sass_cubin_from_text(const SassMachine *machine, const char *folder, const char *pattern, const char *text,
                         const char *into)
{
    return sass_cubin_kernel(machine, folder, pattern, text, into, "interface_probe");
}

int sass_cubin_round(const SassMachine *machine, const char *folder, const char *name)
{
    char into[256];
    {
        VerbaLinea buffer_line = mmgr_line_over(into, EMBED_SIZEOF(into));
        mmgr_line_put(&buffer_line, name);
        mmgr_line_put(&buffer_line, "_written");
        (void)mmgr_line_finish(&buffer_line);
    }
    return (sass_cubin_text(folder, name, s_text, EMBED_SIZEOF(s_text)) != 0u) &&
           sass_cubin_from_text(machine, folder, name, s_text, into);
}

int sass_cubin_lane_into(const SassMachine *machine, const char *folder, const char *text, const char *into)
{
    return sass_cubin_kernel(machine, folder, "resident", text, into, "cycle_lane");
}
