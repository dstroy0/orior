// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// part_fields.h: the fields of the instruction word and the fixed registers that the .ksc of the part gives. The path
// of the .ksc is static state of part_fields.c, and each call reads the file as it is now
#ifndef CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_PART_FIELDS_H
#define CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_PART_FIELDS_H
#include "khw_learn_internal.h"

// the most fields of the instruction word that one read lists
#define KHW_FIELDS 32u

// the .ksc at `ksc_path`, the one that each call after this reads
void khw_part_fields_begun(const char *ksc_path);
// the width of a register field, as khw_register_bits reads it from the .ksc
unsigned int khw_part_register_bits(void);
// The field `name` of the instruction word as the .ksc of the part gives it, `field <name> <first> <bits>`. The return
// is 1 with its first bit and its width, or 0 where the .ksc gives none
int khw_field_read(const char *name, unsigned int *first, unsigned int *bits);
// The narrowest field of the instruction word, as the .ksc of the part gives them, that holds the bits `first` to
// `last`. The return is 1 with its name, into `name` of `room` bytes, its first bit and its width. It is 0 where the
// .ksc gives none that does
int khw_field_covering(unsigned int first, unsigned int last, char *name, embed_word room, unsigned int *field_first,
                       unsigned int *field_bits);
// The fields of the instruction word that the .ksc of the part gives, each with its first bit and its width. They go
// into `first` and `bits`, which have room for `room`. The return is their count
unsigned int khw_fields_listed(unsigned int *first, unsigned int *bits, unsigned int room);

#endif
