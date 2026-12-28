// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// protein_files.c: the cells of a model, and the columns of a report
#include "protein_files.h"

// the zeros after a text, which a compare of whole words can read
#define FILES_TAIL 8ULL

const char *const protein_named[PROTEIN_NAMED] = {"1UBQ", "4HHB", "1AON", "1BNA", "6VXX", "1CRN"};

int protein_text_read(const char *path, ProteinText *text)
{
    unsigned long long size = 0ULL;
    *text = (ProteinText){0};
    if (!platform_file_size(path, &size) || (size == 0ULL))
    {
        return 0;
    }
    // the caller keeps the text past this call: the persistent tier
    text->text = (char *)platform_cell_cleared(size + FILES_TAIL, 1ULL, PROTEIN_PLACE, PLATFORM_TIER_PERSISTENT);
    if ((text->text == EMBED_NULL) || (platform_file_sized_read(path, text->text, size) != size))
    {
        protein_text_released(text);
        return 0;
    }
    text->size = size;
    text->atoms = protein_atom_count(text->text, size);
    return 1;
}

void protein_text_released(ProteinText *text)
{
    platform_cell_released(text->text, PROTEIN_PLACE);
    *text = (ProteinText){0};
}

int protein_model_read(VerbaLinea *line, const char *code, ProteinText *model)
{
    char path[PROTEIN_PATH];
    VerbaLinea words = mmgr_line_over(path, PROTEIN_PATH);
    mmgr_line_put(&words, PROTEIN_MODELS "/pdb_");
    mmgr_line_put(&words, code);
    mmgr_line_put(&words, ".txt");
    (void)mmgr_line_finish(&words);
    if (protein_text_read(path, model))
    {
        return 1;
    }
    if (line == EMBED_NULL)
    {
        return 0;
    }
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, code, 8u);
    mmgr_line_put(line, " no model at ");
    mmgr_line_put(line, path);
    mmgr_line_put(line, ". " PROTEIN_FETCH);
    return 0;
}

int protein_runs_taken(const ProteinText *model, ProteinRuns *runs)
{
    const unsigned long long points = (unsigned long long)model->atoms + 1ULL;
    *runs = (ProteinRuns){0};
    // the caller keeps the runs past this call: the persistent tier
    runs->points = (ProteinPoint *)platform_cell_taken(points * (EMBED_SIZEOF(ProteinPoint) + EMBED_SIZEOF(ProteinRun)),
                                                       PROTEIN_PLACE, PLATFORM_TIER_PERSISTENT);
    // Explicit cast: the runs are after the last point, and a double needs no less of an alignment than they do
    runs->runs = (runs->points != EMBED_NULL) ? (ProteinRun *)(void *)&runs->points[points] : EMBED_NULL;
    return runs->points != EMBED_NULL;
}

void protein_runs_released(ProteinRuns *runs)
{
    platform_cell_released(runs->points, PROTEIN_PLACE);
    *runs = (ProteinRuns){0};
}

void protein_number_put(VerbaLinea *line, double number, unsigned int places, unsigned int columns)
{
    char cell[PROTEIN_CELL];
    VerbaLinea words = mmgr_line_over(cell, PROTEIN_CELL);
    mmgr_line_fixed(&words, number, places, 0u, EMBED_FALSE);
    (void)mmgr_line_finish(&words);
    mmgr_line_put_columns(line, cell, columns);
}

void protein_count_put(VerbaLinea *line, unsigned int count, unsigned int columns)
{
    char cell[PROTEIN_CELL];
    VerbaLinea words = mmgr_line_over(cell, PROTEIN_CELL);
    mmgr_line_decimal(&words, count, 1u);
    (void)mmgr_line_finish(&words);
    mmgr_line_put_columns(line, cell, columns);
}

void protein_found_put(VerbaLinea *line, int found, unsigned int count, double score, unsigned int columns)
{
    char cell[PROTEIN_CELL];
    VerbaLinea words = mmgr_line_over(cell, PROTEIN_CELL);
    if (found)
    {
        mmgr_line_decimal(&words, count, 1u);
        mmgr_line_put(&words, " at ");
        mmgr_line_fixed(&words, score, 2u, 0u, EMBED_FALSE);
    }
    else
    {
        mmgr_line_put(&words, "none");
    }
    (void)mmgr_line_finish(&words);
    mmgr_line_put_columns(line, cell, columns);
}
