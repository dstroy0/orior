// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// round_related_check.c: the logic that the state machine of the learner reads its rounds with. The program answers the
// questions of the pool itself, and nothing reaches the part.
//
//   round      khw_round_plain_read keeps each candidate that answers a relation. A candidate that leaves the second
//              word as it was goes again. A guarded read that answers a predicate relation replaces its copy. Where the
//              guarded read answers none, the not bit turns, and the candidate goes a third time.
//
//   kept       khw_related_kept lets go each form with no relation, and the forms after it keep their order.
//
//   probe      khw_probe_place_read gives the place of the first question that answers the second word.
//
//   head       khw_kernel_head_read takes a blob that holds its places, and refuses a short one. The probe place counts
//              from the opening on.
//
//   listed     khw_run_registers_listed sets each run to the two registers, and no other bit moves. khw_bit_turned
//              turns one bit of either word.
//
//   beside     khw_path_beside puts an extension in place of `.khw`, and after a path that has none.
//
//   places     the destination of a ladder form leaves the second word at the first register, and
//              that answers the relation at the second. A third source that gives the second word alone is none.
//
//   special    the register run of a lane form or a block form goes whole to its field of the .ksc. A load keeps its
//              runs.
//
//   merged     the form that the part answers again keeps its encoding, and another form of its shape and relation
//              leaves the machine. A new encoding of a stored shape leaves the stored form as it is.
//
//     round_related_check <the .khw of the part>
#include "../../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the source of the program itself, whose main has a name of its own here
#define program_main khw_learn_main
#include "../../../../../../../src/cu/transpiler/lstar/protocol/khw_learn/khw_learn.c"
#undef program_main

static unsigned int s_checks = 0u;
static unsigned int s_failed = 0u;

// the .ksc beside the machine file that the command line names
static char s_ksc_path[1024];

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

// The question at `at` of the pool, answered on every case of the union by the relation `anchor`. Where `anchor` is
// LADDER_ANCHOR_COUNT, the second word of the case answers it
static void pool_answered(unsigned int at, unsigned int anchor)
{
    const KhwCandidate candidate = {anchor, 0, 0};
    s_pool[at].outcome = RUN_ANSWERED;
    for (unsigned int place = 0u; place < khw_union_cases(); place += 1u)
    {
        const unsigned int *const word = khw_union_word()[place];
        s_pool[at].answered[place] = (anchor != (unsigned int)LADDER_ANCHOR_COUNT)
                                         ? (unsigned long long)khw_candidate_answer(&candidate, word)
                                         : (unsigned long long)word[1];
    }
}

static void round_checked(void)
{
    static KhwAgain s_again;
    static KhwAnswered s_related[4];
    static const unsigned long long s_lows[2] = {0x0000000700077210ULL, 0x000000070007720cULL};
    static const unsigned long long s_highs[2] = {0x004fca0007ffe0ffULL, 0x000fc80000702270ULL};
    khw_union_written();
    khw_round_emptied();
    (void)khw_pooled(KHW_PLACES, 0ULL, 0ULL, khw_union_word(), khw_union_cases());
    (void)khw_pooled(KHW_PLACES, 0ULL, 0ULL, khw_union_word(), khw_union_cases());
    pool_answered(0u, (unsigned int)LADDER_ADD);
    pool_answered(1u, (unsigned int)LADDER_ANCHOR_COUNT);
    const KhwRoundCfg plain = {.pool = s_pool, .lows = s_lows, .highs = s_highs, .frame = EMBED_NULL, .count = 2u};
    unsigned int found = khw_round_plain_read(&plain, s_related, &s_again);
    check_that((found == 2u) && (s_related[0].anchor == (unsigned int)LADDER_ADD) && (s_related[0].low == s_lows[0]) &&
                   (s_related[1].anchor == (unsigned int)LADDER_COPY),
               "round: an add and a copy answer a relation, in their order");
    check_that((s_again.count == 1u) && (s_again.none == 0u) && (s_again.plain_place[0] == 1u) &&
                   (s_again.low[0] == s_lows[1]) && (s_again.high[0] == s_highs[1]) && (s_again.turned_count == 0u),
               "round: the copy alone goes again, with the place of its plain read");

    // the guarded read answers none, and the not bit at 90 of the form turns
    s_again.not_place[0] = 90u;
    pool_answered(0u, (unsigned int)LADDER_ANCHOR_COUNT);
    check_that((khw_round_guarded_read(s_pool, &s_again, 2u, s_related, &found) == 0u) && (found == 2u) &&
                   (s_again.turned_count == 1u) && (s_again.turned[0] == 0u) &&
                   (s_again.high[0] == (s_highs[1] ^ (1ULL << 26u))),
               "round: a guarded read that answers none goes again with its not bit turned");
    pool_answered(0u, (unsigned int)LADDER_LESS);
    check_that((khw_round_turned_read(s_pool, &s_again, 2u, s_related, &found) == 1u) && (found == 2u) &&
                   (s_related[1].anchor == (unsigned int)LADDER_LESS) && (s_related[1].high == s_again.high[0]),
               "round: the turned read that answers less replaces the copy, with the encoding that it read");

    // a candidate with no plain read takes a new place
    s_again.plain_place[0] = 2u;
    s_again.not_place[0] = KHW_NOT_NONE;
    s_again.turned_count = 0u;
    check_that((khw_round_guarded_read(s_pool, &s_again, 2u, s_related, &found) == 1u) && (found == 3u) &&
                   (s_related[2].anchor == (unsigned int)LADDER_LESS) && (s_again.turned_count == 0u),
               "round: a guarded answer of a candidate with no plain read goes in after the related forms");

    s_related[1].anchor = (unsigned int)LADDER_ANCHOR_COUNT;
    s_related[2].low = 0x0000000000000abcULL;
    check_that((khw_related_kept(s_related, found) == 2u) && (s_related[0].low == s_lows[0]) &&
                   (s_related[1].low == 0x0000000000000abcULL),
               "kept: a form with no relation goes, and the form after it takes its place");
    khw_round_emptied();
}

static void probe_checked(void)
{
    static const unsigned int s_case[1][2] = {{3u, 5u}};
    static const unsigned int s_place_of[4] = {0u, 4u, 6u, 9u};
    khw_round_emptied();
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        (void)khw_pooled(KHW_PLACES, 0ULL, 0ULL, s_case, 1u);
        s_pool[at].outcome = RUN_ANSWERED;
        s_pool[at].answered[0] = 5ULL;
    }
    s_pool[1].answered[0] = 9ULL;
    check_that(khw_probe_place_read(s_pool, 1u, 4u, s_place_of, 5u, 77u) == 6u,
               "probe: the first question from the start that answers the second word gives its place");
    s_pool[2].outcome = RUN_NO_CHANNEL;
    check_that(khw_probe_place_read(s_pool, 1u, 4u, s_place_of, 5u, 77u) == 9u,
               "probe: a question that did not reach the part gives no place");
    check_that(khw_probe_place_read(s_pool, 1u, 2u, s_place_of, 5u, 77u) == 77u,
               "probe: no question that answers the second word gives the place of none");
    khw_round_emptied();
}

static void head_checked(void)
{
    static unsigned char s_blob[EMBED_SIZEOF(KernelBlobHead) + (3u * KHW_INSTRUCTION)];
    KernelBlobHead head = {.places = 3u, .registers = 8u, .from = 1u, .place = 2u};
    KernelBlobHead read;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_blob, .src = &head, .bytes = EMBED_SIZEOF(head));
    check_that(khw_kernel_head_read(s_blob, EMBED_SIZEOF(s_blob), &read) && (read.places == 3u) && (read.from == 1u) &&
                   (khw_kernel_head_probe(&read) == 1u),
               "head: a blob that holds its places reads, with the probe place counted from the opening on");
    check_that(!khw_kernel_head_read(s_blob, EMBED_SIZEOF(s_blob) - 1u, &read) &&
                   !khw_kernel_head_read(s_blob, EMBED_SIZEOF(head) - 1u, &read),
               "head: a blob short of its places or of its head does not read");
    head.place = 0u;
    check_that(khw_kernel_head_probe(&head) == 2u, "head: a probe place before the opening names none");
    head.place = KERNEL_BLOB_PLACE_NONE;
    check_that(khw_kernel_head_probe(&head) == 2u, "head: a head with no probe place names none");
    head.from = 3u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_blob, .src = &head, .bytes = EMBED_SIZEOF(head));
    check_that(!khw_kernel_head_read(s_blob, EMBED_SIZEOF(s_blob), &read),
               "head: an opening past the places does not read");

    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    s_blob[KHW_INSTRUCTION] = 0x34u;
    s_blob[KHW_INSTRUCTION + 1u] = 0x12u;
    s_blob[KHW_INSTRUCTION + 8u] = 0x78u;
    khw_place_read(s_blob, 1u, &low, &high);
    check_that((low == 0x1234ULL) && (high == 0x78ULL), "head: a place reads as two words, the low byte first");
}

static void listed_checked(void)
{
    static KhwSettingTable s_listed;
    KhwAnswered form;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &form, .bytes = EMBED_SIZEOF(form), .val = 0);
    form.low = 0x1200000000ff0034ULL;
    form.high = 0x56000000000000ffULL;
    form.runs = 2u;
    form.first[0] = 16u;
    form.last[0] = 23u;
    form.first[1] = 64u;
    form.last[1] = 71u;
    khw_run_registers_listed(&form, &s_listed);
    check_that((s_listed.count == 4u) && (s_listed.low[0] == 0x1200000000000034ULL) &&
                   (s_listed.low[1] == 0x1200000000070034ULL) && (s_listed.high[0] == form.high) &&
                   (s_listed.high[1] == form.high),
               "listed: the run in the low word goes to the first register, then to the second");
    check_that((s_listed.high[2] == 0x5600000000000000ULL) && (s_listed.high[3] == 0x5600000000000007ULL) &&
                   (s_listed.low[2] == form.low) && (s_listed.low[3] == form.low),
               "listed: the run in the high word does the same");
    form.runs = 0u;
    khw_run_registers_listed(&form, &s_listed);
    check_that(s_listed.count == 0u, "listed: a form with no run lists nothing");
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    khw_bit_turned(&form, 12u, &low, &high);
    check_that((low == (form.low ^ 0x1000ULL)) && (high == form.high), "listed: bit 12 turns in the low word");
    khw_bit_turned(&form, 64u, &low, &high);
    check_that((low == form.low) && (high == (form.high ^ 1ULL)), "listed: bit 64 turns in the high word");
}

// The two answers of one field of the ladder form that `form` holds, read alone. `first` is the answer with the field
// at the first register, and `second` is the answer at the second. The return is the place that the field gets
static unsigned int ladder_place(const KhwAnswered *form, unsigned long long first, unsigned long long second)
{
    static const unsigned int s_case[1][2] = {{3u, 5u}};
    KhwAnswered read = *form;
    KhwStaged stage;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &stage, .bytes = EMBED_SIZEOF(stage), .val = 0);
    stage.word[0][0] = 3u;
    stage.word[0][1] = 5u;
    khw_round_emptied();
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        (void)khw_pooled(KHW_PLACES, 0ULL, 0ULL, s_case, 1u);
        s_pool[at].outcome = RUN_ANSWERED;
        s_pool[at].answered[0] = (at == 0u) ? first : second;
    }
    khw_ladder_registers_read(&read, s_pool, &stage);
    khw_round_emptied();
    return (read.runs == 1u) ? read.place[0] : KHW_RUNS;
}

// The fields of `IADD3 R7, -R0, R7, RZ`, a take that reads its words swapped, over the case (3, 5). It answers 2
static void ladder_places_checked(void)
{
    KhwAnswered form;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &form, .bytes = EMBED_SIZEOF(form), .val = 0);
    form.low = 0x0000000700077210ULL;
    form.high = 0x004fca0007ffe1ffULL;
    form.anchor = (unsigned int)LADDER_TAKE;
    form.frame = (unsigned int)FRAME_RELATION_COUNT;
    form.wide = (unsigned int)WIDE_RELATION_COUNT;
    form.swapped = 1;
    form.runs = 1u;
    form.first[0] = 16u;
    form.last[0] = 23u;
    khw_part_fields_begun(s_ksc_path);
    check_that(ladder_place(&form, 5ULL, 2ULL) == 2u, "places: the field that writes the result is the destination");
    form.first[0] = 64u;
    form.last[0] = 71u;
    check_that(ladder_place(&form, 5ULL, 7ULL) == KHW_PLACE_NONE,
               "places: a third source that gives the second word at one register has no place");
}

static void special_register_checked(void)
{
    KhwAnswered form;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &form, .bytes = EMBED_SIZEOF(form), .val = 0);
    form.low = 0x0000000000077919ULL;
    form.high = 0x000e280000002500ULL;
    form.frame = (unsigned int)FRAME_BLOCK;
    form.runs = 2u;
    form.first[0] = 16u;
    form.last[0] = 23u;
    form.place[0] = 0u;
    form.first[1] = 72u;
    form.last[1] = 76u;
    form.place[1] = KHW_PLACE_NONE;
    KhwAnswered load = form;
    load.frame = (unsigned int)FRAME_LOAD;
    khw_special_register_whole(&form);
    check_that((form.runs == 2u) && (form.first[1] == 72u) && (form.last[1] == 79u) &&
                   (form.place[1] == KHW_PLACE_NONE) && (form.last[0] == 23u) && (form.place[0] == 0u) &&
                   (khw_run_read(form.low, form.high, form.first[1], form.last[1]) == 37ULL),
               "special: the run of the special register goes whole to its field, and names R37");
    khw_special_register_whole(&load);
    check_that((load.runs == 2u) && (load.last[1] == 76u), "special: a load keeps its runs");
}

// the instruction `text` stored in `machine` at the encoding of `low` and `high`, as an answer of frame.lane. The
// return is the place of its form
static unsigned int lane_taken(SassMachine *machine, const char *text, unsigned long long low, unsigned long long high)
{
    SassForm *taken = EMBED_NULL;
    if (!sass_machine_take_related(machine, text, low, high, "frame.lane", &taken) || (taken == EMBED_NULL))
    {
        return SASS_MACHINE_FORMS;
    }
    VerbaLinea relation = mmgr_line_over(taken->relation, EMBED_SIZEOF(taken->relation));
    mmgr_line_put(&relation, "frame.lane");
    (void)mmgr_line_finish(&relation);
    return (unsigned int)(taken - machine->form);
}

static void merged_checked(void)
{
    static SassMachine s_merged;
    const unsigned long long low = 0x0000000000077919ULL;
    const unsigned long long asked = 0x000e240000002100ULL;
    const unsigned long long other = 0x000e280000002100ULL;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_merged, .bytes = EMBED_SIZEOF(s_merged), .val = 0);
    check_that((lane_taken(&s_merged, "S2R R7", low, asked) == 0u) &&
                   (lane_taken(&s_merged, "S2R R7, R0", low, other) == 1u) && (s_merged.forms == 2u),
               "merged: two shapes of one relation are two forms");
    check_that((lane_taken(&s_merged, "S2R R7, R33", low, asked) == 0u) && (s_merged.forms == 1u) &&
                   (s_merged.form[0].high == asked) && (s_merged.form[0].operands == 2u),
               "merged: the question that the part answers again stays, and the other form of its shape leaves");
    check_that((lane_taken(&s_merged, "S2R R7, R0", low, other) == 0u) && (s_merged.forms == 1u) &&
                   (s_merged.form[0].high == asked),
               "merged: a new encoding of a stored shape leaves the stored form as it is");
}

// 1 where the path beside `machine_path` with the extension `.ksc` is `beside`
static int path_is(const char *machine_path, const char *beside)
{
    char path[64];
    khw_path_beside(machine_path, ".ksc", path, EMBED_SIZEOF(path));
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = beside,
                      .ci = EMBED_FALSE) != 0;
}

int program_main(int argc, char **argv)
{
    check_that(argc >= 2, "places: the .khw of the part is on the command line");
    khw_path_beside((argc >= 2) ? argv[1] : "", ".ksc", s_ksc_path, EMBED_SIZEOF(s_ksc_path));
    round_checked();
    probe_checked();
    head_checked();
    listed_checked();
    ladder_places_checked();
    special_register_checked();
    merged_checked();
    check_that(path_is("table/sm_86.khw", "table/sm_86.ksc"), "beside: the extension goes in place of .khw");
    check_that(path_is("table/sm_86", "table/sm_86.ksc"), "beside: a path with no .khw takes the extension after it");
    check_that(path_is(".khw", ".khw.ksc"), "beside: a path of .khw alone keeps it");
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "round_related_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
