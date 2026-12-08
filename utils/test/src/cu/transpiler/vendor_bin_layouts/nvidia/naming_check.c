// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// naming_check.c: the vendor's writer's texts, checked on forms written by hand (Open 6.4).
//
//   Name     The table names a form by its relation, the count of its sources and its type, none if no type row
//            reads the relation.
//
//   Mark     A take form carries the vendor's mark on the operand at the relation's second word, in any bit order of
//            the operands.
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
//            goes in beside them. Where the pass found no machine file, the machine begins with no form.
//
//     naming_check <mnemonics>
#include "../../../../../../../includes/file_defs/khw/khw_machine_write/khw_machine_write_internal.h"
#include "../../../../../../../includes/platform/platform.h"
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = form, .bytes = sizeof(*form), .val = 0);
    {
        VerbaLinea buffer_line = mmgr_line_over(form->relation, sizeof(form->relation));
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
    khw_text_composed(form, text, sizeof(text));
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_test_machine, .bytes = sizeof(s_test_machine), .val = 0);
    char text[SASS_MACHINE_TEXT];
    khw_text_composed(&add, text, sizeof(text));
    check_that(khw_form_store(&s_test_machine, &add, text), "the add form is stored");
    const SassForm *const form_add = &s_test_machine.form[0];
    check_that((form_add->runs == 4u) && (form_add->run[3].operand == SASS_MACHINE_OPERANDS) &&
                   (form_add->run[0].operand == 0u) && (form_add->run[1].operand == 1u) &&
                   (form_add->run[2].operand == 2u),
               "its three registers are the operands 0 to 2 and the flag is past the operand count");
    khw_text_composed(&take, text, sizeof(text));
    check_that(khw_form_store(&s_test_machine, &take, text), "the take form is stored");
    const SassForm *const form_take = &s_test_machine.form[1];
    check_that((form_take->operands == 3u) && (form_take->mark[2] == SASS_MARK_NEGATE) &&
                   (form_take->mark[1] == SASS_MARK_NONE),
               "its third operand carries the negate mark and its second none");
    khw_text_composed(&dim, text, sizeof(text));
    check_that(khw_form_store(&s_test_machine, &dim, text), "the dim form is stored");
    khw_text_composed(&parameter, text, sizeof(text));
    check_that(khw_form_store(&s_test_machine, &parameter, text), "the parameter form is stored");
    check_that(
        (s_test_machine.forms == 4u) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_test_machine.form[2].relation,
                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "frame.dim", .ci = EMBED_FALSE)) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_test_machine.form[3].relation,
                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "frame.parameter", .ci = EMBED_FALSE)) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_test_machine.form[3].text,
                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "MOV R1, c[0x0][0x170]", .ci = EMBED_FALSE)),
        "a form of the dim form's shape answering another relation is a form of its own, with its own text");
    char placed[SASS_MACHINE_TEXT];
    check_that(sass_text_placed(&s_test_machine.form[3], placed, sizeof(placed)) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = placed, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "MOV {1}, c[0x0][{0}]", .ci = EMBED_FALSE)),
               "and its placed text keeps the constant's bank and names the offset by its place");
    // The disassembler writes a parameter's constant with its base, and the place takes the immediate alone.
    SassForm based = s_test_machine.form[3];
    {
        VerbaLinea buffer_line = mmgr_line_over(based.text, sizeof(based.text));
        mmgr_line_put(&buffer_line, "MOV R1, c[0x0][0x160+0x10]");
        (void)mmgr_line_finish(&buffer_line);
    }
    check_that(sass_text_placed(&based, placed, sizeof(placed)) &&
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
    khw_text_composed(&untied, untied_text, sizeof(untied_text));
    khw_text_composed(&tied, text, sizeof(text));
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
    khw_text_composed(&joined, text, sizeof(text));
    static SassMachine s_joined_machine;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_joined_machine, .bytes = sizeof(s_joined_machine), .val = 0);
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
    check_that(khw_machine_begun(&s_final_machine, (const unsigned char *)s_preverified, sizeof(s_preverified) - 1u,
                                 "sm_86") &&
                   (s_final_machine.forms == 1u) && (s_final_machine.form[0].low == 0x000000070007720cULL) &&
                   (s_final_machine.form[0].high == 0x000fc80003f05100ULL) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_final_machine.form[0].relation,
                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "ladder.apart", .ci = EMBED_FALSE)),
               "final: the machine begins with the form of the machine file");
    check_that(khw_form_store(&s_final_machine, &joined, text) && (s_final_machine.forms == 2u) &&
                   (s_final_machine.form[0].high == 0x000fc80003f05100ULL) &&
                   (s_final_machine.form[1].high == 0x000fda0007f02670ULL),
               "final: the form of the pass goes in beside the form of the machine file");
    check_that(khw_machine_begun(&s_final_machine, NULL, 0ULL, "sm_86") && (s_final_machine.forms == 0u) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_final_machine.part,
                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "sm_86", .ci = EMBED_FALSE)),
               "final: where the pass found no machine file, the machine begins with no form, for the part");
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
