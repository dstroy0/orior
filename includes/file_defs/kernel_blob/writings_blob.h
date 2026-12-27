// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// writings_blob.h: the blob of a record of the run (writings_blob.oracle.tsv), one row a form and rows end to end. Each
// form of the machine file in it writes a register from registers, predicates and numbers alone
#ifndef WRITINGS_BLOB_H
#define WRITINGS_BLOB_H

#include "embed_types.h"

// the places of a row's text: the result, the first register source, and the truth table
#define WRITINGS_BLOB_RESULT '0'
#define WRITINGS_BLOB_SOURCE '1'
#define WRITINGS_BLOB_TABLE 't'

// the max register sources a row holds, each a place of its own from WRITINGS_BLOB_SOURCE on
#define WRITINGS_BLOB_SOURCES 3u

// A form: the count of its register sources past its result. Then 1 where it holds a truth table of three inputs, a
// number eight bits wide. Then its text. Its result is the place `{0}`, each register source is a place `{1}`, `{2}`
// and `{3}` in the order the form reads them, and the truth table is `{t}`. Every other operand keeps the text the
// machine file holds it with. The text has a NUL at its end within its room
typedef struct
{
    unsigned int sources;
    unsigned int table;
    char text[248];
} WritingsBlobRow;

EMBED_STATIC_ASSERT(EMBED_SIZEOF(WritingsBlobRow) == 256u, "WritingsBlobRow must be the 256 bytes of a row");

#endif
