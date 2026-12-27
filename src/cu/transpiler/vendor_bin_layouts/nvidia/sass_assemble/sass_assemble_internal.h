// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sass_assemble_internal.h: what the modules of the assembler share. They are its includes, the guard field, and the
// fields of each operand type. Also the places, labels, holders and placed forms, and the functions one
// module reads from another (sass_assemble.h).
#ifndef SASS_ASSEMBLE_INTERNAL_H
#define SASS_ASSEMBLE_INTERNAL_H

#include "../sass_assemble.h"

// the guard predicate: three bits its number and the fourth the negation
#define SASS_GUARD_FIRST 12u

#define SASS_GUARD_BITS 3u

#define SASS_GUARD_NOT 15u

// one place where a value sits: its first bit, how many bits it holds, and what one of them counts. Then 1 where the
// field holds the value with every bit inverted
typedef struct
{
    unsigned int first;
    unsigned int bits;
    unsigned int scale;
    unsigned int inverted;
} SassField;

#define SASS_DESCRIPTOR_FIELDS (EMBED_SIZEOF(s_descriptor_fields) / EMBED_SIZEOF(s_descriptor_fields[0]))

#define SASS_DESCRIPTOR_DISPLAYED 101u

// the field's value for URZ, every bit of it set
#define SASS_DESCRIPTOR_ZERO 63ULL

#define SASS_REGISTER_FIELDS (EMBED_SIZEOF(s_register_fields) / EMBED_SIZEOF(s_register_fields[0]))

#define SASS_PREDICATE_FIELDS (EMBED_SIZEOF(s_predicate_fields) / EMBED_SIZEOF(s_predicate_fields[0]))

#define SASS_IMMEDIATE_FIELDS (EMBED_SIZEOF(s_immediate_fields) / EMBED_SIZEOF(s_immediate_fields[0]))

// where the assembler placed one operand of a form: the field that its value sits in. For an address, also the field
// that its offset sits in
typedef struct
{
    SassField value;
    SassField offset;
    int has_offset;
    int by_text;
    // for a memory operand that reads a descriptor, the field its uniform register sits in
    SassField descriptor;
    int has_descriptor;
} SassPlace;

// the max labels one text names, and the longest a label's name is
#define SASS_LABELS 256u

#define SASS_LABEL_TOKEN 64u

// the max forms that match one encoding, which the reader weighs
#define SASS_HOLDERS 32u

void sass_bits_write(unsigned long long *low, unsigned long long *high, unsigned int first, unsigned int bits,
                     unsigned long long value);
unsigned long long sass_bits_read(unsigned long long low, unsigned long long high, unsigned int first,
                                  unsigned int bits);
unsigned long long sass_register_value(const char *text);
unsigned long long sass_constant_value(const char *text, unsigned long long *bank);
int sass_operand_value(const SassInstructionParts *parts, unsigned int place, unsigned long long address,
                       unsigned long long target, unsigned long long *value, unsigned long long *offset);
int sass_places_find(const SassForm *form, SassPlace *places, unsigned int *unplaced);
void sass_control_safe(const SassMachine *machine, const SassForm *form, unsigned long long *high);
// 1 where `next` names a register or a predicate that `writer` can write. Its result is its first operand and each
// predicate that it names. A register counts with the one beside it, because each can be half of a pair
int sass_result_named(const SassInstructionParts *writer, const SassInstructionParts *next);
// The least stall that the assembler writes for `operation`. It is the most that it needed in any pair that the part
// answered, and 1 at the least. An operation with no answer, a late one and a store take SASS_STALL_MAX_LEN
unsigned int sass_stall_floor(const SassMachine *machine, const char *operation);

#endif
