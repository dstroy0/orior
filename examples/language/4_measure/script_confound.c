// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-036
//
// What is a language, apart from its script? For Section 4.13 of theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh script_confound [corpora]
//
// The languages in groups by which symbol follows which put Greek nearest to Hebrew. Those two share no family, no
// vocabulary and almost no contact. What they share is a script that is not Latin and not Cyrillic. That is the script
// in the measurement, inside a result about families, and it needs a number.
//
// The test is the same text in Latin letters. A transliteration keeps each sound and each word, and changes only the
// symbols that hold them. What moves then came from the script. Greek must leave Hebrew and go toward its relatives.
// Russian and Serbian go to Latin letters too. Cyrillic is a second script with several languages, and they must stay
// together in either one.
//
// The table is the usual romanization, of one letter to none, one or more. It is approximate. It gives the same text in
// other symbols, and no error in it can put a language in its own family by accident.
#include "cellularum_laboro/cellularum_laboro.h"
#include "compute/instrument/text_marks/text_marks.h"
#include "compute/instrument/unicode_class/unicode_class.h"
#include "platform/platform.h"

#include "../language_report.h"

#define SCRIPT_PLACE platform_place_g_program_owner
#define SCRIPT_RANKS 64u
#define SCRIPT_WIDTH (SCRIPT_RANKS * SCRIPT_RANKS)
#define SCRIPT_RECAST 4u
#define SCRIPT_TARGETS 4u
#define SCRIPT_LATIN " in latin"
// the most letters that one letter goes to
#define SCRIPT_LETTERS 4u
// the letters of a block of the table, from its first code point
#define SCRIPT_GREEK 0x03B1u
#define SCRIPT_CYRILLIC 0x0430u
#define SCRIPT_CYRILLIC_MORE 0x0450u
#define SCRIPT_HEBREW 0x05D0u

static const char *const s_recast[SCRIPT_RECAST] = {"greek", "russian", "serbian", "hebrew"};
static const char *const s_targets[SCRIPT_TARGETS] = {"hebrew", "german", "italian", "russian"};

// The Latin letters of each letter, from the first code point of its block. EMBED_NULL is a letter that stays as it is
static const char *const s_greek[] = {"a", "v", "g", "d", "e", "z", "i", "th", "i", "k",  "l",  "m", "n",
                                      "x", "o", "p", "r", "s", "s", "t", "y",  "f", "ch", "ps", "o"};
static const char *const s_cyrillic[] = {"a", "b",  "v",  "g",    "d", "e", "zh", "z", "i",  "j", "k",
                                         "l", "m",  "n",  "o",    "p", "r", "s",  "t", "u",  "f", "h",
                                         "c", "ch", "sh", "shch", "",  "y", "",   "e", "yu", "ya"};
static const char *const s_cyrillic_more[] = {EMBED_NULL, EMBED_NULL, "dj",       EMBED_NULL, EMBED_NULL, EMBED_NULL,
                                              EMBED_NULL, EMBED_NULL, "j",        "lj",       "nj",       "c",
                                              EMBED_NULL, EMBED_NULL, EMBED_NULL, "dz"};
static const char *const s_hebrew[] = {"a", "b", "g", "d", "h", "v", "z", "ch", "t",  "y", "k", "k",  "l", "m",
                                       "m", "n", "n", "s", "a", "f", "p", "ts", "ts", "q", "r", "sh", "t"};

#define SCRIPT_ITEMS(table_) ((unsigned int)(EMBED_SIZEOF(table_) / EMBED_SIZEOF((table_)[0])))

// The texts and their squares, with each text in Latin letters as a language of its own. `held` counts the texts of
// each language of the two sets, and `means` has their means
typedef struct
{
    TextCorpus corpus;
    double *webs;
    SymbolWebRow *rows;
    unsigned int row_count;
    double *means;
    unsigned int *held;
    TextCorpusLanguage *names;
    LanguageFamilyRow *field;
    unsigned int field_count;
} ScriptCells;

// the texts at 4 bytes a symbol, one text in form D and in Latin letters, and two squares for each text
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

static int script_same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = other,
                      .other_cap = PLATFORM_TEXT_TO_TERMINATOR)
               ? 1
               : 0;
}

static int script_recast_language(const char *language)
{
    int found = 0;
    for (unsigned int at = 0u; at < SCRIPT_RECAST; at += 1u)
    {
        found = found || script_same(language, s_recast[at]);
    }
    return found;
}

// the Latin letters of a code point, or EMBED_NULL where it stays as it is
static const char *script_letters(unsigned int point)
{
    const char *letters = EMBED_NULL;
    letters = ((point >= SCRIPT_GREEK) && ((point - SCRIPT_GREEK) < SCRIPT_ITEMS(s_greek)))
                  ? s_greek[point - SCRIPT_GREEK]
                  : letters;
    letters = ((point >= SCRIPT_CYRILLIC) && ((point - SCRIPT_CYRILLIC) < SCRIPT_ITEMS(s_cyrillic)))
                  ? s_cyrillic[point - SCRIPT_CYRILLIC]
                  : letters;
    letters = ((point >= SCRIPT_CYRILLIC_MORE) && ((point - SCRIPT_CYRILLIC_MORE) < SCRIPT_ITEMS(s_cyrillic_more)))
                  ? s_cyrillic_more[point - SCRIPT_CYRILLIC_MORE]
                  : letters;
    letters = ((point >= SCRIPT_HEBREW) && ((point - SCRIPT_HEBREW) < SCRIPT_ITEMS(s_hebrew)))
                  ? s_hebrew[point - SCRIPT_HEBREW]
                  : letters;
    return letters;
}

// The square of a text in Latin letters. LANGUAGE_WEB_NO_ROOM where the pool cannot meet a cell
static int script_latin_web(const TextCorpusText *text, double *web)
{
    unsigned int *form = EMBED_NULL;
    unsigned int form_count = 0u;
    unsigned int carried = 0u;
    if (!text_marks_off(&(TextMarksCfg){.symbols = text->symbols,
                                        .count = text->count,
                                        .place = SCRIPT_PLACE,
                                        .form = &form,
                                        .form_count = &form_count,
                                        .carried = &carried}))
    {
        return LANGUAGE_WEB_NO_ROOM;
    }
    // the cell goes back at the end of this call: the temporary tier
    unsigned int *const latin = (unsigned int *)platform_cell_taken(((unsigned long long)form_count + 1ULL) *
                                                                        SCRIPT_LETTERS * EMBED_SIZEOF(unsigned int),
                                                                    SCRIPT_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned int count = 0u;
    for (unsigned int at = 0u; (latin != EMBED_NULL) && (at < form_count); at += 1u)
    {
        unsigned int lower[2];
        const unsigned int lowers = unicode_lower(form[at], lower);
        for (unsigned int part = 0u; part < lowers; part += 1u)
        {
            const char *const letters = script_letters(lower[part]);
            if (letters == EMBED_NULL)
            {
                latin[count] = lower[part];
                count += 1u;
                continue;
            }
            for (unsigned int letter = 0u; letters[letter] != '\0'; letter += 1u)
            {
                latin[count] = (unsigned int)letters[letter];
                count += 1u;
            }
        }
    }
    const int made = (latin != EMBED_NULL) ? language_report_web(latin, count, SCRIPT_RANKS, SCRIPT_PLACE, web)
                                           : LANGUAGE_WEB_NO_ROOM;
    platform_cell_released(latin, SCRIPT_PLACE);
    platform_cell_released(form, SCRIPT_PLACE);
    return made;
}

// A row for the square at the end of the rows, where the text has one. 1, or 0 where the pool had no room for it
static int script_row_taken(ScriptCells *cells, int made, unsigned int label)
{
    if (made == LANGUAGE_WEB_MADE)
    {
        cells->rows[cells->row_count] =
            (SymbolWebRow){.values = &cells->webs[(unsigned long long)cells->row_count * SCRIPT_WIDTH], .label = label};
        cells->row_count += 1u;
    }
    return made != LANGUAGE_WEB_NO_ROOM;
}

// The means of the languages with two texts or more, in the order of their names. A language in Latin letters comes
// just after the language itself, as its name is the longer one
static int script_measured(ScriptCells *cells)
{
    const TextCorpus *const corpus = &cells->corpus;
    const unsigned int languages = corpus->language_count;
    int ok = 1;
    for (unsigned int at = 0u; ok && (at < corpus->text_count); at += 1u)
    {
        const TextCorpusText *const text = &corpus->texts[at];
        double *const web = &cells->webs[(unsigned long long)cells->row_count * SCRIPT_WIDTH];
        ok = script_row_taken(cells, language_report_web(text->symbols, text->count, SCRIPT_RANKS, SCRIPT_PLACE, web),
                              2u * text->language);
        if (ok && script_recast_language(corpus->languages[text->language].name))
        {
            double *const latin = &cells->webs[(unsigned long long)cells->row_count * SCRIPT_WIDTH];
            ok = script_row_taken(cells, script_latin_web(text, latin), (2u * text->language) + 1u);
        }
    }
    symbol_web_means(&(SymbolWebMeansCfg){.rows = cells->rows,
                                          .row_count = cells->row_count,
                                          .label_count = 2u * languages,
                                          .width = SCRIPT_WIDTH,
                                          .means = cells->means,
                                          .held = cells->held});
    for (unsigned int at = 0u; at < (2u * languages); at += 1u)
    {
        if (cells->held[at] < 2u)
        {
            continue;
        }
        VerbaLinea name = mmgr_line_over(cells->names[at].name, TEXT_CORPUS_NAME);
        mmgr_line_put(&name, corpus->languages[at / 2u].name);
        mmgr_line_put(&name, ((at % 2u) != 0u) ? SCRIPT_LATIN : "");
        (void)mmgr_line_finish(&name);
        cells->field[cells->field_count] = (LanguageFamilyRow){
            .name = cells->names[at].name, .values = &cells->means[(unsigned long long)at * SCRIPT_WIDTH]};
        // the place of the language, which the two rows of one language share
        cells->held[cells->field_count] = at / 2u;
        cells->field_count += 1u;
    }
    return ok;
}

// each recast language in both scripts, with the nearest other language
static void script_nearest_put(VerbaLinea *line, const ScriptCells *cells, const LanguageFamilyCfg *field)
{
    for (unsigned int row = 0u; row < field->row_count; row += 1u)
    {
        double least = 0.0;
        unsigned int nearest = field->row_count;
        for (unsigned int other = 0u; other < field->row_count; other += 1u)
        {
            const double apart =
                (cells->held[other] != cells->held[row]) ? language_report_apart(field, row, other) : 0.0;
            if ((cells->held[other] != cells->held[row]) && ((nearest == field->row_count) || (apart < least)))
            {
                nearest = other;
                least = apart;
            }
        }
        if ((nearest == field->row_count) || !script_recast_language(cells->corpus.languages[cells->held[row]].name))
        {
            continue;
        }
        const char *const family =
            language_family_of(cells->corpus.languages[cells->held[nearest]].name, LANGUAGE_FAMILY_BOOKS);
        mmgr_line_put(line, "  ");
        language_report_name(line, field->rows[row].name, 22u);
        language_report_name(line, field->rows[nearest].name, 20u);
        language_report_number(line, least, 5u, 11u);
        mmgr_line_ch(line, ' ');
        mmgr_line_put(line, (family != EMBED_NULL) ? family : "unknown");
        mmgr_line_ch(line, '\n');
    }
}

// the distance of each recast language in both scripts to a few others
static void script_targets_put(VerbaLinea *line, const ScriptCells *cells, const LanguageFamilyCfg *field)
{
    mmgr_line_put(line, "\n  what the change of script was worth, in distance to a few fixed languages\n  ");
    language_report_name(line, "language", 22u);
    language_report_name(line, "to hebrew", 11u);
    language_report_name(line, "to german", 11u);
    language_report_name(line, "to italian", 11u);
    mmgr_line_put(line, "to russian\n");
    for (unsigned int row = 0u; row < field->row_count; row += 1u)
    {
        const char *const language = cells->corpus.languages[cells->held[row]].name;
        if (!script_recast_language(language))
        {
            continue;
        }
        mmgr_line_put(line, "  ");
        language_report_name(line, field->rows[row].name, 22u);
        for (unsigned int at = 0u; at < SCRIPT_TARGETS; at += 1u)
        {
            const unsigned int columns = ((at + 1u) < SCRIPT_TARGETS) ? 11u : 0u;
            const unsigned int target = language_report_row(field, s_targets[at]);
            if ((target != field->row_count) && !script_same(s_targets[at], language))
            {
                language_report_number(line, language_report_apart(field, row, target), 5u, columns);
            }
            else
            {
                mmgr_line_put_columns(line, "itself", columns);
            }
            mmgr_line_ch(line, (columns != 0u) ? ' ' : '\n');
        }
    }
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    ScriptCells cells = {0};
    if (!text_corpus_read(&(TextCorpusCfg){.folder = folder,
                                           .prefix = "lang_",
                                           .numbered = 1,
                                           .cap = TEXT_CORPUS_CAP,
                                           .least = TEXT_CORPUS_LEAST,
                                           .place = SCRIPT_PLACE,
                                           .corpus = &cells.corpus}))
    {
        mmgr_line_put(line, "  the corpora did not read\n");
        return 1;
    }
    // Each cell lasts to the end of the program and grows with the corpora: the persistent tier
    const unsigned long long rows = 2ULL * cells.corpus.text_count;
    const unsigned long long names = 2ULL * cells.corpus.language_count;
    cells.webs = (double *)platform_cell_cleared((rows + 1ULL) * SCRIPT_WIDTH, EMBED_SIZEOF(double), SCRIPT_PLACE,
                                                 PLATFORM_TIER_PERSISTENT);
    cells.rows = (SymbolWebRow *)platform_cell_cleared(rows + 1ULL, EMBED_SIZEOF(SymbolWebRow), SCRIPT_PLACE,
                                                       PLATFORM_TIER_PERSISTENT);
    cells.means = (double *)platform_cell_cleared((names + 1ULL) * SCRIPT_WIDTH, EMBED_SIZEOF(double), SCRIPT_PLACE,
                                                  PLATFORM_TIER_PERSISTENT);
    cells.held = (unsigned int *)platform_cell_cleared(names + 1ULL, EMBED_SIZEOF(unsigned int), SCRIPT_PLACE,
                                                       PLATFORM_TIER_PERSISTENT);
    cells.names = (TextCorpusLanguage *)platform_cell_cleared(names + 1ULL, EMBED_SIZEOF(TextCorpusLanguage),
                                                              SCRIPT_PLACE, PLATFORM_TIER_PERSISTENT);
    cells.field = (LanguageFamilyRow *)platform_cell_cleared(names + 1ULL, EMBED_SIZEOF(LanguageFamilyRow),
                                                             SCRIPT_PLACE, PLATFORM_TIER_PERSISTENT);
    if ((cells.webs == EMBED_NULL) || (cells.rows == EMBED_NULL) || (cells.means == EMBED_NULL) ||
        (cells.held == EMBED_NULL) || (cells.names == EMBED_NULL) || (cells.field == EMBED_NULL) ||
        !script_measured(&cells))
    {
        mmgr_line_put(line, "  the pool cannot hold the measurement\n");
        return 1;
    }
    const LanguageFamilyCfg field = {.rows = cells.field, .row_count = cells.field_count, .width = SCRIPT_WIDTH};
    mmgr_line_put(line, "  ");
    language_report_name(line, "language", 22u);
    language_report_name(line, "nearest", 20u);
    language_report_name(line, "distance", 11u);
    mmgr_line_put(line, "family of nearest\n");
    script_nearest_put(line, &cells, &field);
    script_targets_put(line, &cells, &field);
    return 0;
}
