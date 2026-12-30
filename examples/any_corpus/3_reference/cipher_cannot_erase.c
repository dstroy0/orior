// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: ANY-3-001
//
// A cipher cannot take away what this measurement follows, unless its key is as long as the message.
//
//   Usage:  examples/any_corpus/build_any_corpus.sh cipher_cannot_erase corpus.sym
//
// There are four operations, in the order of how much they take away. A substitution gives each symbol another name and
// moves nothing. A measurement of where symbols fall must give the same value.
//
// A key of length k that repeats sends one symbol to k symbols, by its place. The gaps split k ways, and the whole
// ciphertext can look like chance. Every k-th symbol undoes that split with no key, as one substitution made each
// coset. The mean over all k cosets loses no length, as every symbol is in just one of them.
//
// A drawn addend as long as the message is the only operation here that takes anything away.
//
// The counter is no cipher, and it shows the limit. It is as regular as a corpus can be, and no one wrote it. A claim
// about what people write must answer for it.
#include "platform/platform.h"

#include "../byte_corpus.h"

#define CIPHER_PLACE platform_place_g_program_owner
#define CIPHER_SEED 0xC10DEu
#define CIPHER_KEYS 6u
#define CIPHER_KEY_MOST 16u
#define CIPHER_STRIDE 8u

static const unsigned int s_keys[CIPHER_KEYS] = {1u, 2u, 3u, 4u, 8u, 16u};

// The corpus, the span of its symbols from the least one, and two cells of its count
typedef struct
{
    ByteCorpus corpus;
    unsigned int low;
    unsigned int span;
    unsigned int *coded;
    unsigned int *room;
} CipherCells;

// a corpus at 4 bytes a symbol, its ciphertext and the null of that
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

// the row of a transform, with how it did in `note`, or that too few symbols have the uses
static void cipher_put(VerbaLinea *line, const char *label, const unsigned int *symbols, const CipherCells *cells,
                       const char *note)
{
    ByteCorpusHalves halves;
    const int scored = byte_corpus_against_null(symbols, cells->corpus.count, cells->room, &halves);
    mmgr_line_put(line, "  ");
    byte_corpus_name_put(line, label, 28u);
    if (scored)
    {
        byte_corpus_number_put(line, halves.tail, 4u, 10u);
    }
    else
    {
        byte_corpus_name_put(line, "none", 10u);
    }
    mmgr_line_put(line, scored ? note : "too few symbols cleared the floor");
    mmgr_line_ch(line, '\n');
}

// one drawn name for each symbol, inside the span of the corpus
static void cipher_substituted(const CipherCells *cells)
{
    unsigned int table[BYTE_CORPUS_WIDTH];
    ZetaTwister twister;
    for (unsigned int at = 0u; at < cells->span; at += 1u)
    {
        table[at] = at;
    }
    twister_seed(&twister, CIPHER_SEED);
    byte_corpus_shuffled(&twister, table, cells->span);
    for (unsigned int at = 0u; at < cells->corpus.count; at += 1u)
    {
        cells->coded[at] = cells->low + table[cells->corpus.symbols[at] - cells->low];
    }
}

// a drawn key of `length` symbols that repeats, added in the span of the corpus
static void cipher_repeated(const CipherCells *cells, unsigned int length)
{
    unsigned int key[CIPHER_KEY_MOST];
    ZetaTwister twister;
    twister_seed(&twister, CIPHER_SEED);
    for (unsigned int at = 0u; at < length; at += 1u)
    {
        key[at] = twister_below(&twister, cells->span);
    }
    for (unsigned int at = 0u; at < cells->corpus.count; at += 1u)
    {
        cells->coded[at] =
            cells->low +
            (((cells->corpus.symbols[at] - cells->low) + ((length != 0u) ? key[at % length] : 0u)) % cells->span);
    }
}

// the mean of the rare half over the cosets of the stride that have one, or 0 where none has. `coset` holds one
static double cipher_cosets(const CipherCells *cells, const unsigned int *symbols, unsigned int *coset)
{
    double sum = 0.0;
    unsigned int held = 0u;
    for (unsigned int offset = 0u; offset < CIPHER_STRIDE; offset += 1u)
    {
        ByteCorpusHalves halves;
        unsigned int count = 0u;
        for (unsigned int at = offset; at < cells->corpus.count; at += CIPHER_STRIDE)
        {
            coset[count] = symbols[at];
            count += 1u;
        }
        if (byte_corpus_against_null(coset, count, cells->room, &halves))
        {
            sum += halves.tail;
            held += 1u;
        }
    }
    return (held != 0u) ? (sum / (double)held) : 0.0;
}

static void cipher_report_put(VerbaLinea *line, const CipherCells *cells, unsigned int *coset)
{
    byte_corpus_name_put(line, "  transform", 30u);
    byte_corpus_name_put(line, "rare half", 10u);
    mmgr_line_put(line, "what it did\n");
    cipher_put(line, "plaintext", cells->corpus.symbols, cells, "");
    cipher_substituted(cells);
    cipher_put(line, "substitution", cells->coded, cells, "renames the symbols and moves nothing");
    for (unsigned int at = 0u; at < CIPHER_KEYS; at += 1u)
    {
        char label[48];
        char note[48];
        VerbaLinea words = mmgr_line_over(label, EMBED_SIZEOF(label));
        mmgr_line_put(&words, "repeating key of ");
        mmgr_line_decimal(&words, s_keys[at], 1u);
        (void)mmgr_line_finish(&words);
        words = mmgr_line_over(note, EMBED_SIZEOF(note));
        mmgr_line_put(&words, "gaps split ");
        mmgr_line_decimal(&words, s_keys[at], 1u);
        mmgr_line_put(&words, " ways");
        (void)mmgr_line_finish(&words);
        cipher_repeated(cells, s_keys[at]);
        cipher_put(line, label, cells->coded, cells, note);
    }
    mmgr_line_put(line, "\n  the cosets of a repeating key of 8, which undo the splitting\n");
    cipher_repeated(cells, CIPHER_STRIDE);
    const double live = cipher_cosets(cells, cells->coded, coset);
    const double dead = cipher_cosets(cells, cells->corpus.symbols, coset);
    if ((live > 0.0) && (dead > 0.0))
    {
        mmgr_line_put(line, "  ");
        byte_corpus_name_put(line, "over 8 ciphertext cosets", 28u);
        mmgr_line_fixed(line, live, 4u, 0u, EMBED_FALSE);
        mmgr_line_put(line, "\n  ");
        byte_corpus_name_put(line, "over 8 plaintext cosets", 28u);
        mmgr_line_fixed(line, dead, 4u, 0u, EMBED_FALSE);
        mmgr_line_put(line, "\n  the two agree because each coset was enciphered by one substitution\n");
    }
    mmgr_line_ch(line, '\n');
    ZetaTwister twister;
    twister_seed(&twister, CIPHER_SEED);
    for (unsigned int at = 0u; at < cells->corpus.count; at += 1u)
    {
        cells->coded[at] =
            cells->low +
            (((cells->corpus.symbols[at] - cells->low) + twister_below(&twister, cells->span)) % cells->span);
    }
    cipher_put(line, "one time pad", cells->coded, cells, "the only one that erases anything");
    for (unsigned int at = 0u; at < cells->corpus.count; at += 1u)
    {
        cells->coded[at] = cells->low + (at % cells->span);
    }
    cipher_put(line, "counter", cells->coded, cells, "no dispersion at all. The measure declines to divide by it");
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    CipherCells cells = {0};
    char name[BYTE_CORPUS_NAME];
    if (argc < 2)
    {
        mmgr_line_put(line, "usage: cipher_cannot_erase corpus.sym\n");
        return 1;
    }
    const ByteCorpusAnswer answer = byte_corpus_read(argv[1], 0u, CIPHER_PLACE, &cells.corpus);
    if (answer == BYTE_CORPUS_ABSENT)
    {
        mmgr_line_put(line, "no corpus at ");
        mmgr_line_put(line, argv[1]);
        mmgr_line_ch(line, '\n');
        return 1;
    }
    // Each cell lasts to the end of the program and grows with the corpus: the persistent tier
    const unsigned long long room = (unsigned long long)cells.corpus.count + 1ULL;
    cells.coded =
        (unsigned int *)platform_cell_cleared(room, EMBED_SIZEOF(unsigned int), CIPHER_PLACE, PLATFORM_TIER_PERSISTENT);
    cells.room =
        (unsigned int *)platform_cell_cleared(room, EMBED_SIZEOF(unsigned int), CIPHER_PLACE, PLATFORM_TIER_PERSISTENT);
    unsigned int *const coset =
        (unsigned int *)platform_cell_cleared(room, EMBED_SIZEOF(unsigned int), CIPHER_PLACE, PLATFORM_TIER_PERSISTENT);
    if ((answer == BYTE_CORPUS_NO_ROOM) || (cells.coded == EMBED_NULL) || (cells.room == EMBED_NULL) ||
        (coset == EMBED_NULL))
    {
        mmgr_line_put(line, "  the pool cannot hold the corpus\n");
        return 1;
    }
    unsigned int high = 0u;
    cells.low = BYTE_CORPUS_WIDTH;
    for (unsigned int symbol = 0u; symbol < BYTE_CORPUS_WIDTH; symbol += 1u)
    {
        const int held = cells.corpus.counts[symbol] != 0u;
        cells.low = (held && (cells.low == BYTE_CORPUS_WIDTH)) ? symbol : cells.low;
        high = held ? symbol : high;
    }
    byte_corpus_name(argv[1], 0, name);
    mmgr_line_put(line, name);
    mmgr_line_put(line, ", ");
    mmgr_line_decimal(line, cells.corpus.count, 1u);
    mmgr_line_put(line, " symbols\n\n");
    if (cells.corpus.count == 0u)
    {
        mmgr_line_put(line, "  no symbol to encipher\n");
        return 1;
    }
    cells.span = (high - cells.low) + 1u;
    cipher_report_put(line, &cells, coset);
    return 0;
}
