// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// font_input.h: an input of a font program turns keys into text (font_input.c). The input is a block of the program
// (font_format.md): its key statements, its pairs, `compose hangul` and its dictionary file.
//
// An input works one of three ways. An input with `compose hangul` takes each key as a jamo, and composes the jamo
// into a syllable. An input with a dictionary keeps the keys typed as a code, and its candidates are the dictionary
// line of that code. Any other input turns its keys into signs and commits each sign as soon as it is whole.
//
// The state holds the composition, the page of candidates and the text to commit. Each key gives the bits of what
// changed. The caller sends each change to the editor as a macro of text entry (entry.h). A key that the input does not
// take goes to the view after the caller sends the changes
#ifndef FONT_INPUT_H
#define FONT_INPUT_H
#include "embed_dispatch_layout.h"
#include "font_program.h"

typedef struct FontInputCfg FontInputCfg;

// The kinds of key. A typed key gives its byte, a printable byte of ASCII. The rest are the keys that move and end a
// composition
#define FONT_INPUT_TYPED 0u
#define FONT_INPUT_SPACE 1u
#define FONT_INPUT_ENTER 2u
#define FONT_INPUT_ESCAPE 3u
#define FONT_INPUT_BACK 4u
#define FONT_INPUT_UP 5u
#define FONT_INPUT_DOWN 6u
#define FONT_INPUT_PAGE_UP 7u
#define FONT_INPUT_PAGE_DOWN 8u
#define FONT_INPUT_LEFT 9u
#define FONT_INPUT_RIGHT 10u

// The bounds of the state. The keys of one composition, and the bytes of a composition and of a commit with their end.
// Then the bytes of a line of a dictionary, the candidates of one line, and the candidates of one page
#define FONT_INPUT_RAW 32u
#define FONT_INPUT_TEXT 256u
#define FONT_INPUT_LINE 1024u
#define FONT_INPUT_ITEMS 128u
#define FONT_INPUT_PAGE 9u

// The bits of the answer of a key. The input took the key. Then the composition changed, the page of candidates
// changed, and the selection moved. Then `commit` holds a text to commit, and last, the composition let go
#define FONT_INPUT_TAKEN 1u
#define FONT_INPUT_COMPOSED 2u
#define FONT_INPUT_LISTED 4u
#define FONT_INPUT_SELECTED 8u
#define FONT_INPUT_COMMITTED 16u
#define FONT_INPUT_CANCELLED 32u

// The state of one input. The program and the place of its input. Then the keys typed and not yet signs, and the jamo
// of a Hangul syllable: its first consonant, its vowel in two parts, and its last consonant in two parts, 0 for none.
// Then the composition and the text to commit, each with its length. Last, the dictionary line of the code, each
// candidate as its place and its length in the line, the page shown, and the candidate selected on the page
typedef struct
{
    const FontProgram *program;
    unsigned int input;
    char raw[FONT_INPUT_RAW];
    unsigned int raw_length;
    unsigned int jamo[5];
    char compose[FONT_INPUT_TEXT];
    unsigned long long compose_length;
    char commit[FONT_INPUT_TEXT];
    unsigned long long commit_length;
    char line[FONT_INPUT_LINE];
    unsigned short item[FONT_INPUT_ITEMS];
    unsigned short item_length[FONT_INPUT_ITEMS];
    unsigned int items;
    unsigned int page;
    unsigned int selected;
} FontInputState;

// The dictionary of an input: the path of its file, or its bytes where they come with orior, `size` of them. The search
// reads each the same way, a line at a time
typedef struct
{
    const char *path;
    const unsigned char *bytes;
    unsigned long long size;
} FontInputSource;

// `begin` empties `state` for the input `input` of `program`.
//
// `key` gives the key of the kind `kind` to the input, with its byte in `byte` for a typed key. `source` is the
// dictionary of the input, or NULL where it has none. The answer holds the bits of what changed. A commit comes before
// the rest of the changes, and the caller sends it first.
//
// `items` gives the candidates of the page shown. `item` puts the candidate `at` of the page into `text_out` and its
// length into `length_out`
void font_input_begin(const FontInputCfg *args);
unsigned int font_input_key(const FontInputCfg *args);
unsigned int font_input_items(const FontInputCfg *args);
void font_input_item(const FontInputCfg *args);

struct FontInputCfg
{
    FontInputState *state;
    const FontInputState *state_read;
    const FontProgram *program;
    unsigned int input;
    unsigned int kind;
    char byte;
    const FontInputSource *source;
    unsigned int at;
    const char **text_out;
    unsigned long long *length_out;
};

typedef struct
{
    void (*begin)(const FontInputCfg *args);
    unsigned int (*key)(const FontInputCfg *args);
    unsigned int (*items)(const FontInputCfg *args);
    void (*item)(const FontInputCfg *args);
} FontInputNs;
EMBED_TABLE_LAYOUT(FontInputNs, begin, key, items, item);
EMBED_TABLE_STORAGE FontInputNs font_input EMBED_UNUSED = {
    .begin = font_input_begin,
    .key = font_input_key,
    .items = font_input_items,
    .item = font_input_item,
};
#endif
