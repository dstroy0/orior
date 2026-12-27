// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// constant_check.c: rule 13, a read of the constant bank checked before the part, read through the vendor's own
// instruction set
//
//   inside     A read of bank 0 whose word ends inside the bank passes.
//
//   past       The rule blocks a read whose word ends past the size of the bank. The last word of the bank passes.
//
//   bytes      A sixteen-bit offset field contains the byte offset itself. The operand is 17 bits with its sign, and
//              the field contains the upper bits. The bits below the field scale the value: two for a field of
//              fourteen, and none for a field of sixteen.
//
//   aligned    The rule blocks a read whose byte offset is no multiple of its size. The part faults on it with a
//              misaligned address. The eight-byte read at 0x118 and 0x120 passes, and the rule blocks it at 0x119,
//              0x11a and 0x11c.
//
//   bank       The rule blocks a read of a bank other than 0, whatever its offset.
//
//   unknown    A bank size of 0 is unknown, and the rule then checks only the bank.
//
//   none       An encoding of a class with no constant operand, or of no class, passes.
//
//   stall      The longest stall that a class reads (rule 2 and the safety word). With no tables, and for an encoding
//              of no class, it is the longest of all. A class that reads every stall gives the longest. With the
//              vendor's sm_86 tables, a shift whose opex table reads stalls 1 to 11 gives 11. Clear its bit 109, and
//              the table reads 15. The check reads the vendor's tables only where the tables step pulled them.
//
//   mnemonic   The name of the class that an encoding belongs to, as the vendor's tables give it (the safety word).
//              The safety word reads the schedule of the probe's operation by this name. With the vendor's sm_86
//              tables, `LDG.E.64 R6, [R2.64+0x8]` gives LDG, and `STG.E.64 [R4.64], R6` gives STG. An encoding of no
//              class gives none, and no tables give none.
//
//   values     tables_values_legal gives the stalls that tables_encoding_judged reads legal, one judgment for each
//              stall. The check holds the two equal over the encodings of the known answers of the vendor's sm_86
//              tables, with the yield bit set and clear. It prints the time of each.
//
//     constant_check
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe.h"
#include "../../../../../../../src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe/cubin_safe_internal.h"
#include "../../../../../../../src/cu/transpiler/vendor_bin_layouts/nvidia/tables/read.h"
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

// a move off the constant bank and a move of an immediate, as the vendor's text gives them for the part
static const char s_text[] =
    "CLASS \"mov__RC\"\n"
    "FORMAT PREDICATE @[!]Predicate(PT):Pg Opcode\n"
    "Register:Rd\n"
    "','C:Sb[UImm(5/0*):Sb_bank]*[SImm(17)*:Sb_addr]\n"
    "$( { '?' USCHED_INFO(\"DRAIN\"):usched_info } )$;\n"
    "OPCODES\n"
    "        MOV =  0b101000000010;\n"
    "ENCODING\n"
    "BITS_13_91_91_11_0_opcode=Opcode;\n"
    "BITS_3_14_12_Pg = Pg;\n"
    "BITS_8_23_16_Rd=Rd;\n"
    "BITS_5_58_54_Sc_bank,BITS_14_53_40_Sc_addr=ConstBankAddress2(Sb_bank,Sb_addr);\n"
    "\n"
    "CLASS \"mov__RI\"\n"
    "FORMAT PREDICATE @[!]Predicate(PT):Pg Opcode\n"
    "Register:Rd\n"
    "','UImm(32)*:Sb;\n"
    "OPCODES\n"
    "        MOV =  0b100000000010;\n"
    "ENCODING\n"
    "BITS_13_91_91_11_0_opcode=Opcode;\n"
    "BITS_8_23_16_Rd=Rd;\n"
    "BITS_32_63_32_Ra_offset=Sb;\n"
    "\n"
    "CLASS \"uldc_const__RCR\"\n"
    "FORMAT PREDICATE @[!]UniformPredicate(UPT):UPg Opcode /SZ_U8_S8_U16_S16_32_64(\"32\"):sz\n"
    "UniformRegister:URd\n"
    "','C:Sa[UImm(5/0*):Sa_bank]*   [SImm(17)*:Sa_addr];\n"
    "OPCODES\n"
    "        ULDC =  0b101010111001;\n"
    "ENCODING\n"
    "BITS_13_91_91_11_0_opcode=Opcode;\n"
    "BITS_3_14_12_UPg=UPg;\n"
    "BITS_6_21_16_URd=URd;\n"
    "BITS_3_75_73_sz=sz;\n"
    "BITS_5_58_54_Sc_bank,BITS_16_53_38_Ra_offset=ConstBankAddress2(Sa_bank,Sa_addr);\n"
    "\n";

// The stalls that the encoding `low` and `high` reads legal, one bit each, by one judgment for each stall
static unsigned long long stalls_judged(const TablesSet *set, unsigned long long low, unsigned long long high)
{
    const unsigned long long stall_bits = 0xfULL << CUBIN_STALL_SHIFT;
    unsigned long long legal = 0ULL;
    for (unsigned int stall = 0u; stall <= SASS_STALL_MAX_LEN; stall += 1u)
    {
        TablesJudgment judgment;
        tables_encoding_judged(set, low, (high & ~stall_bits) | ((unsigned long long)stall << CUBIN_STALL_SHIFT),
                               TABLES_PRINT_RULES, &judgment);
        legal |= ((judgment.class_ != EMBED_NULL) && ((judgment.broken & TABLES_PRINT_RULES) == 0u)) ? (1ULL << stall)
                                                                                                     : 0ULL;
    }
    return legal;
}

// The four encodings of the known answers of each class of `set`, the legal and the illegal, its yield bit set and
// clear. The call holds tables_values_legal over the stall bits to stalls_judged for each, and prints the time of each
static void stalls_held(const TablesSet *set)
{
    unsigned int encodings = 0u;
    unsigned int differ = 0u;
    unsigned long long judged_microseconds = 0ULL;
    unsigned long long legal_microseconds = 0ULL;
    for (unsigned int known = 0u; known < (set->count * 4u); known += 1u)
    {
        unsigned long long low = 0ULL;
        unsigned long long high = 0ULL;
        if (tables_known_answer_encoded(set, known / 4u, known % 4u, &low, &high) == 0)
        {
            continue;
        }
        for (unsigned int yield = 0u; yield < 2u; yield += 1u)
        {
            const unsigned long long yield_bit = 1ULL << (SASS_YIELD_FIRST - 64u);
            const unsigned long long yielded = (yield != 0u) ? (high | yield_bit) : (high & ~yield_bit);
            const unsigned long long judged_began = platform_epoch_microseconds();
            const unsigned long long judged = stalls_judged(set, low, yielded);
            const unsigned long long legal_began = platform_epoch_microseconds();
            const unsigned long long legal =
                tables_values_legal(set, low, yielded, SASS_STALL_FIRST, 4u, TABLES_PRINT_RULES);
            const unsigned long long legal_ended = platform_epoch_microseconds();
            judged_microseconds += legal_began - judged_began;
            legal_microseconds += legal_ended - legal_began;
            encodings += 1u;
            differ += (judged != legal) ? 1u : 0u;
        }
    }
    check_that(encodings > 1000u, "values: the known answers of the classes of sm_86 encode");
    check_that(differ == 0u, "values: tables_values_legal reads each stall legal as tables_encoding_judged does");
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  values: ");
    mmgr_line_decimal(output_line, encodings, 1u);
    mmgr_line_put(output_line, " encodings, ");
    mmgr_line_decimal(output_line, differ, 1u);
    mmgr_line_put(output_line, " differ; sixteen judgments ");
    mmgr_line_decimal(output_line, judged_microseconds, 1u);
    mmgr_line_put(output_line, " us, the values read ");
    mmgr_line_decimal(output_line, legal_microseconds, 1u);
    mmgr_line_put(output_line, " us");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// a move off the constant bank: `MOV R7, c[<bank>][<words> * 4]`
static void constant_move(const TablesSet *set, unsigned long long bank, unsigned long long words,
                          unsigned long long *low, unsigned long long *high)
{
    const TablesClass *const class_ = &set->class_[0];
    *low = 0ULL;
    *high = 0ULL;
    tables_field_write(tables_field_named(class_, "opcode"), low, high, 0xa02ULL);
    tables_field_write(tables_field_named(class_, "Pg"), low, high, 7ULL);
    tables_field_write(tables_field_named(class_, "Rd"), low, high, 7ULL);
    tables_field_write(tables_field_named(class_, "Sc_bank"), low, high, bank);
    tables_field_write(tables_field_named(class_, "Sc_addr"), low, high, words);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    TablesSet set = {EMBED_NULL, 0u, 0u,         EMBED_NULL, 0u,         EMBED_NULL, 0u,         {0},
                     EMBED_NULL, 0u, EMBED_NULL, 0u,         EMBED_NULL, 0u,         EMBED_NULL, 0u};
    check_that(tables_set_read(&set, (const unsigned char *)s_text, EMBED_SIZEOF(s_text) - 1u) && (set.count == 3u),
               "the three classes read");
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    constant_move(&set, 0ULL, 0ULL, &low, &high);
    check_that(low == 0x0000000000077a02ULL, "inside: the move of c[0x0][0x0] encodes as the part's does");
    check_that(!cubin_constant_unsafe(&set, low, high, 0x160ULL), "inside: c[0x0][0x0] passes a bank of 0x160");
    constant_move(&set, 0ULL, 0x57ULL, &low, &high);
    check_that(!cubin_constant_unsafe(&set, low, high, 0x160ULL), "past: the bank's last word, 0x15c, passes");
    constant_move(&set, 0ULL, 0x58ULL, &low, &high);
    check_that(cubin_constant_unsafe(&set, low, high, 0x160ULL), "past: the word at 0x160 is blocked");
    constant_move(&set, 0ULL, 0x2000ULL, &low, &high);
    check_that(cubin_constant_unsafe(&set, low, high, 0x160ULL), "past: a word far past the bank is blocked");
    // the uniform load of the memory descriptor the vendor's own kernels open with, `ULDC.64 UR4, c[0x0][0x118]`
    low = 0ULL;
    high = 0ULL;
    tables_field_write(tables_field_named(&set.class_[2], "opcode"), &low, &high, 0xab9ULL);
    tables_field_write(tables_field_named(&set.class_[2], "UPg"), &low, &high, 7ULL);
    tables_field_write(tables_field_named(&set.class_[2], "URd"), &low, &high, 4ULL);
    tables_field_write(tables_field_named(&set.class_[2], "Ra_offset"), &low, &high, 0x118ULL);
    tables_field_write(tables_field_named(&set.class_[2], "sz"), &low, &high, 5ULL);
    char encoded[96];
    {
        VerbaLinea buffer_line = mmgr_line_over(encoded, EMBED_SIZEOF(encoded));
        mmgr_line_put(&buffer_line, "bytes: the load of c[0x0][0x118] encodes as the vendor's does, not ");
        mmgr_line_hex(&buffer_line, low, 16u);
        (void)mmgr_line_finish(&buffer_line);
    }
    check_that(low == 0x0000460000047ab9ULL, encoded);
    check_that(!cubin_constant_unsafe(&set, low, high, 0x160ULL), "bytes: c[0x0][0x118] passes a bank of 0x160");
    check_that(high == 0x0000000000000a00ULL, "bytes: the size operand's field contains 5, the vendor's 64");
    check_that(!cubin_constant_unsafe(&set, low, high, 0x120ULL),
               "bytes: and a bank of 0x120, where its eight bytes end, the size operand reading 64");
    check_that(cubin_constant_unsafe(&set, low, high, 0x11cULL), "bytes: a bank of 0x11c blocks the eight-byte read");
    // the turns of the offset that the part faulted on, CUDA_ERROR_MISALIGNED_ADDRESS
    tables_field_write(tables_field_named(&set.class_[2], "Ra_offset"), &low, &high, 0x119ULL);
    check_that(low == 0x0000464000047ab9ULL, "aligned: the load of c[0x0][0x119] encodes as the turn that faulted");
    check_that(cubin_constant_unsafe(&set, low, high, 0x160ULL),
               "aligned: the eight-byte read at c[0x0][0x119] is blocked");
    tables_field_write(tables_field_named(&set.class_[2], "Ra_offset"), &low, &high, 0x11aULL);
    check_that(cubin_constant_unsafe(&set, low, high, 0x160ULL),
               "aligned: the eight-byte read at c[0x0][0x11a] is blocked");
    tables_field_write(tables_field_named(&set.class_[2], "Ra_offset"), &low, &high, 0x11cULL);
    check_that(cubin_constant_unsafe(&set, low, high, 0x160ULL),
               "aligned: the eight-byte read at c[0x0][0x11c] is blocked");
    tables_field_write(tables_field_named(&set.class_[2], "Ra_offset"), &low, &high, 0x120ULL);
    check_that(!cubin_constant_unsafe(&set, low, high, 0x160ULL),
               "aligned: the eight-byte read at c[0x0][0x120] passes");
    constant_move(&set, 3ULL, 0ULL, &low, &high);
    check_that(cubin_constant_unsafe(&set, low, high, 0x160ULL), "bank: bank 3 is blocked");
    constant_move(&set, 0ULL, 0x2000ULL, &low, &high);
    check_that(!cubin_constant_unsafe(&set, low, high, 0ULL), "unknown: a bank of unknown size blocks no offset");
    constant_move(&set, 1ULL, 0ULL, &low, &high);
    check_that(cubin_constant_unsafe(&set, low, high, 0ULL), "unknown: and blocks a bank other than 0 still");
    low = 0ULL;
    high = 0ULL;
    tables_field_write(tables_field_named(&set.class_[1], "opcode"), &low, &high, 0x802ULL);
    tables_field_write(tables_field_named(&set.class_[1], "Ra_offset"), &low, &high, 0xffffffffULL);
    check_that(!cubin_constant_unsafe(&set, low, high, 0x160ULL), "none: a move of an immediate passes");
    low = 0ULL;
    high = 0ULL;
    tables_field_write(tables_field_named(&set.class_[1], "opcode"), &low, &high, 0x7ffULL);
    check_that(!cubin_constant_unsafe(&set, low, high, 0x160ULL), "none: an encoding of no class passes");
    check_that(cubin_stall_longest(&set, low, high) == SASS_STALL_MAX_LEN,
               "stall: an encoding of no class gives the longest stall");
    check_that(cubin_stall_longest(EMBED_NULL, 0ULL, 0ULL) == SASS_STALL_MAX_LEN,
               "stall: no tables give the longest stall");
    check_that(cubin_class_mnemonic(&set, low, high) == EMBED_NULL, "mnemonic: an encoding of no class gives none");
    check_that(cubin_class_mnemonic(EMBED_NULL, 0ULL, 0ULL) == EMBED_NULL, "mnemonic: no tables give none");
    constant_move(&set, 0ULL, 0ULL, &low, &high);
    check_that(cubin_stall_longest(&set, low, high) == SASS_STALL_MAX_LEN,
               "stall: a class that reads every stall gives the longest");
    tables_set_freed(&set);
    // @P2 SHF.L.U32 R6, R6, R7.reuse, R3, as the teacher asks it, stall 2
    const unsigned long long shift_low = 0x0000000706062219ULL;
    const unsigned long long shift_high = 0x080fe40000000603ULL;
    if (cubin_safe_tables_read("sm_86"))
    {
        check_that(cubin_safe_stall_longest(shift_low, shift_high) == 11u,
                   "stall: the vendor's shf__RRR_RRR reads 11 as its longest stall with yield and reuse set");
        check_that(cubin_safe_stall_longest(shift_low, shift_high & ~(1ULL << (SASS_YIELD_FIRST - 64u))) ==
                       SASS_STALL_MAX_LEN,
                   "stall: and 15 with its bit 109 clear");
        const char *const load = cubin_safe_mnemonic(0x0000080402067981ULL, 0x000fe2000c1e1b00ULL);
        check_that((load != EMBED_NULL) &&
                       EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = load, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = "LDG", .ci = EMBED_FALSE),
                   "mnemonic: `LDG.E.64 R6, [R2.64+0x8]` belongs to a class the vendor names LDG");
        const char *const store = cubin_safe_mnemonic(0x0000000604007986ULL, 0x000fe2000c101b24ULL);
        check_that((store != EMBED_NULL) &&
                       EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = store, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = "STG", .ci = EMBED_FALSE),
                   "mnemonic: `STG.E.64 [R4.64], R6` belongs to a class the vendor names STG");
        stalls_held(cubin_safe_tables());
    }
    else
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the tables step has not pulled the vendor's sm_86 tables: their stall checks do "
                                   "not run");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "constant_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
