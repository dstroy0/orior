// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// khw_write.h: the .khw written. It holds the bounds of a form, its phase of query, its places and the types of its
// operands. It holds the names that the writer passes the forms under, and what the part answered of one form. It also
// holds the forms that the vendor's writer reads and arranges, and the machine file that a pass keeps
#ifndef KHW_WRITE_H
#define KHW_WRITE_H

#include "../../../parsers/line_read.h"
#include "../../../transpiler/transpiler_frame_relation/transpiler_frame_relation_calls.h"
#include "../../../transpiler/transpiler_ladder/transpiler_ladder_calls.h"
#include "../../../transpiler/transpiler_wide_relation/transpiler_wide_relation_calls.h"
#include "../../qry/writer/qry_member.h"
#include "../../vendor_writer_run.h"

// the max runs a form's operands sit in, and the max forms the part answers for
#define KHW_RUNS 32u

#define KHW_FORMS 16384u

// how far the queries of a form went, so that a pass queries only what a cross-check read before it:
//   - a discovered form has only its relation.
//   - a turned form has the runs that its turns found, but not which runs carry a register.
//   - a classified form has the operand runs that its register-runs kept.
//
// A widening carries only a classified form. A turns pass carries only a discovered form, and a register pass only a
// turned form
#define KHW_PHASE_DISCOVERED 0u

#define KHW_PHASE_TURNED 1u

#define KHW_PHASE_CLASSIFIED 2u

// a frame form can have register-runs with no run at a place of the tuple of its relation. Such a form answered no
// relation that it holds a field of. It is void. No pass queries it again, and the vendor arranges it nowhere. The
// working set keeps it, so that no pass puts it again
#define KHW_PHASE_VOID 3u

// the place of a run that carries no word of the tuple of the relation, and the text that the answers write for it
#define KHW_PLACE_NONE 0xffffffffu

#define KHW_PLACE_NONE_TEXT "-"

// the place of the not bit where a guarded read has none. It is past the 128 bits of an instruction
#define KHW_NOT_NONE 128u

// what the operand of a run is, which the code keeps beside its place. It is a register, a pair of registers that an
// address comes through, a number, or a predicate. Then the character for each after the place in the answers and the
// working set
#define KHW_TYPE_REGISTER 0u

#define KHW_TYPE_ADDRESS 1u

#define KHW_TYPE_IMMEDIATE 2u

#define KHW_TYPE_PREDICATE 3u
// a run of the constant bank's operand: the offset read from the bank, and the bank, where the walks found a run of it
#define KHW_TYPE_CONSTANT 4u
// a one-bit run with no place that ties to the bit past the predicate that the form combines. The two turned
// together answer as the form does on a true case and on a false case (khw_ties_read)
#define KHW_TYPE_TIED 5u
// a run with no place whose bits tell apart the operations of one key. Bit 79 tells LDG.E.CONSTANT from LDG.E in this
// way. The part can answer the two alike, and the run keeps them two forms
#define KHW_TYPE_QUALIFIER 6u

#define KHW_TYPE_CHARACTERS "ranpctq"

// the name of the relation of a form in the answers file, from which the writer of the vendor names it
#define KHW_READS_LADDER "ladder."

// the blob of the run the vendor's writer appends what it printed each time it ran in. The kernel it reads
// out of the container is KERNEL_BLOB_NAME (kernel_blob.h)
#define KHW_MACHINE_NAME "machine.txt"

// the blobs of the run that hold the forms. One holds the forms that the part answered for, which the writer of the
// vendor names and arranges. The other holds the working set that the passes of the split hand each other
#define KHW_FORMS_NAME "forms.txt"

#define KHW_WORK_NAME "forms_work.txt"

// the blob of the run that holds the machine file as the pass found it (khw_machine_kept). The final mode of the
// writer of the vendor begins from its forms
#define KHW_FOUND_NAME "machine_found.txt"

// the blob of the run that names the forms of the found machine file that the pass lets go. The final mode of the
// writer of the vendor takes them out of the machine before it stores the answers
#define KHW_LEFT_NAME "machine_left.txt"

// A form of the found machine file that the pass lets go: its encoding and the name of its relation
typedef struct
{
    unsigned long long low;
    unsigned long long high;
    char relation[64];
} KhwLeft;

// What the part answered of one form:
//   - the relation that each case of it answered.
//   - whether the part read the words of the case in the order of the host, or the other way round.
//   - whether the answers read a word as signed.
//   - the runs of bits that its operands sit in, with the place that each run writes or reads.
typedef struct
{
    unsigned long long low;
    unsigned long long high;
    unsigned int anchor;
    int swapped;
    int signed_read;
    int signedness_queried;
    unsigned int runs;
    unsigned int first[KHW_RUNS];
    unsigned int last[KHW_RUNS];
    // each run's place in the relation's tuple, the words in their order and then the answer, KHW_PLACE_NONE where
    // the part answered it none
    unsigned int place[KHW_RUNS];
    // what each run's operand is, one of KHW_TYPE_*
    unsigned int type[KHW_RUNS];
    // the frame relation that the form answered, FRAME_RELATION_COUNT where it answered the `anchor` of the ladder.
    // Then the read of the relation. That is the word that a load reads, the word of the register that a store stores,
    // or the constant of a number
    unsigned int frame;
    unsigned long long reading;
    // the wide relation that the form answered in its two questions, the low word and the high word. The form is wide
    // only where its `anchor` is LADDER_ANCHOR_COUNT and its `frame` is FRAME_RELATION_COUNT. Else no read uses this
    // field, and a form with a cleared record keeps the relation of its anchor
    unsigned int wide;
    // the count of the relation read's candidates that survived the gate, its reading (Q11)
    unsigned int survivors;
    // how far the queries of the form went, one of KHW_PHASE_*
    unsigned int phase;
} KhwAnswered;

#define LADDER_TEXT(name_, text_, words_, measured_) text_,

static const char *const s_anchor_text[] = {LADDER_ANCHORS(LADDER_TEXT)};

#undef LADDER_TEXT

extern const char *s_path;
extern const char *s_part;
extern const char *s_layout;
extern const char *s_mnemonics;
extern const char *s_machine_writer;
extern KhwAnswered s_named[KHW_FORMS];
extern unsigned int s_names;

int khw_answers_written(void);
int khw_forms_work_written(void);
// The `count` forms at `left`, passed to the run as KHW_LEFT_NAME. Each is a line `<relation> <low> <high>`, the
// encoding in hex. The result is 1, or 0 with the reason printed
int khw_forms_left_written(const KhwLeft *left, unsigned int count);
int khw_vendor_run(const char *mode, const char *answers);
unsigned int khw_forms_read(const char *name);

// The machine file at `path` as the pass finds it, kept before the file of the gate takes its place. In a run, the
// call also appends it to the run as KHW_FOUND_NAME. The result is 1, or 0 where neither the run nor the disk holds
// it. It is -1 where the run did not take the blob
int khw_machine_kept(const char *path);

// The probe of a guarded read, `low` and `high`, with the predicates of a form of the machine file that the pass keeps
// (khw_predicates_listed). The operation key is the first `key_bits` bits of the instruction. The place of the not bit
// goes into `not_place`. The result is 1, or 0 where the pass keeps no machine file or no form has the key. Then the
// probe stays as it was, and `not_place` is KHW_NOT_NONE
int khw_predicates_kept(unsigned int key_bits, unsigned long long *low, unsigned long long *high,
                        unsigned int *not_place);

// The bit `not_place` of the instruction `low` and then `high`, turned. A guarded read that answers no relation puts
// its seed again with the not bit turned (khw_predicates_listed). The result is 1, or 0 where `not_place` is
// KHW_NOT_NONE, and the instruction stays as it was
int khw_not_turned(unsigned int not_place, unsigned long long *low, unsigned long long *high);

// What a clean run of the writer of the vendor in `mode` left at the machine file. The final mode arranges the forms
// that the part answered for. The gate mode and the costs mode put the places of the kernel there
void khw_machine_arranged(const char *mode);

// The machine file at `path` filed again as the pass found it. The call does this where the last run of the writer of
// the vendor put the places of the kernel there. A pass that found no machine file files nothing. The result is 1, or
// 0 where the bytes did not go in
int khw_machine_settled(const char *path);
const char *khw_relation_named(const KhwAnswered *answered, int with_reading, char *written, size_t room);
// 1 where `answered` is a wide form: no relation of the ladder, no frame relation, and a wide relation
static inline int khw_form_is_wide(const KhwAnswered *answered)
{
    return (answered->anchor == (unsigned int)LADDER_ANCHOR_COUNT) &&
           (answered->frame == (unsigned int)FRAME_RELATION_COUNT) &&
           (answered->wide < (unsigned int)WIDE_RELATION_COUNT);
}
// 1 where `answered` is a wide form of a relation of the frame in two words: the load, the store or the parameter
static inline int khw_form_is_wide_frame(const KhwAnswered *answered)
{
    return khw_form_is_wide(answered) && wide_frame(answered->wide);
}
int khw_runs_read(KhwAnswered *answered, const char *text);
// One line of the forms of a run into `answered`: a line of the working set, `<phase> <swapped> <relation> ...`, or a
// line of the answers of the vendor, `<relation> ...`. The relation reads back to its anchor, its frame relation and
// its read, or its wide relation. The result is 1, or 0 where the line is not a form
int khw_form_line_answered(const char *line, KhwAnswered *answered);
// One form line of the machine file into `answered`: `form <operation> <types> 0x<low> 0x<high> <runs> <relation>
// <signed> <text>`. The relation reads back as khw_form_line_answered reads it. The type of each run comes from its
// operand in the types, and a tied run takes KHW_TYPE_TIED. The phase becomes KHW_PHASE_CLASSIFIED. The line gives no
// read order, and the form reads its words in order. The result is 1, or 0 where the line is no form with a run
int khw_machine_form_answered(const char *line, KhwAnswered *answered);
// The next form of the machine file that the pass keeps (khw_machine_kept), from `at` on, into `answered`
// (khw_machine_form_answered). `at` moves past its line. The result is 1, or 0 where no form follows or the pass keeps
// no machine file
int khw_form_kept_next(unsigned long long *at, KhwAnswered *answered);
// The run of the first form of the machine file whose relation is `relation`, such as `frame.load`, at the tuple place
// `place`. The machine file is `size` bytes at `bytes`. The call gives the encoding of the form, and the first and last
// bit of the run. The result is 1, or 0 where no form has that relation and a run at that place
int khw_frame_run_listed(const unsigned char *bytes, unsigned long long size, const char *relation, unsigned int place,
                         unsigned long long *low, unsigned long long *high, unsigned int *first, unsigned int *last);
// khw_frame_run_listed over the machine file that the pass keeps (khw_machine_kept). 0 where the pass keeps none
int khw_frame_run_kept(const char *relation, unsigned int place, unsigned long long *low, unsigned long long *high,
                       unsigned int *first, unsigned int *last);
// Every untied run of the first form of the machine file whose relation is `relation`. The call gives the encoding of
// the form. For each run, at max KHW_RUNS of them, it gives the first bit, the last bit, the tuple place and the type.
// The type is KHW_TYPE_ADDRESS for a run of an address operand, and KHW_TYPE_REGISTER for any other. The return is the
// count of runs, or 0 where no form has that relation
unsigned int khw_frame_runs_listed(const unsigned char *bytes, unsigned long long size, const char *relation,
                                   unsigned long long *low, unsigned long long *high, unsigned int *first,
                                   unsigned int *last, unsigned int *place, unsigned int *type);
// khw_frame_runs_listed over the machine file that the pass keeps (khw_machine_kept). 0 where the pass keeps none
unsigned int khw_frame_runs_kept(const char *relation, unsigned long long *low, unsigned long long *high,
                                 unsigned int *first, unsigned int *last, unsigned int *place, unsigned int *type);
int khw_form_listed(const unsigned char *bytes, unsigned long long size, unsigned long long low,
                    unsigned long long high);
int khw_predicates_listed(const unsigned char *bytes, unsigned long long size, unsigned int key_bits,
                          unsigned long long *low, unsigned long long *high, unsigned int *not_place);

#endif
