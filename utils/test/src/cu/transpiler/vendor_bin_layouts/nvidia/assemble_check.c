// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// assemble_check.c: a text assembled against the learned forms of a machine, and read back
//
//   whole    A register goes into a form's whole register field. `IADD R12, R10, R11` assembles and reads back as
//            its own text.
//
//   fits     A register goes into a run of a form only where every bit of its number fits the run. The S2R form
//            carries its destination as the one bit 18. `S2R R1, R37` assembles, and `S2R R10, R37` refuses: the
//            run holds one bit of the four bits of 10.
//
//   shape    Two forms of one shape go to the last form whose runs hold every operand. The lane's S2R holds its
//            register in the run 73 to 76, and the block's in 72 to 79. `S2R R8, R37` goes into the block's form,
//            and `S2R R8, R0` into the lane's.
//
//   part     The texts that the ruleset of the part writes for an add, a subtract, the lane and the block assemble
//            against its machine file. Each field holds its own register.
//
//     assemble_check <the .khw of the part>
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/transpiler/vendor_bin_layouts/nvidia/sass_assemble.h"

#include "cellularum_laboro/cellularum_laboro.h"

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 26u;
}

// two learned forms of sm_86: an add with whole register fields, and the read of the block's index with its
// destination in the one bit 18
static const char s_machine_text[] =
    "forms 2\n"
    "part sm_86\n"
    "form IADD register,register,register 0x0000000700077210 0x004fca0007ffe0ff 0:16-23:2;1:24-31:0;2:32-39:1 "
    "ladder.add 0 IADD R7, R0, R7\n"
    "form S2R register,register 0x0000000000077919 0x000e280000002500 0:18-18:0;1:72-79:- frame.block 0 S2R R1, "
    "R37\n";

// the two learned reads of a special register of sm_86, one shape. The block's form holds the register's number in
// the whole run 72 to 79, and the lane's form in the run 73 to 76 alone
static const char s_special_text[] =
    "forms 2\n"
    "part sm_86\n"
    "form S2R register,register 0x0000000000077919 0x000e280000002500 0:16-23:0;1:72-79:- frame.block 0 S2R R7, "
    "R37\n"
    "form S2R register,register 0x0000000000077919 0x000e280000002100 8:12-14:-;8:15-15:-;0:16-23:0;1:73-76:- "
    "frame.lane 0 S2R R7, R0\n";

static SassMachine s_machine;
static SassMachine s_special;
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

// 1 where `text` assembles, and its encoding reads back as `text`
static int check_round_trip(const char *text)
{
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    char back[256];
    return sass_assemble(&s_machine, text, 0ULL, 0ULL, SASS_CONTROL_SAFE, &low, &high) &&
           sass_encoding_read(&s_machine, low, high, 0ULL, back, sizeof(back)) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = back, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = text,
                      .ci = EMBED_FALSE);
}

// 1 where `text` does not assemble
static int check_refused(const char *text)
{
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    return !sass_assemble(&s_machine, text, 0ULL, 0ULL, SASS_CONTROL_SAFE, &low, &high);
}

// 1 where `text` assembles against the special register's forms, with `special` at bits 72 to 79
static int check_special(const char *text, unsigned long long special)
{
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    return sass_assemble(&s_special, text, 0ULL, 0ULL, SASS_CONTROL_SAFE, &low, &high) &&
           (((high >> 8u) & 0xffULL) == special);
}

// 1 where `text` assembles against the machine file of the part with these registers: `to` at bits 16 to 23, `left` at
// 24 to 31, `right` at 32 to 39 and `third` at 64 to 71. `negated` is the bit 63, which negates the second source
static int part_adds(const SassMachine *part, const char *text, unsigned long long to, unsigned long long left,
                     unsigned long long right, unsigned long long third, unsigned long long negated)
{
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    return sass_assemble(part, text, 0ULL, 0ULL, SASS_CONTROL_SAFE, &low, &high) && (((low >> 16u) & 0xffULL) == to) &&
           (((low >> 24u) & 0xffULL) == left) && (((low >> 32u) & 0xffULL) == right) && ((high & 0xffULL) == third) &&
           ((low >> 63u) == negated);
}

// 1 where `text` assembles against the machine file of the part, with `to` at bits 16 to 23 and `special` at bits 72 to
// 79
static int part_reads(const SassMachine *part, const char *text, unsigned long long to, unsigned long long special)
{
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    return sass_assemble(part, text, 0ULL, 0ULL, SASS_CONTROL_SAFE, &low, &high) && (((low >> 16u) & 0xffULL) == to) &&
           (((high >> 8u) & 0xffULL) == special);
}

// the texts that the ruleset of the part writes, against its machine file at `path`
static void part_checked(const char *path)
{
    static SassMachine s_part;
    const int read = sass_machine_read(&s_part, path);
    check_that(read, "part: the machine file of the part reads");
    if (!read)
    {
        return;
    }
    check_that(part_adds(&s_part, "IADD3 R12, R10, R11, RZ", 12ULL, 10ULL, 11ULL, 0xffULL, 0ULL),
               "part: word_add assembles, with the zero register as its third source");
    check_that(part_adds(&s_part, "IADD R12, R10, -R11", 12ULL, 10ULL, 11ULL, 0xffULL, 1ULL),
               "part: word_sub assembles, with its second source negated");
    check_that(part_reads(&s_part, "S2R R8, R33", 8ULL, 0x21ULL), "part: thread_idx_x assembles to the lane");
    check_that(part_reads(&s_part, "S2R R8, R37", 8ULL, 0x25ULL), "part: block_idx_x assembles to the block");
}

int program_main(int count, char **words)
{
    const int read = sass_machine_bytes_read(&s_machine, (const unsigned char *)s_machine_text,
                                             (unsigned long long)(sizeof(s_machine_text) - 1u), "assemble_check");
    check_that(read, "the machine of two learned forms is read");
    // the part answers no last register here: every number is one that the code can name
    s_machine.register_last = SASS_MACHINE_UNANSWERED;
    if (read)
    {
        check_that(check_round_trip("IADD R12, R10, R11"), "whole: an add reads back as its own text");
        check_that(check_round_trip("S2R R1, R37"), "fits: R1 fits the one bit of the destination run");
        check_that(check_refused("S2R R10, R37"), "fits: R10 does not fit the one bit of the destination run");
    }
    part_checked((count >= 2) ? words[1] : "");
    const int special = sass_machine_bytes_read(&s_special, (const unsigned char *)s_special_text,
                                                (unsigned long long)(sizeof(s_special_text) - 1u), "assemble_check");
    check_that(special, "the machine of the two special register reads is read");
    s_special.register_last = SASS_MACHINE_UNANSWERED;
    if (special)
    {
        check_that(check_special("S2R R8, R37", 0x25ULL),
                   "shape: R37 goes into the block's form, whose run 72 to 79 holds it, and not the lane's");
        check_that(check_special("S2R R8, R0", 0x21ULL), "shape: R0 goes into the lane's form, the last of the shape");
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "assemble_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed\n");
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
