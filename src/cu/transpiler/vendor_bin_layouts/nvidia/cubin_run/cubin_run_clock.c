// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cubin_run_clock.c: the timer register, read through the BAR0 driver around a launch. The .ksc of the part beside the
// machine file records the word of its BAR0 registers that advances, `run answers <offset> clock address`
// (bus_clock.c). The carrier reads that word through the BAR0 driver (transpiler_mmio_calls.h) before and after each
// launch that it times. The cost of the launch is the advance of the word, in the count of the clock itself
// (query_put.h, Q1). Where the .ksc names no clock or the carrier cannot reach the BAR0 driver, the event timer of the
// driver times the launches. That is as before, and the answer tells which clock timed them
#include "../../../../../../includes/file_defs/ksc/ksc.h"
#include "../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "cubin_run_internal.h"

#if defined(_WIN32)
#include "../../../../../../includes/compute/transpiler/transpiler_mmio/transpiler_mmio_calls.h"

static unsigned long long s_bus = MMIO_DEVICE_NONE;
static unsigned int s_clock_offset = 0u;
static int s_clock_read = 0;

int cubin_run_clock_open(const char *machine_path)
{
    // the .ksc beside the machine file, its stem the machine file's
    char ksc[1200];
    const embed_word length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = machine_path, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const embed_word stem =
        (length > 4u) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = machine_path + length - 4u,
                                     .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".khw", .ci = EMBED_FALSE))
            ? length - 4u
            : length;
    {
        VerbaLinea buffer_line = mmgr_line_over(ksc, EMBED_SIZEOF(ksc));
        mmgr_line_put_max(&buffer_line, machine_path, (embed_word)((int)stem));
        mmgr_line_put(&buffer_line, ".ksc");
        (void)mmgr_line_finish(&buffer_line);
    }
    KscFile file = {0};
    static KscRow s_row;
    int named = 0;
    if (ksc_read(&file, ksc))
    {
        KfileLinesWalk walk = {0};
        for (unsigned int at = 0u; !named && (at < file.lines); at += 1u)
        {
            if (ksc_row_read(kfile_lines_line(&file, &walk, at), "run", &s_row) &&
                (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.answer, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "answers", .ci = EMBED_FALSE)) &&
                (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.question, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "clock address", .ci = EMBED_FALSE)))
            {
                // an offset into BAR0 is far below what an unsigned int represents
                s_clock_offset = (unsigned int)s_row.value;
                named = 1;
            }
        }
        kfile_lines_walk_end(&walk);
    }
    ksc_free(&file);
    if (!named)
    {
        return 0;
    }
    s_bus = mmio_open();
    s_clock_read = (s_bus != MMIO_DEVICE_NONE);
    if (!s_clock_read)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  clock: the part names the timer register at 0x");
        mmgr_line_hex(output_line, s_clock_offset, 1u);
        mmgr_line_put(output_line, " and the BAR0 driver is not reached; the driver's clock times the launches");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return s_clock_read;
}

int cubin_run_clock_read(unsigned int *word)
{
    return s_clock_read && mmio_read(s_bus, s_clock_offset, 1u, word);
}

unsigned int cubin_run_clock_offset(void)
{
    return s_clock_read ? s_clock_offset : 0u;
}

void cubin_run_clock_close(void)
{
    if (s_clock_read)
    {
        mmio_close(s_bus);
        s_bus = MMIO_DEVICE_NONE;
        s_clock_read = 0;
    }
}

#else

int cubin_run_clock_open(const char *machine_path)
{
    (void)machine_path;
    return 0;
}

int cubin_run_clock_read(unsigned int *word)
{
    (void)word;
    return 0;
}

unsigned int cubin_run_clock_offset(void)
{
    return 0u;
}

void cubin_run_clock_close(void)
{
    // the clock holds nothing to release on this platform; the call keeps the interface of each platform
}

#endif
