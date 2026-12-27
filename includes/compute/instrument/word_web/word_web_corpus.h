// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// word_web_corpus.h: the word web of a corpus, an instrument. It joins the forms of a corpus by three types of edge.
// The rows give each edge, and no list by hand gives any. A concept edge joins two forms that share a concept key. The
// caller gives those keys: a content word of a gloss for a text, a tag or a word of a header for a file.
//
// A shape edge joins two forms that share a leading or a trailing run of WORD_WEB_SHAPE_RUN units. A shared root or
// affix shows there. A context edge joins two forms of one group, such as a section of a story or the members of a
// file.
//
// The compiler's word web (src/cu/transpiler/rmc/word_web.h) is a different thing. It holds operations as trees, and
// this web holds a corpus as a graph.
//
// The web counts an edge once for each group that joins its two forms. Two forms that share two content words have an
// edge of 2. The counts are exact integers. The profile of the web is those counts over their sum, kept as two
// integers. The first web was utils/maint/data/salishan/word_web/word_web.py, and this one writes its tables byte for
// byte
#ifndef WORD_WEB_CORPUS_H
#define WORD_WEB_CORPUS_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

// The units of a shared run. Four characters make a morpheme and still catch the short roots. At two, every word with a
// schwa joins every other one, and the web becomes one node
#define WORD_WEB_SHAPE_RUN 4u
// The most forms that a group of context joins. A group of n forms makes n (n - 1) / 2 edges, and one section of a
// story can hold a hundred forms. A larger group joins none, which keeps one long section below the concept edges
#define WORD_WEB_CONTEXT_MOST 24u

// the types of edge, in the order of their names. The table that the web writes keeps that order
#define WORD_WEB_CONCEPT 0u
#define WORD_WEB_CONTEXT 1u
#define WORD_WEB_SHAPE 2u
#define WORD_WEB_TYPES 3u

// A unit of a run is a byte for a file, and a character of UTF-8 for a text. A byte that leads no well-formed character
// is a character of its own, as utf8_character reads it
#define WORD_WEB_UNIT_BYTE 0u
#define WORD_WEB_UNIT_UTF8 1u

// One row of the corpus: its form, the group of context that it sits in, and its concept keys. The keys are
// `concept_count` ids from `concept_at` of the caller's list. The ids are the caller's own, and equal ids are one key
typedef struct
{
    const unsigned char *form;
    unsigned int length;
    unsigned int context;
    unsigned int concept_at;
    unsigned int concept_count;
} WordWebRow;

// A distinct form of the web. The forms come in the order of their bytes, which for UTF-8 is the order of their code
// points
typedef struct
{
    const unsigned char *text;
    unsigned int length;
} WordWebForm;

// An edge between the forms `first` and `second` of the web, `first` below `second`, and the count of its groups
typedef struct
{
    unsigned int first;
    unsigned int second;
    unsigned int type;
    unsigned int seen;
} WordWebEdge;

// The web: its forms and its edges, in the order of first, then second, then type. Each array is a cell of the owner
// at `place`, which word_web_released gives back
typedef struct
{
    WordWebForm *forms;
    unsigned int form_count;
    WordWebEdge *edges;
    unsigned long long edge_count;
    unsigned long long seen[WORD_WEB_TYPES];
    unsigned int place;
} WordWeb;

typedef struct
{
    const WordWebRow *rows;
    unsigned int row_count;
    const unsigned int *concepts;
    unsigned int unit;
    unsigned int place;
    WordWeb *web;
} WordWebCfg;

// The web of the rows into `web`, its cells taken for the owner at `place`. 1, or 0 where the pool cannot meet a cell,
// a row has no form or `unit` is neither unit. At 0 the web holds no cell
int word_web_joined(const WordWebCfg *args);
// the cells of the web given back, and the web emptied
void word_web_released(WordWeb *web);

EMBED_END_DECLS

#endif
