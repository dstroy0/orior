// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// byte_corpus.c: the file as symbols, its drawn orders, and the two halves of its symbols against a null
#include "byte_corpus.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the fewest symbols that two halves come from
#define BYTE_CORPUS_ROWS_LEAST 4u
// the bytes of the suffix of a corpus, and the room for a number with its terminator
#define BYTE_CORPUS_SUFFIX 4u
#define BYTE_CORPUS_NUMBER 64u

// a symbol by its count, and the null over the corpus
typedef struct
{
    unsigned int count;
    double ratio;
} ByteCorpusRow;

ByteCorpusAnswer byte_corpus_read(const char *path, unsigned int cap, unsigned int place, ByteCorpus *corpus)
{
    unsigned long long size = 0ULL;
    *corpus = (ByteCorpus){.place = place};
    // a file of no bytes maps to nothing, and it is a corpus of no symbols
    if (!platform_file_size(path, &size))
    {
        return BYTE_CORPUS_ABSENT;
    }
    const unsigned char *const bytes = (size != 0ULL) ? platform_file_mapped(path, &size) : EMBED_NULL;
    if (bytes == EMBED_NULL)
    {
        return (size == 0ULL) ? BYTE_CORPUS_READ : BYTE_CORPUS_ABSENT;
    }
    const unsigned long long most = ((cap != 0u) && (cap < size)) ? cap : size;
    // The caller keeps the symbols past this call: the persistent tier
    corpus->symbols = (most <= 0xFFFFFFFFULL) ? (unsigned int *)platform_cell_taken(most * EMBED_SIZEOF(unsigned int),
                                                                                    place, PLATFORM_TIER_PERSISTENT)
                                              : EMBED_NULL;
    if (corpus->symbols != EMBED_NULL)
    {
        // Explicit cast to the width of a count, which the test above holds the value to
        corpus->count = (unsigned int)most;
        for (unsigned int at = 0u; at < corpus->count; at += 1u)
        {
            corpus->symbols[at] = bytes[at];
            corpus->distinct += (corpus->counts[bytes[at]] == 0u) ? 1u : 0u;
            corpus->counts[bytes[at]] += 1u;
        }
    }
    platform_file_unmapped(bytes, size);
    return (corpus->symbols != EMBED_NULL) ? BYTE_CORPUS_READ : BYTE_CORPUS_NO_ROOM;
}

void byte_corpus_released(ByteCorpus *corpus)
{
    platform_cell_released(corpus->symbols, corpus->place);
    *corpus = (ByteCorpus){.place = corpus->place};
}

void byte_corpus_shuffled(ZetaTwister *twister, unsigned int *values, unsigned int count)
{
    for (unsigned int at = count; at > 1u; at -= 1u)
    {
        const unsigned int other = twister_below(twister, at);
        const unsigned int held = values[at - 1u];
        values[at - 1u] = values[other];
        values[other] = held;
    }
}

// the larger count first, and the larger ratio where two counts are equal
static int byte_corpus_row_order(const void *left, const void *right)
{
    const ByteCorpusRow *const one = (const ByteCorpusRow *)left;
    const ByteCorpusRow *const other = (const ByteCorpusRow *)right;
    if (one->count != other->count)
    {
        return (one->count > other->count) ? -1 : 1;
    }
    return (one->ratio > other->ratio) ? -1 : ((one->ratio < other->ratio) ? 1 : 0);
}

int byte_corpus_halves(const DispersionUses *live, const DispersionUses *null, ByteCorpusHalves *halves)
{
    ByteCorpusRow rows[BYTE_CORPUS_WIDTH];
    ByteCorpusRow spare[BYTE_CORPUS_WIDTH];
    unsigned int count = 0u;
    for (unsigned int symbol = 0u; symbol < BYTE_CORPUS_WIDTH; symbol += 1u)
    {
        const double spread = dispersion_of(&live[symbol], BYTE_CORPUS_USES_LEAST);
        const double drawn = dispersion_of(&null[symbol], BYTE_CORPUS_USES_LEAST);
        if ((spread > 0.0) && (drawn != DISPERSION_NONE))
        {
            rows[count] = (ByteCorpusRow){.count = live[symbol].count, .ratio = drawn / spread};
            count += 1u;
        }
    }
    if (count < BYTE_CORPUS_ROWS_LEAST)
    {
        return 0;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = rows, .bytes = EMBED_SIZEOF(ByteCorpusRow), .scratch = spare,
                     .count = (embed_word)count, .order = byte_corpus_row_order);
    const unsigned int cut = count / 2u;
    *halves = (ByteCorpusHalves){0};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        halves->head += (at < cut) ? (rows[at].ratio / (double)cut) : 0.0;
        halves->tail += (at < cut) ? 0.0 : (rows[at].ratio / (double)(count - cut));
    }
    return 1;
}

int byte_corpus_against_null(const unsigned int *symbols, unsigned int count, unsigned int *room,
                             ByteCorpusHalves *halves)
{
    DispersionUses live[BYTE_CORPUS_WIDTH];
    DispersionUses null[BYTE_CORPUS_WIDTH];
    ZetaTwister twister;
    dispersion_counted(symbols, count, BYTE_CORPUS_WIDTH, live);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = room, .src = symbols,
               .bytes = (embed_word)count * EMBED_SIZEOF(unsigned int));
    twister_seed(&twister, BYTE_CORPUS_SEED);
    byte_corpus_shuffled(&twister, room, count);
    dispersion_counted(room, count, BYTE_CORPUS_WIDTH, null);
    return byte_corpus_halves(live, null, halves);
}

void byte_corpus_name(const char *path, int cut, char name[BYTE_CORPUS_NAME])
{
    const char *const slash =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '/');
    const char *const back =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\\');
    const char *base = (slash != EMBED_NULL) ? (slash + 1) : path;
    base = ((back != EMBED_NULL) && (back >= base)) ? (back + 1) : base;
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = base, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    embed_word kept = cut ? ((length > BYTE_CORPUS_SUFFIX) ? (length - BYTE_CORPUS_SUFFIX) : 0u) : length;
    kept = (kept < BYTE_CORPUS_NAME) ? kept : (BYTE_CORPUS_NAME - 1u);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = name, .bytes = BYTE_CORPUS_NAME, .val = 0u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = base, .bytes = kept);
}

void byte_corpus_name_put(VerbaLinea *line, const char *name, unsigned int columns)
{
    mmgr_line_put_columns(line, name, columns);
    mmgr_line_ch(line, ' ');
}

void byte_corpus_number_put(VerbaLinea *line, double value, unsigned int decimals, unsigned int columns)
{
    char cell[BYTE_CORPUS_NUMBER];
    VerbaLinea number = mmgr_line_over(cell, BYTE_CORPUS_NUMBER);
    mmgr_line_fixed(&number, value, decimals, 0u, EMBED_FALSE);
    (void)mmgr_line_finish(&number);
    byte_corpus_name_put(line, cell, columns);
}

void byte_corpus_count_put(VerbaLinea *line, unsigned int count, unsigned int columns)
{
    char cell[BYTE_CORPUS_NUMBER];
    VerbaLinea number = mmgr_line_over(cell, BYTE_CORPUS_NUMBER);
    mmgr_line_decimal(&number, count, 1u);
    (void)mmgr_line_finish(&number);
    byte_corpus_name_put(line, cell, columns);
}
