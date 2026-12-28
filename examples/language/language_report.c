// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// language_report.c: the parts of a report that more than one language example writes, and the square of one text
#include "language_report.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "compute/instrument/symbol_web/symbol_web.h"
#include "memoria_operor/memoria_operor.h"

// the columns of a name at the start of a line, and of one distance
#define LANGUAGE_REPORT_NAME 12u
#define LANGUAGE_REPORT_CELL 11u
// the room for a number with its terminator
#define LANGUAGE_REPORT_NUMBER 64u

int language_report_web(const unsigned int *symbols, unsigned int count, unsigned int ranks, unsigned int place,
                        double *web)
{
    SymbolRanking ranking;
    if (!symbol_ranking_made(
            &(SymbolRankingCfg){.symbols = symbols, .count = count, .place = place, .ranking = &ranking}))
    {
        return LANGUAGE_WEB_NO_ROOM;
    }
    const int made = symbol_web(&ranking, ranks, web) ? LANGUAGE_WEB_MADE : LANGUAGE_WEB_NONE;
    symbol_ranking_released(&ranking);
    return made;
}

int language_report_path(char *path, unsigned int room, const char *folder, const char *prefix, const char *name)
{
    VerbaLinea line = mmgr_line_over(path, room);
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, prefix);
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, ".txt");
    const int formed = mmgr_line_ok(&line);
    (void)mmgr_line_finish(&line);
    return formed;
}

void language_report_number(VerbaLinea *line, double value, unsigned int decimals, unsigned int columns)
{
    char cell[LANGUAGE_REPORT_NUMBER];
    VerbaLinea number = mmgr_line_over(cell, LANGUAGE_REPORT_NUMBER);
    mmgr_line_fixed(&number, value, decimals, 0u, EMBED_FALSE);
    (void)mmgr_line_finish(&number);
    mmgr_line_put_columns(line, cell, columns);
}

void language_report_name(VerbaLinea *line, const char *name, unsigned int columns)
{
    mmgr_line_put_columns(line, name, columns);
    mmgr_line_ch(line, ' ');
}

double language_report_apart(const LanguageFamilyCfg *family, unsigned int one, unsigned int other)
{
    return symbol_web_distance(family->rows[one].values, family->rows[other].values, family->width);
}

unsigned int language_report_row(const LanguageFamilyCfg *family, const char *name)
{
    unsigned int row = 0u;
    while ((row < family->row_count) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = family->rows[row].name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = name, .other_cap = PLATFORM_TEXT_TO_TERMINATOR))
    {
        row += 1u;
    }
    return row;
}

int language_report_row_order(const void *left, const void *right)
{
    const char *const one = ((const LanguageFamilyRow *)left)->name;
    const char *const other = ((const LanguageFamilyRow *)right)->name;
    const embed_word length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = one, .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u;
    const embed_word other_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = other, .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u;
    // the terminator of the shorter name is below every byte of the longer one, and so it ends the compare
    const embed_iword differs = EMBED_CALL(memor.cmp, MemoriaCfg, .src = one, .other = other,
                                           .bytes = (length < other_length) ? length : other_length);
    return (differs == 0) ? 0 : ((differs < 0) ? -1 : 1);
}

void language_report_distances(VerbaLinea *line, const LanguageFamilyCfg *family)
{
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, "", LANGUAGE_REPORT_NAME);
    for (unsigned int at = 0u; at < family->row_count; at += 1u)
    {
        char name[LANGUAGE_REPORT_CELL + 1u];
        VerbaLinea cut = mmgr_line_over(name, LANGUAGE_REPORT_CELL + 1u);
        (void)mmgr_line_put_max(&cut, family->rows[at].name, LANGUAGE_REPORT_CELL);
        (void)mmgr_line_finish(&cut);
        mmgr_line_put(line, (at == 0u) ? " " : "  ");
        mmgr_line_put_columns(line, name, LANGUAGE_REPORT_CELL);
    }
    mmgr_line_ch(line, '\n');
    for (unsigned int one = 0u; one < family->row_count; one += 1u)
    {
        mmgr_line_put(line, "  ");
        mmgr_line_put_columns(line, family->rows[one].name, LANGUAGE_REPORT_NAME);
        for (unsigned int other = 0u; other < family->row_count; other += 1u)
        {
            mmgr_line_put(line, (other == 0u) ? " " : "  ");
            language_report_number(line, language_report_apart(family, one, other), 4u, LANGUAGE_REPORT_CELL);
        }
        mmgr_line_ch(line, '\n');
    }
}
