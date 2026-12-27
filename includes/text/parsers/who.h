// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// who.h: the who of a write, as numbers in place of names. The number that the who table gives the source, and the
// line in it. The number that it gives the program's own source, and the time on the one clock of the run. Its two
// words are first the source, the line and the program, sixteen bits each above sixteen of 0, and then the time. Its
// code is the two words in hex
#ifndef WHO_H
#define WHO_H

#include "embed_types.h"

#ifdef __cplusplus
extern "C"
{
#endif

// the who table, from the top of the tree: a line a source, its number in hex and its path from the top
#define WHO_TABLE "utils/maint/who/who.tsv"

// the hex digits of a who's code
#define WHO_CODE_CHARACTERS 32u

    typedef struct
    {
        unsigned int source;
        unsigned int line;
        unsigned int program;
        unsigned long long time;
    } Who;

    // the who of the code at line `line` of the source `file`, as __FILE__ and __LINE__ give them, in this program. The
    // time is now on the one clock of the run. A number that the table does not give is 0
    Who who_here(const char *file, unsigned int line);

// the who of the code this is in
#define WHO_HERE who_here(__FILE__, (unsigned int)__LINE__)

    // `who` as its two words, into `words`
    void who_words(Who who, unsigned long long *words);

    // the who the two words `words` carry
    Who who_of_words(const unsigned long long *words);

    // `who`'s code into `code`, which has room for `room`, WHO_CODE_CHARACTERS hex digits and its end; empty where it
    // does not fit
    void who_code(Who who, char *code, embed_word room);

    // the code `code` read back into `who`: 1, or 0 where it is not WHO_CODE_CHARACTERS hex digits
    int who_read(const char *code, Who *who);

    // `who` named into `text`, which has room for `room`. The name holds the path of the source from the top of the
    // tree, and the line. Then it holds the source of the program, and the time on the clock of the run in nanoseconds.
    // A `-` stands for a number that the table does not give. The return is 1, or 0 where it does not fit
    int who_named(Who who, char *text, embed_word room);

#ifdef __cplusplus
}
#endif

#endif
