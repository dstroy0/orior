// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// seeds_check.c: the memory operands that the seed program reads off the text of the compiler's listing. Also the
// runs of a memory class that it learns from them. The words and texts are lines of the stick's own listing
//
//   operands    `LDG.E R5, [R6.64+0x8]` is a load through R6 at offset 8 into R5. `STG.E.64 [R2.64], R4` is a
//               store through R2 of R4. `LDL R4, [R1+-0x10]` has the offset -16, and a guard before the operation
//               reads as no operand. The reader reads no memory operand from a load from the constant bank. It reads
//               none from an operation that is no load or store, or from a bracket with a scale.
//
//   load        Six loads of the stick give their address from bit 24, their offset from bit 40, and the register
//               they load into from bit 16. Bits 32 to 39, which their text names no operand for, stay out of the
//               named bits.
//
//   store       Three stores of the stick give their address from bit 24 and the register they store from bit 32.
//               Their texts print no offset. Thus the offset is no run of the class.
//
//   one         A class whose every address is R0 gives no address run, as a value of 0 holds at every clear bit.
//
//   operation   The operation of a text is its first word after the guard, as `LDG.E.CONSTANT`.
//
//   qualifier   Loads of the stick as LDG.E, LDG.E.64 and LDG.E.CONSTANT. Bit 73 tells LDG.E.64 from the others, and
//               bit 79 tells LDG.E.CONSTANT. No bit of the scheduler or of an operand is a qualifier bit. A class of
//               one operation has no qualifier bit.
//
//     seeds_check
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/transpiler/vendor_bin_layouts/nvidia/sass_listing_seeds/sass_listing_seeds_internal.h"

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

// a line of the stick's listing: its two words and its text
typedef struct
{
    unsigned long long low;
    unsigned long long high;
    const char *text;
} CheckLine;

// the `count` lines at `line` read into `seed` as the program reads them, and the runs of their class learned
static void check_learned(const CheckLine *line, unsigned int count, Seed *seed)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = seed, .bytes = (embed_word)count * EMBED_SIZEOF(Seed), .val = 0);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        seed[at].low = line[at].low;
        seed[at].high = line[at].high;
        seed[at].key = line[at].low & 0xfffULL;
        seed[at].place = at;
        (void)seed_operands_read(line[at].text, &seed[at].operands);
        (void)seed_operation_read(line[at].text, seed[at].operation);
    }
    seed_fields_learned(seed, count);
    check_that(seed_qualifiers_learned(seed, count), "qualifier: the pool meets the spare of the sort");
}

// 1 where bit `bit` of the two words is in the named bits of `fields`
static int check_named(const SeedFields *fields, unsigned int bit)
{
    const unsigned long long word = (bit < 64u) ? fields->named_low : fields->named_high;
    return (word & (1ULL << (bit % 64u))) != 0ULL;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    SeedOperands operands;
    check_that(seed_operands_read("LDG.E R5, [R6.64+0x8]", &operands) && (operands.access == 'L') &&
                   (operands.address == 6u) && (operands.offset == 8LL) && (operands.register_count == 1u) &&
                   (operands.registers[0] == 5u),
               "operands: `LDG.E R5, [R6.64+0x8]` loads through R6 at offset 8 into R5");
    check_that(seed_operands_read("STG.E.64 [R2.64], R4", &operands) && (operands.access == 'S') &&
                   (operands.address == 2u) && (operands.offset == 0LL) && (operands.register_count == 1u) &&
                   (operands.registers[0] == 4u),
               "operands: `STG.E.64 [R2.64], R4` stores R4 through R2");
    check_that(seed_operands_read("LDL R4, [R1+-0x10]", &operands) && (operands.address == 1u) &&
                   (operands.offset == -16LL),
               "operands: `LDL R4, [R1+-0x10]` has the offset -16");
    check_that(seed_operands_read("@P0 LDG.E R4, [R2.64]", &operands) && (operands.access == 'L') &&
                   (operands.address == 2u) && (operands.register_count == 1u),
               "operands: the guard `@P0` before the operation reads as no operand");
    check_that(seed_operands_read("STG.E [RZ.64], RZ", &operands) && (operands.address == SEED_REGISTER_ZERO) &&
                   (operands.registers[0] == SEED_REGISTER_ZERO),
               "operands: RZ reads as register 255");
    check_that(!seed_operands_read("LDC R6, c[0x0][0x160]", &operands) && (operands.access == '\0'),
               "operands: a load from the constant bank is no memory operand that the reader reads");
    check_that(!seed_operands_read("IADD3 R1, R1, -0x10, RZ", &operands) && (operands.access == '\0'),
               "operands: an add is no load or store");
    check_that(!seed_operands_read("STS [R9.X4], R2", &operands) && (operands.access == '\0'),
               "operands: a bracket with a scale is no form that the reader reads");
    check_that(!seed_operands_read("ATOMG.E.ADD.STRONG.GPU PT, R4, [R4.64], R3", &operands) &&
                   (operands.access == '\0'),
               "operands: an atomic is no load or store");

    static const CheckLine s_loads[] = {{0x0000082406057981ULL, 0x000ea8000c1e1900ULL, "LDG.E R5, [R6.64+0x8]"},
                                        {0x0000002406047981ULL, 0x000ea2000c1e1900ULL, "LDG.E R4, [R6.64]"},
                                        {0x0000000402027981ULL, 0x000ea2000c1e1900ULL, "LDG.E R2, [R2.64]"},
                                        {0x0000080402057981ULL, 0x000ea2000c1e1900ULL, "LDG.E R5, [R2.64+0x8]"},
                                        {0x0000080402047981ULL, 0x000ea2000c1e1b00ULL, "LDG.E.64 R4, [R2.64+0x8]"},
                                        {0x0000000408067981ULL, 0x000ea2000c1e1b00ULL, "LDG.E.64 R6, [R8.64]"}};
    static Seed s_seed[6];
    check_learned(s_loads, 6u, s_seed);
    const SeedFields *const load = &s_seed[0].fields;
    check_that((load->address.first == 24u) && (load->address.bits != 0u),
               "load: the address of the class is in the run from bit 24");
    check_that((load->offset.first == 40u) && (load->offset.bits >= 4u),
               "load: the offset of the class is in the run from bit 40");
    check_that((load->registers[0].first == 16u) && (load->registers[0].bits != 0u),
               "load: the register that the class loads into is in the run from bit 16");
    check_that(check_named(load, 24u) && check_named(load, 40u) && check_named(load, 16u) && !check_named(load, 32u) &&
                   !check_named(load, 39u),
               "load: bits 32 to 39, which the text names no operand for, are no named bits");
    check_that((s_seed[5].fields.address.first == load->address.first) &&
                   (s_seed[5].fields.named_low == load->named_low),
               "load: every instruction of the class carries the runs of the class");

    static const CheckLine s_stores[] = {{0x0000000402007986ULL, 0x000fe2000c101b24ULL, "STG.E.64 [R2.64], R4"},
                                         {0x0000000406007986ULL, 0x000fe2000c101b04ULL, "STG.E.64 [R6.64], R4"},
                                         {0x000000080c007986ULL, 0x004fe2000c101b04ULL, "STG.E.64 [R12.64], R8"}};
    check_learned(s_stores, 3u, s_seed);
    const SeedFields *const store = &s_seed[0].fields;
    check_that((store->address.first == 24u) && (store->address.bits != 0u),
               "store: the address of the class is in the run from bit 24");
    check_that(store->offset.bits == 0u, "store: texts with no offset give no offset run");
    check_that((store->registers[0].first == 32u) && (store->registers[0].bits != 0u),
               "store: the register that the class stores is in the run from bit 32");

    static const CheckLine s_shared[] = {{0x0000000000047984ULL, 0x000e280000000800ULL, "LDS R4, [R0]"},
                                         {0x0000000000057984ULL, 0x000e280000000800ULL, "LDS R5, [R0]"}};
    check_learned(s_shared, 2u, s_seed);
    check_that(s_seed[0].fields.address.bits == 0u, "one: a class whose every address is R0 gives no address run");

    char operation[SEED_OPERATION];
    check_that(seed_operation_read("@P0 LDG.E.CONSTANT R4, [R2.64]", operation) &&
                   EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = operation, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                              .other = "LDG.E.CONSTANT", .ci = EMBED_FALSE),
               "operation: the first word after the guard is the operation");
    check_that(seed_operation_read("   LDG.E R5, [R6.64+0x8]", operation) &&
                   EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = operation, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                              .other = "LDG.E", .ci = EMBED_FALSE),
               "operation: the spaces before the operation are no part of it");

    static const CheckLine s_qualified[] = {
        {0x0000082406057981ULL, 0x000ea8000c1e1900ULL, "LDG.E R5, [R6.64+0x8]"},
        {0x0000002406047981ULL, 0x000ea2000c1e1900ULL, "LDG.E R4, [R6.64]"},
        {0x0000000604027981ULL, 0x000ea2000c1e9900ULL, "LDG.E.CONSTANT R2, [R4.64]"},
        {0x0000000402027981ULL, 0x000ea2000c1e1900ULL, "LDG.E R2, [R2.64]"},
        {0x0000080402047981ULL, 0x000ea2000c1e1b00ULL, "LDG.E.64 R4, [R2.64+0x8]"},
        {0x0000000604037981ULL, 0x000ea2000c1e9900ULL, "LDG.E.CONSTANT R3, [R4.64]"},
        {0x0000000408067981ULL, 0x000ea2000c1e1b00ULL, "LDG.E.64 R6, [R8.64]"}};
    static Seed s_qualified_seed[7];
    check_learned(s_qualified, 7u, s_qualified_seed);
    int every = 1;
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        every = every && (s_qualified_seed[at].fields.qualifier_low == 0ULL) &&
                (s_qualified_seed[at].fields.qualifier_high == ((1ULL << 9u) | (1ULL << 15u)));
    }
    check_that(every, "qualifier: bits 73 and 79 tell the three loads apart, and no other bit does");
    check_learned(s_stores, 3u, s_seed);
    check_that((s_seed[0].fields.qualifier_low == 0ULL) && (s_seed[0].fields.qualifier_high == 0ULL),
               "qualifier: a class of one operation has no qualifier bit");
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "seeds_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
