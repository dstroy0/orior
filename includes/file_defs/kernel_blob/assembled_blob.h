// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// assembled_blob.h: the texts that the protocol passes to the vendor's writer, and the code that the writer passes
// back. Each is the blob of a record of the run (assembled_blob.oracle.tsv). The texts blob has a first line `call
// <n>`, then each text, and a line that holds only a form feed ends each text. The code blob has the number of the call
// and the count of texts. Then for each text, the count of its instructions, 0 where a line of it does not assemble,
// and its code, sixteen bytes an instruction
#ifndef ASSEMBLED_BLOB_H
#define ASSEMBLED_BLOB_H

#include "embed_types.h"

// the record's name that the protocol appends the texts under. Then the name of the code that the vendor's writer
// appends. Last, the name of the reason where the writer did not assemble the texts of a call
#define ASSEMBLED_BLOB_TEXTS_NAME "assemble.txt"

#define ASSEMBLED_BLOB_NAME "assembled.bin"

#define ASSEMBLED_BLOB_REASON "assembled_reason.txt"

// the most instructions in a text, the most texts that one call assembles, and the most bytes in one text
#define ASSEMBLED_BLOB_MAX 4096u

#define ASSEMBLED_BLOB_TEXTS 256u

#define ASSEMBLED_BLOB_TEXT_BYTES (1u << 20u)

// the head of the code blob: the number of the call, then the count of texts. The count of instructions of each text
// is four bytes
#define ASSEMBLED_BLOB_HEAD_BYTES 12u

#define ASSEMBLED_BLOB_COUNT_BYTES 4u

EMBED_STATIC_ASSERT(ASSEMBLED_BLOB_HEAD_BYTES == (EMBED_SIZEOF(unsigned long long) + EMBED_SIZEOF(unsigned int)),
                    "the code blob must open with the eight bytes of the call and the four of the count");
EMBED_STATIC_ASSERT(ASSEMBLED_BLOB_COUNT_BYTES == EMBED_SIZEOF(unsigned int),
                    "the count of a text's instructions must be the four bytes of an unsigned int");

#endif
