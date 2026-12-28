// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// protein_files.h: the models that the examples of this folder read, the runs of one of them, and the parts of a
// report.
//
// The files come by utils/maint/data/fetch/fetch_proteins.py: a model as build/corpora/pdb_CODE.txt, and its record and
// the rules in build/rama. No program here asks the archive for anything
#ifndef PROTEIN_FILES_H
#define PROTEIN_FILES_H
#include "compute/instrument/protein_model/protein_model.h"
#include "platform/platform.h"

#define PROTEIN_PLACE platform_place_g_program_owner
#define PROTEIN_MODELS "build/corpora"
#define PROTEIN_RULES "build/rama"
#define PROTEIN_FETCH "Run utils/test/harness.py corpora fetch proteins.\n"
#define PROTEIN_PATH 128u
// the models that differ in size, in the count of their chains and in shape
#define PROTEIN_NAMED 6u
// the room for a code of the Protein Data Bank with its terminator
#define PROTEIN_CODE 16u
#define PROTEIN_CELL 48u

extern const char *const protein_named[PROTEIN_NAMED];

// the seed of every drawn order of these examples
#define PROTEIN_SEED_DRAW 0x51F7u

// The text of a file with zeros after it, a cell that protein_text_released gives back. `atoms` is the count of the
// atoms in it
typedef struct
{
    char *text;
    unsigned long long size;
    unsigned int atoms;
} ProteinText;

// The text of the file at `path`. 1, or 0 where it is not there or the pool cannot meet the cell
int protein_text_read(const char *path, ProteinText *text);
void protein_text_released(ProteinText *text);

// The model with a code. 1, or 0 with a line for the reader where `line` is not EMBED_NULL
int protein_model_read(VerbaLinea *line, const char *code, ProteinText *model);

// Room for the points and the runs of a model in one cell, which protein_runs_released gives back. 1, or 0 where the
// pool cannot meet it
int protein_runs_taken(const ProteinText *model, ProteinRuns *runs);
void protein_runs_released(ProteinRuns *runs);

// a number with its places, and a count, each from the left in `columns`
void protein_number_put(VerbaLinea *line, double number, unsigned int places, unsigned int columns);
void protein_count_put(VerbaLinea *line, unsigned int count, unsigned int columns);

// "3 at 1.47" from the left in `columns`, or "none"
void protein_found_put(VerbaLinea *line, int found, unsigned int count, double score, unsigned int columns);

#endif
