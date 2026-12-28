// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// language_report.c: the parts of a report that more than one language example writes
#include "language_report.h"
#include "compute/instrument/symbol_web/symbol_web.h"

// the columns of a name at the start of a line, and of one distance
#define LANGUAGE_REPORT_NAME 12u
#define LANGUAGE_REPORT_CELL 11u
// the room for a number with its terminator
#define LANGUAGE_REPORT_NUMBER 64u

void language_report_number(VerbaLinea *line, double value, unsigned int decimals, unsigned int columns)
{
    char cell[LANGUAGE_REPORT_NUMBER];
    VerbaLinea number = mmgr_line_over(cell, LANGUAGE_REPORT_NUMBER);
    mmgr_line_fixed(&number, value, decimals, 0u, EMBED_FALSE);
    (void)mmgr_line_finish(&number);
    mmgr_line_put_columns(line, cell, columns);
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
            language_report_number(
                line, symbol_web_distance(family->rows[one].values, family->rows[other].values, family->width), 4u,
                LANGUAGE_REPORT_CELL);
        }
        mmgr_line_ch(line, '\n');
    }
}
