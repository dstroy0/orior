// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// machine_kept.c: the machine file as a pass finds it, kept before the file of the gate takes its place. Where no final
// run arranged it, the pass files it again as the pass ends
#include "cellularum_laboro/cellularum_laboro.h"
#include "file_defs/qry/writer/qry_member.h"
#include "khw_write.h"
#include "platform/platform.h"

// The bytes of the machine file as the pass found it. They stay where the run holds them, or in a cell that lives as
// long as the process (qry_member_file_blob). Thus the pass takes no cell for them
static const unsigned char *s_machine_kept = EMBED_NULL;
static unsigned long long s_machine_kept_size = 0ULL;

// 1 where the last clean run of the writer of the vendor arranged the forms at the machine file. 0 where it put the
// places of the kernel there
static int s_machine_arranged = 0;

int khw_machine_kept(const char *path)
{
    s_machine_kept = EMBED_NULL;
    s_machine_kept_size = 0ULL;
    s_machine_arranged = 0;
    if ((path == EMBED_NULL) || !qry_member_file_blob(path, &s_machine_kept, &s_machine_kept_size))
    {
        s_machine_kept = EMBED_NULL;
        s_machine_kept_size = 0ULL;
        return 0;
    }
    // In a run, the found file goes to the run as KHW_FOUND_NAME, where the final mode of the writer of the vendor
    // reads it
    if ((qry_member_run() != EMBED_NULL) &&
        (qry_member_append(KHW_FOUND_NAME, s_machine_kept, s_machine_kept_size, QRY_ORDINARY) == 0ULL))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  khw_write: the run did not take ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " as " KHW_FOUND_NAME);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return -1;
    }
    return 1;
}

int khw_predicates_kept(unsigned int key_bits, unsigned long long *low, unsigned long long *high,
                        unsigned int *not_place)
{
    *not_place = KHW_NOT_NONE;
    return (s_machine_kept != EMBED_NULL) &&
           khw_predicates_listed(s_machine_kept, s_machine_kept_size, key_bits, low, high, not_place);
}

int khw_frame_run_kept(const char *relation, unsigned int place, unsigned long long *low, unsigned long long *high,
                       unsigned int *first, unsigned int *last)
{
    return (s_machine_kept != EMBED_NULL) &&
           khw_frame_run_listed(s_machine_kept, s_machine_kept_size, relation, place, low, high, first, last);
}

unsigned int khw_frame_runs_kept(const char *relation, unsigned long long *low, unsigned long long *high,
                                 unsigned int *first, unsigned int *last, unsigned int *place, unsigned int *type)
{
    return (s_machine_kept != EMBED_NULL) ? khw_frame_runs_listed(s_machine_kept, s_machine_kept_size, relation, low,
                                                                  high, first, last, place, type)
                                          : 0u;
}

int khw_form_kept_next(unsigned long long *at, KhwAnswered *answered)
{
    char line[512];
    while ((s_machine_kept != EMBED_NULL) &&
           line_read(s_machine_kept, s_machine_kept_size, at, line, EMBED_SIZEOF(line)))
    {
        if (khw_machine_form_answered(line, answered))
        {
            return 1;
        }
    }
    return 0;
}

// A mode that writes no machine file, as the kernel mode does, changes nothing
void khw_machine_arranged(const char *mode)
{
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = mode, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "final",
                   .ci = EMBED_FALSE))
    {
        s_machine_arranged = 1;
    }
    else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = mode, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "gate",
                         .ci = EMBED_FALSE)) ||
             (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = mode, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "costs",
                         .ci = EMBED_FALSE)))
    {
        s_machine_arranged = 0;
    }
}

int khw_machine_settled(const char *path)
{
    if ((s_machine_kept == EMBED_NULL) || (path == EMBED_NULL) || (s_machine_arranged != 0))
    {
        return 1;
    }
    return qry_member_written(path, s_machine_kept, s_machine_kept_size) != 0ULL;
}
