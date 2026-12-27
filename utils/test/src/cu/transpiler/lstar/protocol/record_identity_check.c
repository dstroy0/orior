// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// record_identity_check.c: the identity of a question as R stores it (run_channel_identity), checked against the
// carrier's safety word. The carrier gives a late probe write barrier 0, and a store probe read barrier 1. Answers to a
// store probe without a barrier stay true, as no instruction after the store writes its operands.
//
//   late       A question whose probe is a late operation has an identity of its own. Its code with no probe named
//              has another. The carrier gives the probe a barrier, and R holds no answer that the part gave
//              without one.
//
//   other      A question whose probe is a store, or no probe at all, keeps the identity of its code alone.
//
//   schedule   sass_operation_schedule_named reads the schedule of an operation from its name before the first
//              dot, with no machine. LDC is late, as each LDC of the compiler's listings sets a write barrier. ULDC
//              sets none and has the fixed schedule.
//
//   list       The list line of a question ends with its shared bytes, its threads, its blocks and its composed
//              places. The cross reads them after the sizes of a case and a record.
//
// The check reads the vendor's sm_86 tables only where the tables step pulled them.
//
//     record_identity_check
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/transpiler/lstar/protocol/teacher/run_channel/run_channel_internal.h"
#include "../../../../../../../src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe.h"
#include "../../../../../../../src/cu/transpiler/vendor_bin_layouts/nvidia/sass_machine.h"
#include "memoria_operor/memoria_operor.h"

static unsigned int s_checks = 0u;
static unsigned int s_failed = 0u;

static void check_that(int passed, const char *what)
{
    s_checks += 1u;
    if (passed == 0)
    {
        s_failed += 1u;
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  FAILED: ");
        mmgr_line_put(output_line, what);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

// the code of a question of one instruction, `low` and `high`, into `code`
static void check_code(unsigned char *code, unsigned long long low, unsigned long long high)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = code, .src = &low, .bytes = EMBED_SIZEOF(low));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = code + EMBED_SIZEOF(low), .src = &high, .bytes = EMBED_SIZEOF(high));
}

// the identity's hash of the code of `code` with its probe at `place`
static unsigned long long check_identity_code(const unsigned char *code, unsigned int place)
{
    RunQuestion question = {0};
    question.code = code;
    question.code_size = 16ULL;
    question.place = place;
    KqrIdentity identity;
    run_channel_identity(&question, &identity);
    return identity.code;
}

int program_main(int count, char **words)
{
    (void)count;
    (void)words;
    check_that(sass_operation_schedule_named("LDG.E.64") == SASS_SCHEDULE_LATE, "schedule: LDG.E.64 is late");
    check_that(sass_operation_schedule_named("STG.E") == SASS_SCHEDULE_STORE, "schedule: STG.E is a store");
    check_that(sass_operation_schedule_named("ST") == SASS_SCHEDULE_STORE, "schedule: ST is a store");
    check_that(sass_operation_schedule_named("STS.128") == SASS_SCHEDULE_STORE, "schedule: STS.128 is a store");
    check_that(sass_operation_schedule_named("LDGSTS") == SASS_SCHEDULE_FIXED,
               "schedule: LDGSTS is fixed, as its name before the dot is no late name");
    check_that(sass_operation_schedule_named("IMAD.WIDE") == SASS_SCHEDULE_FIXED, "schedule: IMAD.WIDE is fixed");
    check_that(sass_operation_schedule_named("LDC.64") == SASS_SCHEDULE_LATE, "schedule: LDC.64 is late");
    check_that(sass_operation_schedule_named("ULDC.64") == SASS_SCHEDULE_FIXED,
               "schedule: ULDC.64 is fixed, as its name before the dot is no late name");
    {
        RunQuestion question = {0};
        question.registers = 24u;
        question.place = 9u;
        question.launches = 1u;
        question.shared_bytes = 16u;
        question.threads = 32u;
        question.blocks = 2u;
        question.composed_places = 5u;
        char line[256];
        const embed_word length =
            run_channel_list_line_written(line, EMBED_SIZEOF(line), "code", "cases", "answers", &question);
        char expected[256];
        VerbaLinea expected_line = mmgr_line_over(expected, EMBED_SIZEOF(expected));
        mmgr_line_put(&expected_line, "code 24 cases answers 9 1 ");
        mmgr_line_decimal(&expected_line, RUN_CASE_BYTES, 0u);
        mmgr_line_ch(&expected_line, ' ');
        mmgr_line_decimal(&expected_line, RUN_RECORD_BYTES, 0u);
        mmgr_line_put(&expected_line, " 16 32 2 5\n");
        const embed_word expected_length = (embed_word)mmgr_line_finish(&expected_line);
        check_that((length == expected_length) &&
                       (EMBED_CALL(memor.cmp, MemoriaCfg, .src = line, .other = expected, .bytes = length) == 0),
                   "list: the line ends with the shared bytes, the threads, the blocks and the composed places");
    }
    if (cubin_safe_tables_read("sm_86"))
    {
        unsigned char code[16];
        // LDG.E.64 R6, [R2.64+0x8]
        check_code(code, 0x0000080402067981ULL, 0x000fe2000c1e1b00ULL);
        check_that(check_identity_code(code, 0u) != check_identity_code(code, RUN_PLACE_NONE),
                   "late: a late probe has an identity apart from its code alone");
        // STG.E.64 [R4.64], R6
        check_code(code, 0x0000000604007986ULL, 0x000fe2000c101b24ULL);
        check_that(check_identity_code(code, 0u) == check_identity_code(code, RUN_PLACE_NONE),
                   "other: a store probe keeps the identity of its code alone");
    }
    else
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line,
                      "  the tables step has not pulled the vendor's sm_86 tables: the probe checks do not run");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "record_identity_check: ");
    mmgr_line_decimal(output_line, s_checks, 1u);
    mmgr_line_put(output_line, " checks, ");
    mmgr_line_decimal(output_line, s_failed, 1u);
    mmgr_line_put(output_line, " failed");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
