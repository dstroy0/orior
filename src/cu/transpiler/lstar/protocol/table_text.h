// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// table_text.h: a text a row of a table of the run names, numbered in the run's table of texts (texts.oracle.tsv)
#ifndef TABLE_TEXT_H
#define TABLE_TEXT_H

#include "../../../../../includes/compute/transpiler/transpiler_table_text/transpiler_table_text_calls.h"

#ifdef __cplusplus
extern "C"
{
#endif

// the table of texts, the name that its rows go under
#define TABLE_TEXTS "texts"

// the max columns a row contains
#define TABLE_ROW_COLUMNS 32u

// the folder of the oracles of the run's own tables, from the top of the tree
#define TABLE_ORACLES "src/cu/transpiler/lstar/protocol"

// the oracle of the rows of a k-file's table, from the top of the tree
#define TABLE_KFILE_ROWS "includes/file_defs/krep/krep_records.oracle.tsv"

// the folder of the k-files' oracles, each `<type>/<type>.oracle.tsv` in it, from the top of the tree
#define TABLE_KFILE_ORACLES "includes/file_defs"

#ifdef __cplusplus
}
#endif

#endif
