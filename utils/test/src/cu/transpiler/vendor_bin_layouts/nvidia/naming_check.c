// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// naming_check.c: the vendor's writer's texts, checked on forms written by hand (Open 6.4).
//
//   Name     The table names a form by its relation, the count of its sources and its type, none if no type row
//            reads the relation.
//
//   Mark     A take form carries the vendor's mark on the operand at the relation's second word, in any bit order of
//            the operands.
//
//   Wide     A wide form takes each qualifier whose reads hold its relation, in the order of the table. Its
//            qualifiers are a result of two words and a read as unsigned words.
//
//   Flag     A run of one bit with no place prints nothing and stays past the operand count. A wider run with no
//            place prints as a register.
//
//   Guard    A predicate run prints before the operation, as the vendor writes a guard.
//
//   Stored   The form a machine stores contains each printed operand's run under its operand, and the mark on its
//            operand.
//
//   Tied     A tied run prints nothing. The machine stores it as tied, under the operand of the predicate that the
//            form combines, with no place. That predicate is the predicate run with no place that a tied run
//            follows. A predicate run with no place before it does not take the tied runs.
//
//   Final    The final mode begins from the forms of the machine file as the pass found it. A form of the pass
//            goes in beside them. An answer at the encoding and the relation of a found form replaces that form at
//            its place, though it prints another text. Where that answer prints the text of an earlier form, the
//            earlier form leaves the machine. Where the pass found no machine file, the machine begins with no form.
//            A line of the forms that the pass lets go takes out the found form of its relation and its encoding.
//
//   Gate     The gate's file holds the wide places of the kernel whole. These are the first load to the low
//            register of the pair, and the store of that register. Their fields come from the frame forms of the
//            machine file as the pass found it.
//
//   Qualified
//            A frame form and a wide frame form take the qualifiers that the instruction set of the vendor gives
//            their encoding. These come after the pieces of the name. A form of another relation takes none. Where
//            the writer has no
//            instruction set, no form takes any.
//
//   Parameter
//            A constant run reads its offset through the constant field of the assembler. The runs at one place are
//            one offset, and only a constant run at another place is the bank. A parameter form prints its offset as
//            a base and the byte place of the parameter that it answered. The count is at RUN_COUNT_PLACE and the
//            address of the cases is at 0.
//
//     naming_check <mnemonics>
#include "../../../../../../../includes/file_defs/khw/khw_machine_write/opening.h"
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/transpiler/vendor_bin_layouts/nvidia/tables/read.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the source of the program itself, whose main has a name of its own here
#define program_main khw_machine_write_main
#include "../../../../../../../includes/file_defs/khw/khw_machine_write.c"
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

// One run of a hand form: its bits, its place and its type.
typedef struct
{
    unsigned int first;
    unsigned int last;
    unsigned int place;
    unsigned int type;
} HandRun;

// Write a form by hand: `relation` over the bits `low` and `high` with `count` runs.
static void hand_form(KhwForm *form, const char *relation, unsigned long long low, unsigned long long high,
                      const HandRun *runs, unsigned int count)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = form, .bytes = EMBED_SIZEOF(*form), .val = 0);
    {
        VerbaLinea buffer_line = mmgr_line_over(form->relation, EMBED_SIZEOF(form->relation));
        mmgr_line_put(&buffer_line, relation);
        (void)mmgr_line_finish(&buffer_line);
    }
    form->low = low;
    form->high = high;
    form->runs = count;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        form->first[at] = runs[at].first;
        form->last[at] = runs[at].last;
        form->place[at] = runs[at].place;
        form->type[at] = runs[at].type;
    }
}

// Check the text the writer composes for `form` against `expected`.
static void check_text(const KhwForm *form, const char *expected, const char *what)
{
    char text[SASS_MACHINE_TEXT];
    khw_text_composed(form, text, EMBED_SIZEOF(text));
    check_that(EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                          .other = expected, .ci = EMBED_FALSE),
               what);
    if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = expected,
                    .ci = EMBED_FALSE))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "    read ");
        mmgr_line_put(output_line, text);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

static SassMachine s_test_machine;

// The loads and the store of the vendor's instruction set, as the vendor gives them for the part. The fields are only
// those that the forms below print and the qualifiers read. Row 4 of the memory table reads CONSTANT, and row 0 reads
// WEAK, the default
static const char s_vendor[] =
    "REGISTERS\n"
    "E \"noe\"=0 , \"E\"=1;\n"
    "SEM \"CONSTANT\"=0 , \"WEAK\"=1 , \"STRONG\"=2 , \"MMIO\"=3;\n"
    "SCO \"nosco\"=0 , \"CTA\"=1 , \"SM\"=2 , \"VC\"=3 , \"GPU\"=4 , \"SYS\"=5;\n"
    "PRIVATE \"noprivate\"=0 , \"PRIVATE\"=1;\n"
    "SZ_U8_S8_U16_S16_32_64 \"U8\"=0 , \"S8\"=1 , \"U16\"=2 , \"S16\"=3 , \"_32\"=4 , \"32\"=4 , \"_64\"=5 , "
    "\"64\"=5;\n"
    "\n"
    "TABLES\n"
    "\n"
    "TABLES_mem_1\n"
    "0 0 0 -> 4\n"
    "1 0 0 -> 0\n"
    ";\n"
    "\n"
    "CLASS \"ldg__sImmOffset\"\n"
    "FORMAT PREDICATE @[!]Predicate(PT):Pg Opcode /E(\"noe\"):e /SZ_U8_S8_U16_S16_32_64(\"32\"):sz "
    "/SEM(\"WEAK\"):sem /SCO(\"nosco\"):sco /PRIVATE(\"noprivate\"):private\n"
    "Register:Rd\n"
    "',' [ NonZeroRegister:Ra + SImm(24/0)*:Ra_offset ];\n"
    "\n"
    "OPCODES\n"
    "        LDG =  0b100110000001;\n"
    "\n"
    "ENCODING\n"
    "BITS_13_91_91_11_0_opcode=Opcode;\n"
    "BITS_8_23_16_Rd=Rd;\n"
    "BITS_8_31_24_Ra=Ra;\n"
    "BITS_24_63_40_Ra_offset=Ra_offset;\n"
    "BITS_1_72_72_e=e;\n"
    "BITS_3_75_73_sz=sz;\n"
    "BITS_4_80_77_mem=TABLES_mem_1(sem,sco,private);\n"
    "\n"
    "CLASS \"stg__sImmOffset\"\n"
    "FORMAT PREDICATE @[!]Predicate(PT):Pg Opcode /E(\"noe\"):e /SZ_U8_S8_U16_S16_32_64(\"32\"):sz "
    "/SEM(\"WEAK\"):sem /SCO(\"nosco\"):sco /PRIVATE(\"noprivate\"):private\n"
    " [ NonZeroRegister:Ra + SImm(24/0)*:Ra_offset ]\n"
    "','Register:Rb;\n"
    "\n"
    "OPCODES\n"
    "        STG =  0b100110000110;\n"
    "\n"
    "ENCODING\n"
    "BITS_13_91_91_11_0_opcode=Opcode;\n"
    "BITS_8_31_24_Ra=Ra;\n"
    "BITS_24_63_40_Ra_offset=Ra_offset;\n"
    "BITS_8_39_32_Rb=Rb;\n"
    "BITS_1_72_72_e=e;\n"
    "BITS_3_75_73_sz=sz;\n"
    "BITS_4_80_77_mem=TABLES_mem_1(sem,sco,private);\n"
    "\n"
    "CLASS \"ldc__RaRZ\"\n"
    "FORMAT PREDICATE @[!]Predicate(PT):Pg Opcode /SZ_U8_S8_U16_S16_32_64(\"32\"):sz\n"
    "Register:Rd\n"
    "','C:Sa[UImm(5/0*):Sa_bank]*   [ZeroRegister(\"RZ\"):Ra + SImm(17/0)*:Ra_offset];\n"
    "\n"
    "OPCODES\n"
    "        LDC =  0b101110000010;\n"
    "\n"
    "ENCODING\n"
    "BITS_13_91_91_11_0_opcode=Opcode;\n"
    "BITS_8_23_16_Rd=Rd;\n"
    "BITS_5_58_54_Sc_bank,BITS_14_53_40_Sc_addr=ConstBankAddress2(Sa_bank,Ra_offset);\n"
    "BITS_3_75_73_sz=sz;\n"
    "\n";

// The bits of the high word of a load or a store. Bit 72 is E, and bits 73 to 75 are the size. Bits 77 to 80 are the
// row of the memory table
#define NAMING_E (1ULL << 8u)
#define NAMING_SIZE(choice_) ((unsigned long long)(choice_) << 9u)
#define NAMING_MEMORY(row_) ((unsigned long long)(row_) << 13u)

// Gate: the wide places of the kernel come from the frame forms of the found machine, which `found` holds after the
// call. The kernel is the first load at R0, the second at R7, the probe, the store of R7 and the exit. The first load
// to R6 and the store of R6 go in whole, as the kernel's places do. With no place after the probe, none goes in
static void gate_checks(SassMachine *found)
{
    static const char s_found[] =
        "forms 2\npart sm_86\nform LD register,address,immediate,register 0x0000000402077981 0x000ea8000c1e9900 "
        "0:18-18:2;1:24-31:0;2:42-44:1;2:53-60:1;3:63-67:- frame.load 0 LD R1, [R2.64], 0x0, R0\n"
        "form ST address,register,immediate 0x0000040704007986 0x000fe8000c101904 "
        "8:12-15:-;0:24-31:-;1:32-34:1;2:42-51:0;2:53-60:0 frame.store 0 ST [R4.64], R7, 0x1\n";
    static const char s_load_alone[] =
        "forms 1\npart sm_86\nform LD register,address,immediate,register 0x0000000402077981 0x000ea8000c1e9900 "
        "0:18-18:2;1:24-31:0;2:42-44:1;2:53-60:1;3:63-67:- frame.load 0 LD R1, [R2.64], 0x0, R0\n";
    static const unsigned long long s_text[5][2] = {{0x0000000402007981ULL, 0x000ea8000c1e9900ULL},
                                                    {0x0000000402077981ULL, 0x000ea8000c1e9900ULL},
                                                    {0x0000000700077210ULL, 0x004fca0007ffe0ffULL},
                                                    {0x0000040704007986ULL, 0x000fe8000c101904ULL},
                                                    {0x000000000000794dULL, 0x000fea0003800000ULL}};
    KhwWide wide;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &wide, .bytes = EMBED_SIZEOF(wide), .val = 0);
    check_that(khw_machine_begun(found, (const unsigned char *)s_found, EMBED_SIZEOF(s_found) - 1u, "sm_86") &&
                   khw_wide_runs_read(found, &wide) && (wide.load_low == 0x0000000402077981ULL) &&
                   (wide.load_first == 18u) && (wide.load_last == 18u) && (wide.store_first == 32u) &&
                   (wide.store_last == 34u),
               "gate: the runs are the destination of the frame.load form and the register of the frame.store form");
    check_that(
        khw_machine_begun(found, (const unsigned char *)s_load_alone, EMBED_SIZEOF(s_load_alone) - 1u, "sm_86") &&
            !khw_wide_runs_read(found, &wide),
        "gate: a found machine with no frame.store form gives no runs");
    for (unsigned int place = 0u; place < 5u; place += 1u)
    {
        const unsigned long long low = s_text[place][0];
        const unsigned long long high = s_text[place][1];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_kernel_text[place * KHW_INSTRUCTION], .src = &low,
                   .bytes = EMBED_SIZEOF(low));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_kernel_text[(place * KHW_INSTRUCTION) + 8u], .src = &high,
                   .bytes = EMBED_SIZEOF(high));
    }
    s_kernel_places = 5u;
    const KhwWide fields = {0x0000000402077981ULL, 16u, 23u, 32u, 39u};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_machine, .bytes = EMBED_SIZEOF(s_machine), .val = 0);
    check_that(
        (khw_kernel_wide_store(&fields, 0u, 2u) == 2u) && (s_machine.forms == 2u) &&
            (s_machine.form[0].low == 0x0000000402067981ULL) && (s_machine.form[0].high == 0x000ea8000c1e9900ULL) &&
            (s_machine.form[1].low == 0x0000040604007986ULL) && (s_machine.form[1].high == 0x000fe8000c101904ULL),
        "gate: the first load to R6 and the store of R6 go in whole");
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_machine, .bytes = EMBED_SIZEOF(s_machine), .val = 0);
    check_that((khw_kernel_wide_store(&fields, 0u, 4u) == 0u) && (s_machine.forms == 0u) &&
                   (khw_kernel_wide_store(&fields, 0u, KHW_PROBE_PLACE_NONE) == 0u) && (s_machine.forms == 0u),
               "gate: with no place after the probe, no wide place goes in");
    s_kernel_places = 0u;
}

// Qualified: a frame form and a wide frame form take the qualifiers that the vendor's instruction set gives their
// encoding. The writer writes them after the pieces of the name. A form of another relation takes none. Where the
// writer has no instruction set, no form takes any
static void qualified_checks(void)
{
    static TablesSet s_tables;
    check_that(tables_set_read(&s_tables, (const unsigned char *)s_vendor, EMBED_SIZEOF(s_vendor) - 1u) &&
                   (s_tables.count == 3u),
               "qualified: the vendor's loads and store are read");
    const HandRun load_runs[3] = {
        {16u, 23u, 2u, KHW_TYPE_REGISTER}, {24u, 31u, 0u, KHW_TYPE_ADDRESS}, {40u, 63u, 1u, KHW_TYPE_IMMEDIATE}};
    const unsigned long long load_low = 0x0000000002017981ULL;
    KhwForm constant;
    hand_form(&constant, "frame.load", load_low, NAMING_E | NAMING_SIZE(4u) | NAMING_MEMORY(4u), load_runs, 3u);
    khw_tables_set(EMBED_NULL);
    check_text(&constant, "LD R1, [R2.64], 0x0", "qualified: with no instruction set a load takes no qualifier");
    khw_tables_set(&s_tables);
    check_text(&constant, "LD.E.CONSTANT R1, [R2.64], 0x0",
               "qualified: a load of the constant row takes E and CONSTANT");
    KhwForm word;
    hand_form(&word, "frame.load", load_low, NAMING_E | NAMING_SIZE(4u) | NAMING_MEMORY(0u), load_runs, 3u);
    check_text(&word, "LD.E R1, [R2.64], 0x0", "qualified: a load of the default row takes E alone");
    KhwForm wide_load;
    hand_form(&wide_load, "wide.load", 0x0000080002067981ULL, NAMING_E | NAMING_SIZE(5u) | NAMING_MEMORY(0u), load_runs,
              3u);
    check_text(&wide_load, "LD.E.64 R6, [R2.64], 0x8", "qualified: a wide load takes E and 64");
    const HandRun store_runs[3] = {
        {24u, 31u, 2u, KHW_TYPE_ADDRESS}, {32u, 39u, 1u, KHW_TYPE_REGISTER}, {40u, 63u, 0u, KHW_TYPE_IMMEDIATE}};
    KhwForm wide_store;
    hand_form(&wide_store, "wide.store", 0x0000000604007986ULL, NAMING_E | NAMING_SIZE(5u) | NAMING_MEMORY(0u),
              store_runs, 3u);
    check_text(&wide_store, "ST.E.64 [R4.64], R6, 0x0", "qualified: a wide store takes E and 64");
    const HandRun parameter_runs[2] = {{16u, 23u, 1u, KHW_TYPE_REGISTER}, {40u, 53u, 0u, KHW_TYPE_CONSTANT}};
    KhwForm wide_parameter;
    hand_form(&wide_parameter, "wide.parameter", 0x0000580000067b82ULL, NAMING_SIZE(5u), parameter_runs, 2u);
    check_text(&wide_parameter, "LD.64 R6, c[0x0][0x160+0x0]",
               "qualified: a wide parameter takes 64, and its base is the offset less the place of the cases' address");
    // The learn finds the offset of the wide parameter as three runs at its place. These are the bits that turn the
    // offset
    const HandRun split_runs[4] = {{16u, 23u, 1u, KHW_TYPE_REGISTER},
                                   {41u, 41u, 0u, KHW_TYPE_CONSTANT},
                                   {43u, 44u, 0u, KHW_TYPE_CONSTANT},
                                   {46u, 46u, 0u, KHW_TYPE_CONSTANT}};
    KhwForm split;
    hand_form(&split, "wide.parameter", 0x00005800ff067b82ULL, NAMING_SIZE(5u), split_runs, 4u);
    check_text(&split, "LD.64 R6, c[0x0][0x160+0x0]",
               "parameter: runs at the offset's place are one offset, and none of them is the bank");
    const HandRun add_runs[3] = {
        {16u, 23u, 2u, KHW_TYPE_REGISTER}, {24u, 31u, 0u, KHW_TYPE_REGISTER}, {40u, 63u, 1u, KHW_TYPE_IMMEDIATE}};
    KhwForm add;
    hand_form(&add, "ladder.add", load_low, NAMING_E | NAMING_SIZE(4u) | NAMING_MEMORY(4u), add_runs, 3u);
    check_text(&add, "IADD R1, R2, 0x0", "qualified: a form of a ladder relation takes no qualifier of the table");
    khw_tables_set(EMBED_NULL);
    tables_set_freed(&s_tables);
}

int program_main(int count, char **words)
{
    if (count < 2)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "naming_check <mnemonics>");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }
    check_that(khw_pieces_read(words[1]), "the vendor's table is read");

    // The kernel's IADD3 at the probe place. Its registers R7, R0 and R7 are in the fields 16-23, 24-31 and 32-39.
    // Bit 72 is a negate bit, clear.
    const unsigned long long add_low = 0x0000000700077210ULL;
    const unsigned long long add_high = 0x004fca0007ffe0ffULL;
    const HandRun add_runs[4] = {{16u, 23u, 2u, KHW_TYPE_REGISTER},
                                 {24u, 31u, 0u, KHW_TYPE_REGISTER},
                                 {32u, 39u, 1u, KHW_TYPE_REGISTER},
                                 {72u, 72u, SASS_RUN_NO_PLACE, KHW_TYPE_REGISTER}};
    KhwForm add;
    hand_form(&add, "ladder.add", add_low, add_high, add_runs, 4u);
    check_text(&add, "IADD3 R7, R0, R7", "an add form reads its three registers, the flag bit printing nothing");

    // The same bits read as take: the mark is on the operand at the relation's second word.
    KhwForm take;
    hand_form(&take, "ladder.take", add_low, add_high | (1ULL << 8u), add_runs, 4u);
    check_text(&take, "IADD3 R7, R0, -R7", "a take form carries the mark on its second word's operand");
    const HandRun swapped_runs[4] = {{16u, 23u, 2u, KHW_TYPE_REGISTER},
                                     {24u, 31u, 1u, KHW_TYPE_REGISTER},
                                     {32u, 39u, 0u, KHW_TYPE_REGISTER},
                                     {72u, 72u, SASS_RUN_NO_PLACE, KHW_TYPE_REGISTER}};
    KhwForm swapped;
    hand_form(&swapped, "ladder.take", add_low, add_high | (1ULL << 8u), swapped_runs, 4u);
    check_text(&swapped, "IADD3 R7, -R0, R7", "and on the second word where it is first in the bits");

    // The wide seed at the probe place. It writes R6 and reads R6 and R7, and adds the pair R6 at bits 64 to 71. The
    // product reads the zero register there, with no place
    const unsigned long long wide_low = 0x0000000706067225ULL;
    const unsigned long long wide_high = 0x000fe200078e0006ULL;
    const HandRun wide_runs[4] = {{16u, 23u, 2u, KHW_TYPE_REGISTER},
                                  {24u, 31u, 0u, KHW_TYPE_REGISTER},
                                  {32u, 39u, 1u, KHW_TYPE_REGISTER},
                                  {64u, 71u, 3u, KHW_TYPE_REGISTER}};
    KhwForm wide;
    hand_form(&wide, "wide.product_add", wide_low, wide_high, wide_runs, 4u);
    check_text(&wide, "IMAD.WIDE.U32 R6, R6, R7, R6",
               "a wide product added to the pair is a multiply-add of two words, read as unsigned words");
    const HandRun product_runs[4] = {{16u, 23u, 2u, KHW_TYPE_REGISTER},
                                     {24u, 31u, 0u, KHW_TYPE_REGISTER},
                                     {32u, 39u, 1u, KHW_TYPE_REGISTER},
                                     {64u, 71u, SASS_RUN_NO_PLACE, KHW_TYPE_REGISTER}};
    KhwForm product;
    hand_form(&product, "wide.product", wide_low, (wide_high & ~0xffULL) | 0xffULL, product_runs, 4u);
    check_text(&product, "IMUL.WIDE.U32 R6, R6, R7, RZ", "a wide product is a product of two words");

    // The lane form with its special register, a run of eight bits with no place, prints it as a register.
    const HandRun lane_runs[2] = {{16u, 23u, 0u, KHW_TYPE_REGISTER}, {72u, 79u, SASS_RUN_NO_PLACE, KHW_TYPE_REGISTER}};
    KhwForm lane;
    hand_form(&lane, "frame.lane", 0x0000000000077919ULL, 0x000e240000002100ULL, lane_runs, 2u);
    check_text(&lane, "S2R R7, R33", "a wide run with no place prints as a register");

    // The block size read from the constant bank. The offset run and the bank run are constant runs with no place.
    // The offset run prints them once, as the bank's operand.
    const HandRun dim_runs[3] = {{16u, 23u, 0u, KHW_TYPE_REGISTER},
                                 {38u, 53u, SASS_RUN_NO_PLACE, KHW_TYPE_CONSTANT},
                                 {54u, 58u, SASS_RUN_NO_PLACE, KHW_TYPE_CONSTANT}};
    KhwForm dim;
    hand_form(&dim, "frame.dim", 0x0000000000017a02ULL, 0x000fe40000000f00ULL, dim_runs, 3u);
    check_text(&dim, "MOV R1, c[0x0][0x0]",
               "a dim form prints the constant bank's operand from its offset and bank runs");
    KhwForm banked;
    hand_form(&banked, "frame.dim", 0x0040000000017a02ULL | (0x28ULL << 38u), 0x000fe40000000f00ULL, dim_runs, 3u);
    check_text(&banked, "MOV R1, c[0x1][0x28]", "the bank and the offset read from the encoding's bits");

    // A parameter's word read from the constant bank: its offset run is a place, and prints as the run encodes it.
    const HandRun parameter_runs[2] = {{16u, 23u, 1u, KHW_TYPE_REGISTER}, {38u, 53u, 0u, KHW_TYPE_CONSTANT}};
    KhwForm parameter;
    hand_form(&parameter, "frame.parameter", 0x0000000000017a02ULL | (0x170ULL << 38u), 0x000fe40000000f00ULL,
              parameter_runs, 2u);

    // A test. The predicate it writes in the field at 81 is an operand, the answer's place. The predicates it reads
    // at 84 and 87, PT, are operands with no place. The relation read unsigned carries U32, and signed carries
    // nothing.
    khw_guard_field_set(12u, 3u);
    const HandRun test_runs[5] = {{24u, 31u, 0u, KHW_TYPE_REGISTER},
                                  {32u, 39u, 1u, KHW_TYPE_REGISTER},
                                  {81u, 83u, 2u, KHW_TYPE_PREDICATE},
                                  {84u, 86u, SASS_RUN_NO_PLACE, KHW_TYPE_PREDICATE},
                                  {87u, 89u, SASS_RUN_NO_PLACE, KHW_TYPE_PREDICATE}};
    KhwForm test;
    hand_form(&test, "ladder.at_least", 0x000000070000720cULL, 0x0000000003f00000ULL, test_runs, 5u);
    test.signedness_queried = 1;
    check_text(&test, "ISETP.GE.U32.AND P0, PT, R0, R7, PT",
               "a test form names its test, its unsigned reading and its join, the predicates it writes and reads "
               "operands in their order");
    test.signed_read = 1;
    check_text(&test, "ISETP.GE.AND P0, PT, R0, R7, PT", "and read signed carries no qualifier");

    // A guarded exit.
    const HandRun exit_runs[1] = {{12u, 15u, 0u, KHW_TYPE_PREDICATE}};
    KhwForm guarded;
    hand_form(&guarded, "frame.exit", 0x000000000000094dULL, 0x000fea0003800000ULL, exit_runs, 1u);
    check_text(&guarded, "@P0 EXIT", "a predicate run prints before the operation");

    // The forms a machine stores: the flag past the operand count, the mark on its operand.
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_test_machine, .bytes = EMBED_SIZEOF(s_test_machine), .val = 0);
    char text[SASS_MACHINE_TEXT];
    khw_text_composed(&add, text, EMBED_SIZEOF(text));
    check_that(khw_form_store(&s_test_machine, &add, text), "the add form is stored");
    const SassForm *const form_add = &s_test_machine.form[0];
    check_that((form_add->runs == 4u) && (form_add->run[3].operand == SASS_MACHINE_OPERANDS) &&
                   (form_add->run[0].operand == 0u) && (form_add->run[1].operand == 1u) &&
                   (form_add->run[2].operand == 2u),
               "its three registers are the operands 0 to 2 and the flag is past the operand count");
    khw_text_composed(&take, text, EMBED_SIZEOF(text));
    check_that(khw_form_store(&s_test_machine, &take, text), "the take form is stored");
    const SassForm *const form_take = &s_test_machine.form[1];
    check_that((form_take->operands == 3u) && (form_take->mark[2] == SASS_MARK_NEGATE) &&
                   (form_take->mark[1] == SASS_MARK_NONE),
               "its third operand carries the negate mark and its second none");
    khw_text_composed(&dim, text, EMBED_SIZEOF(text));
    check_that(khw_form_store(&s_test_machine, &dim, text), "the dim form is stored");
    khw_text_composed(&parameter, text, EMBED_SIZEOF(text));
    check_that(khw_form_store(&s_test_machine, &parameter, text), "the parameter form is stored");
    check_that(
        (s_test_machine.forms == 4u) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_test_machine.form[2].relation,
                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "frame.dim", .ci = EMBED_FALSE)) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_test_machine.form[3].relation,
                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "frame.parameter", .ci = EMBED_FALSE)) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_test_machine.form[3].text,
                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "MOV R1, c[0x0][0x160+0x10]", .ci = EMBED_FALSE)),
        "a form of the dim form's shape answering another relation is a form of its own, with its own text. Its "
        "base is the offset less the place of the count among the parameters");
    char placed[SASS_MACHINE_TEXT];
    check_that(sass_text_placed(&s_test_machine.form[3], placed, EMBED_SIZEOF(placed)) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = placed, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "MOV {1}, c[0x0][0x160+{0}]", .ci = EMBED_FALSE)),
               "and its placed text keeps the constant's bank and base, and names the parameter's place");
    // The disassembler writes a parameter's constant with its base, and the place takes the immediate alone.
    SassForm based = s_test_machine.form[3];
    {
        VerbaLinea buffer_line = mmgr_line_over(based.text, EMBED_SIZEOF(based.text));
        mmgr_line_put(&buffer_line, "MOV R1, c[0x0][0x160+0x10]");
        (void)mmgr_line_finish(&buffer_line);
    }
    check_that(sass_text_placed(&based, placed, EMBED_SIZEOF(placed)) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = placed, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "MOV {1}, c[0x0][0x160+{0}]", .ci = EMBED_FALSE)),
               "a constant with a base keeps the base and places the immediate after its +");
    // A test form whose bit 74 ties to bit 90, the bit past the predicate that it combines at 87 to 89
    const HandRun tied_runs[6] = {{24u, 31u, 0u, KHW_TYPE_REGISTER},
                                  {32u, 39u, 1u, KHW_TYPE_REGISTER},
                                  {74u, 74u, SASS_RUN_NO_PLACE, KHW_TYPE_TIED},
                                  {81u, 83u, 2u, KHW_TYPE_PREDICATE},
                                  {87u, 89u, SASS_RUN_NO_PLACE, KHW_TYPE_PREDICATE},
                                  {90u, 90u, SASS_RUN_NO_PLACE, KHW_TYPE_TIED}};
    const HandRun untied_runs[6] = {{24u, 31u, 0u, KHW_TYPE_REGISTER},
                                    {32u, 39u, 1u, KHW_TYPE_REGISTER},
                                    {74u, 74u, SASS_RUN_NO_PLACE, KHW_TYPE_REGISTER},
                                    {81u, 83u, 2u, KHW_TYPE_PREDICATE},
                                    {87u, 89u, SASS_RUN_NO_PLACE, KHW_TYPE_PREDICATE},
                                    {90u, 90u, SASS_RUN_NO_PLACE, KHW_TYPE_REGISTER}};
    KhwForm tied;
    KhwForm untied;
    hand_form(&tied, "ladder.same", 0x000000070000720cULL, 0x0000000003f02200ULL, tied_runs, 6u);
    hand_form(&untied, "ladder.same", 0x000000070000720cULL, 0x0000000003f02200ULL, untied_runs, 6u);
    char untied_text[SASS_MACHINE_TEXT];
    khw_text_composed(&untied, untied_text, EMBED_SIZEOF(untied_text));
    khw_text_composed(&tied, text, EMBED_SIZEOF(text));
    check_that(EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                          .other = untied_text, .ci = EMBED_FALSE),
               "a tied run prints nothing");
    check_that(khw_form_store(&s_test_machine, &tied, text), "the tied form is stored");
    const SassForm *const form_tied = &s_test_machine.form[s_test_machine.forms - 1u];
    check_that((form_tied->runs == 6u) && form_tied->run[2].tied && form_tied->run[5].tied && !form_tied->run[0].tied &&
                   !form_tied->run[4].tied && (form_tied->run[4].operand < SASS_MACHINE_OPERANDS) &&
                   (form_tied->run[2].operand == form_tied->run[4].operand) &&
                   (form_tied->run[5].operand == form_tied->run[4].operand) &&
                   (form_tied->run[2].place == SASS_RUN_NO_PLACE) && (form_tied->run[5].place == SASS_RUN_NO_PLACE),
               "its tied runs are stored as tied under the combined predicate's operand, with no place");
    // The form of the part, `ISETP.EQ.AND P1, P0, R0, R7, PT`. A predicate run with no place is at 77 and 78, and no
    // tied run follows it. The form combines the predicate at 87 to 89, and its bit 74 ties to bit 90
    const HandRun joined_runs[7] = {{24u, 27u, 0u, KHW_TYPE_REGISTER},
                                    {32u, 34u, 1u, KHW_TYPE_REGISTER},
                                    {74u, 74u, SASS_RUN_NO_PLACE, KHW_TYPE_TIED},
                                    {77u, 78u, SASS_RUN_NO_PLACE, KHW_TYPE_PREDICATE},
                                    {81u, 83u, 2u, KHW_TYPE_PREDICATE},
                                    {87u, 89u, SASS_RUN_NO_PLACE, KHW_TYPE_PREDICATE},
                                    {90u, 90u, SASS_RUN_NO_PLACE, KHW_TYPE_TIED}};
    KhwForm joined;
    hand_form(&joined, "ladder.same", 0x000000070007720cULL, 0x000fda0007f02670ULL, joined_runs, 7u);
    khw_text_composed(&joined, text, EMBED_SIZEOF(text));
    static SassMachine s_joined_machine;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_joined_machine, .bytes = EMBED_SIZEOF(s_joined_machine), .val = 0);
    check_that(khw_form_store(&s_joined_machine, &joined, text), "joined: the form is stored");
    const SassForm *const form_joined = &s_joined_machine.form[0];
    check_that((form_joined->runs == 7u) && form_joined->run[2].tied && form_joined->run[6].tied &&
                   (form_joined->run[5].operand < SASS_MACHINE_OPERANDS) &&
                   (form_joined->run[2].operand == form_joined->run[5].operand) &&
                   (form_joined->run[6].operand == form_joined->run[5].operand) &&
                   (form_joined->run[3].operand != form_joined->run[5].operand),
               "joined: the tied runs are stored under the predicate at 87 to 89, the one that bit 90 follows");
    // The final mode begins from the forms of the machine file at its path, the forms that the part answered for
    // before the pass. A form that the pass answered for goes in beside them
    static const char s_preverified[] =
        "forms 2\npart sm_86\nform ISETP.NE.AND register,register,register,predicate,predicate 0x000000070007720c "
        "0x000fc80003f05100 8:12-14:-;8:15-15:-;0:27-27:0;1:32-32:1;2:75-76:-;8:78-78:-;3:81-83:2;4:87-89:-;8:90-90:- "
        "ladder.apart 0 ISETP.NE.AND R0, R1, R2, P0, PT\n";
    static SassMachine s_final_machine;
    check_that(khw_machine_begun(&s_final_machine, (const unsigned char *)s_preverified,
                                 EMBED_SIZEOF(s_preverified) - 1u, "sm_86") &&
                   (s_final_machine.forms == 1u) && (s_final_machine.form[0].low == 0x000000070007720cULL) &&
                   (s_final_machine.form[0].high == 0x000fc80003f05100ULL) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_final_machine.form[0].relation,
                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "ladder.apart", .ci = EMBED_FALSE)),
               "final: the machine begins with the form of the machine file");
    check_that(khw_form_store(&s_final_machine, &joined, text) && (s_final_machine.forms == 2u) &&
                   (s_final_machine.form[0].high == 0x000fc80003f05100ULL) &&
                   (s_final_machine.form[1].high == 0x000fda0007f02670ULL),
               "final: the form of the pass goes in beside the form of the machine file");
    // The joined form at another encoding, with no tied run at 74. It prints the same text, and thus it is the same
    // form. The stored form keeps the encoding that came first, and the runs of that encoding
    const HandRun other_runs[6] = {{24u, 27u, 0u, KHW_TYPE_REGISTER},
                                   {32u, 34u, 1u, KHW_TYPE_REGISTER},
                                   {77u, 78u, SASS_RUN_NO_PLACE, KHW_TYPE_PREDICATE},
                                   {81u, 83u, 2u, KHW_TYPE_PREDICATE},
                                   {87u, 89u, SASS_RUN_NO_PLACE, KHW_TYPE_PREDICATE},
                                   {90u, 90u, SASS_RUN_NO_PLACE, KHW_TYPE_TIED}};
    KhwForm other;
    hand_form(&other, "ladder.same", 0x000000070007720cULL, 0x000fc80007f02670ULL, other_runs, 6u);
    char other_text[SASS_MACHINE_TEXT];
    khw_text_composed(&other, other_text, EMBED_SIZEOF(other_text));
    check_that(EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = other_text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                          .other = text, .ci = EMBED_FALSE) &&
                   khw_form_store(&s_final_machine, &other, other_text) && (s_final_machine.forms == 2u) &&
                   (s_final_machine.form[1].high == 0x000fda0007f02670ULL) && (s_final_machine.form[1].runs == 7u) &&
                   (s_final_machine.form[1].run[2].first == 74u),
               "final: a form at another encoding keeps the encoding that came first and the runs of that encoding");
    // The same form at its own encoding again, with the runs of the other. The runs are those of the later answer
    other.high = 0x000fda0007f02670ULL;
    check_that(khw_form_store(&s_final_machine, &other, other_text) && (s_final_machine.forms == 2u) &&
                   (s_final_machine.form[1].runs == 6u) && (s_final_machine.form[1].run[2].first == 77u),
               "final: a form at its own encoding again takes the runs of the later answer");
    // The machine file holds a wide form with runs that the register pass masked. The pass answers the same encoding
    // and relation again with whole register fields, and this answer prints another text
    static const char s_masked[] =
        "forms 2\npart sm_86\nform IMAD.WIDE.U32 register,register,register,register,register,register "
        "0x0000000706067225 0x001fc800078e0006 0:12-14:-;1:15-15:2;8:18-18:-;2:24-26:0;3:32-34:1;4:65-66:-;5:75-75:3 "
        "wide.product_add 0 IMAD.WIDE.U32 R7, R0, R6, R7, R3, R0\n"
        "form ISETP.NE.AND register,register,register,predicate,predicate 0x000000070007720c "
        "0x000fc80003f05100 8:12-14:-;8:15-15:-;0:27-27:0;1:32-32:1;2:75-76:-;8:78-78:-;3:81-83:2;4:87-89:-;8:90-90:- "
        "ladder.apart 0 ISETP.NE.AND R0, R1, R2, P0, PT\n";
    const HandRun whole_runs[4] = {{16u, 23u, 2u, KHW_TYPE_REGISTER},
                                   {24u, 31u, 0u, KHW_TYPE_REGISTER},
                                   {32u, 39u, 1u, KHW_TYPE_REGISTER},
                                   {64u, 71u, 3u, KHW_TYPE_REGISTER}};
    KhwForm whole;
    hand_form(&whole, "wide.product_add", 0x0000000706067225ULL, 0x001fc800078e0006ULL, whole_runs, 4u);
    char whole_text[SASS_MACHINE_TEXT];
    khw_text_composed(&whole, whole_text, EMBED_SIZEOF(whole_text));
    static SassMachine s_answered_machine;
    check_that(
        khw_machine_begun(&s_answered_machine, (const unsigned char *)s_masked, EMBED_SIZEOF(s_masked) - 1u, "sm_86") &&
            (s_answered_machine.forms == 2u) && khw_form_store(&s_answered_machine, &whole, whole_text) &&
            (s_answered_machine.forms == 2u) && (s_answered_machine.form[0].runs == 4u) &&
            (s_answered_machine.form[0].run[0].first == 16u) && (s_answered_machine.form[0].run[3].last == 71u) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_answered_machine.form[0].text,
                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = whole_text, .ci = EMBED_FALSE)) &&
            (s_answered_machine.form[1].high == 0x000fc80003f05100ULL),
        "final: an answer at the encoding and relation of a found form replaces that form at its place");
    // The machine file holds a wide load with runs in no whole register field. Its text names the register from bit
    // 15. The pass answers the same encoding with whole fields. The operand types stay, and the text finds the same
    // form
    static const char s_parted[] =
        "forms 2\npart sm_86\nform LD register,address,immediate 0x0000080402067981 0x000ea2000c1e1b00 "
        "8:12-14:-;0:15-15:2;8:18-18:-;1:24-31:0;2:43-44:1;0:67-67:2;8:75-75:- wide.load 0 LD R0, [R2.64], 0x1\n";
    const HandRun load_runs[4] = {{12u, 14u, SASS_RUN_NO_PLACE, KHW_TYPE_PREDICATE},
                                  {16u, 23u, 2u, KHW_TYPE_REGISTER},
                                  {24u, 31u, 0u, KHW_TYPE_ADDRESS},
                                  {43u, 44u, 1u, KHW_TYPE_IMMEDIATE}};
    KhwForm load;
    hand_form(&load, "wide.load", 0x0000080402067981ULL, 0x000ea2000c1e1b00ULL, load_runs, 4u);
    char load_text[SASS_MACHINE_TEXT];
    khw_text_composed(&load, load_text, EMBED_SIZEOF(load_text));
    check_text(&load, "LD R6, [R2.64], 0x1", "final: the wide load prints the register of the field at 16 to 23");
    static SassMachine s_parted_machine;
    check_that(
        khw_machine_begun(&s_parted_machine, (const unsigned char *)s_parted, EMBED_SIZEOF(s_parted) - 1u, "sm_86") &&
            khw_form_store(&s_parted_machine, &load, load_text) && (s_parted_machine.forms == 1u) &&
            (s_parted_machine.form[0].runs == 4u) && (s_parted_machine.form[0].run[1].first == 16u) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_parted_machine.form[0].text,
                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = load_text, .ci = EMBED_FALSE)),
        "final: an answer at the encoding of a found form with the same operand types takes the text of the answer");
    // A ladder add with whole register fields, then the add at another encoding with its runs in parts of the fields.
    // The pass answers that second encoding again with whole fields. It then prints the text of the first form
    const HandRun whole_add_runs[3] = {
        {16u, 23u, 2u, KHW_TYPE_REGISTER}, {24u, 31u, 0u, KHW_TYPE_REGISTER}, {32u, 39u, 1u, KHW_TYPE_REGISTER}};
    const HandRun stale_add_runs[4] = {{12u, 12u, 2u, KHW_TYPE_REGISTER},
                                       {18u, 18u, 2u, KHW_TYPE_REGISTER},
                                       {63u, 63u, SASS_RUN_NO_PLACE, KHW_TYPE_REGISTER},
                                       {72u, 72u, SASS_RUN_NO_PLACE, KHW_TYPE_REGISTER}};
    KhwForm first_add;
    KhwForm stale_add;
    KhwForm answered_add;
    hand_form(&first_add, "ladder.add", 0x0000000700077210ULL, 0x004fca0007ffe0ffULL, whole_add_runs, 3u);
    hand_form(&stale_add, "ladder.add", 0x0020800700077210ULL, 0x004fca0007ffe2ffULL, stale_add_runs, 4u);
    hand_form(&answered_add, "ladder.add", 0x0020800700077210ULL, 0x004fca0007ffe2ffULL, whole_add_runs, 3u);
    char first_add_text[SASS_MACHINE_TEXT];
    char stale_add_text[SASS_MACHINE_TEXT];
    char answered_add_text[SASS_MACHINE_TEXT];
    khw_text_composed(&first_add, first_add_text, EMBED_SIZEOF(first_add_text));
    khw_text_composed(&stale_add, stale_add_text, EMBED_SIZEOF(stale_add_text));
    khw_text_composed(&answered_add, answered_add_text, EMBED_SIZEOF(answered_add_text));
    static SassMachine s_stale_machine;
    check_that(khw_machine_begun(&s_stale_machine, EMBED_NULL, 0ULL, "sm_86") &&
                   khw_form_store(&s_stale_machine, &first_add, first_add_text) &&
                   khw_form_store(&s_stale_machine, &stale_add, stale_add_text) && (s_stale_machine.forms == 2u),
               "final: a form at another encoding that prints another text goes in beside the first");
    check_that(
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = answered_add_text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                   .other = first_add_text, .ci = EMBED_FALSE) &&
            khw_form_store(&s_stale_machine, &answered_add, answered_add_text) && (s_stale_machine.forms == 1u) &&
            (s_stale_machine.form[0].low == 0x0020800700077210ULL) && (s_stale_machine.form[0].run[0].first == 16u),
        "final: an answer at the encoding and relation of a stored form, with the text of an earlier form, stays, "
        "and the earlier form leaves");
    // the forms that the pass lets go: a line of the relation and the encoding of a found form takes that form out. A
    // line of another relation at that encoding takes nothing out
    static SassMachine s_left_machine;
    static const char s_left[] = "ladder.add 0020800700077210 004fca0007ffe2ff\n"
                                 "ladder.take 0000000700077210 004fca0007ffe0ff\n";
    check_that(
        khw_machine_begun(&s_left_machine, EMBED_NULL, 0ULL, "sm_86") &&
            khw_form_store(&s_left_machine, &first_add, first_add_text) &&
            khw_form_store(&s_left_machine, &stale_add, stale_add_text) && (s_left_machine.forms == 2u) &&
            (khw_machine_left(&s_left_machine, (const unsigned char *)s_left, EMBED_SIZEOF(s_left) - 1u) == 1u) &&
            (s_left_machine.forms == 1u) && (s_left_machine.form[0].low == 0x0000000700077210ULL),
        "final: a line of the forms let go takes out the found form of its relation and encoding, and no other");
    check_that(khw_machine_begun(&s_final_machine, EMBED_NULL, 0ULL, "sm_86") && (s_final_machine.forms == 0u) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_final_machine.part,
                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "sm_86", .ci = EMBED_FALSE)),
               "final: where the pass found no machine file, the machine begins with no form, for the part");
    // The branch form as the branch pass writes it. It is the self branch of the `measuring_stick` at a distance of 0.
    // Its one run is the distance, from bit 34 into the high word
    const HandRun branch_runs[1] = {{34u, 81u, 0u, KHW_TYPE_IMMEDIATE}};
    KhwForm branch;
    hand_form(&branch, "frame.branch", 0x0000000000007947ULL, 0x000fc00003800000ULL, branch_runs, 1u);
    check_text(&branch, "BRA 0x0", "a branch form takes its name from the BRA row and prints its distance");
    // The distance prints as its signed count of bytes, as the assembler reads it. The self branch of the
    // `measuring_stick` goes back 16 bytes. The branch at 0x1c0 of the `measuring_stick` holds 0x10 steps
    KhwForm back;
    hand_form(&back, "frame.branch", 0xfffffff000007947ULL, 0x000fc0000383ffffULL, branch_runs, 1u);
    check_text(&back, "BRA -0x10", "a branch back prints its distance as a negative count of bytes");
    KhwForm forward;
    hand_form(&forward, "frame.branch", 0x0000004000007947ULL, 0x000fc00003800000ULL, branch_runs, 1u);
    check_text(&forward, "BRA 0x40", "a branch forward prints its distance as a count of bytes, four to a step");
    static SassMachine s_branch_machine;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_branch_machine, .bytes = EMBED_SIZEOF(s_branch_machine), .val = 0);
    khw_text_composed(&branch, text, EMBED_SIZEOF(text));
    check_that(khw_form_store(&s_branch_machine, &branch, text) && (s_branch_machine.forms == 1u) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_branch_machine.form[0].relation,
                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "frame.branch", .ci = EMBED_FALSE)) &&
                   (s_branch_machine.form[0].runs == 1u) && (s_branch_machine.form[0].run[0].operand == 0u) &&
                   (s_branch_machine.form[0].run[0].first == 34u) && (s_branch_machine.form[0].run[0].last == 81u) &&
                   (s_branch_machine.form[0].run[0].place == 0u),
               "branch: the form is stored under frame.branch, its distance the first operand from bit 34 to 81");
    gate_checks(&s_final_machine);
    qualified_checks();
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "naming_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
