// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// forms_blob.h: the forms of the machine file that answered a relation. It is the blob of a record of the run
// (forms_blob.oracle.tsv): one row a form, rows end to end
#ifndef FORMS_BLOB_H
#define FORMS_BLOB_H

#include "embed_types.h"

// the record's name the vendor's writer appends the forms under
#define FORMS_BLOB_NAME "forms_blob"

// a form: the low and high words of its encoding, and 1 where the reader read its relation as signed. Then its
// relation and its text as the writer places its operands, each with a NUL at its end within its room
typedef struct
{
    unsigned long long low;
    unsigned long long high;
    unsigned int signed_read;
    char relation[60];
    char text[176];
} FormsBlobRow;

EMBED_STATIC_ASSERT(EMBED_SIZEOF(FormsBlobRow) == 256u, "FormsBlobRow must be the 256 bytes of a row");

#endif
