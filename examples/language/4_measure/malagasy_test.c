// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-026
//
// Descent against contact a second time, on a family that an ocean separates. For Section 4.13 of
// theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh malagasy_test [corpora]
//
// Uralic answered this once, and answered contact. Finnish went to Swedish, whose speakers ruled it for six centuries.
// Hungarian went to Czech, and not one of the three found a relative. That test had one fault. Its languages came from
// novels, from an encyclopedia and from translated works, and the collection moved with everything else.
//
// Malagasy asks the same question by geography. It is Austronesian, and its speakers live in Madagascar. Its nearest
// relatives are in Borneo, across the Indian Ocean. Everything that it borrowed from since is African or French.
// Descent points several thousand kilometers east, and contact points at the near coast. Nothing here confounds the
// two as everything in Europe does.
//
// Every language comes from one collection, which holds the content still.
//
// One thing is not here, and this collection cannot give it. Swahili is the contact language that bears most on
// Madagascar, and it has 1195 characters. French stands for contact, which is real, but colonial and recent. The Bantu
// side of the question has no answer here.
#include "compute/instrument/corpus_gate/corpus_gate.h"
#include "compute/instrument/text_corpus/text_corpus.h"
#include "memoria_operor/memoria_operor.h"

#include "../language_report.h"

#define MALAGASY_PLACE platform_place_g_program_owner
#define MALAGASY_LENGTH 400000u
#define MALAGASY_RANKS 64u
#define MALAGASY_WIDTH (MALAGASY_RANKS * MALAGASY_RANKS)
#define MALAGASY_LANGUAGES 8u
#define MALAGASY_LEAST 5u

// a language, its file, what it is here, and 1 where it is a relative of Malagasy
typedef struct
{
    const char *name;
    const char *file;
    const char *note;
    int relative;
} MalagasyLanguage;

#define MALAGASY_FAMILY_NOTE "austronesian, its family"

static const MalagasyLanguage s_languages[MALAGASY_LANGUAGES] = {
    {"malagasy", "aus_malagasy", "austronesian, in madagascar", 0},
    {"indonesian", "gn_indonesian", MALAGASY_FAMILY_NOTE, 1},
    {"malay", "gn_malay", MALAGASY_FAMILY_NOTE, 1},
    {"tagalog", "gn_tagalog", MALAGASY_FAMILY_NOTE, 1},
    {"maori", "gn_maori", "austronesian, far off", 1},
    {"french", "gn_french", "what it borrowed from", 0},
    {"portuguese", "gn_portuguese", "a control", 0},
    {"amharic", "gn_amharic", "the region, unrelated", 0},
};

// another language by its distance from Malagasy
typedef struct
{
    double apart;
    unsigned int row;
} MalagasyMark;

// one text at 4 bytes a symbol and twice the length, its ranks, and a square for each language
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 27u;
}

// the languages in the order of the table, whose names the rows hold
static const MalagasyLanguage *malagasy_language(const char *name)
{
    unsigned int at = 0u;
    while (s_languages[at].name != name)
    {
        at += 1u;
    }
    return &s_languages[at];
}

static int malagasy_mark_order(const void *left, const void *right)
{
    const MalagasyMark *const one = (const MalagasyMark *)left;
    const MalagasyMark *const other = (const MalagasyMark *)right;
    if (one->apart != other->apart)
    {
        return (one->apart < other->apart) ? -1 : 1;
    }
    return (one->row < other->row) ? -1 : 1;
}

// The square of the language at `at` into the next row. 1 where there is one, 0 where there is none, or -1 where the
// pool has no room
static int malagasy_row(VerbaLinea *line, const char *folder, unsigned int at, double *web)
{
    const MalagasyLanguage *const language = &s_languages[at];
    char path[TEXT_CORPUS_PATH];
    unsigned long long size = 0ULL;
    CorpusGateText text;
    if (!language_report_path(path, TEXT_CORPUS_PATH, folder, "", language->file) || !platform_file_size(path, &size))
    {
        mmgr_line_put(line, "  ");
        language_report_name(line, language->name, 12u);
        mmgr_line_put(line, "not present\n");
        return 0;
    }
    if (!corpus_gate_read(
            &(CorpusGateCfg){.path = path, .cap = MALAGASY_LENGTH * 2u, .place = MALAGASY_PLACE, .text = &text}))
    {
        mmgr_line_put(line, "  ");
        language_report_name(line, language->name, 12u);
        mmgr_line_put(line, "errored in the gate: ");
        corpus_gate_note_put(line, path, &text);
        mmgr_line_ch(line, '\n');
        return 0;
    }
    int made = 0;
    if (text.count < (MALAGASY_LENGTH / 3u))
    {
        mmgr_line_put(line, "  ");
        language_report_name(line, language->name, 12u);
        mmgr_line_put(line, "passed the gate and holds ");
        mmgr_line_decimal(line, text.count, 1u);
        mmgr_line_put(line, " characters, under the ");
        mmgr_line_decimal(line, MALAGASY_LENGTH / 3u, 1u);
        mmgr_line_put(line, " needed\n");
    }
    else
    {
        made = language_report_web(text.symbols, (text.count < MALAGASY_LENGTH) ? text.count : MALAGASY_LENGTH,
                                   MALAGASY_RANKS, MALAGASY_PLACE, web);
    }
    corpus_gate_released(&text);
    return made;
}

static void malagasy_mean_put(VerbaLinea *line, const char *label, double mean, unsigned int count)
{
    mmgr_line_put(line, label);
    mmgr_line_fixed(line, mean, 4u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " over ");
    mmgr_line_decimal(line, count, 1u);
    mmgr_line_ch(line, '\n');
}

static void malagasy_marks_put(VerbaLinea *line, const LanguageFamilyCfg *field, unsigned int malagasy)
{
    MalagasyMark marks[MALAGASY_LANGUAGES];
    MalagasyMark spare[MALAGASY_LANGUAGES];
    unsigned int count = 0u;
    // the strangers, then the relatives
    double sums[2] = {0.0, 0.0};
    unsigned int held[2] = {0u, 0u};
    for (unsigned int row = 0u; row < field->row_count; row += 1u)
    {
        if (row == malagasy)
        {
            continue;
        }
        marks[count] = (MalagasyMark){.apart = language_report_apart(field, malagasy, row), .row = row};
        const unsigned int side = malagasy_language(field->rows[row].name)->relative ? 1u : 0u;
        sums[side] += marks[count].apart;
        held[side] += 1u;
        count += 1u;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = marks, .bytes = EMBED_SIZEOF(MalagasyMark), .scratch = spare,
                     .count = (embed_word)count, .order = malagasy_mark_order);
    mmgr_line_put(line, "\n  what malagasy is nearest, in order\n");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const char *const name = field->rows[marks[at].row].name;
        mmgr_line_put(line, "    ");
        language_report_name(line, name, 12u);
        language_report_number(line, marks[at].apart, 4u, 10u);
        mmgr_line_ch(line, ' ');
        mmgr_line_put(line, malagasy_language(name)->note);
        mmgr_line_ch(line, '\n');
    }
    if ((held[0] == 0u) || (held[1] == 0u))
    {
        return;
    }
    const double strangers = sums[0] / (double)held[0];
    const double relatives = sums[1] / (double)held[1];
    malagasy_mean_put(line, "\n    to its family      ", relatives, held[1]);
    malagasy_mean_put(line, "    to everything else ", strangers, held[0]);
    mmgr_line_put(line, "    descent beats the rest: ");
    mmgr_line_put(line, (relatives < strangers) ? "yes\n" : "no\n");
    const char *const nearest = field->rows[marks[0].row].name;
    mmgr_line_put(line, "    its nearest is ");
    mmgr_line_put(line, nearest);
    mmgr_line_put(line,
                  malagasy_language(nearest)->relative ? ", which is its family\n" : ", which is not its family\n");
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    // The squares last to the end of the program, past the cells of each text: the persistent tier
    double *const values = (double *)platform_cell_cleared((unsigned long long)MALAGASY_LANGUAGES * MALAGASY_WIDTH,
                                                           EMBED_SIZEOF(double), MALAGASY_PLACE,
                                                           PLATFORM_TIER_PERSISTENT);
    LanguageFamilyRow rows[MALAGASY_LANGUAGES];
    LanguageFamilyRow spare[MALAGASY_LANGUAGES];
    unsigned int kept = 0u;
    int ok = values != EMBED_NULL;
    for (unsigned int at = 0u; ok && (at < MALAGASY_LANGUAGES); at += 1u)
    {
        double *const web = &values[(unsigned long long)kept * MALAGASY_WIDTH];
        const int made = malagasy_row(line, folder, at, web);
        ok = made != LANGUAGE_WEB_NO_ROOM;
        if (made == LANGUAGE_WEB_MADE)
        {
            rows[kept] = (LanguageFamilyRow){.name = s_languages[at].name, .values = web};
            kept += 1u;
        }
    }
    if (!ok)
    {
        mmgr_line_put(line, "  the pool cannot hold the measurement\n");
        return 1;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = rows, .bytes = EMBED_SIZEOF(LanguageFamilyRow), .scratch = spare,
                     .count = (embed_word)kept, .order = language_report_row_order);
    const LanguageFamilyCfg field = {.rows = rows, .row_count = kept, .width = MALAGASY_WIDTH};
    const unsigned int malagasy = language_report_row(&field, "malagasy");
    if ((malagasy == kept) || (kept < MALAGASY_LEAST))
    {
        mmgr_line_put(line, "  not enough loaded\n");
        return 0;
    }
    mmgr_line_put(line, "  ");
    mmgr_line_decimal(line, kept, 1u);
    mmgr_line_put(line, " languages, all from one collection, each read from ");
    mmgr_line_decimal(line, MALAGASY_LENGTH, 1u);
    mmgr_line_put(line, " characters\n\n");
    language_report_distances(line, &field);
    malagasy_marks_put(line, &field, malagasy);
    return 0;
}
