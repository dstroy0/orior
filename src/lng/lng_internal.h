// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// lng_internal.h: what the files of lng share. It holds their defines and types, their state that two files
// read, and the calls that one file makes into another (lng.c)
#ifndef LNG_INTERNAL_H
#define LNG_INTERNAL_H
#include "../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "lng.h"
#include "memoria_operor/memoria_operor.h"

#include "../../includes/file_defs/klang/klang.h"
#include "../../includes/parsers/who.h"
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

// The state that more than one of the lng files reads. The file that defines each one describes it
extern const char *const g_lng_family[LNG_FAMILY][2];
extern const char *const g_lng_checked[LNG_CHECKED];
extern const char *const g_lng_hol_bits[LNG_HOL_BITS];
extern const char *const g_lng_hol_as_c[LNG_HOL_AS_C];
extern const char g_lng_matrix[];
extern const char g_lng_high_energy_matrix[];

// The calls that one of the lng files makes into another. The file that defines each one describes it
int lng_text_order(const char *left, const char *right, size_t cap);
void lng_refused(const char *reason);
void *lng_taken(void *cell);
void lng_sorted(void *elements, unsigned long long count, size_t size, int (*order)(const void *, const void *));
unsigned long long lng_words_settled(LngWord *words, unsigned long long count);
void lng_few_settled(LngFew *few);
int lng_words_same(const LngWord *left, unsigned long long left_count, const LngWord *right,
                   unsigned long long right_count);
void lng_word_kept(VerbaLinea *line);
LngWord *lng_words_taken(unsigned long long count);
void lng_keyed_sorted(LngKeyed *keyed, unsigned long long count);
unsigned long long lng_keyed_run(const LngKeyed *keyed, unsigned long long count, const char *key,
                                 unsigned long long *first);
unsigned long long lng_pairs_settled(LngPair *pairs, unsigned long long count);
unsigned long long lng_pairs_run(const LngPair *pairs, unsigned long long count, const char *key,
                                 unsigned long long *first);
const unsigned int *lng_rows_of(const LngTable *table, const char *column, const char *value, unsigned int *count);
int lng_one_of(const char *text, const char *const *texts, unsigned int count);
int lng_row_targeted(const LngTable *table, unsigned int row);
int lng_field(const char *text, size_t length, char mark, unsigned int field, size_t *start, size_t *size);

#endif
