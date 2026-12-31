// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// corpus_gate.h: a text read with a check of its script.
//
// A measurement cannot say that its input is wrong. English inside a file of Telugu is a part of what Telugu looks like
// to it. Between 1.8 and 30.0 percent of English in seven Indic texts put the two nearest languages the widest apart.
// The answer must come from outside the measurement, and it comes from the names of Unicode.
//
// The name of the file gives the language, and a table gives its scripts. A text with no language in the table passes
// with no check, and the result says so. A pass says that a text is in the script that it claims. It does not say that
// the text is what it claims to be
#ifndef CORPUS_GATE_H
#define CORPUS_GATE_H
#include "platform/platform.h"

EMBED_BEGIN_DECLS

// The least share of its own script that a text must have, in hundredths. A text below it is not the language that it
// claims
#define CORPUS_GATE_FLOOR 55u
// the share from which a text is whole, in hundredths, and no call cuts it
#define CORPUS_GATE_WHOLE 98u
// the least letters that a check needs
#define CORPUS_GATE_LETTERS 500u

typedef enum
{
    CORPUS_GATE_UNREAD = 0, // the system does not read the file, or the pool cannot meet a cell
    CORPUS_GATE_UNKNOWN,    // the table has no language for the name
    CORPUS_GATE_SHORT,      // too few letters for a check
    CORPUS_GATE_PURE,       // at the whole share or above
    CORPUS_GATE_REFUSED,    // below the floor, and the caller asked for no cut. There is no text
    CORPUS_GATE_CUT_LOW,    // below the floor, and cut to its own script
    CORPUS_GATE_CUT,        // above the floor, and cut to its own script
    CORPUS_GATE_LEFT        // above the floor, and left as it is
} CorpusGateAnswer;

// The text that the gate gives, `count` code points at `symbols`. Before a cut, `own` of its `letters` are in its own
// script. The symbols are a cell of the owner at `place`, which corpus_gate_released gives back
typedef struct
{
    CorpusGateAnswer answer;
    unsigned int *symbols;
    unsigned int count;
    unsigned int own;
    unsigned int letters;
    unsigned int place;
} CorpusGateText;

// The file, the most symbols to read from it or 0 for all, and 1 in `clean` where the gate can cut out what is foreign
typedef struct
{
    const char *path;
    unsigned int cap;
    int clean;
    unsigned int place;
    CorpusGateText *text;
} CorpusGateCfg;

// The text of the file, checked. 1 where there is a text, or 0 where the file did not read or the gate refused it
int corpus_gate_read(const CorpusGateCfg *args);
void corpus_gate_released(CorpusGateText *text);

// The check of a text that the caller read, by the name of its file at `path`. The caller sets the symbols and their
// count, and a cut writes over them. 1, or 0 where the gate refuses the text
int corpus_gate_checked(CorpusGateText *text, const char *path, int clean);

// what the gate found in the file at `path`, in one line with no line end
void corpus_gate_note_put(VerbaLinea *line, const char *path, const CorpusGateText *text);

// The scripts of the language that the name of the file gives, a bit for each, or 0 where the table has none
unsigned int corpus_gate_scripts(const char *path);

// the language that the name of the file gives, or EMBED_NULL where the table has none
const char *corpus_gate_language(const char *path);

// the count of the letters of a text that are in `scripts`, and the count of all its letters into `letters`
unsigned int corpus_gate_own(const unsigned int *symbols, unsigned int count, unsigned int scripts,
                             unsigned int *letters);

// 1 where `own` letters of `letters` are at `hundredths` of them, or above. A text with no letter reaches each share
int corpus_gate_reaches(unsigned int own, unsigned int letters, unsigned int hundredths);

// Every symbol outside `scripts` that is a letter, and every run of spaces, made one space, in place. No space stays at
// either end. The count of the symbols that stay
unsigned int corpus_gate_cut(unsigned int *symbols, unsigned int count, unsigned int scripts);

EMBED_END_DECLS
#endif
