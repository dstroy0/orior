// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kqr_internal.h: what the modules of R, the .kqr's reader and writer, share (kqr.h). It holds the includes, the bounds
// of the record and the answers' names. It also holds the functions that one module reads from another
#ifndef KQR_INTERNAL_H
#define KQR_INTERNAL_H

#include "../kqr_record.h"

#include "../../../text/parsers/who.h"
#include "verba_scribo/verba_scribo.h"

// the queries a record holds at max, and no record
#define KQR_QUERIES_MAX 524288u
#define KQR_QUERY_NONE 0xffffffffu

// the words of a query's identity and answer in its record, before its answer's words or its refusal: the identity's
// seven numbers, then the answer
#define KQR_QUERY_WORDS 8u

// The words of a record that a read of the record takes at max: a query's, with its answer's words or its refusal. A
// read of a longer record takes its first words, and the record reads no word past them
#define KQR_RECORD_WORDS (KQR_QUERY_WORDS + KQR_WORDS + 1u)

// the max characters of a line of the text form read
#define KQR_LINE (1u << 20u)

int kqr_number_read(const char *text, embed_word length, int base, unsigned long long *value);
unsigned int kqr_query_at(const KqrRecord *record, const KqrIdentity *identity);
int kqr_query_noted(KqrRecord *record, const KqrIdentity *identity, unsigned int id);
void kqr_queries_forgotten(KqrRecord *record);
void kqr_text_copied(const KqrRecord *record, unsigned long long number, char *text, embed_word room);
unsigned long long kqr_text_number(KqrRecord *record, const char *text);
int kqr_query_of(const KqrRecord *record, const KrepRecord *entry, KqrQuery *query);
unsigned int kqr_query_words(KqrRecord *record, const KqrQuery *query, unsigned long long *words);
int kqr_sample_of(const KqrRecord *record, const KrepRecord *entry, KqrSample *sample);
unsigned int kqr_sample_words(KqrRecord *record, const KqrSample *sample, unsigned long long *words);
int kqr_who_put(KqrRecord *record, unsigned int at, int has_who, Who who);
unsigned int kqr_put(KqrRecord *record, unsigned int code, const unsigned long long *words, unsigned int count,
                     Who who);
void kqr_marks_written(KqrRecord *record, Who who);
int kqr_opened(KqrRecord *record, const char *member);
int kqr_sample_take(KqrRecord *record, unsigned int id);
void kqr_indexed(KqrRecord *record);

#endif
