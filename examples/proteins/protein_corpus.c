// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// protein_corpus.c: the walk of the folder, and the way back from the cells of the grid
#include "protein_corpus.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#define CORPUS_PREFIX "pdb_"
#define CORPUS_SUFFIX ".txt"
#define CORPUS_ENDS 4u
// the place of the peptide torsion among the three of a residue, by the number of the point that it puts
#define CORPUS_PEPTIDE 1u

// a walk of the folder, with no codes on the pass that counts
typedef struct
{
    ProteinCode *codes;
    unsigned int most;
    unsigned int count;
} CorpusWalk;

static void corpus_entry(void *context, const char *name, int folder)
{
    CorpusWalk *const walk = (CorpusWalk *)context;
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if ((folder != 0) || (length <= (2u * CORPUS_ENDS)) || ((length - (2u * CORPUS_ENDS)) >= PROTEIN_CODE) ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = name, .other = CORPUS_PREFIX, .bytes = CORPUS_ENDS) != 0) ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &name[length - CORPUS_ENDS], .other = CORPUS_SUFFIX,
                    .bytes = CORPUS_ENDS) != 0))
    {
        return;
    }
    if ((walk->codes != EMBED_NULL) && (walk->count < walk->most))
    {
        walk->codes[walk->count] = (ProteinCode){{0}};
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = walk->codes[walk->count].code, .src = &name[CORPUS_ENDS],
                   .bytes = length - (2u * CORPUS_ENDS));
    }
    walk->count += 1u;
}

static int corpus_code_order(const void *left, const void *right)
{
    return (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = left, .other = right, .bytes = PROTEIN_CODE);
}

int protein_corpus_listed(VerbaLinea *line, ProteinCorpus *corpus)
{
    CorpusWalk walk = {0};
    *corpus = (ProteinCorpus){0};
    if (!platform_folder_listed(PROTEIN_MODELS, corpus_entry, &walk) || (walk.count == 0u))
    {
        mmgr_line_put(line, "no corpus. " PROTEIN_FETCH);
        return 0;
    }
    // the program keeps the codes to its end: the persistent tier
    ProteinCode *const codes = (ProteinCode *)platform_cell_taken(
        (unsigned long long)walk.count * EMBED_SIZEOF(ProteinCode), PROTEIN_PLACE, PLATFORM_TIER_PERSISTENT);
    ProteinCode *const spare = (ProteinCode *)platform_cell_taken(
        (unsigned long long)walk.count * EMBED_SIZEOF(ProteinCode), PROTEIN_PLACE, PLATFORM_TIER_TEMPORARY);
    const int ok = (codes != EMBED_NULL) && (spare != EMBED_NULL);
    if (ok)
    {
        walk = (CorpusWalk){.codes = codes, .most = walk.count};
        (void)platform_folder_listed(PROTEIN_MODELS, corpus_entry, &walk);
        *corpus = (ProteinCorpus){.codes = codes, .count = (walk.count < walk.most) ? walk.count : walk.most};
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = codes, .bytes = EMBED_SIZEOF(ProteinCode), .scratch = spare,
                         .count = corpus->count, .order = corpus_code_order);
    }
    else
    {
        mmgr_line_put(line, "  the pool has no room for the codes of the corpus\n");
        platform_cell_released(codes, PROTEIN_PLACE);
    }
    platform_cell_released(spare, PROTEIN_PLACE);
    return ok;
}

void protein_corpus_released(ProteinCorpus *corpus)
{
    platform_cell_released(corpus->codes, PROTEIN_PLACE);
    *corpus = (ProteinCorpus){0};
}

void protein_folded(const ProteinPoint *run, unsigned int count, ProteinTerms *terms, ProteinPoint *built)
{
    protein_terms(run, count, terms);
    for (unsigned int at = PROTEIN_SEED; at < count; at += 1u)
    {
        if ((at % PROTEIN_BACKBONE) != CORPUS_PEPTIDE)
        {
            terms[at].torsion = protein_angle_binned(terms[at].torsion, PROTEIN_GRID);
        }
    }
    protein_built(run, terms, count, built);
    protein_superposed(built, run, count);
}

double protein_apart(const ProteinPoint *one, const ProteinPoint *other)
{
    const ProteinPoint step = {
        {one->along[0] - other->along[0], one->along[1] - other->along[1], one->along[2] - other->along[2]}};
    return protein_length(&step);
}
