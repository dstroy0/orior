// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// khw_machine_write_internal.h: what the modules of the machine writer share. That is its includes and the bounds of
// the pattern, the kernel and the pieces. Then the pieces, the pattern, the kernel and the machine read, and the
// functions one module reads from another
#ifndef KHW_MACHINE_WRITE_INTERNAL_H
#define KHW_MACHINE_WRITE_INTERNAL_H

#include "../../../parsers/line_read.h"
#include "../../../transpiler/transpiler_cubin_write/transpiler_cubin_write_calls.h"
#include "../../../transpiler/transpiler_sass_machine/transpiler_sass_machine_calls.h"
#include "../../kernel_blob/assembled_blob.h"
#include "../../kernel_blob/forms_blob.h"
#include "../../kernel_blob/kernel_blob.h"
#include "../../kernel_blob/writings_blob.h"
#include "../../qry/writer/qry_member.h"
#include "endian/endian.h"

// the max bytes a container takes, the max places its code contains, the bytes of one instruction, and the max
// endings the container records
#define KHW_PATTERN_BYTES 262144u

#define KHW_PLACES 256u

#define KHW_INSTRUCTION 16u

#define KHW_EXITS 64u

// the max pieces the vendor's table contains, and the longest piece and the longest column of reads in it
#define KHW_PIECES 128u

#define KHW_PIECE 32u

#define KHW_READS 256u

// the longest name of a form
#define KHW_NAME 64u

// the register number the part answers nothing at, which a form prints by the name the tree writes it under
#define KHW_REGISTER_NONE 255u

#define KHW_REGISTER_NONE_TEXT "RZ"

// the qualifiers the answers decide between where the two readings of a case differ
#define KHW_PIECE_UNSIGNED "U32"

#define KHW_PIECE_SIGNED "S32"

// what the operand of a run is, as the protocol answered it beside its place. It is a register, a pair of registers
// that an address comes through, a number, or a predicate. Then the character for each after the place in the answers
#define KHW_TYPE_REGISTER 0u

#define KHW_TYPE_ADDRESS 1u

#define KHW_TYPE_IMMEDIATE 2u

#define KHW_TYPE_PREDICATE 3u
// a run of the constant bank's operand: the offset read from the bank, and the bank, where the walks found a run of it
#define KHW_TYPE_CONSTANT 4u
// a one-bit run with no place that ties to the bit past the predicate that the form combines. The machine file
// writes it under the operand of that predicate, with the place SASS_RUN_TIED_TEXT
#define KHW_TYPE_TIED 5u
// a run with no place whose bits tell apart the operations that a listing names under one key. It prints no operand,
// and the instruction set prints the qualifier of its encoding
#define KHW_TYPE_QUALIFIER 6u

#define KHW_TYPE_CHARACTERS "ranpctq"

// the blob of the run that holds the machine file as the pass found it. The final mode begins from its forms
#define KHW_FOUND_NAME "machine_found.txt"
// the blob of the run that names the found forms that the pass lets go. The final mode takes them out of the machine
#define KHW_LEFT_NAME "machine_left.txt"

// What the protocol answered of one form, read from the answers file:
//   - the relation that each case of it answered.
//   - whether the answers read a word as signed, and whether a case of the relation let the part answer so.
//   - the encoding.
//   - the runs of bits that its operands sit in, with the place of each run in the tuple of the relation. Then what
//     its operand is.
typedef struct
{
    char relation[KHW_READS];
    int signed_read;
    int signedness_queried;
    unsigned long long low;
    unsigned long long high;
    unsigned int runs;
    unsigned int first[SASS_MACHINE_RUNS];
    unsigned int last[SASS_MACHINE_RUNS];
    unsigned int place[SASS_MACHINE_RUNS];
    unsigned int type[SASS_MACHINE_RUNS];
} KhwForm;

extern unsigned char s_pattern[KHW_PATTERN_BYTES];
extern unsigned long long s_pattern_size;
extern char s_kernel[128];
extern unsigned int s_registers;
extern unsigned char s_kernel_text[KHW_PLACES * KHW_INSTRUCTION];
extern unsigned int s_kernel_places;
extern SassMachine s_machine;

int khw_pieces_read(const char *path);
const char *khw_piece_reading(const char *type, const char *word);
// the bits `first` to `last` of the instruction `low` and `high` make (pieces.c)
unsigned long long khw_bits_read(unsigned long long low, unsigned long long high, unsigned int first,
                                 unsigned int last);
// the name of a form that the part answered `form` of, into `written`, which has room for `room` (pieces.c)
void khw_name_composed(const KhwForm *form, char *written, size_t room);
// the field that the .ksc of the part names the guard, `first` and `bits`. A predicate run inside it prints as the
// guard. A predicate run outside it prints as an operand in its order. With neither set, each predicate run is the
// guard
void khw_guard_field_set(unsigned int first, unsigned int bits);
// The vendor's instruction set that gives the qualifiers of a form of a relation that the `qualified` row reads
// (read.h). With NULL, no form takes a qualifier of the instruction set
struct TablesSetTag;
void khw_tables_set(const struct TablesSetTag *tables);
void khw_text_composed(const KhwForm *form, char *written, size_t room);
int khw_form_store(SassMachine *machine, const KhwForm *form, const char *text);
// `machine` begun for the part `part` with the forms of the `size` bytes at `found`, the machine file as the pass found
// it. These are the forms that the part answered for before the pass. Where `found` is NULL, the machine begins with
// no form. The result is 1, or 0 where the bytes do not read as a machine file
int khw_machine_begun(SassMachine *machine, const unsigned char *found, unsigned long long size, const char *part);
// The forms of `machine` that the `size` bytes at `left` name, taken out (sass_machine_form_left). Each line of them is
// `<relation> <low> <high>`, the encoding in hex. A line names the form of that relation at that encoding, and no
// other. The return is the count taken out
unsigned int khw_machine_left(SassMachine *machine, const unsigned char *left, unsigned long long size);
int khw_kernel_read(const char *path);
unsigned int khw_kernel_forms_store(void);
// the bits of the low word that hold the key of a form, as the teacher reads the key
#define KHW_KEY_BITS 12u
// The wide arrangement of the kernel, as the teacher arranges it (khw_learn_queries.c):
//   - the encoding of the frame.load form of the found machine.
//   - the bits that the load writes its destination from, then the bits that the frame.store form stores its register
//     from.
typedef struct
{
    unsigned long long load_low;
    unsigned int load_first;
    unsigned int load_last;
    unsigned int store_first;
    unsigned int store_last;
} KhwWide;
// The run of the destination of the first frame.load form of `found`, and the run of the register of the first
// frame.store form, into `wide`. The result is 1, or 0 where `found` holds no such form
int khw_wide_runs_read(const SassMachine *found, KhwWide *wide);
// The wide places of the kernel, each stored in s_machine whole, as khw_kernel_forms_store stores a place. The first
// load from `from` to the probe place `probe` loads into the low register of the pair. The store after the probe
// stores the low register. The kernel's own load and store already use the high register. The result is the count
// stored, 0 where the kernel has no place after `probe`
unsigned int khw_kernel_wide_store(const KhwWide *wide, unsigned int from, unsigned int probe);
unsigned int khw_answers_read(const char *answers, KhwForm *form, unsigned int room);
// the texts of the blob `answers` assembled against the machine file at `path` and appended as ASSEMBLED_BLOB_NAME
// (assembled_blob.h)
int khw_texts_assembled(const char *path, const char *answers);

// Each form of the machine file at `path` that writes a register from registers, predicates and numbers alone. The
// call appends one row a form (writings_blob.h) for the protocol as `answers`. 1, or 0 where the machine file does not
// read or no writer of a run runs
int khw_writings_appended(const char *path, const char *answers);

#endif
