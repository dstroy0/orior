// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-037
//
// Does the measurement follow the language or the script, with one of them fixed at a time? For Section 4.13 of
// theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh script_or_language [corpora]
//
// Every other test moved both at once. Dravidian changed the script and kept the family. Uralic changed the contact
// and kept the descent. Neither can say which of the two the measurement answers. Chinese holds one fixed at a time.
//
// Simplified and traditional are one language in two character sets. The words and the grammar are the same, and a
// reader of one often cannot read the other on sight. Both sides come from the same translations of software, which
// fixes the subject too. That is a change of script with no change of language, the cleanest comparison here.
//
// Cantonese against Mandarin is the other half: two languages that do not understand each other, in largely the same
// characters. That comparison has a fault that these texts cannot remove. The Cantonese is subtitles, and the Mandarin
// beside it is from another collection. A difference between them is also a difference of subject. The report marks it,
// and nothing leans on it.
//
// The script pair alone can settle one thing. If one language in two character sets is as far apart as two unrelated
// languages, the measurement follows the script.
#include "compute/instrument/corpus_gate/corpus_gate.h"
#include "compute/instrument/text_corpus/text_corpus.h"
#include "memoria_operor/memoria_operor.h"

#include "../language_report.h"

#define SCRIPT_PLACE platform_place_g_program_owner
#define SCRIPT_LENGTH 45000u
#define SCRIPT_RANKS 64u
#define SCRIPT_WIDTH (SCRIPT_RANKS * SCRIPT_RANKS)
#define SCRIPT_TEXTS 8u
#define SCRIPT_LEAST 4u
#define SCRIPT_SCALES 5u
#define SCRIPT_OTHERS 4u

typedef struct
{
    const char *label;
    const char *file;
} ScriptText;

static const ScriptText s_texts[SCRIPT_TEXTS] = {
    {"simplified", "sinitic_simplified"}, {"traditional", "sinitic_traditional"}, {"hongkong", "sinitic_hongkong"},
    {"cantonese", "sinitic_cantonese"},   {"mandarin", "para_chinese"},           {"mandarin2", "para2_chinese"},
    {"japanese", "para_japanese"},        {"korean", "para_korean"},
};

static const char *const s_scales[SCRIPT_SCALES][2] = {{"simplified", "cantonese"},
                                                       {"simplified", "mandarin"},
                                                       {"simplified", "japanese"},
                                                       {"simplified", "korean"},
                                                       {"cantonese", "mandarin"}};

static const char *const s_others[SCRIPT_OTHERS] = {"cantonese", "mandarin", "japanese", "korean"};

// one text at 4 bytes a symbol, its ranks, and a square for each text
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 26u;
}

// The square of a text into `web`: LANGUAGE_WEB_MADE, LANGUAGE_WEB_NONE or LANGUAGE_WEB_NO_ROOM
static int script_web(VerbaLinea *line, const char *folder, const ScriptText *one, double *web)
{
    char path[TEXT_CORPUS_PATH];
    unsigned long long size = 0ULL;
    CorpusGateText text;
    int made = LANGUAGE_WEB_NONE;
    if (!language_report_path(path, TEXT_CORPUS_PATH, folder, "", one->file) || !platform_file_size(path, &size))
    {
        mmgr_line_put(line, "  ");
        language_report_name(line, one->label, 14u);
        mmgr_line_put(line, "not present\n");
        return made;
    }
    if (!corpus_gate_read(
            &(CorpusGateCfg){.path = path, .cap = SCRIPT_LENGTH * 4u, .place = SCRIPT_PLACE, .text = &text}))
    {
        mmgr_line_put(line, "  ");
        language_report_name(line, one->label, 14u);
        mmgr_line_put(line, "errored in the gate: ");
        corpus_gate_note_put(line, path, &text);
        mmgr_line_ch(line, '\n');
        return made;
    }
    if (text.count < SCRIPT_LENGTH)
    {
        mmgr_line_put(line, "  ");
        language_report_name(line, one->label, 14u);
        mmgr_line_put(line, "passed the gate and holds ");
        mmgr_line_decimal(line, text.count, 1u);
        mmgr_line_put(line, " characters, under the ");
        mmgr_line_decimal(line, SCRIPT_LENGTH, 1u);
        mmgr_line_put(line, " needed\n");
    }
    else
    {
        made = language_report_web(text.symbols, SCRIPT_LENGTH, SCRIPT_RANKS, SCRIPT_PLACE, web);
    }
    corpus_gate_released(&text);
    return made;
}

// the distance between two texts by their labels into `apart`: 1, or 0 where one of them is not there
static int script_apart(const LanguageFamilyCfg *field, const char *one, const char *other, double *apart)
{
    const unsigned int left = language_report_row(field, one);
    const unsigned int right = language_report_row(field, other);
    if ((left == field->row_count) || (right == field->row_count))
    {
        return 0;
    }
    *apart = language_report_apart(field, left, right);
    return 1;
}

static void script_value_put(VerbaLinea *line, const char *label, double value, const char *end)
{
    mmgr_line_put(line, label);
    mmgr_line_fixed(line, value, 4u, 0u, EMBED_FALSE);
    mmgr_line_put(line, end);
}

static void script_report_put(VerbaLinea *line, const LanguageFamilyCfg *field)
{
    double changed = 0.0;
    double kept = 0.0;
    mmgr_line_put(line, "\n  one language, two character sets, one collection\n");
    const int has_changed = script_apart(field, "simplified", "traditional", &changed);
    const int has_kept = script_apart(field, "traditional", "hongkong", &kept);
    if (has_changed)
    {
        script_value_put(line, "    simplified to traditional      ", changed, "\n");
    }
    if (has_kept)
    {
        script_value_put(line, "    traditional to hong kong       ", kept, "  both traditional, a control\n");
    }
    mmgr_line_put(line, "\n  against other languages, for scale\n");
    for (unsigned int at = 0u; at < SCRIPT_SCALES; at += 1u)
    {
        double apart = 0.0;
        if (script_apart(field, s_scales[at][0], s_scales[at][1], &apart))
        {
            mmgr_line_put(line, "    ");
            language_report_name(line, s_scales[at][0], 14u);
            mmgr_line_put(line, "to ");
            language_report_name(line, s_scales[at][1], 14u);
            script_value_put(line, "", apart, "\n");
        }
    }
    if (!has_changed || !has_kept)
    {
        return;
    }
    script_value_put(line, "\n    changing the characters costs ", changed, "\n");
    script_value_put(line, "    to keep them costs               ", kept, "\n");
    double sum = 0.0;
    unsigned int others = 0u;
    for (unsigned int at = 0u; at < SCRIPT_OTHERS; at += 1u)
    {
        double apart = 0.0;
        others += script_apart(field, "simplified", s_others[at], &apart) ? 1u : 0u;
        sum += apart;
    }
    if (others != 0u)
    {
        const double mean = sum / (double)others;
        script_value_put(line, "    another language costs         ", mean, " on average\n");
        mmgr_line_put(line, "    the writing matters more than the language: ");
        mmgr_line_put(line, (changed > mean) ? "yes\n" : "no\n");
    }
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    // The squares last to the end of the program, past the cells of each text: the persistent tier
    double *const values = (double *)platform_cell_cleared((unsigned long long)SCRIPT_TEXTS * SCRIPT_WIDTH,
                                                           EMBED_SIZEOF(double), SCRIPT_PLACE,
                                                           PLATFORM_TIER_PERSISTENT);
    LanguageFamilyRow rows[SCRIPT_TEXTS];
    LanguageFamilyRow spare[SCRIPT_TEXTS];
    unsigned int kept = 0u;
    int ok = values != EMBED_NULL;
    for (unsigned int at = 0u; ok && (at < SCRIPT_TEXTS); at += 1u)
    {
        double *const web = &values[(unsigned long long)kept * SCRIPT_WIDTH];
        const int made = script_web(line, folder, &s_texts[at], web);
        ok = made != LANGUAGE_WEB_NO_ROOM;
        if (made == LANGUAGE_WEB_MADE)
        {
            rows[kept] = (LanguageFamilyRow){.name = s_texts[at].label, .values = web};
            kept += 1u;
        }
    }
    if (!ok)
    {
        mmgr_line_put(line, "  the pool cannot hold the measurement\n");
        return 1;
    }
    if (kept < SCRIPT_LEAST)
    {
        mmgr_line_put(line, "  too few loaded\n");
        return 0;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = rows, .bytes = EMBED_SIZEOF(LanguageFamilyRow), .scratch = spare,
                     .count = (embed_word)kept, .order = language_report_row_order);
    const LanguageFamilyCfg field = {.rows = rows, .row_count = kept, .width = SCRIPT_WIDTH};
    mmgr_line_put(line, "  each read from ");
    mmgr_line_decimal(line, SCRIPT_LENGTH, 1u);
    mmgr_line_put(line, " characters\n\n");
    language_report_table(line, &field, 14u, 12u);
    script_report_put(line, &field);
    return 0;
}
