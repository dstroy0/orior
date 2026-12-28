// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vendor_writer_run.c: the vendor's writer run through the interface by a format's writer, its output printed and
// passed to the run
#include "vendor_writer_run.h"
#include "platform/platform.h"

#include "base/error_frame/error_frame.h"
#include "../compute/transpiler/transpiler_interface/transpiler_interface_calls.h"
#include "file_defs/qry/writer/qry_member.h"

int vendor_writer_run(const char *const *command, const char *machine_name, const char *program, const char *mode)
{
    static char s_output[65536];
    const InterfaceProbe probe = {command, EMBED_NULL, 0ULL};
    InterfaceAnswer answer = {0};
    answer.output = s_output;
    answer.output_capacity = EMBED_SIZEOF(s_output);
    EngineError error = {0};
    // what this process passed moved into the run before the writer reads it, and what the writer passed once it ends
    qry_member_settled();
    const long ran = interface_probe_run(&probe, &answer, &error);
    qry_member_rings_settled();
    if (answer.output_bytes != 0ULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, s_output);
            platform_line_out_ended();
        }
        const unsigned long long output_len =
            (answer.output_bytes < (EMBED_SIZEOF(s_output) - 1u)) ? answer.output_bytes : (EMBED_SIZEOF(s_output) - 1u);
        qry_member_append(machine_name, s_output, output_len, QRY_ORDINARY);
    }
    if ((ran != 0L) || (answer.ending != INTERFACE_ENDING_EXITED) || (answer.code != 0ULL))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, program);
            mmgr_line_put(output_line, ": the vendor's writer");
            mmgr_line_put(output_line, (mode != EMBED_NULL) ? " " : "");
            mmgr_line_put(output_line, (mode != EMBED_NULL) ? mode : "");
            mmgr_line_put(output_line, " did not end clean (");
            mmgr_line_put(output_line, interface_ending_name(answer.ending));
            mmgr_line_put(output_line, ", code ");
            mmgr_line_hex(output_line, answer.code, 1u);
            mmgr_line_put(output_line, ")");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    return 1;
}
