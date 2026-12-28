// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// text_corpus.h: a folder of texts read as symbols on a line. A symbol is one code point of Unicode. A line end is one
// space, as a publisher chose the wrap and not the author. CR LF is one line end. A run of bytes that starts a
// character of UTF-8 and does not finish it is one U+FFFD.
//
// The name of a file is a prefix, a language, and the suffix ".txt". Where the names carry a number, "_" and the number
// come after the language. The texts come in the order of the bytes of their names
#ifndef TEXT_CORPUS_H
#define TEXT_CORPUS_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

// The symbols read from one text. A longer read is a different measurement, and a comparison of texts holds this fixed
#define TEXT_CORPUS_CAP 200000u
// The least symbols of a text. An estimate over fewer symbols is a measurement of the size of the sample
#define TEXT_CORPUS_LEAST 80000u
// A lexicon from Greek to English, of which 78.8 percent of the letters are Latin. It is no text of Greek
#define TEXT_CORPUS_SKIP "lang_greek_40935"
// the room for a name with its terminator
#define TEXT_CORPUS_NAME 128u
// the room for the path of a file with its terminator
#define TEXT_CORPUS_PATH 4096u
// a value past every code point, the room of a table that a code point indexes
#define TEXT_CORPUS_SYMBOLS 0x110000u

// One text: the name of its file with no suffix, the place of its language in the languages, and its symbols
typedef struct
{
    char label[TEXT_CORPUS_NAME];
    unsigned int language;
    unsigned int *symbols;
    unsigned int count;
} TextCorpusText;

typedef struct
{
    char name[TEXT_CORPUS_NAME];
} TextCorpusLanguage;

// The texts, and each language of a text once, in the order of the bytes of the names. Each array is a cell of the
// owner at `place`, which text_corpus_released gives back
typedef struct
{
    TextCorpusText *texts;
    unsigned int text_count;
    TextCorpusLanguage *languages;
    unsigned int language_count;
    unsigned int place;
} TextCorpus;

// The folder, the prefix of its files, and 1 in `numbered` where the names carry a number. `skip` is the label of a
// text to leave out, or EMBED_NULL. With 1 in `bytes` the files end in ".sym", and each byte of them is a symbol
typedef struct
{
    const char *folder;
    const char *prefix;
    int numbered;
    int bytes;
    unsigned int cap;
    unsigned int least;
    const char *skip;
    unsigned int place;
    TextCorpus *corpus;
} TextCorpusCfg;

// Every text of the folder with the prefix and at least `least` symbols, cut at `cap`. 1, or 0 where the system does
// not open the folder or a file, a name does not fit, or the pool cannot meet a cell. At 0 the corpus holds no cell
int text_corpus_read(const TextCorpusCfg *args);
// the cells of the corpus given back, and the corpus emptied
void text_corpus_released(TextCorpus *corpus);

// The bytes of a text into symbols, at max `cap` of them, into `symbols`. The count of the symbols
unsigned int text_corpus_symbols(const unsigned char *bytes, unsigned long long size, unsigned int *symbols,
                                 unsigned int cap);

// The first `cap` bytes of a file of bytes into symbols, a byte for each. A line end is one space, as in a text
unsigned int text_corpus_byte_symbols(const unsigned char *bytes, unsigned long long size, unsigned int *symbols,
                                      unsigned int cap);

// One file, and the most symbols to read from it, or 0 for all
typedef struct
{
    const char *path;
    unsigned int cap;
    unsigned int place;
    unsigned int **symbols;
    unsigned int *count;
} TextCorpusFileCfg;

// The symbols of one file into `symbols`, a cell of the owner at `place` that the caller gives back, and their count.
// 1, or 0 where the system does not map the file or the pool cannot meet the cell. At 0 there is no cell
int text_corpus_file(const TextCorpusFileCfg *args);

EMBED_END_DECLS
#endif
