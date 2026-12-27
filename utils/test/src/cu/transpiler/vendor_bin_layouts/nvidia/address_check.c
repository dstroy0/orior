// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// address_check.c: the registers that a line of the vendor's listing reads an address from. The cross refuses a probe
// that writes one of them
//
//   descriptor  A global access of sm_86, `desc[UR4][R4.64+0x4]`, reads its address from R4 and R5. It reads its
//               memory descriptor from the uniform pair UR4 and UR5.
//
//   plain       An access with no descriptor, `[R2.64]`, reads its address from R2 and R3.
//
//   word        An access with no `.64`, `[R6+0x10]`, reads its address from R6 alone.
//
//   bank        A read of the constant bank, `c[0x0][0x160]` or `c[0x0][R4+0x8]`, reads no general register.
//
//   exit        An EXIT with no guard ends the read, and an EXIT with a guard does not.
//
//   probe       The probe `LOP3.LUT P0, R5, R32, R7, RZ, 0x3c, !PT` prints its predicate before R5. Its Rd field gives
//               R5 alone, and the store after it reads its address from R5. The check reads the vendor's tables only
//               where the tables step pulled them.
//
//   uniform     The probe `ULDC.64 UR4, c[0x0][0x119]` writes UR4 and UR5 through its URd field. The store after it
//               reads its descriptor from UR4 and UR5. URZ is no write. An address reads from every register in its
//               bracket: `[RZ.X16+UR23+-0x1]` and `[UR23+-0x1]` read from UR23 alone, `[R2.64+UR4]` from R2, R3
//               and UR4.
//
//   hidden      The probe `ULDC.64 UR4, c[0x0][0x11a]` writes UR4 and UR5. The store after it prints as
//               `STG.E [R4.64], R7`, with bit 101 (e_desc) clear. Its Ra_URc field names UR4, but the store reads
//               no descriptor, as the vendor prints none. The compiler's `STG.E.64` with 36 in that field passes,
//               and `desc[UR36]` with bit 101 on refuses.
//
//   bounded     The question kernel loads its case through R2 and R3, and stores its record through R4 and R5. A
//               load at the probe through R2.64 passes where it stays inside the 32 bytes of the case. A store
//               through R4.64 passes where it stays inside the 16 bytes of the record. A load through R4, a store
//               through R2, another space, a negative offset, a place before the first load, or no sizes, refuses.
//
//   shared      The composed code loads the shared region's address from c[0x0][0x178] into R6 and R7 at the probe.
//               It adds the block's index times a step to it with IMAD.WIDE.U32. A store or a load through R6.64
//               passes where every block's address stays inside the shared bytes, at a multiple of its size. More
//               blocks, a smaller region, no region, no blocks, a step of 4 for 8 bytes, or another base, refuses.
//
//   composed    The cross reads each composed place past the probe. It refuses an access outside the region and a
//               control transfer. It refuses a write to a register that the code after the composed places reads an
//               address from. The refusal names the byte of that place.
//
//   other       IADD3 R11, -R8, R10, RZ gives one less the block's index, from R10 at 1. The store and the load
//               through the region plus R11 times 8 pass with 2 blocks and with 1. With 3 blocks R11 falls below 0
//               and the store refuses.
//
//     address_check
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe.h"
#include "../../../../../../../src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe/cubin_safe_internal.h"

#include "memoria_operor/memoria_operor.h"

// the source of the program itself, whose main has a name of its own here
#define program_main measuring_stick_query_main
#include "../../../../../../../src/cu/transpiler/vendor_bin_layouts/nvidia/measuring_stick_query.c"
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

// 1 where `set` holds the register `number`
static int check_holds(const MsqRegisters *set, unsigned int number)
{
    return (set->bits[number / 64u] & (1ULL << (number % 64u))) != 0ULL;
}

// the count of the registers that `set` holds
static unsigned int check_count(const MsqRegisters *set)
{
    unsigned int count = 0u;
    for (unsigned int number = 0u; number < MSQ_REGISTERS; number += 1u)
    {
        count += check_holds(set, number) ? 1u : 0u;
    }
    return count;
}

// the registers that the line `raw` reads an address from, into `set`, which the call clears first. The return is
// what msq_addresses_added returns
static int check_read(const char *raw, MsqRegisters *set)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = set, .bytes = EMBED_SIZEOF(*set), .val = 0);
    return msq_addresses_added(raw, set);
}

// The places 0 to 14 of the question kernel, each its two words in the order that the part reads them. Then the text
// of each as the vendor prints it. Place 4 is `@P0 EXIT`, and its text past the guard is `EXIT ;`
static const unsigned long long s_kernel_words[] = {
    0x0000000000047919ULL, 0x000e280000002500ULL, 0x0000000000037919ULL, 0x000e240000002100ULL, 0x0000000004047a24ULL,
    0x001fca00078e0203ULL, 0x00005c0004007a0cULL, 0x000fda0003f06070ULL, 0x000000000000094dULL, 0x000fea0003800000ULL,
    0x0000002000037802ULL, 0x000fe20000000f00ULL, 0x0000460000047ab9ULL, 0x000fc80000000a00ULL, 0x0000580004027625ULL,
    0x000fca00078e0003ULL, 0x0000000402007981ULL, 0x000ea8000c1e9900ULL, 0x0000040402077981ULL, 0x000ea2000c1e9900ULL,
    0x0000001000057802ULL, 0x000fca0000000f00ULL, 0x00005a0004047625ULL, 0x000fca00078e0005ULL, 0x000004ff04007986ULL,
    0x000fe8000c101904ULL, 0x000008ff04007986ULL, 0x000fe8000c101904ULL, 0x00000cff04007986ULL, 0x000fe2000c101904ULL};

static const char *const s_kernel_text[] = {"S2R R4, SR_CTAID.X ;",
                                            "S2R R3, SR_TID.X ;",
                                            "IMAD R4, R4, c[0x0][0x0], R3 ;",
                                            "ISETP.GE.U32.AND P0, PT, R4, c[0x0][0x170], PT ;",
                                            "EXIT ;",
                                            "MOV R3, 0x20 ;",
                                            "ULDC.64 UR4, c[0x0][0x118] ;",
                                            "IMAD.WIDE.U32 R2, R4, R3, c[0x0][0x160] ;",
                                            "LDG.E.CONSTANT R0, [R2.64] ;",
                                            "LDG.E.CONSTANT R7, [R2.64+0x4] ;",
                                            "MOV R5, 0x10 ;",
                                            "IMAD.WIDE.U32 R4, R4, R5, c[0x0][0x168] ;",
                                            "STG.E [R4.64+0x4], RZ ;",
                                            "STG.E [R4.64+0x8], RZ ;",
                                            "STG.E [R4.64+0xc], RZ ;"};

// the places of the kernel that the check reads
#define CHECK_KERNEL_PLACES (EMBED_SIZEOF(s_kernel_text) / EMBED_SIZEOF(s_kernel_text[0]))

// 1 where the cross reads the probe `body`, encoded `low` and `high`, inside its bound at the place `place` of the
// kernel. The question gives `case_bytes` and `record_bytes`, and the listing is the kernel's places before `place`
static int check_bounded(const char *body, unsigned long long low, unsigned long long high, unsigned long long place,
                         unsigned long long case_bytes, unsigned long long record_bytes)
{
    static MsqLine s_lines[CHECK_KERNEL_PLACES];
    for (embed_word at = 0u; at < CHECK_KERNEL_PLACES; at += 1u)
    {
        s_lines[at].offset = (unsigned long long)at * 16ULL;
        s_lines[at].raw = (at == 4u) ? "@P0 EXIT ;" : s_kernel_text[at];
        s_lines[at].body = s_kernel_text[at];
    }
    const MsqListing listing = {s_lines, CHECK_KERNEL_PLACES, CHECK_KERNEL_PLACES, EMBED_NULL};
    MsqQuestion question;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &question, .bytes = EMBED_SIZEOF(question), .val = 0);
    question.code.bytes = (const unsigned char *)s_kernel_words;
    question.code.size = EMBED_SIZEOF(s_kernel_words);
    question.place = place;
    question.placed = 1;
    question.case_bytes = case_bytes;
    question.record_bytes = record_bytes;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = question.word, .src = &low, .bytes = 8u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = question.word + 8u, .src = &high, .bytes = 8u);
    return msq_access_bounded(cubin_safe_tables(), &question, &listing, body, place * 16ULL, body);
}

// the places of the composed code after the kernel, from the probe on
#define CHECK_COMPOSED_PLACES 6u

// The composed code of the shared checks. The probe at place 15 loads the shared region's address into R6 and R7. The
// code then reads the block's index into R8 and the step into R9. It puts R6 and R7 at the region plus the index times
// the step. Last are a store and a load through R6.64. Each is its two words, then its text as the vendor prints it
static unsigned long long s_composed_words[CHECK_COMPOSED_PLACES * 2u] = {
    0x00005e00ff067b82ULL, 0x000fc00000000a00ULL, 0x0000000000087919ULL, 0x000e280000002500ULL,
    0x0000000800097802ULL, 0x000fe20000000f00ULL, 0x0000000908067225ULL, 0x001fc800078e0006ULL,
    0x0000000206007986ULL, 0x000fe2000c101b24ULL, 0x0000040602027981ULL, 0x000ea8000c1e1900ULL};

static const char *s_composed_text[CHECK_COMPOSED_PLACES] = {
    "LDC.64 R6, c[0x0][0x178] ;",           "S2R R8, SR_CTAID.X ;",   "MOV R9, 0x8 ;",
    "IMAD.WIDE.U32 R6, R8, R9, R6.reuse ;", "STG.E.64 [R6.64], R2 ;", "LDG.E R2, [R6.64+0x4] ;"};

// The composed code of the other block's checks. As in the shared checks, the probe loads the region's address into R6
// and R7, R8 holds the block's index and R9 the step. Then R10 holds 1 and R11 one less the index, which IADD3 adds
// from -R8. R6 and R7 go to the region plus R11 times the step, the word of the other block. Last are a store and a
// load through R6.64
#define CHECK_OTHER_PLACES 8u

static const unsigned long long s_other_words[CHECK_OTHER_PLACES * 2u] = {
    0x00005e00ff067b82ULL, 0x000fc00000000a00ULL, 0x0000000000087919ULL, 0x000e280000002500ULL,
    0x0000000800097802ULL, 0x000fe20000000f00ULL, 0x00000001000a7802ULL, 0x000fe20000000f00ULL,
    0x0000000a080b7210ULL, 0x004fca0007ffe1ffULL, 0x000000090b067225ULL, 0x001fc800078e0006ULL,
    0x0000000206007986ULL, 0x000fe2000c101b24ULL, 0x0000040602027981ULL, 0x000ea8000c1e1900ULL};

static const char *const s_other_text[CHECK_OTHER_PLACES] = {"LDC.64 R6, c[0x0][0x178] ;",
                                                             "S2R R8, SR_CTAID.X ;",
                                                             "MOV R9, 0x8 ;",
                                                             "MOV R10, 0x1 ;",
                                                             "IADD3 R11, -R8, R10, RZ ;",
                                                             "IMAD.WIDE.U32 R6, R11, R9, R6.reuse ;",
                                                             "STG.E.64 [R6.64], R2 ;",
                                                             "LDG.E R2, [R6.64+0x4] ;"};

// the most composed places of a check's question
#define CHECK_COMPOSED_MOST CHECK_OTHER_PLACES

// The question of the shared checks into `question`, and its listing into `listing`. The composed code is the `places`
// places of `words` and `text`. The question gives `shared_bytes` and `blocks`, with 32 threads, and `composed` places
// from the probe on. The listing prints a NOP at the probe, as the frame of the cross does, and the cross reads the
// probe from the question
static void check_composed_question(const unsigned long long *words, const char *const *text, unsigned int places,
                                    unsigned long long shared_bytes, unsigned int blocks, unsigned int composed,
                                    MsqQuestion *question, MsqListing *listing)
{
    static MsqLine s_lines[CHECK_KERNEL_PLACES + CHECK_COMPOSED_MOST];
    static unsigned long long s_code[(CHECK_KERNEL_PLACES + CHECK_COMPOSED_MOST) * 2u];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_code, .src = s_kernel_words, .bytes = EMBED_SIZEOF(s_kernel_words));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_code[CHECK_KERNEL_PLACES * 2u], .src = words,
               .bytes = (embed_word)places * 16u);
    for (embed_word at = 0u; at < (CHECK_KERNEL_PLACES + places); at += 1u)
    {
        const char *const line = (at < CHECK_KERNEL_PLACES)    ? s_kernel_text[at]
                                 : (at == CHECK_KERNEL_PLACES) ? "NOP ;"
                                                               : text[at - CHECK_KERNEL_PLACES];
        s_lines[at].offset = (unsigned long long)at * 16ULL;
        s_lines[at].raw = (at == 4u) ? "@P0 EXIT ;" : line;
        s_lines[at].body = line;
    }
    *listing = (MsqListing){s_lines, CHECK_KERNEL_PLACES + places, CHECK_KERNEL_PLACES + places, EMBED_NULL};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = question, .bytes = EMBED_SIZEOF(*question), .val = 0);
    question->code.bytes = (const unsigned char *)s_code;
    question->code.size = (CHECK_KERNEL_PLACES + places) * 16ULL;
    question->place = CHECK_KERNEL_PLACES;
    question->placed = 1;
    question->case_bytes = 32ULL;
    question->record_bytes = 16ULL;
    question->shared_bytes = shared_bytes;
    question->threads = 32u;
    question->blocks = blocks;
    question->composed_places = composed;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = question->word, .src = words, .bytes = 16u);
}

// the question of the shared checks, over the composed code of s_composed_words
static void check_shared_question(unsigned long long shared_bytes, unsigned int blocks, unsigned int composed,
                                  MsqQuestion *question, MsqListing *listing)
{
    check_composed_question(s_composed_words, s_composed_text, CHECK_COMPOSED_PLACES, shared_bytes, blocks, composed,
                            question, listing);
}

// 1 where the cross reads the composed place `place`, an access, inside the shared region of a question that gives
// `shared_bytes` and `blocks`
static int check_shared(unsigned int place, unsigned long long shared_bytes, unsigned int blocks)
{
    MsqQuestion question;
    MsqListing listing;
    check_shared_question(shared_bytes, blocks, CHECK_COMPOSED_PLACES, &question, &listing);
    const unsigned int line = CHECK_KERNEL_PLACES + place;
    return msq_access_bounded(cubin_safe_tables(), &question, &listing, s_composed_text[0],
                              (unsigned long long)line * 16ULL, listing.lines[line].body);
}

// 1 where the cross reads the composed place `place` of the other block's code, an access, inside the 16 shared bytes
// of a question of `blocks`
static int check_other(unsigned int place, unsigned int blocks)
{
    MsqQuestion question;
    MsqListing listing;
    check_composed_question(s_other_words, s_other_text, CHECK_OTHER_PLACES, 16ULL, blocks, CHECK_OTHER_PLACES,
                            &question, &listing);
    const unsigned int line = CHECK_KERNEL_PLACES + place;
    return msq_access_bounded(cubin_safe_tables(), &question, &listing, s_other_text[0],
                              (unsigned long long)line * 16ULL, listing.lines[line].body);
}

// The byte of the composed place that the cross refuses in a question of `blocks` and `composed` places, with 16 shared
// bytes. The return is 0 where every composed place passes. The reason goes into `why` of `room` bytes
static unsigned long long check_composed(unsigned int blocks, unsigned int composed, char *why, embed_word room)
{
    MsqQuestion question;
    MsqListing listing;
    check_shared_question(16ULL, blocks, composed, &question, &listing);
    unsigned long long refused_at = 0ULL;
    msq_composed_read(cubin_safe_tables(), &question, &listing, s_composed_text[0], why, room, &refused_at);
    return refused_at;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    MsqRegisters set;
    (void)check_read("STG.E desc[UR4][R4.64+0x4], R7 ;", &set);
    check_that(check_holds(&set, 4u) && check_holds(&set, 5u) && check_holds(&set, MSQ_UNIFORM_FIRST + 4u) &&
                   check_holds(&set, MSQ_UNIFORM_FIRST + 5u) && (check_count(&set) == 4u),
               "descriptor: desc[UR4][R4.64+0x4] reads its address from R4 and R5, its descriptor from UR4 and UR5");
    (void)check_read("LDG.E.CONSTANT R7, desc[UR4][R2.64+0x4] ;", &set);
    check_that(check_holds(&set, 2u) && check_holds(&set, 3u) && check_holds(&set, MSQ_UNIFORM_FIRST + 4u) &&
                   check_holds(&set, MSQ_UNIFORM_FIRST + 5u) && (check_count(&set) == 4u),
               "descriptor: a load through desc[UR4][R2.64+0x4] reads its address from R2 and R3, its descriptor "
               "from UR4 and UR5");
    (void)check_read("LDL R142, desc[URZ][R0+-0x12] ;", &set);
    check_that(check_holds(&set, 0u) && (check_count(&set) == 1u),
               "descriptor: desc[URZ][R0+-0x12] reads its address from R0 alone, URZ no register");
    (void)check_read("@P0 ATOMS RZ, [RZ.X16+UR23+-0x1], R0 ;", &set);
    check_that(check_holds(&set, MSQ_UNIFORM_FIRST + 23u) && (check_count(&set) == 1u),
               "uniform: [RZ.X16+UR23+-0x1] reads its address from UR23 alone, RZ no register");
    (void)check_read("@P0 ATOMS RZ, [UR23+-0x1], R0 ;", &set);
    check_that(check_holds(&set, MSQ_UNIFORM_FIRST + 23u) && (check_count(&set) == 1u),
               "uniform: [UR23+-0x1] reads its address from UR23 alone");
    (void)check_read("LDG.E R0, [R2.64+UR4] ;", &set);
    check_that(check_holds(&set, 2u) && check_holds(&set, 3u) && check_holds(&set, MSQ_UNIFORM_FIRST + 4u) &&
                   (check_count(&set) == 3u),
               "every register: [R2.64+UR4] reads its address from R2, R3 and UR4");
    (void)check_read("STG.E [R2.64], R7 ;", &set);
    check_that(check_holds(&set, 2u) && check_holds(&set, 3u) && (check_count(&set) == 2u),
               "plain: [R2.64] reads its address from R2 and R3 alone");
    (void)check_read("STS [R6+0x10], R7 ;", &set);
    check_that(check_holds(&set, 6u) && (check_count(&set) == 1u), "word: [R6+0x10] reads its address from R6 alone");
    (void)check_read("IMAD R4, R4, c[0x0][0x160], R3 ;", &set);
    check_that(check_count(&set) == 0u, "bank: c[0x0][0x160] reads no address from a general register");
    (void)check_read("LDC R2, c[0x0][R4+0x8] ;", &set);
    check_that(check_count(&set) == 0u, "bank: c[0x0][R4+0x8] reads no address from a general register");
    check_that(check_read("EXIT ;", &set) == 1, "exit: an EXIT with no guard ends the read");
    check_that(check_read("@P0 EXIT ;", &set) == 0, "exit: an EXIT with a guard does not end the read");
    if (cubin_safe_tables_read("sm_86"))
    {
        MsqRegisters written;
        msq_registers_encoded(cubin_safe_tables(), 0x0000000700057212ULL, 0x03fff60007803cffULL,
                              "LOP3.LUT P0, R5, R32, R7, RZ, 0x3c, !PT", &written);
        (void)check_read("STG.E desc[UR4][R4.64+0x202020], R7 ;", &set);
        check_that(check_holds(&written, 5u) && (check_count(&written) == 1u) && check_holds(&set, 5u),
                   "probe: the probe writes R5 alone, and the store after it reads its address from R5");
        msq_registers_encoded(cubin_safe_tables(), 0x0000464000047ab9ULL, 0x03ffde0000000a00ULL,
                              "ULDC.64 UR4, c[0x0][0x119]", &written);
        (void)check_read("STG.E desc[UR4][R4.64+0x202020], R7 ;", &set);
        check_that(check_holds(&written, MSQ_UNIFORM_FIRST + 4u) && check_holds(&written, MSQ_UNIFORM_FIRST + 5u) &&
                       (check_count(&written) == 2u) && check_holds(&set, MSQ_UNIFORM_FIRST + 4u),
                   "uniform: the probe writes UR4 and UR5, and the store after it reads its descriptor from UR4");
        msq_registers_encoded(cubin_safe_tables(), 0x0000468000047ab9ULL, 0x03ffde0000000a00ULL,
                              "ULDC.64 UR4, c[0x0][0x11a]", &written);
        // the tail of the stick kernel: an IMAD that reads no memory, and the store `STG.E [R4.64], R7` with bit 101
        // clear. The words are in the order that the part reads them
        const unsigned long long tail[] = {0x0000000004047a24ULL, 0x03ffca00078e0203ULL, 0x0000000704007986ULL,
                                           0x03ffe2000c101904ULL};
        const MsqBytes piece = {(const unsigned char *)tail, EMBED_SIZEOF(tail)};
        (void)check_read("STG.E [R4.64], R7 ;", &set);
        msq_descriptors_encoded(cubin_safe_tables(), &piece, &set);
        check_that(check_holds(&written, MSQ_UNIFORM_FIRST + 4u) && check_holds(&set, 4u) && check_holds(&set, 5u) &&
                       (check_count(&set) == 2u),
                   "hidden: `STG.E [R4.64], R7` has bit 101 off, so it reads no descriptor and adds R4 and R5 alone");
        const unsigned long long probe = CHECK_KERNEL_PLACES;
        check_that(check_bounded("LDG.E.64 R6, [R2.64+0x8] ;", 0x0000080402067981ULL, 0x000fe2000c1e1b00ULL, probe,
                                 32ULL, 16ULL) == 1,
                   "bounded: `LDG.E.64 R6, [R2.64+0x8]` reads bytes 8 to 15 of the 32 of its case");
        check_that(
            check_bounded("LDG.E.CONSTANT R0, [R2.64] ;", 0x0000000402007981ULL, 0x03ffde000c1e9900ULL, probe, 32ULL,
                          16ULL) == 1,
            "bounded: `LDG.E.CONSTANT R0, [R2.64]` with the kernel's descriptor UR4 reads the first word of its case");
        check_that(check_bounded("STG.E.64 desc[UR36][R4.64+0x8], R6 ;", 0x0000080604007986ULL, 0x000fe2200c101b24ULL,
                                 probe, 32ULL, 16ULL) == 0,
                   "bounded: `STG.E.64 desc[UR36][R4.64+0x8], R6` reads a descriptor that no code before it sets");
        check_that(check_bounded("LDG.E.64 R6, [R2.64+0x20] ;", 0x0000200402067981ULL, 0x000fe2000c1e1b00ULL, probe,
                                 32ULL, 16ULL) == 0,
                   "bounded: `LDG.E.64 R6, [R2.64+0x20]` reads past the 32 bytes of its case");
        check_that(check_bounded("STG.E.64 [R4.64+0x8], R6 ;", 0x0000080604007986ULL, 0x000fe2000c101b04ULL, probe,
                                 32ULL, 16ULL) == 1,
                   "bounded: `STG.E.64 [R4.64+0x8], R6` writes bytes 8 to 15 of the 16 of its record");
        check_that(check_bounded("STG.E.64 [R4.64+0x8], R6 ;", 0x0000080604007986ULL, 0x000fe2000c101b24ULL, probe,
                                 32ULL, 16ULL) == 1,
                   "bounded: the compiler's `STG.E.64` with 0x24 in Ra_URc and bit 101 off reads no descriptor");
        check_that(check_bounded("STG.E.64 [R4.64+0xc], R6 ;", 0x00000c0604007986ULL, 0x000fe2000c101b04ULL, probe,
                                 32ULL, 16ULL) == 0,
                   "bounded: `STG.E.64 [R4.64+0xc], R6` writes past the 16 bytes of its record");
        check_that(check_bounded("STG.E.64 [R4.64+0x4], R6 ;", 0x0000040604007986ULL, 0x03fff6000c101b24ULL, probe,
                                 32ULL, 16ULL) == 0,
                   "bounded: `STG.E.64 [R4.64+0x4], R6` writes 8 bytes at an offset that is no multiple of 8");
        check_that(check_bounded("LDG.E R6, [R4.64] ;", 0x0000000404067981ULL, 0x000fe2000c1e1900ULL, probe, 32ULL,
                                 16ULL) == 0,
                   "bounded: no load before the probe reads through R4, so `LDG.E R6, [R4.64]` refuses");
        check_that(check_bounded("STG.E [R2.64], R6 ;", 0x0000000602007986ULL, 0x000fe2000c101904ULL, probe, 32ULL,
                                 16ULL) == 0,
                   "bounded: no store before the probe writes through R2, so `STG.E [R2.64], R6` refuses");
        check_that(
            check_bounded("LDS R6, [R2+0x8] ;", 0x0000080402067981ULL, 0x000fe2000c1e1b00ULL, probe, 32ULL, 16ULL) == 0,
            "bounded: a shared load through R2 refuses, as the loads before it read global memory");
        check_that(check_bounded("LDG.E R6, [R2.64+-0x4] ;", 0xfffffc0402067981ULL, 0x000fe2000c1e1900ULL, probe, 32ULL,
                                 16ULL) == 0,
                   "bounded: `LDG.E R6, [R2.64+-0x4]` reads before its case");
        check_that(check_bounded("LDG.E.64 R6, [R2.64+0x8] ;", 0x0000080402067981ULL, 0x000fe2000c1e1b00ULL, 8ULL,
                                 32ULL, 16ULL) == 0,
                   "bounded: at place 8, no load before the probe reads through R2");
        check_that(check_bounded("LDG.E.64 R6, [R2.64+0x8] ;", 0x0000080402067981ULL, 0x000fe2000c1e1b00ULL, probe,
                                 0ULL, 0ULL) == 0,
                   "bounded: a question that gives no sizes refuses every access");
        check_that(check_shared(4u, 16ULL, 2u) == 1,
                   "shared: a store of 8 bytes at the region plus the block's index times 8 stays in 16 bytes");
        check_that(check_shared(4u, 16ULL, 3u) == 0,
                   "shared: with 3 blocks the store at the region plus 16 passes the 16 bytes");
        check_that(check_shared(5u, 16ULL, 2u) == 1,
                   "shared: a load of 4 bytes at 4 past the block's step ends at the 16 bytes of the region");
        check_that(check_shared(5u, 12ULL, 2u) == 0, "shared: the same load passes a region of 12 bytes");
        check_that(check_shared(4u, 0ULL, 2u) == 0, "shared: a question with no region refuses the store");
        check_that(check_shared(4u, 16ULL, 0u) == 0, "shared: a question with no blocks gives the index no bound");
        s_composed_words[4] = 0x0000000400097802ULL;
        s_composed_text[2] = "MOV R9, 0x4 ;";
        check_that(check_shared(4u, 16ULL, 2u) == 0,
                   "shared: a step of 4 puts the store of 8 bytes at an offset that is no multiple of 8");
        check_that(check_shared(5u, 16ULL, 2u) == 1, "shared: a step of 4 keeps the load of 4 bytes whole");
        s_composed_words[4] = 0x0000000800097802ULL;
        s_composed_text[2] = "MOV R9, 0x8 ;";
        s_composed_words[0] = 0x00005c00ff067b82ULL;
        s_composed_text[0] = "LDC.64 R6, c[0x0][0x170] ;";
        check_that(check_shared(4u, 16ULL, 2u) == 0,
                   "shared: R6 and R7 from c[0x0][0x170], the count, are no address of the region");
        s_composed_words[0] = 0x00005e00ff067b82ULL;
        s_composed_text[0] = "LDC.64 R6, c[0x0][0x178] ;";
        s_composed_text[3] = "IMAD.WIDE.U32 R6, R8, R9, R4 ;";
        check_that(check_shared(4u, 16ULL, 2u) == 0,
                   "shared: an IMAD.WIDE.U32 that adds R4 and R5, the record's address, is no address of the region");
        s_composed_text[3] = "IMAD.WIDE.U32 R6, R8, R9, R6.reuse ;";
        char why[256] = "";
        check_that((check_composed(2u, CHECK_COMPOSED_PLACES, why, EMBED_SIZEOF(why)) == 0ULL) && (why[0] == '\0'),
                   "composed: with 2 blocks every composed place passes");
        check_that(
            (check_composed(3u, CHECK_COMPOSED_PLACES, why, EMBED_SIZEOF(why)) == (CHECK_KERNEL_PLACES + 4u) * 16ULL) &&
                (why[0] != '\0'),
            "composed: with 3 blocks the cross refuses the store, the first access past the region");
        s_composed_text[2] = "BRA 0x0 ;";
        check_that(check_composed(2u, CHECK_COMPOSED_PLACES, why, EMBED_SIZEOF(why)) ==
                       (CHECK_KERNEL_PLACES + 2u) * 16ULL,
                   "composed: the cross refuses a control transfer among the composed places");
        s_composed_text[2] = "MOV R9, 0x8 ;";
        check_that(check_composed(2u, CHECK_COMPOSED_PLACES - 1u, why, EMBED_SIZEOF(why)) ==
                       (CHECK_KERNEL_PLACES + 3u) * 16ULL,
                   "composed: with the load after the composed places, the IMAD that writes R6 and R7 refuses");
        check_that(check_other(6u, 2u) == 1,
                   "other: a store of 8 bytes at the region plus one less the block's index times 8 stays in 16 bytes");
        check_that(check_other(7u, 2u) == 1, "other: a load of 4 bytes at 4 past the other block's word stays inside");
        check_that(check_other(6u, 3u) == 0,
                   "other: with 3 blocks one less the index of block 2 is below 0, and the store refuses");
        check_that(check_other(6u, 1u) == 1, "other: with 1 block one less the index is 1, and the store passes");
    }
    else
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the tables step has not pulled the vendor's sm_86 tables: the probe checks do "
                                   "not run\n");
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "address_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed\n");
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
