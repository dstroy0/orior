// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// krep_records_internal.h: what the modules of the k-file of records share (krep_records.h). It holds the includes, the
// bounds of a number and a row, and the rows of a run. It also holds the functions that one module reads from another
#ifndef KREP_RECORDS_INTERNAL_H
#define KREP_RECORDS_INTERNAL_H

#include "../krep_records.h"

#include "../../qry/qry.h"
#include "../krep_head.h"
#include "verba_scribo/verba_scribo.h"

// the max bytes a number takes, seven bits a byte
#define KREP_NUMBER_MAX 10u

// the words of a row of a file's table before the change's own numbers: the file's key, the who's two words and the
// change
#define KREP_ROW_OPENING 4u

// the words of a head row before its name: the opening, then the type, the version and the name's length
#define KREP_HEAD_WORDS (KREP_ROW_OPENING + 3u)

// The bytes that the written texts of a file grow to at max. Each is a text of the movable tier, as
// identity_internal.h takes IDENTITY_MOVABLE_MAX
#define KREP_WRITTEN_MAX (1ULL << 34u)

// the record of the run of the sequence `time`, as the call that reads the rows of a view finds it, NULL where none is.
// `context` is the caller's
typedef const QryRecord *(*KrepBaseFound)(const void *context, unsigned long long time);

unsigned int krep_half_of(const unsigned char *bytes);
void krep_half_put(unsigned char *bytes, unsigned int half);
int krep_number_read(const unsigned char *bytes, unsigned long long size, unsigned long long *at,
                     unsigned long long *value);
unsigned int krep_number_bytes(unsigned long long value);
size_t krep_number_added(char *out, size_t cap, size_t at, unsigned long long value);
unsigned long long krep_hash(const char *bytes, unsigned long long length);
unsigned long long krep_row_passed(KrepFile *file, unsigned long long key, const unsigned long long *who,
                                   unsigned int change, const unsigned long long *numbers, unsigned int count,
                                   const void *bytes, unsigned long long size, unsigned int priority);
void krep_who_words_at(const KrepFile *file, unsigned int at, unsigned long long *words);
void krep_record_row(KrepFile *file, unsigned int at, unsigned int code, const unsigned long long *words,
                     unsigned int count, const unsigned long long *who);
int krep_text_row(KrepFile *file, unsigned int number);
unsigned int krep_text_found(const KrepFile *file, const char *bytes, unsigned long long length);
unsigned long long krep_text_taken(KrepFile *file, const char *bytes, unsigned long long length);
int krep_text_span(const KrepFile *file, unsigned long long number, KrepTextSpan *span, int *written);
int krep_based(KrepFile *file, const unsigned char *bytes, unsigned long long size, unsigned long long time,
               const char **stopped);
int krep_written_begun(KrepFile *file);
int krep_rows_viewed(const unsigned char *bytes, unsigned long long size, unsigned long long key, KrepFile *view,
                     KrepBaseFound found, const void *context);

#endif
