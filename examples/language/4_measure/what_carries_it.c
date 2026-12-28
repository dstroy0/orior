// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-044
//
// What does the measurement key on when it names a language? For Section 4.13 of theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh what_carries_it [corpora]
//
// The measurement detects Hungarian, and the best settings of the field say that Hungarian wants shorter runs of
// characters than anything else here. That is the opposite of what its morphology needs, and both cannot be about the
// same thing.
//
// The first candidate is the inventory. Hungarian uses characters that almost nothing else uses. A measurement that
// names a language by its characters names Hungarian with no knowledge of it. It then knows an alphabet, and not a
// language.
//
// The program finds what carries each language first: the characters that it uses far more than all the others do.
// Then it takes those characters out and names the languages again. A name that holds was structure. A name that breaks
// was inventory.
//
// Every language comes from one collection where it can, which fixes the content and lets the languages alone vary.
#include "compute/instrument/corpus_gate/corpus_gate.h"
#include "compute/instrument/text_corpus/text_corpus.h"
#include "compute/instrument/unicode_class/unicode_class.h"
#include "memoria_operor/memoria_operor.h"

#include "../language_report.h"

#define CARRIES_PLACE platform_place_g_program_owner
#define CARRIES_LENGTH 300000u
#define CARRIES_RANKS 64u
#define CARRIES_WIDTH (CARRIES_RANKS * CARRIES_RANKS)
// the characters that each language loses
#define CARRIES_STRIP 8u
#define CARRIES_LANGUAGES 20u
#define CARRIES_LEAST 8u
#define CARRIES_PREFIXES 3u
// the least share of a text that a character must have
#define CARRIES_SHARE 0.0005
// the ratios that a line of the report prints
#define CARRIES_RATIOS 4u

static const char *const s_wanted[CARRIES_LANGUAGES] = {
    "albanian",  "czech",      "danish",  "dutch",   "estonian",   "finnish", "french",
    "german",    "hungarian",  "indonesian", "italian", "latvian", "lithuanian", "polish",
    "romanian",  "slovenian",  "spanish", "swedish", "turkish",    "vietnamese"};
static const char *const s_prefixes[CARRIES_PREFIXES] = {"para_", "para2_", "gn_"};

// a character, and how many times more the language uses it than the others do
typedef struct
{
    double ratio;
    unsigned int symbol;
} CarriesMark;

typedef struct
{
    const char *name;
    unsigned int *symbols;
    CarriesMark marks[CARRIES_STRIP];
    unsigned int mark_count;
} CarriesText;

// the texts at 4 bytes a symbol and twice the length, two tables with a place for each code point, and two squares for
// each language
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

// 1 where the mark `one` comes before `other`: the higher ratio, then the higher code point
static int carries_before(const CarriesMark *one, const CarriesMark *other)
{
    return (one->ratio != other->ratio) ? (one->ratio > other->ratio) : (one->symbol > other->symbol);
}

// Each wanted language from the first prefix that has it, cut to the length. The count of the texts
static unsigned int carries_read(const char *folder, CarriesText *texts)
{
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < CARRIES_LANGUAGES; at += 1u)
    {
        int found = 0;
        for (unsigned int prefix = 0u; !found && (prefix < CARRIES_PREFIXES); prefix += 1u)
        {
            char path[TEXT_CORPUS_PATH];
            CorpusGateText text;
            if (!language_report_path(path, TEXT_CORPUS_PATH, folder, s_prefixes[prefix], s_wanted[at]) ||
                !corpus_gate_read(&(CorpusGateCfg){
                    .path = path, .cap = CARRIES_LENGTH * 2u, .clean = 1, .place = CARRIES_PLACE, .text = &text}))
            {
                continue;
            }
            found = text.count >= CARRIES_LENGTH;
            if (found)
            {
                texts[kept] = (CarriesText){.name = s_wanted[at], .symbols = text.symbols};
                kept += 1u;
            }
            else
            {
                corpus_gate_released(&text);
            }
        }
    }
    return kept;
}

// The marks of one text from its own counts `mine` and the counts of every text `all`. Each text has one length
static void carries_marked(CarriesText *text, unsigned int texts, const unsigned int *mine, const unsigned int *all)
{
    const double length = (double)CARRIES_LENGTH;
    const double others = length * (double)(texts - 1u);
    for (unsigned int symbol = 0u; symbol < TEXT_CORPUS_SYMBOLS; symbol += 1u)
    {
        const double here = (double)mine[symbol] / length;
        if ((here <= CARRIES_SHARE) || (unicode_class(symbol).type != UNICODE_TYPE_LETTER))
        {
            continue;
        }
        const double there = (double)(all[symbol] - mine[symbol]) / others;
        CarriesMark mark = {.ratio = here / (there + 1e-9), .symbol = symbol};
        for (unsigned int at = 0u; at < CARRIES_STRIP; at += 1u)
        {
            if (at == text->mark_count)
            {
                text->marks[at] = mark;
                text->mark_count += 1u;
                break;
            }
            if (carries_before(&mark, &text->marks[at]))
            {
                const CarriesMark moved = text->marks[at];
                text->marks[at] = mark;
                mark = moved;
            }
        }
    }
}

// The marks of every text. 1, or 0 where the pool cannot meet the tables
static int carries_marks(CarriesText *texts, unsigned int count)
{
    unsigned int *const all = (unsigned int *)platform_cell_cleared(TEXT_CORPUS_SYMBOLS, EMBED_SIZEOF(unsigned int),
                                                                    CARRIES_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned int *const mine = (unsigned int *)platform_cell_cleared(TEXT_CORPUS_SYMBOLS, EMBED_SIZEOF(unsigned int),
                                                                     CARRIES_PLACE, PLATFORM_TIER_TEMPORARY);
    const int ok = (all != EMBED_NULL) && (mine != EMBED_NULL);
    for (unsigned int text = 0u; ok && (text < count); text += 1u)
    {
        for (unsigned int at = 0u; at < CARRIES_LENGTH; at += 1u)
        {
            all[texts[text].symbols[at]] += 1u;
        }
    }
    for (unsigned int text = 0u; ok && (text < count); text += 1u)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = mine, .bytes = TEXT_CORPUS_SYMBOLS * EMBED_SIZEOF(unsigned int),
                   .val = 0u);
        for (unsigned int at = 0u; at < CARRIES_LENGTH; at += 1u)
        {
            mine[texts[text].symbols[at]] += 1u;
        }
        carries_marked(&texts[text], count, mine, all);
    }
    platform_cell_released(mine, CARRIES_PLACE);
    platform_cell_released(all, CARRIES_PLACE);
    return ok;
}

static void carries_marks_put(VerbaLinea *line, const CarriesText *text)
{
    mmgr_line_put(line, "  ");
    language_report_name(line, text->name, 12u);
    for (unsigned int at = 0u; at < text->mark_count; at += 1u)
    {
        mmgr_line_put(line, (at != 0u) ? " " : "");
        language_report_symbol(line, text->marks[at].symbol);
    }
    // n marks and the spaces between them take 2 n - 1 columns of the 30, whatever bytes each mark takes
    const unsigned int columns = (text->mark_count != 0u) ? ((2u * text->mark_count) - 1u) : 0u;
    mmgr_line_put_columns(line, "", 31u - columns);
    for (unsigned int at = 0u; (at < text->mark_count) && (at < CARRIES_RATIOS); at += 1u)
    {
        mmgr_line_put(line, (at != 0u) ? " " : "");
        mmgr_line_fixed(line, text->marks[at].ratio, 0u, 0u, EMBED_FALSE);
        mmgr_line_ch(line, 'x');
    }
    mmgr_line_ch(line, '\n');
}

// The square of a text as it is into `plain`, and with its own marks out into `stripped`. The cut text takes the place
// of the text. LANGUAGE_WEB_MADE, LANGUAGE_WEB_NONE or LANGUAGE_WEB_NO_ROOM
static int carries_webs(CarriesText *text, double *plain, double *stripped)
{
    const int made = language_report_web(text->symbols, CARRIES_LENGTH, CARRIES_RANKS, CARRIES_PLACE, plain);
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < CARRIES_LENGTH; at += 1u)
    {
        unsigned int mark = 0u;
        while ((mark < text->mark_count) && (text->marks[mark].symbol != text->symbols[at]))
        {
            mark += 1u;
        }
        if (mark == text->mark_count)
        {
            text->symbols[kept] = text->symbols[at];
            kept += 1u;
        }
    }
    const int cut = language_report_web(text->symbols, kept, CARRIES_RANKS, CARRIES_PLACE, stripped);
    return (made < cut) ? made : cut;
}

static void carries_nearest_put(VerbaLinea *line, const LanguageFamilyCfg *field, unsigned int row,
                                unsigned int nearest)
{
    char cell[64];
    VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
    mmgr_line_put(&words, field->rows[nearest].name);
    mmgr_line_ch(&words, ' ');
    mmgr_line_fixed(&words, language_report_apart(field, row, nearest), 4u, 0u, EMBED_FALSE);
    (void)mmgr_line_finish(&words);
    language_report_name(line, cell, 22u);
}

static void carries_moves_put(VerbaLinea *line, const LanguageFamilyCfg *plain, const LanguageFamilyCfg *stripped)
{
    unsigned int changed = 0u;
    mmgr_line_put(line, "\n  each language paired with its nearest, before and after those characters go\n  ");
    language_report_name(line, "language", 12u);
    language_report_name(line, "nearest as written", 22u);
    language_report_name(line, "nearest without them", 22u);
    mmgr_line_put(line, "moved\n");
    for (unsigned int row = 0u; row < plain->row_count; row += 1u)
    {
        const unsigned int first = language_family_nearest(plain, row);
        const unsigned int second = language_family_nearest(stripped, row);
        mmgr_line_put(line, "  ");
        language_report_name(line, plain->rows[row].name, 12u);
        carries_nearest_put(line, plain, row, first);
        carries_nearest_put(line, stripped, row, second);
        mmgr_line_put(line, (first != second) ? "yes\n" : "\n");
        changed += (first != second) ? 1u : 0u;
    }
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, changed, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, plain->row_count, 1u);
    mmgr_line_put(line, " languages find a different nearest once their own characters are gone\n"
                        "  a language whose nearest does not move was not being named by its inventory\n");
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    CarriesText texts[CARRIES_LANGUAGES];
    const unsigned int count = carries_read(folder, texts);
    if (count < CARRIES_LEAST)
    {
        mmgr_line_put(line, "  only ");
        mmgr_line_decimal(line, count, 1u);
        mmgr_line_put(line, " languages loaded\n");
        return 0;
    }
    // The squares last to the end of the program, past the ranks of each text: the persistent tier
    double *const values = (double *)platform_cell_cleared(2ULL * count * CARRIES_WIDTH, EMBED_SIZEOF(double),
                                                           CARRIES_PLACE, PLATFORM_TIER_PERSISTENT);
    LanguageFamilyRow plain[CARRIES_LANGUAGES];
    LanguageFamilyRow stripped[CARRIES_LANGUAGES];
    int ok = (values != EMBED_NULL) && carries_marks(texts, count);
    for (unsigned int at = 0u; ok && (at < count); at += 1u)
    {
        double *const web = &values[2ULL * at * CARRIES_WIDTH];
        ok = carries_webs(&texts[at], web, &web[CARRIES_WIDTH]) == LANGUAGE_WEB_MADE;
        plain[at] = (LanguageFamilyRow){.name = texts[at].name, .values = web};
        stripped[at] = (LanguageFamilyRow){.name = texts[at].name, .values = &web[CARRIES_WIDTH]};
    }
    if (!ok)
    {
        mmgr_line_put(line, "  the pool cannot hold the measurement\n");
        return 1;
    }
    mmgr_line_put(line, "  ");
    mmgr_line_decimal(line, count, 1u);
    mmgr_line_put(line, " languages, all from one collection where possible\n\n  ");
    language_report_name(line, "language", 12u);
    language_report_name(line, "characters it uses far more", 30u);
    mmgr_line_put(line, "how much more\n");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        carries_marks_put(line, &texts[at]);
    }
    const LanguageFamilyCfg plain_field = {.rows = plain, .row_count = count, .width = CARRIES_WIDTH};
    const LanguageFamilyCfg stripped_field = {.rows = stripped, .row_count = count, .width = CARRIES_WIDTH};
    carries_moves_put(line, &plain_field, &stripped_field);
    return 0;
}
