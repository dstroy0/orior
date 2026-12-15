// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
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
//   bank       The rule blocks a read of a bank other than 0, whatever its offset.
//
//   unknown    A bank size of 0 is unknown, and the rule then checks only the bank.
//
//   none       An encoding of a class with no constant operand, or of no class, passes.
//
//     constant_check
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe.h"
#include "../../../../../../../src/cu/transpiler/vendor_bin_layouts/nvidia/tables/read.h"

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
    TablesSet set = {NULL, 0u, 0u, NULL, 0u, NULL, 0u, {0}, NULL, 0u, NULL, 0u, NULL, 0u};
    check_that(tables_set_read(&set, (const unsigned char *)s_text, sizeof(s_text) - 1u) && (set.count == 3u),
               "the three classes read");
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    constant_move(&set, 0ULL, 0ULL, &low, &high);
    check_that(low == 0x0000000000077a02ULL, "inside: the move of c[0x0][0x0] encodes as the part's does");
    check_that(!cubin_constant_out_of_bank(&set, low, high, 0x160ULL), "inside: c[0x0][0x0] passes a bank of 0x160");
    constant_move(&set, 0ULL, 0x57ULL, &low, &high);
    check_that(!cubin_constant_out_of_bank(&set, low, high, 0x160ULL), "past: the bank's last word, 0x15c, passes");
    constant_move(&set, 0ULL, 0x58ULL, &low, &high);
    check_that(cubin_constant_out_of_bank(&set, low, high, 0x160ULL), "past: the word at 0x160 is blocked");
    constant_move(&set, 0ULL, 0x2000ULL, &low, &high);
    check_that(cubin_constant_out_of_bank(&set, low, high, 0x160ULL), "past: a word far past the bank is blocked");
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
        VerbaLinea buffer_line = mmgr_line_over(encoded, sizeof(encoded));
        mmgr_line_put(&buffer_line, "bytes: the load of c[0x0][0x118] encodes as the vendor's does, not ");
        mmgr_line_hex(&buffer_line, low, 16u);
        (void)mmgr_line_finish(&buffer_line);
    }
    check_that(low == 0x0000460000047ab9ULL, encoded);
    check_that(!cubin_constant_out_of_bank(&set, low, high, 0x160ULL), "bytes: c[0x0][0x118] passes a bank of 0x160");
    check_that(high == 0x0000000000000a00ULL, "bytes: the size operand's field contains 5, the vendor's 64");
    check_that(!cubin_constant_out_of_bank(&set, low, high, 0x120ULL),
               "bytes: and a bank of 0x120, where its eight bytes end, the size operand reading 64");
    check_that(cubin_constant_out_of_bank(&set, low, high, 0x11cULL),
               "bytes: a bank of 0x11c blocks the eight-byte read");
    constant_move(&set, 3ULL, 0ULL, &low, &high);
    check_that(cubin_constant_out_of_bank(&set, low, high, 0x160ULL), "bank: bank 3 is blocked");
    constant_move(&set, 0ULL, 0x2000ULL, &low, &high);
    check_that(!cubin_constant_out_of_bank(&set, low, high, 0ULL), "unknown: a bank of unknown size blocks no offset");
    constant_move(&set, 1ULL, 0ULL, &low, &high);
    check_that(cubin_constant_out_of_bank(&set, low, high, 0ULL), "unknown: and blocks a bank other than 0 still");
    low = 0ULL;
    high = 0ULL;
    tables_field_write(tables_field_named(&set.class_[1], "opcode"), &low, &high, 0x802ULL);
    tables_field_write(tables_field_named(&set.class_[1], "Ra_offset"), &low, &high, 0xffffffffULL);
    check_that(!cubin_constant_out_of_bank(&set, low, high, 0x160ULL), "none: a move of an immediate passes");
    low = 0ULL;
    high = 0ULL;
    tables_field_write(tables_field_named(&set.class_[1], "opcode"), &low, &high, 0x7ffULL);
    check_that(!cubin_constant_out_of_bank(&set, low, high, 0x160ULL), "none: an encoding of no class passes");
    tables_set_freed(&set);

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
