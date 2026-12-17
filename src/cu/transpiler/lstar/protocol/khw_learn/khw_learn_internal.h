// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// khw_learn_internal.h: what the modules of the pass share. They are its includes, the bounds of a question and a pass,
// and the state of the question. Also the pool, the forms named and the paths given, and the functions one module reads
// from another.
#ifndef KHW_LEARN_INTERNAL_H
#define KHW_LEARN_INTERNAL_H

#include "../../../../../../includes/file_defs/khw/khw_write/khw_write.h"
#include "../gate/survivors.h"
#include "../order/scheduler.h"
#include "../query/answer_read.h"
#include "../teacher/run_channel.h"
#include "frame_relation.h"
#include "wide_relation.h"

#include "../../../../../../includes/file_defs/kernel_blob/kernel_blob.h"
#include "../../../../../../includes/file_defs/krf/krf.h"
#include "../../../../../../includes/file_defs/ksc/ksc.h"
#include "../../../vendor_bin_layouts/container_layout.h"
#include "endian/endian.h"

// the max places a kernel's code contains, and the bytes of one instruction
#define KHW_PLACES 256u

#define KHW_INSTRUCTION 16u

// the bits that a turn reaches. They are past the operation key, which names the operation and which no turn
// changes. They are below the own word of the scheduler, which the program sets once for a run (P9)
#define KHW_TURN_FIRST 12u

#define KHW_TURN_LAST 104u
#define KHW_TURNS (KHW_TURN_LAST - KHW_TURN_FIRST + 1u)

// the most settings that the call probes a run or a field with in a stage of the register pass, and the stages. A
// register field of a wide form takes three
#define KHW_SETTINGS 3u
#define KHW_STAGES 2u

// the two registers that the kernel leaves the words of a case in, which a query found. A run set to one of these
// numbers reads that register, and the two words differ. An operand field answers two different words, and a
// modifier answers one
#define KHW_FIRST_REGISTER 0u

#define KHW_SECOND_REGISTER 7u

// a fixed register the part's .ksc does not name
#define KHW_FIXED_NONE 0xffffffffu

// the launches that the program times the own question of the kernel over, as it reads the cost of a task (P11,
// Step 10)
#define KHW_LAUNCHES 100u

// how many times a costs question writes a form, one copy to a place after the probe place. These are the many links
// of one query, which raise the cost of a form above the own cost of a launch (P6, Q5)
#define KHW_COST_COPIES 2048u

// The rows of cases that one round holds, and the answers with them. A pooled question takes its rows after those of
// the question before it, as many as its cases. The round is full when its rows are or when its questions are. One
// question of the max count of cases fits in an empty round
#define KHW_ROUND_ROWS (1u << 18u)

_Static_assert(KHW_ROUND_ROWS >= RUN_CASES_MAX, "KHW_ROUND_ROWS: one question of RUN_CASES_MAX cases must fit a round");

// the max words after `--` that the program opens the channel on, and their end. They are a carrier and the pop and
// cross of the airlock, each of up to eight words, with `--pop` and `--cross` between them (run_channel.h)
#define KHW_CARRIER_WORDS 27u

// one candidate of the relation read: a relation of the ladder and the two words of the case. They read in the order
// that the host put them, or swapped. The answer reads plain or signed
typedef struct
{
    unsigned int anchor;
    int swapped;
    int signed_read;
} KhwCandidate;

extern unsigned int s_registers;
extern unsigned char s_kernel_text[KHW_PLACES * KHW_INSTRUCTION];
extern unsigned char s_code[KHW_PLACES * KHW_INSTRUCTION];
extern unsigned int s_kernel_places;
// the places of the kernel before the place where the least opening starts. The program drops them from the code of
// every question, and puts them as candidates of the frame round as it puts the kept ones. The part ran each of them
extern unsigned char s_opening_text[KHW_PLACES * KHW_INSTRUCTION];
extern unsigned int s_opening_places;
// the probe place among the retained places where the kernel listing names it, the part's answer in its .ksc, and
// s_kernel_places where it names none
extern unsigned int s_kernel_probe_place;
extern unsigned int s_probe_place;
extern unsigned long long s_unreached_low;
extern unsigned long long s_unreached_high;
extern const char *s_fields;
extern char s_ksc_path[1024];
extern RunQuestion s_question;
extern unsigned long long s_query_count;
extern unsigned int s_launches;
extern RunQuestion s_pool[SCHEDULER_ROUND_MAX];
extern unsigned int s_pooled;
extern unsigned int s_union_word[GATE_CASES][2];
extern unsigned int s_union_cases;
extern KhwCandidate s_candidate[GATE_CANDIDATES];
extern unsigned int s_candidates;

unsigned long long khw_run_read(unsigned long long low, unsigned long long high, unsigned int first, unsigned int last);
void khw_run_write(unsigned long long *low, unsigned long long *high, unsigned int first, unsigned int last,
                   unsigned long long value);
void khw_kernel_put(unsigned char *code);
// The kernels that khw_kernel_put gives from now on, arranged for the word `half` of a wide answer (WIDE_LOW or
// WIDE_HIGH), or plain (WIDE_NONE). The arrangement reads the destination field of the load from a frame form of the
// machine file that the pass keeps. It reads the register field of the store the same way. The .ksc gives each field
// that covers the run of the form. The result is 1, or 0 where a field does not read, and the kernel is then plain
int khw_wide_put(unsigned int half);
// The wide relation of a form that `low` and `high` answer, the low word and the high word of its answer over the cases
// of the union. The call keeps in `form` the first wide relation that both questions answer on every case, with no
// relation of the ladder and no frame relation. The result is 1 where one survived, 0 where none did
int khw_wide_of(const RunQuestion *low, const RunQuestion *high, KhwAnswered *form);
// The relation of the frame in two words that `low` and `high` answer, read against what `nothing_low` and
// `nothing_high` answer with the unreached encoding at the probe place. The four questions go over the wide cases. The
// return is 1 where one relation survived, with it in `form`
int khw_wide_frame_of(const RunQuestion *low, const RunQuestion *high, const RunQuestion *nothing_low,
                      const RunQuestion *nothing_high, KhwAnswered *form);
// the most variants of one wide seed: the seed, and two for each open field
#define KHW_WIDE_VARIANTS (1u + (2u * KHW_RUNS))
// The wide variants of the seed `low` and `high` into `variant_low` and `variant_high`, room for KHW_WIDE_VARIANTS.
// `fields` register fields of the layout are at `field_first` to `field_last`. A run of the form `kernel` of the kernel
// can lie within a field. That field then takes the register of the pair at the place of the run (wide_place_register).
// The first variant keeps each open field as the seed has it. Each open field then goes in once with the register
// `zero` and once with the low register of the pair.
//
// No zero variant goes in where `zero` is KHW_FIXED_NONE. The return is the count of variants
unsigned int khw_wide_seeded(const KhwAnswered *kernel, const unsigned int *field_first, const unsigned int *field_last,
                             unsigned int fields, unsigned long long low, unsigned long long high, unsigned int zero,
                             unsigned long long *variant_low, unsigned long long *variant_high);
void khw_code_put(unsigned char *code, unsigned int place, unsigned long long low, unsigned long long high);
int khw_question_put(const unsigned int word[][2], unsigned int count, unsigned int place,
                     unsigned long long *answered);
unsigned int khw_pooled(unsigned int place, unsigned long long low, unsigned long long high,
                        const unsigned int word[][2], unsigned int count);
// 1 where the round has room for `questions` more questions of `cases` cases each, 0 where it has not
int khw_round_room(unsigned int questions, unsigned int cases);
// the round emptied: no question and no row in it. The next pooled question goes at the first place and the first row
void khw_round_emptied(void);
void khw_round_carried(void);
// 1 where each question of s_pool from `at`, `count` of them, reached the part, and 0 where one came back
// RUN_NO_CHANNEL. A halt or a stop of the run gives that outcome to each question after it (run_channel.h)
int khw_round_reached(unsigned int at, unsigned int count);
unsigned int khw_anchor_cases(unsigned int anchor, int swapped, unsigned int word[][2], unsigned int *plain,
                              unsigned int *signed_read);
unsigned int khw_candidate_answer(const KhwCandidate *candidate, const unsigned int *word);
// whether the questions put now are predicate ones, the store after the probe place guarded by P0 (khw_kernel_put)
void khw_store_guarded(int on);
int khw_store_is_guarded(void);
// The listing seed `low` and `high` as a seed of the wide frame round, where its key is that of the kept frame load or
// store. The return is 1 with the wide relation in `relation`, or 0 with the seed as it was
int khw_wide_frame_seeded(unsigned long long *low, unsigned long long *high, unsigned int *relation);
// The listing seed `low` and `high` as a seed of the listed frame round. Its key is that of the kept frame load or
// store, and its qualifier masks `qualifier_low` and `qualifier_high` hold a bit. The seed is the kept form with the
// bits of the masks from the listing. The return is 1, or 0 with the seed as it was where no kept form has the key or
// the seed is the kept form
int khw_frame_qualified_seeded(unsigned long long *low, unsigned long long *high, unsigned long long qualifier_low,
                               unsigned long long qualifier_high);
// 1 where `rest`, the words of a seed line after its two words, starts with the mark T. The seed program writes that
// mark after the seed of the vendor's instruction set. The wide frame round takes such a seed as it is (6.4.4)
int khw_seed_table_marked(const char *rest);
// whether the questions pooled now go over wide cases: each row holds the words 2 and 3 of a wide frame case past its
// pair (wide_case_words). While off, each word of a row past its pair is 0
void khw_wide_cases(int on);
void khw_union_written(void);
// the relation that `question` answers. The call judges it against the register relations where `guarded` is 0, and
// against the predicate relations where it is 1. Then the program put the question with P0 as the guard of the store
int khw_relation_of(const RunQuestion *question, KhwAnswered *form, int guarded);
// 1 where `question`, put plain, answered the second word on every case. The probe place did not change the register
// that the kernel stores, as a form that writes a predicate does
int khw_second_word_located(const RunQuestion *question);
// 1 where the kept machine file lists a form with the operation key of `low` that writes a predicate at the place of
// its answer. The key is the first KHW_TURN_FIRST bits of the instruction
int khw_answer_predicate_kept(unsigned long long low);
// The relation of `form`, from the plain read and the guarded read. A predicate relation that the guarded read answers
// replaces what the plain read answered, with the encoding that the guarded read put. Where the guarded read answers
// none and `writes_predicate` is 1, no relation stays, and the anchor of `form` is LADDER_ANCHOR_COUNT. The return is 1
// where one read answered
int khw_relation_settled(KhwAnswered *form, int plain_answered, const KhwAnswered *guarded, int guarded_answered,
                         int writes_predicate);
int khw_relation_queried(unsigned long long low, unsigned long long high, KhwAnswered *form);
int khw_first_round(KhwAnswered *kernel, unsigned int *place, unsigned long long *nanoseconds);
void khw_turns_queried(KhwAnswered *form, const unsigned int word[1][2]);
unsigned int khw_forms_in_phase(unsigned int phase, KhwAnswered **forms);
int khw_turning_words(unsigned int anchor, int swapped, unsigned int word[2], unsigned int *expected);
int khw_predicate_words(unsigned int anchor, int swapped, int signed_read, unsigned int which, unsigned int word[2]);
// The turn case `which` of a predicate form of the relation `anchor`, read swapped where `swapped` and signed where
// `signed_read`, into `word`, with the answer of the guarded store in `expected`. First come the cases of
// khw_predicate_words. Then come the cases of equal words where the relation is true, which write the second word.
// Then come the cases of words that differ where it is false, which write nothing, RUN_UNWRITTEN_WORD.
//
// A false case shows a bit that makes the combined result true, as the operation of the combination does. The return
// is 1, or 0 where the relation holds fewer than `which + 1` such cases or is no predicate
int khw_predicate_case(unsigned int anchor, int swapped, int signed_read, unsigned int which, unsigned int word[2],
                       unsigned long long *expected);
// The runs of `form` that a tie round turns, each with the bit past the predicate that the form combines. That
// predicate is the first predicate run with no place outside the guard field, `guard_bits` bits at `guard_first`, that
// a one-bit run with no place follows. That one-bit run is the run `*not_run`. A predicate run that no such run
// follows is not the combined predicate.
//
// The runs go into `candidate`, which has room for KHW_RUNS. They are the other one-bit runs with no place that are
// no predicate. The return is their count, or 0 where the form has no such predicate or no such bit
unsigned int khw_tie_candidates(const KhwAnswered *form, unsigned int guard_first, unsigned int guard_bits,
                                unsigned int *not_run, unsigned int *candidate);
// The ties of `form` read from `questions`. There are two for each of the `candidates` runs of `candidate`. They are
// the true case and then the false case, each with the run and the run `not_run` turned. A run whose true case wrote
// `written` and whose false case wrote nothing answers as the form. That run and the run `not_run` become
// KHW_TYPE_TIED. The return is the count of the runs tied, other than `not_run`
unsigned int khw_ties_read(KhwAnswered *form, unsigned int not_run, const unsigned int *candidate,
                           unsigned int candidates, const RunQuestion *questions, unsigned long long written);
int khw_places_whole(const unsigned int *place, unsigned int runs, unsigned int words);
int khw_answers_alike(const KhwAnswered *form, const KhwAnswered *other);
int khw_form_is_for(const KhwAnswered *older, const KhwAnswered *newer);
int khw_form_was_for(const KhwAnswered *forms, unsigned int count, const KhwAnswered *newer);
unsigned int khw_forms_folded(KhwAnswered *forms, unsigned int count);
// `forms`, `count` of them. The call lets go every copy form whose key writes a predicate in the kept machine file
// (khw_answer_predicate_kept), and keeps the rest in their order. Such a copy is the answer of a probe that wrote no
// register, and no relation (khw_relation_settled). The return is the count kept
unsigned int khw_forms_copies_let_go(KhwAnswered *forms, unsigned int count);
// The qualifier runs and the address runs of `from` put into the runs of `form`, in the order of their first bits. A
// run of `form` inside such a run gives way to it. Such a run that `form` holds already stays once. The turns read
// neither: a turn of a qualifier bit is another operation, and a turn of an address bit reads through another register
void khw_qualifier_address_kept(const KhwAnswered *from, KhwAnswered *form);
// The qualifier runs that the masks `low` and `high` give, put into the runs of `form` (khw_qualifier_address_kept).
// Each run of adjacent bits that the masks hold is one qualifier run
void khw_qualifiers_masked(KhwAnswered *form, unsigned long long low, unsigned long long high);
unsigned int khw_forms_placed_twice(KhwAnswered **forms, unsigned int count);
// The classified predicate forms of the working set with no tied run, added to `forms` after its `count`. A form that
// `forms` holds already does not go in again. The return is the count with them
unsigned int khw_forms_untied(KhwAnswered **forms, unsigned int count);
// The classified forms of the working set that have a register run at a place in part of a register field. They go
// into `forms` after its `count` (khw_register_fields). A form that `forms` holds already does not go in again. The
// return is the count with them
unsigned int khw_forms_parted(KhwAnswered **forms, unsigned int count);
// 1 where `kept`, a form of the machine file that the pass keeps, goes into the working set again. It is a ladder form
// or a frame form of the frame round that the working set does not hold. It has a register run at a place in part of a
// register field
int khw_form_kept_asked(const KhwAnswered *kept);
// 1 where `asked`, the answer of the part for `kept`, answers a relation. `answered` is 1 where a read answered. A copy
// is the answer of the plain read where the probe writes no register. Thus a predicate line that answers a register
// relation answers no relation
int khw_form_kept_answered(const KhwAnswered *kept, int answered, const KhwAnswered *asked);
// 1 where the line of `kept` leaves the machine file. That is where `answered` is 0, or where `asked`, the answer of
// the part, has another relation or another encoding
int khw_form_kept_left(const KhwAnswered *kept, int answered, const KhwAnswered *asked);
// Each form of the machine file that the pass keeps and khw_form_kept_asked takes, put into the working set as a
// classified form. The call queries its relation first: the frame relation of a frame form
// (khw_frame_relation_queried), and the relation of the ladder for any other form. The form goes in at the relation and
// the encoding that the part answers, with the runs of its line. Where khw_form_kept_left takes its line, the line goes
// into KHW_LEFT_NAME, and the final mode takes it out of the machine file. The registers pass then reads the fields of
// the form whole (khw_forms_parted). The return is the count put in
unsigned int khw_forms_kept_queried(void);
unsigned int khw_comparisons_void(KhwAnswered **forms, unsigned int count);
unsigned int khw_forms_runless(KhwAnswered **forms, unsigned int count);
void khw_plan_passed(const char *pass, unsigned long long questions);
unsigned int khw_fields_turns(KhwAnswered *const *forms, unsigned int count);
// the turn cases that the program turns `form` over: one, or for a predicate form each of khw_predicate_case
unsigned int khw_turning_cases(const KhwAnswered *form);
unsigned int khw_fields_registers(KhwAnswered *const *forms, unsigned int count);
void khw_fields_queried(KhwAnswered *form);
int khw_kernel_read(void);
int khw_form_queried(unsigned long long low, unsigned long long high);
unsigned int khw_seeds_queried(const char *name);
unsigned int khw_widened(unsigned int from, int discover);
unsigned int khw_costs_queried(const char *path);
// the round's line on the console: its count of questions and the clocks the channel spent on it since `before`
void khw_round_printed(unsigned int count, const unsigned long long before[4]);
void khw_fields_written(const char *path);
void khw_enumerate(unsigned int place, const char *forms);
unsigned int khw_fixed_register(const char *name);
int khw_named_already(unsigned long long low, unsigned long long high);
// the narrowest field of the instruction word, as the .ksc of the part gives them, that holds the bits `first` to
// `last`. The return is 1 with its name, into `name` of `room` bytes, its first bit and its width. It is 0 where the
// .ksc gives none that does
int khw_field_covering(unsigned int first, unsigned int last, char *name, size_t room, unsigned int *field_first,
                       unsigned int *field_bits);
int khw_field_read(const char *name, unsigned int *first, unsigned int *bits);
// the fields of the instruction word the part's .ksc gives, each its first bit and its width, into `first` and
// `bits`, which have room for `room`: their count
#define KHW_FIELDS 32u
unsigned int khw_fields_listed(unsigned int *first, unsigned int *bits, unsigned int room);
// The runs of `form`, gathered from `turned`, one entry for each bit up to KHW_TURN_LAST. An entry is 1 where the turn
// of the bit changed the answer. The runs are the adjacent turned bits, cut where the fields that the part names end:
// `fields` of them, with their first bits and widths. Two adjacent turned bits are one run where one field holds both,
// the narrowest where fields nest, or where no field holds either. Each run has no place, and the type of a register.
// The return is the count of runs
unsigned int khw_runs_gathered(const int *turned, unsigned int fields, const unsigned int *field_first,
                               const unsigned int *field_bits, KhwAnswered *form);
unsigned int khw_frame_pooled(unsigned long long low, unsigned long long high, const unsigned int word[][2],
                              unsigned int count);
const unsigned int (*khw_frame_cases(unsigned int *count))[2];
void khw_frame_stalled(unsigned long long *low, unsigned long long *high);
int khw_frame_of(const RunQuestion *question, KhwAnswered *form);
// The frame relation of the encoding `low` and `high`, queried in a round of its own. The round holds the question of
// nothing, then the encoding at the probe place over the frame cases, as the frame round puts a place. The call reads
// the relation into `form` (khw_frame_of). The return is 1 where the encoding answers a frame relation, else 0
int khw_frame_relation_queried(unsigned long long low, unsigned long long high, KhwAnswered *form);
unsigned int khw_frame_round(const KhwAnswered *probed_form, int discover);

// What one form carries through a stage of a pass. It has the form, its turn case `word` and the answer `expected` of
// it. It has where its questions start in the round that the call now writes, and `base`, the answer of the part to
// its turn case.
//
// The questions of a ladder form carry one case, read at 0. The questions of a frame form carry FRAME_READ_AT + 1 cases
// of its word pair, read at FRAME_READ_AT. That is the thread whose lane and block differ from each other and from 0.
// The program turns a predicate form over each of its turn cases (khw_predicate_case), and `turning` is the turn case
// that this stage carries.
//
// `phase` is the phase of the form when the pass staged it. A form keeps that phase where a round of its stage does not
// reach the part. `listed` is the place of the form in the list of the pass
typedef struct
{
    KhwAnswered *form;
    unsigned int word[1][2];
    unsigned long long expected;
    unsigned int at;
    unsigned long long base;
    unsigned int count;
    unsigned int read_at;
    unsigned int turning;
    unsigned int phase;
    unsigned int listed;
} KhwStaged;

int khw_turning_case(KhwAnswered *form, KhwStaged *stage);
// The answer that `question` of the form of `stage` must give over the turn case of the stage. For a wide form, it is
// the record that the host computes for the low word (wide_recorded). The parameter reads the address of the cases of
// `question`, or 0 where `question` is NULL. For any other form, it is the answer of the stage
unsigned long long khw_stage_expected(const KhwStaged *stage, const RunQuestion *question);
// The address of the wide frame form `form`, from the load or the store of the frame that the pass keeps, with no
// question. The address is the field that holds the run of the address operand of the kept form. The runs of `form`
// inside that field give way to one run, the field, at the address place and typed an address. The return is 1, or 0
// where the relation has no address or the pass keeps no such form, and the form stays as it was
int khw_wide_address_read(KhwAnswered *form);
// 1 where the frame form `form` holds an address run
int khw_frame_addressed(const KhwAnswered *form);
// The address of the frame load or store `form`, from the listing, with no question. The listing names the address run
// from bit `first`, `bits` wide. The register field of the .ksc of the part that holds it is the address, else the run
// alone. The runs of `form` inside it give way to one run, at the address place and typed an address. The return is
// 1, or 0 where `form` is no frame load or store or holds an address already, and the form stays as it was
int khw_frame_address_listed(KhwAnswered *form, unsigned int first, unsigned int bits);
// The register fields of the wide frame form `form`, with no question (khw_register_fields). The runs that the turns
// found inside such a field give way to one run, the whole field, typed a register with no place. The second stage then
// writes each register of its settings into the whole field. The return is 1, or 0 where `form` is no wide frame form
int khw_wide_frame_fields_read(KhwAnswered *form);
// The register fields of the frame form `form`, with no question (khw_register_fields), as the second stage starts. The
// runs inside such a field give way to one run, the whole field, typed a register with no place. A field that holds an
// address, a predicate or an immediate run keeps its runs. The second stage then writes each register of its settings
// into the whole field. The return is the count of fields, or 0 where `form` is no frame form
unsigned int khw_frame_fields_read(KhwAnswered *form);
// The runs of the frame form that the pass keeps for the wide frame relation `relation` (khw_frame_runs_kept). That
// form is the load for the wide load, and the store for the wide store. The return is the count of runs, or 0 where
// the relation is neither of the two or the pass keeps no such form
unsigned int khw_wide_frame_kept(unsigned int relation, unsigned long long *low, unsigned long long *high,
                                 unsigned int *first, unsigned int *last, unsigned int *place, unsigned int *type);
void khw_wide_frame_registers_read(KhwAnswered *form, unsigned int at, const KhwStaged *stage);
void khw_ladder_registers_read(KhwAnswered *form, unsigned int at, const KhwStaged *stage);
void khw_wide_registers_read(KhwAnswered *wide_form, unsigned int at, const KhwStaged *stage);
void khw_frame_addresses_read(KhwAnswered *form, unsigned int at, const KhwStaged *stage);
void khw_frame_registers_read(KhwAnswered *form, unsigned int at, const KhwStaged *stage);
void khw_frame_cases_written(void);
void khw_frame_nothing_read(const RunQuestion *question);
unsigned int khw_run_settings(const KhwAnswered *form, unsigned int stage, unsigned int run, unsigned int *settings);
unsigned int khw_probe_fields(unsigned int *first, unsigned int *bits);
// The value of the last row `run answers <value> <question>` of the .ksc at `ksc`, with the question that starts with
// `question`, put in `*value`. The return is 1, or 0 where the part did not answer the question
int khw_run_answer(const char *ksc, const char *question, unsigned long long *value);
// the bits of a register's number, from the `register last` row of the .ksc at `ksc`, or 0 where it has none
unsigned int khw_register_bits(const char *ksc);
// The register fields of `form`, each once, into `first` and `bits`, KHW_RUNS of each. A register field is a field of
// the .ksc as wide as `register last` that holds a run of the form. In the encoding of the form, it holds a register
// of the kernel or the zero register.
//
// For a wide form, the registers of the kernel are the two registers of the pair.
// The wide seed round writes one of them. For any other form, they are the registers of the two words. The return is
// the count
unsigned int khw_register_fields(const KhwAnswered *form, unsigned int *first, unsigned int *bits);
// Each register field of `form` (khw_register_fields) that holds a register run at a place, as one run. The runs inside
// the field give way to it, at the place of the first of them that has one, typed a register. The other runs stay
void khw_register_runs_whole(KhwAnswered *form);
unsigned int khw_staged_pooled(const KhwStaged *stage, unsigned long long low, unsigned long long high);
extern unsigned int s_frame_word[FRAME_CASES][2];

// The texts of a stale question, each a piece of its code. Block b stores b + 1 to word b of the shared region, and
// reads word 1 - b. The first read comes before the delay, and the second after the links of the delay. The answer is
// the second read, in R7.
//   - KHW_STALE_HEAD: b, the two addresses, and the store.
//   - KHW_STALE_FIRST and KHW_STALE_SECOND: the reads through global_load_word. The _CONSTANT twins read through
//     global_load_constant_word.
//   - KHW_STALE_START: the register of the delay set to 0. KHW_STALE_LINK: one link of the delay on it.
typedef enum
{
    KHW_STALE_HEAD,
    KHW_STALE_FIRST,
    KHW_STALE_SECOND,
    KHW_STALE_FIRST_CONSTANT,
    KHW_STALE_SECOND_CONSTANT,
    KHW_STALE_START,
    KHW_STALE_LINK,
    KHW_STALE_TEXTS
} KhwStaleText;

// the registers that a stale question names, R0 to R21
#define KHW_STALE_REGISTERS 22u

// The bound of a composed question: the bytes of one of its texts, its terminator among them, and the most texts. Then
// the most places of one assembled text, and the most arguments of one form
#define KHW_COMPOSED_TEXT_BYTES 1024u
#define KHW_COMPOSED_TEXTS 8u
#define KHW_COMPOSED_PLACES 16u
#define KHW_COMPOSED_ARGUMENTS 4u

// one form of a composed question: the text that it goes in, the name of the form in the ruleset, and its arguments
typedef struct
{
    unsigned int text;
    const char *name;
    const char *arguments[KHW_COMPOSED_ARGUMENTS];
    unsigned int count;
} KhwComposedForm;

// The form `name` of the ruleset text `ruleset`, `size` bytes, added to `line`. Each parameter takes its argument of
// `arguments`, `count` of them, in the order of the form's line. A placeholder that names no parameter takes the fixed
// register of that name in `fixed`, `fixed_size` bytes. A written `\n` ends a line, and a written `\t` is a tab.
//
// The result is 1. It is 0 where the ruleset gives no such form, or where the count of arguments is not its count of
// parameters. It is 0 also where a placeholder names neither a parameter nor a fixed register
int khw_krs_form_added(const char *ruleset, size_t size, const char *fixed, size_t fixed_size, const char *name,
                       const char *const *arguments, unsigned int count, VerbaLinea *line);
// The texts `texts`, `text_count` of them, filled from the forms `forms`, `form_count` of them. Each form comes from
// `ruleset` and the fixed registers of `fixed` (khw_krs_form_added), and goes in the text that it names. The result is
// 1, or 0 where a form does not fill, names no text of the count, or a text passes its room
int khw_forms_composed(const char *ruleset, size_t size, const char *fixed, size_t fixed_size,
                       const KhwComposedForm *forms, unsigned int form_count, char (*texts)[KHW_COMPOSED_TEXT_BYTES],
                       unsigned int text_count);
// The texts `texts`, `count` of them, assembled by the vendor's writer against the gate's file, as the identity has
// them assembled (identity/assembled.cu). The code of each goes in pieces[text], and its count of places in
// places[text]. The result is 1, or 0 where the writer did not assemble every text, or a text passes
// KHW_COMPOSED_PLACES
int khw_texts_assembled(char (*texts)[KHW_COMPOSED_TEXT_BYTES], unsigned int count,
                        unsigned char (*pieces)[KHW_COMPOSED_PLACES * KHW_INSTRUCTION], unsigned int *places);
// the texts of a stale question from the forms of `ruleset` and the fixed registers of `fixed`, each in
// texts[KhwStaleText]. The result is 1, or 0 where a form does not fill or a text passes its room
int khw_stale_texts(const char *ruleset, size_t size, const char *fixed, size_t fixed_size,
                    char texts[KHW_STALE_TEXTS][KHW_COMPOSED_TEXT_BYTES]);
// The stale pass (learn stale). The texts come from the part's ruleset at `krs_path` and the fixed registers of the
// schema at `schema_path`. The vendor's writer assembles them. A question goes to the part for each load at each count
// of links. The rows go in the .ksc at `ksc_path`. The result is the exit code of the program
int khw_stale_run(const char *ksc_path, const char *krs_path, const char *schema_path);

// The late pass (learn late). For each load of the part's ruleset, a whole code reads the result of the load as data
// after the longest stall, with no barrier. A read that comes back with the word in the register before the load is
// late. The texts come from the part's ruleset at `krs_path` and the fixed registers of the schema at
// `schema_path`. Each row goes in the .ksc at `ksc_path`: `run answers <late> late <operation> <reads>`. The result is
// the exit code of the program
int khw_late_run(const char *ksc_path, const char *krs_path, const char *schema_path);

// The branch pass (learn branch). A whole code sets a register, branches with no guard, and sets it again at the place
// after the branch. The branch word is the self branch of the `measuring_stick` with its distance set. A distance of 0
// runs the second set, and a distance over that place skips it. The texts come as for khw_late_run, and each row goes
// in the .ksc at `ksc_path`: `run answers <taken> branch <distance> <reads>`. The result is the exit code of the
// program
int khw_branch_run(const char *ksc_path, const char *krs_path, const char *schema_path);

// The reach pass (learn reach). A whole code of the fewest registers stores one word from each thread. At each count
// below the least count that the .ksc at `ksc_path` answers, the register of the word walks down from the count. The
// highest register that answers gives the reach of the count. The texts come as for khw_late_run, and each row goes
// in that .ksc: `run answers <past> register past <count>`. The result is the exit code of the program
int khw_reach_run(const char *ksc_path, const char *krs_path, const char *schema_path);

#endif
