// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// The part's instructions as the cell's probes read them back, and one instruction's text in its parts
#ifndef SASS_MACHINE_H
#define SASS_MACHINE_H

#include "../../../../../includes/compute/transpiler/transpiler_sass_machine/transpiler_sass_machine_calls.h"
#include "embed_types.h"

// A form is an operation with its modifiers. For each printed operand, it also has the type of thing that the operand
// is and its mark (- or ~ on a register, ! on a predicate). Two instructions of one form differ only in the values that
// their operand fields hold. The assembler builds every instruction of a form from the encoding that the probe first
// saw it with (sass_assemble.h).
//
// The program does not guess which bits carry which operand. The probe of the cell turns each of the 128 bits of the
// form over one at a time, and disassembles all 129 encodings. It records the runs of bits that changed a printed
// operand, and those runs are the fields of the form. A match of an operand to a field by the value of the base there
// is not enough. A field that the operation does not use holds 0, and a register or predicate numbered 0 matches it.
//
// The own file of a part is <part>.khw beside its rulesets (includes/file_defs/khw). Its first line is `forms 2`, then
// `part <name>`, then one line for each form:
//
//     form <operation> <type><mark>,... <low> <high> <operand>:<first>-<last>:<place>;... <relation> <signed>
//          <the instruction as the probe saw it>
//
// all on one line. `<low>` and `<high>` are the two 64-bit words of the instruction in hex, low first, as a listing
// prints them. The runs are the bits that change each operand, by the place of the operand in the printed text.
//
// The `<place>` of a run is where its operand is in the tuple of the relation. The tuple has the words in their order,
// then the answer, as 1,1 -> 2 satisfies them (ladder.h). It is - where the part answered it none. `<relation>` is the
// relation that every case of the form answered, and `<signed>` is 1 where the answers read a word as signed. Both are
// - where the program queried no relation for the form. A file at `forms 1` holds no place, relation or sign, and reads
// as - in each.

// the text that the file writes in the place of a tied run. A tied run has no place
#define SASS_RUN_TIED_TEXT "!"

// the last register a machine uses where the part has not answered which it is: every number is the code's
#define SASS_MACHINE_UNANSWERED 0xffffffffu

// the encoding of EXIT as `machine` contains it, or 0 where it contains none. A cubin names the offset of every exit in
// its own section, and whatever writes one finds them by this
unsigned long long sass_exit_encoding(const SassMachine *machine);

// the bits of the scheduler above the operation, which no listing prints. First the stall, the yield, and a write
// barrier where the result comes back late. Then a read barrier where the part reads an operand late, the wait over six
// barriers and the reuse flags. A barrier field of 7 sets none
#define SASS_STALL_FIRST 105u
#define SASS_YIELD_FIRST 109u
#define SASS_WRITE_BARRIER_FIRST 110u
#define SASS_READ_BARRIER_FIRST 113u
#define SASS_WAIT_FIRST 116u
#define SASS_REUSE_FIRST 122u
#define SASS_BARRIER_NONE 7u
// the longest stall the four bits of the stall field represent, and the wait field set to every one of the six barriers
#define SASS_STALL_MAX_LEN 15u
#define SASS_WAIT_EVERY 0x3fu
// the bits of the low word that name an operation and its operands' types, its operation key
#define SASS_OPERATION_MASK 0xfffULL

// how the scheduler tracks the result of an operation, a property of the operation and not of one encoding of it. The
// result is ready after a fixed count of cycles, or back late behind a write barrier that its readers wait on. Else it
// is a store whose operands the part reads late behind a read barrier, and the next writer of those registers waits on
// it.
//
// NVIDIA's compiler gives every late operation a write barrier and every store a read barrier over the CUDA sources of
// the tree (monolith_scheduler.md). A barrier counts its producers, and a wait on it waits until all of them are back.
// A late result with no barrier goes into a queue behind another result of the same operation from the same unit. The
// results come back in their order
enum SassSchedule
{
    SASS_SCHEDULE_FIXED = 0,
    SASS_SCHEDULE_LATE = 1,
    SASS_SCHEDULE_STORE = 2
};

// 1 where the encoding whose high word is `high` sets the barrier whose field starts at `first`,
// SASS_WRITE_BARRIER_FIRST or SASS_READ_BARRIER_FIRST. Then the result or an operand comes back late, and the waits on
// it wait on that barrier
int sass_barrier_set(unsigned long long high, unsigned int first);

// the schedule of `operation`, with its modifiers, read from its name before the first dot. An operation that the part
// answered late in `machine` is SASS_SCHEDULE_LATE too. Through `soonest` goes the fewest cycles between a fixed result
// and an instruction that reads it. The part gave it for that operation on the run channel, as `machine` holds it. An
// operation that the part did not answer for, a late result, and a store leave SASS_STALL_MAX_LEN there
unsigned int sass_operation_schedule(const SassMachine *machine, const char *operation, unsigned int *soonest);

// the fewest cycles between `writer` and an instruction of the operation `reader` that reads its result, as the part
// answered for that pair. SASS_STALL_MAX_LEN where the part did not answer the pair
unsigned int sass_pair_soonest(const SassMachine *machine, const char *writer, const char *reader);

// the schedule of `operation` from its name before the first dot alone: SASS_SCHEDULE_LATE, SASS_SCHEDULE_STORE, or
// SASS_SCHEDULE_FIXED. It reads no machine. The run channel reads a probe's schedule by it, as the carrier does
unsigned int sass_operation_schedule_named(const char *operation);

// the form of `parts`, the last of its shape, or EMBED_NULL where the machine contains none
const SassForm *sass_machine_form(const SassMachine *machine, const SassInstructionParts *parts);

// the last form of the shape of `parts` that stands before the form `before` in `machine`. EMBED_NULL for `before`
// reads the whole machine. The return is EMBED_NULL where no form of the shape stands before it
const SassForm *sass_machine_form_before(const SassMachine *machine, const SassInstructionParts *parts,
                                         const SassForm *before);

#endif
