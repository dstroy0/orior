// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
//
// Every corpus with a language in its name through the gate, and what other writing is in it (theory/workbooks/orior,
// Section 4.13).
//
//   Usage:  utils/maint/analysis/build_analysis.sh gate_report
//
// The program changes no file. It says what each file is, and which ones have more in them than the language of their
// name. The survey in gate_sweep.c puts the same answer in a file for the measurements.
#include "compute/instrument/corpus_gate/corpus_gate.h"
#include "compute/instrument/text_corpus/text_corpus.h"
#include "memoria_operor/memoria_operor.h"

#include "../survey_files.h"

#define REPORT_FOLDER "build/corpora"
#define REPORT_CAP 400000u
#define REPORT_CLEAN 90u
#define REPORT_NAME 34u

typedef struct
{
    SurveyShare share;
    const char *name;
    const char *language;
} ReportRow;

// a text of the cap as symbols, beside the names of the folder
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 26u;
}

// the lowest share first. The names are in their order already, and the sort keeps it for two equal shares
static int report_order(const void *left, const void *right)
{
    const ReportRow *const one = (const ReportRow *)left;
    const ReportRow *const other = (const ReportRow *)right;
    return survey_share_order(&one->share, &other->share);
}

static int report_wanted(const char *name)
{
    static const char *const s_starts[] = {"lang_", "wiki_", "para_", "para2_", "drav_", "cc_", "source_"};
    int wanted = 0;
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_starts) / EMBED_SIZEOF(s_starts[0])); at += 1u)
    {
        wanted = wanted || survey_starts(name, s_starts[at]);
    }
    return wanted;
}

static const char *report_verdict(const SurveyShare *share)
{
    if (!corpus_gate_reaches(share->own, share->letters, CORPUS_GATE_FLOOR))
    {
        return "below the floor, would error";
    }
    if (!corpus_gate_reaches(share->own, share->letters, REPORT_CLEAN))
    {
        return "carries other writing";
    }
    return corpus_gate_reaches(share->own, share->letters, CORPUS_GATE_WHOLE) ? "" : "a little other writing";
}

// The share of one corpus into the next row. 1, or 0 where the text does not read
static int report_checked(const char *name, unsigned int scripts, ReportRow *rows, unsigned int *count)
{
    char path[SURVEY_PATH];
    unsigned int *symbols = EMBED_NULL;
    unsigned int symbol_count = 0u;
    SurveyShare share = {0u, 0u};
    if (!survey_path(REPORT_FOLDER, name, path) ||
        !text_corpus_file(&(TextCorpusFileCfg){
            .path = path, .cap = REPORT_CAP, .place = SURVEY_PLACE, .symbols = &symbols, .count = &symbol_count}))
    {
        return 0;
    }
    share.own = corpus_gate_own(symbols, symbol_count, scripts, &share.letters);
    platform_cell_released(symbols, SURVEY_PLACE);
    if (share.letters >= CORPUS_GATE_LETTERS)
    {
        rows[*count] = (ReportRow){.share = share, .name = name, .language = corpus_gate_language(name)};
        *count += 1u;
    }
    return 1;
}

static void report_put(VerbaLinea *line, const ReportRow *rows, unsigned int count, unsigned int unchecked)
{
    unsigned int low = 0u;
    unsigned int mixed = 0u;
    mmgr_line_put(line, "  ");
    mmgr_line_decimal(line, count, 1u);
    mmgr_line_put(line, " corpora have a known writing and were checked, ");
    mmgr_line_decimal(line, unchecked, 1u);
    mmgr_line_put(line, " have none\n\n  corpus                             should be    is        verdict\n");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(line, "  ");
        survey_text_put(line, rows[at].name, REPORT_NAME, REPORT_NAME + 1u);
        mmgr_line_put_columns(line, rows[at].language, 13u);
        survey_value_put(line, survey_share_value(&rows[at].share), 3u, 10u);
        mmgr_line_put(line, report_verdict(&rows[at].share));
        mmgr_line_ch(line, '\n');
        const int floor = corpus_gate_reaches(rows[at].share.own, rows[at].share.letters, CORPUS_GATE_FLOOR);
        const int clean = corpus_gate_reaches(rows[at].share.own, rows[at].share.letters, REPORT_CLEAN);
        low += floor ? 0u : 1u;
        mixed += (floor && !clean) ? 1u : 0u;
    }
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, low, 1u);
    mmgr_line_put(line, " would error outright, ");
    mmgr_line_decimal(line, mixed, 1u);
    mmgr_line_put(line, " carry noticeable other writing\n");
    if (low != 0u)
    {
        mmgr_line_put(line, "  errored: ");
        for (unsigned int at = 0u; at < low; at += 1u)
        {
            mmgr_line_put(line, (at != 0u) ? ", " : "");
            mmgr_line_put(line, rows[at].name);
        }
        mmgr_line_ch(line, '\n');
    }
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    SurveyFiles files;
    unsigned int count = 0u;
    unsigned int unchecked = 0u;
    if (survey_listed(REPORT_FOLDER, ".txt", &files) != SURVEY_LISTED)
    {
        mmgr_line_put(line, "  no folder of corpora at " REPORT_FOLDER "\n");
        return 1;
    }
    const unsigned long long bytes = ((unsigned long long)files.count + 1ULL) * EMBED_SIZEOF(ReportRow);
    ReportRow *const rows = (ReportRow *)platform_cell_taken(bytes, SURVEY_PLACE, PLATFORM_TIER_TEMPORARY);
    ReportRow *const spare = (ReportRow *)platform_cell_taken(bytes, SURVEY_PLACE, PLATFORM_TIER_TEMPORARY);
    int ok = (rows != EMBED_NULL) && (spare != EMBED_NULL);
    for (unsigned int at = 0u; ok && (at < files.count); at += 1u)
    {
        const char *const name = files.names[at].name;
        const unsigned int scripts = report_wanted(name) ? corpus_gate_scripts(name) : 0u;
        unchecked += (report_wanted(name) && (scripts == 0u)) ? 1u : 0u;
        ok = (scripts == 0u) || report_checked(name, scripts, rows, &count);
    }
    if (ok)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = rows, .bytes = EMBED_SIZEOF(ReportRow), .scratch = spare,
                         .count = (embed_word)count, .order = report_order);
        report_put(line, rows, count, unchecked);
    }
    else
    {
        mmgr_line_put(line, "  a corpus did not read\n");
    }
    platform_cell_released(spare, SURVEY_PLACE);
    platform_cell_released(rows, SURVEY_PLACE);
    survey_released(&files);
    return ok ? 0 : 1;
}
