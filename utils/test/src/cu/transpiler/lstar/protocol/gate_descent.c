// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// gate_descent.c: the gate run as the engine's own sift descent, against every arrangement given every case
//
// The gate decides which arrangements satisfy a relation. Here it is the descent that orior runs over any field
// where it can test equality. Each arrangement that chain_build retains against the ladder cases of a relation is an
// alignment. The needle is those cases, and then the words of the sweep of chain_build. The oracle answers whether an
// arrangement gives a case the word that the relation gives it.
//
// The readings follow, each against a ground truth that does not depend on the descent.
//
// Survivors: the descent leaves some arrangements located, and a check of each case verifies them. They equal what
// every arrangement leaves located on every case. Both equal what chain_build retains with its sweep on. With a full
// set of arrangements, each one that the sweep retains gives every case its word.
//
// Depth: a descent with the destroy rule off leaves the same count as one with it on. The descent can stop where the
// best case prunes nothing, and it gives up nothing there. This reading checks that claim.
//
// Cases: the cases that the descent places, which are the ones that decide the relation.
//
// Queries: how many queries a target takes for every arrangement against those cases, by what one answer carries.
//
// The plan reads every case against every survivor at each level, and a good choice needs that work. This host does
// it, against arithmetic that every system that computes agrees about. The target gets questions only on the cases
// that the descent placed.
#include "../../../../../../../includes/file_defs/kdm/kdm.h"
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/engine/nbody/orior/orior.h"
#include "../../../../../../../src/cu/transpiler/lstar/protocol/gate/chain_build.h"
#include "../../../../../../../src/cu/transpiler/lstar/protocol/teacher/run_channel.h"
#include "embed_types.h"
#include "verba_scribo/verba_scribo.h"

#include "memoria_operor/memoria_operor.h"

#define GATE_NEEDLE_MAX (LADDER_CASE_COUNT + CHAIN_SWEEP)
// a descent places at max ORIOR_STEER_ANCHORS cases, and resume chains descents until one places none
#define GATE_DESCENTS_MAX 16u

#define LADDER_TEXT(name_, text_, words_, measured_) text_,
static const char *const s_anchor_text[] = {LADDER_ANCHORS(LADDER_TEXT)};
#undef LADDER_TEXT

// what the oracle reads: the arrangements, every case put to them, and a count of the questions posed
typedef struct
{
    const ChainSet *arrangements;
    PreceptCase given[GATE_NEEDLE_MAX];
    unsigned int expected[GATE_NEEDLE_MAX];
    unsigned int cases;
    unsigned int ladder_cases;
    unsigned long long queries;
} GateField;

static ChainSet s_fitted;
static ChainSet s_swept;
static GateField s_gate;
static embed_u8 s_survivors[CHAIN_MAX];
static embed_u8 s_full_depth[CHAIN_MAX];
static embed_u8 s_one_descent[CHAIN_MAX];

// whether arrangement (corpus_at - needle_at) gives case needle_at the word the relation gives it
static int gate_same_at(const void *field, size_t corpus_at, size_t needle_at)
{
    GateField *const gate = (GateField *)field;
    const Chain *const chain = &gate->arrangements->chain[corpus_at - needle_at];
    unsigned int answered = 0u;
    gate->queries += 1ULL;
    if (precept_value(chain->node, chain->nodes, &gate->given[needle_at], &answered) == 0)
    {
        return 0;
    }
    return (answered == gate->expected[needle_at]) ? 1 : 0;
}

// whether arrangement `at` gives every case the word the relation gives it
static unsigned int gate_matches_every_case(const GateField *gate, unsigned int at)
{
    const Chain *const chain = &gate->arrangements->chain[at];
    for (unsigned int which = 0u; which < gate->cases; which += 1u)
    {
        unsigned int answered = 0u;
        if ((precept_value(chain->node, chain->nodes, &gate->given[which], &answered) == 0) ||
            (answered != gate->expected[which]))
        {
            return 0u;
        }
    }
    return 1u;
}

static unsigned int gate_located(const embed_u8 *survivors, unsigned int length)
{
    unsigned int located = 0u;
    for (unsigned int at = 0u; at < length; at += 1u)
    {
        located += (survivors[at] != 0u) ? 1u : 0u;
    }
    return located;
}

// the ladder's cases for `anchor` into the field, then the words chain_build's sweep puts, from its own seed
static void gate_cases(unsigned int anchor)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_gate, .bytes = sizeof(s_gate), .val = 0);
    s_gate.arrangements = &s_fitted;
    for (unsigned int at = 0u; at < LADDER_CASE_COUNT; at += 1u)
    {
        if (s_ladder_cases[at].anchor == anchor)
        {
            PreceptCase *const given = &s_gate.given[s_gate.ladder_cases];
            given->operands = s_ladder_cases[at].words;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = given->operand, .src = s_ladder_cases[at].word,
                       .bytes = sizeof(unsigned int) * s_ladder_cases[at].words);
            s_gate.expected[s_gate.ladder_cases] = s_ladder_cases[at].expected;
            s_gate.ladder_cases += 1u;
        }
    }
    unsigned int state = 0x9e3779b9u + anchor;
    for (unsigned int at = 0u; at < CHAIN_SWEEP; at += 1u)
    {
        PreceptCase *const given = &s_gate.given[s_gate.ladder_cases + at];
        given->operands = 2u;
        given->operand[0] = ladder_swept(&state);
        given->operand[1] = ladder_swept(&state);
        ladder_answer(anchor, given->operand, 2u, &s_gate.expected[s_gate.ladder_cases + at]);
    }
    s_gate.cases = s_gate.ladder_cases + CHAIN_SWEEP;
}

// queries a set of checks takes when one bit answers whether every check in it passes and a 0 halves the set
static unsigned long long gate_split_queries(const unsigned char *checks, unsigned int first, unsigned int count)
{
    unsigned int every = 1u;
    for (unsigned int at = first; at < (first + count); at += 1u)
    {
        every &= checks[at];
    }
    if ((every != 0u) || (count == 1u))
    {
        return 1ULL;
    }
    const unsigned int half = count / 2u;
    return 1ULL + gate_split_queries(checks, first, half) + gate_split_queries(checks, first + half, count - half);
}

// How many queries a target takes for every arrangement against every case placed, by what one answer carries. One
// check a query; one bit a check, as many as the channel's answer words contain. And one bit over a set, 1 where every
// check in it passes, and the set halves on a 0. The last count comes again with the checks in an order from a seed.
// The places of the checks that fail change what each halved set costs
static void gate_queries_put(unsigned int anchor, unsigned int alignments, const size_t *chosen, unsigned int placed)
{
    static unsigned char s_checks[CHAIN_MAX * GATE_DESCENTS_MAX * ORIOR_STEER_ANCHORS];
    unsigned int checks = 0u;
    unsigned int failing = 0u;
    for (unsigned int arrangement = 0u; arrangement < alignments; arrangement += 1u)
    {
        for (unsigned int at = 0u; at < placed; at += 1u)
        {
            const size_t needle_at = chosen[at];
            // the oracle takes the arrangement as corpus_at - needle_at, and its answer is 0 or 1
            s_checks[checks] = (unsigned char)gate_same_at(&s_gate, (size_t)arrangement + needle_at, needle_at);
            failing += (s_checks[checks] == 0u) ? 1u : 0u;
            checks += 1u;
        }
    }
    if (checks == 0u)
    {
        return;
    }
    const unsigned int bits = RUN_OUT_WORDS * 32u;
    const unsigned long long halved = gate_split_queries(s_checks, 0u, checks);
    unsigned int state = 0x51a7u;
    for (unsigned int at = checks; at > 1u; at -= 1u)
    {
        const unsigned int with = ladder_swept(&state) % at;
        const unsigned char swapped = s_checks[at - 1u];
        s_checks[at - 1u] = s_checks[with];
        s_checks[with] = swapped;
    }
    const unsigned long long drawn = gate_split_queries(s_checks, 0u, checks);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, s_anchor_text[anchor], 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_columns(output_line, checks, 4u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, failing, 1u);
        mmgr_line_put(output_line, " failing: ");
        mmgr_line_decimal_columns(output_line, checks, 4u);
        mmgr_line_put(output_line, " queries at one a check, ");
        mmgr_line_decimal(output_line, (checks + bits - 1u) / bits, 1u);
        mmgr_line_put(output_line, " at one bit a check (");
        mmgr_line_decimal(output_line, bits, 1u);
        mmgr_line_put(output_line, " bits an answer), ");
        mmgr_line_decimal(output_line, halved, 1u);
        mmgr_line_put(output_line, " at one bit a set halved on a 0, ");
        mmgr_line_decimal(output_line, drawn, 1u);
        mmgr_line_put(output_line, " with the checks in a drawn order");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

// the folder that gets a target's half, or NULL where the command line names none
static const char *s_put_folder;

// The questions for a target about `anchor`, to the run's writer in s_put_folder where the command line names one.
// The first file is <anchor>.kdm (kdm.h), with a who line of the descent's first. Each arrangement of the descent is a
// row of it, with the verdict of the descent last: 1 located and 0 out. The second file is <anchor>_cases.txt, the
// cases that the descent placed. Each line holds the two words of a case and the word that the relation gives them.
// A target that runs every arrangement over the placed cases alone leaves located what the descent leaves located
static void gate_put(unsigned int anchor, unsigned int alignments, const size_t *chosen, unsigned int placed)
{
    if (s_put_folder == NULL)
    {
        return;
    }
    static char s_rows_bytes[QRY_WRITER_RING_BYTES / 2ULL];
    const size_t rows_room = sizeof(s_rows_bytes);
    size_t rows = 0u;
    for (unsigned int at = 0u; at < alignments; at += 1u)
    {
        char text[256];
        chain_text(&s_fitted.chain[at], text, sizeof(text));
        rows = verba_textus.put(
            &(VerbaTextusCfg){.out = s_rows_bytes, .cap = rows_room, .at = rows, .text = s_anchor_text[anchor]});
        rows = verba_littera.ch(&(VerbaLitteraCfg){.out = s_rows_bytes, .cap = rows_room, .at = rows, .ch = '\t'});
        rows = verba_numerus.u64(
            &(VerbaNumerusCfg){.out = s_rows_bytes, .cap = rows_room, .at = rows, .val = s_fitted.chain[at].nodes});
        rows = verba_littera.ch(&(VerbaLitteraCfg){.out = s_rows_bytes, .cap = rows_room, .at = rows, .ch = '\t'});
        rows = verba_textus.put(&(VerbaTextusCfg){.out = s_rows_bytes, .cap = rows_room, .at = rows, .text = text});
        rows =
            verba_textus.put(&(VerbaTextusCfg){.out = s_rows_bytes, .cap = rows_room, .at = rows, .text = "\t-\t0\t"});
        rows = verba_numerus.u64(&(VerbaNumerusCfg){
            .out = s_rows_bytes, .cap = rows_room, .at = rows, .val = (s_survivors[at] != 0u) ? 1u : 0u});
        rows = verba_littera.ch(&(VerbaLitteraCfg){.out = s_rows_bytes, .cap = rows_room, .at = rows, .ch = '\n'});
    }
    static KdmFile s_rows;
    const char **lines = NULL;
    unsigned int count = 0u;
    char path[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(path, sizeof(path));
        mmgr_line_put(&buffer_line, s_put_folder);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_put(&buffer_line, s_anchor_text[anchor]);
        mmgr_line_put(&buffer_line, ".kdm");
        (void)mmgr_line_finish(&buffer_line);
    }
    const int put = verba_finis.ok(&(VerbaFinisCfg){.cap = rows_room, .at = rows}) &&
                    kfile_lines_cut(s_rows_bytes, rows, &lines, &count) &&
                    ((count == 0u) || (kfile_lines_put(&s_rows, 0u, lines, count) != 0u)) && kdm_write(&s_rows, path);
    platform_cell_released(lines, platform_place_g_program_owner);
    kdm_free(&s_rows);
    static char s_cases_bytes[QRY_WRITER_RING_BYTES / 2ULL];
    const size_t cases_room = sizeof(s_cases_bytes);
    size_t cases = 0u;
    for (unsigned int at = 0u; at < placed; at += 1u)
    {
        const size_t which = chosen[at];
        const unsigned long long words[3] = {s_gate.given[which].operand[0], s_gate.given[which].operand[1],
                                             s_gate.expected[which]};
        for (unsigned int word = 0u; word < 3u; word += 1u)
        {
            cases = verba_numerus.hex(&(VerbaNumerusCfg){
                .out = s_cases_bytes, .cap = cases_room, .at = cases, .val = words[word], .min = 8u});
            cases = verba_littera.ch(&(VerbaLitteraCfg){
                .out = s_cases_bytes, .cap = cases_room, .at = cases, .ch = (word < 2u) ? ' ' : '\n'});
        }
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(path, sizeof(path));
        mmgr_line_put(&buffer_line, s_put_folder);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_put(&buffer_line, s_anchor_text[anchor]);
        mmgr_line_put(&buffer_line, "_cases.txt");
        (void)mmgr_line_finish(&buffer_line);
    }
    const unsigned long long filed = verba_finis.ok(&(VerbaFinisCfg){.cap = cases_room, .at = cases})
                                         ? qry_member_filed(path, s_cases_bytes, cases)
                                         : 0ULL;
    if (!put || (filed == 0ULL))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_columns(output_line, s_anchor_text[anchor], 8u);
            mmgr_line_put(output_line, " the target's half was not written to ");
            mmgr_line_put(output_line, s_put_folder);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return;
    }
    // printed for the script that runs the descent, which reads the half from the run while the run runs
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, s_anchor_text[anchor], 8u);
        mmgr_line_put(output_line, " the target's half written to ");
        mmgr_line_put(output_line, s_put_folder);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

// one relation measured; 1 where every reading agrees with its ground truth
static unsigned int gate_relation(unsigned int anchor, const LadderQuestion *cases, unsigned int found)
{
    chain_build_cases(&s_fitted, cases, found, 0);
    const unsigned int built = chain_build_cases(&s_swept, cases, found, 1);
    gate_cases(anchor);
    const unsigned int alignments = s_fitted.chains;
    if (alignments == 0u)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_columns(output_line, s_anchor_text[anchor], 8u);
            mmgr_line_put(output_line, " no arrangement fits the ladder's cases, nothing to descend over");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 1u;
    }

    unsigned int truth = 0u;
    for (unsigned int at = 0u; at < alignments; at += 1u)
    {
        truth += gate_matches_every_case(&s_gate, at);
    }

    const OriorField field = {gate_same_at, &s_gate, alignments, s_gate.cases};
    size_t offsets[ORIOR_STEER_ANCHORS];
    size_t chosen[GATE_DESCENTS_MAX * ORIOR_STEER_ANCHORS];
    unsigned int placed = 0u;
    int resume = 0;
    s_gate.queries = 0ULL;
    for (unsigned int descent = 0u; descent < GATE_DESCENTS_MAX; descent += 1u)
    {
        const size_t depth =
            ORIOR_STEER_CALL(orior_steer_spawn_coarms, OriorSteerDescent, .offsets = offsets,
                             .count = ORIOR_STEER_ANCHORS, .survivors = s_survivors, .survivors_length = alignments,
                             .sample_stride = 1u, .any = &field, .resume = resume);
        for (size_t index = 0u; index < depth; index += 1u)
        {
            const size_t at = offsets[index];
            chosen[placed + index] = at;
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  ");
                mmgr_line_put_columns(output_line, s_anchor_text[anchor], 8u);
                mmgr_line_put(output_line, " places case ");
                mmgr_line_decimal_columns(output_line, at, 3u);
                mmgr_line_put(output_line, ", ");
                mmgr_line_put(output_line, (at < s_gate.ladder_cases) ? "a ladder case" : "a sweep word ");
                mmgr_line_put(output_line, ": 0x");
                mmgr_line_hex(output_line, s_gate.given[at].operand[0], 8u);
                mmgr_line_put(output_line, " 0x");
                mmgr_line_hex(output_line, s_gate.given[at].operand[1], 8u);
                mmgr_line_put(output_line, " -> 0x");
                mmgr_line_hex(output_line, s_gate.expected[at], 8u);
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
        }
        placed += (unsigned int)depth;
        resume = 1;
        if (depth == 0u)
        {
            break;
        }
    }
    const unsigned long long planned = s_gate.queries;

    // the find step: every arrangement still located checked against every case
    unsigned int verified = 0u;
    unsigned int lost = 0u;
    for (unsigned int at = 0u; at < alignments; at += 1u)
    {
        const unsigned int matches = gate_matches_every_case(&s_gate, at);
        verified += ((s_survivors[at] != 0u) && (matches != 0u)) ? 1u : 0u;
        lost += ((s_survivors[at] == 0u) && (matches != 0u)) ? 1u : 0u;
    }

    ORIOR_STEER_CALL(orior_steer_spawn_coarms, OriorSteerDescent, .offsets = offsets, .count = ORIOR_STEER_ANCHORS,
                     .survivors = s_one_descent, .survivors_length = alignments, .sample_stride = 1u, .any = &field);
    ORIOR_STEER_CALL(orior_steer_spawn_coarms, OriorSteerDescent, .offsets = offsets, .count = ORIOR_STEER_ANCHORS,
                     .survivors = s_full_depth, .survivors_length = alignments, .sample_stride = 1u, .any = &field,
                     .force_full_depth = 1);
    const unsigned int stopped = gate_located(s_one_descent, alignments);
    const unsigned int continued = gate_located(s_full_depth, alignments);

    // A full set holds the first CHAIN_MAX arrangements that fit the cases. The swept set holds the first CHAIN_MAX
    // that pass the sweep, and the two counts then do not compare. Thus each arrangement of the swept set must give
    // every case the word of the relation
    unsigned int retained = (truth == built) ? 1u : 0u;
    if (s_fitted.over != 0u)
    {
        s_gate.arrangements = &s_swept;
        retained = 1u;
        for (unsigned int at = 0u; at < built; at += 1u)
        {
            retained &= gate_matches_every_case(&s_gate, at);
        }
        s_gate.arrangements = &s_fitted;
    }
    const unsigned int agreed =
        ((lost == 0u) && (verified == truth) && (retained != 0u) && (stopped == continued)) ? 1u : 0u;
    gate_put(anchor, alignments, chosen, placed);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, s_anchor_text[anchor], 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_columns(output_line, alignments, 4u);
        mmgr_line_put(output_line, " fit the ladder, ");
        mmgr_line_decimal_columns(output_line, truth, 4u);
        mmgr_line_put(output_line, " satisfy every case, ");
        mmgr_line_decimal_columns(output_line, built, 4u);
        mmgr_line_put(output_line, " retained by the sweep; ");
        mmgr_line_decimal(output_line, placed, 1u);
        mmgr_line_put(output_line, " case(s) placed, ");
        mmgr_line_decimal_columns(output_line, gate_located(s_survivors, alignments), 4u);
        mmgr_line_put(output_line, " located, ");
        mmgr_line_decimal_columns(output_line, verified, 4u);
        mmgr_line_put(output_line, " verified, ");
        mmgr_line_decimal(output_line, lost, 1u);
        mmgr_line_put(output_line, " lost; stopped ");
        mmgr_line_decimal(output_line, stopped, 1u);
        mmgr_line_put(output_line, " and full depth ");
        mmgr_line_decimal(output_line, continued, 1u);
        mmgr_line_put(output_line, "; ");
        mmgr_line_decimal(output_line, planned, 1u);
        mmgr_line_put(output_line, " questions planned on this host; ");
        mmgr_line_put(output_line, (agreed != 0u) ? "agrees" : "DISAGREES");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    gate_queries_put(anchor, alignments, chosen, placed);
    return agreed;
}

// Each relation measured. With a folder, gate_put writes into it the arrangements of each relation, the verdict of
// the descent on each, and the cases that it placed. A target answers those questions
int program_main(int count, char **words)
{
    s_put_folder = (count > 1) ? words[1] : NULL;
    static LadderQuestion cases[LADDER_CASE_COUNT];
    unsigned int agreed = 1u;
    for (unsigned int anchor = 0u; anchor < (unsigned int)LADDER_ANCHOR_COUNT; anchor += 1u)
    {
        unsigned int found = 0u;
        for (unsigned int at = 0u; at < LADDER_CASE_COUNT; at += 1u)
        {
            if (s_ladder_cases[at].anchor == anchor)
            {
                cases[found] = s_ladder_cases[at];
                found += 1u;
            }
        }
        if ((found == 0u) || (s_ladder_measured[anchor] != 0))
        {
            continue;
        }
        agreed = gate_relation(anchor, cases, found) & agreed;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(
            output_line,
            "\n  every relation: the descent's survivors are the ground truth, and stopping gives up nothing: ");
        mmgr_line_put(output_line, (agreed != 0u) ? "yes" : "NO");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (agreed != 0u) ? 0 : 1;
}
