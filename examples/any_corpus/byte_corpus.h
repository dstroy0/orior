// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// byte_corpus.h: a file with one symbol in each byte, its drawn orders, and the parts of a report. More than one
// example of this folder writes those
#ifndef BYTE_CORPUS_H
#define BYTE_CORPUS_H
#include "compute/instrument/dispersion/dispersion.h"
#include "platform/platform.h"

#include "../0_experimental/exact_zeta/zeta_shuffle.h"

// the values of a byte
#define BYTE_CORPUS_WIDTH 256u
// the seed of the drawn orders, and the fewest uses of a symbol that a dispersion takes
#define BYTE_CORPUS_SEED 0x51F7u
#define BYTE_CORPUS_USES_LEAST 32u
// the room for the name of a corpus with its terminator
#define BYTE_CORPUS_NAME 256u

// The symbols, each below BYTE_CORPUS_WIDTH, and how often each value comes. The symbols are a cell of the owner at
// `place`, which byte_corpus_released gives back
typedef struct
{
    unsigned int *symbols;
    unsigned int count;
    unsigned int counts[BYTE_CORPUS_WIDTH];
    unsigned int distinct;
    unsigned int place;
} ByteCorpus;

typedef enum
{
    BYTE_CORPUS_NO_ROOM = -1, // the pool cannot meet the cell
    BYTE_CORPUS_ABSENT = 0,   // the system does not map a file there
    BYTE_CORPUS_READ = 1
} ByteCorpusAnswer;

// the first `cap` symbols of the file at `path`, or all of them where the cap is 0
ByteCorpusAnswer byte_corpus_read(const char *path, unsigned int cap, unsigned int place, ByteCorpus *corpus);
void byte_corpus_released(ByteCorpus *corpus);

// the values in an order that a generator draws, as random.Random.shuffle of Python draws it
void byte_corpus_shuffled(ZetaTwister *twister, unsigned int *values, unsigned int count);

// how much more even the drawn order is than the corpus, over the common half of the symbols and over the rare one
typedef struct
{
    double head;
    double tail;
} ByteCorpusHalves;

// The two halves of `count` symbols against the null of the same symbols in another order. 1, or 0 where fewer than
// four symbols have the uses for a value
int byte_corpus_halves(const DispersionUses *live, const DispersionUses *null, ByteCorpusHalves *halves);

// The halves of `count` symbols against their drawn order. `room` holds as many symbols
int byte_corpus_against_null(const unsigned int *symbols, unsigned int count, unsigned int *room,
                             ByteCorpusHalves *halves);

// the name of the file at `path` with no folder before it. With `cut`, the last four bytes drop too, as ".sym" does
void byte_corpus_name(const char *path, int cut, char name[BYTE_CORPUS_NAME]);

// `name` with spaces after it up to `columns`, and one space more
void byte_corpus_name_put(VerbaLinea *line, const char *name, unsigned int columns);

// `value` to `decimals` digits with spaces after it up to `columns`, and one space more
void byte_corpus_number_put(VerbaLinea *line, double value, unsigned int decimals, unsigned int columns);

// `count` with spaces after it up to `columns`, and one space more
void byte_corpus_count_put(VerbaLinea *line, unsigned int count, unsigned int columns);

#endif
