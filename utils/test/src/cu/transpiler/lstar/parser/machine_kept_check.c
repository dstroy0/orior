// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// machine_kept_check.c: the machine file that a pass finds is the machine file that the pass leaves. Where the vendor's
// writer arranged it again from the forms that the part answered for, the arranged file stays
//
//   gate     the gate's file takes the place of the machine file, and the pass ends with no final run. The machine
//            file is then as the pass found it
//   final    a final run arranged the machine file after the gate. The machine file is then as the final run left it
//   none     a pass that finds no machine file files none back
//
// The check runs with no run. Thus the machine file is the disk's file under build/engine/machine_kept.
//
//     machine_kept_check
#include "../../../../../../../includes/file_defs/khw/khw_write/khw_write.h"
#include "../../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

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

// 1 where the disk's file at `path` holds exactly the `size` bytes at `bytes`
static int machine_holds(const char *path, const char *bytes, unsigned long long size)
{
    unsigned long long held_size = 0ULL;
    const unsigned char *const held = platform_file_mapped(path, &held_size);
    const int same = (held != EMBED_NULL) && (held_size == size) &&
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = held, .other = bytes, .bytes = (embed_word)size) == 0);
    platform_file_unmapped(held, held_size);
    return same;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    static const char found[] = "forms 2\npart sm_86\nform IADD3 r r r 0x0 0x0 - add 0 IADD3\n";
    static const char gate[] = "forms 2\npart sm_86\nform EXIT none 0x794d 0xfea0003800000 - - - EXIT\n";
    static const char final[] = "forms 2\npart sm_86\nform ISETP r r 0x0 0x0 - lt 1 ISETP\n";
    const char *const path = "build/engine/machine_kept/sm_86.khw";
    const char *const absent = "build/engine/machine_kept/absent.khw";
    (void)platform_folders_made("build/engine/machine_kept", 0755u);
    (void)platform_file_removed(absent);

    check_that(qry_member_written(path, found, EMBED_SIZEOF(found) - 1u) != 0ULL, "gate: the machine file is written");
    check_that(khw_machine_kept(path), "gate: the machine file the pass finds is kept");
    check_that(qry_member_written(path, gate, EMBED_SIZEOF(gate) - 1u) != 0ULL, "gate: the gate's file is written");
    khw_machine_arranged("gate");
    check_that(khw_machine_settled(path), "gate: the pass settles");
    check_that(machine_holds(path, found, EMBED_SIZEOF(found) - 1u),
               "gate: the machine file is as the pass found it, and not the gate's places");

    check_that(qry_member_written(path, found, EMBED_SIZEOF(found) - 1u) != 0ULL, "final: the machine file is written");
    check_that(khw_machine_kept(path), "final: the machine file the pass finds is kept");
    check_that(qry_member_written(path, gate, EMBED_SIZEOF(gate) - 1u) != 0ULL, "final: the gate's file is written");
    khw_machine_arranged("gate");
    check_that(qry_member_written(path, final, EMBED_SIZEOF(final) - 1u) != 0ULL, "final: the final file is written");
    khw_machine_arranged("final");
    khw_machine_arranged("kernel");
    check_that(khw_machine_settled(path), "final: the pass settles");
    check_that(machine_holds(path, final, EMBED_SIZEOF(final) - 1u),
               "final: the machine file is as the final run left it, a kernel run after it changing nothing");

    check_that(!khw_machine_kept(absent), "none: a machine file that is not there is not kept");
    khw_machine_arranged("gate");
    check_that(khw_machine_settled(absent), "none: the pass settles");
    check_that(platform_file_mapped(absent, &(unsigned long long){0ULL}) == EMBED_NULL,
               "none: no machine file is filed");

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "machine_kept_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
