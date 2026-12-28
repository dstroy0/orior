// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// protein_corpus.h: every model of build/corpora in the order of the codes, and a run with its fold on the grid of the
// rules
#ifndef PROTEIN_CORPUS_H
#define PROTEIN_CORPUS_H
#include "compute/instrument/protein_shape/protein_shape.h"

#include "protein_files.h"

// the width of a cell of the grid in degrees, which the laboratory of the rules chose
#define PROTEIN_GRID 2.0

typedef struct
{
    char code[PROTEIN_CODE];
} ProteinCode;

// the codes are a cell of the program, which protein_corpus_released gives back
typedef struct
{
    ProteinCode *codes;
    unsigned int count;
} ProteinCorpus;

// The codes of the models. 1, or 0 with a line for the reader where there are none
int protein_corpus_listed(VerbaLinea *line, ProteinCorpus *corpus);
void protein_corpus_released(ProteinCorpus *corpus);

// A run from its lengths, its angles and its peptide torsions, with phi and psi at the centers of their cells, over the
// run itself. `terms` and `built` have room for each point of the run
void protein_folded(const ProteinPoint *run, unsigned int count, ProteinTerms *terms, ProteinPoint *built);

// the distance between two points
double protein_apart(const ProteinPoint *one, const ProteinPoint *other);

#endif
