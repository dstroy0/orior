// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_counts_dicom.h: what the slices and the series of a DICOM zip share. They are the contexts of the counts, the
// sums of a series and the cells of its work. The calls here code one slice or one volume
#ifndef EXACT_COUNTS_DICOM_H
#define EXACT_COUNTS_DICOM_H

#include "exact_counts_frames.h"

// Candidate contexts for the steps and the two modeled mantissa bits, each counted by Laplace's rule as kcr's own
// are. A step candidate keys class with the bucket, the third model's west and north lengths, the parent's length or
// the second model's context. Each then takes the step. A mantissa candidate keys class with the bucket, the lengths
// or the parent. Each then takes the length and the bit's place
#define EXACT_STEP_CANDIDATES 5u
#define EXACT_MANTISSA_CANDIDATES 3u
#define EXACT_CANDIDATES (EXACT_STEP_CANDIDATES + EXACT_MANTISSA_CANDIDATES)
#define EXACT_STEP_KEYS_BUCKET_LENGTHS (KCR_CLASSES * KCR_BUCKETS * KCR_THIRD_CONTEXTS)
#define EXACT_STEP_KEYS_LENGTHS (KCR_CLASSES * KCR_THIRD_CONTEXTS)
#define EXACT_STEP_KEYS_BUCKET_PARENT (KCR_CLASSES * KCR_BUCKETS * KCR_PARENT_LENGTHS)
#define EXACT_STEP_KEYS_LENGTHS_PARENT (KCR_CLASSES * KCR_THIRD_CONTEXTS * KCR_PARENT_LENGTHS)
#define EXACT_STEP_KEYS_SECOND (KCR_CLASSES * KCR_SECOND_CONTEXTS)
#define EXACT_MANTISSA_KEYS_BUCKET (KCR_CLASSES * KCR_BUCKETS)
#define EXACT_MANTISSA_KEYS_LENGTHS (KCR_CLASSES * KCR_THIRD_CONTEXTS)
#define EXACT_MANTISSA_KEYS_PARENT (KCR_CLASSES * KCR_PARENT_LENGTHS)

// The sums of the series that passed: F1, F2 by level with its counts, the heads, the code, kcr's bytes and the raw
// bytes
typedef struct
{
    ExactCountsBound f1;
    ExactCountsBound f2;
    unsigned long long heads;
    unsigned long long code_bits;
    unsigned long long code_bytes;
    unsigned long long kcr_bytes;
    ExactCountsBound f3;
    unsigned long long f3_heads;
    unsigned long long f3_bits;
    unsigned long long f3_bytes;
    unsigned long long token_bits;
    unsigned long long mantissa_bits;
    unsigned long long even_bits;
    unsigned long long sign_bits;
    unsigned long long even_context_bits;
    unsigned long long sign_decisions;
    // kcr's first model counted over the whole series. First each slice lifts alone, and the counts carry from slice
    // to slice. Then the series lifts as one volume, as the engine codes it, and kcr's own bytes on that volume follow
    unsigned long long carried_steps;
    unsigned long long carried_mantissas;
    unsigned long long carried_signs;
    unsigned long long volume_kcr_bytes;
    unsigned long long volume_steps;
    unsigned long long volume_mantissas;
    unsigned long long volume_even_bits;
    unsigned long long volume_signs;
    unsigned long long candidate_bits[EXACT_CANDIDATES];
    unsigned long long raw;
} ExactDicomTotals;

// kcr's binary decisions in the first model's contexts, as kcr_value_code makes them. The unary steps of a bit length
// take class, bucket and step. The two mantissa bits under the leading one take class, length and the bit above. The
// rest go at even odds. The sign takes class and its sign context
#define EXACT_TOKEN_STEPS (KCR_CLASSES * KCR_BUCKETS * KCR_TOKENS)
#define EXACT_TOKEN_MANTISSAS (KCR_CLASSES * KCR_TOKENS * 3u)
#define EXACT_TOKEN_SIGNS (KCR_CLASSES * KCR_SIGN_CONTEXTS)
// The bits that kcr codes at even odds, counted again in contexts of class, length and bit position. A count near
// the bits themselves says they are the noise's own draw. A count under them says a model has room there
#define EXACT_TOKEN_BIT_POSITIONS 32u
#define EXACT_TOKEN_EVENS (KCR_CLASSES * KCR_TOKENS * EXACT_TOKEN_BIT_POSITIONS)
#define EXACT_TOKEN_EVEN_FIRST (EXACT_TOKEN_STEPS + EXACT_TOKEN_MANTISSAS + EXACT_TOKEN_SIGNS)
#define EXACT_TOKEN_CONTEXTS (EXACT_TOKEN_EVEN_FIRST + EXACT_TOKEN_EVENS)

// Each binary context's decisions and its ones, and the bits at even odds. A context of n decisions with k ones
// codes them in ceil(log2((n + 1)! / (k! (n - k)!))) bits by Laplace's rule: the decoder counts as it goes, and so
// the code needs no sizes. That is C(n, k) and the k of n + 1 counts it spends
typedef struct
{
    unsigned long long decisions[EXACT_TOKEN_CONTEXTS];
    unsigned long long ones[EXACT_TOKEN_CONTEXTS];
    unsigned long long even;
    // the slices' decisions and ones summed over the series
    unsigned long long carried_decisions[EXACT_TOKEN_CONTEXTS];
    unsigned long long carried_ones[EXACT_TOKEN_CONTEXTS];
    // the candidates' decisions and ones, each candidate's contexts from its first, in cells of their own
    unsigned long long *candidate_decisions;
    unsigned long long *candidate_ones;
    unsigned long long first[EXACT_CANDIDATES + 1u];
} ExactDicomTokens;

// F3 in kcr's contexts: a context is the first model's class and bucket, as kcr_context_walk gives them
#define EXACT_DICOM_CONTEXTS (KCR_CLASSES * KCR_BUCKETS)

// The cells of F3. The walk gives each value's context and index in its order. The indexes then go in groups by
// context, in that order, and the decoded values take the same groups. Each context has its size, start and place
typedef struct
{
    unsigned int *context;
    unsigned long long *turn_at;
    unsigned long long *order;
    unsigned long long *identity;
    int *pool;
    unsigned long long sizes[EXACT_DICOM_CONTEXTS];
    unsigned long long decoded_sizes[EXACT_DICOM_CONTEXTS];
    unsigned long long starts[EXACT_DICOM_CONTEXTS + 1u];
    unsigned long long cursor[EXACT_DICOM_CONTEXTS];
    unsigned long long turns;
    int placing;
    int wrong;
} ExactDicomContexts;

// The cells of the series' work
typedef struct
{
    ExactFramesArith arith;
    unsigned char *volume;
    unsigned long long capacity;
    int *values;
    int *original;
    int *line;
    unsigned long long *index;
    unsigned char *bytes;
    unsigned long long bytes_capacity;
    KcrModel *model;
    ExactDicomContexts *contexts;
    ExactDicomTokens *tokens;
} ExactDicomWork;

// the reads of an archive, as the zip module takes them: the file, its size, and the bytes of a stored member
long long exact_dicom_read(const EngineFileRange *range);
long long exact_dicom_size(const char *path);
long long exact_dicom_raw(const EngineBytesRequest *request);

// the bytes of one slice through the context coder, or 0 where it refuses the slice or the slice does not read back
unsigned long long exact_dicom_kcr(ExactDicomWork *work, unsigned long long rows, unsigned long long columns);

// one slice in the contexts of the coder, in one arithmetic stream: 0, 1 where it does not read back, or 2 where a step
// does not fit
int exact_dicom_f3(ExactDicomWork *work, unsigned long long rows, unsigned long long columns, ExactDicomTotals *series);

// the bits of one part of the carried contexts, from `first`, `count` of them: 1, or 0 where a count does not fit
int exact_dicom_carried_part(ExactDicomWork *work, unsigned int first, unsigned int count, unsigned long long *bits);

// the decisions of one slice, counted by the rule of Laplace: 1, or 0 where the lift or a count does not fit
int exact_dicom_tokens(ExactDicomWork *work, unsigned long long rows, unsigned long long columns,
                       ExactDicomTotals *series);

// the series as one volume, coded and read back: 1, or 0 where a step does not fit or the volume does not read back
int exact_dicom_volume(ExactDicomWork *work, unsigned long long slices, unsigned long long rows,
                       unsigned long long columns, int is_signed, ExactDicomTotals *series);

#endif
