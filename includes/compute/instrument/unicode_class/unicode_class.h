// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// unicode_class.h: the script of a code point, and whether it is a letter, a mark, a number or a space.
//
// The script is the word that the Unicode name of the code point starts with. A character that several scripts share,
// such as a digit of ASCII, has none. The tables hold Unicode 16.0.0
#ifndef UNICODE_CLASS_H
#define UNICODE_CLASS_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

// The scripts, in the order of utils/maint/engine/unicode_class_tables.py, which writes their numbers
typedef enum
{
    UNICODE_SCRIPT_NONE = 0,
    UNICODE_SCRIPT_ARABIC,
    UNICODE_SCRIPT_ARMENIAN,
    UNICODE_SCRIPT_BENGALI,
    UNICODE_SCRIPT_CJK,
    UNICODE_SCRIPT_CYRILLIC,
    UNICODE_SCRIPT_DEVANAGARI,
    UNICODE_SCRIPT_ETHIOPIC,
    UNICODE_SCRIPT_GEORGIAN,
    UNICODE_SCRIPT_GREEK,
    UNICODE_SCRIPT_GUJARATI,
    UNICODE_SCRIPT_GURMUKHI,
    UNICODE_SCRIPT_HANGUL,
    UNICODE_SCRIPT_HEBREW,
    UNICODE_SCRIPT_HIRAGANA,
    UNICODE_SCRIPT_KANNADA,
    UNICODE_SCRIPT_KATAKANA,
    UNICODE_SCRIPT_KHMER,
    UNICODE_SCRIPT_LAO,
    UNICODE_SCRIPT_LATIN,
    UNICODE_SCRIPT_MALAYALAM,
    UNICODE_SCRIPT_MYANMAR,
    UNICODE_SCRIPT_ORIYA,
    UNICODE_SCRIPT_SINHALA,
    UNICODE_SCRIPT_TAMIL,
    UNICODE_SCRIPT_TELUGU,
    UNICODE_SCRIPT_THAANA,
    UNICODE_SCRIPT_THAI,
    UNICODE_SCRIPT_COUNT
} UnicodeScript;

// a set of scripts, a bit for each
#define UNICODE_SCRIPT_BIT(script_) (1u << (unsigned int)(script_))

typedef enum
{
    UNICODE_TYPE_OTHER = 0,
    UNICODE_TYPE_LETTER,
    UNICODE_TYPE_NONSPACING_MARK,
    UNICODE_TYPE_OTHER_MARK,
    UNICODE_TYPE_NUMBER
} UnicodeType;

typedef struct
{
    UnicodeScript script;
    UnicodeType type;
} UnicodeClass;

// The class of a code point. A value past the code points has no script and no type
UnicodeClass unicode_class(unsigned int point);

// 1 where the code point is a space, a line end or a separator of Unicode
int unicode_space(unsigned int point);

// 1 where the code point shows something, or is the space of ASCII. A control, a format, a separator and a code point
// with no character show nothing
int unicode_printable(unsigned int point);

// The lower case of a code point into `lower`, and the count of its code points. It is one for each but U+0130, whose
// lower case is an i and a dot above. The capital sigma gives the small one, as its form at the end of a word needs
// the word
unsigned int unicode_lower(unsigned int point, unsigned int lower[2]);

// a code point as UTF-8 into `bytes`, and the count of the bytes
unsigned int unicode_encoded(unsigned int point, char bytes[4]);

EMBED_END_DECLS
#endif
