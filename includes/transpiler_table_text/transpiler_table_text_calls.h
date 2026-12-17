// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// transpiler_table_text_calls.h: the part of table_text.h that the platform and the shared headers under includes/ use.
// The engine includes it too
#ifndef TRANSPILER_TABLE_TEXT_CALLS_H
#define TRANSPILER_TABLE_TEXT_CALLS_H

#ifdef __cplusplus
extern "C"
{
#endif

// the table of the files the run's programs wrote (files.oracle.tsv)
#define TABLE_FILES "files"

// the table of links, each a relation between rows that one column of a row cannot contain (links.oracle.tsv)
#define TABLE_LINKS "links"

// the bytes of a file, the record of a file written whole. The writer writes it from the rows of a table keyed to the
// head row of the records of the file
#define TABLE_LINK_WRITTEN_FROM 0x1u

    // the number of the `length` bytes at `bytes` in the table of texts: their 64-bit FNV-1a hash, and 1 for a hash
    // of 0. The call adds the text as a row of the table the first time that this process numbers it. An empty text has
    // no number. The return is 0, the number that a row gives where it holds no text, and the call adds no row
    unsigned long long table_text(const void *bytes, unsigned long long length);

#ifdef __cplusplus
}
#endif

#endif
