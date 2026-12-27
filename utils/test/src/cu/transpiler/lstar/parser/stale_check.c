// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// stale_check.c: khw_krs_form_added fills a form of a ruleset, and khw_stale_texts composes the texts of a stale
// question from the forms.
//
//   filled     a form takes its arguments in the order of its parameters. A placeholder that names no parameter takes
//              the fixed register of that name. A written `\n` ends a line.
//
//   refused    a form that the ruleset does not give gives 0. A count of arguments that is not the count of its
//              parameters gives 0. A placeholder that names neither a parameter nor a fixed register gives 0.
//
//   whole      the search finds a form by its whole name. The name of a longer form that begins with it does not match.
//
//   composed   the head holds b, the two addresses, the word b + 1 and its store, a form a line. The reads go through
//              global_load_word, and the _CONSTANT twins through global_load_constant_word. The second read writes
//              R7. The start and the link are the delay. A ruleset short of a form composes nothing.
//
//     stale_check
#include "../../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the source of the program itself, whose main has a name of its own here
#define program_main khw_learn_main
#include "../../../../../../../src/cu/transpiler/lstar/protocol/khw_learn/khw_learn.c"
#undef program_main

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

// a ruleset of the forms that a stale question takes, and one form whose name begins with the name of another
static const char s_ruleset[] = "krs 1\n"
                                "form word_add to left right = IADD {to}, {left}, {right}\\n\n"
                                "form word_sub to left right = IADD {to}, -{right}, {left}\\n\n"
                                "form block_idx_x to = S2R {to}, R37\\n\n"
                                "form word_set_wide to value = MOV.64 {to}, {value}\\n\n"
                                "form word_set to value = MOV {to}, {value}\\n\n"
                                "form global_load_constant_word to address offset = LD.E.CONSTANT {to}, "
                                "[{address}.64], {offset}, {lane_number}\\n\n"
                                "form global_load_word to address offset = LD.E {to}, [{address}.64], {offset}, "
                                "{lane_number}\\n\n"
                                "form wide_mul_word_add to left right added = IMAD.WIDE.U32 {to}, {left}, {right}, "
                                "{added}\\n\n"
                                "form global_store_wide address offset from = ST.E.64 [{address}.64], {from}, "
                                "{offset}\\n\n"
                                "form parameter_load_wide to offset = LD.64 {to}, c[0x0][0x160+{offset}]\\n\n"
                                "form bad to = MOV {to}, {nothing}\\n\n";

// the fixed registers of the schema
static const char s_fixed[] = "krs 1\n"
                              "fixed zero = RZ\n"
                              "fixed lane_number = R0\n"
                              "fixed record = R4\n";

// the ruleset with no global_load_constant_word
static const char s_short[] = "krs 1\n"
                              "form word_add to left right = IADD {to}, {left}, {right}\\n\n";

// 1 where the form `name` of the ruleset fills with `arguments`, `count` of them, to `wanted`
static int filled_as(const char *name, const char *const *arguments, unsigned int count, const char *wanted)
{
    char room[256];
    VerbaLinea line = mmgr_line_over(room, EMBED_SIZEOF(room));
    const int added = khw_krs_form_added(s_ruleset, EMBED_SIZEOF(s_ruleset) - 1u, s_fixed, EMBED_SIZEOF(s_fixed) - 1u,
                                         name, arguments, count, &line);
    (void)mmgr_line_finish(&line);
    return added && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = room, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = wanted, .ci = EMBED_FALSE);
}

// 1 where the form `name` of the ruleset does not fill with `arguments`, `count` of them
static int refused(const char *name, const char *const *arguments, unsigned int count)
{
    char room[256];
    VerbaLinea line = mmgr_line_over(room, EMBED_SIZEOF(room));
    const int added = khw_krs_form_added(s_ruleset, EMBED_SIZEOF(s_ruleset) - 1u, s_fixed, EMBED_SIZEOF(s_fixed) - 1u,
                                         name, arguments, count, &line);
    (void)mmgr_line_finish(&line);
    return !added;
}

static int text_is(const char *text, const char *wanted)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = wanted,
                      .ci = EMBED_FALSE);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    {
        const char *const sub[3] = {"R13", "R12", "R8"};
        check_that(filled_as("word_sub", sub, 3u, "IADD R13, -R8, R12\n"),
                   "filled: word_sub takes to, left and right in the order of its line");
        const char *const load[3] = {"R7", "R16", "0x0"};
        check_that(filled_as("global_load_word", load, 3u, "LD.E R7, [R16.64], 0x0, R0\n"),
                   "filled: lane_number takes the fixed register R0");
        const char *const block[1] = {"R8"};
        check_that(filled_as("block_idx_x", block, 1u, "S2R R8, R37\n"), "filled: a form of one parameter");
        const char *const parameter[2] = {"R10", "0x18"};
        check_that(filled_as("parameter_load_wide", parameter, 2u, "LD.64 R10, c[0x0][0x160+0x18]\n"),
                   "filled: a placeholder inside a constant operand");
    }
    {
        const char *const two[2] = {"R1", "R2"};
        check_that(refused("word_mul", two, 2u), "refused: a form that the ruleset does not give");
        check_that(refused("word_sub", two, 2u), "refused: fewer arguments than parameters");
        const char *const four[4] = {"R1", "R2", "R3", "R4"};
        check_that(refused("word_sub", four, 4u), "refused: more arguments than parameters");
        const char *const one[1] = {"R1"};
        check_that(refused("bad", one, 1u), "refused: a placeholder that names neither a parameter nor a fixed");
    }
    {
        const char *const set[2] = {"R9", "0x8"};
        check_that(filled_as("word_set", set, 2u, "MOV R9, 0x8\n"),
                   "whole: word_set is not word_set_wide, which comes before it");
    }
    {
        static char s_texts[KHW_STALE_TEXTS][KHW_COMPOSED_TEXT_BYTES];
        const int composed =
            khw_stale_texts(s_ruleset, EMBED_SIZEOF(s_ruleset) - 1u, s_fixed, EMBED_SIZEOF(s_fixed) - 1u, s_texts);
        check_that(composed, "composed: the ruleset gives every form of a stale question");
        check_that(composed && text_is(s_texts[KHW_STALE_HEAD], "S2R R8, R37\n"
                                                                "MOV R9, 0x8\n"
                                                                "LD.64 R10, c[0x0][0x160+0x18]\n"
                                                                "MOV R12, 0x1\n"
                                                                "IADD R13, -R8, R12\n"
                                                                "IMAD.WIDE.U32 R14, R8, R9, R10\n"
                                                                "IMAD.WIDE.U32 R16, R13, R9, R10\n"
                                                                "IADD R18, R8, R12\n"
                                                                "MOV R19, 0x0\n"
                                                                "ST.E.64 [R14.64], R18, 0x0\n"),
                   "composed: the head, b, the two addresses, the word b + 1 and its store");
        check_that(composed && text_is(s_texts[KHW_STALE_FIRST], "LD.E R20, [R16.64], 0x0, R0\n"),
                   "composed: the first read through global_load_word");
        check_that(composed && text_is(s_texts[KHW_STALE_SECOND], "LD.E R7, [R16.64], 0x0, R0\n"),
                   "composed: the second read through global_load_word writes R7");
        check_that(composed && text_is(s_texts[KHW_STALE_FIRST_CONSTANT], "LD.E.CONSTANT R20, [R16.64], 0x0, R0\n"),
                   "composed: the first read through global_load_constant_word");
        check_that(composed && text_is(s_texts[KHW_STALE_SECOND_CONSTANT], "LD.E.CONSTANT R7, [R16.64], 0x0, R0\n"),
                   "composed: the second read through global_load_constant_word writes R7");
        check_that(composed && text_is(s_texts[KHW_STALE_START], "MOV R21, 0x0\n"), "composed: the start of the delay");
        check_that(composed && text_is(s_texts[KHW_STALE_LINK], "IADD R21, R21, R12\n"),
                   "composed: one link of the delay");
        check_that(!khw_stale_texts(s_short, EMBED_SIZEOF(s_short) - 1u, s_fixed, EMBED_SIZEOF(s_fixed) - 1u, s_texts),
                   "composed: a ruleset short of a form composes nothing");
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "stale_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
