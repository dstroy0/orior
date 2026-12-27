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
//   stalls   A result takes the count of the pair of its writer and its reader. A pair that the part did not answer
//            takes the longest stall, over the lines between the two. So does the last line of a text.
//
//     assemble_check <the .khw of the part>
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/transpiler/vendor_bin_layouts/nvidia/sass_assemble.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "endian/endian.h"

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

// one answered pair put in `machine`: `reader` reads the result of `writer` no sooner than `stall` cycles after it
static void pair_answered(SassMachine *machine, const char *writer, const char *reader, unsigned int stall)
{
    SassSoonest *const pair = &machine->soonest[machine->soonests];
    VerbaLinea writer_line = mmgr_line_over(pair->operation, sizeof(pair->operation));
    mmgr_line_put(&writer_line, writer);
    (void)mmgr_line_finish(&writer_line);
    VerbaLinea reader_line = mmgr_line_over(pair->reader, sizeof(pair->reader));
    mmgr_line_put(&reader_line, reader);
    (void)mmgr_line_finish(&reader_line);
    pair->stall = stall;
    machine->soonests += 1u;
}

// 1 where the lines `text` assemble to `count` instructions with the stalls `stalls`, in order
static int stalls_are(const SassMachine *machine, const char *text, const unsigned int *stalls, unsigned int count)
{
    static unsigned char s_code[16u * 8u];
    int same = sass_assemble_lines(machine, text, SASS_CONTROL_SAFE, s_code, sizeof(s_code)) == count;
    for (unsigned int at = 0u; same && (at < count); at += 1u)
    {
        const unsigned long long high = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_code[(at * 16u) + 8u],
                                                   .width = MMGR_ENDIAN_64);
        same = ((high >> (SASS_STALL_FIRST - 64u)) & 0xfULL) == stalls[at];
    }
    return same;
}

// The stalls of the lines of a text, against the machine file of the part with pairs of this check's own
static void stalls_checked(SassMachine *machine)
{
    static const char s_added[] = "IADD3 R7, R0, R7, RZ\nIADD3 R5, R7, R0, RZ\nEXIT\n";
    static const char s_open[] = "IADD3 R7, R0, R7, RZ\nIADD3 R5, R7, R0, RZ\n";
    static const char s_exit[] = "ISETP.LE.U32.AND R0, R7, P0, PT\n@P0 EXIT\n";
    static const char s_apart[] = "ISETP.LE.U32.AND R0, R7, P0, PT\nIADD3 R5, R2, R3, RZ\n@P0 EXIT\n";
    static const char s_shifted[] = "IADD3 R7, R0, R7, RZ\nIADD3 R5, R2, R3, RZ\nISHF R9, R7, R2\n";
    static const char s_loaded[] = "IADD3 R2, R0, R7, RZ\nLD.E R7, [R2.64], 0x0, R0\n";
    static const char s_ended[] = "IADD3 R7, R0, R7, RZ\nEXIT\n";
    const unsigned int longest[3] = {15u, 15u, 15u};
    machine->soonests = 0u;
    check_that(stalls_are(machine, s_added, longest, 3u), "stalls: with no answered pair, each one is the longest");
    pair_answered(machine, "IADD3", "IADD3", 4u);
    pair_answered(machine, "ISETP.LE.U32.AND", "ISETP.LE.U32.AND", 4u);
    const unsigned int added[3] = {4u, 4u, 15u};
    const unsigned int open[2] = {11u, 15u};
    check_that(stalls_are(machine, s_added, added, 3u), "stalls: an answered pair takes its count");
    check_that(stalls_are(machine, s_open, open, 2u),
               "stalls: a text with no EXIT at its end keeps the longest for the code after it");
    check_that(stalls_are(machine, s_exit, longest, 2u),
               "stalls: a compare before an EXIT on its predicate takes the longest, where no EXIT was answered");
    const unsigned int apart[3] = {11u, 4u, 15u};
    check_that(stalls_are(machine, s_apart, apart, 3u),
               "stalls: the add between the compare and the EXIT takes its 4 off the longest");
    const unsigned int shifted[3] = {11u, 4u, 15u};
    check_that(stalls_are(machine, s_shifted, shifted, 3u),
               "stalls: a reader with no answered pair two lines on still gets the longest in all");
    check_that(stalls_are(machine, s_loaded, longest, 2u),
               "stalls: an address before its load takes the longest, where the pair was not answered");
    const unsigned int ended[2] = {4u, 15u};
    check_that(stalls_are(machine, s_ended, ended, 2u), "stalls: nothing after an EXIT with no guard reads a result");
    pair_answered(machine, "ISETP.LE.U32.AND", "EXIT", 13u);
    const unsigned int exits[2] = {13u, 15u};
    check_that(stalls_are(machine, s_exit, exits, 2u), "stalls: the EXIT takes its own count once it is answered");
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
    stalls_checked(&s_part);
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
