// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef BENCH_CORPORA_H
#define BENCH_CORPORA_H

#include "embed_types.h"

typedef enum
{
    CORPUS_UNIFORM = 0,
    CORPUS_SKEWED = 1,
    CORPUS_PERIODIC = 2
} CorpusType;

void bench_build_bytes(embed_u8 *bytes, embed_word length, CorpusType type, embed_u64 seed);

const char *bench_corpus_name(CorpusType type);

double bench_collision_entropy(const embed_u8 *corpus, embed_word length, embed_word *distinct);

typedef struct
{
    embed_word period;
    double agreement;
    double at_chance;
    double margin;
} BenchPeriod;

BenchPeriod bench_recover_period(const embed_u8 *corpus, embed_word length);

#define BENCH_LONGEST_LAG 64u

double bench_predicted_rate(double entropy, double anchors);

#endif
