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

void language_report_table(VerbaLinea *line, const LanguageFamilyCfg *family, unsigned int name_columns,
                           unsigned int cell_columns)
{
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, "", name_columns);
    for (unsigned int at = 0u; at < family->row_count; at += 1u)
    {
        char name[LANGUAGE_REPORT_NUMBER];
        VerbaLinea cut = mmgr_line_over(name, LANGUAGE_REPORT_NUMBER);
        (void)mmgr_line_put_max(&cut, family->rows[at].name, cell_columns);
        (void)mmgr_line_finish(&cut);
        mmgr_line_put(line, (at == 0u) ? " " : "  ");
        mmgr_line_put_columns(line, name, cell_columns);
    }
    mmgr_line_ch(line, '\n');
    for (unsigned int one = 0u; one < family->row_count; one += 1u)
    {
        mmgr_line_put(line, "  ");
        mmgr_line_put_columns(line, family->rows[one].name, name_columns);
        for (unsigned int other = 0u; other < family->row_count; other += 1u)
        {
            mmgr_line_put(line, (other == 0u) ? " " : "  ");
            language_report_number(line, language_report_apart(family, one, other), 4u, cell_columns);
        }
        mmgr_line_ch(line, '\n');
    }
}

void language_report_distances(VerbaLinea *line, const LanguageFamilyCfg *family)
{
    language_report_table(line, family, LANGUAGE_REPORT_NAME, LANGUAGE_REPORT_CELL);
}

void language_report_symbol(VerbaLinea *line, unsigned int symbol)
{
    // the marker of a first byte by the count of the bytes after it, which hold six bits each
    static const unsigned int markers[4] = {0x00u, 0xC0u, 0xE0u, 0xF0u};
    const unsigned int follows =
        (symbol < 0x80u) ? 0u : ((symbol < 0x800u) ? 1u : ((symbol < 0x10000u) ? 2u : 3u));
    // Explicit casts keep the low byte of each value, and no value has a bit past it
    mmgr_line_ch(line, (char)(unsigned char)(markers[follows] | (symbol >> (6u * follows))));
    for (unsigned int left = follows; left > 0u; left -= 1u)
    {
        mmgr_line_ch(line, (char)(unsigned char)(0x80u | ((symbol >> (6u * (left - 1u))) & 0x3Fu)));
    }
}

// a label and a distance after it
static void language_report_value(VerbaLinea *line, const char *label, double value)
{
    mmgr_line_put(line, label);
    mmgr_line_fixed(line, value, 4u, 0u, EMBED_FALSE);
}

void language_report_dravidian(VerbaLinea *line, const LanguageFamilyCfg *family, const char *label)
{
    const LanguageFamilyDravidian found = language_family_dravidian(family);
    mmgr_line_put(line, "\n  ");
    mmgr_line_put(line, label);
    mmgr_line_ch(line, '\n');
    if (found.graded)
    {
        language_report_value(line, "    tamil to malayalam ", found.pair);
        language_report_value(line, ", kannada ", found.kannada);
        language_report_value(line, ", telugu ", found.telugu);
        mmgr_line_put(line, ", order holds: ");
        mmgr_line_put(line, found.order_holds ? "yes\n" : "no\n");
    }
    if (!found.nearest_known)
    {
        return;
    }
    if ((found.within_count != 0u) && (found.across_count != 0u))
    {
        language_report_value(line, "    dravidian to dravidian ", found.within);
        language_report_value(line, ", to indo aryan ", found.across);
        mmgr_line_put(line, ", apart: ");
        mmgr_line_put(line, found.apart_holds ? "yes\n" : "no\n");
    }
    mmgr_line_put(line, "    every dravidian nearest is dravidian: ");
    mmgr_line_put(line, (found.stray_count == 0u) ? "yes" : "no");
    for (unsigned int at = 0u; at < found.stray_count; at += 1u)
    {
        mmgr_line_put(line, ", ");
        mmgr_line_put(line, family->rows[found.strays[at]].name);
    }
    mmgr_line_put(line, (found.stray_count != 0u) ? " leaves\n" : "\n");
}

void language_report_count(VerbaLinea *line, unsigned int count, unsigned int columns)
{
    char cell[LANGUAGE_REPORT_NUMBER];
    VerbaLinea number = mmgr_line_over(cell, LANGUAGE_REPORT_NUMBER);
    mmgr_line_decimal(&number, count, 1u);
    (void)mmgr_line_finish(&number);
    language_report_name(line, cell, columns);
}

void language_report_share(VerbaLinea *line, unsigned int found, unsigned int total, unsigned int columns)
{
    char cell[LANGUAGE_REPORT_NUMBER];
    VerbaLinea words = mmgr_line_over(cell, LANGUAGE_REPORT_NUMBER);
    mmgr_line_decimal(&words, found, 1u);
    mmgr_line_put(&words, " of ");
    mmgr_line_decimal(&words, total, 1u);
    (void)mmgr_line_finish(&words);
    language_report_name(line, cell, columns);
    mmgr_line_fixed(line, (100.0 * (double)found) / (double)total, 1u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " percent\n");
}

// the most pairs of a wrong language that a report prints
#define LANGUAGE_CONFUSED_MOST 8u
#define LANGUAGE_CONFUSED_COLUMNS 14u

// a text of the language `was` that went to `went`, and how many did
typedef struct
{
    unsigned int was;
    unsigned int went;
    unsigned int count;
} LanguageConfused;

static int language_confused_order(const void *left, const void *right)
{
    const unsigned int one = ((const LanguageConfused *)left)->count;
    const unsigned int other = ((const LanguageConfused *)right)->count;
    return (one == other) ? 0 : ((one > other) ? -1 : 1);
}

// each pair counted into `confused`, in the order of the rows. The count of the pairs
static unsigned int language_confused_counted(const LanguageConfusedCfg *args, LanguageConfused *confused)
{
    unsigned int kept = 0u;
    for (unsigned int row = 0u; row < args->row_count; row += 1u)
    {
        const unsigned int was = args->rows[row].label;
        const unsigned int went = args->found[row];
        if ((went == was) || (went == SYMBOL_WEB_UNPLACED))
        {
            continue;
        }
        unsigned int at = 0u;
        while ((at < kept) && ((confused[at].was != was) || (confused[at].went != went)))
        {
            at += 1u;
        }
        if (at == kept)
        {
            confused[kept] = (LanguageConfused){.was = was, .went = went};
            kept += 1u;
        }
        confused[at].count += 1u;
    }
    return kept;
}

int language_report_confused(const LanguageConfusedCfg *args)
{
    LanguageConfused *const confused = (LanguageConfused *)platform_cell_cleared(
        (unsigned long long)args->row_count * 2ULL, EMBED_SIZEOF(LanguageConfused), args->place,
        PLATFORM_TIER_TEMPORARY);
    if (confused == EMBED_NULL)
    {
        return -1;
    }
    const unsigned int kept = language_confused_counted(args, confused);
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = confused, .bytes = EMBED_SIZEOF(LanguageConfused),
                     .scratch = &confused[args->row_count], .count = (embed_word)kept,
                     .order = language_confused_order);
    const unsigned int most = (args->most != 0u) ? args->most : LANGUAGE_CONFUSED_MOST;
    const unsigned int columns = (args->columns != 0u) ? args->columns : LANGUAGE_CONFUSED_COLUMNS;
    mmgr_line_put(args->line, (kept != 0u) ? args->title : "");
    for (unsigned int at = 0u; (at < kept) && (at < most); at += 1u)
    {
        mmgr_line_put(args->line, "    ");
        language_report_name(args->line, args->corpus->languages[confused[at].was].name, columns);
        mmgr_line_put(args->line, "taken for ");
        language_report_name(args->line, args->corpus->languages[confused[at].went].name, columns);
        mmgr_line_decimal(args->line, confused[at].count, 1u);
        mmgr_line_ch(args->line, '\n');
    }
    platform_cell_released(confused, args->place);
    // Explicit cast of a count that the rows keep under the range of an int
    return (int)kept;
}
