// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-022
//
// The parts of the distance between two books, outside Indo-European. For Section 4.13 of theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh japanese_variation [corpora]
//
// Over 1244 texts, 11 percent of what separates two German books is the author, 1 percent the century and 88 percent
// the book itself. That is a strong result on Germanic prose, one branch of one family. It is no result on all prose.
//
// Japanese can carry the same question from outside. It is not Indo-European, it uses three scripts at once, and it
// marks no end of a word. If the shares come back near the German ones, the result is about prose. If they do not, it
// was about Germanic.
//
// One difference is sure to come. How much Chinese character an author uses against how much syllabary is a choice of
// register, of period and of the author. Germanic has nothing like it. The share of the author must then be higher
// here, and that is a fact about Japanese and no change to the German number.
#include "cellularum_laboro/cellularum_laboro.h"
#include "compute/instrument/corpus_gate/corpus_gate.h"
#include "compute/instrument/symbol_web/symbol_web.h"
#include "compute/instrument/text_corpus/text_corpus.h"
#include "compute/instrument/unicode_class/unicode_class.h"
#include "memoria_operor/memoria_operor.h"

#include "../language_report.h"

#define JAPANESE_PLACE platform_place_g_program_owner
#define JAPANESE_LENGTH 30000u
#define JAPANESE_RANKS 64u
#define JAPANESE_WIDTH (JAPANESE_RANKS * JAPANESE_RANKS)
#define JAPANESE_SCRIPTS 3u
// the least characters of the three scripts, the least authors with two works, and the least pairs of a mean
#define JAPANESE_LETTERS_LEAST 100u
#define JAPANESE_AUTHORS_LEAST 4u
#define JAPANESE_PAIRS_LEAST 10u

// a work: its author, by the first work of that author, its square, and the shares of its three scripts
typedef struct
{
    TextCorpusLanguage author;
    unsigned int first;
    double mix[JAPANESE_SCRIPTS];
    double web[JAPANESE_WIDTH];
} JapaneseWork;

// the texts at 4 bytes a symbol and three times the length, the ranks of one, and a square for each
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 27u;
}

// The shares of the three scripts in a text into `mix`. 1, or 0 where it has too few characters of them
static int japanese_mix(const unsigned int *symbols, unsigned int count, double *mix)
{
    static const UnicodeScript scripts[JAPANESE_SCRIPTS] = {UNICODE_SCRIPT_CJK, UNICODE_SCRIPT_HIRAGANA,
                                                            UNICODE_SCRIPT_KATAKANA};
    unsigned int found[JAPANESE_SCRIPTS] = {0u};
    unsigned int total = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const UnicodeScript script = unicode_class(symbols[at]).script;
        for (unsigned int one = 0u; one < JAPANESE_SCRIPTS; one += 1u)
        {
            found[one] += (script == scripts[one]) ? 1u : 0u;
            total += (script == scripts[one]) ? 1u : 0u;
        }
    }
    for (unsigned int one = 0u; (total >= JAPANESE_LETTERS_LEAST) && (one < JAPANESE_SCRIPTS); one += 1u)
    {
        mix[one] = (double)found[one] / (double)total;
    }
    return total >= JAPANESE_LETTERS_LEAST;
}

// Every text that passes the gate and is long enough, into the works. The label of a text is its author, the number of
// the author and the number of the work. The count of the works, or the count of the texts and one more with no room
static unsigned int japanese_works(const TextCorpus *corpus, JapaneseWork *works)
{
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < corpus->text_count; at += 1u)
    {
        const TextCorpusText *const text = &corpus->texts[at];
        const char *const name = corpus->languages[text->language].name;
        CorpusGateText gated = {.symbols = text->symbols, .count = text->count, .place = JAPANESE_PLACE};
        JapaneseWork *const work = &works[kept];
        if (!corpus_gate_checked(&gated, text->label, 0) || (text->count < JAPANESE_LENGTH) ||
            !japanese_mix(text->symbols, JAPANESE_LENGTH, work->mix))
        {
            continue;
        }
        const int made =
            language_report_web(text->symbols, JAPANESE_LENGTH, JAPANESE_RANKS, JAPANESE_PLACE, work->web);
        if (made == LANGUAGE_WEB_NO_ROOM)
        {
            return corpus->text_count + 1u;
        }
        if (made == LANGUAGE_WEB_NONE)
        {
            continue;
        }
        // the reader took the number of the work off, and the number of the author is what follows the last "_"
        const char *const cut =
            EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '_');
        const embed_word bytes = (cut != EMBED_NULL) ? (embed_word)(cut - name)
                                                     : EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name,
                                                                  .cap = PLATFORM_TEXT_TO_TERMINATOR);
        work->author = (TextCorpusLanguage){{0}};
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = work->author.name, .src = name, .bytes = bytes);
        work->first = 0u;
        while (EMBED_CALL(memor.cmp, MemoriaCfg, .src = works[work->first].author.name, .other = work->author.name,
                          .bytes = TEXT_CORPUS_NAME) != 0)
        {
            work->first += 1u;
        }
        kept += 1u;
    }
    return kept;
}

static void japanese_percent_put(VerbaLinea *line, const char *label, double share, const char *end)
{
    mmgr_line_put(line, label);
    mmgr_line_fixed(line, 100.0 * share, 0u, 0u, EMBED_FALSE);
    mmgr_line_put(line, end);
}

static void japanese_mean_put(VerbaLinea *line, const char *label, double mean, unsigned int pairs)
{
    mmgr_line_put(line, label);
    mmgr_line_fixed(line, mean, 4u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " over ");
    mmgr_line_decimal(line, pairs, 1u);
    mmgr_line_put(line, " pairs\n");
}

// two works by one author against two works by two, on the square or on the shares of the scripts
static void japanese_shares_put(VerbaLinea *line, const JapaneseWork *works, unsigned int count, int mixed)
{
    double sums[2] = {0.0, 0.0};
    unsigned int pairs[2] = {0u, 0u};
    for (unsigned int one = 0u; one < count; one += 1u)
    {
        for (unsigned int other = one + 1u; other < count; other += 1u)
        {
            const unsigned int side = (works[one].first == works[other].first) ? 0u : 1u;
            sums[side] += mixed ? symbol_web_distance(works[one].mix, works[other].mix, JAPANESE_SCRIPTS)
                                : symbol_web_distance(works[one].web, works[other].web, JAPANESE_WIDTH);
            pairs[side] += 1u;
        }
    }
    if ((pairs[0] < JAPANESE_PAIRS_LEAST) || (pairs[1] < JAPANESE_PAIRS_LEAST))
    {
        return;
    }
    const double inside = sums[0] / (double)pairs[0];
    const double outside = sums[1] / (double)pairs[1];
    mmgr_line_put(line, mixed ? "\n  how the three writings are mixed\n" : "\n  which character follows which\n");
    japanese_mean_put(line, "    two works by one writer     ", inside, pairs[0]);
    japanese_mean_put(line, "    two works by two writers    ", outside, pairs[1]);
    japanese_percent_put(line, "    the writer accounts for ", (outside - inside) / outside,
                         " percent of the distance\n");
    japanese_percent_put(line, "    what remains is             ", inside / outside, " percent\n");
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    TextCorpus corpus;
    if (!text_corpus_read(&(TextCorpusCfg){.folder = folder,
                                           .prefix = "jp_",
                                           .numbered = 1,
                                           .cap = JAPANESE_LENGTH * 3u,
                                           .place = JAPANESE_PLACE,
                                           .corpus = &corpus}))
    {
        mmgr_line_put(line, "  the corpora did not read\n");
        return 1;
    }
    // The works last to the end of the program and grow with the corpus: the persistent tier. One more keeps a cell of
    // no works from no bytes
    JapaneseWork *const works = (JapaneseWork *)platform_cell_cleared(
        (unsigned long long)corpus.text_count + 1ULL, EMBED_SIZEOF(JapaneseWork), JAPANESE_PLACE,
        PLATFORM_TIER_PERSISTENT);
    const unsigned int count =
        (works != EMBED_NULL) ? japanese_works(&corpus, works) : (corpus.text_count + 1u);
    if (count > corpus.text_count)
    {
        mmgr_line_put(line, "  the pool cannot hold the measurement\n");
        return 1;
    }
    unsigned int authors = 0u;
    unsigned int repeated = 0u;
    for (unsigned int one = 0u; one < count; one += 1u)
    {
        unsigned int by_author = 0u;
        for (unsigned int other = 0u; other < count; other += 1u)
        {
            by_author += (works[other].first == one) ? 1u : 0u;
        }
        authors += (by_author != 0u) ? 1u : 0u;
        repeated += (by_author >= 2u) ? 1u : 0u;
    }
    mmgr_line_put(line, "  ");
    mmgr_line_decimal(line, count, 1u);
    mmgr_line_put(line, " works by ");
    mmgr_line_decimal(line, authors, 1u);
    mmgr_line_put(line, " writers, ");
    mmgr_line_decimal(line, repeated, 1u);
    mmgr_line_put(line, " of them with more than one work here\n  each cut to ");
    mmgr_line_decimal(line, JAPANESE_LENGTH, 1u);
    mmgr_line_put(line, " characters\n");
    if (repeated < JAPANESE_AUTHORS_LEAST)
    {
        mmgr_line_put(line, "\n  too few writers with more than one work\n");
        return 0;
    }
    japanese_shares_put(line, works, count, 0);
    japanese_shares_put(line, works, count, 1);
    mmgr_line_put(line, "\n  the German corpus gave the writer 11 percent and the rest 88\n");
    return 0;
}
