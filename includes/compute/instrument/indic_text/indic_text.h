// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// indic_text.h: the scripts of India at one alphabet, and at the unit that they keep their context in.
//
// Each Indic block of Unicode holds 128 code points, and one sound has one offset in every block. The offset of a
// character says its sound, and never its script. The consonants of a block come in rows of five: unvoiced, unvoiced
// aspirated, voiced, voiced aspirated, nasal. The first of the four stops in place of all four keeps the distinctions
// that the script of Tamil keeps.
//
// A cluster is a base with every mark on it, and with each character that a virama binds to it. A letter of an alphabet
// has no marks, and it is a cluster alone
#ifndef INDIC_TEXT_H
#define INDIC_TEXT_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

// The first code point of the offsets, in the area of private use. A folded character meets no character of the source
#define INDIC_TEXT_SEAT 0xE000u

// Each Indic character of `symbols` as its offset past INDIC_TEXT_SEAT, into `aligned`. Any other character stays. With
// 1 in `folded`, each stop is also the first stop of its row
void indic_text_aligned(const unsigned int *symbols, unsigned int count, int folded, unsigned int *aligned);

// The clusters of `count` symbols into `clusters`, which has room for as many. A number names each distinct cluster,
// from 0 up in the order of the text
typedef struct
{
    const unsigned int *symbols;
    unsigned int count;
    unsigned int place;
    unsigned int *clusters;
    unsigned int *cluster_count;
    unsigned int *distinct;
} IndicTextClustersCfg;

// 1, or 0 where the pool cannot meet a cell
int indic_text_clusters(const IndicTextClustersCfg *args);

EMBED_END_DECLS
#endif
