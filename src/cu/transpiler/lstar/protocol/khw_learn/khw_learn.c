// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// khw_learn.c: a part's forms learned from queries of the part, and its .khw written from the answers
//
//     orior_khw_learn <part> <path.khw> <layout> <mnemonics> <fields> <machine writer> [<rounds>] -- <carrier word>...
//
// Every form in the file that this writes is there because the part answered for it (P8). Nothing reads a listing, a
// disassembler or a table of operations of the vendor. The part gets code and cases over the run channel
// (run_channel.h). The host computes the same cases from the relations of the ladder (ladder.h). A form enters the
// file where the answer of the part and the answer of the host agree on every case of one relation.
//
// The kernel is the code that the container already holds, the one that the system accepted (the container rows of
// the layout, `layout` above). It loads the first two words of a case into two registers, computes one instruction,
// and stores the result as the answer of the case. That one instruction is the position, and the program queries
// which place of the kernel it is at. It puts the kernel with the encoding of its unreached places in each place.
// The place whose answer comes back as the second word of the case is the position. Nothing then wrote the register
// that the kernel stores.
//
// The first question is the own relation of the kernel. It puts the kernel that the system accepted over every case of
// each relation of the ladder. Every instruction of the kernel waits on all six barriers, with no other change. It
// also times the launches of the one that answers, which gives the time that the part takes to run it. Every later
// question comes from what that one answered.
//
// What the program queries of a form, in order:
//
//   - the relation: the form put over every case of each relation of the ladder, with both orders of the two words of
//     the case. The relation that every case answers is the relation of the form. The order that answered is the order
//     in which it reads its operands. A form that answers no relation on every case stays out of the file.
//   - the fields: each bit from 12 to 104 turned one at a time, with the key and the own word of the scheduler left
//     alone (P9). The program records the runs of adjacent bits whose turn changes the answer. The program sets a run
//     to the number of each of the two registers that hold a case word. It answers two different words where it
//     carries a register, and one word where it does not. Thus the run of an operand answers two words, and the run of
//     a modifier answers one.
//   - the places of the runs: the destination is the run whose value leaves the answer at the second word of the
//     case. A run that answers the relation at one register, and the relation over the word of that
//     register twice at the other, reads that word. Each run keeps its place in the tuple of the relation: the words in
//     their order and then the answer, as 1,1 -> 2 shows them. A run that neither test reads keeps none.
//   - the name: the program makes no name. The protocol records the relation answered, how many sources the fields
//     found, and whether the answers read the form as signed. The writer of the vendor (`machine writer` above, run
//     through the interface) names it from its own table (mnemonic_nvidia.tsv) and writes it.
//
// Then the program widens the forms found. It turns each bit outside every run, the key and the word of the scheduler.
// Then it queries the relation of the turned encoding from the top. A turn that answers a relation is a form of its
// own. The widening repeats over what it finds for `rounds` rounds, 1 where the caller gives none.
//
// The gate on the host (cubin_safe.h) reads every question against the .khw that the writer of the vendor arranges.
// Thus the program writes that file before it queries, and passes the same path to the carrier. The writer of the
// vendor runs in a gate mode or a final mode. The gate mode stores every place of the kernel whole under its own
// encoding. Thus the gate reads a question against what the part already ran. The final mode stores at the end
// only the forms that the part named.
#include "../../../../../../includes/file_defs/kernel_blob/assembled_blob.h"
#include "../../../../../../includes/file_defs/kernel_blob/kernel_blob.h"
#include "../../../../../../includes/file_defs/khw/khw_write/khw_write.h"
#include "../../../../../../includes/file_defs/krf/krf.h"
#include "../../../../../../includes/file_defs/ksc/ksc.h"
#include "../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../includes/file_defs/vendor_writer_run.h"
#include "../../../../../../includes/parsers/line_read.h"
#include "../../../../../../includes/parsers/who.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/transpiler/transpiler_frame_relation/transpiler_frame_relation_calls.h"
#include "../../../../../../includes/transpiler/transpiler_ladder/transpiler_ladder_calls.h"
#include "../../../../../../includes/transpiler/transpiler_wide_relation/transpiler_wide_relation_calls.h"
#include "../../../vendor_bin_layouts/container_layout.h"
#include "../../../vendor_bin_layouts/nvidia/cubin_safe.h"
#include "../../../vendor_bin_layouts/nvidia/sass_machine.h"
#include "../gate/survivors.h"
#include "../order/scheduler.h"
#include "../query/answer_read.h"
#include "../teacher/run_channel.h"
#include "frame_relation.h"
#include "khw_learn_internal.h"
#include "wide_relation.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_scribo.h"

static int khw_answers_written(void);
static int khw_forms_work_written(void);
// The `count` forms at `left`, passed to the run as KHW_LEFT_NAME. Each is a line `<relation> <low> <high>`, the
// encoding in hex. The result is 1, or 0 with the reason printed
static int khw_forms_left_written(const KhwLeft *left, unsigned int count);
static unsigned int khw_forms_read(const char *name);
static int khw_form_listed(const unsigned char *bytes, unsigned long long size, unsigned long long low,
                           unsigned long long high);

// the path that the program writes the file to, and the part named in it. Then the container layout and the table of
// the vendor that the writer of the vendor gets, and the writer of the vendor itself
static const char *s_path;

static const char *s_part;

static const char *s_layout;

static const char *s_mnemonics;

static const char *s_machine_writer;

// the forms the part answered for, each with the relation it answered
static KhwAnswered s_named[KHW_FORMS];

static unsigned int s_names;

static void khw_run_write(unsigned long long *low, unsigned long long *high, unsigned int first, unsigned int last,
                          unsigned long long value);
static void khw_code_put(unsigned char *code, unsigned int place, unsigned long long low, unsigned long long high);
static int khw_question_put(const unsigned int word[][2], unsigned int count, unsigned int place,
                            unsigned long long *answered);
static void khw_round_carried(void);
// 1 where each question of s_pool from `at`, `count` of them, reached the part, and 0 where one came back
// RUN_NO_CHANNEL. A halt or a stop of the run gives that outcome to each question after it (run_channel.h)
static int khw_round_reached(unsigned int at, unsigned int count);
static unsigned int khw_anchor_cases(unsigned int anchor, int swapped, unsigned int word[][2], unsigned int *plain,
                                     unsigned int *signed_read);
// whether the questions put now are predicate ones, the store after the probe place guarded by P0 (khw_kernel_put)
static void khw_store_guarded(int on);
static int khw_store_is_guarded(void);
// The listing seed `low` and `high` as a seed of the listed frame round. Its key is that of the kept frame load or
// store, and its qualifier masks `qualifier_low` and `qualifier_high` hold a bit. The seed is the kept form with the
// bits of the masks from the listing. The return is 1, or 0 with the seed as it was where no kept form has the key or
// the seed is the kept form
static int khw_frame_qualified_seeded(unsigned long long *low, unsigned long long *high,
                                      unsigned long long qualifier_low, unsigned long long qualifier_high);
static int khw_relation_queried(unsigned long long low, unsigned long long high, KhwAnswered *form);
static int khw_first_round(KhwAnswered *kernel, unsigned int *place, unsigned long long *nanoseconds);
static void khw_turns_queried(KhwAnswered *form, const unsigned int word[1][2]);
static unsigned int khw_forms_in_phase(unsigned int phase, KhwAnswered **forms);
static unsigned int khw_forms_placed_twice(KhwAnswered **forms, unsigned int count);
// Each form of the machine file that the pass keeps and khw_form_kept_asked takes, put into the working set as a
// classified form. The call queries its relation first: the frame relation of a frame form
// (khw_frame_relation_queried), and the relation of the ladder for any other form. The form goes in at the relation and
// the encoding that the part answers, with the runs of its line. Where khw_form_kept_left takes its line, the line goes
// into KHW_LEFT_NAME, and the final mode takes it out of the machine file. The registers pass then reads the fields of
// the form whole (khw_forms_parted). The return is the count put in
static unsigned int khw_forms_kept_queried(void);
static unsigned int khw_comparisons_void(KhwAnswered **forms, unsigned int count);
static void khw_plan_passed(const char *pass, unsigned long long questions);
static unsigned int khw_fields_turns(KhwAnswered *const *forms, unsigned int count);
// the turn cases that the program turns `form` over: one, or for a predicate form each of khw_predicate_case
static unsigned int khw_turning_cases(const KhwAnswered *form);
static unsigned int khw_fields_registers(KhwAnswered *const *forms, unsigned int count);
static int khw_form_queried(unsigned long long low, unsigned long long high);
static unsigned int khw_seeds_queried(const char *name);
static unsigned int khw_widened(unsigned int from, int discover);
static unsigned int khw_costs_queried(const char *path);
// the round's line on the console: its count of questions and the clocks the channel spent on it since `before`
static void khw_round_printed(unsigned int count, const unsigned long long before[4]);
static void khw_fields_written(const char *path);
static void khw_enumerate(unsigned int place, const char *forms);
static int khw_named_already(unsigned long long low, unsigned long long high);
// the narrowest field of the instruction word, as the .ksc of the part gives them, that holds the bits `first` to
// `last`. The return is 1 with its name, into `name` of `room` bytes, its first bit and its width. It is 0 where the
// .ksc gives none that does
static int khw_field_covering(unsigned int first, unsigned int last, char *name, size_t room, unsigned int *field_first,
                              unsigned int *field_bits);
static int khw_field_read(const char *name, unsigned int *first, unsigned int *bits);
// the fields of the instruction word the part's .ksc gives, each its first bit and its width, into `first` and
// `bits`, which have room for `room`: their count
#define KHW_FIELDS 32u
static unsigned int khw_fields_listed(unsigned int *first, unsigned int *bits, unsigned int room);
static unsigned int khw_frame_pooled(unsigned long long low, unsigned long long high, const unsigned int word[][2],
                                     unsigned int count);
static void khw_frame_stalled(unsigned long long *low, unsigned long long *high);
static int khw_frame_of(const RunQuestion *question, KhwAnswered *form);
// The frame relation of the encoding `low` and `high`, queried in a round of its own. The round holds the question of
// nothing, then the encoding at the probe place over the frame cases, as the frame round puts a place. The call reads
// the relation into `form` (khw_frame_of). The return is 1 where the encoding answers a frame relation, else 0
static int khw_frame_relation_queried(unsigned long long low, unsigned long long high, KhwAnswered *form);
// The runs of the frame form that the pass keeps for the wide frame relation `relation` (khw_frame_runs_kept). That
// form is the load for the wide load, and the store for the wide store. The return is the count of runs, or 0 where
// the relation is neither of the two or the pass keeps no such form
static unsigned int khw_wide_frame_kept(unsigned int relation, unsigned long long *low, unsigned long long *high,
                                        unsigned int *first, unsigned int *last, unsigned int *place,
                                        unsigned int *type);
static void khw_frame_addresses_read(KhwAnswered *form, unsigned int at, const KhwStaged *stage);
static void khw_frame_registers_read(KhwAnswered *form, unsigned int at, const KhwStaged *stage);
static void khw_frame_cases_written(void);
static void khw_frame_nothing_read(const RunQuestion *question);
static unsigned int khw_probe_fields(unsigned int *first, unsigned int *bits);
// The value of the last row `run answers <value> <question>` of the .ksc at `ksc`, with the question that starts with
// `question`, put in `*value`. The return is 1, or 0 where the part did not answer the question
static int khw_run_answer(const char *ksc, const char *question, unsigned long long *value);
// the bits of a register's number, from the `register last` row of the .ksc at `ksc`, or 0 where it has none
static unsigned int khw_register_bits(const char *ksc);
// The stale pass (learn stale). The texts come from the part's ruleset at `krs_path` and the fixed registers of the
// schema at `schema_path`. The vendor's writer assembles them. A question goes to the part for each load at each count
// of links. The rows go in the .ksc at `ksc_path`. The result is the exit code of the program
static int khw_stale_run(const char *ksc_path, const char *krs_path, const char *schema_path);

// The late pass (learn late). For each load of the part's ruleset, a whole code reads the result of the load as data
// after the longest stall, with no barrier. A read that comes back with the word in the register before the load is
// late. The texts come from the part's ruleset at `krs_path` and the fixed registers of the schema at
// `schema_path`. Each row goes in the .ksc at `ksc_path`: `run answers <late> late <operation> <reads>`. The result is
// the exit code of the program
static int khw_late_run(const char *ksc_path, const char *krs_path, const char *schema_path);

// The branch pass (learn branch). A whole code sets a register, branches with no guard, and sets it again at the place
// after the branch. The branch word is the self branch of the `measuring_stick` with its distance set. A distance of 0
// runs the second set, and a distance over that place skips it. The texts come as for khw_late_run, and each row goes
// in the .ksc at `ksc_path`: `run answers <taken> branch <distance> <reads>`. The result is the exit code of the
// program
static int khw_branch_run(const char *ksc_path, const char *krs_path, const char *schema_path);

// The reach pass (learn reach). A whole code of the fewest registers stores one word from each thread. At each count
// below the least count that the .ksc at `ksc_path` answers, the register of the word walks down from the count. The
// highest register that answers gives the reach of the count. The texts come as for khw_late_run, and each row goes
// in that .ksc: `run answers <past> register past <count>`. The result is the exit code of the program
static int khw_reach_run(const char *ksc_path, const char *krs_path, const char *schema_path);

// how many registers a thread of the kernel uses, read with the kernel
static unsigned int s_registers;

// the kernel, the code of the question written from it, and how many places it holds. Then the place of the probe, and
// the encoding that its unreached places hold
static unsigned char s_kernel_text[KHW_PLACES * KHW_INSTRUCTION];

static unsigned char s_code[KHW_PLACES * KHW_INSTRUCTION];

static unsigned int s_kernel_places;

// the places of the kernel before the place where the least opening starts. The program drops them from the code of
// every question, and puts them as candidates of the frame round as it puts the kept ones. The part ran each of them
static unsigned char s_opening_text[KHW_PLACES * KHW_INSTRUCTION];

static unsigned int s_opening_places;

// the probe place among the retained places where the kernel listing names it, the part's answer in its .ksc, and
// s_kernel_places where it names none
static unsigned int s_kernel_probe_place;

static unsigned int s_probe_place;

static unsigned long long s_unreached_low;

static unsigned long long s_unreached_high;

// the layout of the instruction word, and the fields that the .ksc of the part gets (sass_nvidia.tsv). Then the .ksc
// beside the machine file, which stores the answers of the part to the walks
static const char *s_fields;

static char s_ksc_path[1024];

// One question, and its rows at the max count of cases. Then how many the run put, and the launches that the program
// times the question over, 0 for none
static RunQuestion s_question;

static unsigned long long s_query_count;

static unsigned int s_launches;

// One round's questions, SCHEDULER_ROUND_MAX at max, each with the code it carries, how many it settles and its
// place in the round. How many the round contains
static RunQuestion s_pool[SCHEDULER_ROUND_MAX];

static unsigned int s_pooled;

// The cases that the program reads a relation over, written once. They are every two-word case of every relation of
// the ladder that is no measure, in both orders, each once. Then come the candidates: each such relation, with its
// words read in order or swapped. Where a case of it reads two ways, the program reads it signed beside plain
static unsigned int s_union_word[GATE_CASES][2];

static unsigned int s_union_cases;

static KhwCandidate s_candidate[GATE_CANDIDATES];

static unsigned int s_candidates;

// the frame's cases: the union's cases taken round over FRAME_CASES threads, written once
static unsigned int s_frame_word[FRAME_CASES][2];

// The pool of the program. A round of questions and its rows are static tables at their bounds, and the pool holds none
// of them. The record of the part keeps one place for each record, and its bytes stay where the run holds them. The
// records that each pass writes grow on the movable tier
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

// the passes of the program, which program_main runs. The result is the exit code of the program
static int khw_learn_run(int count, char **word)
{
    int split = 0;
    while ((split < count) && (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word[split],
                                           .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "--", .ci = EMBED_FALSE)))
    {
        split += 1;
    }
    if ((split < 7) || (split >= count) || ((count - split) < 2))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "orior_khw_learn <part> <path.khw> <layout> <mnemonics> <fields> <machine "
                                       "writer> [<rounds>] -- <carrier word>...");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }
    s_part = word[1];
    s_path = word[2];
    s_layout = word[3];
    s_mnemonics = word[4];
    s_fields = word[5];
    s_machine_writer = word[6];
    // [<rounds>]. Two options serve a dry run away from the part:
    //   - [--position <n>] gives the position whose questions go to the disassembler of the vendor;
    //   - [--forms <name>] gives the blob of the run that holds the forms that a prior run learned. The program starts
    //     from them in place of the learn loop (khw_enumerate).
    // The passes of the split over the working set:
    //   - [--discover] widens it a round and keeps what it finds, with its fields not queried;
    //   - [--turns] queries the turns of what a discover left;
    //   - [--registers] queries the register-runs that the turns found;
    //   - [--costs] times every form that the machine file names on the timer register (P6). It stores the cost and
    //     spread of each in the .ksc of the part.
    //   - [--stale <schema>] counts the stale reads of a word that another block wrote, through each load, over a
    //     delay. The forms come from the part's ruleset, and the fixed registers from the ruleset `<schema>`.
    //   - [--late <schema>] asks which loads of the part's ruleset come back late, with the forms filled as for
    //     --stale (khw_late_run).
    //   - [--branch <schema>] asks whether a branch that every thread takes goes over the place that it names, with
    //     the forms filled as for --stale (khw_branch_run).
    //   - [--reach <schema>] asks how far a code reaches at each count below the least count that the .ksc answers.
    //     The forms fill as for --stale (khw_reach_run).
    // A cross-check reads the questions of each round before the carry (run_channel.h). The turns or register-runs of
    // a form reach the part only after the vendor read them
    unsigned int rounds = 1u;
    unsigned int enumerate = 0xffffffffu;
    const char *forms = NULL;
    // [--seeds <name>] with --discover: the blob of the run that holds encodings to query the relation of. Each is a
    // line `<low> <high>` in hex, as a reader of a listing of the vendor writes them (orior_sass_listing_seeds). Q17
    // names the question, and the part answers it. Each encoding that answers a ladder relation is a discovered form,
    // and the program skips the others
    const char *seeds = NULL;
    int discover = 0;
    int turns = 0;
    int registers = 0;
    int costs = 0;
    const char *stale = NULL;
    const char *late = NULL;
    const char *branch = NULL;
    const char *reaching = NULL;
    for (int at = 7; at < split; at += 1)
    {
        if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "--position", .ci = EMBED_FALSE)) &&
            ((at + 1) < split))
        {
            enumerate = (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = word[at + 1], .end = NULL,
                                                 .base = 10);
            at += 1;
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--forms", .ci = EMBED_FALSE)) &&
                 ((at + 1) < split))
        {
            forms = word[at + 1];
            at += 1;
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--seeds", .ci = EMBED_FALSE)) &&
                 ((at + 1) < split))
        {
            seeds = word[at + 1];
            at += 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--discover", .ci = EMBED_FALSE))
        {
            discover = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--turns", .ci = EMBED_FALSE))
        {
            turns = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--registers", .ci = EMBED_FALSE))
        {
            registers = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--costs", .ci = EMBED_FALSE))
        {
            costs = 1;
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--stale", .ci = EMBED_FALSE)) &&
                 ((at + 1) < split))
        {
            stale = word[at + 1];
            at += 1;
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--late", .ci = EMBED_FALSE)) &&
                 ((at + 1) < split))
        {
            late = word[at + 1];
            at += 1;
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--branch", .ci = EMBED_FALSE)) &&
                 ((at + 1) < split))
        {
            branch = word[at + 1];
            at += 1;
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--reach", .ci = EMBED_FALSE)) &&
                 ((at + 1) < split))
        {
            reaching = word[at + 1];
            at += 1;
        }
        else
        {
            rounds =
                (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = word[at], .end = NULL, .base = 10);
        }
    }
    if (!khw_kernel_read())
    {
        return 1;
    }
    // the file of the gate, written before the queries. The writer of the vendor sets out the places of the kernel, and
    // the carrier reads the questions of every round against them. The machine file that the pass finds is kept first.
    // A pass that finds none writes the first one. A pass whose run did not take the found file stops, because its
    // final run would lose the forms of that file
    if (khw_machine_kept(s_path) < 0)
    {
        return 1;
    }
    if (!khw_vendor_run("gate", KHW_FORMS_NAME))
    {
        return 1;
    }
    const char *carrier[KHW_CARRIER_WORDS];
    unsigned int words = 0u;
    for (int at = split + 1; (at < count) && (words < ((sizeof(carrier) / sizeof(carrier[0])) - 1u)); at += 1)
    {
        carrier[words] = word[at];
        words += 1u;
    }
    carrier[words] = NULL;
    if (!run_channel_open(carrier, 60000000ULL))
    {
        return 1;
    }
    // R beside the machine file, its .kqr. Thus the program puts no question to the part again that the part answered
    char record[1024];
    const size_t stem =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_path, .cap = PLATFORM_TEXT_TO_TERMINATOR) -
        (((EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_path, .cap = PLATFORM_TEXT_TO_TERMINATOR) > 4u) &&
          (EMBED_CALL(
              cellul.eq, CatenaFinitaCfg,
              .src = s_path +
                     EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_path, .cap = PLATFORM_TEXT_TO_TERMINATOR) - 4u,
              .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".khw", .ci = EMBED_FALSE)))
             ? 4u
             : 0u);
    // how far a container's code reaches, from the .ksc beside the machine file, for a register refusal the cross gives
    char reach[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(reach, sizeof(reach));
        mmgr_line_put_max(&buffer_line, s_path, (size_t)((int)stem));
        mmgr_line_put(&buffer_line, ".ksc");
        (void)mmgr_line_finish(&buffer_line);
    }
    // the part's operand fields into the .ksc the walks read them from
    {
        VerbaLinea buffer_line = mmgr_line_over(s_ksc_path, sizeof(s_ksc_path));
        mmgr_line_put(&buffer_line, reach);
        (void)mmgr_line_finish(&buffer_line);
    }
    khw_fields_written(reach);
    if (!run_channel_registers_past(reach))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, reach);
        mmgr_line_put(output_line,
                      " contains no answer of how far a container's code reaches: a register refusal stays refused");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(record, sizeof(record));
        mmgr_line_put_max(&buffer_line, s_path, (size_t)((int)stem));
        mmgr_line_put(&buffer_line, ".kqr");
        (void)mmgr_line_finish(&buffer_line);
    }
    if (!run_channel_record(record, s_part, "khw_write"))
    {
        run_channel_close();
        return 1;
    }
    // away from the part: the first round of the position that finds fields goes to the disassembler of the vendor.
    // The learn loop waits for a run that reaches the part
    if (enumerate != 0xffffffffu)
    {
        if (enumerate >= s_kernel_places)
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  khw_write: the probe place ");
                mmgr_line_decimal(output_line, enumerate, 1u);
                mmgr_line_put(output_line, " is past the kernel's ");
                mmgr_line_decimal(output_line, s_kernel_places, 1u);
                mmgr_line_put(output_line, " places");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            run_channel_close();
            return 1;
        }
        khw_enumerate(enumerate, forms);
        run_channel_close();
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  enumerated the probe place ");
            mmgr_line_decimal(output_line, enumerate, 1u);
            mmgr_line_put(output_line, "'s questions off the part");
            mmgr_line_put(output_line, (forms != NULL) ? " from the forms a prior run learned" : "");
            mmgr_line_put(output_line, ", ");
            mmgr_line_decimal(output_line, s_query_count, 1u);
            mmgr_line_put(output_line, " queries");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    // the split: a discover pass widens the working set a round and keeps what it finds, with no query. A turns pass
    // queries the turns of what a discover left, and a register pass queries the register-runs that the turns found.
    // A cross-check reads the questions of each round before the carry. The turns and register-runs of a form reach the
    // part only after the vendor read them. The working set is the blob KHW_WORK_NAME of the run, which the passes
    // hand each other. Each pass finds the position again, from the code of the kernel
    if ((discover != 0) || (turns != 0) || (registers != 0) || (costs != 0) || (stale != NULL) || (late != NULL) ||
        (branch != NULL) || (reaching != NULL))
    {
        KhwAnswered kernel;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &kernel, .bytes = sizeof(kernel), .val = 0);
        unsigned long long nanoseconds = 0ULL;
        unsigned int probe_place = 0u;
        if (!khw_first_round(&kernel, &probe_place, &nanoseconds) || (probe_place == s_kernel_places))
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  khw_write: no probe place was found, and nothing was queried of a form");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            run_channel_close();
            return 1;
        }
        s_probe_place = probe_place;
        // the working set read holds one form for each answer. The program lets go a form that an older one is for
        // (khw_form_is_for). Thus the turns of the bits of a form outside its operands do not fill the set
        const unsigned int read = khw_forms_read(KHW_WORK_NAME);
        s_names = khw_forms_folded(s_named, read);
        if (read != s_names)
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  the working set: ");
            mmgr_line_decimal(output_line, read, 1u);
            mmgr_line_put(output_line, " forms read, ");
            mmgr_line_decimal(output_line, read - s_names, 1u);
            mmgr_line_put(output_line, " let go, each an encoding of a form the set contains");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        // a copy of a key that writes a predicate is no relation, and it leaves the working set
        const unsigned int folded = s_names;
        s_names = khw_forms_copies_let_go(s_named, s_names);
        if (folded != s_names)
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  the working set: ");
            mmgr_line_decimal(output_line, folded - s_names, 1u);
            mmgr_line_put(output_line, " copy form(s) of a key that writes a predicate let go");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        if (discover != 0)
        {
            unsigned int seeded = 0u;
            const unsigned long long probe_low =
                EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[s_probe_place * KHW_INSTRUCTION],
                           .width = MMGR_ENDIAN_64);
            const unsigned long long probe_high =
                EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[s_probe_place * KHW_INSTRUCTION] + 8u,
                           .width = MMGR_ENDIAN_64);
            if (s_names == 0u)
            {
                // the working set is empty. The own position form of the kernel goes in as a discovered form. The
                // program queries its relation, but leaves its fields to the turns and register passes, after a cross
                // reads them, as for any form. The relation is the real instruction that the part already ran, safe to
                // query without a cross
                KhwAnswered form;
                EMBED_CALL(memor.set, MemoriaCfg, .dst = &form, .bytes = sizeof(form), .val = 0);
                if (khw_relation_queried(probe_low, probe_high, &form))
                {
                    form.phase = KHW_PHASE_DISCOVERED;
                    s_named[s_names] = form;
                    s_names += 1u;
                    seeded = 1u;
                }
                {
                    VerbaLinea *const output_line = platform_line_out();
                    mmgr_line_put(output_line, "  the probe place: place ");
                    mmgr_line_decimal(output_line, s_probe_place, 1u);
                    mmgr_line_put(output_line, " of ");
                    mmgr_line_decimal(output_line, s_kernel_places, 1u);
                    mmgr_line_put(output_line, ", at 0x");
                    mmgr_line_hex(output_line, s_probe_place * KHW_INSTRUCTION, 1u);
                    mmgr_line_put(output_line, "; the kernel's form seeded, its turns await a cross-check");
                    mmgr_line_ch(output_line, '\n');
                    platform_line_out_ended();
                }
            }
            if (seeds != NULL)
            {
                seeded += khw_seeds_queried(seeds);
            }
            // the frame round, where a classified form contains the position's registers: the position's own form,
            // classified by a register pass before this discover
            const KhwAnswered *probed_form = NULL;
            for (unsigned int at = 0u; at < s_names; at += 1u)
            {
                const KhwAnswered *const form = &s_named[at];
                if ((form->phase == KHW_PHASE_CLASSIFIED) && (form->runs != 0u) && (form->low == probe_low) &&
                    (form->high == probe_high))
                {
                    probed_form = form;
                }
            }
            const unsigned int framed = (probed_form != NULL) ? khw_frame_round(probed_form, 1) : 0u;
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  the frame round: ");
                mmgr_line_put(output_line,
                              (probed_form == NULL) ? "the probe place's form is not yet classified, " : "");
                mmgr_line_decimal(output_line, framed, 1u);
                mmgr_line_put(output_line, " place(s) answered a frame relation");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            khw_plan_passed("discover", (unsigned long long)KHW_FORMS);
            const unsigned int found = khw_widened(0u, 1);
            run_channel_close();
            if (!khw_forms_work_written())
            {
                return 1;
            }
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  discover: ");
                mmgr_line_decimal(output_line, seeded, 1u);
                mmgr_line_put(output_line, " seeded, ");
                mmgr_line_decimal(output_line, found, 1u);
                mmgr_line_put(output_line, " widened, ");
                mmgr_line_decimal(output_line, s_names, 1u);
                mmgr_line_put(output_line, " in the working set, ");
                mmgr_line_decimal(output_line, s_query_count, 1u);
                mmgr_line_put(output_line, " queries; their turns await a cross-check");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            return 0;
        }
        if (turns != 0)
        {
            // every discovered form turned at once, in shared rounds, with its register-runs left for the cross-check
            // after. A discover set its relation and the order in which it reads its words. The turns need these, and
            // read them back from the working set. The void comparison forms and the turned forms with no run go too
            static KhwAnswered *s_forms[KHW_FORMS];
            const unsigned int voided = khw_forms_runless(
                s_forms, khw_comparisons_void(s_forms, khw_forms_in_phase(KHW_PHASE_DISCOVERED, s_forms)));
            unsigned long long stages = 0ULL;
            for (unsigned int at = 0u; at < voided; at += 1u)
            {
                stages += (unsigned long long)khw_turning_cases(s_forms[at]);
            }
            khw_plan_passed("turns", stages * ((unsigned long long)KHW_TURNS + 1ULL));
            const unsigned int fields_turned = khw_fields_turns(s_forms, voided);
            run_channel_close();
            if (!khw_forms_work_written())
            {
                return 1;
            }
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  turns: ");
                mmgr_line_decimal(output_line, fields_turned, 1u);
                mmgr_line_put(output_line, " form(s) turned, ");
                mmgr_line_decimal(output_line, s_query_count, 1u);
                mmgr_line_put(output_line, " queries; their register-runs await a cross-check");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            return 0;
        }
        if ((stale != NULL) || (late != NULL) || (branch != NULL) || (reaching != NULL))
        {
            // the part's ruleset beside the machine file, its .krs, and its .ksc for the rows
            char krs_path[1024];
            {
                VerbaLinea buffer_line = mmgr_line_over(krs_path, sizeof(krs_path));
                mmgr_line_put_max(&buffer_line, s_path, (size_t)((int)stem));
                mmgr_line_put(&buffer_line, ".krs");
                (void)mmgr_line_finish(&buffer_line);
            }
            return (reaching != NULL) ? khw_reach_run(reach, krs_path, reaching)
                   : (branch != NULL) ? khw_branch_run(reach, krs_path, branch)
                   : (late != NULL)   ? khw_late_run(reach, krs_path, late)
                                      : khw_stale_run(reach, krs_path, stale);
        }
        if (costs != 0)
        {
            // every form that the machine file names, timed on the timer register. Its cost and spread go in the .ksc
            // of the part, beside the machine file. A costs question writes a form many times over from the position,
            // and the gate then holds a second instruction that no form holds. Thus the writer of the vendor writes the
            // file of the gate again before the queries (`costs`). The file holds the places of the kernel and the
            // forms that the part answered for. After, the vendor arranges the machine file again from the forms that
            // the part answered for, as the registers pass leaves it
            char ksc_path[1024];
            {
                VerbaLinea buffer_line = mmgr_line_over(ksc_path, sizeof(ksc_path));
                mmgr_line_put_max(&buffer_line, s_path, (size_t)((int)stem));
                mmgr_line_put(&buffer_line, ".ksc");
                (void)mmgr_line_finish(&buffer_line);
            }
            if (!khw_answers_written() || !khw_vendor_run("costs", KHW_FORMS_NAME))
            {
                run_channel_close();
                return 1;
            }
            const unsigned int timed = khw_costs_queried(ksc_path);
            run_channel_close();
            if (!khw_answers_written() || !khw_vendor_run("final", KHW_FORMS_NAME))
            {
                return 1;
            }
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  costs: ");
                mmgr_line_decimal(output_line, timed, 1u);
                mmgr_line_put(output_line, " form(s) timed over ");
                mmgr_line_decimal(output_line, KHW_COST_COPIES, 1u);
                mmgr_line_put(output_line, " copies and ");
                mmgr_line_decimal(output_line, KHW_LAUNCHES, 1u);
                mmgr_line_put(output_line, " launches each on the timer register, ");
                mmgr_line_decimal(output_line, s_query_count, 1u);
                mmgr_line_put(output_line, " queries; stored in ");
                mmgr_line_put(output_line, ksc_path);
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            return 0;
        }
        // the forms of the machine file with register runs in parts of their fields, which the working set does not
        // hold, go into it again. The pass then reads their fields whole at their own encodings
        const unsigned int kept = khw_forms_kept_queried();
        if (kept != 0u)
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  registers: ");
            mmgr_line_decimal(output_line, kept, 1u);
            mmgr_line_put(output_line,
                          " form(s) of the machine file with register runs in parts of their fields put in");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        // the register-runs of every turned form, queried at once in shared rounds. The program records its operand
        // runs and classifies its phase. Then the vendor arranges what the part answered for whole
        static KhwAnswered *s_forms[KHW_FORMS];
        const unsigned int turned = khw_forms_in_phase(KHW_PHASE_TURNED, s_forms);
        // the program queries again a classified form with two runs that carry one place, over a turn case that reads
        // apart
        const unsigned int twice = khw_forms_placed_twice(s_forms, turned);
        if (twice != turned)
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  registers: ");
            mmgr_line_decimal(output_line, twice - turned, 1u);
            mmgr_line_put(output_line, " classified form(s) with a place present twice queried again");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        // the program puts again each classified predicate form with no tied run, so that the tie round reads it. It
        // puts again each classified form with a register run in part of a register field. The pass reads its fields
        // whole
        const unsigned int placed = khw_forms_parted(s_forms, khw_forms_untied(s_forms, twice));
        unsigned long long settings = 0ULL;
        for (unsigned int at = 0u; at < placed; at += 1u)
        {
            settings += (unsigned long long)s_forms[at]->runs * KHW_SETTINGS * KHW_STAGES;
        }
        khw_plan_passed("registers", settings);
        const unsigned int fields_turned = khw_fields_registers(s_forms, placed);
        run_channel_close();
        if (!khw_forms_work_written() || !khw_answers_written() || !khw_vendor_run("final", KHW_FORMS_NAME))
        {
            return 1;
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  registers: ");
            mmgr_line_decimal(output_line, fields_turned, 1u);
            mmgr_line_put(output_line, " form(s) classified, ");
            mmgr_line_decimal(output_line, s_query_count, 1u);
            mmgr_line_put(output_line, " queries; ");
            mmgr_line_put(output_line, s_path);
            mmgr_line_put(output_line, " names what the part has answered for");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    KhwAnswered kernel;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &kernel, .bytes = sizeof(kernel), .val = 0);
    unsigned long long nanoseconds = 0ULL;
    unsigned int probe_place = 0u;
    const int related = khw_first_round(&kernel, &probe_place, &nanoseconds);
    if (s_kernel_probe_place < s_kernel_places)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(
            output_line,
            "  the first round: the kernel's relation queried, the probe place the part's answer in its .ksc, place ");
        mmgr_line_decimal(output_line, probe_place, 1u);
        mmgr_line_put(output_line, " of the retained places, ");
        mmgr_line_decimal(output_line, s_query_count, 1u);
        mmgr_line_put(output_line, " queries");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    else
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the first round: the kernel's relation and ");
        mmgr_line_decimal(output_line, s_query_count - 1ULL, 1u);
        mmgr_line_put(output_line, " places queried for the probe place, ");
        mmgr_line_decimal(output_line, s_query_count, 1u);
        mmgr_line_put(output_line, " queries");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    // a dry channel carries every question by nothing. The kernel answers no relation, and the pass continues with the
    // position that the .ksc names. Every round goes through the airlock as on a live channel, and nothing launches
    const int dry = !related && (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = s_pool[0].refused,
                                            .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "dry:", .ci = EMBED_FALSE));
    if (!related && !dry)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line,
                          "  khw_write: the kernel the system accepted answered no relation of the ladder (");
            mmgr_line_put(output_line, s_pool[0].refused);
            mmgr_line_put(output_line, "), and nothing was queried after it");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        run_channel_close();
        return 1;
    }
    if (dry)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the kernel: dry, carried by nothing; the probe place the .ksc names, and every "
                                   "round put through the airlock with nothing launched");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    else
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the kernel: ladder.");
        mmgr_line_put(output_line, s_anchor_text[kernel.anchor]);
        mmgr_line_put(output_line, ", its words read ");
        mmgr_line_put(output_line, (kernel.swapped != 0) ? "swapped" : "in order");
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal(output_line, kernel.survivors, 1u);
        mmgr_line_put(output_line, " candidates surviving, ");
        mmgr_line_decimal(output_line, nanoseconds / KHW_LAUNCHES, 1u);
        mmgr_line_put(output_line, " a launch over ");
        mmgr_line_decimal(output_line, KHW_LAUNCHES, 1u);
        mmgr_line_put(output_line, " launches on the ");
        mmgr_line_put(output_line, (s_question.clock_address != 0u) ? "timer register, read through the BAR0 driver"
                                                                    : "driver's event timer");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    s_probe_place = probe_place;
    if (s_probe_place == s_kernel_places)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(
                output_line,
                "  khw_write: no place of the kernel answered as the probe place, and nothing was queried of a form");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        run_channel_close();
        return 1;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the probe place: place ");
        mmgr_line_decimal(output_line, s_probe_place, 1u);
        mmgr_line_put(output_line, " of ");
        mmgr_line_decimal(output_line, s_kernel_places, 1u);
        mmgr_line_put(output_line, ", at 0x");
        mmgr_line_hex(output_line, s_probe_place * KHW_INSTRUCTION, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    const unsigned long long probe_low =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[s_probe_place * KHW_INSTRUCTION],
                   .width = MMGR_ENDIAN_64);
    const unsigned long long probe_high =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[s_probe_place * KHW_INSTRUCTION] + 8u,
                   .width = MMGR_ENDIAN_64);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the forms the part answers for:");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    khw_form_queried(probe_low, probe_high);
    // the frame round on the position's own classified form, each place of the kernel queried what it answers at the
    // position
    const unsigned int framed = (s_names != 0u) ? khw_frame_round(&s_named[0], 0) : 0u;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the frame round: ");
        mmgr_line_decimal(output_line, framed, 1u);
        mmgr_line_put(output_line, " place(s) answered a frame relation, ");
        mmgr_line_decimal(output_line, s_query_count, 1u);
        mmgr_line_put(output_line, " queries");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    unsigned int from = 0u;
    for (unsigned int round = 0u; round < rounds; round += 1u)
    {
        const unsigned int until = s_names;
        const unsigned int found = khw_widened(from, 0);
        from = until;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  round ");
            mmgr_line_decimal(output_line, round + 1u, 1u);
            mmgr_line_put(output_line, ": ");
            mmgr_line_decimal(output_line, found, 1u);
            mmgr_line_put(output_line, " forms found, ");
            mmgr_line_decimal(output_line, s_names, 1u);
            mmgr_line_put(output_line, " in all, ");
            mmgr_line_decimal(output_line, s_query_count, 1u);
            mmgr_line_put(output_line, " queries");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        if (found == 0u)
        {
            break;
        }
    }
    run_channel_close();
    // the forms the part answered written out, and the vendor's writer run once more to name them and arrange the file
    if (!khw_answers_written() || !khw_vendor_run("final", KHW_FORMS_NAME))
    {
        return 1;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  khw_write: ");
        mmgr_line_decimal(output_line, s_query_count, 1u);
        mmgr_line_put(output_line, " queries put");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 0;
}

// The passes run, then the machine file settled. A discover, a turns and an enumeration have no final run of the
// writer of the vendor. Such a pass leaves the file of the gate at the machine file. The program then files the
// machine file again as the pass found it. Thus no pass leaves the places of the kernel as the machine file
int program_main(int count, char **word)
{
    const int ended = khw_learn_run(count, word);
    if (!khw_machine_settled(s_path))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  khw_write: ");
        mmgr_line_put(output_line, s_path);
        mmgr_line_put(output_line, " could not be filed again as the pass found it");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 1;
    }
    return ended;
}

// The queries. They are a question's words and runs read and written, the kernel and the code put,
// and a question queried and pooled. Also the round carried, the anchor cases and a candidate's answer.

static RunRows s_question_rows;

static unsigned char s_pool_code[SCHEDULER_ROUND_MAX][KHW_PLACES * KHW_INSTRUCTION];
static RunQuestion *s_pool_question[SCHEDULER_ROUND_MAX];
static unsigned int s_pool_settles[SCHEDULER_ROUND_MAX];

// The rows of the round's cases and their answers, KHW_ROUND_ROWS at max, and how many the pooled questions hold. The
// questions take them in their order, each as many as its cases
static unsigned int s_round_word[KHW_ROUND_ROWS][RUN_IN_WORDS];

static unsigned long long s_round_answered[KHW_ROUND_ROWS];
static unsigned int s_round_rows;

// the bits `first` to `last` of the instruction `low` and `high` make, and the pair with that run set to `value`
unsigned long long khw_run_read(unsigned long long low, unsigned long long high, unsigned int first, unsigned int last)
{
    unsigned long long value = 0ULL;
    for (unsigned int bit = first; bit <= last; bit += 1u)
    {
        const unsigned long long word = (bit < 64u) ? low : high;
        value |= ((word >> (bit % 64u)) & 1ULL) << (bit - first);
    }
    return value;
}

static void khw_run_write(unsigned long long *low, unsigned long long *high, unsigned int first, unsigned int last,
                          unsigned long long value)
{
    for (unsigned int bit = first; bit <= last; bit += 1u)
    {
        unsigned long long *const word = (bit < 64u) ? low : high;
        const unsigned long long one = (value >> (bit - first)) & 1ULL;
        *word = (*word & ~(1ULL << (bit % 64u))) | (one << (bit % 64u));
    }
}

// whether the questions put now store through the predicate the probe writes: the store after the probe guarded by P0
static int s_store_guarded;

static void khw_store_guarded(int on)
{
    s_store_guarded = on;
}

static int khw_store_is_guarded(void)
{
    return s_store_guarded;
}

// whether the questions pooled now go over wide cases (khw_wide_cases)
static int s_wide_cases;

void khw_wide_cases(int on)
{
    s_wide_cases = on;
}

// The wide arrangement of the kernel: the word of the answer that the store after the probe stores, or WIDE_NONE. It
// also holds the key of the load, the destination field of the load and the register field of the store
static unsigned int s_wide_half = WIDE_NONE;
static unsigned long long s_load_key;
static unsigned int s_load_first;
static unsigned int s_load_bits;
static unsigned int s_store_first;
static unsigned int s_store_bits;

// The field of the instruction word that covers the run at place `place` of the first frame form of `relation` in the
// kept machine file, into `first` and `bits`. The encoding of the form goes into `low`. The result is 1, or 0 where
// the form, its run or the field does not read
static int khw_wide_field(unsigned int relation, unsigned int place, unsigned long long *low, unsigned int *first,
                          unsigned int *bits)
{
    char named[64];
    {
        VerbaLinea buffer_line = mmgr_line_over(named, sizeof(named));
        mmgr_line_put(&buffer_line, FRAME_READS);
        mmgr_line_put(&buffer_line, s_frame_text[relation]);
        (void)mmgr_line_finish(&buffer_line);
    }
    unsigned long long high = 0ULL;
    unsigned int run_first = 0u;
    unsigned int run_last = 0u;
    char field[64];
    return khw_frame_run_kept(named, place, low, &high, &run_first, &run_last) &&
           khw_field_covering(run_first, run_last, field, sizeof(field), first, bits);
}

int khw_wide_put(unsigned int half)
{
    // the two fields stay read for the pass, as the machine file and the .ksc do
    static int s_wide_fields_read;
    s_wide_half = WIDE_NONE;
    if ((half != WIDE_LOW) && (half != WIDE_HIGH))
    {
        return 1;
    }
    unsigned long long store_low = 0ULL;
    s_wide_fields_read = s_wide_fields_read ||
                         (khw_wide_field((unsigned int)FRAME_LOAD, frame_place_destination((unsigned int)FRAME_LOAD),
                                         &s_load_key, &s_load_first, &s_load_bits) &&
                          khw_wide_field((unsigned int)FRAME_STORE, frame_place_register((unsigned int)FRAME_STORE),
                                         &store_low, &s_store_first, &s_store_bits));
    if (!s_wide_fields_read)
    {
        return 0;
    }
    s_wide_half = half;
    return 1;
}

static unsigned int khw_wide_frame_kept(unsigned int relation, unsigned long long *low, unsigned long long *high,
                                        unsigned int *first, unsigned int *last, unsigned int *place,
                                        unsigned int *type)
{
    if ((relation != (unsigned int)WIDE_LOAD) && (relation != (unsigned int)WIDE_STORE))
    {
        return 0u;
    }
    char named[64];
    {
        VerbaLinea buffer_line = mmgr_line_over(named, sizeof(named));
        mmgr_line_put(&buffer_line, FRAME_READS);
        mmgr_line_put(&buffer_line, s_frame_text[(relation == (unsigned int)WIDE_LOAD) ? FRAME_LOAD : FRAME_STORE]);
        (void)mmgr_line_finish(&buffer_line);
    }
    return khw_frame_runs_kept(named, low, high, first, last, place, type);
}

// The call arranges the listing seed from the first frame form of the load or the store in the kept machine file. It
// does this where the seed has the key of that form. First, each field that a run of the form lies in comes from the
// form. A run that no
// field holds comes alone. Thus the seed reads and writes through the address and the offset of the kernel. Then the
// pair goes in:
//
// - The load writes the low register of the pair, and its first offset run holds word 2. An offset run counts words,
//   as the register pass reads it.
// - The store stores the low register of the pair, and its first offset run holds 0. Thus the store writes the
//   record's first two words (wide_recorded), at an offset that is a multiple of its size.
int khw_wide_frame_seeded(unsigned long long *low, unsigned long long *high, unsigned int *relation)
{
    static const unsigned int s_wide[2] = {(unsigned int)WIDE_LOAD, (unsigned int)WIDE_STORE};
    const unsigned long long key = (1ULL << KHW_TURN_FIRST) - 1ULL;
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        const unsigned int frame =
            (s_wide[at] == (unsigned int)WIDE_LOAD) ? (unsigned int)FRAME_LOAD : (unsigned int)FRAME_STORE;
        unsigned long long kept_low = 0ULL;
        unsigned long long kept_high = 0ULL;
        unsigned int first[KHW_RUNS];
        unsigned int last[KHW_RUNS];
        unsigned int place[KHW_RUNS];
        unsigned int type[KHW_RUNS];
        const unsigned int runs = khw_wide_frame_kept(s_wide[at], &kept_low, &kept_high, first, last, place, type);
        if ((runs == 0u) || (((*low ^ kept_low) & key) != 0ULL))
        {
            continue;
        }
        unsigned long long seeded_low = *low;
        unsigned long long seeded_high = *high;
        unsigned int field_first[KHW_RUNS];
        unsigned int field_bits[KHW_RUNS];
        int fielded[KHW_RUNS];
        for (unsigned int run = 0u; run < runs; run += 1u)
        {
            char field[64];
            fielded[run] =
                khw_field_covering(first[run], last[run], field, sizeof(field), &field_first[run], &field_bits[run]);
            const unsigned int from = fielded[run] ? field_first[run] : first[run];
            const unsigned int to = fielded[run] ? (field_first[run] + field_bits[run] - 1u) : last[run];
            khw_run_write(&seeded_low, &seeded_high, from, to, khw_run_read(kept_low, kept_high, from, to));
        }
        const unsigned int pair_place =
            (frame == (unsigned int)FRAME_LOAD) ? frame_place_destination(frame) : frame_place_register(frame);
        int offset_written = 0;
        for (unsigned int run = 0u; run < runs; run += 1u)
        {
            if ((place[run] == pair_place) && fielded[run])
            {
                khw_run_write(&seeded_low, &seeded_high, field_first[run], field_first[run] + field_bits[run] - 1u,
                              WIDE_LOW_REGISTER);
            }
            else if (!offset_written && (place[run] == frame_place_number(frame)))
            {
                khw_run_write(&seeded_low, &seeded_high, first[run], last[run],
                              (frame == (unsigned int)FRAME_LOAD) ? WIDE_LOAD_WORD : 0ULL);
                offset_written = 1;
            }
        }
        *low = seeded_low;
        *high = seeded_high;
        *relation = s_wide[at];
        return 1;
    }
    return 0;
}

// The call keeps the operation that the listing names apart from the kept form of its key. The seed holds every bit of
// the kept form except the qualifier bits. Those bits come from the listing (orior_sass_listing_seeds learns them). The
// seed and the kept form differ only in those bits, and the part answers each of the two
static int khw_frame_qualified_seeded(unsigned long long *low, unsigned long long *high,
                                      unsigned long long qualifier_low, unsigned long long qualifier_high)
{
    static const unsigned int s_frame[2] = {(unsigned int)FRAME_LOAD, (unsigned int)FRAME_STORE};
    const unsigned long long key = (1ULL << KHW_TURN_FIRST) - 1ULL;
    for (unsigned int at = 0u; (at < 2u) && ((qualifier_low | qualifier_high) != 0ULL); at += 1u)
    {
        char named[64];
        {
            VerbaLinea buffer_line = mmgr_line_over(named, sizeof(named));
            mmgr_line_put(&buffer_line, FRAME_READS);
            mmgr_line_put(&buffer_line, s_frame_text[s_frame[at]]);
            (void)mmgr_line_finish(&buffer_line);
        }
        unsigned long long kept_low = 0ULL;
        unsigned long long kept_high = 0ULL;
        unsigned int first[KHW_RUNS];
        unsigned int last[KHW_RUNS];
        unsigned int place[KHW_RUNS];
        unsigned int type[KHW_RUNS];
        if ((khw_frame_runs_kept(named, &kept_low, &kept_high, first, last, place, type) == 0u) ||
            (((*low ^ kept_low) & key) != 0ULL))
        {
            continue;
        }
        const unsigned long long seeded_low = (kept_low & ~qualifier_low) | (*low & qualifier_low);
        const unsigned long long seeded_high = (kept_high & ~qualifier_high) | (*high & qualifier_high);
        if ((seeded_low == kept_low) && (seeded_high == kept_high))
        {
            return 0;
        }
        *low = seeded_low;
        *high = seeded_high;
        return 1;
    }
    return 0;
}

int khw_seed_table_marked(const char *rest)
{
    const char *cursor = rest;
    char mark[2];
    return line_word(&cursor, mark, sizeof(mark)) && (mark[0] == 'T');
}

// The kernel at `code` arranged for the wide half that khw_wide_put set. The first load is the first instruction before
// the probe with the key of the load. Its destination goes to the low register of the pair. The store after the
// probe stores the register of the half. The second load already writes the high register
static void khw_wide_arranged(unsigned char *code)
{
    if ((s_wide_half == WIDE_NONE) || ((s_probe_place + 1u) >= s_kernel_places))
    {
        return;
    }
    const unsigned long long key = (1ULL << KHW_TURN_FIRST) - 1ULL;
    for (unsigned int place = 0u; place < s_probe_place; place += 1u)
    {
        unsigned char *const load = &code[place * KHW_INSTRUCTION];
        unsigned long long low = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = load, .width = MMGR_ENDIAN_64);
        unsigned long long high = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = load + 8u, .width = MMGR_ENDIAN_64);
        if (((low ^ s_load_key) & key) == 0ULL)
        {
            khw_run_write(&low, &high, s_load_first, s_load_first + s_load_bits - 1u, WIDE_LOW_REGISTER);
            (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = load, .val = low, .width = MMGR_ENDIAN_64);
            (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = load + 8u, .val = high, .width = MMGR_ENDIAN_64);
            break;
        }
    }
    unsigned char *const store = &code[(s_probe_place + 1u) * KHW_INSTRUCTION];
    unsigned long long low = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = store, .width = MMGR_ENDIAN_64);
    unsigned long long high = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = store + 8u, .width = MMGR_ENDIAN_64);
    khw_run_write(&low, &high, s_store_first, s_store_first + s_store_bits - 1u, wide_half_register(s_wide_half));
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = store, .val = low, .width = MMGR_ENDIAN_64);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = store + 8u, .val = high, .width = MMGR_ENDIAN_64);
}

// the kernel into `code`, as the part accepted it. Where the question is a predicate one, P0 guards the store after the
// probe. The store then writes the second word of the probe where the predicate of the probe is true. Where it is not,
// the store leaves the fill word of the record. P0 is false at the probe for every lane that reached it.
//
// The carrier makes every instruction wait on all six barriers before the part sees it. The call sets nothing of the
// own word of the scheduler here (P9)
void khw_kernel_put(unsigned char *code)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = code, .src = s_kernel_text,
               .bytes = (size_t)s_kernel_places * KHW_INSTRUCTION);
    khw_wide_arranged(code);
    static unsigned int s_guard_first;
    static unsigned int s_guard_bits;
    static int s_guard_read;
    if (!s_store_guarded || ((s_probe_place + 1u) >= s_kernel_places))
    {
        return;
    }
    if (!s_guard_read)
    {
        s_guard_read = khw_field_read("guard", &s_guard_first, &s_guard_bits) ? 1 : -1;
    }
    if (s_guard_read < 0)
    {
        return;
    }
    unsigned char *const store = &code[(s_probe_place + 1u) * KHW_INSTRUCTION];
    unsigned long long low = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = store, .width = MMGR_ENDIAN_64);
    unsigned long long high = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = store + 8u, .width = MMGR_ENDIAN_64);
    // P0, and the bit past the predicate's three, which negates the guard, clear
    khw_run_write(&low, &high, s_guard_first, s_guard_first + s_guard_bits, 0ULL);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = store, .val = low, .width = MMGR_ENDIAN_64);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = store + 8u, .val = high, .width = MMGR_ENDIAN_64);
}

// The code of the question, into `code`: the kernel with `low` and `high` at `place`. The carrier gets the probe place
// that the question names. There, it makes the probe wait on all six barriers, stall the longest and use no barrier. A
// form that the part did not name then waits on all. The wait after a barrier that nothing releases never ends (P9,
// cubin_safe.h)
static void khw_code_put(unsigned char *code, unsigned int place, unsigned long long low, unsigned long long high)
{
    khw_kernel_put(code);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = &code[place * KHW_INSTRUCTION], .val = low,
                     .width = MMGR_ENDIAN_64);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = &code[place * KHW_INSTRUCTION] + 8u, .val = high,
                     .width = MMGR_ENDIAN_64);
}

// The question in s_code, put over `count` cases, with the two words of each case from `word`. The carrier makes the
// probe at `kernel_place` conservative, RUN_PLACE_NONE where the code holds no probe place. Each answer goes into
// `answered`. The return is 1 where the part answered every case. It is 0 where the part refused the question, the
// gate blocked it from the part, or nothing carried it
static int khw_question_put(const unsigned int word[][2], unsigned int count, unsigned int kernel_place,
                            unsigned long long *answered)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_question, .bytes = sizeof(s_question), .val = 0);
    s_question.word = s_question_rows.word;
    s_question.answered = s_question_rows.answered;
    s_question.code = s_code;
    s_question.code_size = (unsigned long long)s_kernel_places * KHW_INSTRUCTION;
    s_question.registers = s_registers;
    s_question.cases = count;
    s_question.place = kernel_place;
    s_question.launches = s_launches;
    for (unsigned int place = 0u; place < count; place += 1u)
    {
        s_question.word[place][0] = word[place][0];
        s_question.word[place][1] = word[place][1];
    }
    s_query_count += 1ULL;
    unsigned long long before[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    run_channel_clocks(&before[0], &before[1], &before[2], &before[3]);
    const int put_answered = run_channel_put(&s_question);
    khw_round_printed(1u, before);
    if (!put_answered)
    {
        return 0;
    }
    for (unsigned int place = 0u; place < count; place += 1u)
    {
        answered[place] = s_question.answered[place];
    }
    return 1;
}

// A question added to the round that the call now writes: the kernel with `low` and `high` at `place`. Where `place`
// is past its places, it is the kernel as it is. It goes over `count` cases from `word`, and settles one entry. It
// takes `count` rows of the round after the rows of the question before it. The return is its place in the round, or
// SCHEDULER_ROUND_MAX where the round has no room for it (khw_round_room)
unsigned int khw_pooled(unsigned int place, unsigned long long low, unsigned long long high,
                        const unsigned int word[][2], unsigned int count)
{
    if (!khw_round_room(1u, count))
    {
        return SCHEDULER_ROUND_MAX;
    }
    const unsigned int at = s_pooled;
    if (place < s_kernel_places)
    {
        khw_code_put(s_pool_code[at], place, low, high);
    }
    else
    {
        khw_kernel_put(s_pool_code[at]);
    }
    RunQuestion *const question = &s_pool[at];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = question, .bytes = sizeof(*question), .val = 0);
    question->word = &s_round_word[s_round_rows];
    question->answered = &s_round_answered[s_round_rows];
    s_round_rows += count;
    question->code = s_pool_code[at];
    question->code_size = (unsigned long long)s_kernel_places * KHW_INSTRUCTION;
    question->registers = s_registers;
    question->cases = count;
    // the whole kernel names the probe point that the kernel listing gives, as every question does. Only a kernel
    // whose listing names none, before the program finds its probe point, names none
    question->place = (place < s_kernel_places)                  ? place
                      : (s_kernel_probe_place < s_kernel_places) ? s_kernel_probe_place
                                                                 : RUN_PLACE_NONE;
    // a row holds its pair, then 0 in each word past it. While the wide cases are on, the words 2 and 3 are those of a
    // wide frame case
    EMBED_CALL(memor.set, MemoriaCfg, .dst = question->word, .bytes = (size_t)count * sizeof(question->word[0]),
               .val = 0);
    for (unsigned int each = 0u; each < count; each += 1u)
    {
        question->word[each][0] = word[each][0];
        question->word[each][1] = word[each][1];
        if (s_wide_cases)
        {
            wide_case_words(question->word[each]);
        }
    }
    s_pool_question[at] = question;
    s_pool_settles[at] = 1u;
    s_pooled += 1u;
    return at;
}

int khw_round_room(unsigned int questions, unsigned int cases)
{
    // the product is in unsigned long long, which holds SCHEDULER_ROUND_MAX times RUN_CASES_MAX with no wrap
    return (questions <= (SCHEDULER_ROUND_MAX - s_pooled)) &&
           (((unsigned long long)questions * cases) <= (unsigned long long)(KHW_ROUND_ROWS - s_round_rows));
}

void khw_round_emptied(void)
{
    s_pooled = 0u;
    s_round_rows = 0u;
}

// the line of a round, printed. It has how many questions the round put, and the seconds that its airlock and its
// carrier took. The call reads them from the clocks of the channel against `airlock_before` and `carried_before`,
// which the program read before the round
static void khw_round_printed(unsigned int count, const unsigned long long before[4])
{
    unsigned long long now[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    run_channel_clocks(&now[0], &now[1], &now[2], &now[3]);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  round: ");
        mmgr_line_decimal(output_line, count, 1u);
        mmgr_line_put(output_line, " question(s), airlock ");
        mmgr_line_fixed(output_line, (double)((double)(now[0] - before[0]) / 1e9), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " s (pop ");
        mmgr_line_fixed(output_line, (double)((double)(now[1] - before[1]) / 1e9), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " s, cross ");
        mmgr_line_fixed(output_line, (double)((double)(now[2] - before[2]) / 1e9), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " s), carrier ");
        mmgr_line_fixed(output_line, (double)((double)(now[3] - before[3]) / 1e9), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " s");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    // the line reaches the console as the round ends, not when a pipe's block fills
    platform_line_flushed();
}

// The plan of a pass, passed to the run as the pass starts, the blob `plan.txt`. It is one line, `<pass> <questions>`:
// the count of questions that the pass will put. That is an upper bound, and a reader of the tap of the run measures
// the progress of the pass against it
static void khw_plan_passed(const char *pass, unsigned long long questions)
{
    char line[128];
    VerbaLinea formed_line_1 = mmgr_line_over(line, sizeof(line));
    mmgr_line_put(&formed_line_1, pass);
    mmgr_line_put(&formed_line_1, " ");
    mmgr_line_decimal(&formed_line_1, questions, 1u);
    mmgr_line_put(&formed_line_1, "\n");
    (void)mmgr_line_finish(&formed_line_1);
    const int length = (int)formed_line_1.at;
    if ((length > 0) && (qry_member_run() != NULL))
    {
        // the line fits its room, and its length is positive
        qry_member_append("plan.txt", line, (unsigned long long)length, QRY_ORDINARY);
    }
    // the plan on the console as well, for a reader of the console that has no hand on the run
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  plan: ");
        mmgr_line_put(output_line, pass);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal(output_line, questions, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

// The round written carried as one (scheduler.h), its questions read after from s_pool, and the next round written
// in its place once they are
static void khw_round_carried(void)
{
    // A stopped run carries no round, and a halted run carries no round while its line is open. The call reports each
    // once. The channel stops every round after it with that reason
    static int s_stop_traced = 0;
    static int s_halt_traced = 0;
    const unsigned long long on_line = qry_member_panicked();
    if (run_channel_panic_ruled() && !s_stop_traced)
    {
        s_stop_traced = 1;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  the run stopped on a panic: no round after it reaches the part, and the pass "
                                       "ends with what the rounds before it left");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    else if ((on_line != 0ULL) && !run_channel_panic_ruled() && !s_halt_traced)
    {
        s_halt_traced = 1;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  the run is halted: a panic is on the line at sequence ");
            mmgr_line_decimal(output_line, on_line, 0u);
            mmgr_line_put(output_line, ", no round after it reaches the part, and the pass ends with what the rounds "
                                       "before it left");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    unsigned long long before[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    run_channel_clocks(&before[0], &before[1], &before[2], &before[3]);
    scheduler_round(s_pool_question, s_pool_settles, s_pooled);
    s_query_count += s_pooled;
    khw_round_printed(s_pooled, before);
}

static int khw_round_reached(unsigned int at, unsigned int count)
{
    int reached = 1;
    for (unsigned int question = at; (question < (at + count)) && (question < s_pooled); question += 1u)
    {
        reached = reached && (s_pool[question].outcome != RUN_NO_CHANNEL);
    }
    return reached;
}

// the cases of `anchor` the host computes both readings of, their words into `word` in the order `swapped` specifies,
// and each reading into `plain` and `signed_read`. The count found
static unsigned int khw_anchor_cases(unsigned int anchor, int swapped, unsigned int word[][2], unsigned int *plain,
                                     unsigned int *signed_read)
{
    unsigned int found = 0u;
    for (unsigned int at = 0u; at < LADDER_CASE_COUNT; at += 1u)
    {
        const LadderQuestion *const anchor_case = &s_ladder_cases[at];
        unsigned int answered = 0u;
        if ((anchor_case->anchor != anchor) || (anchor_case->words < 2u) ||
            !ladder_answer(anchor, anchor_case->word, anchor_case->words, &answered) || (found == RUN_CASES_MAX))
        {
            continue;
        }
        word[found][0] = (swapped != 0) ? anchor_case->word[1] : anchor_case->word[0];
        word[found][1] = (swapped != 0) ? anchor_case->word[0] : anchor_case->word[1];
        plain[found] = answered;
        signed_read[found] = ladder_signed_answer(anchor, anchor_case->word);
        found += 1u;
    }
    return found;
}

// the answer of the host for `candidate` to the case of words `word`. For a predicate relation, it is as the guarded
// store reads it. It is the second word where the relation is true, and the fill word of the record where it is not
unsigned int khw_candidate_answer(const KhwCandidate *candidate, const unsigned int *word)
{
    const unsigned int read[2] = {(candidate->swapped != 0) ? word[1] : word[0],
                                  (candidate->swapped != 0) ? word[0] : word[1]};
    unsigned int answered = 0u;
    if (candidate->signed_read != 0)
    {
        answered = ladder_signed_answer(candidate->anchor, read);
    }
    else if (!ladder_answer(candidate->anchor, read, 2u, &answered))
    {
        answered = 0u;
    }
    if (ladder_predicate(candidate->anchor))
    {
        return (answered != 0u) ? word[1] : RUN_UNWRITTEN_WORD;
    }
    return answered;
}

// The frame round: the frame relation each place answers read by the gate (Open 6.4)

// the register the part's .ksc names fixed `name`, `run answers <n> fixed <name>`, or KHW_FIXED_NONE where it names
// none
unsigned int khw_fixed_register(const char *name)
{
    static KscFile s_file;
    static KscRow s_row;
    char query_text[64];
    {
        VerbaLinea buffer_line = mmgr_line_over(query_text, sizeof(query_text));
        mmgr_line_put(&buffer_line, "fixed ");
        mmgr_line_put(&buffer_line, name);
        (void)mmgr_line_finish(&buffer_line);
    }
    unsigned int found = KHW_FIXED_NONE;
    ksc_read(&s_file, s_ksc_path);
    KfileLinesWalk walk = {0};
    for (unsigned int at = 0u; at < s_file.lines; at += 1u)
    {
        if (ksc_row_read(kfile_lines_line(&s_file, &walk, at), "run", &s_row) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.answer, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "answers", .ci = EMBED_FALSE)) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.question, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = query_text, .ci = EMBED_FALSE)))
        {
            // a register's number is at max eight hex digits
            found = (unsigned int)s_row.value;
        }
    }
    kfile_lines_walk_end(&walk);
    ksc_free(&s_file);
    return found;
}

// the field `name` of the instruction word as the part's .ksc gives it, `field <name> <first> <bits>`: 1 with its
// first bit and its width, 0 where the .ksc gives none
static int khw_field_read(const char *name, unsigned int *first, unsigned int *bits)
{
    static KscFile s_file;
    int found = 0;
    ksc_read(&s_file, s_ksc_path);
    KfileLinesWalk walk = {0};
    for (unsigned int at = 0u; at < s_file.lines; at += 1u)
    {
        char read[64];
        unsigned int from = 0u;
        unsigned int width = 0u;
        if (ksc_field_read(kfile_lines_line(&s_file, &walk, at), read, sizeof(read), &from, &width) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = read, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = name,
                        .ci = EMBED_FALSE)))
        {
            *first = from;
            *bits = width;
            found = 1;
        }
    }
    kfile_lines_walk_end(&walk);
    ksc_free(&s_file);
    return found;
}

static int khw_field_covering(unsigned int first, unsigned int last, char *name, size_t room, unsigned int *field_first,
                              unsigned int *field_bits)
{
    static KscFile s_file;
    int found = 0;
    unsigned int narrowest = 0u;
    ksc_read(&s_file, s_ksc_path);
    KfileLinesWalk walk = {0};
    for (unsigned int at = 0u; at < s_file.lines; at += 1u)
    {
        char read[64];
        unsigned int from = 0u;
        unsigned int width = 0u;
        if (ksc_field_read(kfile_lines_line(&s_file, &walk, at), read, sizeof(read), &from, &width) && (width != 0u) &&
            (from <= first) && (last < (from + width)) && (!found || (width < narrowest)))
        {
            {
                VerbaLinea buffer_line = mmgr_line_over(name, room);
                mmgr_line_put(&buffer_line, read);
                (void)mmgr_line_finish(&buffer_line);
            }
            *field_first = from;
            *field_bits = width;
            narrowest = width;
            found = 1;
        }
    }
    kfile_lines_walk_end(&walk);
    ksc_free(&s_file);
    return found;
}

static unsigned int khw_fields_listed(unsigned int *first, unsigned int *bits, unsigned int room)
{
    static KscFile s_file;
    unsigned int count = 0u;
    ksc_read(&s_file, s_ksc_path);
    KfileLinesWalk walk = {0};
    for (unsigned int at = 0u; (at < s_file.lines) && (count < room); at += 1u)
    {
        char read[64];
        unsigned int from = 0u;
        unsigned int width = 0u;
        if (ksc_field_read(kfile_lines_line(&s_file, &walk, at), read, sizeof(read), &from, &width) && (width != 0u))
        {
            first[count] = from;
            bits[count] = width;
            count += 1u;
        }
    }
    kfile_lines_walk_end(&walk);
    ksc_free(&s_file);
    return count;
}

// 1 where the instruction `low` and `high` holds `value` in some run of its bits, with `value` not 0. A number that a
// form writes is in the instruction, and a constant that it computes is not
static int khw_encoding_matches(unsigned long long low, unsigned long long high, unsigned long long value)
{
    if ((value == 0ULL) || (value > 0xffffffffULL))
    {
        return 0;
    }
    unsigned int bits = 0u;
    for (unsigned long long rest = value; rest != 0ULL; rest >>= 1u)
    {
        bits += 1u;
    }
    for (unsigned int width = bits; width <= 32u; width += 1u)
    {
        for (unsigned int first = 0u; (first + width) <= 128u; first += 1u)
        {
            if (khw_run_read(low, high, first, first + width - 1u) == value)
            {
                return 1;
            }
        }
    }
    return 0;
}

static unsigned int s_frame_cases;

static void khw_frame_cases_written(void)
{
    if (s_frame_cases != 0u)
    {
        return;
    }
    khw_union_written();
    for (unsigned int at = 0u; at < FRAME_CASES; at += 1u)
    {
        s_frame_word[at][0] = s_union_word[at % s_union_cases][0];
        s_frame_word[at][1] = s_union_word[at % s_union_cases][1];
    }
    s_frame_cases = FRAME_CASES;
}

// the frame's cases, written where they are not yet, and their count through `count`
const unsigned int (*khw_frame_cases(unsigned int *count))[2]
{
    khw_frame_cases_written();
    *count = s_frame_cases;
    return s_frame_word;
}

// `low` and `high`, stalled the longest, with the yield bit after the stall clear. That is the only schedule with which
// the gate lets through an instruction that no form encodes, and that the reader of the vendor takes. The call reads
// the stall field once, as the .ksc of the part gives it
static void khw_frame_stalled(unsigned long long *low, unsigned long long *high)
{
    static int s_read = 0;
    static int s_given = 0;
    static unsigned int s_first = 0u;
    static unsigned int s_bits = 0u;
    if (s_read == 0)
    {
        s_given = khw_field_read("stall", &s_first, &s_bits);
        s_read = 1;
    }
    if (s_given == 0)
    {
        return;
    }
    khw_run_write(low, high, s_first, s_first + s_bits - 1u, (1ULL << s_bits) - 1ULL);
    khw_run_write(low, high, s_first + s_bits, s_first + s_bits, 0ULL);
}

// The question of the frame, added to the round that the call now writes: the kernel with `low` and `high` at the probe
// point. The changed place stalls the longest, and the call names it at the probe point, as with every question. The
// cross and the gate read it as they read every question. The program records a fault that it causes as it records
// every fault. It goes over `count` cases from `word`. The return is its place in the round, or SCHEDULER_ROUND_MAX
// where the round is full
static unsigned int khw_frame_pooled(unsigned long long low, unsigned long long high, const unsigned int word[][2],
                                     unsigned int count)
{
    unsigned long long stalled_low = low;
    unsigned long long stalled_high = high;
    khw_frame_stalled(&stalled_low, &stalled_high);
    return khw_pooled(s_probe_place, stalled_low, stalled_high, word, count);
}

// the thread of the frame cases that the gate reads as its case `read`. The first half of the gate cases come from the
// first block, and the second half from the second. Thus the gate reads both blocks within its room
static unsigned int khw_frame_thread(unsigned int read)
{
    const unsigned int half = GATE_CASES / 2u;
    return (read < half) ? read : (RUN_THREADS_A_BLOCK + (read - half));
}

// the answer of nothing: what the record shows with the unreached encoding at the probe place, over the frame cases.
// The call reads each case of the gate at its thread, after the frame round carried that question. The call does not
// read a candidate that is alike with it on every case. A place that does not change the stored register answers as
// nothing does
static unsigned long long s_nothing[GATE_CASES];

static int s_nothing_answered[GATE_CASES];

static int s_nothing_known;

static void khw_frame_nothing_read(const RunQuestion *question)
{
    for (unsigned int read = 0u; read < GATE_CASES; read += 1u)
    {
        const unsigned int thread = khw_frame_thread(read);
        s_nothing_answered[read] = (question->outcome == RUN_ANSWERED);
        s_nothing[read] = question->answered[thread];
    }
    s_nothing_known = 1;
}

// the frame relations' candidates: each relation that the round asks once, and the load twice, of the case's first
// word and its second
#define KHW_FRAME_CANDIDATES (FRAME_ROUND_RELATIONS + 1u)

// The frame relation that `question` answered, read by the gate as it reads that of the ladder (khw_relation_of). The
// call compares the answer of each candidate to each case with that of the host (frame_answer). A candidate fails a
// case that it does not read alike. A candidate whose answers are those of nothing on every case fails every one. The
// call keeps the first survivor in `form`, with its reading and the count of survivors.
//
// The candidates, in their order:
//
// - lane, block, the load of the first word, the load of the second, the store of the second, and exit
// - number, where every case answers one constant, that of the first case, and the instruction `form` holds that
//   constant in its immediate field
// - dim, where every case answers the block size, and the immediate field does not hold it
// - parameter, where every case answers the count that the launch passes the kernel, read at the place of the count
//   among the parameters
//
// The return is 1 where one survived
static int khw_frame_of(const RunQuestion *question, KhwAnswered *form)
{
    static unsigned char s_fails[GATE_CANDIDATES][GATE_CASES];
    static const unsigned int s_relation[KHW_FRAME_CANDIDATES] = {FRAME_LANE,   FRAME_BLOCK, FRAME_LOAD,
                                                                  FRAME_LOAD,   FRAME_STORE, FRAME_EXIT,
                                                                  FRAME_NUMBER, FRAME_DIM,   FRAME_PARAMETER};
    const unsigned long long reading[KHW_FRAME_CANDIDATES] = {
        0ULL, 0ULL, 0ULL, 1ULL, 1ULL, 0ULL, question->answered[0], 0ULL, (unsigned long long)RUN_COUNT_PLACE};
    khw_frame_cases_written();
    // a number is in the field that the .ksc names `immediate`, where a number operand lies. A place that holds its
    // constant there is a number. One that holds the block size there is a number, and names no dim. A bit run anywhere
    // else reads one bit that is on over eight that are off as the block size. Nearly every encoding holds that, and it
    // shows nothing.
    //
    // Where the .ksc names no immediate field, the call reads a number as any bit run of the instruction. Nothing
    // stands for a constant of 0. Every field of a form that the number is not in holds 0, and the zero register is the
    // 0 of the part
    unsigned int immediate_first = 0u;
    unsigned int immediate_bits = 0u;
    const int immediate = khw_field_read("immediate", &immediate_first, &immediate_bits);
    const unsigned long long in_immediate =
        immediate ? khw_run_read(form->low, form->high, immediate_first, immediate_first + immediate_bits - 1u) : 0ULL;
    const int dim_in_immediate = immediate && (in_immediate == (unsigned long long)RUN_THREADS_A_BLOCK);
    const int number_matches = (question->answered[0] != 0ULL) &&
                               (immediate ? (in_immediate == question->answered[0])
                                          : khw_encoding_matches(form->low, form->high, question->answered[0]));
    for (unsigned int candidate = 0u; candidate < KHW_FRAME_CANDIDATES; candidate += 1u)
    {
        int as_nothing = s_nothing_known;
        // a number the instruction does not contain is a constant computed, and names no relation. The block size
        // represented in the immediate field is a number, and names no dim
        const int unmatched = ((s_relation[candidate] == FRAME_NUMBER) && !number_matches) ||
                              ((s_relation[candidate] == FRAME_DIM) && dim_in_immediate);
        for (unsigned int read = 0u; read < GATE_CASES; read += 1u)
        {
            const unsigned int thread = khw_frame_thread(read);
            unsigned long long host = 0ULL;
            frame_answer(s_relation[candidate], thread, s_frame_word[thread], reading[candidate], &host);
            const AnswerBracket bracket = {1, host, host};
            s_fails[candidate][read] =
                (answer_read(&bracket, question->outcome, question->answered[thread]) != ANSWER_ALIKE) ? 1u : 0u;
            as_nothing = as_nothing && s_nothing_answered[read] && (s_nothing[read] == host);
        }
        for (unsigned int read = 0u; (as_nothing || unmatched) && (read < GATE_CASES); read += 1u)
        {
            s_fails[candidate][read] = 1u;
        }
    }
    unsigned char survives[GATE_CANDIDATES];
    form->anchor = (unsigned int)LADDER_ANCHOR_COUNT;
    form->frame = (unsigned int)FRAME_RELATION_COUNT;
    form->wide = (unsigned int)WIDE_RELATION_COUNT;
    form->swapped = 0;
    form->signed_read = 0;
    form->signedness_queried = 0;
    form->survivors = gate_survivors(s_fails, KHW_FRAME_CANDIDATES, GATE_CASES, survives);
    for (unsigned int candidate = 0u; candidate < KHW_FRAME_CANDIDATES; candidate += 1u)
    {
        if (survives[candidate] != 0u)
        {
            form->frame = s_relation[candidate];
            form->reading = reading[candidate];
            return 1;
        }
    }
    return 0;
}

static int khw_frame_relation_queried(unsigned long long low, unsigned long long high, KhwAnswered *form)
{
    form->low = low;
    form->high = high;
    khw_frame_cases_written();
    khw_round_emptied();
    const unsigned int nothing_at = khw_frame_pooled(s_unreached_low, s_unreached_high, s_frame_word, FRAME_CASES);
    const unsigned int asked_at = khw_frame_pooled(low, high, s_frame_word, FRAME_CASES);
    khw_round_carried();
    int answered = 0;
    if ((nothing_at < SCHEDULER_ROUND_MAX) && (asked_at < SCHEDULER_ROUND_MAX))
    {
        khw_frame_nothing_read(&s_pool[nothing_at]);
        answered = khw_frame_of(&s_pool[asked_at], form);
    }
    khw_round_emptied();
    return answered;
}

// The relation: the union of the candidates written, a form's relation found, read and queried, and the
// first round

void khw_union_written(void)
{
    if (s_union_cases != 0u)
    {
        return;
    }
    for (unsigned int at = 0u; at < LADDER_CASE_COUNT; at += 1u)
    {
        const LadderQuestion *const question = &s_ladder_cases[at];
        if ((question->words < 2u) || (s_ladder_measured[question->anchor] != 0))
        {
            continue;
        }
        for (unsigned int order = 0u; order < 2u; order += 1u)
        {
            const unsigned int first = (order == 0u) ? question->word[0] : question->word[1];
            const unsigned int second = (order == 0u) ? question->word[1] : question->word[0];
            int already_present = 0;
            for (unsigned int place = 0u; (place < s_union_cases) && !already_present; place += 1u)
            {
                already_present = (s_union_word[place][0] == first) && (s_union_word[place][1] == second);
            }
            if (!already_present && (s_union_cases < GATE_CASES))
            {
                s_union_word[s_union_cases][0] = first;
                s_union_word[s_union_cases][1] = second;
                s_union_cases += 1u;
            }
        }
    }
    for (unsigned int anchor = 0u; anchor < (unsigned int)LADDER_ANCHOR_COUNT; anchor += 1u)
    {
        if (s_ladder_measured[anchor] != 0)
        {
            continue;
        }
        for (int swapped = 0; swapped < 2; swapped += 1)
        {
            const KhwCandidate plain = {anchor, swapped, 0};
            const KhwCandidate read_signed = {anchor, swapped, 1};
            int reads_two_ways = 0;
            for (unsigned int place = 0u; place < s_union_cases; place += 1u)
            {
                reads_two_ways = reads_two_ways || (khw_candidate_answer(&plain, s_union_word[place]) !=
                                                    khw_candidate_answer(&read_signed, s_union_word[place]));
            }
            if (s_candidates < GATE_CANDIDATES)
            {
                s_candidate[s_candidates] = plain;
                s_candidates += 1u;
            }
            if (reads_two_ways && (s_candidates < GATE_CANDIDATES))
            {
                s_candidate[s_candidates] = read_signed;
                s_candidates += 1u;
            }
        }
    }
}

// The relation that `question` answers, put over the cases that khw_union_written writes, and read by the gate (P2).
// The gate reads each case of each candidate as P11 reads it, against the answer of the host. A candidate fails a case
// that it does not read alike, and no cost enters S, and the survivors are the conjunction over every case. The call
// keeps in `form` the first survivor in the order of the ladder, in order before swapped and plain before signed. It
// keeps it with the count of survivors and its reading (Q11). The return is 1 where one survived, 0 where none did
int khw_relation_of(const RunQuestion *question, KhwAnswered *form, int guarded)
{
    static unsigned char s_fails[GATE_CANDIDATES][GATE_CASES];
    form->anchor = (unsigned int)LADDER_ANCHOR_COUNT;
    form->frame = (unsigned int)FRAME_RELATION_COUNT;
    form->wide = (unsigned int)WIDE_RELATION_COUNT;
    form->swapped = 0;
    form->signed_read = 0;
    form->signedness_queried = 0;
    form->survivors = 0u;
    for (unsigned int candidate = 0u; candidate < s_candidates; candidate += 1u)
    {
        // the call reads a question put plain against the register relations alone. It reads one put with the store
        // guarded against the predicate relations alone. Each kernel reads the relations of the other as nothing
        const int predicate = ladder_predicate(s_candidate[candidate].anchor);
        for (unsigned int place = 0u; place < s_union_cases; place += 1u)
        {
            const unsigned int host = khw_candidate_answer(&s_candidate[candidate], s_union_word[place]);
            const AnswerBracket bracket = {1, host, host};
            s_fails[candidate][place] =
                ((predicate != (guarded != 0)) ||
                 (answer_read(&bracket, question->outcome, question->answered[place]) != ANSWER_ALIKE))
                    ? 1u
                    : 0u;
        }
    }
    unsigned char survives[GATE_CANDIDATES];
    form->survivors = gate_survivors(s_fails, s_candidates, s_union_cases, survives);
    for (unsigned int candidate = 0u; candidate < s_candidates; candidate += 1u)
    {
        if (survives[candidate] == 0u)
        {
            continue;
        }
        form->anchor = s_candidate[candidate].anchor;
        form->swapped = s_candidate[candidate].swapped;
        form->signed_read = s_candidate[candidate].signed_read;
        // a relation no case of which reads two ways leaves the part nothing to answer about signedness
        for (unsigned int other = 0u; other < s_candidates; other += 1u)
        {
            form->signedness_queried = form->signedness_queried || ((s_candidate[other].anchor == form->anchor) &&
                                                                    (s_candidate[other].swapped == form->swapped) &&
                                                                    s_candidate[other].signed_read);
        }
        return 1;
    }
    return 0;
}

// The gate reads each case of each wide relation against the 64-bit answer of the host, the low word in `low` and the
// high word in `high`. A relation fails a case where either half does not leave the record of the host
// (wide_recorded). The host reads the parameter at the cases' address of each half. The survivors are the conjunction
// over every case.
//
// Where `frame` is 0, a relation of the frame fails every case, because the wide frame round reads it. Where `frame`
// is 1, a product fails every case. Also a relation fails every case where both halves of nothing (`nothing_low` and
// `nothing_high`) leave its record on every case
static int khw_wide_read(const RunQuestion *low, const RunQuestion *high, const RunQuestion *nothing_low,
                         const RunQuestion *nothing_high, int frame, KhwAnswered *form)
{
    static unsigned char s_fails[GATE_CANDIDATES][GATE_CASES];
    form->anchor = (unsigned int)LADDER_ANCHOR_COUNT;
    form->frame = (unsigned int)FRAME_RELATION_COUNT;
    form->wide = (unsigned int)WIDE_RELATION_COUNT;
    form->swapped = 0;
    form->signed_read = 0;
    form->signedness_queried = 0;
    form->survivors = 0u;
    const unsigned int cases = (low->cases < GATE_CASES) ? low->cases : GATE_CASES;
    if ((cases == 0u) || (high->cases != low->cases))
    {
        return 0;
    }
    const RunQuestion *const half_question[2] = {low, high};
    const RunQuestion *const half_nothing[2] = {nothing_low, nothing_high};
    const int nothing_read = (nothing_low != NULL) && (nothing_high != NULL) && (nothing_low->cases >= cases) &&
                             (nothing_high->cases >= cases);
    for (unsigned int relation = 0u; relation < (unsigned int)WIDE_RELATION_COUNT; relation += 1u)
    {
        int as_nothing = nothing_read;
        for (unsigned int place = 0u; place < cases; place += 1u)
        {
            unsigned char fails = (wide_frame(relation) != (frame != 0)) ? 1u : 0u;
            for (unsigned int half = WIDE_LOW; half <= WIDE_HIGH; half += 1u)
            {
                const RunQuestion *const question = half_question[half];
                unsigned long long host = 0ULL;
                (void)wide_answer(relation, low->word[place], question->cases_address, &host);
                const unsigned long long recorded = wide_recorded(relation, low->word[place], host, half);
                const AnswerBracket bracket = {1, recorded, recorded};
                fails |= ((EMBED_CALL(memor.cmp, MemoriaCfg, .src = question->word[place], .other = low->word[place],
                                      .bytes = WIDE_CASE_WORDS * sizeof(low->word[place][0])) != 0) ||
                          (answer_read(&bracket, question->outcome, question->answered[place]) != ANSWER_ALIKE))
                             ? 1u
                             : 0u;
                as_nothing = as_nothing && (half_nothing[half]->outcome == RUN_ANSWERED) &&
                             (half_nothing[half]->answered[place] == recorded);
            }
            s_fails[relation][place] = fails;
        }
        for (unsigned int place = 0u; as_nothing && (place < cases); place += 1u)
        {
            s_fails[relation][place] = 1u;
        }
    }
    unsigned char survives[GATE_CANDIDATES];
    form->survivors = gate_survivors(s_fails, (unsigned int)WIDE_RELATION_COUNT, cases, survives);
    for (unsigned int relation = 0u; relation < (unsigned int)WIDE_RELATION_COUNT; relation += 1u)
    {
        if (survives[relation] != 0u)
        {
            form->wide = relation;
            return 1;
        }
    }
    return 0;
}

int khw_wide_of(const RunQuestion *low, const RunQuestion *high, KhwAnswered *form)
{
    return khw_wide_read(low, high, NULL, NULL, 0, form);
}

int khw_wide_frame_of(const RunQuestion *low, const RunQuestion *high, const RunQuestion *nothing_low,
                      const RunQuestion *nothing_high, KhwAnswered *form)
{
    return khw_wide_read(low, high, nothing_low, nothing_high, 1, form);
}

// The relation the code in s_code answers, queried of the part in one query over the cases khw_union_written writes and
// read by the gate (khw_relation_of). 1 where one relation survived
static int khw_relation_read(KhwAnswered *form)
{
    static unsigned long long s_answered[RUN_CASES_MAX];
    khw_union_written();
    khw_question_put(s_union_word, s_union_cases, s_probe_place, s_answered);
    return khw_relation_of(&s_question, form, khw_store_is_guarded());
}

// 1 where `question`, put plain, answered the second word on every case. The probe did not change the register that
// the kernel stores, as a form that writes a predicate does. The call then puts the question again with the store
// guarded
int khw_second_word_located(const RunQuestion *question)
{
    if (question->outcome != RUN_ANSWERED)
    {
        return 0;
    }
    for (unsigned int place = 0u; place < question->cases; place += 1u)
    {
        if (question->answered[place] != (unsigned long long)question->word[place][1])
        {
            return 0;
        }
    }
    return 1;
}

int khw_answer_predicate_kept(unsigned long long low)
{
    const unsigned long long key = (1ULL << KHW_TURN_FIRST) - 1ULL;
    unsigned long long at = 0ULL;
    KhwAnswered kept;
    while (khw_form_kept_next(&at, &kept))
    {
        if (((kept.low ^ low) & key) != 0ULL)
        {
            continue;
        }
        for (unsigned int run = 0u; run < kept.runs; run += 1u)
        {
            if ((kept.type[run] == KHW_TYPE_PREDICATE) && (kept.anchor < (unsigned int)LADDER_ANCHOR_COUNT) &&
                (kept.place[run] == s_ladder_words[kept.anchor]))
            {
                return 1;
            }
        }
    }
    return 0;
}

// A plain read that answers the second word on every case reads a copy of the second word. A form that writes a
// predicate and no register answers the same. Thus the guarded read decides. The guarded read puts the seed with P0 in
// the predicate that it writes (khw_predicates_kept). Thus the form keeps the encoding that the guarded read put.
//
// Where the guarded read answers none, the copy stays only for a key that writes no predicate. For a key that writes a
// predicate at the place of its answer, the copy is the answer of a probe that wrote no register. Then no relation
// stays
int khw_relation_settled(KhwAnswered *form, int plain_answered, const KhwAnswered *guarded, int guarded_answered,
                         int writes_predicate)
{
    if (guarded_answered)
    {
        *form = *guarded;
        return 1;
    }
    if (writes_predicate)
    {
        form->anchor = (unsigned int)LADDER_ANCHOR_COUNT;
        return 0;
    }
    return plain_answered;
}

// the relation that `low` and `high` at the probe place answers, read as khw_relation_read reads it. The call reads it
// plain. Where the second word stayed as it was on every case, it also reads it with the store guarded. Where the
// guarded read answers no relation, the call puts the guarded seed again with its not bit turned (khw_not_turned).
// Then khw_relation_settled keeps one of the reads, with the predicate writes of the key in the machine file
// (khw_answer_predicate_kept). The return is 1 where one relation answered
static int khw_relation_queried(unsigned long long low, unsigned long long high, KhwAnswered *form)
{
    form->low = low;
    form->high = high;
    khw_store_guarded(0);
    khw_code_put(s_code, s_probe_place, low, high);
    int answered = khw_relation_read(form);
    if (khw_second_word_located(&s_question))
    {
        const int writes_predicate = khw_answer_predicate_kept(low);
        KhwAnswered guarded = *form;
        unsigned int not_place = KHW_NOT_NONE;
        (void)khw_predicates_kept(KHW_TURN_FIRST, &guarded.low, &guarded.high, &not_place);
        khw_store_guarded(1);
        khw_code_put(s_code, s_probe_place, guarded.low, guarded.high);
        int guarded_answered = khw_relation_read(&guarded);
        if (!guarded_answered && khw_not_turned(not_place, &guarded.low, &guarded.high))
        {
            khw_code_put(s_code, s_probe_place, guarded.low, guarded.high);
            guarded_answered = khw_relation_read(&guarded);
        }
        khw_store_guarded(0);
        answered = khw_relation_settled(form, answered, &guarded, guarded_answered, writes_predicate);
    }
    return answered;
}

// The first round: the own relation of the kernel and the probe place, put together, because neither waits on the
// answer of the other. The question of the kernel is the kernel that the system accepted, over the cases that
// khw_union_written writes. Every instruction of it waits on all six barriers, with no other change. The gate reads
// its relation.
//
// Where the kernel listing names a probe place, that is the probe place, the answer of the part in its .ksc. The call
// puts nothing for it. Else the questions of the probe place are the kernel over one case. In turn, each place but the
// unreached ones holds the encoding of its unreached places. The probe place is the first place whose answer comes back
// as the second word of the case. Then nothing wrote the register that the kernel stores.
//
// The call then puts the relation that answered once more, over its own cases, and times its launches into
// `nanoseconds`, 0 where the part gave no time. The return is 1 where the kernel answered a relation, with its probe
// place through `kernel_place`. Where none answered so, the probe place is past every place
static int khw_first_round(KhwAnswered *kernel, unsigned int *kernel_place, unsigned long long *nanoseconds)
{
    static unsigned int s_word[RUN_CASES_MAX][2];
    static unsigned int s_plain[RUN_CASES_MAX];
    static unsigned int s_signed[RUN_CASES_MAX];
    static unsigned long long s_answered[RUN_CASES_MAX];
    unsigned int place_of[SCHEDULER_ROUND_MAX];
    const unsigned int probed_case[1][2] = {{3u, 5u}};
    *nanoseconds = 0ULL;
    *kernel_place = s_kernel_places;
    s_unreached_low =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[(s_kernel_places - 1u) * KHW_INSTRUCTION],
                   .width = MMGR_ENDIAN_64);
    s_unreached_high =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[(s_kernel_places - 1u) * KHW_INSTRUCTION] + 8u,
                   .width = MMGR_ENDIAN_64);
    khw_union_written();
    khw_round_emptied();
    const unsigned int kernel_at = khw_pooled(s_kernel_places, 0ULL, 0ULL, s_union_word, s_union_cases);
    // the call puts the places only where the kernel listing names no probe place. A place put with the unreached
    // encoding runs the kernel without that place, and a place that the addresses depend on faults the part
    for (unsigned int place = 0u; (s_kernel_probe_place >= s_kernel_places) && (place < s_kernel_places); place += 1u)
    {
        const unsigned long long low = EMBED_CALL(
            parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[place * KHW_INSTRUCTION], .width = MMGR_ENDIAN_64);
        const unsigned long long high =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[place * KHW_INSTRUCTION] + 8u,
                       .width = MMGR_ENDIAN_64);
        if ((low == s_unreached_low) && (high == s_unreached_high))
        {
            continue;
        }
        const unsigned int at = khw_pooled(place, s_unreached_low, s_unreached_high, probed_case, 1u);
        if (at < SCHEDULER_ROUND_MAX)
        {
            place_of[at] = place;
        }
    }
    khw_round_carried();
    const int related = khw_relation_of(&s_pool[kernel_at], kernel, 0);
    *kernel_place = (s_kernel_probe_place < s_kernel_places) ? s_kernel_probe_place : *kernel_place;
    for (unsigned int at = kernel_at + 1u; (at < s_pooled) && (*kernel_place == s_kernel_places); at += 1u)
    {
        *kernel_place =
            ((s_pool[at].outcome == RUN_ANSWERED) && (s_pool[at].answered[0] == (unsigned long long)probed_case[0][1]))
                ? place_of[at]
                : *kernel_place;
    }
    khw_round_emptied();
    if (!related)
    {
        return 0;
    }
    khw_kernel_put(s_code);
    const unsigned int count = khw_anchor_cases(kernel->anchor, kernel->swapped, s_word, s_plain, s_signed);
    s_launches = KHW_LAUNCHES;
    const int timed = khw_question_put(s_word, count, s_probe_place, s_answered);
    s_launches = 0u;
    *nanoseconds = timed ? s_question.nanoseconds : 0ULL;
    return 1;
}

// The relation: the fields queried

// The runs of a predicate form, read from its own encoding, with no question queried:
//
// - a run inside a field that the .ksc names for a predicate that holds P0 is the destination, the place of the
//   answer, a predicate. One that holds another predicate is an operand with no place.
// - a run inside a register field that holds the register of the first word is the place of the first word. One that
//   holds the register of the second word is the place of the second. It is the other way round where the form reads
//   the words swapped.
// - every other run is an operand with no place, kept as seen.
//
// The phase reads as classified where a run is at every place of the tuple of the relation, and as void otherwise
static void khw_predicate_runs_read(KhwAnswered *form)
{
    static const char *const s_predicate_fields[] = {"guard", "pl", "pu", "pv", "pg", "po", "pt"};
    const unsigned int words = s_ladder_words[form->anchor];
    for (unsigned int run = 0u; run < form->runs; run += 1u)
    {
        char field[64] = "";
        unsigned int first = 0u;
        unsigned int bits = 0u;
        form->place[run] = KHW_PLACE_NONE;
        form->type[run] = KHW_TYPE_REGISTER;
        if (!khw_field_covering(form->first[run], form->last[run], field, sizeof(field), &first, &bits))
        {
            continue;
        }
        const unsigned long long value = khw_run_read(form->low, form->high, first, first + bits - 1u);
        int predicate = 0;
        for (unsigned int each = 0u; each < (sizeof(s_predicate_fields) / sizeof(s_predicate_fields[0])); each += 1u)
        {
            predicate =
                predicate || (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = field, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                         .other = s_predicate_fields[each], .ci = EMBED_FALSE));
        }
        if (predicate)
        {
            form->type[run] = KHW_TYPE_PREDICATE;
            form->place[run] = ((value == 0ULL) &&
                                (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = field,
                                             .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "guard", .ci = EMBED_FALSE)))
                                   ? words
                                   : KHW_PLACE_NONE;
        }
        else if (value == KHW_FIRST_REGISTER)
        {
            form->place[run] = (form->swapped != 0) ? 1u : 0u;
        }
        else if (value == KHW_SECOND_REGISTER)
        {
            form->place[run] = (form->swapped != 0) ? 0u : 1u;
        }
    }
    // a register run at a place goes whole to its register field, as the register pass reads a ladder form
    khw_register_runs_whole(form);
    form->phase = khw_places_whole(form->place, form->runs, words) ? KHW_PHASE_CLASSIFIED : KHW_PHASE_VOID;
}

static void khw_registers_read(KhwAnswered *form, unsigned int at, const KhwStaged *stage, unsigned int stage_number)
{
    if (form->frame != (unsigned int)FRAME_RELATION_COUNT)
    {
        (stage_number == 0u) ? khw_frame_addresses_read(form, at, stage) : khw_frame_registers_read(form, at, stage);
        return;
    }
    if (khw_form_is_wide_frame(form))
    {
        khw_wide_frame_registers_read(form, at, stage);
        return;
    }
    if (khw_form_is_wide(form))
    {
        khw_wide_registers_read(form, at, stage);
        return;
    }
    if (ladder_predicate(form->anchor))
    {
        khw_predicate_runs_read(form);
        return;
    }
    khw_ladder_registers_read(form, at, stage);
}

// The forms of `s_staged` from `first` to `staged`, read from the round carried, each as `stage_number` reads it. The
// questions of a form start at its place in the round. They end at the place of the next form, or at the end.
//
// The call does not read a form with a question that did not reach the part. It marks the form in `unreached` at its
// place in the list of the pass. Thus the form keeps its phase, and a later stage of the pass does not query it. The
// return is the count whose phase then reads as classified
static unsigned int khw_staged_read(KhwStaged *staged_forms, unsigned int first, unsigned int staged,
                                    unsigned int stage_number, unsigned char *unreached)
{
    unsigned int classified = 0u;
    for (unsigned int read = first; read < staged; read += 1u)
    {
        const unsigned int end = ((read + 1u) < staged) ? staged_forms[read + 1u].at : s_pooled;
        if (!khw_round_reached(staged_forms[read].at, end - staged_forms[read].at))
        {
            unreached[staged_forms[read].listed] = 1u;
            continue;
        }
        khw_registers_read(staged_forms[read].form, staged_forms[read].at, &staged_forms[read], stage_number);
        classified += (staged_forms[read].form->phase == KHW_PHASE_CLASSIFIED) ? 1u : 0u;
    }
    return classified;
}

// the questions that a stage queries of `form`, pooled into `staged` where it is not NULL. For the first stage of a
// frame form, they are two for each field of the form at the probe place. The field goes whole to the register of the
// index, and to that of the record. A frame form that holds its address queries none of them.
//
// A wide product form sets each whole register field of khw_register_fields to each setting of the stage. A ladder form
// that is no predicate form does the same. Otherwise they are the settings of each run for the stage, with the run set
// to each. The return is the count
static unsigned int khw_stage_pooled(const KhwAnswered *form, unsigned int stage, const KhwStaged *staged)
{
    unsigned int pooled = 0u;
    const int ladder = (form->frame == (unsigned int)FRAME_RELATION_COUNT) && !khw_form_is_wide(form) &&
                       !ladder_predicate(form->anchor);
    if ((khw_form_is_wide(form) && !khw_form_is_wide_frame(form)) || ladder)
    {
        unsigned int first[KHW_RUNS];
        unsigned int bits[KHW_RUNS];
        unsigned int settings[KHW_SETTINGS];
        const unsigned int fields = khw_register_fields(form, first, bits);
        const unsigned int probes = khw_run_settings(form, stage, 0u, settings);
        for (unsigned int field = 0u; field < fields; field += 1u)
        {
            for (unsigned int setting = 0u; setting < probes; setting += 1u)
            {
                unsigned long long low = form->low;
                unsigned long long high = form->high;
                khw_run_write(&low, &high, first[field], first[field] + bits[field] - 1u, settings[setting]);
                if (staged != NULL)
                {
                    khw_staged_pooled(staged, low, high);
                }
                pooled += 1u;
            }
        }
        return pooled;
    }
    if ((form->frame != (unsigned int)FRAME_RELATION_COUNT) && (stage == 0u))
    {
        // a frame form that holds its address, from the listing, queries nothing in the first stage
        if (khw_frame_addressed(form))
        {
            return 0u;
        }
        unsigned int first[KHW_RUNS];
        unsigned int bits[KHW_RUNS];
        const unsigned int fields = khw_probe_fields(first, bits);
        const unsigned int settings[2] = {khw_fixed_register("index"), khw_fixed_register("record")};
        for (unsigned int field = 0u; field < fields; field += 1u)
        {
            for (unsigned int setting = 0u; setting < 2u; setting += 1u)
            {
                unsigned long long low = form->low;
                unsigned long long high = form->high;
                khw_run_write(&low, &high, first[field], first[field] + bits[field] - 1u, settings[setting]);
                if (staged != NULL)
                {
                    khw_staged_pooled(staged, low, high);
                }
                pooled += 1u;
            }
        }
        return pooled;
    }
    for (unsigned int run = 0u; run < form->runs; run += 1u)
    {
        unsigned int settings[KHW_SETTINGS];
        const unsigned int probes = khw_run_settings(form, stage, run, settings);
        for (unsigned int setting = 0u; setting < probes; setting += 1u)
        {
            unsigned long long low = form->low;
            unsigned long long high = form->high;
            khw_run_write(&low, &high, form->first[run], form->last[run], settings[setting]);
            if (staged != NULL)
            {
                khw_staged_pooled(staged, low, high);
            }
            pooled += 1u;
        }
    }
    return pooled;
}

// The first true case and the first false case of the predicate form `form` (khw_predicate_case), into `on_true` and
// `on_false`, with what the true case writes in `written`. The return is 1, or 0 where the form has no case of either
static int khw_tie_cases(const KhwAnswered *form, unsigned int on_true[1][2], unsigned int on_false[1][2],
                         unsigned long long *written)
{
    int found_true = 0;
    int found_false = 0;
    unsigned int word[2] = {0u, 0u};
    unsigned long long expected = 0ULL;
    for (unsigned int which = 0u;
         !(found_true && found_false) &&
         khw_predicate_case(form->anchor, form->swapped, form->signed_read, which, word, &expected);
         which += 1u)
    {
        const int is_false = (expected == (unsigned long long)RUN_UNWRITTEN_WORD);
        if (!is_false && !found_true)
        {
            on_true[0][0] = word[0];
            on_true[0][1] = word[1];
            *written = expected;
            found_true = 1;
        }
        if (is_false && !found_false)
        {
            on_false[0][0] = word[0];
            on_false[0][1] = word[1];
            found_false = 1;
        }
    }
    return found_true && found_false;
}

// The questions of the tie round of `form`, pooled with the store guarded, and their count. For each candidate run
// (khw_tie_candidates), the call turns the run and the bit past the combined predicate together. It puts that over the
// true case and then over the false case. The call pools nothing where `pool` is 0, and counts only
static unsigned int khw_ties_pooled(const KhwAnswered *form, unsigned int guard_first, unsigned int guard_bits,
                                    int pool)
{
    unsigned int on_true[1][2];
    unsigned int on_false[1][2];
    unsigned long long written = 0ULL;
    unsigned int not_run = 0u;
    unsigned int candidate[KHW_RUNS];
    const unsigned int candidates = khw_tie_candidates(form, guard_first, guard_bits, &not_run, candidate);
    if ((candidates == 0u) || !khw_tie_cases(form, on_true, on_false, &written))
    {
        return 0u;
    }
    for (unsigned int at = 0u; pool && (at < candidates); at += 1u)
    {
        unsigned long long low = form->low;
        unsigned long long high = form->high;
        const unsigned int run = candidate[at];
        khw_run_write(&low, &high, form->first[run], form->first[run],
                      khw_run_read(low, high, form->first[run], form->first[run]) ^ 1ULL);
        khw_run_write(&low, &high, form->first[not_run], form->first[not_run],
                      khw_run_read(low, high, form->first[not_run], form->first[not_run]) ^ 1ULL);
        khw_store_guarded(1);
        khw_pooled(s_probe_place, low, high, on_true, 1u);
        khw_pooled(s_probe_place, low, high, on_false, 1u);
        khw_store_guarded(0);
    }
    return 2u * candidates;
}

// The ties of the forms of `staged` from `first` to `count`, read from the carried round (khw_ties_read). The return
// is the count of forms with a tied run
static unsigned int khw_ties_staged_read(const KhwStaged *staged, unsigned int first, unsigned int count,
                                         unsigned int guard_first, unsigned int guard_bits)
{
    unsigned int tied = 0u;
    for (unsigned int at = first; at < count; at += 1u)
    {
        unsigned int not_run = 0u;
        unsigned int candidate[KHW_RUNS];
        const unsigned int candidates =
            khw_tie_candidates(staged[at].form, guard_first, guard_bits, &not_run, candidate);
        tied += (khw_ties_read(staged[at].form, not_run, candidate, candidates, &s_pool[staged[at].at],
                               staged[at].expected) != 0u)
                    ? 1u
                    : 0u;
    }
    return tied;
}

// The tie round over the classified predicate forms of `forms`, `count` of them, with `staged` as the table of the
// forms of a round. A form that combines a predicate turns each of its one-bit runs with the bit past that predicate,
// in shared rounds. A run that answers as the form on both cases ties to that bit (khw_ties_read). The return is
// the count of forms with a tied run
static unsigned int khw_fields_tied(KhwAnswered *const *forms, unsigned int count, KhwStaged *staged)
{
    unsigned int guard_first = 0u;
    unsigned int guard_bits = 0u;
    if (!khw_field_read("guard", &guard_first, &guard_bits))
    {
        return 0u;
    }
    unsigned int tied = 0u;
    unsigned int staged_count = 0u;
    unsigned int first = 0u;
    for (unsigned int at = 0u; (at < count) && (staged_count < KHW_FORMS); at += 1u)
    {
        KhwAnswered *const form = forms[at];
        if ((form->phase != KHW_PHASE_CLASSIFIED) || (form->frame != (unsigned int)FRAME_RELATION_COUNT) ||
            !ladder_predicate(form->anchor))
        {
            continue;
        }
        const unsigned int pooled = khw_ties_pooled(form, guard_first, guard_bits, 0);
        if (pooled == 0u)
        {
            continue;
        }
        if (!khw_round_room(pooled, 1u))
        {
            khw_round_carried();
            tied += khw_ties_staged_read(staged, first, staged_count, guard_first, guard_bits);
            first = staged_count;
            khw_round_emptied();
        }
        unsigned int on_true[1][2];
        unsigned int on_false[1][2];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &staged[staged_count], .bytes = sizeof(staged[0]), .val = 0);
        staged[staged_count].form = form;
        staged[staged_count].at = s_pooled;
        (void)khw_tie_cases(form, on_true, on_false, &staged[staged_count].expected);
        khw_ties_pooled(form, guard_first, guard_bits, 1);
        staged_count += 1u;
    }
    if (staged_count != first)
    {
        khw_round_carried();
        tied += khw_ties_staged_read(staged, first, staged_count, guard_first, guard_bits);
        khw_round_emptied();
    }
    return tied;
}

// The register runs of every turned form of `forms`, `count` of them: the second field pass, in shared rounds over
// KHW_STAGES stages. In each stage, the call sets the turns found of each form to each setting that the stage gives the
// run (khw_run_settings). That is over the same case, one question for each setting of each run, with as many forms in
// a round as the pool holds.
//
// The call reads what came back into the operand runs of each form. It reads the addresses of the frame forms after
// the first stage, and the phase of every form, classified or void, after its last. Then the tie round
// (khw_fields_tied) reads the tied runs of the classified predicate forms. The return is the count of forms classified
static unsigned int khw_fields_registers(KhwAnswered *const *forms, unsigned int count)
{
    static KhwStaged s_staged[KHW_FORMS];
    // each form of the list with a question that did not reach the part, at its place in the list
    static unsigned char s_unreached[KHW_FORMS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_unreached, .bytes = sizeof(s_unreached), .val = 0);
    unsigned int classified = 0u;
    for (unsigned int stage_number = 0u; stage_number < KHW_STAGES; stage_number += 1u)
    {
        unsigned int staged = 0u;
        unsigned int first = 0u;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            KhwStaged *const stage = &s_staged[staged];
            EMBED_CALL(memor.set, MemoriaCfg, .dst = stage, .bytes = sizeof(*stage), .val = 0);
            stage->listed = at;
            if (s_unreached[at] != 0u)
            {
                continue;
            }
            // a wide frame form queries nothing in the first stage. Its address comes from the kept form, because a
            // 64-bit access through the index or the record register is not always at a multiple of 8. Its register
            // fields come whole, so that the second stage writes a whole register into each
            if ((stage_number == 0u) && khw_form_is_wide_frame(forms[at]))
            {
                (void)khw_wide_address_read(forms[at]);
                (void)khw_wide_frame_fields_read(forms[at]);
                continue;
            }
            // the register fields of a frame form come whole after the first stage reads its address. Thus the second
            // stage writes a whole register into each, and a register run in part of a field does not stay
            if ((stage_number != 0u) && (forms[at]->frame != (unsigned int)FRAME_RELATION_COUNT))
            {
                (void)khw_frame_fields_read(forms[at]);
            }
            const unsigned int pooled = khw_stage_pooled(forms[at], stage_number, NULL);
            // a predicate form queries nothing. The call reads its runs from its own encoding in the first stage
            if ((pooled == 0u) && (stage_number == 0u) && (forms[at]->frame == (unsigned int)FRAME_RELATION_COUNT) &&
                ladder_predicate(forms[at]->anchor))
            {
                khw_predicate_runs_read(forms[at]);
                classified += (forms[at]->phase == KHW_PHASE_CLASSIFIED) ? 1u : 0u;
                continue;
            }
            if ((pooled == 0u) || !khw_turning_case(forms[at], stage))
            {
                continue;
            }
            if (!khw_round_room(pooled, stage->count))
            {
                khw_round_carried();
                classified += khw_staged_read(s_staged, first, staged, stage_number, s_unreached);
                first = staged;
                khw_round_emptied();
            }
            stage->at = s_pooled;
            khw_stage_pooled(forms[at], stage_number, stage);
            staged += 1u;
        }
        if (staged != first)
        {
            if (s_pooled != 0u)
            {
                khw_round_carried();
            }
            classified += khw_staged_read(s_staged, first, staged, stage_number, s_unreached);
            khw_round_emptied();
        }
    }
    // the tie round reads the types that the predicate forms got above, and so it comes after them
    (void)khw_fields_tied(forms, count, s_staged);
    return classified;
}

// A form's fields queried whole, the turns then the register-runs, for the learn loop that queries both of a form in
// one run. The split passes query them apart over every form at once, a cross-check reading the register-runs the turns
// find between
void khw_fields_queried(KhwAnswered *form)
{
    KhwAnswered *const one[1] = {form};
    if (khw_fields_turns(one, 1u) != 0u)
    {
        khw_fields_registers(one, 1u);
    }
}

// The relation: the fields queried

// the aligned offset of the second word of a record. A load and a store answer it apart, and a number answers as
// itself
#define KHW_OFFSET_WORD 4u

// 1 where the run `run` of `form` lies inside the field that the .ksc of the part names `immediate`
static int khw_run_immediate(const KhwAnswered *form, unsigned int run)
{
    char field[64] = "";
    unsigned int first = 0u;
    unsigned int bits = 0u;
    return khw_field_covering(form->first[run], form->last[run], field, sizeof(field), &first, &bits) &&
           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = field, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "immediate", .ci = EMBED_FALSE));
}

// The settings of the second stage for `run` of the wide frame form `form`, into `settings`. A run inside the immediate
// field takes its own value and the value WIDE_OFFSET_STEP past it. Thus each 64-bit access stays at an address that
// is a multiple of 8. A run that is a whole register field of khw_register_fields takes the low register of the pair
// and the zero register that the .ksc names. Every other run takes no setting, as the guard, the bit that negates it,
// and a bit of a field that holds no register. The return is the count, or 0 where the .ksc names no zero register
static unsigned int khw_wide_frame_settings(const KhwAnswered *form, unsigned int run, unsigned int *settings)
{
    if (khw_run_immediate(form, run))
    {
        // the run lies inside the immediate field of 32 bits. Thus its value fits in an unsigned int
        const unsigned int seeded =
            (unsigned int)khw_run_read(form->low, form->high, form->first[run], form->last[run]);
        settings[0] = seeded;
        settings[1] = seeded + WIDE_OFFSET_STEP;
        return 2u;
    }
    unsigned int first[KHW_RUNS];
    unsigned int bits[KHW_RUNS];
    const unsigned int fields = khw_register_fields(form, first, bits);
    int whole = 0;
    for (unsigned int field = 0u; field < fields; field += 1u)
    {
        whole = whole || ((form->first[run] == first[field]) && (form->last[run] == (first[field] + bits[field] - 1u)));
    }
    if (!whole)
    {
        return 0u;
    }
    const unsigned int zero = khw_fixed_register("zero");
    settings[0] = WIDE_LOW_REGISTER;
    settings[1] = zero;
    return (zero != KHW_FIXED_NONE) ? 2u : 0u;
}

// The settings that the call probes `run` of `form` with in `stage` of the register pass, into `settings`, which has
// room for KHW_SETTINGS. The return is the count, or 0 where the stage queries the run with nothing.
//
// The register fields of a ladder form take two settings in the first stage alone. They are the registers that the
// kernel leaves the words of the case in, and `run` names none of the fields. The register fields of a wide form take
// three settings in the first stage alone, and `run` names none of them.
//
// The runs of a frame form first take the index and record registers that the .ksc of the part names. Both hold
// addresses, so that the call reads no run as an address through a register that holds none. Then, with the address
// runs apart, a run inside the field that the .ksc names `immediate` takes 0 and KHW_OFFSET_WORD. Every other run takes
// 0 and the register that the kernel stores.
//
// A wide frame form takes its address from the kept form (khw_wide_address_read), and queries nothing in the first
// stage. In the second stage, each run apart from the address takes the settings of khw_wide_frame_settings
unsigned int khw_run_settings(const KhwAnswered *form, unsigned int stage, unsigned int run, unsigned int *settings)
{
    // a qualifier run is no operand, and the call queries no setting of it
    if ((run < form->runs) && (form->type[run] == KHW_TYPE_QUALIFIER))
    {
        return 0u;
    }
    if (khw_form_is_wide_frame(form))
    {
        return ((stage == 0u) || (form->type[run] == KHW_TYPE_ADDRESS)) ? 0u
                                                                        : khw_wide_frame_settings(form, run, settings);
    }
    // The register fields of a wide form take the two registers of the pair and the zero register, in the first stage
    // alone. The part refuses the high register in a field that holds a pair, and the zero register answers there. A
    // wide form queries nothing where the .ksc names no zero register
    if (khw_form_is_wide(form))
    {
        const unsigned int zero = khw_fixed_register("zero");
        settings[0] = WIDE_LOW_REGISTER;
        settings[1] = WIDE_HIGH_REGISTER;
        settings[2] = zero;
        return ((stage == 0u) && (zero != KHW_FIXED_NONE)) ? 3u : 0u;
    }
    // the call reads the runs of a predicate form from its own encoding, and queries no setting
    if ((form->frame == (unsigned int)FRAME_RELATION_COUNT) && ladder_predicate(form->anchor))
    {
        return 0u;
    }
    if (form->frame == (unsigned int)FRAME_RELATION_COUNT)
    {
        settings[0] = KHW_FIRST_REGISTER;
        settings[1] = KHW_SECOND_REGISTER;
        return (stage == 0u) ? 2u : 0u;
    }
    if ((stage == 0u) || (form->type[run] == KHW_TYPE_ADDRESS))
    {
        return 0u;
    }
    const int immediate = khw_run_immediate(form, run);
    settings[0] = KHW_FIRST_REGISTER;
    settings[1] = immediate ? KHW_OFFSET_WORD : KHW_SECOND_REGISTER;
    return 2u;
}

// the probe place's own form: the classified ladder form whose encoding the kernel's probe place contains, or NULL
// where none is yet
static const KhwAnswered *khw_probe_form(void)
{
    const unsigned long long low =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[s_probe_place * KHW_INSTRUCTION],
                   .width = MMGR_ENDIAN_64);
    const unsigned long long high =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[s_probe_place * KHW_INSTRUCTION] + 8u,
                   .width = MMGR_ENDIAN_64);
    for (unsigned int at = 0u; at < s_names; at += 1u)
    {
        const KhwAnswered *const form = &s_named[at];
        if ((form->phase == KHW_PHASE_CLASSIFIED) && (form->runs != 0u) && (form->low == low) && (form->high == high) &&
            (form->frame == (unsigned int)FRAME_RELATION_COUNT))
        {
            return form;
        }
    }
    return NULL;
}

// The fields of the instruction word, as the .ksc of the part gives them, that hold the operand runs of the probe-place
// form. They are the register fields where the call looks for the address of a frame form, each once, into `first` and
// `bits`, KHW_RUNS of each. The return is the count. It is 0 where the probe-place form has no class yet, or the .ksc
// names no index or record register to probe with
static unsigned int khw_probe_fields(unsigned int *first, unsigned int *bits)
{
    const KhwAnswered *const probed_form = khw_probe_form();
    unsigned int count = 0u;
    if ((probed_form == NULL) || (khw_fixed_register("index") == KHW_FIXED_NONE) ||
        (khw_fixed_register("record") == KHW_FIXED_NONE))
    {
        return 0u;
    }
    for (unsigned int run = 0u; run < probed_form->runs; run += 1u)
    {
        char field[64];
        unsigned int field_first = 0u;
        unsigned int field_bits = 0u;
        if ((probed_form->place[run] == KHW_PLACE_NONE) ||
            !khw_field_covering(probed_form->first[run], probed_form->last[run], field, sizeof(field), &field_first,
                                &field_bits))
        {
            continue;
        }
        int found = 0;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            found = found || (first[at] == field_first);
        }
        if (!found && (count < KHW_RUNS))
        {
            first[count] = field_first;
            bits[count] = field_bits;
            count += 1u;
        }
    }
    return count;
}

// The register fields of a ladder form, read from the carried round. Its questions are at `at` in s_pool and after, two
// for each field of khw_register_fields. The field goes whole to the first register, then to the second. The call
// reads each at the case of the stage. The call keeps a field that carries a register of an operand. For such a field,
// the part answered its two register questions as two different words with one answer, in one case.
//
// A field can answer one as the form writes its result, and another as the form reads a word. Its place comes from
// which of the two it is. A run of the turns in no register field leaves the form, as the guard, the bit that negates
// it and a flag. The return is the operand fields kept, each with its place in the tuple of the relation, and the phase
// becomes classified
void khw_ladder_registers_read(KhwAnswered *ladder_form, unsigned int at, const KhwStaged *stage)
{
    unsigned int field_first[KHW_RUNS];
    unsigned int field_bits[KHW_RUNS];
    const unsigned int fields = khw_register_fields(ladder_form, field_first, field_bits);
    const KhwCandidate form = {ladder_form->anchor, ladder_form->swapped, ladder_form->signed_read};
    const unsigned int first_twice[2] = {stage->word[0][0], stage->word[0][0]};
    const unsigned int second_twice[2] = {stage->word[0][1], stage->word[0][1]};
    const unsigned long long answer = khw_candidate_answer(&form, stage->word[0]);
    const unsigned long long first_twice_answer = khw_candidate_answer(&form, first_twice);
    const unsigned long long second_twice_answer = khw_candidate_answer(&form, second_twice);
    ladder_form->runs = 0u;
    for (unsigned int field = 0u; field < fields; field += 1u)
    {
        const RunQuestion *const first_question = &s_pool[at + (2u * field)];
        const RunQuestion *const second_question = &s_pool[at + (2u * field) + 1u];
        const int first_answered = (first_question->outcome == RUN_ANSWERED);
        const int second_answered = (second_question->outcome == RUN_ANSWERED);
        const unsigned long long first_answer = first_question->answered[stage->read_at];
        const unsigned long long second_answer = second_question->answered[stage->read_at];
        if (first_answered && second_answered && (first_answer != second_answer) && (ladder_form->runs < KHW_RUNS))
        {
            unsigned int place = KHW_PLACE_NONE;
            // the run that leaves the answer at the word that the own register of the kernel still holds wrote
            // nothing. That is where this form writes its result, the place of the answer, past the words
            if ((first_answer == (unsigned long long)stage->word[0][1]) ||
                (second_answer == (unsigned long long)stage->word[0][1]))
            {
                place = s_ladder_words[ladder_form->anchor];
            }
            // a run that answers the case at the first register, and the second word twice at the second, reads the
            // first word from the host. The reverse is also true. The host put the words of the relation swapped where
            // the form reads them so
            else if ((first_answer == answer) && (second_answer == second_twice_answer))
            {
                place = (ladder_form->swapped != 0) ? 1u : 0u;
            }
            else if ((second_answer == answer) && (first_answer == first_twice_answer))
            {
                place = (ladder_form->swapped != 0) ? 0u : 1u;
            }
            ladder_form->first[ladder_form->runs] = field_first[field];
            ladder_form->last[ladder_form->runs] = field_first[field] + field_bits[field] - 1u;
            ladder_form->place[ladder_form->runs] = place;
            ladder_form->type[ladder_form->runs] = KHW_TYPE_REGISTER;
            ladder_form->runs += 1u;
        }
    }
    ladder_form->phase = KHW_PHASE_CLASSIFIED;
}

unsigned int khw_register_fields(const KhwAnswered *form, unsigned int *first, unsigned int *bits)
{
    unsigned int listed_first[KHW_FIELDS];
    unsigned int listed_bits[KHW_FIELDS];
    const unsigned int listed = khw_fields_listed(listed_first, listed_bits, KHW_FIELDS);
    const unsigned int register_bits = khw_register_bits(s_ksc_path);
    const unsigned int zero = khw_fixed_register("zero");
    const int wide = khw_form_is_wide(form);
    const unsigned long long low_register = wide ? WIDE_LOW_REGISTER : KHW_FIRST_REGISTER;
    const unsigned long long high_register = wide ? WIDE_HIGH_REGISTER : KHW_SECOND_REGISTER;
    unsigned int count = 0u;
    for (unsigned int field = 0u; (register_bits != 0u) && (field < listed); field += 1u)
    {
        const unsigned int field_last = listed_first[field] + listed_bits[field] - 1u;
        const unsigned long long held = khw_run_read(form->low, form->high, listed_first[field], field_last);
        int holds_run = 0;
        for (unsigned int run = 0u; run < form->runs; run += 1u)
        {
            holds_run = holds_run || ((form->first[run] >= listed_first[field]) && (form->last[run] <= field_last));
        }
        int found = 0;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            found = found || (first[at] == listed_first[field]);
        }
        const int registered = (held == low_register) || (held == high_register) ||
                               ((zero != KHW_FIXED_NONE) && (held == (unsigned long long)zero));
        if ((listed_bits[field] == register_bits) && holds_run && registered && !found && (count < KHW_RUNS))
        {
            first[count] = listed_first[field];
            bits[count] = listed_bits[field];
            count += 1u;
        }
    }
    return count;
}

// The register fields of a wide form, read from the carried round. Its questions are at `at` in s_pool and after,
// three for each field of khw_register_fields. The field goes whole to the low register of the pair, to the high
// register, then to the zero register. The call reads each in the low word at the case of the stage. The call keeps a
// field where two of its questions answer apart. Its place comes from what they answer:
//
// - The answer at the low register, and the answer where a source reads the second word twice at the high register.
//   It is the place of the first word.
// - The answer where a source reads the first word twice at the low register, and the answer at the high register. It
//   is the place of the second word.
// - The answer at the low register, and the first word at the zero register. The form writes nothing, and the low
//   register keeps the first word. It is the place of the answer.
// - The answer at the low register for `product_add`. It is the pair that the form adds.
//
// Any other field that answers apart is an operand with no place. A run of the turns in no register field leaves the
// form. The phase becomes classified, or void where a place of the tuple holds no field
void khw_wide_registers_read(KhwAnswered *wide_form, unsigned int at, const KhwStaged *stage)
{
    unsigned int field_first[KHW_RUNS];
    unsigned int field_bits[KHW_RUNS];
    unsigned int settings[KHW_SETTINGS];
    const unsigned int fields = khw_register_fields(wide_form, field_first, field_bits);
    const unsigned int probes = khw_run_settings(wide_form, 0u, 0u, settings);
    const unsigned int relation = wide_form->wide;
    const unsigned long long expected = stage->expected;
    const unsigned long long nothing = (unsigned long long)stage->word[0][0];
    unsigned long long first_twice = 0ULL;
    unsigned long long second_twice = 0ULL;
    (void)wide_read_as(relation, stage->word[0], stage->word[0][1], stage->word[0][1], &first_twice);
    (void)wide_read_as(relation, stage->word[0], stage->word[0][0], stage->word[0][0], &second_twice);
    const unsigned long long first_read = (unsigned long long)wide_half(first_twice, WIDE_LOW);
    const unsigned long long second_read = (unsigned long long)wide_half(second_twice, WIDE_LOW);
    wide_form->runs = 0u;
    for (unsigned int field = 0u; (probes == 3u) && (field < fields); field += 1u)
    {
        const RunQuestion *const low_question = &s_pool[at + (probes * field)];
        const RunQuestion *const high_question = &s_pool[at + (probes * field) + 1u];
        const RunQuestion *const zero_question = &s_pool[at + (probes * field) + 2u];
        const int by_low_read = (low_question->outcome == RUN_ANSWERED);
        const int by_high_read = (high_question->outcome == RUN_ANSWERED);
        const int by_zero_read = (zero_question->outcome == RUN_ANSWERED);
        const unsigned long long by_low = low_question->answered[stage->read_at];
        const unsigned long long by_high = high_question->answered[stage->read_at];
        const unsigned long long by_zero = zero_question->answered[stage->read_at];
        const int apart = (by_low_read && by_high_read && (by_low != by_high)) ||
                          (by_low_read && by_zero_read && (by_low != by_zero)) ||
                          (by_high_read && by_zero_read && (by_high != by_zero));
        if (!apart || (wide_form->runs == KHW_RUNS))
        {
            continue;
        }
        const int low_expected = by_low_read && (by_low == expected);
        const unsigned int place = (low_expected && by_high_read && (by_high == first_read)) ? WIDE_PLACE_FIRST
                                   : (by_low_read && by_high_read && (by_high == expected) && (by_low == second_read))
                                       ? WIDE_PLACE_SECOND
                                   : (low_expected && by_zero_read && (by_zero == nothing)) ? WIDE_PLACE_ANSWER
                                   : (low_expected && (relation == WIDE_PRODUCT_ADD))       ? WIDE_PLACE_ADDED
                                                                                            : KHW_PLACE_NONE;
        wide_form->first[wide_form->runs] = field_first[field];
        wide_form->last[wide_form->runs] = field_first[field] + field_bits[field] - 1u;
        wide_form->place[wide_form->runs] = place;
        wide_form->type[wide_form->runs] = KHW_TYPE_REGISTER;
        wide_form->runs += 1u;
    }
    wide_form->phase = khw_places_whole(wide_form->place, wide_form->runs, wide_last_place(relation))
                           ? KHW_PHASE_CLASSIFIED
                           : KHW_PHASE_VOID;
}

// The bits `first` to `last` of `form` as one run at the tuple place `place`, of the type `type`. The runs that the
// turns found inside those bits give way to it, and the runs keep the order of their first bits
static void khw_field_placed(KhwAnswered *form, unsigned int first, unsigned int last, unsigned int place,
                             unsigned int type)
{
    KhwAnswered copy = *form;
    copy.runs = 0u;
    int placed = 0;
    for (unsigned int run = 0u; run < form->runs; run += 1u)
    {
        if (!placed && (form->first[run] > first) && (copy.runs < KHW_RUNS))
        {
            copy.first[copy.runs] = first;
            copy.last[copy.runs] = last;
            copy.place[copy.runs] = place;
            copy.type[copy.runs] = type;
            copy.runs += 1u;
            placed = 1;
        }
        if (((form->first[run] >= first) && (form->last[run] <= last)) || (copy.runs == KHW_RUNS))
        {
            continue;
        }
        copy.first[copy.runs] = form->first[run];
        copy.last[copy.runs] = form->last[run];
        copy.place[copy.runs] = form->place[run];
        copy.type[copy.runs] = form->type[run];
        copy.runs += 1u;
    }
    if (!placed && (copy.runs < KHW_RUNS))
    {
        copy.first[copy.runs] = first;
        copy.last[copy.runs] = last;
        copy.place[copy.runs] = place;
        copy.type[copy.runs] = type;
        copy.runs += 1u;
    }
    *form = copy;
}

// The address of a frame form, read from the round of the first stage. There are two questions for each field of the
// form of the probe place (khw_probe_fields). The field goes whole to the index register, then to the record register,
// and the call reads each at the case of the stage.
//
// A field is the address where the two answer apart and one of them answers the relation. A load reads the word of the
// case through the index register, and the own word of the record through the record register. A store writes the
// record through the record register, and the case through the index register.
//
// The address of a load is a place of its tuple. The address of a store is an operand of the form with no place,
// because the record is where a store writes. The runs that the turns found inside such a field give way to one run,
// the field, marked as an address (khw_field_placed). Every other run stays for the second stage. The turns alone
// cannot find an address field, because each turned bit of it reads through a register that holds no address
static void khw_frame_addresses_read(KhwAnswered *form, unsigned int at, const KhwStaged *stage)
{
    const unsigned long long expected = stage->expected;
    unsigned int first[KHW_RUNS];
    unsigned int bits[KHW_RUNS];
    const unsigned int fields = khw_probe_fields(first, bits);
    for (unsigned int field = 0u; field < fields; field += 1u)
    {
        const RunQuestion *const by_index = &s_pool[at + (2u * field)];
        const RunQuestion *const by_record = &s_pool[at + (2u * field) + 1u];
        const int answered = (by_index->outcome == RUN_ANSWERED) && (by_record->outcome == RUN_ANSWERED);
        const unsigned long long from_index = by_index->answered[stage->read_at];
        const unsigned long long from_record = by_record->answered[stage->read_at];
        if (!answered || (from_index == from_record) || ((from_index != expected) && (from_record != expected)))
        {
            continue;
        }
        khw_field_placed(form, first[field], first[field] + bits[field] - 1u, frame_place_address(form->frame),
                         KHW_TYPE_ADDRESS);
    }
}

int khw_wide_address_read(KhwAnswered *form)
{
    unsigned long long kept_low = 0ULL;
    unsigned long long kept_high = 0ULL;
    unsigned int first[KHW_RUNS];
    unsigned int last[KHW_RUNS];
    unsigned int place[KHW_RUNS];
    unsigned int type[KHW_RUNS];
    const unsigned int runs = khw_form_is_wide_frame(form)
                                  ? khw_wide_frame_kept(form->wide, &kept_low, &kept_high, first, last, place, type)
                                  : 0u;
    for (unsigned int run = 0u; run < runs; run += 1u)
    {
        if (type[run] != KHW_TYPE_ADDRESS)
        {
            continue;
        }
        char field[64];
        unsigned int field_first = 0u;
        unsigned int field_bits = 0u;
        const int fielded = khw_field_covering(first[run], last[run], field, sizeof(field), &field_first, &field_bits);
        khw_field_placed(form, fielded ? field_first : first[run],
                         fielded ? (field_first + field_bits - 1u) : last[run], wide_frame_place_address(form->wide),
                         KHW_TYPE_ADDRESS);
        return 1;
    }
    return 0;
}

int khw_frame_addressed(const KhwAnswered *form)
{
    for (unsigned int run = 0u; run < form->runs; run += 1u)
    {
        if (form->type[run] == KHW_TYPE_ADDRESS)
        {
            return 1;
        }
    }
    return 0;
}

int khw_frame_address_listed(KhwAnswered *form, unsigned int first, unsigned int bits)
{
    if (((form->frame != (unsigned int)FRAME_LOAD) && (form->frame != (unsigned int)FRAME_STORE)) || (bits == 0u) ||
        khw_frame_addressed(form))
    {
        return 0;
    }
    const unsigned int last = first + bits - 1u;
    char field[64];
    unsigned int field_first = 0u;
    unsigned int field_bits = 0u;
    const int fielded = khw_field_covering(first, last, field, sizeof(field), &field_first, &field_bits);
    khw_field_placed(form, fielded ? field_first : first, fielded ? (field_first + field_bits - 1u) : last,
                     frame_place_address(form->frame), KHW_TYPE_ADDRESS);
    return 1;
}

int khw_wide_frame_fields_read(KhwAnswered *form)
{
    unsigned int first[KHW_RUNS];
    unsigned int bits[KHW_RUNS];
    const unsigned int fields = khw_form_is_wide_frame(form) ? khw_register_fields(form, first, bits) : 0u;
    for (unsigned int field = 0u; field < fields; field += 1u)
    {
        khw_field_placed(form, first[field], first[field] + bits[field] - 1u, KHW_PLACE_NONE, KHW_TYPE_REGISTER);
    }
    return khw_form_is_wide_frame(form);
}

unsigned int khw_frame_fields_read(KhwAnswered *form)
{
    unsigned int first[KHW_RUNS];
    unsigned int bits[KHW_RUNS];
    const int framed = (form->frame != (unsigned int)FRAME_RELATION_COUNT);
    const unsigned int fields = framed ? khw_register_fields(form, first, bits) : 0u;
    unsigned int whole = 0u;
    for (unsigned int field = 0u; field < fields; field += 1u)
    {
        const unsigned int last = first[field] + bits[field] - 1u;
        // a field keeps its runs where one of them is no register run, as the address that the first stage read
        int registers = 1;
        for (unsigned int run = 0u; run < form->runs; run += 1u)
        {
            const int inside = (form->first[run] >= first[field]) && (form->last[run] <= last);
            registers = registers && !(inside && (form->type[run] != KHW_TYPE_REGISTER));
        }
        if (registers)
        {
            khw_field_placed(form, first[field], last, KHW_PLACE_NONE, KHW_TYPE_REGISTER);
            whole += 1u;
        }
    }
    return whole;
}

void khw_register_runs_whole(KhwAnswered *form)
{
    unsigned int first[KHW_RUNS];
    unsigned int bits[KHW_RUNS];
    const unsigned int fields = khw_register_fields(form, first, bits);
    for (unsigned int field = 0u; field < fields; field += 1u)
    {
        const unsigned int last = first[field] + bits[field] - 1u;
        unsigned int place = KHW_PLACE_NONE;
        int placed = 0;
        for (unsigned int run = 0u; run < form->runs; run += 1u)
        {
            const int inside = (form->first[run] >= first[field]) && (form->last[run] <= last) &&
                               (form->type[run] == KHW_TYPE_REGISTER) && (form->place[run] != KHW_PLACE_NONE);
            place = (inside && !placed) ? form->place[run] : place;
            placed = placed || inside;
        }
        if (placed)
        {
            khw_field_placed(form, first[field], last, place, KHW_TYPE_REGISTER);
        }
    }
}

// 1 where a run of `form` is at every place of the tuple of its relation, except the guard of exit. An exit with no
// guard holds no run. A frame form with no run at a place answered no relation that it holds a field of
static int khw_frame_whole(const KhwAnswered *form)
{
    const unsigned int places[4] = {frame_place_destination(form->frame), frame_place_address(form->frame),
                                    frame_place_number(form->frame), frame_place_register(form->frame)};
    for (unsigned int each = 0u; each < 4u; each += 1u)
    {
        int found = (places[each] == FRAME_PLACE_NONE);
        for (unsigned int run = 0u; (run < form->runs) && !found; run += 1u)
        {
            found = (form->place[run] == places[each]);
        }
        if (!found)
        {
            return 0;
        }
    }
    return 1;
}

// The register-runs of a frame form, read from the round of the second stage. The settings of each run
// (khw_run_settings) come in their order, and the call reads each at the case of the stage. The call keeps an address
// run as the first stage marked it. Where the probe place writes nothing, the answer is the second word of the case,
// `nothing`. The answer of the relation is `expected`. The call types each other run as follows:
//
// - A run inside the immediate field is a number where the relation is number and the answers are the settings.
// - A run inside the immediate field is the offset where the relation holds a number place and the two settings answer
//   apart. For a parameter, it is the offset of the operand of the constant bank.
// - Any other run is the destination where 0 leaves `nothing` and the register that the kernel stores answers the
//   relation.
// - Such a run is the guard where the relation is exit, or where the run lies inside the field that the .ksc names the
//   guard. P0 is false at the probe place, and PT is every lane. The guard of exit is a place of its tuple, and the
//   guard of each other relation is a predicate with no place.
// - A run is the register that a store stores where the relation is store and that register answers the relation.
// - A run is an operand with no place where the two settings answer apart. The call keeps its bits as the probe saw
//   them.
//
// The call keeps each run with its type. The phase becomes classified, or void where a place of the tuple holds no
// run
static void khw_frame_registers_read(KhwAnswered *form, unsigned int at, const KhwStaged *stage)
{
    const unsigned int runs = form->runs;
    const unsigned long long nothing = (unsigned long long)stage->word[0][1];
    const unsigned long long expected = stage->expected;
    unsigned int first_at = at;
    KhwAnswered copy = *form;
    copy.runs = 0u;
    for (unsigned int run = 0u; run < runs; run += 1u)
    {
        unsigned int place = form->place[run];
        unsigned int type = form->type[run];
        unsigned int settings[KHW_SETTINGS];
        const unsigned int probes = khw_run_settings(form, 1u, run, settings);
        if (probes != 0u)
        {
            int answered[KHW_SETTINGS];
            unsigned long long answer[KHW_SETTINGS];
            for (unsigned int setting = 0u; setting < probes; setting += 1u)
            {
                const RunQuestion *const question = &s_pool[first_at + setting];
                answered[setting] = (question->outcome == RUN_ANSWERED);
                answer[setting] = question->answered[stage->read_at];
            }
            first_at += probes;
            const int both = answered[0] && answered[1]; // NOSONAR
            const int immediate = (settings[1] == KHW_OFFSET_WORD);
            place = KHW_PLACE_NONE;
            type = KHW_TYPE_REGISTER;
            if (immediate && (form->frame == FRAME_NUMBER) && both && (answer[0] == 0ULL) &&
                (answer[1] == KHW_OFFSET_WORD))
            {
                place = frame_place_number(form->frame);
                type = KHW_TYPE_IMMEDIATE;
            }
            else if (immediate && (form->frame != FRAME_NUMBER) &&
                     (frame_place_number(form->frame) != FRAME_PLACE_NONE) && both && (answer[0] != answer[1]))
            {
                // a parameter's place is the offset of the constant bank's operand it reads, the operand retained whole
                place = frame_place_number(form->frame);
                type = (form->frame == FRAME_PARAMETER) ? KHW_TYPE_CONSTANT : KHW_TYPE_IMMEDIATE;
            }
            else if (immediate && (form->frame == FRAME_DIM) && both && (answer[0] != answer[1]))
            {
                // the operand of the constant bank. Its offset, read from the bank, answers the block size at 0 and
                // the next word of the bank past it. It is a run that the form holds and that no parameter takes
                type = KHW_TYPE_CONSTANT;
            }
            else if (!immediate && both && (answer[0] == nothing) && (answer[1] == expected))
            {
                // a run inside the field that the .ksc names the guard also answers so. P0 is false at the probe place,
                // and PT is every lane. It is the guard: the place of exit where the relation is exit, and a predicate
                // with no place elsewhere. It is never the destination
                unsigned int guard_first = 0u;
                unsigned int guard_bits = 0u;
                const int in_guard = khw_field_read("guard", &guard_first, &guard_bits) &&
                                     (form->first[run] >= guard_first) &&
                                     (form->last[run] < (guard_first + guard_bits));
                place = (form->frame == FRAME_EXIT) ? frame_place_guard(form->frame)
                        : in_guard                  ? KHW_PLACE_NONE
                                                    : frame_place_destination(form->frame);
                type = ((form->frame == FRAME_EXIT) || in_guard) ? KHW_TYPE_PREDICATE : KHW_TYPE_REGISTER;
            }
            else if (!immediate && (form->frame == FRAME_STORE) && both && (answer[1] == expected) &&
                     (answer[0] != answer[1]))
            {
                place = frame_place_register(form->frame);
            }
            else if (immediate || !(both && (answer[0] != answer[1])))
            {
                continue;
            }
            // an operand with no place that reaches into the field that the .ksc names the guard is a predicate. The
            // vendor writes it before the operation, and writes the predicate of every lane as nothing. The bit past
            // the field marks a predicate that reads the other way
            unsigned int guard_first = 0u;
            unsigned int guard_bits = 0u;
            type = ((place == KHW_PLACE_NONE) && khw_field_read("guard", &guard_first, &guard_bits) &&
                    (form->first[run] <= (guard_first + guard_bits - 1u)) && (form->last[run] >= guard_first))
                       ? KHW_TYPE_PREDICATE
                       : type;
        }
        if (copy.runs < KHW_RUNS)
        {
            copy.first[copy.runs] = form->first[run];
            copy.last[copy.runs] = form->last[run];
            copy.place[copy.runs] = place;
            copy.type[copy.runs] = type;
            copy.runs += 1u;
        }
    }
    *form = copy;
    form->phase = khw_frame_whole(form) ? KHW_PHASE_CLASSIFIED : KHW_PHASE_VOID;
}

// 1 where a run of the wide frame form `form` is at every place of the tuple of its relation. The places are the
// address, the offset, the destination and the register, each where the relation has it
static int khw_wide_frame_whole(const KhwAnswered *form)
{
    const unsigned int places[4] = {wide_frame_place_address(form->wide), wide_frame_place_offset(form->wide),
                                    wide_frame_place_destination(form->wide), wide_frame_place_register(form->wide)};
    for (unsigned int each = 0u; each < 4u; each += 1u)
    {
        int found = (places[each] == WIDE_PLACE_NONE);
        for (unsigned int run = 0u; (run < form->runs) && !found; run += 1u)
        {
            found = (form->place[run] == places[each]);
        }
        if (!found)
        {
            return 0;
        }
    }
    return 1;
}

// The register-runs of a wide frame form, read from the round of the second stage. The settings of each run
// (khw_run_settings) come in their order, and the call reads each at the case of the stage. Each question answers the
// record of its own cases (khw_stage_expected). The call keeps the address run as khw_wide_address_read marked it, and
// drops a run whose two settings answer the same. It types each other run as follows:
//
// - A run inside the immediate field is the offset. For the parameter, it is the offset of the operand of the constant
//   bank.
// - A run inside the field that the .ksc names the guard is a predicate with no place.
// - A run is the pair where the low register of the pair answers the record and the zero register does not. That is
//   the register that the store stores, or the destination of the load and the parameter.
// - Any other run with settings is an operand with no place.
// - Any other run with no setting leaves the form, as a run of the turns in no register field leaves a wide form.
//
// The phase becomes classified, or void where a place of the tuple holds no run
void khw_wide_frame_registers_read(KhwAnswered *form, unsigned int at, const KhwStaged *stage)
{
    const unsigned int pair_place = (form->wide == (unsigned int)WIDE_STORE) ? wide_frame_place_register(form->wide)
                                                                             : wide_frame_place_destination(form->wide);
    unsigned int guard_first = 0u;
    unsigned int guard_bits = 0u;
    const int guarded = khw_field_read("guard", &guard_first, &guard_bits);
    unsigned int first_at = at;
    KhwAnswered copy = *form;
    copy.runs = 0u;
    for (unsigned int run = 0u; run < form->runs; run += 1u)
    {
        unsigned int place = form->place[run];
        unsigned int type = form->type[run];
        unsigned int settings[KHW_SETTINGS];
        const unsigned int probes = khw_run_settings(form, 1u, run, settings);
        const int in_guard =
            guarded && (form->first[run] >= guard_first) && (form->last[run] < (guard_first + guard_bits));
        if ((probes == 0u) && (type != KHW_TYPE_ADDRESS))
        {
            if (!in_guard)
            {
                continue;
            }
            place = KHW_PLACE_NONE;
            type = KHW_TYPE_PREDICATE;
        }
        if (probes != 0u)
        {
            const RunQuestion *const by_low = &s_pool[first_at];
            const RunQuestion *const by_zero = &s_pool[first_at + 1u];
            first_at += probes;
            const unsigned long long low_answer = by_low->answered[stage->read_at];
            const unsigned long long zero_answer = by_zero->answered[stage->read_at];
            if ((by_low->outcome != RUN_ANSWERED) || (by_zero->outcome != RUN_ANSWERED) || (low_answer == zero_answer))
            {
                continue;
            }
            const int paired = (low_answer == khw_stage_expected(stage, by_low)) &&
                               (zero_answer != khw_stage_expected(stage, by_zero));
            place = khw_run_immediate(form, run) ? wide_frame_place_offset(form->wide)
                    : (!in_guard && paired)      ? pair_place
                                                 : KHW_PLACE_NONE;
            type = khw_run_immediate(form, run)
                       ? ((form->wide == (unsigned int)WIDE_PARAMETER) ? KHW_TYPE_CONSTANT : KHW_TYPE_IMMEDIATE)
                   : in_guard ? KHW_TYPE_PREDICATE
                              : KHW_TYPE_REGISTER;
        }
        if (copy.runs < KHW_RUNS)
        {
            copy.first[copy.runs] = form->first[run];
            copy.last[copy.runs] = form->last[run];
            copy.place[copy.runs] = place;
            copy.type[copy.runs] = type;
            copy.runs += 1u;
        }
    }
    *form = copy;
    form->phase = khw_wide_frame_whole(form) ? KHW_PHASE_CLASSIFIED : KHW_PHASE_VOID;
}

// the register-runs of `form`, read from the round that `stage_number` carried, as the type of its relation reads them.
// For a ladder form, they come in the first stage. For a frame form, the addresses come in the first stage and the rest
// in the second

// The relation: the turn case, and the turns queried

// The turn case of `form` into `stage`. For a ladder form, it is the first case of its relation that the register
// pass reads apart (khw_turning_words). The words go in the order that the form reads them. Thus a changed answer is
// a real change and not a coincidence. For a frame form, it is the words 3 and 5 over the shape of the frame, and for a
// parameter over every case of the frame. For a wide form, it is the turn words of the wide relations
// (WIDE_TURN_FIRST), read in the low word.
//
// The return is 1, or 0 where the relation holds no such case
int khw_turning_case(KhwAnswered *form, KhwStaged *stage)
{
    stage->form = form;
    stage->at = 0u;
    stage->base = 0ULL;
    if (form->frame != (unsigned int)FRAME_RELATION_COUNT)
    {
        stage->word[0][0] = 3u;
        stage->word[0][1] = 5u;
        // a parameter's answer is the count the launch passes the kernel, which the frame's cases set
        stage->count = (form->frame == (unsigned int)FRAME_PARAMETER) ? FRAME_CASES : (FRAME_READ_AT + 1u);
        stage->read_at = FRAME_READ_AT;
        return frame_answer(form->frame, FRAME_READ_AT, stage->word[0], form->reading, &stage->expected);
    }
    stage->count = 1u;
    stage->read_at = 0u;
    if (khw_form_is_wide(form))
    {
        // the turn words of a wide form, read in the low word of the answer
        stage->word[0][0] = WIDE_TURN_FIRST;
        stage->word[0][1] = WIDE_TURN_SECOND;
        stage->expected = khw_stage_expected(stage, NULL);
        return 1;
    }
    unsigned int gave = 0u;
    if (ladder_predicate(form->anchor))
    {
        // the case of a predicate form: the turn case of the stage for its relation (khw_predicate_case). On a true
        // case the guarded store writes the second word, and on a false case it writes nothing. A turn that changes
        // the result, or moves a word, changes what the store writes
        return khw_predicate_case(form->anchor, form->swapped, form->signed_read, stage->turning, stage->word[0],
                                  &stage->expected);
    }
    const int found = khw_turning_words(form->anchor, form->swapped, stage->word[0], &gave);
    stage->expected = gave;
    return found;
}

unsigned long long khw_stage_expected(const KhwStaged *stage, const RunQuestion *question)
{
    if (!khw_form_is_wide(stage->form))
    {
        return stage->expected;
    }
    unsigned int word[WIDE_CASE_WORDS] = {stage->word[0][0], stage->word[0][1], 0u, 0u};
    wide_case_words(word);
    unsigned long long answered = 0ULL;
    (void)wide_answer(stage->form->wide, word, (question != NULL) ? question->cases_address : 0ULL, &answered);
    return wide_recorded(stage->form->wide, word, answered, WIDE_LOW);
}

// `low` and `high` pooled as a question of the shape of `stage`. A ladder form goes at the probe place over its one
// case, and a frame form goes whole over its cases. Each case has the words of the stage. A question of a wide frame
// form goes over the wide cases (khw_wide_cases)
unsigned int khw_staged_pooled(const KhwStaged *stage, unsigned long long low, unsigned long long high)
{
    static unsigned int s_words[RUN_CASES_MAX][2];
    for (unsigned int at = 0u; at < stage->count; at += 1u)
    {
        s_words[at][0] = stage->word[0][0];
        s_words[at][1] = stage->word[0][1];
    }
    if (stage->form->frame != (unsigned int)FRAME_RELATION_COUNT)
    {
        return khw_frame_pooled(low, high, s_words, stage->count);
    }
    if (khw_form_is_wide(stage->form))
    {
        // the question of a wide form reads the low word in the wide kernel. Where the frame forms do not arrange it,
        // the question reads the plain kernel, and the turn case does not answer as the host expects
        (void)khw_wide_put(WIDE_LOW);
        khw_wide_cases(khw_form_is_wide_frame(stage->form));
        const unsigned int wide_at = khw_pooled(s_probe_place, low, high, s_words, stage->count);
        khw_wide_cases(0);
        (void)khw_wide_put(WIDE_NONE);
        return wide_at;
    }
    // the call puts the questions of a predicate form with the predicate that the form writes as the guard of the store
    khw_store_guarded(ladder_predicate(stage->form->anchor));
    const unsigned int at = khw_pooled(s_probe_place, low, high, s_words, stage->count);
    khw_store_guarded(0);
    return at;
}

// The turns of the form of `stage`. Each bit from KHW_TURN_FIRST to KHW_TURN_LAST turns one at a time over its case.
// Each turn is a question of the shape of the stage, pooled into the round that the call now writes. The code of a
// turned bit is the code of the form with that one bit turned over.
//
// The call needs no answer to put it. The carrier, with all of them, waits on the reader of the vendor before the part
// sees them. The pooled question of the first turn is at `at` in s_pool, and the rest follow it in their order
static void khw_turns_pooled(const KhwStaged *stage)
{
    for (unsigned int bit = KHW_TURN_FIRST; bit <= KHW_TURN_LAST; bit += 1u)
    {
        unsigned long long low = stage->form->low;
        unsigned long long high = stage->form->high;
        khw_run_write(&low, &high, bit, bit, khw_run_read(low, high, bit, bit) ^ 1ULL);
        khw_staged_pooled(stage, low, high);
    }
}

// The turns of the form of `stage`, read from the carried round. Its turns are at the place of the stage in s_pool and
// after, and the call reads each at the case of the stage. A bit whose turn changed the answer goes into the runs that
// the operands can sit in. The call cuts the runs where the fields that the .ksc of the part names end
// (khw_runs_gathered). It does not yet query whether a run carries a register. The runs are the candidates that a
// register pass reads, and the phase becomes turned.
//
// The answer of a wide frame form is the record of its own question (khw_stage_expected). The answer of any other form
// is the base of the stage.
//
// For a predicate form, the turns over a turn case after its first (`turning` above 0) join the
// bits of the runs that its earlier cases turned.
//
// The qualifier runs and the address runs of the form stay as they were (khw_qualifier_address_kept). A turn of a
// qualifier bit is another operation. A turn of an address bit reads through another register.
//
// A turn that did not reach the part shows no bit. A form can have a turn of this stage that did not reach the part.
// Or an earlier stage of the form did not reach it, and then `unreached` is the form. In each case the form goes back
// to the phase it had when the pass staged it. A discovered form keeps no run, and a later pass turns it again. The
// return is 1, or 0 where the call read no turn
static int khw_turns_read(const KhwStaged *stage, const KhwAnswered *unreached)
{
    KhwAnswered *const form = stage->form;
    const KhwAnswered before = *form;
    if ((form == unreached) || !khw_round_reached(stage->at, KHW_TURNS))
    {
        form->phase = stage->phase;
        form->runs = (stage->phase == KHW_PHASE_DISCOVERED) ? 0u : form->runs;
        khw_qualifier_address_kept(&before, form);
        return 0;
    }
    int turned[KHW_TURN_LAST + 1u];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = turned, .bytes = sizeof(turned), .val = 0);
    for (unsigned int run = 0u; (stage->turning != 0u) && (form->phase == KHW_PHASE_TURNED) && (run < form->runs);
         run += 1u)
    {
        for (unsigned int bit = form->first[run]; (bit <= form->last[run]) && (bit <= KHW_TURN_LAST); bit += 1u)
        {
            turned[bit] = 1;
        }
    }
    const int wide_frame_form = khw_form_is_wide_frame(form);
    for (unsigned int bit = KHW_TURN_FIRST; bit <= KHW_TURN_LAST; bit += 1u)
    {
        const RunQuestion *const question = &s_pool[stage->at + (bit - KHW_TURN_FIRST)];
        const unsigned long long against = wide_frame_form ? khw_stage_expected(stage, question) : stage->base;
        turned[bit] =
            turned[bit] || ((question->outcome == RUN_ANSWERED) && (question->answered[stage->read_at] != against));
    }
    // a turned bit of a qualifier run or an address run stays in that run, and joins no other run
    for (unsigned int run = 0u; run < before.runs; run += 1u)
    {
        const int kept = (before.type[run] == KHW_TYPE_QUALIFIER) || (before.type[run] == KHW_TYPE_ADDRESS);
        for (unsigned int bit = before.first[run]; kept && (bit <= before.last[run]) && (bit <= KHW_TURN_LAST);
             bit += 1u)
        {
            turned[bit] = 0;
        }
    }
    unsigned int field_first[KHW_FIELDS];
    unsigned int field_bits[KHW_FIELDS];
    const unsigned int fields = khw_fields_listed(field_first, field_bits, KHW_FIELDS);
    khw_runs_gathered(turned, fields, field_first, field_bits, form);
    khw_qualifier_address_kept(&before, form);
    form->phase = KHW_PHASE_TURNED;
    return 1;
}

// The turns of `form` over `word`, put and carried as a round of their own. What came back stays in s_pool, one
// question for each turned bit in its order, in the shape that the relation of the form takes
static void khw_turns_queried(KhwAnswered *form, const unsigned int word[1][2])
{
    KhwStaged stage;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &stage, .bytes = sizeof(stage), .val = 0);
    if (!khw_turning_case(form, &stage))
    {
        stage.word[0][0] = word[0][0];
        stage.word[0][1] = word[0][1];
    }
    khw_round_emptied();
    khw_turns_pooled(&stage);
    khw_round_carried();
}

// the forms of the working set in `phase`, into `forms`, which has room for KHW_FORMS: their count
static unsigned int khw_forms_in_phase(unsigned int phase, KhwAnswered **forms)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < s_names; at += 1u)
    {
        if (s_named[at].phase == phase)
        {
            forms[count] = &s_named[at];
            count += 1u;
        }
    }
    return count;
}

// The void comparison forms of the working set, added to `forms` after its `count`. The runs of a comparison form are
// what its turns found, and a turn case shows the move of one word and not the other. Thus the call turns a void
// form again over every turn case of its relation (khw_predicate_case), and reads its runs as the part answers
// them. The return is the count with them
static unsigned int khw_comparisons_void(KhwAnswered **forms, unsigned int count)
{
    for (unsigned int at = 0u; (at < s_names) && (count < KHW_FORMS); at += 1u)
    {
        KhwAnswered *const form = &s_named[at];
        if ((form->phase == KHW_PHASE_VOID) && (form->frame == (unsigned int)FRAME_RELATION_COUNT) &&
            ladder_predicate(form->anchor))
        {
            forms[count] = form;
            count += 1u;
        }
    }
    return count;
}

// The turned forms of the working set with no run that the turns read, added to `forms` after its `count`. Such a form
// has turns that showed no bit, or turns that did not reach the part. A qualifier run or an address run from the
// listing is no run that the turns read (khw_qualifier_address_kept). The registers pass queries nothing of a form with
// no such run. Thus the call puts it in each turns pass again. The return is the count with them
unsigned int khw_forms_runless(KhwAnswered **forms, unsigned int count)
{
    for (unsigned int at = 0u; (at < s_names) && (count < KHW_FORMS); at += 1u)
    {
        KhwAnswered *const form = &s_named[at];
        unsigned int turned_runs = 0u;
        for (unsigned int run = 0u; run < form->runs; run += 1u)
        {
            turned_runs += ((form->type[run] != KHW_TYPE_QUALIFIER) && (form->type[run] != KHW_TYPE_ADDRESS)) ? 1u : 0u;
        }
        if ((form->phase == KHW_PHASE_TURNED) && (turned_runs == 0u))
        {
            forms[count] = form;
            count += 1u;
        }
    }
    return count;
}

// The classified ladder forms of the working set where two runs carry one place of the tuple of the relation, added to
// `forms` after its `count`. Two runs cover a place that a word of a relation takes once only where the turn case
// read a run by a coincidence. The call then queries the register pass of the form again over a case whose readings
// are apart (khw_turning_words). The return is the count with them
static unsigned int khw_forms_placed_twice(KhwAnswered **forms, unsigned int count)
{
    for (unsigned int at = 0u; (at < s_names) && (count < KHW_FORMS); at += 1u)
    {
        KhwAnswered *const form = &s_named[at];
        if ((form->phase != KHW_PHASE_CLASSIFIED) || (form->frame != (unsigned int)FRAME_RELATION_COUNT))
        {
            continue;
        }
        int twice = 0;
        for (unsigned int run = 0u; run < form->runs; run += 1u)
        {
            for (unsigned int other = run + 1u; other < form->runs; other += 1u)
            {
                twice = twice || ((form->place[run] != KHW_PLACE_NONE) && (form->place[run] == form->place[other]));
            }
        }
        if (twice)
        {
            forms[count] = form;
            count += 1u;
        }
    }
    return count;
}

// The classified predicate forms of the working set with no tied run, added to `forms` after its `count`. The tie round
// of the registers pass reads the tied runs of the predicate forms that the pass gets (khw_fields_tied). A form that an
// earlier pass classified does not come to the tie round of a later pass, and the call puts it in again.
//
// The first stage of a predicate form queries nothing. Thus the form costs only the questions of its tie round. A form
// whose tie round tied nothing comes again in each registers pass. The return is the count with them
unsigned int khw_forms_untied(KhwAnswered **forms, unsigned int count)
{
    const unsigned int listed = count;
    for (unsigned int at = 0u; (at < s_names) && (count < KHW_FORMS); at += 1u)
    {
        KhwAnswered *const form = &s_named[at];
        int tied = 0;
        for (unsigned int run = 0u; run < form->runs; run += 1u)
        {
            tied = tied || (form->type[run] == KHW_TYPE_TIED);
        }
        int held = 0;
        for (unsigned int each = 0u; each < listed; each += 1u)
        {
            held = held || (forms[each] == form);
        }
        if ((form->phase == KHW_PHASE_CLASSIFIED) && (form->frame == (unsigned int)FRAME_RELATION_COUNT) &&
            ladder_predicate(form->anchor) && !tied && !held)
        {
            forms[count] = form;
            count += 1u;
        }
    }
    return count;
}

// 1 where `form` has a register run at a place that is not a whole register field of khw_register_fields. Where
// `inside` is 1, the run must also be in such a field. A stored line keeps the guard of no operand as a register run,
// which no register field holds
static int khw_form_parted(const KhwAnswered *form, int inside)
{
    unsigned int first[KHW_RUNS];
    unsigned int bits[KHW_RUNS];
    const unsigned int fields = khw_register_fields(form, first, bits);
    int parted = 0;
    for (unsigned int run = 0u; run < form->runs; run += 1u)
    {
        int whole = 0;
        int held = !inside;
        for (unsigned int field = 0u; field < fields; field += 1u)
        {
            const unsigned int last = first[field] + bits[field] - 1u;
            whole = whole || ((form->first[run] == first[field]) && (form->last[run] == last));
            held = held || ((form->first[run] >= first[field]) && (form->last[run] <= last));
        }
        parted = parted ||
                 ((form->type[run] == KHW_TYPE_REGISTER) && (form->place[run] != KHW_PLACE_NONE) && !whole && held);
    }
    return parted;
}

int khw_form_kept_asked(const KhwAnswered *kept)
{
    // the frame round asks a frame form again. It does not ask a branch, which the branch pass answers
    const int framed = (kept->frame < FRAME_ROUND_RELATIONS);
    const int ladder =
        (kept->frame == (unsigned int)FRAME_RELATION_COUNT) && (kept->anchor < (unsigned int)LADDER_ANCHOR_COUNT);
    return (ladder || framed) && !khw_named_already(kept->low, kept->high) && khw_form_parted(kept, framed);
}

int khw_form_kept_answered(const KhwAnswered *kept, int answered, const KhwAnswered *asked)
{
    return answered && (!ladder_predicate(kept->anchor) || ladder_predicate(asked->anchor));
}

int khw_form_kept_left(const KhwAnswered *kept, int answered, const KhwAnswered *asked)
{
    return !answered || (asked->anchor != kept->anchor) || (asked->frame != kept->frame) ||
           (asked->wide != kept->wide) || (asked->low != kept->low) || (asked->high != kept->high);
}

// the line of `kept` that leaves the machine file, printed with the answer of the part. Where `answered` is 0, that is
// no relation. Else it is the relation and the encoding of `asked`
static void khw_kept_left_printed(const KhwAnswered *kept, int answered, const KhwAnswered *asked)
{
    char relation[64];
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  registers: the machine file's ");
    mmgr_line_put(output_line, khw_relation_named(kept, 0, relation, sizeof(relation)));
    mmgr_line_put(output_line, " at 0x");
    mmgr_line_hex(output_line, kept->low, 16u);
    mmgr_line_put(output_line, " 0x");
    mmgr_line_hex(output_line, kept->high, 16u);
    mmgr_line_put(output_line, answered ? " answers " : " answers no relation");
    if (answered)
    {
        mmgr_line_put(output_line, khw_relation_named(asked, 0, relation, sizeof(relation)));
        mmgr_line_put(output_line, " at 0x");
        mmgr_line_hex(output_line, asked->low, 16u);
        mmgr_line_put(output_line, " 0x");
        mmgr_line_hex(output_line, asked->high, 16u);
    }
    mmgr_line_put(output_line, ", and its line leaves");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

static unsigned int khw_forms_kept_queried(void)
{
    // the lines that leave the machine file, at most one for each form that the working set can hold
    static KhwLeft s_left[KHW_FORMS];
    unsigned int left = 0u;
    unsigned int entered = 0u;
    unsigned long long at = 0ULL;
    KhwAnswered kept;
    while ((s_names < KHW_FORMS) && (left < KHW_FORMS) && khw_form_kept_next(&at, &kept))
    {
        if (!khw_form_kept_asked(&kept))
        {
            continue;
        }
        KhwAnswered asked;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &asked, .bytes = sizeof(asked), .val = 0);
        // a frame form answers through a frame question, and every other form through the relation of the ladder
        const int queried = (kept.frame != (unsigned int)FRAME_RELATION_COUNT)
                                ? khw_frame_relation_queried(kept.low, kept.high, &asked)
                                : khw_relation_queried(kept.low, kept.high, &asked);
        const int answered = khw_form_kept_answered(&kept, queried, &asked);
        if (khw_form_kept_left(&kept, answered, &asked))
        {
            s_left[left].low = kept.low;
            s_left[left].high = kept.high;
            (void)khw_relation_named(&kept, 0, s_left[left].relation, sizeof(s_left[left].relation));
            left += 1u;
            khw_kept_left_printed(&kept, answered, &asked);
        }
        if (!answered || khw_named_already(asked.low, asked.high))
        {
            continue;
        }
        // the form goes in at the encoding and the relation that the part answered, with the runs of its line
        kept.low = asked.low;
        kept.high = asked.high;
        kept.anchor = asked.anchor;
        kept.frame = asked.frame;
        kept.wide = asked.wide;
        kept.reading = asked.reading;
        kept.swapped = asked.swapped;
        kept.signed_read = asked.signed_read;
        kept.signedness_queried = asked.signedness_queried;
        kept.survivors = asked.survivors;
        s_named[s_names] = kept;
        s_names += 1u;
        entered += 1u;
    }
    // a write that fails prints its reason, and the final mode then keeps every found line
    if (left != 0u)
    {
        (void)khw_forms_left_written(s_left, left);
    }
    return entered;
}

// The classified forms of the working set with a register run at a place that is part of a register field, added to
// `forms` after its `count`. A form that `forms` holds already does not go in again. The registers pass reads the
// register fields of a form whole. A form that an earlier pass classified from parts of its fields then reads again. R
// answers each question that a pass put before. The return is the count with them
unsigned int khw_forms_parted(KhwAnswered **forms, unsigned int count)
{
    const unsigned int listed = count;
    for (unsigned int at = 0u; (at < s_names) && (count < KHW_FORMS); at += 1u)
    {
        KhwAnswered *const form = &s_named[at];
        int held = 0;
        for (unsigned int each = 0u; each < listed; each += 1u)
        {
            held = held || (forms[each] == form);
        }
        if ((form->phase == KHW_PHASE_CLASSIFIED) && khw_form_parted(form, 0) && !held)
        {
            forms[count] = form;
            count += 1u;
        }
    }
    return count;
}

// the forms of `staged` from `first` to `count` whose turn cases the carried round answered as the host expected.
// Each keeps the answer of the part as its base and goes on. The call leaves a form that the part answered otherwise,
// or not at all, where it is. The return is the count that go on
static unsigned int khw_turning_read(KhwStaged *staged, unsigned int first, unsigned int count)
{
    unsigned int on = 0u;
    for (unsigned int at = first; at < count; at += 1u)
    {
        const RunQuestion *const question = &s_pool[staged[at].at];
        const int answered = (question->outcome == RUN_ANSWERED) &&
                             (question->answered[staged[at].read_at] == khw_stage_expected(&staged[at], question));
        staged[at].base = question->answered[staged[at].read_at];
        staged[on] = staged[at];
        on += answered ? 1u : 0u;
    }
    return on;
}

// The first field pass over every discovered form of `forms`, `count` of them, in shared rounds, stage by stage. First
// come the turn cases, one question for each form, as many forms to a round as the pool holds. A form that the part
// answers as the host expects goes on. The call leaves each other form where it is.
//
// Then come the turns. The call turns the bits 12 to 104 of each form one at a time over its case. A round takes as
// many forms as the pool holds. It reads what came back into the candidate runs of each form. The call stages a
// predicate form once for each of its turn cases, and the bits that any of them turned are its runs. The return is the
// count of forms turned
static unsigned int khw_fields_turns(KhwAnswered *const *forms, unsigned int count)
{
    static KhwStaged s_staged[KHW_FORMS];
    unsigned int staged = 0u;
    unsigned int on = 0u;
    // the turn cases, a round at a time. A carried round leaves the forms that go on packed at the front
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int predicate =
            (forms[at]->frame == (unsigned int)FRAME_RELATION_COUNT) && ladder_predicate(forms[at]->anchor);
        for (unsigned int turning = 0u; staged < KHW_FORMS; turning += 1u)
        {
            KhwStaged stage;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &stage, .bytes = sizeof(stage), .val = 0);
            stage.turning = turning;
            stage.phase = forms[at]->phase;
            if (((turning != 0u) && !predicate) || !khw_turning_case(forms[at], &stage))
            {
                break;
            }
            if (!khw_round_room(1u, stage.count))
            {
                khw_round_carried();
                on = khw_turning_read(s_staged, on, staged);
                staged = on;
                khw_round_emptied();
            }
            stage.at = khw_staged_pooled(&stage, forms[at]->low, forms[at]->high);
            s_staged[staged] = stage;
            staged += 1u;
        }
    }
    if (s_pooled != 0u)
    {
        khw_round_carried();
        on = khw_turning_read(s_staged, on, staged);
        khw_round_emptied();
    }
    // the turns, as many stages to a round as its rows hold. The call reads the stages of a form in the order that it
    // staged them. The stages of a form are next to each other. Thus a stage that did not reach the part names its
    // form for the stages after it, across the rounds
    unsigned int first = 0u;
    const KhwAnswered *unreached = NULL;
    for (unsigned int at = 0u; at < on; at += 1u)
    {
        if (!khw_round_room(KHW_TURNS, s_staged[at].count))
        {
            khw_round_carried();
            for (unsigned int read = first; read < at; read += 1u)
            {
                unreached = khw_turns_read(&s_staged[read], unreached) ? unreached : s_staged[read].form;
            }
            first = at;
            khw_round_emptied();
        }
        s_staged[at].at = s_pooled;
        khw_turns_pooled(&s_staged[at]);
    }
    if (s_pooled != 0u)
    {
        khw_round_carried();
        for (unsigned int read = first; read < on; read += 1u)
        {
            unreached = khw_turns_read(&s_staged[read], unreached) ? unreached : s_staged[read].form;
        }
        khw_round_emptied();
    }
    unsigned int turned = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        turned += (forms[at]->phase == KHW_PHASE_TURNED) ? 1u : 0u;
    }
    return turned;
}

static unsigned int khw_turning_cases(const KhwAnswered *form)
{
    if ((form->frame != (unsigned int)FRAME_RELATION_COUNT) || !ladder_predicate(form->anchor))
    {
        return 1u;
    }
    unsigned int cases = 0u;
    unsigned int word[2] = {0u, 0u};
    unsigned long long expected = 0ULL;
    while (khw_predicate_case(form->anchor, form->swapped, form->signed_read, cases, word, &expected))
    {
        cases += 1u;
    }
    return cases;
}

// The frame round. It puts each place of the kernel at the probe place, in its variants, over cases that
// reach a second block. It keeps the places that answered as forms.

// one variant of a place: the encoding and the place it came from
typedef struct
{
    unsigned long long low;
    unsigned long long high;
    unsigned int place;
} KhwVariant;

// the max immediates that the kept places hold, to put an opening place with, each one apart
#define KHW_FRAME_IMMEDIATES 8u

// the max variants that the call puts a place in: as it is, each operand run of the probe-place form, and the guard.
// Then each of those with the first word of the constant bank, and with each immediate that a kept place holds
#define KHW_VARIANTS_A_PLACE ((2u + KHW_FRAME_IMMEDIATES) * (KHW_RUNS + 2u))

static void khw_variant_added(KhwVariant *variants, unsigned int *count, unsigned long long low,
                              unsigned long long high, unsigned int place);

// what the call sets every variant of a place from. It has the fields that the .ksc of the part names: the guard, and
// the immediate that the operand of the constant bank lies in. Then the register of the record, and the immediates that
// the kept places hold, none of them 0
typedef struct
{
    int guarded;
    unsigned int guard_first;
    unsigned int guard_bits;
    unsigned long long every_predicate;
    int immediate;
    unsigned int immediate_first;
    unsigned int immediate_bits;
    unsigned int record;
    unsigned long long known_immediate[KHW_FRAME_IMMEDIATES];
    unsigned int known_immediates;
} KhwFrameFields;

// the variants of the place `place`, which holds `low` and `high`, added to `variants`:
//
// - the place as it is
// - with the field that holds each operand run of the own form of the probe place, `probed_form`, set to the register
//   that the kernel stores. The field of the first word of the relation goes to the register of the record.
// - with its guard at every predicate, where it holds another one
//
// Where the place belongs to the opening (`opening` not 0), each of those comes again in two more forms. One has the
// field that the .ksc names `immediate` set to 0, the first word of the constant bank, where the block size of the
// launch is. Thus a place that reads the bank writes it to the register that the record reads. The other has that
// field set to each immediate that a kept place holds. Thus a place that reads the bank reads what a kept place reads
// there, with the count that the launch passes the kernel among it.
//
// The places of the opening are the ones that read the bank of the launch, and the kernel runs without them. A kept
// place with its immediate at 0 writes a register that a place after the probe place reads, a number or an address.
// The part then faults on the address
static void khw_place_varied(const KhwAnswered *probed_form, const KhwFrameFields *fields, unsigned long long low,
                             unsigned long long high, unsigned int place, int opening, KhwVariant *variants,
                             unsigned int *count)
{
    const unsigned int first = *count;
    khw_variant_added(variants, count, low, high, place);
    for (unsigned int run = 0u; run < probed_form->runs; run += 1u)
    {
        const int first_word = (probed_form->place[run] == 0u);
        unsigned int field_first = 0u;
        unsigned int field_bits = 0u;
        char field[64];
        if ((probed_form->place[run] == KHW_PLACE_NONE) || (first_word && (fields->record == KHW_FIXED_NONE)) ||
            !khw_field_covering(probed_form->first[run], probed_form->last[run], field, sizeof(field), &field_first,
                                &field_bits))
        {
            continue;
        }
        unsigned long long set_low = low;
        unsigned long long set_high = high;
        khw_run_write(&set_low, &set_high, field_first, field_first + field_bits - 1u,
                      first_word ? fields->record : KHW_SECOND_REGISTER);
        khw_variant_added(variants, count, set_low, set_high, place);
    }
    if (fields->guarded && (khw_run_read(low, high, fields->guard_first,
                                         fields->guard_first + fields->guard_bits - 1u) != fields->every_predicate))
    {
        unsigned long long set_low = low;
        unsigned long long set_high = high;
        khw_run_write(&set_low, &set_high, fields->guard_first, fields->guard_first + fields->guard_bits - 1u,
                      fields->every_predicate);
        khw_variant_added(variants, count, set_low, set_high, place);
    }
    const unsigned int last = *count;
    const unsigned int immediate_last = fields->immediate_first + fields->immediate_bits - 1u;
    for (unsigned int at = first; (opening != 0) && fields->immediate && (at < last); at += 1u)
    {
        const unsigned long long is =
            khw_run_read(variants[at].low, variants[at].high, fields->immediate_first, immediate_last);
        // 0 first, then each immediate a retained place contains; a variant that contains one already is that variant
        for (unsigned int each = 0u; (is != 0ULL) && (each <= fields->known_immediates); each += 1u)
        {
            const unsigned long long set = (each == 0u) ? 0ULL : fields->known_immediate[each - 1u];
            if (set == is)
            {
                continue;
            }
            unsigned long long set_low = variants[at].low;
            unsigned long long set_high = variants[at].high;
            khw_run_write(&set_low, &set_high, fields->immediate_first, immediate_last, set);
            khw_variant_added(variants, count, set_low, set_high, place);
        }
    }
}

// the immediates that the kept places hold, read from the field that the .ksc names `immediate` into `fields`. Each is
// not 0, and apart from those before it. The call does not read the place where a question goes, or the unreached
// places. At max KHW_FRAME_IMMEDIATES
static void khw_known_immediates_read(KhwFrameFields *fields)
{
    fields->known_immediates = 0u;
    for (unsigned int place = 0u; fields->immediate && (place < s_kernel_places); place += 1u)
    {
        const unsigned long long low = EMBED_CALL(
            parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[place * KHW_INSTRUCTION], .width = MMGR_ENDIAN_64);
        const unsigned long long high =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[place * KHW_INSTRUCTION] + 8u,
                       .width = MMGR_ENDIAN_64);
        const unsigned long long value_read =
            khw_run_read(low, high, fields->immediate_first, fields->immediate_first + fields->immediate_bits - 1u);
        int known = (value_read == 0ULL) || (place == s_probe_place) ||
                    ((low == s_unreached_low) && (high == s_unreached_high));
        for (unsigned int at = 0u; at < fields->known_immediates; at += 1u)
        {
            known = known || (fields->known_immediate[at] == value_read);
        }
        if (!known && (fields->known_immediates < KHW_FRAME_IMMEDIATES))
        {
            fields->known_immediate[fields->known_immediates] = value_read;
            fields->known_immediates += 1u;
        }
    }
}

// `low` and `high` from `place`, added to `variants`, `*count` of them, where no variant of that place holds it
// already. Two places that are alike each keep their own, so that the first variant of each place is its own, as it
// is
static void khw_variant_added(KhwVariant *variants, unsigned int *count, unsigned long long low,
                              unsigned long long high, unsigned int place)
{
    for (unsigned int at = 0u; at < *count; at += 1u)
    {
        if ((variants[at].place == place) && (variants[at].low == low) && (variants[at].high == high))
        {
            return;
        }
    }
    variants[*count].low = low;
    variants[*count].high = high;
    variants[*count].place = place;
    *count += 1u;
}

// the max questions of a frame round. Each takes the rows of FRAME_CASES cases
#define KHW_FRAME_ROUND_QUESTIONS (KHW_ROUND_ROWS / FRAME_CASES)

// one variant that answered a frame relation in the carried round: the form that it answered, and its place in the
// variants
typedef struct
{
    KhwAnswered form;
    unsigned int variant;
} KhwFrameRead;

// The variants of `variants` from `first` to `last`, read from the carried round at their places in `pooled_at`, into
// `read`. Each variant that answers a frame relation goes into `read`, in its order. The call does not read a variant
// of the place `retained_place`, or one that the round did not take. It does not read a variant that the working set
// holds already. It reads the other variants of the place, each an encoding of its own. The return is the count read
static unsigned int khw_frame_variants_read(unsigned int first, unsigned int last, const KhwVariant *variants,
                                            const unsigned int *pooled_at, unsigned int retained_place,
                                            KhwFrameRead *read)
{
    unsigned int count = 0u;
    for (unsigned int at = first; (at < last) && (count < KHW_FRAME_ROUND_QUESTIONS); at += 1u)
    {
        if ((variants[at].place == retained_place) || (pooled_at[at] >= SCHEDULER_ROUND_MAX) ||
            khw_named_already(variants[at].low, variants[at].high))
        {
            continue;
        }
        KhwFrameRead *const entry = &read[count];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &entry->form, .bytes = sizeof(entry->form), .val = 0);
        entry->form.low = variants[at].low;
        entry->form.high = variants[at].high;
        if (!khw_frame_of(&s_pool[pooled_at[at]], &entry->form))
        {
            continue;
        }
        entry->variant = at;
        count += 1u;
    }
    return count;
}

// The variants of `read`, `count` of them, that the round answered, in their order. The first of a place to enter
// stays as a form of the working set, and its place goes into `retained_place`. Where `discover` is not 0, it is a
// discovered form. Else the call queries its fields. Their rounds take the rows of the round, and the call reads the
// round whole first. The return is the count kept
static unsigned int khw_frame_variants_named(const KhwFrameRead *read, unsigned int count, int discover,
                                             const KhwVariant *variants, unsigned int *retained_place)
{
    unsigned int retained = 0u;
    for (unsigned int each = 0u; (each < count) && (s_names < KHW_FORMS); each += 1u)
    {
        const unsigned int at = read[each].variant;
        if ((variants[at].place == *retained_place) || khw_named_already(variants[at].low, variants[at].high))
        {
            continue;
        }
        KhwAnswered form = read[each].form;
        // a variant the set's form answers for already, a turn of it, is that form, and enters nowhere
        if (khw_form_was_for(s_named, s_names, &form))
        {
            continue;
        }
        form.phase = KHW_PHASE_DISCOVERED;
        if (discover == 0)
        {
            khw_fields_queried(&form);
        }
        s_named[s_names] = form;
        s_names += 1u;
        retained += 1u;
        *retained_place = variants[at].place;
        char relation[64];
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    ");
            mmgr_line_put_columns(output_line, khw_relation_named(&form, 1, relation, sizeof(relation)), 14u);
            mmgr_line_put(output_line, " ");
            mmgr_line_hex(output_line, form.low, 16u);
            mmgr_line_put(output_line, " ");
            mmgr_line_hex(output_line, form.high, 16u);
            mmgr_line_put(output_line, "  place ");
            mmgr_line_decimal(output_line, variants[at].place, 1u);
            mmgr_line_put(output_line, ", ");
            mmgr_line_decimal(output_line, form.survivors, 1u);
            mmgr_line_put(output_line, " surviving");
            mmgr_line_put(output_line, (discover != 0) ? ", its turns await a cross-check" : "");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    return retained;
}

// The frame round. Each kernel place, except the probe place and the unreached ones, goes at the probe place over the
// frame cases, in its variants. The call pools them with nothing, as many to a round as its rows hold. Nothing is the
// unreached encoding at the probe place, which the call reads the candidates against. The places are the kept ones from
// the opening on, and the own places of the opening before them, numbered after the kept ones. The part ran those too,
// and every question drops them.
//
// The variants (khw_place_varied):
//
// - the place as it is
// - with the instruction-word field that holds each operand run of the classified probe-place form, `probed_form`. It
//   goes to the register that the kernel stores, KHW_SECOND_REGISTER. The .ksc of the part gives the fields. The field
//   of the first word of the relation goes to the register of the record instead. A load or a store reads that field as
//   an address, and the register of the record holds one. The call does not put it where the .ksc of the part names
//   none.
// - with its guard at PT, where the guard field, as the .ksc of the part gives it, holds another predicate
// - for the places of the opening alone, each of those with the field that the .ksc names `immediate` set to 0. That is
//   where the operand of the constant bank lies, and its first word is the block size of the launch. The call also sets
//   the field to each immediate that a kept place holds. Those are the reads of the bank by the kernel, with that of
//   the count among them.
//
// The call reads no further a variant that the working set already holds, and reads the other variants of the place.
// The first variant of a place to answer a frame relation stays as a form of the working set. Where `discover` is not
// 0, it is a discovered form. Else the call queries its fields. The return is the count kept
unsigned int khw_frame_round(const KhwAnswered *probed_form, int discover)
{
    static KhwVariant s_variants[2u * KHW_PLACES * KHW_VARIANTS_A_PLACE];
    static unsigned int s_pooled_at[2u * KHW_PLACES * KHW_VARIANTS_A_PLACE];
    static KhwFrameRead s_read[KHW_FRAME_ROUND_QUESTIONS];
    unsigned int variants = 0u;
    KhwFrameFields fields;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &fields, .bytes = sizeof(fields), .val = 0);
    fields.guarded = khw_field_read("guard", &fields.guard_first, &fields.guard_bits);
    fields.every_predicate = fields.guarded ? ((1ULL << fields.guard_bits) - 1ULL) : 0ULL;
    fields.immediate = khw_field_read("immediate", &fields.immediate_first, &fields.immediate_bits);
    fields.record = khw_fixed_register("record");
    khw_known_immediates_read(&fields);
    khw_frame_cases_written();
    for (unsigned int place = 0u; place < s_kernel_places; place += 1u)
    {
        const unsigned long long low = EMBED_CALL(
            parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[place * KHW_INSTRUCTION], .width = MMGR_ENDIAN_64);
        const unsigned long long high =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[place * KHW_INSTRUCTION] + 8u,
                       .width = MMGR_ENDIAN_64);
        if ((place == s_probe_place) || ((low == s_unreached_low) && (high == s_unreached_high)))
        {
            continue;
        }
        khw_place_varied(probed_form, &fields, low, high, place, 0, s_variants, &variants);
    }
    for (unsigned int place = 0u; place < s_opening_places; place += 1u)
    {
        const unsigned long long low = EMBED_CALL(
            parva_extremitas.rd, EndianCfg, .src = &s_opening_text[place * KHW_INSTRUCTION], .width = MMGR_ENDIAN_64);
        const unsigned long long high =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_opening_text[place * KHW_INSTRUCTION] + 8u,
                       .width = MMGR_ENDIAN_64);
        khw_place_varied(probed_form, &fields, low, high, s_kernel_places + place, 1, s_variants, &variants);
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the frame round: ");
        mmgr_line_decimal(output_line, variants, 1u);
        mmgr_line_put(output_line, " variants of ");
        mmgr_line_decimal(output_line, s_kernel_places, 1u);
        mmgr_line_put(output_line, " retained places and ");
        mmgr_line_decimal(output_line, s_opening_places, 1u);
        mmgr_line_put(output_line, " opening ones, the probe place at ");
        mmgr_line_decimal(output_line, s_probe_place, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    // the variants go in rounds, as many to a round as its rows hold, and the call reads each round in their order. The
    // question of the unreached encoding goes in the first round
    unsigned int retained = 0u;
    unsigned int retained_place = s_kernel_places + s_opening_places;
    khw_round_emptied();
    const unsigned int nothing_at = khw_frame_pooled(s_unreached_low, s_unreached_high, s_frame_word, FRAME_CASES);
    unsigned int first = 0u;
    do
    {
        unsigned int last = first;
        while ((last < variants) && khw_round_room(1u, FRAME_CASES))
        {
            s_pooled_at[last] =
                khw_frame_pooled(s_variants[last].low, s_variants[last].high, s_frame_word, FRAME_CASES);
            last += 1u;
        }
        khw_round_carried();
        if ((first == 0u) && (nothing_at < SCHEDULER_ROUND_MAX))
        {
            khw_frame_nothing_read(&s_pool[nothing_at]);
        }
        // the round read whole, then emptied before the fields of its forms take rows of their own
        const unsigned int read = khw_frame_variants_read(first, last, s_variants, s_pooled_at, retained_place, s_read);
        khw_round_emptied();
        retained += khw_frame_variants_named(s_read, read, discover, s_variants, &retained_place);
        first = last;
    } while (first < variants);
    return retained;
}

// The branch pass. A whole code sets R0 to the first word and branches with no guard. The place after the
// branch sets R0 to the second word. Each thread stores R0. A branch that goes over that place leaves the first word,
// and a branch to that place leaves the second. Where both answers agree with the `measuring_stick`, the machine file
// takes the branch form, relation frame.branch

// The shape of a branch question: the threads of a block, its blocks, and a case for each thread
#define KHW_BRANCH_THREADS 32u
#define KHW_BRANCH_BLOCKS 8u
#define KHW_BRANCH_CASES (KHW_BRANCH_THREADS * KHW_BRANCH_BLOCKS)

// the registers that a branch question names, R0 to R11, as many as a late question names
#define KHW_BRANCH_REGISTERS 12u

// the word that R0 holds before the branch, and the word that the place after the branch sets
#define KHW_BRANCH_BEFORE 2u
#define KHW_BRANCH_BEFORE_TEXT "0x2"
#define KHW_BRANCH_OVER 3u
#define KHW_BRANCH_OVER_TEXT "0x3"

// the texts of a branch question, each a piece of its code. They are the head before the branch, the place that the
// branch can go over, and the tail. The branch itself is no text. The pass writes its word from the self branch of the
// `measuring_stick`
typedef enum
{
    KHW_BRANCH_HEAD,
    KHW_BRANCH_SKIP,
    KHW_BRANCH_TAIL,
    KHW_BRANCH_TEXTS
} KhwBranchText;

// The forms of a branch question. R3 is the index of the thread over the launch. R0 holds the first word before the
// branch, and the place after the branch sets the second. The tail copies R0 to R6, and R7 is 0. The store writes R6
// and R7 to the record of the thread. The records start at the second parameter of the launch, 0x160 + 0x8, and each
// is sixteen bytes
static const KhwComposedForm s_branch_forms[] = {
    {KHW_BRANCH_HEAD, "block_idx_x", {"R2"}, 1u},
    {KHW_BRANCH_HEAD, "block_dim_x", {"R3"}, 1u},
    {KHW_BRANCH_HEAD, "word_mul", {"R4", "R2", "R3"}, 3u},
    {KHW_BRANCH_HEAD, "thread_idx_x", {"R2"}, 1u},
    {KHW_BRANCH_HEAD, "word_add", {"R3", "R4", "R2"}, 3u},
    {KHW_BRANCH_HEAD, "word_set", {"R0", KHW_BRANCH_BEFORE_TEXT}, 2u},
    {KHW_BRANCH_SKIP, "word_set", {"R0", KHW_BRANCH_OVER_TEXT}, 2u},
    {KHW_BRANCH_TAIL, "word_add", {"R6", "R0", "RZ"}, 3u},
    {KHW_BRANCH_TAIL, "word_set", {"R7", "0x0"}, 2u},
    {KHW_BRANCH_TAIL, "parameter_load_word", {"R8", "0x8"}, 2u},
    {KHW_BRANCH_TAIL, "parameter_load_word", {"R9", "0xc"}, 2u},
    {KHW_BRANCH_TAIL, "word_set", {"R4", "0x10"}, 2u},
    {KHW_BRANCH_TAIL, "wide_mul_word_add", {"R10", "R3", "R4", "R8"}, 4u},
    {KHW_BRANCH_TAIL, "global_store_wide", {"R10", "0x0", "R6"}, 3u},
    {KHW_BRANCH_TAIL, "return", {NULL}, 0u},
};

#define KHW_BRANCH_FORMS (sizeof(s_branch_forms) / sizeof(s_branch_forms[0]))

// the code of each text as the vendor's writer assembled it, and its count of places
static unsigned char s_branch_piece[KHW_BRANCH_TEXTS][KHW_COMPOSED_PLACES * KHW_INSTRUCTION];
static unsigned int s_branch_places[KHW_BRANCH_TEXTS];

// the code of a branch question: its three texts at their bound, and the branch
static unsigned char s_branch_code[((KHW_BRANCH_TEXTS * KHW_COMPOSED_PLACES) + 1u) * KHW_INSTRUCTION];

// The branch word with the distance `distance` in bytes, through `low` and `high`. It is the self branch of the
// `measuring_stick` with its distance set. Its schedule is that of a safe word: the longest stall, no yield, no
// barrier, a wait on every barrier, and no reuse
static void khw_branch_word(unsigned long long distance, unsigned long long *low, unsigned long long *high)
{
    const unsigned long long steps =
        (distance / (unsigned long long)SASS_BRANCH_STEP) & ((1ULL << SASS_BRANCH_BITS) - 1ULL);
    const unsigned long long low_bits = ~0ULL << SASS_BRANCH_FIRST;
    const unsigned long long high_bits = (1ULL << (SASS_BRANCH_FIRST + SASS_BRANCH_BITS - 64u)) - 1ULL;
    const unsigned long long schedule = ~0ULL << (SASS_STALL_FIRST - 64u);
    *low = (CUBIN_BRANCH_STICK_LOW & ~low_bits) | (steps << SASS_BRANCH_FIRST);
    *high = (CUBIN_BRANCH_STICK_HIGH & ~(high_bits | schedule)) | (steps >> (64u - SASS_BRANCH_FIRST)) |
            ((unsigned long long)SASS_STALL_MAX_LEN << (SASS_STALL_FIRST - 64u)) |
            ((unsigned long long)SASS_BARRIER_NONE << (SASS_WRITE_BARRIER_FIRST - 64u)) |
            ((unsigned long long)SASS_BARRIER_NONE << (SASS_READ_BARRIER_FIRST - 64u)) |
            ((unsigned long long)SASS_WAIT_EVERY << (SASS_WAIT_FIRST - 64u));
}

// The branch question put with the distance `distance` in bytes. The code is whole: the head, the branch, the place
// that the branch can go over, and the tail. The count of reads that answered goes in `*reads`, and of those that gave
// the first word in `*taken`. The result is 1 where the part answered
static int khw_branch_asked(unsigned long long distance, unsigned int *taken, unsigned int *reads)
{
    static RunQuestion s_branch_question;
    static RunRows s_rows;
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    khw_branch_word(distance, &low, &high);
    unsigned int place = 0u;
    for (unsigned int text = 0u; text < KHW_BRANCH_TEXTS; text += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_branch_code[place * KHW_INSTRUCTION], .src = s_branch_piece[text],
                   .bytes = (size_t)s_branch_places[text] * KHW_INSTRUCTION);
        place += s_branch_places[text];
        if (text == KHW_BRANCH_HEAD)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_branch_code[place * KHW_INSTRUCTION], .src = &low,
                       .bytes = sizeof(low));
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_branch_code[(place * KHW_INSTRUCTION) + 8u], .src = &high,
                       .bytes = sizeof(high));
            place += 1u;
        }
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_branch_question, .bytes = sizeof(s_branch_question), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_rows.word, .bytes = sizeof(s_rows.word[0]) * KHW_BRANCH_CASES, .val = 0);
    s_branch_question.word = s_rows.word;
    s_branch_question.answered = s_rows.answered;
    s_branch_question.code = s_branch_code;
    s_branch_question.code_size = (unsigned long long)place * KHW_INSTRUCTION;
    s_branch_question.registers = KHW_BRANCH_REGISTERS;
    // The code names up to R(KHW_BRANCH_REGISTERS - 1). The gate blocks it under rule 6 until the part answers the
    // reach, and its conference can admit it
    s_branch_question.reach = KHW_BRANCH_REGISTERS;
    s_branch_question.cases = KHW_BRANCH_CASES;
    s_branch_question.place = RUN_PLACE_NONE;
    s_branch_question.launches = 1u;
    s_branch_question.threads = KHW_BRANCH_THREADS;
    s_branch_question.blocks = KHW_BRANCH_BLOCKS;
    s_query_count += 1ULL;
    unsigned long long before[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    run_channel_clocks(&before[0], &before[1], &before[2], &before[3]);
    const int answered = run_channel_put(&s_branch_question);
    khw_round_printed(1u, before);
    *taken = 0u;
    *reads = 0u;
    if (!answered)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  branch: distance 0x");
        mmgr_line_hex(output_line, distance, 1u);
        mmgr_line_put(output_line, " not answered: ");
        mmgr_line_put(output_line, s_branch_question.refused);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0;
    }
    for (unsigned int item = 0u; item < KHW_BRANCH_CASES; item += 1u)
    {
        // Explicit cast keeps the low word of the record, the word that the thread stored from R0
        const unsigned int word = (unsigned int)(s_rows.answered[item] & 0xffffffffULL);
        *reads += 1u;
        *taken += (word == KHW_BRANCH_BEFORE) ? 1u : 0u;
    }
    return 1;
}

// The row `row` put in the .ksc of the part at `path` in place of every row of the question `question`. The rows that
// the call lets go go in the .krf beside it, as khw_late_written records its own
static void khw_branch_written(const char *path, const char *question, const char *row)
{
    static KscFile s_file;
    KfileLineTable removed = {0};
    const Who who = WHO_HERE;
    const char *const rows[1] = {row};
    const int written = ksc_read(&s_file, path) &&
                        ksc_rows_replaced_traced_by(&s_file, "run", question, rows, 1u, who, &removed) &&
                        ksc_write_by(&s_file, path, who);
    if (!written)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  khw_write: ");
        mmgr_line_put(output_line, path);
        mmgr_line_put(output_line, " could not be written through the run's writer");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    else if (removed.lines != 0u)
    {
        char krf[1200];
        krf_path_beside(path, krf, sizeof(krf));
        if (!krf_removed_by(krf, "ksc", "replaced", removed.line, removed.lines, who))
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  khw_write: ");
            mmgr_line_decimal(output_line, removed.lines, 1u);
            mmgr_line_put(output_line, " branch rows let go from ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " could not be recorded in ");
            mmgr_line_put(output_line, krf);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    kfile_line_table_free(&removed);
    ksc_free(&s_file);
}

// The texts of the branch question composed from the ruleset and assembled. The result is 1, or 0 with the reason
// printed
static int khw_branch_composed(const char *ruleset, size_t ruleset_size, const char *schema, size_t schema_size)
{
    static char s_texts[KHW_BRANCH_TEXTS][KHW_COMPOSED_TEXT_BYTES];
    if (!khw_forms_composed(ruleset, ruleset_size, schema, schema_size, s_branch_forms, (unsigned int)KHW_BRANCH_FORMS,
                            s_texts, KHW_BRANCH_TEXTS))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  branch: the ruleset composes no branch question, and nothing is asked");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0;
    }
    if (!khw_texts_assembled(s_texts, KHW_BRANCH_TEXTS, s_branch_piece, s_branch_places))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  branch: the vendor's writer did not assemble the texts (" ASSEMBLED_BLOB_REASON
                                   "), and nothing is asked");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0;
    }
    return 1;
}

// The branch questions put: a distance of 0, and a distance over the place after the branch. Each answered question
// is a row of the .ksc at `path`: `run answers <taken> branch <distance> <reads>`, each number in hex as every run row
// writes it. The result is the count of rows. `*agreed` is 1 where both questions answered as the `measuring_stick`
// says. At a distance of 0, no read gives the first word. At the distance over the place, every read gives it
static unsigned int khw_branch_queried(const char *path, const char *krs_path, const char *schema_path, int *agreed)
{
    *agreed = 0;
    const unsigned char *ruleset = NULL;
    unsigned long long ruleset_size = 0ULL;
    const unsigned char *schema = NULL;
    unsigned long long schema_size = 0ULL;
    if (!qry_member_file_blob(krs_path, &ruleset, &ruleset_size) ||
        !qry_member_file_blob(schema_path, &schema, &schema_size))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  branch: ");
        mmgr_line_put(output_line, krs_path);
        mmgr_line_put(output_line, " or ");
        mmgr_line_put(output_line, schema_path);
        mmgr_line_put(output_line, " did not read, and nothing is asked");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0u;
    }
    if (!khw_branch_composed((const char *)ruleset, (size_t)ruleset_size, (const char *)schema, (size_t)schema_size))
    {
        return 0u;
    }
    // the distance that goes to the place after the branch, and the distance that goes over that place
    const unsigned long long distances[2] = {0ULL,
                                             (unsigned long long)s_branch_places[KHW_BRANCH_SKIP] * KHW_INSTRUCTION};
    khw_plan_passed("branch", 2ULL);
    unsigned int rows = 0u;
    unsigned int alike = 0u;
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        unsigned int taken = 0u;
        unsigned int reads = 0u;
        if (!khw_branch_asked(distances[at], &taken, &reads))
        {
            continue;
        }
        alike += ((reads == KHW_BRANCH_CASES) && (taken == ((at == 0u) ? 0u : reads))) ? 1u : 0u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  branch: distance 0x");
            mmgr_line_hex(output_line, distances[at], 1u);
            mmgr_line_put(output_line, ", ");
            mmgr_line_decimal(output_line, taken, 1u);
            mmgr_line_put(output_line, " of ");
            mmgr_line_decimal(output_line, reads, 1u);
            mmgr_line_put(output_line, " reads went over the place after the branch");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        char question[64];
        VerbaLinea question_line = mmgr_line_over(question, sizeof(question));
        mmgr_line_put(&question_line, "branch ");
        mmgr_line_hex(&question_line, distances[at], 8u);
        (void)mmgr_line_finish(&question_line);
        char row[128];
        VerbaLinea row_line = mmgr_line_over(row, sizeof(row));
        mmgr_line_put(&row_line, "run answers ");
        mmgr_line_hex(&row_line, taken, 8u);
        mmgr_line_ch(&row_line, ' ');
        mmgr_line_put(&row_line, question);
        mmgr_line_ch(&row_line, ' ');
        mmgr_line_hex(&row_line, reads, 8u);
        (void)mmgr_line_finish(&row_line);
        khw_branch_written(path, question, row);
        rows += 1u;
    }
    *agreed = (alike == 2u);
    return rows;
}

// The branch form put in the working set, for the final mode to write into the machine file. It is the branch word at
// a distance of 0, as the part ran it. Its one run is the distance, from bit SASS_BRANCH_FIRST, at its place in the
// tuple of the branch. The text of the form is then `BRA 0x0`. The result is 1 where the working set holds the form
static int khw_branch_named(void)
{
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    khw_branch_word(0ULL, &low, &high);
    if (khw_named_already(low, high))
    {
        return 1;
    }
    if (s_names >= KHW_FORMS)
    {
        return 0;
    }
    KhwAnswered *const form = &s_named[s_names];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = form, .bytes = sizeof(*form), .val = 0);
    form->low = low;
    form->high = high;
    form->anchor = (unsigned int)LADDER_ANCHOR_COUNT;
    form->frame = (unsigned int)FRAME_BRANCH;
    form->wide = (unsigned int)WIDE_RELATION_COUNT;
    form->runs = 1u;
    form->first[0] = SASS_BRANCH_FIRST;
    form->last[0] = SASS_BRANCH_FIRST + SASS_BRANCH_BITS - 1u;
    form->place[0] = frame_place_number((unsigned int)FRAME_BRANCH);
    form->type[0] = KHW_TYPE_IMMEDIATE;
    form->survivors = 1u;
    form->phase = KHW_PHASE_CLASSIFIED;
    s_names += 1u;
    return 1;
}

static int khw_branch_run(const char *ksc_path, const char *krs_path, const char *schema_path)
{
    // The gate's file holds the kernel's places and every form of the machine file, as the late pass puts them
    // (khw_late_run). The writer assembles against it. After the questions, the working set goes back as the pass
    // read it
    const unsigned int working = s_names;
    unsigned int named = 0u;
    unsigned long long at = 0ULL;
    KhwAnswered kept;
    while ((s_names < KHW_FORMS) && khw_form_kept_next(&at, &kept))
    {
        if (khw_named_already(kept.low, kept.high))
        {
            continue;
        }
        s_named[s_names] = kept;
        s_names += 1u;
        named += 1u;
    }
    if (!khw_answers_written() || !khw_vendor_run("costs", KHW_FORMS_NAME))
    {
        s_names = working;
        run_channel_close();
        return 1;
    }
    int agreed = 0;
    const unsigned int rows = khw_branch_queried(ksc_path, krs_path, schema_path, &agreed);
    run_channel_close();
    s_names = working;
    // where the part answered as the `measuring_stick` says, the final mode writes the branch form
    const int put = agreed && khw_branch_named();
    if (!khw_answers_written() || !khw_vendor_run("final", KHW_FORMS_NAME))
    {
        return 1;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  branch: ");
        mmgr_line_decimal(output_line, rows, 1u);
        mmgr_line_put(output_line, " question(s) answered, ");
        mmgr_line_put(output_line, put ? "the branch form written as frame.branch, "
                                       : "no branch form written, the answers not those of the stick, ");
        mmgr_line_decimal(output_line, named, 1u);
        mmgr_line_put(output_line, " form(s) of the machine file put in the gate's file, ");
        mmgr_line_decimal(output_line, s_query_count, 1u);
        mmgr_line_put(output_line, " queries; stored in ");
        mmgr_line_put(output_line, ksc_path);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 0;
}

// The costs and the fields written, and the pass enumerated

// the code of a costs question. It has the kernel places before the position, then `copies` of the form `low` and
// `high` from the position on. Then come the kernel places after the position. Where `copies` is 0, it is the kernel as
// the part accepted it
static unsigned char s_cost_code[(KHW_PLACES + KHW_COST_COPIES) * KHW_INSTRUCTION];

// A form timed on the timer register. The call puts the costs question of `copies` copies over `count` cases from
// `word` at the position, for KHW_LAUNCHES launches. The advance of the clock in the least launch and in the max launch
// goes into `least` and `max`. `clock_address` is the address of the timer register where the call timed the launches
// on it. It is 0 where the call used the event timer of the driver.
//
// The return is 1 where the part answered. It is 0 where the part refused, the gate stopped it, or nothing carried it
static int khw_cost_timed(unsigned int copies, unsigned long long low, unsigned long long high,
                          const unsigned int word[][2], unsigned int count, unsigned long long *least,
                          unsigned long long *max, unsigned int *clock_address)
{
    static RunQuestion s_cost_question;
    static RunRows s_cost_rows;
    const unsigned int after = s_kernel_places - s_probe_place - 1u;
    unsigned int places = s_kernel_places;
    khw_kernel_put(s_cost_code);
    if (copies != 0u)
    {
        for (unsigned int copy = 0u; copy < copies; copy += 1u)
        {
            (void)EMBED_CALL(parva_extremitas.wr, EndianCfg,
                             .dst = &s_cost_code[(s_probe_place + copy) * KHW_INSTRUCTION], .val = low,
                             .width = MMGR_ENDIAN_64);
            (void)EMBED_CALL(parva_extremitas.wr, EndianCfg,
                             .dst = &s_cost_code[(s_probe_place + copy) * KHW_INSTRUCTION] + 8u, .val = high,
                             .width = MMGR_ENDIAN_64);
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_cost_code[(s_probe_place + copies) * KHW_INSTRUCTION],
                   .src = &s_kernel_text[(s_probe_place + 1u) * KHW_INSTRUCTION],
                   .bytes = (size_t)after * KHW_INSTRUCTION);
        places = s_probe_place + copies + after;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_cost_question, .bytes = sizeof(s_cost_question), .val = 0);
    s_cost_question.word = s_cost_rows.word;
    s_cost_question.answered = s_cost_rows.answered;
    s_cost_question.code = s_cost_code;
    s_cost_question.code_size = (unsigned long long)places * KHW_INSTRUCTION;
    s_cost_question.registers = s_registers;
    s_cost_question.cases = count;
    s_cost_question.place = s_probe_place;
    s_cost_question.launches = KHW_LAUNCHES;
    for (unsigned int place = 0u; place < count; place += 1u)
    {
        s_cost_question.word[place][0] = word[place][0];
        s_cost_question.word[place][1] = word[place][1];
    }
    s_query_count += 1ULL;
    unsigned long long before[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    run_channel_clocks(&before[0], &before[1], &before[2], &before[3]);
    const int answered = run_channel_put(&s_cost_question);
    khw_round_printed(1u, before);
    *least = s_cost_question.least;
    *max = s_cost_question.max;
    *clock_address = s_cost_question.clock_address;
    return answered && (s_cost_question.max != 0ULL);
}

// The cost of every form that the machine file names, queried (P6). The call takes each classified form whose runs
// carry every place of its relation, and which the carried-in machine file names. It takes one form for each operation
// and operand shape. It writes the form KHW_COST_COPIES times from the position on, in a question of its own, over the
// cases of its relation. It times the question over KHW_LAUNCHES launches on the timer register, read through the BAR0
// driver around each launch (cubin_run_clock.c of the carrier).
//
// The call first times the kernel alone in the same way, the reference that it reads every form against. The cost of a
// form is the advance of its least launch less that of the kernel, in clock counts over the copies. Its spread is the
// advance of the max launch less that of the least.
//
// Each is a row of the .ksc of the part at `path`. The call lets go every cost row that the file kept before to the
// .krf beside it, because one reading is for every form. Where the call timed the launches on the clock of the
// driver, because the part named no clock, it stores nothing. The program queries the clock first (learn clock). The
// return is the count timed
static unsigned int khw_costs_queried(const char *path)
{
    static unsigned long long s_low[KHW_FORMS];
    static unsigned long long s_high[KHW_FORMS];
    static unsigned long long s_least[KHW_FORMS];
    static unsigned long long s_spread[KHW_FORMS];
    static unsigned int s_word[RUN_CASES_MAX][2];
    static unsigned int s_plain[RUN_CASES_MAX];
    static unsigned int s_signed[RUN_CASES_MAX];
    static unsigned int s_to_time[KHW_FORMS];
    unsigned int timed = 0u;
    // the machine file as the run carried it in, the first blob of its name. The gate uses the file as the run stores
    // it now for the costs questions. In it, the kernel places are forms before the forms that the part answered for.
    // The forms that write a word come from the carried-in file alone
    const unsigned char *machine = NULL;
    unsigned long long machine_size = 0ULL;
    char machine_name[QRY_NAME_MAX_LEN + 1u];
    const size_t named =
        qry_member_file_name(s_path, machine_name, sizeof(machine_name))
            ? EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = machine_name, .cap = PLATFORM_TEXT_TO_TERMINATOR)
            : 0u;
    unsigned long long read_at = 0ULL;
    const QryRecord *record = NULL;
    while ((named != 0u) && (machine == NULL) && qry_member_read(&read_at, &record))
    {
        if ((record->name_length == named) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = QRY_RECORD_NAME(record),
                                                          .other = machine_name, .bytes = named) == 0))
        {
            machine = QRY_RECORD_BLOB(record);
            machine_size = record->blob_length;
        }
    }
    if (machine == NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  khw_write: the run carried no ");
            mmgr_line_put(output_line, s_path);
            mmgr_line_put(output_line, " in, and no form is timed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        machine_size = 0ULL;
    }
    unsigned int to_time = 0u;
    for (unsigned int at = 0u; at < s_names; at += 1u)
    {
        const KhwAnswered *const form = &s_named[at];
        const int fragment = (form->frame == (unsigned int)FRAME_RELATION_COUNT) &&
                             !khw_places_whole(form->place, form->runs, s_ladder_words[form->anchor]);
        if ((form->phase == KHW_PHASE_CLASSIFIED) && !fragment &&
            khw_form_listed(machine, machine_size, form->low, form->high))
        {
            s_to_time[to_time] = at;
            to_time += 1u;
        }
    }
    khw_plan_passed("costs", (unsigned long long)to_time + 1ULL);
    // the kernel alone, the reference, over the kernel's own relation's cases
    const unsigned int kernel_count =
        (s_names != 0u)
            ? khw_anchor_cases(s_named[s_to_time[0]].anchor, s_named[s_to_time[0]].swapped, s_word, s_plain, s_signed)
            : 0u;
    unsigned long long kernel_least = 0ULL;
    unsigned long long kernel_max = 0ULL;
    unsigned int clock_address = 0u;
    if ((to_time == 0u) ||
        !khw_cost_timed(0u, 0ULL, 0ULL, s_word, kernel_count, &kernel_least, &kernel_max, &clock_address))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  costs: the kernel alone could not be timed, and no form is");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0u;
    }
    if (clock_address == 0u)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  costs: the launches were timed on the driver's clock, the part having named "
                                       "none; query the clock first (learn clock), and no cost is stored");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0u;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  costs: the kernel alone, the least launch ");
        mmgr_line_decimal(output_line, kernel_least, 1u);
        mmgr_line_put(output_line, " and the max ");
        mmgr_line_decimal(output_line, kernel_max, 1u);
        mmgr_line_put(output_line, " on the timer register");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    for (unsigned int each = 0u; each < to_time; each += 1u)
    {
        const KhwAnswered *const form = &s_named[s_to_time[each]];
        if (form->frame != (unsigned int)FRAME_RELATION_COUNT)
        {
            continue;
        }
        const unsigned int count = khw_anchor_cases(form->anchor, form->swapped, s_word, s_plain, s_signed);
        unsigned long long least = 0ULL;
        unsigned long long max = 0ULL;
        if (!khw_cost_timed(KHW_COST_COPIES, form->low, form->high, s_word, count, &least, &max, &clock_address) ||
            (clock_address == 0u))
        {
            continue;
        }
        s_low[timed] = form->low;
        s_high[timed] = form->high;
        s_least[timed] = (least > kernel_least) ? (least - kernel_least) : 0ULL;
        s_spread[timed] = max - least;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  cost: ");
            mmgr_line_hex(output_line, form->low, 16u);
            mmgr_line_put(output_line, " ");
            mmgr_line_hex(output_line, form->high, 16u);
            mmgr_line_put(output_line, ", ");
            mmgr_line_decimal(output_line, s_least[timed], 1u);
            mmgr_line_put(output_line, " over ");
            mmgr_line_decimal(output_line, KHW_COST_COPIES, 1u);
            mmgr_line_put(output_line, " copies above the kernel alone, the spread ");
            mmgr_line_decimal(output_line, s_spread[timed], 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        timed += 1u;
    }
    // the .ksc as the run stores it, with every earlier cost row let go and the rows timed now put in. The call passes
    // it whole to the writer of the run (ksc.h). It records the rows that it let go in the .krf of the part beside it
    // (krf.h)
    static KscFile s_file;
    KfileLineTable removed = {0};
    static char s_rows[KHW_FORMS][128];
    static const char *s_row[KHW_FORMS];
    const Who who = WHO_HERE;
    for (unsigned int at = 0u; at < timed; at += 1u)
    {
        // The part's .ksc keeps the cost of a form under the row `run answers <least> cost <low> <high> <spread>`.
        // Each number is in hex, as every run row writes it. The word is the least launch's advance of the clock that
        // the part names over the copies, less the kernel's alone. The question is the form and the spread of the
        // launches.
        VerbaLinea row = mmgr_line_over(s_rows[at], sizeof(s_rows[at]));
        mmgr_line_put(&row, "run answers ");
        mmgr_line_hex(&row, s_least[at], 16u);
        mmgr_line_put(&row, " cost ");
        mmgr_line_hex(&row, s_low[at], 16u);
        mmgr_line_ch(&row, ' ');
        mmgr_line_hex(&row, s_high[at], 16u);
        mmgr_line_ch(&row, ' ');
        mmgr_line_hex(&row, s_spread[at], 16u);
        (void)mmgr_line_finish(&row);
        s_row[at] = s_rows[at];
    }
    const int written = (timed != 0u) && ksc_read(&s_file, path) &&
                        ksc_rows_replaced_traced_by(&s_file, "run", "cost", s_row, timed, who, &removed) &&
                        ksc_write_by(&s_file, path, who);
    if ((timed != 0u) && !written)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  khw_write: ");
        mmgr_line_put(output_line, path);
        mmgr_line_put(output_line, " could not be written through the run's writer");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    else if (removed.lines != 0u)
    {
        char krf[1200];
        krf_path_beside(path, krf, sizeof(krf));
        if (!krf_removed_by(krf, "ksc", "replaced", removed.line, removed.lines, who))
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  khw_write: ");
            mmgr_line_decimal(output_line, removed.lines, 1u);
            mmgr_line_put(output_line, " cost rows let go from ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " could not be recorded in ");
            mmgr_line_put(output_line, krf);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    kfile_line_table_free(&removed);
    ksc_free(&s_file);
    return timed;
}

// The operand fields of the part, written to the .ksc of the part at `path` as `field <name> <first> <bits>`. The
// register walk and the predicate walk read them there (orior_klq_identity). They are every field row of the layout
// table `s_fields` of the instruction word (sass_nvidia.tsv, container_layout.h), the places that the assembler fills.
// The call lets go every `field` line that the file had, and keeps the rest. It passes the file whole to the writer
// of the run (ksc.h). A table that does not read leaves the file as it is
static void khw_fields_written(const char *path)
{
    static ContainerLayout s_table;
    if (!container_layout_read(&s_table, s_fields))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  khw_write: ");
            mmgr_line_put(output_line, s_fields);
            mmgr_line_put(output_line, " gives no fields, and ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " retains those it contains");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return;
    }
    static KscFile s_stored;
    const Who who = WHO_HERE;
    int ok = ksc_read(&s_stored, path);
    // Every `field` line let go. A run of such lines goes in one put, from the line after `back` to before `run_to`
    KfileLinesWalk walk = {0};
    unsigned int back = s_stored.lines;
    unsigned int run_to = 0u;
    int in_run = 0;
    while (ok && (back != 0u))
    {
        back -= 1u;
        const char *const line = kfile_lines_line(&s_stored, &walk, back);
        ok = line != NULL;
        const int field = ok && EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line,
                                           .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "field ", .ci = EMBED_FALSE);
        run_to = (field && !in_run) ? (back + 1u) : run_to;
        ok = ok && (field || !in_run || kfile_lines_replaced(&s_stored, back + 1u, run_to, NULL, 0u));
        in_run = field;
    }
    ok = ok && (!in_run || kfile_lines_replaced(&s_stored, 0u, run_to, NULL, 0u));
    kfile_lines_walk_end(&walk);
    for (unsigned int at = 0u; ok && (at < s_table.rows); at += 1u)
    {
        if (s_table.row[at].type != LAYOUT_FIELD)
        {
            continue;
        }
        char line[LAYOUT_NAME_MAX_LEN + 48u];
        {
            VerbaLinea buffer_line = mmgr_line_over(line, sizeof(line));
            mmgr_line_put(&buffer_line, "field ");
            mmgr_line_put(&buffer_line, s_table.row[at].name);
            mmgr_line_put(&buffer_line, " ");
            mmgr_line_decimal(&buffer_line, s_table.row[at].offset, 1u);
            mmgr_line_put(&buffer_line, " ");
            mmgr_line_decimal(&buffer_line, s_table.row[at].width, 1u);
            (void)mmgr_line_finish(&buffer_line);
        }
        ok = ksc_line_add(&s_stored, line);
    }
    if (!ok || !ksc_write_by(&s_stored, path, who))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  khw_write: the fields could not be written to ");
        mmgr_line_put(output_line, path);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    ksc_free(&s_stored);
}

// The register-run probes of `form`, emitted. Each run goes to the number of each of the two registers that the kernel
// left a case word in. That is a question of the position, and the round goes to the carrier. These are the questions
// that khw_fields_queried puts after its turns, which the turn of a single bit never makes. The disassembler of the
// vendor reads them before the part does
static void khw_enumerate_runs(const KhwAnswered *form, const unsigned int word[1][2])
{
    if (form->runs == 0u)
    {
        return;
    }
    khw_round_emptied();
    for (unsigned int run = 0u; run < form->runs; run += 1u)
    {
        unsigned long long low = form->low;
        unsigned long long high = form->high;
        khw_run_write(&low, &high, form->first[run], form->last[run], KHW_FIRST_REGISTER);
        khw_pooled(s_probe_place, low, high, word, 1u);
        low = form->low;
        high = form->high;
        khw_run_write(&low, &high, form->first[run], form->last[run], KHW_SECOND_REGISTER);
        khw_pooled(s_probe_place, low, high, word, 1u);
    }
    khw_round_carried();
}

// The questions of the position, emitted with no part, for the disassembler of the vendor to read back. They are the
// fields and register-runs of each known form, and the call carries none. A dry run gives them to the run (`orior
// protocol cross`).
//
// Where `forms` names a blob of the run that holds forms that an earlier run learned, the call reads every form in it.
// It turns the bits of each one at a time: its fields, and with them every bit that a widen step would turn. It sets
// its runs to the two registers. Where `forms` names none, the call turns the bits of the own position form of the
// kernel alone.
//
// The position and the forms belong to the protocol, read from a part before. The vendor names none of the questions,
// and no byte of its knowledge enters a form. This is how the program tunes the process against questions that the
// part did not answer yet, with no part
static void khw_enumerate(unsigned int place, const char *forms)
{
    s_probe_place = place;
    const unsigned int word[1][2] = {{3u, 5u}};
    const unsigned int known = (forms != NULL) ? khw_forms_read(forms) : 0u;
    if (known == 0u)
    {
        KhwAnswered form;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &form, .bytes = sizeof(form), .val = 0);
        form.low = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[place * KHW_INSTRUCTION],
                              .width = MMGR_ENDIAN_64);
        form.high = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[place * KHW_INSTRUCTION] + 8u,
                               .width = MMGR_ENDIAN_64);
        khw_turns_queried(&form, word);
        return;
    }
    for (unsigned int at = 0u; at < known; at += 1u)
    {
        khw_turns_queried(&s_named[at], word);
        khw_enumerate_runs(&s_named[at], word);
    }
}

// The discover: the kernel read line by line, a form queried, the register bits, the seeds queried their
// relation, and the working set widened

// The kernel that the writer of the vendor reads from the container. The call gets it through the interface, and reads
// it where the writer appends it in the run (orior_khw_machine_write, kernel mode; kernel_blob.h). The call reads the
// run to its end before the writer runs. Thus it reads the kernel that the writer appends after.
//
// The call puts the places that the kernel holds into s_kernel_places, from the place where the least opening starts.
// It puts the places before that one into s_opening_places, and the registers that a thread uses into s_registers. It
// puts the encoding of each kept place into s_kernel_text. The place of the position among the kept places goes into
// s_kernel_probe_place, where the head names one from the opening on. Where the head names none, s_kernel_places goes
// there. The return is 1, or 0 where the run holds no kernel that this call reads
int khw_kernel_read(void)
{
    if (qry_member_run() == NULL)
    {
        return 0;
    }
    const unsigned long long before = qry_member_rings_settled();
    if (!khw_vendor_run("kernel", KERNEL_BLOB_NAME))
    {
        return 0;
    }
    qry_member_rings_settled();
    const unsigned char *kernel = NULL;
    unsigned long long kernel_size = 0ULL;
    unsigned long long place = 0ULL;
    KernelBlobHead head;
    if (!qry_member_blob(KERNEL_BLOB_NAME, &kernel, &kernel_size, &place) || (place < before) ||
        (kernel_size < sizeof(head)))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &head, .src = kernel, .bytes = sizeof(head));
    if ((head.places == 0u) || (head.places > KHW_PLACES) || (head.registers == 0u) || (head.from >= head.places) ||
        ((kernel_size - sizeof(head)) < ((unsigned long long)head.places * KHW_INSTRUCTION)))
    {
        return 0;
    }
    const unsigned char *const code = kernel + sizeof(head);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_opening_text, .src = code, .bytes = (size_t)head.from * KHW_INSTRUCTION);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_kernel_text, .src = code + ((size_t)head.from * KHW_INSTRUCTION),
               .bytes = (size_t)(head.places - head.from) * KHW_INSTRUCTION);
    s_registers = head.registers;
    s_kernel_places = head.places - head.from;
    s_opening_places = head.from;
    s_kernel_probe_place =
        ((head.place != KERNEL_BLOB_PLACE_NONE) && (head.place >= head.from) && (head.place < head.places))
            ? (head.place - head.from)
            : s_kernel_places;
    return 1;
}

// 1 where `low` and `high` is already one of the forms the part answered for
static int khw_named_already(unsigned long long low, unsigned long long high)
{
    for (unsigned int at = 0u; at < s_names; at += 1u)
    {
        if ((s_named[at].low == low) && (s_named[at].high == high))
        {
            return 1;
        }
    }
    return 0;
}

// The call queries the relation and the fields of `low` and `high`. Where the part answers a relation, the call records
// the encoding among the forms that the part answered for. It does so whether the table of the vendor names it or not.
// What the part answered belongs to the protocol, and only the file that the program writes at the end takes a name
// (P14). The return is 1 where the call recorded it
static int khw_form_queried(unsigned long long low, unsigned long long high)
{
    if (khw_named_already(low, high) || (s_names == KHW_FORMS))
    {
        return 0;
    }
    KhwAnswered form;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &form, .bytes = sizeof(form), .val = 0);
    if (!khw_relation_queried(low, high, &form))
    {
        return 0;
    }
    khw_fields_queried(&form);
    s_named[s_names] = form;
    s_names += 1u;
    char relation[64];
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "    ");
        mmgr_line_put_columns(output_line, khw_relation_named(&form, 1, relation, sizeof(relation)), 14u);
        mmgr_line_put(output_line, " ");
        mmgr_line_hex(output_line, low, 16u);
        mmgr_line_put(output_line, " ");
        mmgr_line_hex(output_line, high, 16u);
        mmgr_line_put(output_line, "  ");
        mmgr_line_decimal(output_line, form.runs, 1u);
        mmgr_line_put(output_line, " runs, ");
        mmgr_line_decimal(output_line, form.survivors, 1u);
        mmgr_line_put(output_line, " surviving");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 1;
}

static int khw_run_answer(const char *ksc, const char *question, unsigned long long *value)
{
    static KscFile s_file;
    static KscRow s_row;
    int answered = 0;
    ksc_read(&s_file, ksc);
    KfileLinesWalk walk = {0};
    for (unsigned int line = 0u; line < s_file.lines; line += 1u)
    {
        const char *const text = kfile_lines_line(&s_file, &walk, line);
        if ((text != NULL) && ksc_row_read(text, "run", &s_row) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.answer, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "answers", .ci = EMBED_FALSE)) &&
            (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = s_row.question, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = question, .ci = EMBED_FALSE)))
        {
            *value = s_row.value;
            answered = 1;
        }
    }
    kfile_lines_walk_end(&walk);
    ksc_free(&s_file);
    return answered;
}

// the bits that the number of a register takes. They come from the last register that, as the part answers, the code
// of a question can name. The register walk stores it in the .ksc at `ksc` as `run answers <last> register last`
// (orior_klq_identity). The return is the bits of that number, or 0 where the part did not answer it
static unsigned int khw_register_bits(const char *ksc)
{
    unsigned long long last = 0ULL;
    unsigned int bits = 0u;
    if (khw_run_answer(ksc, "register last", &last))
    {
        for (bits = 0u; (bits < 64u) && ((last >> bits) != 0ULL); bits += 1u)
        {
            // the count of bits is the loop's own, and the body has nothing to do
        }
    }
    return bits;
}

// the max seeds a discover pass queries, the listing's and their variants together
#define KHW_SEEDS_MAX 4096u

// `low` and `high` added to the seeds `seed_low` and `seed_high`, `*count` of them, where neither the working set nor
// the seeds contain it already
static void khw_seed_added(unsigned long long *seed_low, unsigned long long *seed_high, unsigned int *count,
                           unsigned long long low, unsigned long long high)
{
    if (khw_named_already(low, high) || (*count == KHW_SEEDS_MAX))
    {
        return;
    }
    for (unsigned int at = 0u; at < *count; at += 1u)
    {
        if ((seed_low[at] == low) && (seed_high[at] == high))
        {
            return;
        }
    }
    seed_low[*count] = low;
    seed_high[*count] = high;
    *count += 1u;
}

// The runs of a memory seed. The reader of the listing (orior_sass_listing_seeds) writes them after the two words of
// the seed: `<L|S> <address first> <address bits> <offset first> <offset bits> <named low> <named high>`. The reader
// learned them from the text of the compiler's listing against its encodings. An offset of 0 bits is no run. `access`
// is '\0' where the line carries none.
//
// The two qualifier masks `<qualifier low> <qualifier high>` can come after. They hold the bits that tell apart the
// operations that the listing names under the key of the seed. Each is 0 where the line carries none
typedef struct
{
    char access;
    unsigned int address_first;
    unsigned int address_bits;
    unsigned int offset_first;
    unsigned int offset_bits;
    unsigned long long named_low;
    unsigned long long named_high;
    unsigned long long qualifier_low;
    unsigned long long qualifier_high;
} KhwSeedMemory;

// The runs at `*cursor` into `memory`. The return is 1, or 0 with `access` '\0' where the line carries none or a run
// lies past the two words
static int khw_seed_memory_read(const char **cursor, KhwSeedMemory *memory)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = memory, .bytes = sizeof(*memory), .val = 0);
    char access[2];
    KhwSeedMemory read;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &read, .bytes = sizeof(read), .val = 0);
    if (!line_word(cursor, access, sizeof(access)) || ((access[0] != 'L') && (access[0] != 'S')) ||
        !line_unsigned(cursor, &read.address_first) || !line_unsigned(cursor, &read.address_bits) ||
        !line_unsigned(cursor, &read.offset_first) || !line_unsigned(cursor, &read.offset_bits) ||
        !line_number(cursor, 1, &read.named_low) || !line_number(cursor, 1, &read.named_high))
    {
        return 0;
    }
    if ((read.address_bits == 0u) || (read.address_bits > 64u) || (read.address_first > 128u - read.address_bits) ||
        (read.offset_bits > 64u) || (read.offset_first > 128u - read.offset_bits))
    {
        return 0;
    }
    // the qualifier masks are both there or both 0
    if (!line_number(cursor, 1, &read.qualifier_low) || !line_number(cursor, 1, &read.qualifier_high))
    {
        read.qualifier_low = 0ULL;
        read.qualifier_high = 0ULL;
    }
    read.access = access[0];
    *memory = read;
    return 1;
}

// The seed `low` and `high` pointed at the kernel's own addresses through `memory`. A register field of the layout,
// `fields` of them from `field_first` to `field_last`, that holds a named bit is the field of that operand, whole. The
// call keeps such a field as the rewrite set it. Each other bit goes back to the listing's `listed_low` and
// `listed_high`, as the compiler wrote it. Where the call has no fields, each bit outside the named runs goes back.
//
// The address gets the register that the part answered as fixed, across the register field that holds the address
// run, else across the run. That is the index register for a load, which the kernel reads its case through, and the
// record register for a store. The offset run gets 0, inside the case and the record for every size. The return is 0
// with the seed as it was, where the part answered no such register or the address cannot hold it
static int khw_seed_memory_pointed(unsigned long long *low, unsigned long long *high, unsigned long long listed_low,
                                   unsigned long long listed_high, const KhwSeedMemory *memory,
                                   const unsigned int *field_first, const unsigned int *field_last, unsigned int fields)
{
    const unsigned int pair = khw_fixed_register((memory->access == 'L') ? "index" : "record");
    unsigned int address_first = memory->address_first;
    unsigned int address_last = memory->address_first + memory->address_bits - 1u;
    unsigned long long kept_low = memory->named_low;
    unsigned long long kept_high = memory->named_high;
    for (unsigned int at = 0u; at < fields; at += 1u)
    {
        if (khw_run_read(memory->named_low, memory->named_high, field_first[at], field_last[at]) != 0ULL)
        {
            khw_run_write(&kept_low, &kept_high, field_first[at], field_last[at], ~0ULL);
        }
        if ((field_first[at] <= memory->address_first) && (field_last[at] >= address_last))
        {
            address_first = field_first[at];
            address_last = field_last[at];
        }
    }
    const unsigned int address_bits = address_last - address_first + 1u;
    if ((memory->access == '\0') || (pair == KHW_FIXED_NONE) ||
        ((address_bits < 64u) && ((unsigned long long)pair >= (1ULL << address_bits))))
    {
        return 0;
    }
    *low = (*low & kept_low) | (listed_low & ~kept_low);
    *high = (*high & kept_high) | (listed_high & ~kept_high);
    khw_run_write(low, high, address_first, address_last, pair);
    if (memory->offset_bits != 0u)
    {
        khw_run_write(low, high, memory->offset_first, memory->offset_first + memory->offset_bits - 1u, 0ULL);
    }
    return 1;
}

// The guarded read of `question`, put at `low` and `high`, settled into `related`. A candidate whose plain read
// answered is at `plain_place` in `related`. A candidate whose plain read answered none has `plain_place` at `count`,
// and a guarded answer goes into a new place at `*found`. Where the key writes a predicate (`writes_predicate`), a
// copy that the guarded read does not replace keeps no relation (khw_relation_settled). The return is 1 where the
// guarded read answered
static int khw_guarded_settled(const RunQuestion *question, unsigned long long low, unsigned long long high,
                               unsigned int plain_place, unsigned int count, int writes_predicate, KhwAnswered *related,
                               unsigned int *found)
{
    KhwAnswered guarded;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &guarded, .bytes = sizeof(guarded), .val = 0);
    guarded.low = low;
    guarded.high = high;
    const int guarded_answered = khw_relation_of(question, &guarded, 1);
    if (plain_place < count)
    {
        (void)khw_relation_settled(&related[plain_place], 1, &guarded, guarded_answered, writes_predicate);
    }
    else if (guarded_answered)
    {
        related[*found] = guarded;
        *found += 1u;
    }
    return guarded_answered;
}

// The forms of the round that answered a relation, carried into `related`. The round has the `count` questions of the
// pool in their order, each put at the position with the encoding that `lows` and `highs` give.
//
// The call reads a frame candidate, where `frame` marks it, for its frame relation, and every other candidate against
// the register relations. A candidate can leave the second word as it was on every case, as a form that writes a
// predicate does. A copy of the second word answers the same. Such a candidate goes again in a round of its own, where
// P0 guards the store and the call reads it against the predicate relations. Then khw_relation_settled keeps one of
// the two reads. The return is the count related.
//
// In that round, the candidate writes P0 and combines PT. Its form in the machine file gives the bits of the two
// predicates (khw_predicates_kept). A candidate that answers no predicate relation there goes into one more guarded
// round, with the not bit of its form turned
static unsigned int khw_round_related(const unsigned long long *lows, const unsigned long long *highs, const int *frame,
                                      unsigned int count, KhwAnswered *related)
{
    // the place in `related` of the plain read of each candidate that goes again, or `count` where it read none
    static unsigned int s_again_related[SCHEDULER_ROUND_MAX];
    // the encoding of each candidate that goes again, with the predicates of its form in the machine file
    static unsigned long long s_again_low[SCHEDULER_ROUND_MAX];
    static unsigned long long s_again_high[SCHEDULER_ROUND_MAX];
    // the place of the not bit of each candidate that goes again, KHW_NOT_NONE where its form has none
    static unsigned int s_again_not[SCHEDULER_ROUND_MAX];
    // 1 for each candidate that goes again whose key writes a predicate in the machine file (khw_answer_predicate_kept)
    static unsigned char s_again_predicate[SCHEDULER_ROUND_MAX];
    // the place in the guarded round of each candidate that goes again with its not bit turned
    static unsigned int s_turned_again[SCHEDULER_ROUND_MAX];
    unsigned int found = 0u;
    unsigned int again = 0u;
    unsigned int again_none = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        KhwAnswered form;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &form, .bytes = sizeof(form), .val = 0);
        form.low = lows[at];
        form.high = highs[at];
        const int framed = (frame != NULL) && (frame[at] != 0);
        const int answered = framed ? khw_frame_of(&s_pool[at], &form) : khw_relation_of(&s_pool[at], &form, 0);
        if (answered)
        {
            related[found] = form;
            found += 1u;
        }
        if (!framed && khw_second_word_located(&s_pool[at]))
        {
            s_again_related[again] = answered ? (found - 1u) : count;
            s_again_low[again] = lows[at];
            s_again_high[again] = highs[at];
            (void)khw_predicates_kept(KHW_TURN_FIRST, &s_again_low[again], &s_again_high[again], &s_again_not[again]);
            s_again_predicate[again] = khw_answer_predicate_kept(lows[at]) ? 1u : 0u;
            again += 1u;
            again_none += answered ? 0u : 1u;
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  round: ");
        mmgr_line_decimal(output_line, found, 1u);
        mmgr_line_put(output_line, " answered a relation, ");
        mmgr_line_decimal(output_line, count - found, 1u);
        mmgr_line_put(output_line, " answered none, ");
        mmgr_line_decimal(output_line, again_none, 1u);
        mmgr_line_put(output_line, " of those left the second word located");
        mmgr_line_put(output_line, (again_none != 0u) ? " and are put again with the store guarded by P0" : "");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    if (again == 0u)
    {
        return found;
    }
    // The round before took rows for each of these, at least the union's cases for each. The guarded round has room for
    // them all
    khw_round_emptied();
    khw_store_guarded(1);
    for (unsigned int at = 0u; at < again; at += 1u)
    {
        khw_pooled(s_probe_place, s_again_low[at], s_again_high[at], s_union_word, s_union_cases);
    }
    khw_store_guarded(0);
    khw_round_carried();
    unsigned int predicates = 0u;
    unsigned int turned = 0u;
    for (unsigned int at = 0u; at < again; at += 1u)
    {
        const int guarded_answered =
            khw_guarded_settled(&s_pool[at], s_again_low[at], s_again_high[at], s_again_related[at], count,
                                s_again_predicate[at] != 0u, related, &found);
        predicates += guarded_answered ? 1u : 0u;
        // a guarded read that answers none goes again with the not bit of its form turned
        if (!guarded_answered && khw_not_turned(s_again_not[at], &s_again_low[at], &s_again_high[at]))
        {
            s_turned_again[turned] = at;
            turned += 1u;
        }
    }
    unsigned int turned_answered = 0u;
    if (turned != 0u)
    {
        khw_round_emptied();
        khw_store_guarded(1);
        for (unsigned int place = 0u; place < turned; place += 1u)
        {
            const unsigned int at = s_turned_again[place];
            khw_pooled(s_probe_place, s_again_low[at], s_again_high[at], s_union_word, s_union_cases);
        }
        khw_store_guarded(0);
        khw_round_carried();
        for (unsigned int place = 0u; place < turned; place += 1u)
        {
            const unsigned int at = s_turned_again[place];
            turned_answered +=
                khw_guarded_settled(&s_pool[place], s_again_low[at], s_again_high[at], s_again_related[at], count,
                                    s_again_predicate[at] != 0u, related, &found)
                    ? 1u
                    : 0u;
        }
    }
    // A copy that no guarded read replaced, of a key that writes a predicate, keeps no relation. It leaves the related
    // forms, and the forms after it keep their order
    unsigned int settled = 0u;
    for (unsigned int at = 0u; at < found; at += 1u)
    {
        if ((related[at].anchor != (unsigned int)LADDER_ANCHOR_COUNT) ||
            (related[at].frame != (unsigned int)FRAME_RELATION_COUNT))
        {
            related[settled] = related[at];
            settled += 1u;
        }
    }
    found = settled;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  round: ");
        mmgr_line_decimal(output_line, predicates + turned_answered, 1u);
        mmgr_line_put(output_line, " of the ");
        mmgr_line_decimal(output_line, again, 1u);
        mmgr_line_put(output_line, " put again answered a predicate relation, ");
        mmgr_line_decimal(output_line, turned_answered, 1u);
        mmgr_line_put(output_line, " of the ");
        mmgr_line_decimal(output_line, turned, 1u);
        mmgr_line_put(output_line, " put with the not bit turned");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return found;
}

// the line of a seed `form` that entered the working set
static void khw_seed_entered_printed(const KhwAnswered *form)
{
    char relation[64];
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "    seed ");
    mmgr_line_put_columns(output_line, khw_relation_named(form, 1, relation, sizeof(relation)), 14u);
    mmgr_line_put(output_line, " ");
    mmgr_line_hex(output_line, form->low, 16u);
    mmgr_line_put(output_line, " ");
    mmgr_line_hex(output_line, form->high, 16u);
    mmgr_line_put(output_line, "  discovered, its turns retained for a cross-check");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// the line of a round of `seeds` seeds, of which `entered` entered the working set
static void khw_seeds_printed(unsigned int seeds, unsigned int entered)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  seeds: ");
    mmgr_line_decimal(output_line, seeds, 1u);
    mmgr_line_put(output_line, " queried their relation, ");
    mmgr_line_decimal(output_line, entered, 1u);
    mmgr_line_put(output_line, " answered one and entered the working set");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

unsigned int khw_wide_seeded(const KhwAnswered *kernel, const unsigned int *field_first, const unsigned int *field_last,
                             unsigned int fields, unsigned long long low, unsigned long long high, unsigned int zero,
                             unsigned long long *variant_low, unsigned long long *variant_high)
{
    unsigned int open_first[KHW_RUNS];
    unsigned int open_last[KHW_RUNS];
    unsigned int opens = 0u;
    for (unsigned int field = 0u; field < fields; field += 1u)
    {
        // the place of the tuple that a run of the form of the kernel holds in this field, or none
        unsigned int place = KHW_PLACE_NONE;
        for (unsigned int run = 0u; run < kernel->runs; run += 1u)
        {
            place = ((kernel->place[run] != KHW_PLACE_NONE) && (kernel->first[run] >= field_first[field]) &&
                     (kernel->last[run] <= field_last[field]))
                        ? kernel->place[run]
                        : place;
        }
        const unsigned int registered = wide_place_register(place);
        if (registered != WIDE_REGISTER_OPEN)
        {
            khw_run_write(&low, &high, field_first[field], field_last[field], registered);
        }
        else if (opens < KHW_RUNS)
        {
            open_first[opens] = field_first[field];
            open_last[opens] = field_last[field];
            opens += 1u;
        }
    }
    unsigned int variants = 0u;
    variant_low[variants] = low;
    variant_high[variants] = high;
    variants += 1u;
    for (unsigned int at = 0u; at < opens; at += 1u)
    {
        if (zero != KHW_FIXED_NONE)
        {
            variant_low[variants] = low;
            variant_high[variants] = high;
            khw_run_write(&variant_low[variants], &variant_high[variants], open_first[at], open_last[at], zero);
            variants += 1u;
        }
        variant_low[variants] = low;
        variant_high[variants] = high;
        khw_run_write(&variant_low[variants], &variant_high[variants], open_first[at], open_last[at],
                      WIDE_LOW_REGISTER);
        variants += 1u;
    }
    return variants;
}

// The wide seeds `lows` and `highs`, `count` of them. The call puts each seed in two questions in the wide kernel, side
// by side in one round. One question reads the low word of the answer and one reads the high word. A seed whose two
// questions answer a wide relation enters the working set as a discovered form. A seed that a form of the set answers
// for already enters nowhere.
//
// Where the kernel does not arrange, the call puts no seed. The return is the count that entered
static unsigned int khw_wide_round(const unsigned long long *lows, const unsigned long long *highs, unsigned int count)
{
    const unsigned int queried = ((count != 0u) && khw_wide_put(WIDE_LOW)) ? count : 0u;
    unsigned int entered = 0u;
    for (unsigned int first = 0u; first < queried;)
    {
        khw_round_emptied();
        unsigned int last = first;
        while ((last < queried) && khw_round_room(2u, s_union_cases))
        {
            (void)khw_wide_put(WIDE_LOW);
            khw_pooled(s_probe_place, lows[last], highs[last], s_union_word, s_union_cases);
            (void)khw_wide_put(WIDE_HIGH);
            khw_pooled(s_probe_place, lows[last], highs[last], s_union_word, s_union_cases);
            last += 1u;
        }
        (void)khw_wide_put(WIDE_NONE);
        khw_round_carried();
        for (unsigned int at = 0u; (at < (last - first)) && (s_names < KHW_FORMS); at += 1u)
        {
            KhwAnswered form;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &form, .bytes = sizeof(form), .val = 0);
            form.low = lows[first + at];
            form.high = highs[first + at];
            if (!khw_wide_of(&s_pool[2u * at], &s_pool[(2u * at) + 1u], &form) ||
                khw_form_was_for(s_named, s_names, &form))
            {
                continue;
            }
            form.phase = KHW_PHASE_DISCOVERED;
            s_named[s_names] = form;
            s_names += 1u;
            entered += 1u;
            khw_seed_entered_printed(&form);
        }
        khw_round_emptied();
        first = last;
    }
    (void)khw_wide_put(WIDE_NONE);
    khw_seeds_printed(queried, entered);
    return entered;
}

// The seeds of the wide frame round `lows` and `highs`, `count` of them (khw_wide_frame_seeded). Each round puts the
// unreached encoding first, then each seed, each in the low question and the high question of the wide kernel. Every
// question goes over the wide cases. A seed enters the working set as a discovered form where its
// two questions answer a relation of the frame in two words. Those two words are apart from the unreached encoding
// (khw_wide_frame_of). A seed that a form of the set
// answers for already enters nowhere.
//
// Where the kernel does not arrange, the call puts no seed. The return is the count that entered
static unsigned int khw_wide_frame_round(const unsigned long long *lows, const unsigned long long *highs,
                                         unsigned int count)
{
    const unsigned int queried = ((count != 0u) && khw_wide_put(WIDE_LOW)) ? count : 0u;
    unsigned int entered = 0u;
    khw_union_written();
    khw_wide_cases(1);
    for (unsigned int first = 0u; first < queried;)
    {
        khw_round_emptied();
        unsigned int last = first;
        for (unsigned int half = WIDE_LOW; half <= WIDE_HIGH; half += 1u)
        {
            (void)khw_wide_put(half);
            khw_pooled(s_probe_place, s_unreached_low, s_unreached_high, s_union_word, s_union_cases);
        }
        while ((last < queried) && khw_round_room(2u, s_union_cases))
        {
            for (unsigned int half = WIDE_LOW; half <= WIDE_HIGH; half += 1u)
            {
                (void)khw_wide_put(half);
                khw_pooled(s_probe_place, lows[last], highs[last], s_union_word, s_union_cases);
            }
            last += 1u;
        }
        (void)khw_wide_put(WIDE_NONE);
        // a round with room for the unreached encoding alone takes no seed, and the call stops
        if (last == first)
        {
            khw_round_emptied();
            break;
        }
        khw_round_carried();
        for (unsigned int at = 0u; (at < (last - first)) && (s_names < KHW_FORMS); at += 1u)
        {
            KhwAnswered form;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &form, .bytes = sizeof(form), .val = 0);
            form.low = lows[first + at];
            form.high = highs[first + at];
            if (!khw_wide_frame_of(&s_pool[2u * (at + 1u)], &s_pool[(2u * (at + 1u)) + 1u], &s_pool[0], &s_pool[1],
                                   &form) ||
                khw_form_was_for(s_named, s_names, &form))
            {
                continue;
            }
            form.phase = KHW_PHASE_DISCOVERED;
            s_named[s_names] = form;
            s_names += 1u;
            entered += 1u;
            khw_seed_entered_printed(&form);
        }
        khw_round_emptied();
        first = last;
    }
    khw_wide_cases(0);
    (void)khw_wide_put(WIDE_NONE);
    khw_seeds_printed(queried, entered);
    return entered;
}

// one seed of the listed frame round: the encoding and the qualifier masks that the listing gave with it. The address
// run that the listing names also comes with it
typedef struct
{
    unsigned long long low;
    unsigned long long high;
    unsigned long long qualifier_low;
    unsigned long long qualifier_high;
    unsigned int address_first;
    unsigned int address_bits;
} KhwListedSeed;

// The address run of the memory seed `memory` put into each frame load or store of the working set. The form has the
// key of `listed_low` and holds no address (khw_frame_address_listed). The kernel sets no address in the record
// register of a load, or in the index register of a store. Thus the registers pass cannot read the address through
// both, and the address comes from the listing.
//
// A void form that gains its address goes back to turned, and the registers pass reads it again. The return is the
// count of forms that gained an address
static unsigned int khw_listed_addresses_put(const KhwSeedMemory *memory, unsigned long long listed_low)
{
    const unsigned long long key = (1ULL << KHW_TURN_FIRST) - 1ULL;
    const unsigned int frame = (memory->access == 'L') ? (unsigned int)FRAME_LOAD : (unsigned int)FRAME_STORE;
    unsigned int put = 0u;
    for (unsigned int at = 0u; (memory->access != '\0') && (at < s_names); at += 1u)
    {
        KhwAnswered *const form = &s_named[at];
        if ((form->frame != frame) || (((form->low ^ listed_low) & key) != 0ULL) ||
            !khw_frame_address_listed(form, memory->address_first, memory->address_bits))
        {
            continue;
        }
        form->phase = (form->phase == KHW_PHASE_VOID) ? KHW_PHASE_TURNED : form->phase;
        put += 1u;
    }
    return put;
}

// the line of the forms of the working set that gained their address from the listing, `put` of them
static void khw_listed_addresses_printed(unsigned int put)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  listed addresses: ");
    mmgr_line_decimal(output_line, put, 1u);
    mmgr_line_put(output_line, " frame loads and stores of the working set took the address run of the listing");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// The seeds of the listed frame round, `count` of them (khw_frame_qualified_seeded). Each is the kept frame load or
// store with the qualifier bits of a listing seed. Each round puts the unreached encoding first, then each seed, over
// the frame cases.
//
// A seed that answers a frame relation enters the working set as a discovered form. It holds the qualifier runs of its
// masks and the address run of the listing (khw_frame_address_listed), and no other run. Those runs keep it apart from
// the kept form (khw_form_is_for). A seed that a form of the set answers for already enters nowhere. The return is the
// count that entered
static unsigned int khw_listed_frame_round(const KhwListedSeed *seeds, unsigned int count)
{
    static unsigned int s_pooled_at[SCHEDULER_ROUND_MAX];
    unsigned int entered = 0u;
    khw_frame_cases_written();
    for (unsigned int first = 0u; first < count;)
    {
        khw_round_emptied();
        const unsigned int nothing_at = khw_frame_pooled(s_unreached_low, s_unreached_high, s_frame_word, FRAME_CASES);
        unsigned int last = first;
        while ((last < count) && ((last - first) < SCHEDULER_ROUND_MAX) && khw_round_room(1u, FRAME_CASES))
        {
            s_pooled_at[last - first] = khw_frame_pooled(seeds[last].low, seeds[last].high, s_frame_word, FRAME_CASES);
            last += 1u;
        }
        // a round with room for the unreached encoding alone takes no seed, and the call stops
        if (last == first)
        {
            khw_round_emptied();
            break;
        }
        khw_round_carried();
        if (nothing_at < SCHEDULER_ROUND_MAX)
        {
            khw_frame_nothing_read(&s_pool[nothing_at]);
        }
        for (unsigned int at = 0u; (at < (last - first)) && (s_names < KHW_FORMS); at += 1u)
        {
            const KhwListedSeed *const seed = &seeds[first + at];
            KhwAnswered form;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &form, .bytes = sizeof(form), .val = 0);
            form.low = seed->low;
            form.high = seed->high;
            if ((s_pooled_at[at] >= SCHEDULER_ROUND_MAX) || !khw_frame_of(&s_pool[s_pooled_at[at]], &form))
            {
                continue;
            }
            khw_qualifiers_masked(&form, seed->qualifier_low, seed->qualifier_high);
            (void)khw_frame_address_listed(&form, seed->address_first, seed->address_bits);
            if (khw_form_was_for(s_named, s_names, &form))
            {
                continue;
            }
            form.phase = KHW_PHASE_DISCOVERED;
            s_named[s_names] = form;
            s_names += 1u;
            entered += 1u;
            khw_seed_entered_printed(&form);
        }
        khw_round_emptied();
        first = last;
    }
    khw_seeds_printed(count, entered);
    return entered;
}

// Every seed of the blob `name` of the run, with its relation queried from the top in the position. Each seed is a line
// `<low> <high>` in hex, as the reader of a listing of a vendor writes it (orior_sass_listing_seeds). The seed of the
// vendor's instruction set carries the mark T after its two words. A seed that
// answers a ladder relation enters the working set as a discovered form. Its fields stay for the turns and register
// passes, after a cross reads them. The call passes over a seed that answers none, or that is a form the part answered
// for.
//
// A seed goes with the own registers of the position, because the instruction of a listing names the registers of the
// compiler. The case words of the position lie in the registers of the kernel. The call writes into the seed the words
// that the own classified form of the kernel holds at its register fields, at the same fields. It sets each other
// register field in turn to the zero register that the part answered. The part reports whether the relation is true
// there.
//
// The seeds are the question that Q17 names, and the part answers it. No byte of the listing enters a form. The seeds
// go through the airlock in rounds, as any question does. The cross reads each, and the gate keeps its key unknown
// until a conference admits it (overseer.h). The return is the count that entered
static unsigned int khw_seeds_queried(const char *name)
{
    const unsigned char *bytes = NULL;
    unsigned long long size = 0ULL;
    if (!qry_member_blob(name, &bytes, &size, NULL))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  khw_write: the run contains no seeds ");
            mmgr_line_put(output_line, name);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0u;
    }
    // the kernel's own form, the position's encoding as classified, else the first classified form with operand runs
    const unsigned long long probe_low =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[s_probe_place * KHW_INSTRUCTION],
                   .width = MMGR_ENDIAN_64);
    const unsigned long long probe_high =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[s_probe_place * KHW_INSTRUCTION] + 8u,
                   .width = MMGR_ENDIAN_64);
    // the register fields of the layout of the instruction word. Each field is as wide as the last register that, as
    // the part answers, the code can name. The walk gives that answer in the .ksc (`register last`). Where the part
    // did not answer it, there are none, and the call uses the operand runs of the kernel. The turns found those runs
    // over two registers, and they reach only the bits that told the two apart
    static ContainerLayout s_container;
    const unsigned int register_bits = khw_register_bits(s_ksc_path);
    const int fields_read = (register_bits != 0u) && container_layout_read(&s_container, s_fields);
    const unsigned int zero = khw_fixed_register("zero");
    const KhwAnswered *kernel = NULL;
    for (unsigned int at = 0u; at < s_names; at += 1u)
    {
        const KhwAnswered *const form = &s_named[at];
        if ((form->phase != KHW_PHASE_CLASSIFIED) || (form->runs == 0u))
        {
            continue;
        }
        if ((kernel == NULL) || ((form->low == probe_low) && (form->high == probe_high)))
        {
            kernel = form;
        }
    }
    if (kernel == NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(
                output_line,
                "  khw_write: no classified form contains the probe place's registers, and no seed is queried");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0u;
    }
    // The seeds to query. Each seed of the listing goes in with the registers of the position in the register fields
    // that the form of the kernel covers. For each register field that the form does not cover, a copy goes in. The
    // copy has that field set to the zero register that the part answered (fixed zero, Open 6.2). Thus a source that
    // the form of the position does not hold adds nothing.
    //
    // The part decides which of these is a form. Where such a field holds no register, the reader of the vendor reads
    // the seed before the part
    static unsigned long long s_seed_low[KHW_SEEDS_MAX];
    static unsigned long long s_seed_high[KHW_SEEDS_MAX];
    unsigned int seeds = 0u;
    // the wide seeds: each seed of the listing with the registers of the pair at the places of the tuple
    // (khw_wide_seeded). A wide seed needs the register fields of the layout, because a run of the kernel's form can
    // reach only some bits of its field
    static unsigned long long s_wide_low[KHW_SEEDS_MAX];
    static unsigned long long s_wide_high[KHW_SEEDS_MAX];
    unsigned int wide_seeds = 0u;
    // the seeds of the wide frame round: each seed of the listing with the key of the kept load or store.
    // `khw_wide_frame_seeded` arranges them from that form. A seed with the mark T, from the vendor's instruction set,
    // goes in as it is
    static unsigned long long s_wide_frame_low[KHW_SEEDS_MAX];
    static unsigned long long s_wide_frame_high[KHW_SEEDS_MAX];
    unsigned int wide_frame_seeds = 0u;
    // the seeds of the listed frame round. Each is a memory seed whose qualifier masks hold a bit. It goes in as the
    // kept frame load or store with those bits from the listing (khw_frame_qualified_seeded)
    static KhwListedSeed s_listed[KHW_SEEDS_MAX];
    unsigned int listed = 0u;
    unsigned int addresses_put = 0u;
    char line[256];
    unsigned long long next = 0ULL;
    while ((seeds < KHW_SEEDS_MAX) && line_read(bytes, size, &next, line, sizeof(line)))
    {
        unsigned long long low = 0ULL;
        unsigned long long high = 0ULL;
        const char *cursor = line;
        if (!line_number(&cursor, 1, &low) || !line_number(&cursor, 1, &high))
        {
            continue;
        }
        const unsigned long long listed_low = low;
        const unsigned long long listed_high = high;
        const int table = khw_seed_table_marked(cursor);
        KhwSeedMemory memory;
        (void)khw_seed_memory_read(&cursor, &memory);
        addresses_put += khw_listed_addresses_put(&memory, listed_low);
        unsigned int open_first[KHW_RUNS];
        unsigned int open_last[KHW_RUNS];
        unsigned int opens = 0u;
        unsigned int field_first[KHW_RUNS];
        unsigned int field_last[KHW_RUNS];
        unsigned int fields = 0u;
        for (unsigned int at = 0u; fields_read && (at < s_container.rows); at += 1u)
        {
            const LayoutRow *const row = &s_container.row[at];
            if ((row->type != (unsigned int)LAYOUT_FIELD) || (row->width != register_bits))
            {
                continue;
            }
            // a field's first bit is below 128 and its width at max that: both fit an unsigned int
            const unsigned int first = (unsigned int)row->offset;
            const unsigned int last = first + row->width - 1u;
            if (fields < KHW_RUNS)
            {
                field_first[fields] = first;
                field_last[fields] = last;
                fields += 1u;
            }
            // a register field is one an operand run of the kernel's form lies within
            int operand = 0;
            for (unsigned int run = 0u; run < kernel->runs; run += 1u)
            {
                operand = operand || ((kernel->place[run] != KHW_PLACE_NONE) && (kernel->first[run] >= first) &&
                                      (kernel->last[run] <= last));
            }
            if (operand)
            {
                khw_run_write(&low, &high, first, last, khw_run_read(probe_low, probe_high, first, last));
            }
            else if (opens < KHW_RUNS)
            {
                open_first[opens] = first;
                open_last[opens] = last;
                opens += 1u;
            }
        }
        for (unsigned int run = 0u; !fields_read && (run < kernel->runs); run += 1u)
        {
            if (kernel->place[run] != KHW_PLACE_NONE)
            {
                khw_run_write(&low, &high, kernel->first[run], kernel->last[run],
                              khw_run_read(kernel->low, kernel->high, kernel->first[run], kernel->last[run]));
            }
        }
        // a load or a store reads and writes through the kernel's own addresses, and keeps the compiler's other bits
        unsigned long long pointed_low = low;
        unsigned long long pointed_high = high;
        (void)khw_seed_memory_pointed(&pointed_low, &pointed_high, listed_low, listed_high, &memory, field_first,
                                      field_last, fields);
        khw_seed_added(s_seed_low, s_seed_high, &seeds, pointed_low, pointed_high);
        for (unsigned int at = 0u; (zero != KHW_FIXED_NONE) && (at < opens); at += 1u)
        {
            unsigned long long zeroed_low = low;
            unsigned long long zeroed_high = high;
            khw_run_write(&zeroed_low, &zeroed_high, open_first[at], open_last[at], zero);
            (void)khw_seed_memory_pointed(&zeroed_low, &zeroed_high, listed_low, listed_high, &memory, field_first,
                                          field_last, fields);
            khw_seed_added(s_seed_low, s_seed_high, &seeds, zeroed_low, zeroed_high);
        }
        unsigned long long variant_low[KHW_WIDE_VARIANTS];
        unsigned long long variant_high[KHW_WIDE_VARIANTS];
        const unsigned int variants = (fields != 0u)
                                          ? khw_wide_seeded(kernel, field_first, field_last, fields, listed_low,
                                                            listed_high, zero, variant_low, variant_high)
                                          : 0u;
        for (unsigned int at = 0u; at < variants; at += 1u)
        {
            khw_seed_added(s_wide_low, s_wide_high, &wide_seeds, variant_low[at], variant_high[at]);
        }
        unsigned long long frame_low = listed_low;
        unsigned long long frame_high = listed_high;
        unsigned int frame_relation = WIDE_RELATION_COUNT;
        if (table || khw_wide_frame_seeded(&frame_low, &frame_high, &frame_relation))
        {
            khw_seed_added(s_wide_frame_low, s_wide_frame_high, &wide_frame_seeds, frame_low, frame_high);
        }
        unsigned long long qualified_low = listed_low;
        unsigned long long qualified_high = listed_high;
        int listed_already = 0;
        if (khw_frame_qualified_seeded(&qualified_low, &qualified_high, memory.qualifier_low, memory.qualifier_high))
        {
            for (unsigned int at = 0u; at < listed; at += 1u)
            {
                listed_already =
                    listed_already || ((s_listed[at].low == qualified_low) && (s_listed[at].high == qualified_high));
            }
            listed_already = listed_already || khw_named_already(qualified_low, qualified_high);
            if (!listed_already && (listed < KHW_SEEDS_MAX))
            {
                s_listed[listed].low = qualified_low;
                s_listed[listed].high = qualified_high;
                s_listed[listed].qualifier_low = memory.qualifier_low;
                s_listed[listed].qualifier_high = memory.qualifier_high;
                s_listed[listed].address_first = memory.address_first;
                s_listed[listed].address_bits = memory.address_bits;
                listed += 1u;
            }
        }
    }
    // the seeds queried in rounds, as many to a round as its rows hold, over the cases of the union at the position.
    // The call reads each for its relation, and one that answers a relation enters the working set as discovered
    khw_union_written();
    unsigned int entered = 0u;
    khw_plan_passed("seed", (unsigned long long)seeds);
    for (unsigned int first = 0u; first < seeds;)
    {
        khw_round_emptied();
        unsigned int last = first;
        while ((last < seeds) && khw_round_room(1u, s_union_cases))
        {
            khw_pooled(s_probe_place, s_seed_low[last], s_seed_high[last], s_union_word, s_union_cases);
            last += 1u;
        }
        khw_round_carried();
        static KhwAnswered s_seed_related[SCHEDULER_ROUND_MAX];
        const unsigned int related =
            khw_round_related(s_seed_low + first, s_seed_high + first, NULL, last - first, s_seed_related);
        for (unsigned int at = 0u; (at < related) && (s_names < KHW_FORMS); at += 1u)
        {
            KhwAnswered form = s_seed_related[at];
            // a seed the set's form answers for already, a turn of it, is that form, and enters nowhere
            if (khw_form_was_for(s_named, s_names, &form))
            {
                continue;
            }
            form.phase = KHW_PHASE_DISCOVERED;
            s_named[s_names] = form;
            s_names += 1u;
            entered += 1u;
            khw_seed_entered_printed(&form);
        }
        khw_round_emptied();
        first = last;
    }
    khw_seeds_printed(seeds, entered);
    khw_listed_addresses_printed(addresses_put);
    const unsigned int wide_entered = khw_wide_round(s_wide_low, s_wide_high, wide_seeds);
    const unsigned int wide_frame_entered = khw_wide_frame_round(s_wide_frame_low, s_wide_frame_high, wide_frame_seeds);
    return entered + wide_entered + wide_frame_entered + khw_listed_frame_round(s_listed, listed);
}

// Every form that the part answered for, widened. The call turns each bit outside the runs of its operands, its key and
// the word of the scheduler. It queries the relation of the turned encoding from the top. The run of an operand is one
// with a place in the tuple of the relation. A run that carries no word of the tuple is no operand of the relation, and
// the call turns its bits as any other bits.
//
// A pass turns at max KHW_FORMS encodings, those of the newest form first. A form that the set gained last is the
// frontier of the widen step. The turns of an older form, which R already answers, fill the rest of the pass. The
// relation of each turned encoding waits on no other answer, and the call puts as many to a round as its rows hold.
//
// A turned encoding that answers as the form that it came from is that form (khw_form_is_for), and enters the set
// nowhere. Only one that answers another relation is a form of its own, such as an add with its negate bits turned.
// Where `discover` is 0, the call then queries the fields of each one that answered a relation. Where it is not 0, the
// call keeps it with its fields not queried. A cross-check can then read its turns before a later pass queries them
// from the part. The part could hang on an encoding that the vendor calls illegal.
//
// Only a classified form is a source of a widen step. A form still short of its operand runs would widen on bits that
// its register-runs did not yet sort from the operands. The return is the count found this round
static unsigned int khw_widened(unsigned int from, int discover)
{
    const unsigned int until = s_names;
    unsigned int found = 0u;
    // every turned encoding that has no answer yet, each once, and whether it came from a frame form. The call puts the
    // encodings of a frame form whole over the cases of the frame, and reads them against the relations of the frame
    static unsigned long long s_turned_low[KHW_FORMS];
    static unsigned long long s_turned_high[KHW_FORMS];
    static int s_turned_frame[KHW_FORMS];
    unsigned int turned = 0u;
    for (unsigned int at = until; at > from; at -= 1u)
    {
        const KhwAnswered form = s_named[at - 1u];
        const int framed = (form.frame != (unsigned int)FRAME_RELATION_COUNT);
        if ((discover != 0) && (form.phase != KHW_PHASE_CLASSIFIED))
        {
            continue;
        }
        for (unsigned int bit = KHW_TURN_FIRST; (bit <= KHW_TURN_LAST) && (turned < KHW_FORMS); bit += 1u)
        {
            int inside = 0;
            for (unsigned int run = 0u; run < form.runs; run += 1u)
            {
                inside = inside ||
                         ((form.place[run] != KHW_PLACE_NONE) && (bit >= form.first[run]) && (bit <= form.last[run]));
            }
            unsigned long long low = form.low;
            unsigned long long high = form.high;
            khw_run_write(&low, &high, bit, bit, khw_run_read(low, high, bit, bit) ^ 1ULL);
            int seen = inside || khw_named_already(low, high);
            for (unsigned int other = 0u; (other < turned) && !seen; other += 1u)
            {
                seen = (s_turned_low[other] == low) && (s_turned_high[other] == high);
            }
            if (!seen)
            {
                s_turned_low[turned] = low;
                s_turned_high[turned] = high;
                s_turned_frame[turned] = framed;
                turned += 1u;
            }
        }
    }
    khw_union_written();
    unsigned int frame_cases = 0u;
    const unsigned int (*const frame_word)[2] = khw_frame_cases(&frame_cases);
    static KhwAnswered s_related[SCHEDULER_ROUND_MAX];
    for (unsigned int first = 0u; first < turned;)
    {
        khw_round_emptied();
        unsigned int last = first;
        while ((last < turned) && khw_round_room(1u, (s_turned_frame[last] != 0) ? frame_cases : s_union_cases))
        {
            if (s_turned_frame[last] != 0)
            {
                khw_frame_pooled(s_turned_low[last], s_turned_high[last], frame_word, frame_cases);
            }
            else
            {
                khw_pooled(s_probe_place, s_turned_low[last], s_turned_high[last], s_union_word, s_union_cases);
            }
            last += 1u;
        }
        khw_round_carried();
        const unsigned int related = khw_round_related(s_turned_low + first, s_turned_high + first,
                                                       s_turned_frame + first, last - first, s_related);
        khw_round_emptied();
        for (unsigned int at = 0u; (at < related) && (s_names < KHW_FORMS); at += 1u)
        {
            KhwAnswered form = s_related[at];
            // a turn the set's form answers for already is that form, and enters nowhere
            if (khw_form_was_for(s_named, s_names, &form))
            {
                continue;
            }
            if (discover == 0)
            {
                khw_fields_queried(&form);
            }
            s_named[s_names] = form;
            s_names += 1u;
            found += 1u;
            char relation[64];
            khw_relation_named(&form, 1, relation, sizeof(relation));
            if (discover != 0)
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "    ");
                mmgr_line_put_columns(output_line, relation, 14u);
                mmgr_line_put(output_line, " ");
                mmgr_line_hex(output_line, form.low, 16u);
                mmgr_line_put(output_line, " ");
                mmgr_line_hex(output_line, form.high, 16u);
                mmgr_line_put(output_line, "  discovered, its turns retained for a cross-check");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            else
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "    ");
                mmgr_line_put_columns(output_line, relation, 14u);
                mmgr_line_put(output_line, " ");
                mmgr_line_hex(output_line, form.low, 16u);
                mmgr_line_put(output_line, " ");
                mmgr_line_hex(output_line, form.high, 16u);
                mmgr_line_put(output_line, "  ");
                mmgr_line_decimal(output_line, form.runs, 1u);
                mmgr_line_put(output_line, " runs, ");
                mmgr_line_decimal(output_line, form.survivors, 1u);
                mmgr_line_put(output_line, " surviving");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
        }
        first = last;
    }
    return found;
}

// The late pass. A whole code fills a register, loads into it, and reads it as data after the longest stall,
// with no barrier on the load. Each thread stores what it read. A read that gives the fill word came before the load
// was back, and the load is late

// The shape of a late question: the threads of a block, its blocks, and a case for each thread. A block is one warp,
// and each block of the eight starts on a multiprocessor with no load of the launch before it
#define KHW_LATE_THREADS 32u
#define KHW_LATE_BLOCKS 8u
#define KHW_LATE_CASES (KHW_LATE_THREADS * KHW_LATE_BLOCKS)

// the registers that a late question names, R0 to R11, as many as the codes of pairs past that the part answers. R0 and
// R1 take the load
#define KHW_LATE_REGISTERS 12u

// the word that R0 holds before the load. No address of the part has 1 as its low word
#define KHW_LATE_FILL 1u
#define KHW_LATE_FILL_TEXT "0x1"

// the texts of a late question, each a piece of its code: the head before the load, the load, and the tail after it
typedef enum
{
    KHW_LATE_HEAD,
    KHW_LATE_LOAD,
    KHW_LATE_TAIL,
    KHW_LATE_TEXTS
} KhwLateText;

// The forms of a late question around its load. R3 is the index of the thread over the launch. R0 holds the fill word
// before the load. R6 reads R0 as data right after the load, and R7 is 0. The store writes R6 and R7 to the record of
// the thread. The records start at the second parameter of the launch, 0x160 + 0x8, and each is sixteen bytes
static const KhwComposedForm s_late_forms[] = {
    {KHW_LATE_HEAD, "block_idx_x", {"R2"}, 1u},
    {KHW_LATE_HEAD, "block_dim_x", {"R3"}, 1u},
    {KHW_LATE_HEAD, "word_mul", {"R4", "R2", "R3"}, 3u},
    {KHW_LATE_HEAD, "thread_idx_x", {"R2"}, 1u},
    {KHW_LATE_HEAD, "word_add", {"R3", "R4", "R2"}, 3u},
    {KHW_LATE_HEAD, "word_set", {"R0", KHW_LATE_FILL_TEXT}, 2u},
    {KHW_LATE_TAIL, "word_add", {"R6", "R0", "RZ"}, 3u},
    {KHW_LATE_TAIL, "word_set", {"R7", "0x0"}, 2u},
    {KHW_LATE_TAIL, "parameter_load_word", {"R8", "0x8"}, 2u},
    {KHW_LATE_TAIL, "parameter_load_word", {"R9", "0xc"}, 2u},
    {KHW_LATE_TAIL, "word_set", {"R4", "0x10"}, 2u},
    {KHW_LATE_TAIL, "wide_mul_word_add", {"R10", "R3", "R4", "R8"}, 4u},
    {KHW_LATE_TAIL, "global_store_wide", {"R10", "0x0", "R6"}, 3u},
    {KHW_LATE_TAIL, "return", {NULL}, 0u},
};

#define KHW_LATE_FORMS (sizeof(s_late_forms) / sizeof(s_late_forms[0]))

// The loads that the pass asks, each a form of the ruleset with its arguments. Each writes R0 from the first parameter
// of the launch, an address, which no fill word equals
static const KhwComposedForm s_late_loads[] = {
    {KHW_LATE_LOAD, "parameter_load_wide", {"R0", "0x0"}, 2u},
};

#define KHW_LATE_LOADS (sizeof(s_late_loads) / sizeof(s_late_loads[0]))

// the code of each text as the vendor's writer assembled it, and its count of places
static unsigned char s_late_piece[KHW_LATE_TEXTS][KHW_COMPOSED_PLACES * KHW_INSTRUCTION];
static unsigned int s_late_places[KHW_LATE_TEXTS];

// the code of a late question: its three texts, each at its bound
static unsigned char s_late_code[KHW_LATE_TEXTS * KHW_COMPOSED_PLACES * KHW_INSTRUCTION];

// The operation of the load text `text`, its first word, into `operation` of `room` bytes. The result is 1, or 0 where
// the text has no word or the word passes the room
static int khw_late_operation(const char *text, char *operation, size_t room)
{
    const size_t space =
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t");
    const size_t word = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &text[space],
                                   .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t\r\n");
    if ((word == 0u) || (word >= room))
    {
        return 0;
    }
    VerbaLinea operation_line = mmgr_line_over(operation, room);
    mmgr_line_put_max(&operation_line, &text[space], word);
    const int fits = mmgr_line_ok(&operation_line);
    (void)mmgr_line_finish(&operation_line);
    return fits;
}

// 1 where the .ksc at `path` answers `operation` late: a row `run answers <late> late <operation> ...` whose answer is
// not 0
static int khw_late_answered(const char *path, const char *operation)
{
    static KscFile s_file;
    static KscRow s_row;
    char question[64];
    VerbaLinea question_line = mmgr_line_over(question, sizeof(question));
    mmgr_line_put(&question_line, "late ");
    mmgr_line_put(&question_line, operation);
    mmgr_line_ch(&question_line, ' ');
    if (!mmgr_line_ok(&question_line))
    {
        return 0;
    }
    (void)mmgr_line_finish(&question_line);
    int late = 0;
    ksc_read(&s_file, path);
    KfileLinesWalk walk = {0};
    for (unsigned int at = 0u; at < s_file.lines; at += 1u)
    {
        if (ksc_row_read(kfile_lines_line(&s_file, &walk, at), "run", &s_row) &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.answer, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "answers", .ci = EMBED_FALSE) &&
            EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = s_row.question, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = question, .ci = EMBED_FALSE))
        {
            late = (s_row.value != 0ULL) ? 1 : late;
        }
    }
    kfile_lines_walk_end(&walk);
    ksc_free(&s_file);
    return late;
}

// Each instruction of the load piece set to stall the longest and to set no write barrier. A reader after the load
// then waits on nothing, and the stall is the most that the scheduler gives it
static void khw_late_unbarred(void)
{
    const unsigned long long stall = 0xfULL << (SASS_STALL_FIRST - 64u);
    const unsigned long long barrier = 7ULL << (SASS_WRITE_BARRIER_FIRST - 64u);
    for (unsigned int place = 0u; place < s_late_places[KHW_LATE_LOAD]; place += 1u)
    {
        unsigned char *const word = &s_late_piece[KHW_LATE_LOAD][(place * KHW_INSTRUCTION) + 8u];
        unsigned long long high = 0ULL;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &high, .src = word, .bytes = sizeof(high));
        high = (high & ~(stall | barrier)) | ((unsigned long long)SASS_STALL_MAX_LEN << (SASS_STALL_FIRST - 64u)) |
               ((unsigned long long)SASS_BARRIER_NONE << (SASS_WRITE_BARRIER_FIRST - 64u));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = word, .src = &high, .bytes = sizeof(high));
    }
}

// The late question put for the operation `operation`: the head, the load and the tail, as one whole code. The count
// of reads that answered goes in `*reads`, and of those that gave the fill word in `*late`. The result is 1 where the
// part answered
static int khw_late_asked(const char *operation, unsigned int *late, unsigned int *reads)
{
    static RunQuestion s_late_question;
    static RunRows s_rows;
    unsigned int place = 0u;
    for (unsigned int text = 0u; text < KHW_LATE_TEXTS; text += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_late_code[place * KHW_INSTRUCTION], .src = s_late_piece[text],
                   .bytes = (size_t)s_late_places[text] * KHW_INSTRUCTION);
        place += s_late_places[text];
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_late_question, .bytes = sizeof(s_late_question), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_rows.word, .bytes = sizeof(s_rows.word[0]) * KHW_LATE_CASES, .val = 0);
    s_late_question.word = s_rows.word;
    s_late_question.answered = s_rows.answered;
    s_late_question.code = s_late_code;
    s_late_question.code_size = (unsigned long long)place * KHW_INSTRUCTION;
    s_late_question.registers = KHW_LATE_REGISTERS;
    // The code names up to R(KHW_LATE_REGISTERS - 1). The gate blocks it under rule 6 until the part answers the
    // reach, and its conference can admit it
    s_late_question.reach = KHW_LATE_REGISTERS;
    s_late_question.cases = KHW_LATE_CASES;
    s_late_question.place = RUN_PLACE_NONE;
    // The carrier reads the answer of the first launch, before the launch that it times. A timed question is never
    // answered from R
    s_late_question.launches = 1u;
    s_late_question.threads = KHW_LATE_THREADS;
    s_late_question.blocks = KHW_LATE_BLOCKS;
    s_query_count += 1ULL;
    unsigned long long before[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    run_channel_clocks(&before[0], &before[1], &before[2], &before[3]);
    const int answered = run_channel_put(&s_late_question);
    khw_round_printed(1u, before);
    *late = 0u;
    *reads = 0u;
    if (!answered)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  late: ");
        mmgr_line_put(output_line, operation);
        mmgr_line_put(output_line, " not answered: ");
        mmgr_line_put(output_line, s_late_question.refused);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0;
    }
    for (unsigned int item = 0u; item < KHW_LATE_CASES; item += 1u)
    {
        const unsigned int word = (unsigned int)(s_rows.answered[item] & 0xffffffffULL);
        *reads += 1u;
        *late += (word == KHW_LATE_FILL) ? 1u : 0u;
    }
    return 1;
}

// The row `row` put in the .ksc of the part at `path` in place of every row of the question `late <operation>`. The
// rows that the call lets go go in the .krf beside it, as khw_costs_queried records its own
static void khw_late_written(const char *path, const char *operation, const char *row)
{
    static KscFile s_file;
    char prefix[64];
    VerbaLinea prefix_line = mmgr_line_over(prefix, sizeof(prefix));
    mmgr_line_put(&prefix_line, "late ");
    mmgr_line_put(&prefix_line, operation);
    (void)mmgr_line_finish(&prefix_line);
    KfileLineTable removed = {0};
    const Who who = WHO_HERE;
    const char *const rows[1] = {row};
    const int written = ksc_read(&s_file, path) &&
                        ksc_rows_replaced_traced_by(&s_file, "run", prefix, rows, 1u, who, &removed) &&
                        ksc_write_by(&s_file, path, who);
    if (!written)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  khw_write: ");
        mmgr_line_put(output_line, path);
        mmgr_line_put(output_line, " could not be written through the run's writer");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    else if (removed.lines != 0u)
    {
        char krf[1200];
        krf_path_beside(path, krf, sizeof(krf));
        if (!krf_removed_by(krf, "ksc", "replaced", removed.line, removed.lines, who))
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  khw_write: ");
            mmgr_line_decimal(output_line, removed.lines, 1u);
            mmgr_line_put(output_line, " late rows let go from ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " could not be recorded in ");
            mmgr_line_put(output_line, krf);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    kfile_line_table_free(&removed);
    ksc_free(&s_file);
}

// The texts of the late question of the load `load` composed and assembled, with its operation in `operation` of
// `room` bytes. The result is 1, or 0 with the reason printed
static int khw_late_composed(const char *ruleset, size_t ruleset_size, const char *schema, size_t schema_size,
                             unsigned int load, char *operation, size_t room)
{
    static char s_texts[KHW_LATE_TEXTS][KHW_COMPOSED_TEXT_BYTES];
    static KhwComposedForm s_forms[KHW_LATE_FORMS + 1u];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_forms, .src = s_late_forms, .bytes = sizeof(s_late_forms));
    s_forms[KHW_LATE_FORMS] = s_late_loads[load];
    if (!khw_forms_composed(ruleset, ruleset_size, schema, schema_size, s_forms, (unsigned int)(KHW_LATE_FORMS + 1u),
                            s_texts, KHW_LATE_TEXTS) ||
        !khw_late_operation(s_texts[KHW_LATE_LOAD], operation, room))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  late: ");
        mmgr_line_put(output_line, s_late_loads[load].name);
        mmgr_line_put(output_line, " composes no late question from the ruleset, and nothing is asked of it");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0;
    }
    if (!khw_texts_assembled(s_texts, KHW_LATE_TEXTS, s_late_piece, s_late_places))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  late: the vendor's writer did not assemble the texts of ");
        mmgr_line_put(output_line, s_late_loads[load].name);
        mmgr_line_put(output_line, " (" ASSEMBLED_BLOB_REASON "), and nothing is asked of it");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0;
    }
    khw_late_unbarred();
    return 1;
}

// The late questions put, one for each load that the .ksc at `path` does not answer late yet. Each answered question
// is a row of that .ksc: `run answers <late> late <operation> <reads>`, each number in hex as every run row writes it.
// The result is the count of rows
static unsigned int khw_late_queried(const char *path, const char *krs_path, const char *schema_path)
{
    const unsigned char *ruleset = NULL;
    unsigned long long ruleset_size = 0ULL;
    const unsigned char *schema = NULL;
    unsigned long long schema_size = 0ULL;
    if (!qry_member_file_blob(krs_path, &ruleset, &ruleset_size) ||
        !qry_member_file_blob(schema_path, &schema, &schema_size))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  late: ");
        mmgr_line_put(output_line, krs_path);
        mmgr_line_put(output_line, " or ");
        mmgr_line_put(output_line, schema_path);
        mmgr_line_put(output_line, " did not read, and nothing is asked");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0u;
    }
    khw_plan_passed("late", (unsigned long long)KHW_LATE_LOADS);
    unsigned int rows = 0u;
    for (unsigned int load = 0u; load < KHW_LATE_LOADS; load += 1u)
    {
        char operation[SASS_MACHINE_TOKEN];
        unsigned int late = 0u;
        unsigned int reads = 0u;
        if (!khw_late_composed((const char *)ruleset, (size_t)ruleset_size, (const char *)schema, (size_t)schema_size,
                               load, operation, sizeof(operation)))
        {
            continue;
        }
        if (khw_late_answered(path, operation))
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  late: ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " answers ");
            mmgr_line_put(output_line, operation);
            mmgr_line_put(output_line, " late already, and it is not asked again");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
            continue;
        }
        if (!khw_late_asked(operation, &late, &reads))
        {
            continue;
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  late: ");
            mmgr_line_put(output_line, operation);
            mmgr_line_put(output_line, ", ");
            mmgr_line_decimal(output_line, late, 1u);
            mmgr_line_put(output_line, " of ");
            mmgr_line_decimal(output_line, reads, 1u);
            mmgr_line_put(output_line, " reads before the load was back");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        char row[128];
        VerbaLinea row_line = mmgr_line_over(row, sizeof(row));
        mmgr_line_put(&row_line, "run answers ");
        mmgr_line_hex(&row_line, late, 8u);
        mmgr_line_put(&row_line, " late ");
        mmgr_line_put(&row_line, operation);
        mmgr_line_ch(&row_line, ' ');
        mmgr_line_hex(&row_line, reads, 8u);
        (void)mmgr_line_finish(&row_line);
        khw_late_written(path, operation, row);
        rows += 1u;
    }
    return rows;
}

static int khw_late_run(const char *ksc_path, const char *krs_path, const char *schema_path)
{
    // The gate's file holds the kernel's places and every form of the machine file, as the stale pass puts them
    // (khw_stale_run). The writer assembles against it. After the questions, the working set goes back as the pass
    // read it
    const unsigned int working = s_names;
    unsigned int named = 0u;
    unsigned long long at = 0ULL;
    KhwAnswered kept;
    while ((s_names < KHW_FORMS) && khw_form_kept_next(&at, &kept))
    {
        if (khw_named_already(kept.low, kept.high))
        {
            continue;
        }
        s_named[s_names] = kept;
        s_names += 1u;
        named += 1u;
    }
    if (!khw_answers_written() || !khw_vendor_run("costs", KHW_FORMS_NAME))
    {
        s_names = working;
        run_channel_close();
        return 1;
    }
    const unsigned int rows = khw_late_queried(ksc_path, krs_path, schema_path);
    run_channel_close();
    s_names = working;
    if (!khw_answers_written() || !khw_vendor_run("final", KHW_FORMS_NAME))
    {
        return 1;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  late: ");
        mmgr_line_decimal(output_line, rows, 1u);
        mmgr_line_put(output_line, " question(s) answered, ");
        mmgr_line_decimal(output_line, named, 1u);
        mmgr_line_put(output_line, " form(s) of the machine file put in the gate's file, ");
        mmgr_line_decimal(output_line, s_query_count, 1u);
        mmgr_line_put(output_line, " queries; stored in ");
        mmgr_line_put(output_line, ksc_path);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 0;
}

// The reach pass. A whole code of the fewest registers sets one register to a word, and each thread stores
// that word. The pass declares a count of registers and walks the register of the word down from the count. The
// highest register that answers the word is the reach of the count. The pass asks each count below the least count
// that the part answered

// The shape of a reach question: one block of one warp, and a case for each thread
#define KHW_REACH_THREADS 32u
#define KHW_REACH_BLOCKS 1u
#define KHW_REACH_CASES (KHW_REACH_THREADS * KHW_REACH_BLOCKS)

// The word that each thread stores. No record of the part holds 5 before the launch
#define KHW_REACH_WORD 5ULL
#define KHW_REACH_WORD_TEXT "0x5"

// The highest register of the smallest code. R2 and R3 hold the address of the record, and R0 and R1 the stored pair.
// A code whose word goes in R(n) names R(n) for n past this register
#define KHW_REACH_LEAST 3u

// the one text of a reach question
#define KHW_REACH_TEXT 0u
#define KHW_REACH_TEXTS 1u

// The forms of a reach question before the word. R0 is the index of the thread. R2 and R3 take the address of the
// records from the second parameter of the launch, 0x160 + 0x8. Each record is sixteen bytes
static const KhwComposedForm s_reach_head[] = {
    {KHW_REACH_TEXT, "thread_idx_x", {"R0"}, 1u},
    {KHW_REACH_TEXT, "parameter_load_word", {"R2", "0x8"}, 2u},
    {KHW_REACH_TEXT, "parameter_load_word", {"R3", "0xc"}, 2u},
    {KHW_REACH_TEXT, "word_set", {"R1", "0x10"}, 2u},
    {KHW_REACH_TEXT, "wide_mul_word_add", {"R2", "R0", "R1", "R2"}, 4u},
};

// The forms after the word. R1 is 0, and the store writes R0 and R1 to the record of the thread
static const KhwComposedForm s_reach_tail[] = {
    {KHW_REACH_TEXT, "word_set", {"R1", "0x0"}, 2u},
    {KHW_REACH_TEXT, "global_store_wide", {"R2", "0x0", "R0"}, 3u},
    {KHW_REACH_TEXT, "return", {NULL}, 0u},
};

#define KHW_REACH_HEAD (sizeof(s_reach_head) / sizeof(s_reach_head[0]))
#define KHW_REACH_TAIL (sizeof(s_reach_tail) / sizeof(s_reach_tail[0]))
// the head, the two forms of the word, and the tail
#define KHW_REACH_FORMS (KHW_REACH_HEAD + 2u + KHW_REACH_TAIL)

// the code of the question as the vendor's writer assembled it, and its count of places
static unsigned char s_reach_piece[KHW_REACH_TEXTS][KHW_COMPOSED_PLACES * KHW_INSTRUCTION];
static unsigned int s_reach_places[KHW_REACH_TEXTS];

// The texts of the reach question whose word goes in R`named`, composed from the ruleset and assembled. Past
// KHW_REACH_LEAST, R`named` takes the word and R0 copies it. At KHW_REACH_LEAST, R0 takes the word. The result is 1,
// or 0 with the reason printed
static int khw_reach_composed(const char *ruleset, size_t ruleset_size, const char *schema, size_t schema_size,
                              unsigned int named)
{
    static char s_texts[KHW_REACH_TEXTS][KHW_COMPOSED_TEXT_BYTES];
    static KhwComposedForm s_forms[KHW_REACH_FORMS];
    static char s_register[16];
    VerbaLinea register_line = mmgr_line_over(s_register, sizeof(s_register));
    mmgr_line_ch(&register_line, 'R');
    mmgr_line_decimal(&register_line, named, 1u);
    (void)mmgr_line_finish(&register_line);
    unsigned int forms = 0u;
    for (unsigned int at = 0u; at < KHW_REACH_HEAD; at += 1u)
    {
        s_forms[forms] = s_reach_head[at];
        forms += 1u;
    }
    const KhwComposedForm word_set = {KHW_REACH_TEXT, "word_set", {s_register, KHW_REACH_WORD_TEXT}, 2u};
    const KhwComposedForm word_copy = {KHW_REACH_TEXT, "word_add", {"R0", s_register, "RZ"}, 3u};
    const KhwComposedForm word_least = {KHW_REACH_TEXT, "word_set", {"R0", KHW_REACH_WORD_TEXT}, 2u};
    if (named > KHW_REACH_LEAST)
    {
        s_forms[forms] = word_set;
        s_forms[forms + 1u] = word_copy;
        forms += 2u;
    }
    else
    {
        s_forms[forms] = word_least;
        forms += 1u;
    }
    for (unsigned int at = 0u; at < KHW_REACH_TAIL; at += 1u)
    {
        s_forms[forms] = s_reach_tail[at];
        forms += 1u;
    }
    if (!khw_forms_composed(ruleset, ruleset_size, schema, schema_size, s_forms, forms, s_texts, KHW_REACH_TEXTS))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  reach: the ruleset composes no reach question that names ");
        mmgr_line_put(output_line, s_register);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0;
    }
    if (!khw_texts_assembled(s_texts, KHW_REACH_TEXTS, s_reach_piece, s_reach_places))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  reach: the vendor's writer did not assemble the question that names ");
        mmgr_line_put(output_line, s_register);
        mmgr_line_put(output_line, " (" ASSEMBLED_BLOB_REASON ")");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0;
    }
    return 1;
}

// The reach question put as composed. It declares `count` registers, and its code names up to R`named`. The result is
// 1 where the part answered and every thread stored the word
static int khw_reach_asked(unsigned int count, unsigned int named)
{
    static RunQuestion s_reach_question;
    static RunRows s_rows;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_reach_question, .bytes = sizeof(s_reach_question), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_rows.word, .bytes = sizeof(s_rows.word[0]) * KHW_REACH_CASES, .val = 0);
    s_reach_question.word = s_rows.word;
    s_reach_question.answered = s_rows.answered;
    s_reach_question.code = s_reach_piece[KHW_REACH_TEXT];
    s_reach_question.code_size = (unsigned long long)s_reach_places[KHW_REACH_TEXT] * KHW_INSTRUCTION;
    s_reach_question.registers = count;
    // The question asks the reach of a code that names up to R(named). The gate blocks it under rule 6 until the part
    // answers the reach at its count, and its conference can admit it
    s_reach_question.reach = named + 1u;
    s_reach_question.cases = KHW_REACH_CASES;
    s_reach_question.place = RUN_PLACE_NONE;
    s_reach_question.launches = 1u;
    s_reach_question.threads = KHW_REACH_THREADS;
    s_reach_question.blocks = KHW_REACH_BLOCKS;
    s_query_count += 1ULL;
    unsigned long long before[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    run_channel_clocks(&before[0], &before[1], &before[2], &before[3]);
    const int answered = run_channel_put(&s_reach_question);
    khw_round_printed(1u, before);
    unsigned int stored = 0u;
    for (unsigned int item = 0u; answered && (item < KHW_REACH_CASES); item += 1u)
    {
        stored += (s_rows.answered[item] == KHW_REACH_WORD) ? 1u : 0u;
    }
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  reach: declaring ");
    mmgr_line_decimal(output_line, count, 1u);
    mmgr_line_put(output_line, ", naming R");
    mmgr_line_decimal(output_line, named, 1u);
    mmgr_line_put(output_line, ": ");
    if (answered)
    {
        mmgr_line_decimal(output_line, stored, 1u);
        mmgr_line_put(output_line, " of ");
        mmgr_line_decimal(output_line, KHW_REACH_CASES, 1u);
        mmgr_line_put(output_line, " threads stored the word");
    }
    else
    {
        mmgr_line_put(output_line, "not answered: ");
        mmgr_line_put(output_line, s_reach_question.refused);
    }
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
    return answered && (stored == KHW_REACH_CASES);
}

// The row `row` put in the .ksc of the part at `path` in place of every row of the question `question`. The rows that
// the call lets go go in the .krf beside it, as khw_branch_written records its own
static void khw_reach_written(const char *path, const char *question, const char *row)
{
    static KscFile s_file;
    KfileLineTable removed = {0};
    const Who who = WHO_HERE;
    const char *const rows[1] = {row};
    const int written = ksc_read(&s_file, path) &&
                        ksc_rows_replaced_traced_by(&s_file, "run", question, rows, 1u, who, &removed) &&
                        ksc_write_by(&s_file, path, who);
    if (!written)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  khw_write: ");
        mmgr_line_put(output_line, path);
        mmgr_line_put(output_line, " could not be written through the run's writer");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    else if (removed.lines != 0u)
    {
        char krf[1200];
        krf_path_beside(path, krf, sizeof(krf));
        if (!krf_removed_by(krf, "ksc", "replaced", removed.line, removed.lines, who))
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  khw_write: ");
            mmgr_line_decimal(output_line, removed.lines, 1u);
            mmgr_line_put(output_line, " reach rows let go from ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " could not be recorded in ");
            mmgr_line_put(output_line, krf);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    kfile_line_table_free(&removed);
    ksc_free(&s_file);
}

// The reach questions put at each count below `below`, from one past KHW_REACH_LEAST. At each count the register of
// the word walks down from one less than the count to KHW_REACH_LEAST. The first register that every thread answers
// is the highest that the count reaches. Each answered count is a row of the .ksc at `path`:
// `run answers <past> register past <count>`, the past in hex and the count in decimal, as pairs past writes it. The
// result is the count of rows
static unsigned int khw_reach_queried(const char *path, const char *krs_path, const char *schema_path,
                                      unsigned int below)
{
    const unsigned char *ruleset = NULL;
    unsigned long long ruleset_size = 0ULL;
    const unsigned char *schema = NULL;
    unsigned long long schema_size = 0ULL;
    if (!qry_member_file_blob(krs_path, &ruleset, &ruleset_size) ||
        !qry_member_file_blob(schema_path, &schema, &schema_size))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  reach: ");
        mmgr_line_put(output_line, krs_path);
        mmgr_line_put(output_line, " or ");
        mmgr_line_put(output_line, schema_path);
        mmgr_line_put(output_line, " did not read, and nothing is asked");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0u;
    }
    // each count asks at max one question for each register from KHW_REACH_LEAST to one less than the count
    unsigned long long planned = 0ULL;
    for (unsigned int count = KHW_REACH_LEAST + 1u; count < below; count += 1u)
    {
        planned += (unsigned long long)(count - KHW_REACH_LEAST);
    }
    khw_plan_passed("reach", planned);
    unsigned int rows = 0u;
    for (unsigned int count = KHW_REACH_LEAST + 1u; count < below; count += 1u)
    {
        unsigned int reached = 0u;
        for (unsigned int named = count - 1u; (reached == 0u) && (named >= KHW_REACH_LEAST); named -= 1u)
        {
            reached = (khw_reach_composed((const char *)ruleset, (size_t)ruleset_size, (const char *)schema,
                                          (size_t)schema_size, named) &&
                       khw_reach_asked(count, named))
                          ? named
                          : 0u;
        }
        if (reached == 0u)
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  reach: declaring ");
            mmgr_line_decimal(output_line, count, 1u);
            mmgr_line_put(output_line, ", no code of the pass answers, and the count keeps no answer");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
            continue;
        }
        char question[64];
        VerbaLinea question_line = mmgr_line_over(question, sizeof(question));
        mmgr_line_put(&question_line, "register past ");
        mmgr_line_decimal(&question_line, count, 1u);
        (void)mmgr_line_finish(&question_line);
        char row[128];
        VerbaLinea row_line = mmgr_line_over(row, sizeof(row));
        mmgr_line_put(&row_line, "run answers ");
        mmgr_line_hex(&row_line, count - reached, 8u);
        mmgr_line_ch(&row_line, ' ');
        mmgr_line_put(&row_line, question);
        (void)mmgr_line_finish(&row_line);
        khw_reach_written(path, question, row);
        rows += 1u;
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  reach: declaring ");
        mmgr_line_decimal(output_line, count, 1u);
        mmgr_line_put(output_line, " reaches R");
        mmgr_line_decimal(output_line, reached, 1u);
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal(output_line, count - reached, 1u);
        mmgr_line_put(output_line, " past");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return rows;
}

static int khw_reach_run(const char *ksc_path, const char *krs_path, const char *schema_path)
{
    // The least count that the part answered, as the channel read the .ksc. The pass asks each count below it. Where
    // the part answered no count, pairs past asks them first
    const unsigned int below = run_channel_registers_reaching(0u);
    if (below == 0u)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  reach: ");
        mmgr_line_put(output_line, ksc_path);
        mmgr_line_put(output_line, " answers no count of registers, and pairs past asks them first");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        run_channel_close();
        return 1;
    }
    // The gate's file holds the kernel's places and every form of the machine file, as the branch pass puts them
    // (khw_branch_run). The writer assembles against it. After the questions, the working set goes back as the pass
    // read it
    const unsigned int working = s_names;
    unsigned int named = 0u;
    unsigned long long at = 0ULL;
    KhwAnswered kept;
    while ((s_names < KHW_FORMS) && khw_form_kept_next(&at, &kept))
    {
        if (khw_named_already(kept.low, kept.high))
        {
            continue;
        }
        s_named[s_names] = kept;
        s_names += 1u;
        named += 1u;
    }
    if (!khw_answers_written() || !khw_vendor_run("costs", KHW_FORMS_NAME))
    {
        s_names = working;
        run_channel_close();
        return 1;
    }
    const unsigned int rows = khw_reach_queried(ksc_path, krs_path, schema_path, below);
    run_channel_close();
    s_names = working;
    if (!khw_answers_written() || !khw_vendor_run("final", KHW_FORMS_NAME))
    {
        return 1;
    }
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  reach: ");
    mmgr_line_decimal(output_line, rows, 1u);
    mmgr_line_put(output_line, " count(s) below ");
    mmgr_line_decimal(output_line, below, 1u);
    mmgr_line_put(output_line, " answered, ");
    mmgr_line_decimal(output_line, named, 1u);
    mmgr_line_put(output_line, " form(s) of the machine file put in the gate's file, ");
    mmgr_line_decimal(output_line, s_query_count, 1u);
    mmgr_line_put(output_line, " queries; stored in ");
    mmgr_line_put(output_line, ksc_path);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
    return 0;
}

// The stale pass. Two blocks write a word each to the shared region and read the word of the other block. The
// pass counts the reads that come back before the other block wrote its word, through each load, over a delay. A
// question of two reads reads the word before the delay and after it. A question of one read reads it after the delay
// alone. The pass counts the stale reads of each block

// the shape of a stale question: the threads of a block, its two blocks and a case for each thread. Then the bytes of
// the shared region, a word of eight bytes for each block
#define KHW_STALE_THREADS 32u
#define KHW_STALE_BLOCKS 2u
#define KHW_STALE_CASES (KHW_STALE_THREADS * KHW_STALE_BLOCKS)
#define KHW_STALE_SHARED 16u

// the most counts of links that the pass puts
#define KHW_STALE_COUNTS 16u

// the questions at each count of links: each of the two loads with one read and with two reads
#define KHW_STALE_ASKS 4u

// The last count of links that the pass reaches by steps of 1. The part answers stale at 2 links and fresh at 4. Thus
// the pass asks each count up to 4, and doubles the count after it
#define KHW_STALE_STEPS 4u

// the two loads, by the names of their forms in the ruleset
static const char *const s_stale_load[2] = {"global_load_word", "global_load_constant_word"};

// the code of each text as the vendor's writer assembled it, and its count of places
static unsigned char s_stale_piece[KHW_STALE_TEXTS][KHW_COMPOSED_PLACES * KHW_INSTRUCTION];
static unsigned int s_stale_places[KHW_STALE_TEXTS];

// the code of a stale question, at the bound of the code of a costs question
static unsigned char s_stale_code[(KHW_PLACES + KHW_COST_COPIES) * KHW_INSTRUCTION];

// The registers that a stale question declares. The code names up to R(KHW_STALE_REGISTERS - 1). At each count that it
// declares, a container reaches `register past <count>` registers less than that count, as the part answers (ksc.h).
// The pass reads that answer from the .ksc before its questions
static unsigned int s_stale_registers;

// the code of the text `text` put at the place `place` of the stale code. The result is the place after it
static unsigned int khw_stale_put(unsigned int place, unsigned int text)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_stale_code[place * KHW_INSTRUCTION], .src = s_stale_piece[text],
               .bytes = (size_t)s_stale_places[text] * KHW_INSTRUCTION);
    return place + s_stale_places[text];
}

// The places from the probe on that a stale question of `links` links composes. `twice` is 1 where it reads the word
// before the delay too
static unsigned int khw_stale_composed(unsigned int links, unsigned int twice)
{
    return s_stale_places[KHW_STALE_HEAD] + (twice * s_stale_places[KHW_STALE_FIRST]) +
           s_stale_places[KHW_STALE_START] + (links * s_stale_places[KHW_STALE_LINK]) +
           s_stale_places[KHW_STALE_SECOND];
}

// A stale question put: the head, the first read through the load `load` where `twice` is 1, the start, `links` links
// and the second read through the same load. The kernel's places come before the probe and after it. The count of
// reads that answered goes in `*reads`. Those that read the fill word go in `stale`, a count for each block. Those
// that read neither word go in `*other`. The result is 1 where the part answered
static int khw_stale_asked(unsigned int load, unsigned int links, unsigned int twice,
                           unsigned int stale[KHW_STALE_BLOCKS], unsigned int *reads, unsigned int *other)
{
    static RunQuestion s_stale_question;
    static RunRows s_rows;
    const unsigned int after = s_kernel_places - s_probe_place - 1u;
    const unsigned int first = (load == 0u) ? (unsigned int)KHW_STALE_FIRST : (unsigned int)KHW_STALE_FIRST_CONSTANT;
    const unsigned int second = (load == 0u) ? (unsigned int)KHW_STALE_SECOND : (unsigned int)KHW_STALE_SECOND_CONSTANT;
    khw_kernel_put(s_stale_code);
    unsigned int place = khw_stale_put(s_probe_place, KHW_STALE_HEAD);
    if (twice != 0u)
    {
        place = khw_stale_put(place, first);
    }
    place = khw_stale_put(place, KHW_STALE_START);
    for (unsigned int link = 0u; link < links; link += 1u)
    {
        place = khw_stale_put(place, KHW_STALE_LINK);
    }
    place = khw_stale_put(place, second);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_stale_code[place * KHW_INSTRUCTION],
               .src = &s_kernel_text[(s_probe_place + 1u) * KHW_INSTRUCTION], .bytes = (size_t)after * KHW_INSTRUCTION);
    place += after;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_stale_question, .bytes = sizeof(s_stale_question), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_rows.word, .bytes = sizeof(s_rows.word[0]) * KHW_STALE_CASES, .val = 0);
    s_stale_question.word = s_rows.word;
    s_stale_question.answered = s_rows.answered;
    s_stale_question.code = s_stale_code;
    s_stale_question.code_size = (unsigned long long)place * KHW_INSTRUCTION;
    s_stale_question.registers = (s_registers > s_stale_registers) ? s_registers : s_stale_registers;
    s_stale_question.cases = KHW_STALE_CASES;
    s_stale_question.place = s_probe_place;
    s_stale_question.launches = 1u;
    s_stale_question.threads = KHW_STALE_THREADS;
    s_stale_question.blocks = KHW_STALE_BLOCKS;
    s_stale_question.shared_bytes = KHW_STALE_SHARED;
    s_stale_question.composed_places = khw_stale_composed(links, twice);
    s_query_count += 1ULL;
    unsigned long long before[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    run_channel_clocks(&before[0], &before[1], &before[2], &before[3]);
    const int answered = run_channel_put(&s_stale_question);
    khw_round_printed(1u, before);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = stale, .bytes = sizeof(stale[0]) * KHW_STALE_BLOCKS, .val = 0);
    *reads = 0u;
    *other = 0u;
    if (!answered)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  stale: ");
        mmgr_line_put(output_line, s_stale_load[load]);
        mmgr_line_put(output_line, " over ");
        mmgr_line_decimal(output_line, links, 1u);
        mmgr_line_put(output_line, " links, ");
        mmgr_line_decimal(output_line, twice + 1u, 1u);
        mmgr_line_put(output_line, " read(s), not answered: ");
        mmgr_line_put(output_line, s_stale_question.refused);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0;
    }
    // block b reads the word b + 1 of the other block: block 0 reads 2, and block 1 reads 1
    for (unsigned int item = 0u; item < KHW_STALE_CASES; item += 1u)
    {
        const unsigned int word = (unsigned int)(s_rows.answered[item] & 0xffffffffULL);
        const unsigned int block = item / KHW_STALE_THREADS;
        const unsigned int wanted = KHW_STALE_BLOCKS - block;
        *reads += 1u;
        stale[block] += (word == RUN_UNWRITTEN_WORD) ? 1u : 0u;
        *other += ((word != RUN_UNWRITTEN_WORD) && (word != wanted)) ? 1u : 0u;
    }
    return 1;
}

// The rows `rows`, `count` of them, put in the .ksc of the part at `path` in place of every stale row that it kept.
// The rows that the call lets go go in the .krf beside it, as khw_costs_queried records its own
static void khw_stale_written(const char *path, const char *const *rows, unsigned int count)
{
    static KscFile s_file;
    KfileLineTable removed = {0};
    const Who who = WHO_HERE;
    const int written = (count != 0u) && ksc_read(&s_file, path) &&
                        ksc_rows_replaced_traced_by(&s_file, "run", "stale", rows, count, who, &removed) &&
                        ksc_write_by(&s_file, path, who);
    if ((count != 0u) && !written)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  khw_write: ");
        mmgr_line_put(output_line, path);
        mmgr_line_put(output_line, " could not be written through the run's writer");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    else if (removed.lines != 0u)
    {
        char krf[1200];
        krf_path_beside(path, krf, sizeof(krf));
        if (!krf_removed_by(krf, "ksc", "replaced", removed.line, removed.lines, who))
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  khw_write: ");
            mmgr_line_decimal(output_line, removed.lines, 1u);
            mmgr_line_put(output_line, " stale rows let go from ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " could not be recorded in ");
            mmgr_line_put(output_line, krf);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    kfile_line_table_free(&removed);
    ksc_free(&s_file);
}

// The stale questions put. The counts of links go up by 1 from 0 to KHW_STALE_STEPS. Each count after that doubles the
// count before it. The last count is the most that fits in the code of a question of two reads. The pass stops after a
// count where no question reads a stale word.
//
// Each answered question is a row of the .ksc at `path`: `run answers <stale> stale <load> <links> <reads> <first>
// <stale 0> <stale 1>`. Its numbers are in hex, as in every run row. The result is the count of rows
static unsigned int khw_stale_queried(const char *path, const char *krs_path, const char *schema_path)
{
    static char s_texts[KHW_STALE_TEXTS][KHW_COMPOSED_TEXT_BYTES];
    static char s_rows[KHW_STALE_COUNTS * KHW_STALE_ASKS][128];
    static const char *s_row[KHW_STALE_COUNTS * KHW_STALE_ASKS];
    const unsigned char *ruleset = NULL;
    unsigned long long ruleset_size = 0ULL;
    const unsigned char *schema = NULL;
    unsigned long long schema_size = 0ULL;
    if (!qry_member_file_blob(krs_path, &ruleset, &ruleset_size) ||
        !qry_member_file_blob(schema_path, &schema, &schema_size) ||
        !khw_stale_texts((const char *)ruleset, (size_t)ruleset_size, (const char *)schema, (size_t)schema_size,
                         s_texts))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  stale: ");
        mmgr_line_put(output_line, krs_path);
        mmgr_line_put(output_line, " with the fixed registers of ");
        mmgr_line_put(output_line, schema_path);
        mmgr_line_put(output_line, " composes no stale question, and nothing is asked");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0u;
    }
    if (!khw_texts_assembled(s_texts, KHW_STALE_TEXTS, s_stale_piece, s_stale_places))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  stale: the vendor's writer did not assemble the texts (" ASSEMBLED_BLOB_REASON
                                   "), and nothing is asked");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0u;
    }
    // The question declares the least count that the part answered and whose code reaches R(KHW_STALE_REGISTERS - 1).
    // Where no answered count reaches it, the question declares only the registers that it names, and the gate holds
    // it (rule 6)
    const unsigned int reaching = run_channel_registers_reaching(KHW_STALE_REGISTERS - 1u);
    s_stale_registers = (reaching != 0u) ? reaching : KHW_STALE_REGISTERS;
    // the counts of links, each one whose question fits the code
    const unsigned int after = s_kernel_places - s_probe_place - 1u;
    unsigned int links[KHW_STALE_COUNTS];
    unsigned int counts = 0u;
    for (unsigned int count = 0u;
         (counts < KHW_STALE_COUNTS) &&
         ((s_probe_place + khw_stale_composed(count, 1u) + after) <= (KHW_PLACES + KHW_COST_COPIES));
         count = (count < KHW_STALE_STEPS) ? (count + 1u) : (count * 2u))
    {
        links[counts] = count;
        counts += 1u;
    }
    khw_plan_passed("stale", (unsigned long long)counts * KHW_STALE_ASKS);
    unsigned int rows = 0u;
    int fresh = 0;
    for (unsigned int each = 0u; (each < counts) && !fresh; each += 1u)
    {
        unsigned int answered = 0u;
        unsigned int stale_reads = 0u;
        for (unsigned int ask = 0u; ask < KHW_STALE_ASKS; ask += 1u)
        {
            // each load asked with one read, then with two
            const unsigned int load = ask / 2u;
            const unsigned int twice = ask % 2u;
            unsigned int stale[KHW_STALE_BLOCKS];
            unsigned int reads = 0u;
            unsigned int other = 0u;
            if (!khw_stale_asked(load, links[each], twice, stale, &reads, &other))
            {
                continue;
            }
            const unsigned int stale_all = stale[0] + stale[1];
            answered += 1u;
            stale_reads += stale_all;
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  stale: ");
                mmgr_line_put(output_line, s_stale_load[load]);
                mmgr_line_put(output_line, " over ");
                mmgr_line_decimal(output_line, links[each], 1u);
                mmgr_line_put(output_line, " links, ");
                mmgr_line_decimal(output_line, twice + 1u, 1u);
                mmgr_line_put(output_line, " read(s), ");
                mmgr_line_decimal(output_line, stale_all, 1u);
                mmgr_line_put(output_line, " of ");
                mmgr_line_decimal(output_line, reads, 1u);
                mmgr_line_put(output_line, " reads stale (block 0 ");
                mmgr_line_decimal(output_line, stale[0], 1u);
                mmgr_line_put(output_line, ", block 1 ");
                mmgr_line_decimal(output_line, stale[1], 1u);
                mmgr_line_put(output_line, "), ");
                mmgr_line_decimal(output_line, other, 1u);
                mmgr_line_put(output_line, " of neither word");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            VerbaLinea row = mmgr_line_over(s_rows[rows], sizeof(s_rows[rows]));
            mmgr_line_put(&row, "run answers ");
            mmgr_line_hex(&row, stale_all, 8u);
            mmgr_line_put(&row, " stale ");
            mmgr_line_put(&row, s_stale_load[load]);
            mmgr_line_ch(&row, ' ');
            mmgr_line_hex(&row, links[each], 8u);
            mmgr_line_ch(&row, ' ');
            mmgr_line_hex(&row, reads, 8u);
            mmgr_line_ch(&row, ' ');
            mmgr_line_hex(&row, twice, 8u);
            mmgr_line_ch(&row, ' ');
            mmgr_line_hex(&row, stale[0], 8u);
            mmgr_line_ch(&row, ' ');
            mmgr_line_hex(&row, stale[1], 8u);
            (void)mmgr_line_finish(&row);
            s_row[rows] = s_rows[rows];
            rows += 1u;
        }
        fresh = (answered == KHW_STALE_ASKS) && (stale_reads == 0u);
    }
    khw_stale_written(path, s_row, rows);
    return rows;
}

// the forms of the machine file that the pass keeps, put in the working set where it does not hold them. The gate's
// file then holds every form that a stale question names. The result is the count put in
static unsigned int khw_stale_forms_named(void)
{
    unsigned int named = 0u;
    unsigned long long at = 0ULL;
    KhwAnswered kept;
    while ((s_names < KHW_FORMS) && khw_form_kept_next(&at, &kept))
    {
        if (khw_named_already(kept.low, kept.high))
        {
            continue;
        }
        s_named[s_names] = kept;
        s_names += 1u;
        named += 1u;
    }
    return named;
}

static int khw_stale_run(const char *ksc_path, const char *krs_path, const char *schema_path)
{
    // The gate's file holds the kernel's places and every form of the machine file, and the writer assembles against
    // it. After the questions, the working set goes back as the pass read it. The writer then arranges the machine
    // file from it, as the costs pass leaves it
    const unsigned int working = s_names;
    const unsigned int named = khw_stale_forms_named();
    if (!khw_answers_written() || !khw_vendor_run("costs", KHW_FORMS_NAME))
    {
        s_names = working;
        run_channel_close();
        return 1;
    }
    const unsigned int rows = khw_stale_queried(ksc_path, krs_path, schema_path);
    run_channel_close();
    s_names = working;
    if (!khw_answers_written() || !khw_vendor_run("final", KHW_FORMS_NAME))
    {
        return 1;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  stale: ");
        mmgr_line_decimal(output_line, rows, 1u);
        mmgr_line_put(output_line, " question(s) answered, ");
        mmgr_line_decimal(output_line, named, 1u);
        mmgr_line_put(output_line, " form(s) of the machine file put in the gate's file, ");
        mmgr_line_decimal(output_line, s_query_count, 1u);
        mmgr_line_put(output_line, " queries; stored in ");
        mmgr_line_put(output_line, ksc_path);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 0;
}

// The forms: a form of the machine file's text listed, the vendor's run, and the forms read

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
static inline int forms_text_order(const char *left, const char *right, size_t cap)
{
    const size_t left_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = left, .cap = cap);
    const size_t right_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = right, .cap = cap);
    const size_t shorter = (left_length < right_length) ? left_length : right_length;
    const size_t reach = (shorter < cap) ? (shorter + 1u) : cap;
    const size_t differs =
        EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = left, .cap = reach, .other = right, .ci = EMBED_FALSE);
    if (differs >= reach)
    {
        return 0;
    }
    // a byte of a text read as unsigned, and its order as a signed count
    return (int)(unsigned char)left[differs] - (int)(unsigned char)right[differs];
}

// the opening of a form line at `*at`, `<operation> <types> 0x<low> 0x<high>`, into its parts, each into its room.
// `*at` moves past it. The result is 1, or 0 where the text does not open so
static int khw_form_line_read(const char **at, char *operation, size_t operation_room, char *types, size_t types_room,
                              unsigned long long *low, unsigned long long *high)
{
    return line_word(at, operation, operation_room) && line_word(at, types, types_room) && line_number(at, 1, low) &&
           line_number(at, 1, high);
}

// 1 where the text of the machine file, `size` bytes at `bytes`, names the encoding `low` and `high` as one of its
// forms. That is a line `form <operation> <types> 0x<low> 0x<high> ...`. These are the forms that write a word of the
// web, and that the rank of it is among
static int khw_form_listed(const unsigned char *bytes, unsigned long long size, unsigned long long low,
                           unsigned long long high)
{
    unsigned long long at = 0ULL;
    char line[512];
    while (line_read(bytes, size, &at, line, sizeof(line)))
    {
        char operation[64];
        char types[256];
        unsigned long long listed_low = 0ULL;
        unsigned long long listed_high = 0ULL;
        const char *opening = line + 5;
        if ((EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "form ", .ci = EMBED_FALSE)) &&
            khw_form_line_read(&opening, operation, sizeof(operation), types, sizeof(types), &listed_low,
                               &listed_high) &&
            (listed_low == low) && (listed_high == high))
        {
            return 1;
        }
    }
    return 0;
}

// 1 where the printed operand at place `operand` of the types `<type><mark>,...` at `types` is of the type `type`
static int forms_operand_typed(const char *types, unsigned int operand, const char *type)
{
    const char *at = types;
    for (unsigned int place = 0u; (place < operand) && (*at != '\0'); place += 1u)
    {
        at += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ",");
        at += (*at == ',') ? 1 : 0;
    }
    return (*at != '\0') && EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                       .other = type, .ci = EMBED_FALSE);
}

// 1 where the printed operand at place `operand` of the types at `types` is a predicate
static int forms_operand_predicate(const char *types, unsigned int operand)
{
    return forms_operand_typed(types, operand, "predicate");
}

// The runs `<operand>:<first>-<last>:<place>;...` at `text`, each into `operand`, `first`, `last`, `place` and `tied`.
// Each has room for KHW_RUNS. The place - is KHW_PLACE_NONE. The place ! is a tied run, with KHW_PLACE_NONE and
// `tied` 1. The return is the count, or 0 where a run does not read
static unsigned int forms_runs_read(const char *text, unsigned int *operand, unsigned int *first, unsigned int *last,
                                    unsigned int *place, unsigned int *tied)
{
    unsigned int runs = 0u;
    const char *at = text;
    while (*at != '\0')
    {
        const char *walk = at;
        int whole = (runs < KHW_RUNS) && line_unsigned(&walk, &operand[runs]) && (*walk == ':');
        walk += whole ? 1 : 0;
        whole = whole && line_unsigned(&walk, &first[runs]) && (*walk == '-');
        walk += whole ? 1 : 0;
        whole = whole && line_unsigned(&walk, &last[runs]) && (*walk == ':');
        walk += whole ? 1 : 0;
        place[runs] = KHW_PLACE_NONE;
        tied[runs] = (whole && (*walk == '!')) ? 1u : 0u;
        whole = whole && ((*walk == '-') || (*walk == '!') || line_unsigned(&walk, &place[runs]));
        if (!whole)
        {
            return 0;
        }
        runs += 1u;
        const size_t length =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ";");
        at += length + ((at[length] == ';') ? 1u : 0u);
    }
    return runs;
}

// The bits `first` to `last` of the instruction, `low` and then `high`, take the same bits of `from_low` and
// `from_high`. Each bit is a step of the copy, because a run can go from the low word into the high word
static void forms_bits_taken(unsigned long long *low, unsigned long long *high, unsigned long long from_low,
                             unsigned long long from_high, unsigned int first, unsigned int last)
{
    for (unsigned int bit = first; (bit <= last) && (bit < 128u); bit += 1u)
    {
        unsigned long long *const word = (bit < 64u) ? low : high;
        const unsigned long long from = (bit < 64u) ? from_low : from_high;
        const unsigned long long bit_mask = 1ULL << (bit & 63u);
        *word = (*word & ~bit_mask) | (from & bit_mask);
    }
}

// the bit `bit` of the instruction `low` and then `high`
static unsigned int forms_bit_read(unsigned long long low, unsigned long long high, unsigned int bit)
{
    return (unsigned int)((((bit < 64u) ? low : high) >> (bit & 63u)) & 1ULL);
}

// The seed `low` and `high` of a guarded read, with the predicates of a form of the machine file. The machine file is
// `size` bytes at `bytes`. The key is the first `key_bits` bits of the instruction, fewer than 64. The form is the
// first with the operation key of the seed whose runs tie a bit to the predicate that it combines. Where no such form
// has the key, the form is the first with the key.
//
// The form writes a predicate at the place of the answer. That place is the last place of its runs. The form also
// combines a predicate that has no place. A tied run is no predicate run.
//
// P0 goes into each predicate run at the place of the answer. The bits of the form go into the combined predicate.
// Where a tied run is the bit past the combined predicate, that bit takes the bit of the form. The call turns it once
// for each other tied run where the seed and the form differ. Thus the combined predicate leaves the comparison as it
// is, under the operation of the seed.
//
// Each other bit stays as the seed has it, because another run can turn the comparison. A predicate run with no place
// that is not the combined predicate is such a run. The place of the not bit goes into `not_place`, or KHW_NOT_NONE
// where the form has none. The result is 1, or 0 where no form has the key, and the seed stays as it was
int khw_predicates_listed(const unsigned char *bytes, unsigned long long size, unsigned int key_bits,
                          unsigned long long *low, unsigned long long *high, unsigned int *not_place)
{
    const unsigned long long key = (1ULL << key_bits) - 1ULL;
    *not_place = KHW_NOT_NONE;
    for (unsigned int pass = 0u; pass < 2u; pass += 1u)
    {
        // the first pass takes only a form with a tied bit, and the second takes any form
        const unsigned int want_tied = 1u - pass;
        unsigned long long at = 0ULL;
        char line[512];
        while (line_read(bytes, size, &at, line, sizeof(line)))
        {
            char operation[64];
            char types[256];
            char runs[KHW_RUNS * 16u];
            unsigned long long listed_low = 0ULL;
            unsigned long long listed_high = 0ULL;
            const char *opening = line + 5;
            if (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "form ", .ci = EMBED_FALSE) ||
                !khw_form_line_read(&opening, operation, sizeof(operation), types, sizeof(types), &listed_low,
                                    &listed_high) ||
                (((listed_low ^ *low) & key) != 0ULL) || !line_word(&opening, runs, sizeof(runs)))
            {
                continue;
            }
            unsigned int operand[KHW_RUNS];
            unsigned int first[KHW_RUNS];
            unsigned int last[KHW_RUNS];
            unsigned int place[KHW_RUNS];
            unsigned int tied[KHW_RUNS];
            const unsigned int count = forms_runs_read(runs, operand, first, last, place, tied);
            unsigned int answer = 0u;
            for (unsigned int run = 0u; run < count; run += 1u)
            {
                answer = ((place[run] != KHW_PLACE_NONE) && (place[run] > answer)) ? place[run] : answer;
            }
            // The combined predicate is the first predicate run with no place that a tied run follows. That tied run is
            // the not bit. Where no tied run follows such a run, the combined predicate is the first of them
            int written = 0;
            unsigned int combined = count;
            unsigned int not_run = count;
            for (unsigned int run = 0u; run < count; run += 1u)
            {
                const int predicate = forms_operand_predicate(types, operand[run]) && (tied[run] == 0u);
                written = written || (predicate && (place[run] == answer));
                combined = (predicate && (place[run] == KHW_PLACE_NONE) && (combined == count)) ? run : combined;
                for (unsigned int next = 0u;
                     predicate && (place[run] == KHW_PLACE_NONE) && (not_run == count) && (next < count); next += 1u)
                {
                    const int follows = (tied[next] != 0u) && (first[next] == (last[run] + 1u));
                    not_run = follows ? next : not_run;
                    combined = follows ? run : combined;
                }
            }
            if (!written || (combined == count) || ((want_tied != 0u) && (not_run == count)))
            {
                continue;
            }
            // the not bit: the form's, turned once for each other tied bit where the seed and the form differ
            unsigned int not_bit = (not_run != count) ? forms_bit_read(listed_low, listed_high, first[not_run]) : 0u;
            for (unsigned int run = 0u; (not_run != count) && (run < count); run += 1u)
            {
                not_bit ^= ((tied[run] != 0u) && (run != not_run))
                               ? (forms_bit_read(*low, *high, first[run]) ^
                                  forms_bit_read(listed_low, listed_high, first[run]))
                               : 0u;
            }
            for (unsigned int run = 0u; run < count; run += 1u)
            {
                const int predicate = forms_operand_predicate(types, operand[run]) && (tied[run] == 0u);
                if (predicate && (place[run] == answer))
                {
                    forms_bits_taken(low, high, 0ULL, 0ULL, first[run], last[run]);
                }
                else if (predicate && (run == combined))
                {
                    forms_bits_taken(low, high, listed_low, listed_high, first[run], last[run]);
                }
            }
            if (not_run != count)
            {
                const unsigned long long set = (not_bit != 0u) ? ~0ULL : 0ULL;
                forms_bits_taken(low, high, set, set, first[not_run], first[not_run]);
                *not_place = first[not_run];
            }
            return 1;
        }
    }
    return 0;
}

int khw_not_turned(unsigned int not_place, unsigned long long *low, unsigned long long *high)
{
    if (not_place >= KHW_NOT_NONE)
    {
        return 0;
    }
    unsigned long long *const word = (not_place < 64u) ? low : high;
    *word ^= 1ULL << (not_place & 63u);
    return 1;
}

// The runs of the next form of the machine file from `at` whose relation is `relation`, with its encoding into `low`
// and `high`. Each untied run goes into `first`, `last`, `place` and `type`, at max KHW_RUNS of them, and their count
// into `count`. The type is KHW_TYPE_ADDRESS for a run of an address operand, and KHW_TYPE_REGISTER for any other.
// `at` moves past the line of that form. The return is 1, or 0 where no form from `at` has that relation
static int forms_frame_runs(const unsigned char *bytes, unsigned long long size, unsigned long long *at,
                            const char *relation, unsigned long long *low, unsigned long long *high,
                            unsigned int *first, unsigned int *last, unsigned int *place, unsigned int *type,
                            unsigned int *count)
{
    char line[512];
    while (line_read(bytes, size, at, line, sizeof(line)))
    {
        char operation[64];
        char types[256];
        char runs[KHW_RUNS * 16u];
        char named[64];
        unsigned long long listed_low = 0ULL;
        unsigned long long listed_high = 0ULL;
        const char *opening = line + 5;
        if (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "form ", .ci = EMBED_FALSE) ||
            !khw_form_line_read(&opening, operation, sizeof(operation), types, sizeof(types), &listed_low,
                                &listed_high) ||
            !line_word(&opening, runs, sizeof(runs)) || !line_word(&opening, named, sizeof(named)) ||
            !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = named, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = relation,
                        .ci = EMBED_FALSE))
        {
            continue;
        }
        unsigned int operand[KHW_RUNS];
        unsigned int run_first[KHW_RUNS];
        unsigned int run_last[KHW_RUNS];
        unsigned int run_place[KHW_RUNS];
        unsigned int tied[KHW_RUNS];
        const unsigned int runs_read = forms_runs_read(runs, operand, run_first, run_last, run_place, tied);
        *count = 0u;
        for (unsigned int run = 0u; run < runs_read; run += 1u)
        {
            if (tied[run] == 0u)
            {
                first[*count] = run_first[run];
                last[*count] = run_last[run];
                place[*count] = run_place[run];
                type[*count] =
                    forms_operand_typed(types, operand[run], "address") ? KHW_TYPE_ADDRESS : KHW_TYPE_REGISTER;
                *count += 1u;
            }
        }
        *low = listed_low;
        *high = listed_high;
        return 1;
    }
    return 0;
}

int khw_frame_run_listed(const unsigned char *bytes, unsigned long long size, const char *relation, unsigned int place,
                         unsigned long long *low, unsigned long long *high, unsigned int *first, unsigned int *last)
{
    unsigned long long at = 0ULL;
    unsigned int run_first[KHW_RUNS];
    unsigned int run_last[KHW_RUNS];
    unsigned int run_place[KHW_RUNS];
    unsigned int run_type[KHW_RUNS];
    unsigned int count = 0u;
    unsigned long long listed_low = 0ULL;
    unsigned long long listed_high = 0ULL;
    while (forms_frame_runs(bytes, size, &at, relation, &listed_low, &listed_high, run_first, run_last, run_place,
                            run_type, &count))
    {
        for (unsigned int run = 0u; run < count; run += 1u)
        {
            if (run_place[run] == place)
            {
                *low = listed_low;
                *high = listed_high;
                *first = run_first[run];
                *last = run_last[run];
                return 1;
            }
        }
    }
    return 0;
}

unsigned int khw_frame_runs_listed(const unsigned char *bytes, unsigned long long size, const char *relation,
                                   unsigned long long *low, unsigned long long *high, unsigned int *first,
                                   unsigned int *last, unsigned int *place, unsigned int *type)
{
    unsigned long long at = 0ULL;
    unsigned int count = 0u;
    return forms_frame_runs(bytes, size, &at, relation, low, high, first, last, place, type, &count) ? count : 0u;
}

// The writer of the vendor, run through the interface in `mode` (vendor_writer_run.h). It gets the part, the file to
// write, the container layout, the table of the vendor and the answers file.
// Its output goes to the run as KHW_MACHINE_NAME. A clean run records what the mode left at the machine file
// (khw_machine_arranged). The result is 1 where it ended clean
int khw_vendor_run(const char *mode, const char *answers)
{
    const char *const command[] = {s_machine_writer, s_part, s_path, s_layout, s_mnemonics, answers, mode, NULL};
    const int clean = vendor_writer_run(command, KHW_MACHINE_NAME, "khw_write", mode);
    if (clean)
    {
        khw_machine_arranged(mode);
    }
    return clean;
}

// the relation `relation` of a form line named back into `answered`: its wide relation, its frame relation with the
// read after a dot, or its anchor. A form read in then writes the same relation out. `relation` is the line's own
// copy, and the call ends it at the dot of a frame read
static void forms_relation_named(char *relation, KhwAnswered *answered)
{
    answered->anchor = (unsigned int)LADDER_ANCHOR_COUNT;
    answered->frame = (unsigned int)FRAME_RELATION_COUNT;
    answered->wide = (unsigned int)WIDE_RELATION_COUNT;
    const size_t ladder_prefix =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = KHW_READS_LADDER, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const size_t frame_prefix =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = FRAME_READS, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const size_t wide_prefix =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = WIDE_READS, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if (forms_text_order(relation, WIDE_READS, wide_prefix) == 0)
    {
        for (unsigned int each = 0u; each < (unsigned int)WIDE_RELATION_COUNT; each += 1u)
        {
            answered->wide =
                (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_wide_text[each], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = relation + wide_prefix, .ci = EMBED_FALSE))
                    ? each
                    : answered->wide;
        }
    }
    else if (forms_text_order(relation, FRAME_READS, frame_prefix) == 0)
    {
        // the dot reached through the relation itself, which the read writes
        const char *const dot_found = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = relation + frame_prefix,
                                                 .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '.');
        char *const dot = (dot_found != NULL) ? &relation[dot_found - relation] : NULL;
        answered->reading =
            (dot != NULL) ? EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = dot + 1, .end = NULL, .base = 16)
                          : 0ULL;
        if (dot != NULL)
        {
            *dot = '\0';
        }
        for (unsigned int each = 0u; each < (unsigned int)FRAME_RELATION_COUNT; each += 1u)
        {
            answered->frame =
                (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_frame_text[each], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = relation + frame_prefix, .ci = EMBED_FALSE))
                    ? each
                    : answered->frame;
        }
    }
    else
    {
        const char *const anchor_name =
            (forms_text_order(relation, KHW_READS_LADDER, ladder_prefix) == 0) ? (relation + ladder_prefix) : relation;
        for (unsigned int anchor = 0u; anchor < (unsigned int)LADDER_ANCHOR_COUNT; anchor += 1u)
        {
            if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_anchor_text[anchor], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = anchor_name, .ci = EMBED_FALSE))
            {
                answered->anchor = anchor;
                break;
            }
        }
    }
}

int khw_form_line_answered(const char *line, KhwAnswered *answered)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = answered, .bytes = sizeof(*answered), .val = 0);
    char relation[256];
    const char *runs_at = line;
    // a working-set line leads with the phase and the read order. A vendor answers line leads with the relation. Each
    // form in it has its class, and reads in the order that the host put the words
    if (!line_unsigned(&runs_at, &answered->phase) || !line_signed(&runs_at, &answered->swapped) ||
        !line_word(&runs_at, relation, sizeof(relation)) || !line_signed(&runs_at, &answered->signed_read) ||
        !line_signed(&runs_at, &answered->signedness_queried) || !line_number(&runs_at, 1, &answered->low) ||
        !line_number(&runs_at, 1, &answered->high) || !line_unsigned(&runs_at, &answered->runs))
    {
        answered->phase = KHW_PHASE_CLASSIFIED;
        answered->swapped = 0;
        runs_at = line;
        if (!line_word(&runs_at, relation, sizeof(relation)) || !line_signed(&runs_at, &answered->signed_read) ||
            !line_signed(&runs_at, &answered->signedness_queried) || !line_number(&runs_at, 1, &answered->low) ||
            !line_number(&runs_at, 1, &answered->high) || !line_unsigned(&runs_at, &answered->runs))
        {
            return 0;
        }
    }
    forms_relation_named(relation, answered);
    return (answered->runs <= KHW_RUNS) && khw_runs_read(answered, runs_at);
}

// the type of the printed operand at place `operand` of the types at `types`, one of KHW_TYPE_*. A run past the printed
// operands is a guard or a flag, and reads as a register, as a working-set line writes it
static unsigned int forms_operand_type(const char *types, unsigned int operand)
{
    static const char *const s_type_words[] = {"predicate", "address", "immediate", "constant"};
    static const unsigned int s_types[] = {KHW_TYPE_PREDICATE, KHW_TYPE_ADDRESS, KHW_TYPE_IMMEDIATE, KHW_TYPE_CONSTANT};
    unsigned int type = KHW_TYPE_REGISTER;
    for (unsigned int each = 0u; each < (sizeof(s_types) / sizeof(s_types[0])); each += 1u)
    {
        type = forms_operand_typed(types, operand, s_type_words[each]) ? s_types[each] : type;
    }
    return type;
}

int khw_machine_form_answered(const char *line, KhwAnswered *answered)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = answered, .bytes = sizeof(*answered), .val = 0);
    if (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "form ",
                    .ci = EMBED_FALSE))
    {
        return 0;
    }
    char operation[64];
    char types[256];
    char runs[KHW_RUNS * 16u];
    char relation[256];
    const char *opening = line + 5;
    if (!khw_form_line_read(&opening, operation, sizeof(operation), types, sizeof(types), &answered->low,
                            &answered->high) ||
        !line_word(&opening, runs, sizeof(runs)) || !line_word(&opening, relation, sizeof(relation)) ||
        !line_signed(&opening, &answered->signed_read))
    {
        return 0;
    }
    unsigned int operand[KHW_RUNS];
    unsigned int tied[KHW_RUNS];
    answered->runs = forms_runs_read(runs, operand, answered->first, answered->last, answered->place, tied);
    for (unsigned int run = 0u; run < answered->runs; run += 1u)
    {
        answered->type[run] = (tied[run] != 0u) ? KHW_TYPE_TIED : forms_operand_type(types, operand[run]);
    }
    forms_relation_named(relation, answered);
    answered->phase = KHW_PHASE_CLASSIFIED;
    return answered->runs != 0u;
}

// The forms read from the latest blob of `name` in the run into s_named. It is one of two:
//   - the working set that the passes of the split keep. Each line is a form, with its phase and the read order of its
//     words ahead of the relation.
//   - the forms that the part answered for, a line without those. Each form of it has its class, and reads in order.
//
// The read takes the encoding of each form and the runs that its operands sit in. It reads past the relation and the
// signedness. The result is the count read, 0 where the run holds none
static unsigned int khw_forms_read(const char *name)
{
    const unsigned char *bytes = NULL;
    unsigned long long size = 0ULL;
    if (!qry_member_blob(name, &bytes, &size, NULL))
    {
        return 0u;
    }
    char line[2048];
    unsigned int read = 0u;
    unsigned long long next = 0ULL;
    while ((read < KHW_FORMS) && line_read(bytes, size, &next, line, sizeof(line)))
    {
        if ((line[0] == '#') || (line[0] == '\n') || (line[0] == '\0'))
        {
            continue;
        }
        if (!khw_form_line_answered(line, &s_named[read]))
        {
            continue;
        }
        read += 1u;
    }
    return read;
}

// What the pass writes: the run's texts, the runs read, the answers and the working set

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
static inline int written_text_order(const char *left, const char *right, size_t cap)
{
    const size_t left_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = left, .cap = cap);
    const size_t right_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = right, .cap = cap);
    const size_t shorter = (left_length < right_length) ? left_length : right_length;
    const size_t reach = (shorter < cap) ? (shorter + 1u) : cap;
    const size_t differs =
        EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = left, .cap = reach, .other = right, .ci = EMBED_FALSE);
    if (differs >= reach)
    {
        return 0;
    }
    // a byte of a text read as unsigned, and its order as a signed count
    return (int)(unsigned char)left[differs] - (int)(unsigned char)right[differs];
}

// the text that a writer here puts together: its bytes, the room that they have, and the offset of the write. The
// offset is the room once a write did not fit
static char *s_text_out;
static size_t s_text_cap;
static size_t s_text_at;

// the `room` bytes at `out` taken as the text, empty
static void text_begun(char *out, size_t room)
{
    s_text_out = out;
    s_text_cap = room;
    s_text_at = 0u;
}

// `text` written after what the text contains
static void text_put(const char *text)
{
    s_text_at =
        verba_textus.put(&(VerbaTextusCfg){.out = s_text_out, .cap = s_text_cap, .at = s_text_at, .text = text});
}

// `character` written after what the text contains
static void text_character(char character)
{
    s_text_at =
        verba_littera.ch(&(VerbaLitteraCfg){.out = s_text_out, .cap = s_text_cap, .at = s_text_at, .ch = character});
}

// `value` written in base ten after what the text contains
static void text_decimal(unsigned long long value)
{
    s_text_at =
        verba_numerus.u64(&(VerbaNumerusCfg){.out = s_text_out, .cap = s_text_cap, .at = s_text_at, .val = value});
}

// `value` written in base ten with its sign after what the text contains
static void text_signed(long long value)
{
    s_text_at =
        verba_numerus.i64(&(VerbaNumerusCfg){.out = s_text_out, .cap = s_text_cap, .at = s_text_at, .sval = value});
}

// `value` written in sixteen hex digits after what the text contains
static void text_hex(unsigned long long value)
{
    s_text_at = verba_numerus.hex(
        &(VerbaNumerusCfg){.out = s_text_out, .cap = s_text_cap, .at = s_text_at, .val = value, .min = 16u});
}

// the text passed to the run as the record `name`. 1, or 0 with the reason printed
static int khw_text_passed(const char *name)
{
    const int passed = verba_finis.ok(&(VerbaFinisCfg){.cap = s_text_cap, .at = s_text_at}) &&
                       (qry_member_append(name, s_text_out, s_text_at, QRY_ORDINARY) != 0);
    if (!passed)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  khw_write: ");
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, " was not passed to the run's buffer");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return passed;
}

// run `run` of `form`, written after what the text holds, as its first bit, its last and its place. The character of
// its type comes after the place, or KHW_PLACE_NONE_TEXT where it has none
static void khw_run_printed(const KhwAnswered *answered, unsigned int run)
{
    const unsigned int type = (answered->type[run] <= KHW_TYPE_QUALIFIER) ? answered->type[run] : KHW_TYPE_REGISTER;
    text_character(' ');
    text_decimal(answered->first[run]);
    text_character(' ');
    text_decimal(answered->last[run]);
    text_character(' ');
    if (answered->place[run] == KHW_PLACE_NONE)
    {
        // a run with no place carries its type's character after the none mark where it is not a register's
        text_put(KHW_PLACE_NONE_TEXT);
        if (type != KHW_TYPE_REGISTER)
        {
            text_character(KHW_TYPE_CHARACTERS[type]);
        }
        return;
    }
    text_decimal(answered->place[run]);
    text_character(KHW_TYPE_CHARACTERS[type]);
}

// the encoding `low`, `high` written after what the text contains as two words of sixteen hex digits, each after a
// space
static void khw_encoding_printed(unsigned long long low, unsigned long long high)
{
    text_character(' ');
    text_hex(low);
    text_character(' ');
    text_hex(high);
}

// the runs of `form` read from `text`, `form->runs` of them:
//   - three words a run: its first bit, its last, and its place with the character of its type after it, a register
//     where none.
//   - or two words, its first bit and its last, where the line holds no place. Each run then holds none.
//
// The result is 1, or 0 where the words are neither
int khw_runs_read(KhwAnswered *answered, const char *text)
{
    unsigned int words = 0u;
    for (const char *at = text; *at != '\0';)
    {
        at +=
            EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t\r\n");
        const size_t length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at,
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t\r\n");
        words += (length != 0u) ? 1u : 0u;
        at += length;
    }
    const unsigned int each = (words == (3u * answered->runs)) ? 3u : ((words == (2u * answered->runs)) ? 2u : 0u);
    if (each == 0u)
    {
        return 0;
    }
    const char *rest = text;
    for (unsigned int run = 0u; run < answered->runs; run += 1u)
    {
        char place[16];
        answered->place[run] = KHW_PLACE_NONE;
        if (each == 2u)
        {
            if (!line_unsigned(&rest, &answered->first[run]) || !line_unsigned(&rest, &answered->last[run]))
            {
                return 0;
            }
        }
        else
        {
            if (!line_unsigned(&rest, &answered->first[run]) || !line_unsigned(&rest, &answered->last[run]) ||
                !line_word(&rest, place, sizeof(place)))
            {
                return 0;
            }
            // the none mark, with its type's character after it where the run is no register's, or the place with its
            // character after it. The character's place among the four is its type, and no character is a register's
            const char *end = NULL;
            const int none =
                (written_text_order(place, KHW_PLACE_NONE_TEXT,
                                    (size_t)(EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = KHW_PLACE_NONE_TEXT,
                                                        .cap = PLATFORM_TEXT_TO_TERMINATOR))) == 0);
            answered->place[run] = none ? KHW_PLACE_NONE
                                        : (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = place,
                                                                   .end = &end, .base = 10);
            end = none ? (place + EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = KHW_PLACE_NONE_TEXT,
                                             .cap = PLATFORM_TEXT_TO_TERMINATOR))
                       : end;
            // Explicit cast reads the character as the byte that the search takes
            const char *const character = ((end != NULL) && (*end != '\0'))
                                              ? EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = KHW_TYPE_CHARACTERS,
                                                           .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = (uint8_t)*end)
                                              : NULL;
            answered->type[run] =
                (character != NULL) ? (unsigned int)(character - KHW_TYPE_CHARACTERS) : KHW_TYPE_REGISTER;
        }
    }
    return 1;
}

// the relation that `form` answered, as the answers and the working set write it, into `written` of `room` bytes. It
// is `wide.<relation>`, `ladder.<anchor>` or `frame.<relation>`. Where `with_reading` is not 0, the read of the frame
// comes after a dot. A form with no relation of the three names the empty text. The text
const char *khw_relation_named(const KhwAnswered *answered, int with_reading, char *written, size_t room)
{
    if (khw_form_is_wide(answered))
    {
        VerbaLinea buffer_line = mmgr_line_over(written, room);
        mmgr_line_put(&buffer_line, WIDE_READS);
        mmgr_line_put(&buffer_line, s_wide_text[answered->wide]);
        (void)mmgr_line_finish(&buffer_line);
    }
    else if ((answered->frame >= (unsigned int)FRAME_RELATION_COUNT) &&
             (answered->anchor >= (unsigned int)LADDER_ANCHOR_COUNT))
    {
        VerbaLinea buffer_line = mmgr_line_over(written, room);
        (void)mmgr_line_finish(&buffer_line);
    }
    else if (answered->frame >= (unsigned int)FRAME_RELATION_COUNT)
    {
        VerbaLinea buffer_line = mmgr_line_over(written, room);
        mmgr_line_put(&buffer_line, KHW_READS_LADDER);
        mmgr_line_put(&buffer_line, s_anchor_text[answered->anchor]);
        (void)mmgr_line_finish(&buffer_line);
    }
    else if (with_reading != 0)
    {
        VerbaLinea buffer_line = mmgr_line_over(written, room);
        mmgr_line_put(&buffer_line, FRAME_READS);
        mmgr_line_put(&buffer_line, s_frame_text[answered->frame]);
        mmgr_line_put(&buffer_line, ".");
        mmgr_line_hex(&buffer_line, answered->reading, 1u);
        (void)mmgr_line_finish(&buffer_line);
    }
    else
    {
        VerbaLinea buffer_line = mmgr_line_over(written, room);
        mmgr_line_put(&buffer_line, FRAME_READS);
        mmgr_line_put(&buffer_line, s_frame_text[answered->frame]);
        (void)mmgr_line_finish(&buffer_line);
    }
    return written;
}

// the forms that the part answered for, passed to the run as KHW_FORMS_NAME, one a line. The writer of the vendor
// names and arranges them. Each line holds:
//   - the relation that the gate read.
//   - whether the answers read a word as signed, and whether the part got the query.
//   - the encoding.
//   - the first and last bit of each run, and its place in the tuple of the relation.
//
// A form not yet classified, or one with no operand run, names nothing, and the vendor arranges none of them. The
// result is 1, or 0 with the reason printed
static int khw_answers_written(void)
{
    static char s_forms_bytes[QRY_WRITER_RING_BYTES / 2ULL];
    text_begun(s_forms_bytes, sizeof(s_forms_bytes));
    for (unsigned int at = 0u; at < s_names; at += 1u)
    {
        const KhwAnswered *const answered = &s_named[at];
        if ((answered->phase != KHW_PHASE_CLASSIFIED) || (answered->runs == 0u))
        {
            continue;
        }
        char relation[64];
        text_put(khw_relation_named(answered, 0, relation, sizeof(relation)));
        text_character(' ');
        text_signed(answered->signed_read);
        text_character(' ');
        text_signed(answered->signedness_queried);
        khw_encoding_printed(answered->low, answered->high);
        text_character(' ');
        text_decimal(answered->runs);
        for (unsigned int run = 0u; run < answered->runs; run += 1u)
        {
            khw_run_printed(answered, run);
        }
        text_character('\n');
    }
    return khw_text_passed(KHW_FORMS_NAME);
}

static int khw_forms_left_written(const KhwLeft *left, unsigned int count)
{
    static char s_left_bytes[KHW_FORMS * (sizeof(left[0].relation) + 36u)];
    text_begun(s_left_bytes, sizeof(s_left_bytes));
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        text_put(left[at].relation);
        khw_encoding_printed(left[at].low, left[at].high);
        text_character('\n');
    }
    return khw_text_passed(KHW_LEFT_NAME);
}

// The working set, passed to the run as KHW_WORK_NAME. Each form of it is a line, and khw_forms_read reads it back the
// next pass. The line holds its phase, the read order of its words, the relation, the signedness and the encoding.
// It also holds its runs with their places.
//
// A discovered form carries no run. A turned form carries the candidates that its register-runs sort, each with no
// place. A classified form carries the kept operands.
//
// It is the state that the passes of the split hand each other, kept apart from what the vendor arranges. The result
// is 1, or 0 with the reason printed
static int khw_forms_work_written(void)
{
    static char s_work_bytes[QRY_WRITER_RING_BYTES / 2ULL];
    text_begun(s_work_bytes, sizeof(s_work_bytes));
    for (unsigned int at = 0u; at < s_names; at += 1u)
    {
        const KhwAnswered *const answered = &s_named[at];
        char relation[64];
        text_decimal(answered->phase);
        text_character(' ');
        text_signed(answered->swapped);
        text_character(' ');
        text_put(khw_relation_named(answered, 1, relation, sizeof(relation)));
        text_character(' ');
        text_signed(answered->signed_read);
        text_character(' ');
        text_signed(answered->signedness_queried);
        khw_encoding_printed(answered->low, answered->high);
        text_character(' ');
        text_decimal(answered->runs);
        for (unsigned int run = 0u; run < answered->runs; run += 1u)
        {
            khw_run_printed(answered, run);
        }
        text_character('\n');
    }
    return khw_text_passed(KHW_WORK_NAME);
}
