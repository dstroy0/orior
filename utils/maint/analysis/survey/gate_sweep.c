// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
//
// Every corpus through the gate, with its verdict in a file (theory/workbooks/orior, Section 4.13).
//
//   Usage:  utils/maint/analysis/build_analysis.sh gate_sweep
//
// A gate stops a corpus only where a measurement calls it. This goes over all of them one time and writes
// build/corpus_manifest.csv. A measurement can then read the verdict, and a corpus that no gate read has no row in the
// file.
//
// The gate finds writing that a person does not look for. A corpus of Greek had a lexicon in two languages in it, and
// seven Indic files had English in them, up to 30 percent of one. The program changes no corpus. A measurement reads
// the verdict and decides what to do.
#include "cellularum_laboro/cellularum_laboro.h"
#include "compute/instrument/corpus_gate/corpus_gate.h"
#include "compute/instrument/text_corpus/text_corpus.h"
#include "memoria_operor/memoria_operor.h"

#include "../survey_files.h"

#define SWEEP_FOLDER "build/corpora"
#define SWEEP_FILE "build/corpus_manifest.csv"
#define SWEEP_CAP 400000u
#define SWEEP_CLEAN 90u
#define SWEEP_NAME 34u
#define SWEEP_NAMED 24u
// the bytes of the file that one corpus can have
#define SWEEP_ROW (SURVEY_NAME + 96u)

typedef enum
{
    SWEEP_PASS,
    SWEEP_WATCH,
    SWEEP_CUT,
    SWEEP_ERROR,
    SWEEP_UNKNOWN,
    SWEEP_SHORT,
    SWEEP_VERDICTS
} SweepVerdict;

static const char *const s_verdicts[SWEEP_VERDICTS] = {"pass", "watch", "clean", "error", "unknown", "too short"};
static const char *const s_meanings[SWEEP_VERDICTS] = {
    "its own writing throughout, measure it as it is", "a little foreign writing, usually names and citations",
    "carries enough foreign writing to cut out first", "is not mostly the language it is named for",
    "no writing registered for it, never checked",     "not enough characters to judge"};

typedef struct
{
    const char *name;
    const char *language;
    SurveyShare share;
    SweepVerdict verdict;
} SweepRow;

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 26u;
}

// the lowest share first, and the order of the names for two equal shares
static int sweep_order(const void *left, const void *right)
{
    const SweepRow *const one = (const SweepRow *)left;
    const SweepRow *const other = (const SweepRow *)right;
    return survey_share_order(&one->share, &other->share);
}

static SweepVerdict sweep_verdict(const SurveyShare *share)
{
    if (share->letters < CORPUS_GATE_LETTERS)
    {
        return SWEEP_SHORT;
    }
    if (!corpus_gate_reaches(share->own, share->letters, CORPUS_GATE_FLOOR))
    {
        return SWEEP_ERROR;
    }
    if (!corpus_gate_reaches(share->own, share->letters, SWEEP_CLEAN))
    {
        return SWEEP_CUT;
    }
    return corpus_gate_reaches(share->own, share->letters, CORPUS_GATE_WHOLE) ? SWEEP_PASS : SWEEP_WATCH;
}

// one corpus as a row. 0 where the text does not read
static int sweep_checked(const char *name, SweepRow *row)
{
    char path[SURVEY_PATH];
    unsigned int *symbols = EMBED_NULL;
    unsigned int count = 0u;
    const unsigned int scripts = corpus_gate_scripts(name);
    *row = (SweepRow){.name = name, .language = "", .verdict = SWEEP_UNKNOWN};
    if (scripts == 0u)
    {
        return 1;
    }
    if (!survey_path(SWEEP_FOLDER, name, path) ||
        !text_corpus_file(&(TextCorpusFileCfg){
            .path = path, .cap = SWEEP_CAP, .place = SURVEY_PLACE, .symbols = &symbols, .count = &count}))
    {
        return 0;
    }
    row->language = corpus_gate_language(name);
    row->share.own = corpus_gate_own(symbols, count, scripts, &row->share.letters);
    row->verdict = sweep_verdict(&row->share);
    platform_cell_released(symbols, SURVEY_PLACE);
    return 1;
}

static int sweep_written(const SweepRow *rows, unsigned int count)
{
    const unsigned long long room = ((unsigned long long)count + 1ULL) * SWEEP_ROW;
    char *const bytes = (char *)platform_cell_taken(room, SURVEY_PLACE, PLATFORM_TIER_TEMPORARY);
    if (bytes == EMBED_NULL)
    {
        return 0;
    }
    VerbaLinea words = mmgr_line_over(bytes, (embed_word)room);
    mmgr_line_put(&words, "corpus,language,own_script,verdict,characters\n");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(&words, rows[at].name);
        mmgr_line_ch(&words, ',');
        mmgr_line_put(&words, rows[at].language);
        mmgr_line_ch(&words, ',');
        mmgr_line_fixed(&words, survey_share_value(&rows[at].share), 4u, 0u, EMBED_FALSE);
        mmgr_line_ch(&words, ',');
        mmgr_line_put(&words, s_verdicts[rows[at].verdict]);
        mmgr_line_ch(&words, ',');
        mmgr_line_decimal(&words, rows[at].share.letters, 1u);
        mmgr_line_ch(&words, '\n');
    }
    const int formed = mmgr_line_ok(&words);
    const embed_word length = mmgr_line_finish(&words);
    const int ok = formed && platform_file_written(SWEEP_FILE, bytes, length);
    platform_cell_released(bytes, SURVEY_PLACE);
    return ok;
}

static void sweep_counts_put(VerbaLinea *line, const SweepRow *rows, unsigned int count)
{
    unsigned int counts[SWEEP_VERDICTS] = {0u};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        counts[rows[at].verdict] += 1u;
    }
    mmgr_line_put(line, "  ");
    mmgr_line_decimal(line, count, 1u);
    mmgr_line_put(line, " corpora swept\n\n  verdict      count   what it means\n");
    for (unsigned int verdict = 0u; verdict < SWEEP_VERDICTS; verdict += 1u)
    {
        if (counts[verdict] != 0u)
        {
            mmgr_line_put(line, "  ");
            mmgr_line_put_columns(line, s_verdicts[verdict], 13u);
            survey_count_put(line, counts[verdict], 8u);
            mmgr_line_put(line, s_meanings[verdict]);
            mmgr_line_ch(line, '\n');
        }
    }
}

static void sweep_named_put(VerbaLinea *line, const SweepRow *sorted, unsigned int count, SweepVerdict verdict)
{
    int first = 1;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (sorted[at].verdict == verdict)
        {
            if (first)
            {
                mmgr_line_put(line, "\n  ");
                mmgr_line_put(line, s_verdicts[verdict]);
                mmgr_line_ch(line, '\n');
            }
            first = 0;
            mmgr_line_put(line, "    ");
            survey_text_put(line, sorted[at].name, SWEEP_NAME, SWEEP_NAME + 1u);
            mmgr_line_put_columns(line, sorted[at].language, 13u);
            survey_value_put(line, survey_share_value(&sorted[at].share), 3u, 0u);
            mmgr_line_ch(line, '\n');
        }
    }
}

// The kind of a corpus: its name up to the last underline. A name with none is its own kind
static SurveyName sweep_kind(const char *name)
{
    SurveyName kind = {{0}};
    const char *const last = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = SURVEY_NAME, .byte = '_');
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = SURVEY_NAME);
    // Explicit cast of a distance inside the name
    const embed_word kept = (last != EMBED_NULL) ? (embed_word)(last - name) : length;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = kind.name, .src = name, .bytes = kept);
    return kind;
}

static int sweep_kind_order(const void *left, const void *right)
{
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = left, .other = right, .bytes = SURVEY_NAME);
}

// the kinds of the corpora with no language in the table, each of them one time. 0 where the pool cannot meet a cell
static int sweep_unknown_put(VerbaLinea *line, const SweepRow *rows, unsigned int count)
{
    const unsigned long long bytes = ((unsigned long long)count + 1ULL) * EMBED_SIZEOF(SurveyName);
    SurveyName *const kinds = (SurveyName *)platform_cell_taken(bytes, SURVEY_PLACE, PLATFORM_TIER_TEMPORARY);
    SurveyName *const spare = (SurveyName *)platform_cell_taken(bytes, SURVEY_PLACE, PLATFORM_TIER_TEMPORARY);
    const int ok = (kinds != EMBED_NULL) && (spare != EMBED_NULL);
    unsigned int held = 0u;
    unsigned int put = 0u;
    for (unsigned int at = 0u; ok && (at < count); at += 1u)
    {
        if (rows[at].verdict == SWEEP_UNKNOWN)
        {
            kinds[held] = sweep_kind(rows[at].name);
            held += 1u;
        }
    }
    if (ok)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = kinds, .bytes = EMBED_SIZEOF(SurveyName), .scratch = spare,
                         .count = (embed_word)held, .order = sweep_kind_order);
    }
    for (unsigned int at = 0u; ok && (at < held); at += 1u)
    {
        if ((at == 0u) || (sweep_kind_order(&kinds[at - 1u], &kinds[at]) != 0))
        {
            if (put < SWEEP_NAMED)
            {
                mmgr_line_put(line, (put == 0u) ? "\n  never checked, by name: " : ", ");
                mmgr_line_put(line, kinds[at].name);
            }
            put += 1u;
        }
    }
    mmgr_line_put(line, (put != 0u) ? "\n" : "");
    if (put > SWEEP_NAMED)
    {
        mmgr_line_put(line, "  and ");
        mmgr_line_decimal(line, put - SWEEP_NAMED, 1u);
        mmgr_line_put(line, " more types\n");
    }
    platform_cell_released(spare, SURVEY_PLACE);
    platform_cell_released(kinds, SURVEY_PLACE);
    return ok;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    SurveyFiles files;
    if (survey_listed(SWEEP_FOLDER, ".txt", &files) != SURVEY_LISTED)
    {
        mmgr_line_put(line, "  no folder of corpora at " SWEEP_FOLDER "\n");
        return 1;
    }
    const unsigned long long bytes = ((unsigned long long)files.count + 1ULL) * EMBED_SIZEOF(SweepRow);
    SweepRow *const rows = (SweepRow *)platform_cell_taken(bytes, SURVEY_PLACE, PLATFORM_TIER_TEMPORARY);
    SweepRow *const spare = (SweepRow *)platform_cell_taken(bytes, SURVEY_PLACE, PLATFORM_TIER_TEMPORARY);
    int ok = (rows != EMBED_NULL) && (spare != EMBED_NULL);
    for (unsigned int at = 0u; ok && (at < files.count); at += 1u)
    {
        ok = sweep_checked(files.names[at].name, &rows[at]);
    }
    ok = ok && sweep_written(rows, files.count);
    if (ok)
    {
        sweep_counts_put(line, rows, files.count);
        // the names are in their order, and the unknown kinds come before the sort by the share
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = rows, .bytes = EMBED_SIZEOF(SweepRow), .scratch = spare,
                         .count = (embed_word)files.count, .order = sweep_order);
        sweep_named_put(line, rows, files.count, SWEEP_ERROR);
        sweep_named_put(line, rows, files.count, SWEEP_CUT);
        ok = sweep_unknown_put(line, rows, files.count);
        mmgr_line_put(line, "\n  wrote " SWEEP_FILE "\n");
    }
    if (!ok)
    {
        mmgr_line_put(line, "  a corpus did not read, or the file did not write\n");
    }
    platform_cell_released(spare, SURVEY_PLACE);
    platform_cell_released(rows, SURVEY_PLACE);
    survey_released(&files);
    return ok ? 0 : 1;
}
