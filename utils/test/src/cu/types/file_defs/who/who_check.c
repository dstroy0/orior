// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// who_check.c: a who checked against what the who table gives (who.h)
//
//   here       the who of a line of this file numbers this file, gives the line, and numbers this program's source
//   code       a who's code reads back as the who it was made from, and a code of other characters is none
//   named      a who named through the table gives this file's path and line, and the program's source
//   filed      a file written through the run's writer is the run's, read back as the run stores it
//
//     who_check <folder>
//
// It runs in a query run (qry_run.sh), the folder within the top of the tree.
#include "../../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../../includes/platform/platform.h"

#include "../../../../../../../includes/text/parsers/who.h"
#include "../../../../../../../src/cu/transpiler/lstar/protocol/table_text.h"
#include "cellularum_laboro/cellularum_laboro.h"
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

int program_main(int count, char **words)
{
    if (count < 2)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "who_check <folder>");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }
    const unsigned int line = (unsigned int)__LINE__ + 1u;
    const Who here = WHO_HERE;
    check_that(here.source != 0u, "the who of a line of this file numbers this file");
    check_that(here.line == line, "and gives its line");
    check_that(here.program == here.source, "and numbers this program's source, this file");
    check_that(here.time != 0ULL, "and gives the time");

    char code[WHO_CODE_CHARACTERS + 1u];
    who_code(here, code, EMBED_SIZEOF(code));
    Who again;
    check_that(who_read(code, &again) && (again.source == here.source) && (again.line == here.line) &&
                   (again.program == here.program) && (again.time == here.time),
               "a who's code reads back as the who it was made from");
    check_that(!who_read("not a code", &again), "a code of other characters is none");

    char named[2400];
    char expected[128];
    {
        VerbaLinea buffer_line = mmgr_line_over(expected, EMBED_SIZEOF(expected));
        mmgr_line_put(&buffer_line, "utils/test/src/cu/types/file_defs/who/who_check.c:");
        mmgr_line_decimal(&buffer_line, line, 1u);
        mmgr_line_put(&buffer_line, " ");
        (void)mmgr_line_finish(&buffer_line);
    }
    check_that(who_named(here, named, EMBED_SIZEOF(named)) &&
                   (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = named, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = expected, .ci = EMBED_FALSE)),
               "a who named gives this file's path and line");
    char program[160];
    {
        VerbaLinea buffer_line = mmgr_line_over(program, EMBED_SIZEOF(program));
        mmgr_line_put(&buffer_line, " utils/test/src/cu/types/file_defs/who/who_check.c ");
        mmgr_line_decimal(&buffer_line, here.time, 1u);
        (void)mmgr_line_finish(&buffer_line);
    }
    check_that(EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = named, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                          .other = program, .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL,
               "and the program's source, and the time");
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, code);
        mmgr_line_put(output_line, ": ");
        mmgr_line_put(output_line, named);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    char path[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, words[1]);
        mmgr_line_put(&buffer_line, "/who_check.txt");
        (void)mmgr_line_finish(&buffer_line);
    }
    check_that(qry_member_filed(path, "who\n", 4u) != 0ULL, "a file is written through the run's writer");
    qry_member_settled();
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    check_that(qry_member_file_blob(path, &bytes, &size) && (size == 4u) &&
                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = bytes, .other = "who\n", .bytes = 4u) == 0),
               "and is the run's, read back as the run stores it");

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "who_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
