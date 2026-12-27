// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// container_check.c: the container that the carrier launches every question in, read from the rows of its layout
//
//   reads      The layout holds a container, and the container enters at interface_ask.
//
//   bank       The parameter bank of interface_ask ends at 0x180. Its parameters are in, out, count and the shared
//              region, and the shared region is the eight bytes at 0x178. The driver copies only the parameters that
//              the container declares. Thus a bank that ends at 0x174 drops the shared region of a launch.
//
//   code       The code section of interface_ask holds ten registers and two exits, at 0x50 and 0x120.
//
//     container_check <layout>
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_write.h"

#include "cellularum_laboro/cellularum_laboro.h"

static unsigned int s_checks = 0u;
static unsigned int s_failed = 0u;

static void check_that(int passed, const char *what)
{
    s_checks += 1u;
    if (passed == 0)
    {
        s_failed += 1u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  FAILED: ");
            mmgr_line_put(output_line, what);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

// the room of the container, which the carrier gives it too
static unsigned char s_pattern[1u << 16u];

int program_main(int count, char **words)
{
    if (count != 2)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "container_check <layout>\n");
            platform_line_out_ended();
        }
        return 2;
    }
    char kernel[256];
    const unsigned long long size =
        cubin_pattern_read(words[1], s_pattern, EMBED_SIZEOF(s_pattern), kernel, EMBED_SIZEOF(kernel));
    check_that((size != 0ULL) &&
                   EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = kernel, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                              .other = "interface_ask", .ci = EMBED_FALSE),
               "reads: the layout holds a container that enters at interface_ask");

    unsigned long long offsets[4];
    unsigned long long sizes[4];
    const unsigned int banks = cubin_constant_sections(s_pattern, size, offsets, sizes, 4u);
    check_that((banks == 1u) && (sizes[0] == 0x180ULL),
               "bank: the parameter bank of interface_ask ends at 0x180, past the shared region at 0x178");

    unsigned int exits[4];
    const unsigned int exit_count = cubin_exits_read(s_pattern, size, "interface_ask", exits, 4u);
    check_that((cubin_registers_read(s_pattern, size, "interface_ask") == 10u) && (exit_count == 2u) &&
                   (exits[0] == 0x50u) && (exits[1] == 0x120u),
               "code: interface_ask holds ten registers and two exits, at 0x50 and 0x120");

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "container_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed\n");
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
