// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// lng_internal.h: the bounds and the types of the check of lng, and the functions of lng.c that the program and its
// test call
#ifndef LNG_INTERNAL_H
#define LNG_INTERNAL_H
#include "../../includes/file_defs/klang/klang.h"
#include "../../includes/platform/platform.h"
#include "../../includes/text/parsers/who.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "lng.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_scribo.h"

#if defined(_WIN32)
#include <windows.h>
#else
#include "../../includes/platform/posix/posix_kernel.h"
#endif

// each operator a table names apart and the operator C writes for it
#define LNG_FAMILY 9u
// the operators the check reads in the text of a form
#define LNG_CHECKED 21u
// the widths a high order type is
#define LNG_HOL_BITS 4u
// the operators the high order language writes as C writes them, with no word of its own
#define LNG_HOL_AS_C 21u
// the bytes the notes of a check grow to at max
#define LNG_NOTES_MAX (1ULL << 26u)
// the bytes of the words of one group of synonyms, joined, their terminator among them
#define LNG_GROUP_BYTES 1024u

// A key and the row it comes from. They sort in the order of the keys, and then of the rows. A run of one key then
// holds its rows in their order
typedef struct
{
    LngWord key;
    unsigned int row;
} LngKeyed;

// A key and one member of its set. They sort in the order of the keys, and then of the members, none twice. A run
// of one key is then its set
typedef struct
{
    LngWord key;
    LngWord member;
} LngPair;
void lng_refused(const char *reason);
void *lng_taken(void *cell);
unsigned long long lng_words_settled(LngWord *words, unsigned long long count);
void lng_word_kept(VerbaLinea *line);
LngWord *lng_words_taken(unsigned long long count);
const unsigned int *lng_rows_of(const LngTable *table, const char *column, const char *value, unsigned int *count);
int lng_row_targeted(const LngTable *table, unsigned int row);

#endif
