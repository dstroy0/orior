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

// a set of texts for each key of a set: the set of `key` contains the keys, and `set` the set of each at its place
typedef struct
{
    LngList key;
    LngList *set;
    unsigned int room;
} LngSets;

// The state that more than one of the lng files reads. The file that defines each one describes it
extern const char *const g_lng_family[LNG_FAMILY][2];
extern const char *const g_lng_checked[LNG_CHECKED];
extern const char *const g_lng_hol_bits[LNG_HOL_BITS];
extern const char *const g_lng_hol_as_c[LNG_HOL_AS_C];
extern const char g_lng_matrix[];
extern const char g_lng_high_energy_matrix[];

// The calls that one of the lng files makes into another. The file that defines each one describes it
int lng_text_order(const char *left, const char *right, size_t cap);
char *lng_copy(const char *text, size_t length);
int lng_set_has(const LngList *set, const char *text);
LngList *lng_sets_at(LngSets *sets, const char *key);
const LngList *lng_sets_get(const LngSets *sets, const char *key);
void lng_sets_free(LngSets *sets);
int lng_one_of(const char *text, const char *const *texts, unsigned int count);
int lng_row_targeted(const LngTable *table, unsigned int row);
int lng_field(const char *text, size_t length, char mark, unsigned int field, size_t *start, size_t *size);

#endif
