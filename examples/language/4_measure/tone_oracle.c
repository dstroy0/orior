// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-041
//
// How much of a language is its tone, where the tone can come off exactly? For Section 4.13 of
// theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh tone_oracle [corpora]
//
// Three languages here have tone or pitch that no one can take off. Chinese puts it in the character, and to take it
// off takes the word off. Thai divides it between marks and the class of the first consonant, and no set of code points
// is the tone. Japanese never writes its pitch.
//
// Vietnamese writes six tones as marks on a Latin letter, apart from the marks of its vowels. Acute, grave, hook above,
// tilde and dot below are the tone. Circumflex, breve and horn are the vowel, and they stay. Thus the tone alone comes
// off, and what the measurement loses is what tone was worth to it.
//
// A syllable of Vietnamese has six senses under six tones. With no marks six words become one, and each letter stays in
// its place. That takes much of the language away. If the measurement does not move, it never followed what tone holds.
//
// Every other language loses all of its marks, as a control. The accents of French tell few words apart, and their loss
// is much smaller. The difference between those two losses is what tone is worth.
#include "compute/instrument/corpus_gate/corpus_gate.h"
#include "compute/instrument/text_marks/text_marks.h"
#include "compute/instrument/unicode_class/unicode_class.h"
#include "compute/instrument/unicode_form/unicode_form.h"
#include "platform/platform.h"

#include "../language_report.h"

#define TONE_PLACE platform_place_g_program_owner
#define TONE_LENGTH 400000u
#define TONE_RANKS 64u
#define TONE_WIDTH (TONE_RANKS * TONE_RANKS)
#define TONE_LANGUAGES 6u
// the squares that the report on Vietnamese alone needs
#define TONE_WEBS 3u

// a language, the prefix of its file, what its marks do, and 1 where only its tones come off
typedef struct
{
    const char *language;
    const char *prefix;
    const char *note;
    int tones;
} ToneLanguage;

static const ToneLanguage s_languages[TONE_LANGUAGES] = {{"vietnamese", "para_", "six tones, written as marks", 1},
                                                         {"french", "para_", "accents, distinguishing few words", 0},
                                                         {"spanish", "para_", "accents, mostly stress", 0},
                                                         {"czech", "para2_", "marks for sounds, not tone", 0},
                                                         {"turkish", "para2_", "marks for sounds, not tone", 0},
                                                         {"romanian", "para_", "marks for sounds, not tone", 0}};

// what a text gives before and after its marks come off
typedef struct
{
    unsigned int carried;
    unsigned int distinct_before;
    unsigned int distinct_after;
    double *before;
    double *after;
} ToneLoss;

// the largest text at 4 bytes a symbol, its form D, the ranks of each, and the squares
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 27u;
}

// The square of a text, with the count of its distinct symbols. 1, or 0 where the pool cannot meet the ranks
static int tone_web(const unsigned int *symbols, unsigned int count, double *web, unsigned int *distinct)
{
    SymbolRanking ranking;
    if (!symbol_ranking_made(
            &(SymbolRankingCfg){.symbols = symbols, .count = count, .place = TONE_PLACE, .ranking = &ranking}))
    {
        return 0;
    }
    const int made = symbol_web(&ranking, TONE_RANKS, web);
    *distinct = ranking.distinct;
    symbol_ranking_released(&ranking);
    return made;
}

// The squares of TONE_LENGTH symbols with their marks and with none. 1, or 0 where the pool cannot meet a cell
static int tone_lost(const unsigned int *symbols, int tones, ToneLoss *loss)
{
    unsigned int *form = EMBED_NULL;
    unsigned int form_count = 0u;
    if (!text_marks_off(&(TextMarksCfg){.symbols = symbols,
                                        .count = TONE_LENGTH,
                                        .marks = tones ? text_marks_tones : EMBED_NULL,
                                        .mark_count = tones ? TEXT_MARKS_TONES : 0u,
                                        .place = TONE_PLACE,
                                        .form = &form,
                                        .form_count = &form_count,
                                        .carried = &loss->carried}))
    {
        return 0;
    }
    form_count = unicode_form_composed(form, form_count);
    const int ok = tone_web(symbols, TONE_LENGTH, loss->before, &loss->distinct_before) &&
                   tone_web(form, form_count, loss->after, &loss->distinct_after);
    platform_cell_released(form, TONE_PLACE);
    return ok;
}

// The line of one language. 1, or 0 where the pool cannot meet a cell
static int tone_language_put(VerbaLinea *line, const ToneLanguage *language, const unsigned int *symbols,
                             ToneLoss *loss)
{
    unsigned int letters = 0u;
    for (unsigned int at = 0u; at < TONE_LENGTH; at += 1u)
    {
        letters += (unicode_class(symbols[at]).type == UNICODE_TYPE_LETTER) ? 1u : 0u;
    }
    if (!tone_lost(symbols, language->tones, loss))
    {
        return 0;
    }
    mmgr_line_put(line, "  ");
    language_report_name(line, language->language, 12u);
    language_report_name(line, language->note, 30u);
    language_report_number(line, (double)loss->carried / (double)((letters != 0u) ? letters : 1u), 3u, 9u);
    mmgr_line_ch(line, ' ');
    language_report_number(line, (double)loss->distinct_before - (double)loss->distinct_after, 0u, 9u);
    mmgr_line_ch(line, ' ');
    mmgr_line_fixed(line, symbol_web_distance(loss->before, loss->after, TONE_WIDTH), 4u, 0u, EMBED_FALSE);
    mmgr_line_ch(line, '\n');
    return 1;
}

// Vietnamese against another part of itself, and against itself with no tone. `loss` holds the squares of its first
// part. 1, or 0 where the pool cannot meet a cell
static int tone_itself_put(VerbaLinea *line, const unsigned int *symbols, ToneLoss *loss, double *second)
{
    unsigned int distinct = 0u;
    if (!tone_lost(symbols, 1, loss) || !tone_web(&symbols[TONE_LENGTH], TONE_LENGTH, second, &distinct))
    {
        return 0;
    }
    mmgr_line_put(line, "\n  vietnamese against another part of itself   ");
    mmgr_line_fixed(line, symbol_web_distance(loss->before, second, TONE_WIDTH), 4u, 0u, EMBED_FALSE);
    mmgr_line_put(line, "\n  vietnamese against itself with tone gone    ");
    mmgr_line_fixed(line, symbol_web_distance(loss->before, loss->after, TONE_WIDTH), 4u, 0u, EMBED_FALSE);
    mmgr_line_ch(line, '\n');
    return 1;
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    // The squares last to the end of the program, past the cells of each text: the persistent tier
    double *const webs = (double *)platform_cell_cleared(TONE_WEBS * TONE_WIDTH, EMBED_SIZEOF(double), TONE_PLACE,
                                                         PLATFORM_TIER_PERSISTENT);
    int ok = webs != EMBED_NULL;
    ToneLoss loss = {.before = webs, .after = ok ? &webs[TONE_WIDTH] : EMBED_NULL};
    mmgr_line_put(line, "  ");
    language_report_name(line, "language", 12u);
    language_report_name(line, "what its marks do", 30u);
    language_report_name(line, "marks", 9u);
    language_report_name(line, "distinct", 9u);
    mmgr_line_put(line, "reading moves\n");
    // the languages, then the two parts of the first one
    for (unsigned int at = 0u; ok && (at <= TONE_LANGUAGES); at += 1u)
    {
        const int parts = at == TONE_LANGUAGES;
        const ToneLanguage *const language = &s_languages[parts ? 0u : at];
        char path[TEXT_CORPUS_PATH];
        unsigned long long size = 0ULL;
        CorpusGateText text;
        if (parts)
        {
            mmgr_line_put(line, "\n  the marks column is how many marks there are per character\n"
                                "  the distinct column is how many characters the language loses\n"
                                "  vietnamese is stripped of its tone only, every other language of all its marks\n");
        }
        if (!language_report_path(path, TEXT_CORPUS_PATH, folder, language->prefix, language->language) ||
            !platform_file_size(path, &size))
        {
            if (!parts)
            {
                mmgr_line_put(line, "  ");
                language_report_name(line, language->language, 12u);
                mmgr_line_put(line, "not present\n");
            }
            continue;
        }
        if (!corpus_gate_read(&(CorpusGateCfg){
                .path = path, .cap = TONE_LENGTH * (parts ? 3u : 2u), .clean = 0, .place = TONE_PLACE, .text = &text}))
        {
            continue;
        }
        if (text.count >= (TONE_LENGTH * (parts ? 2u : 1u)))
        {
            ok = parts ? tone_itself_put(line, text.symbols, &loss, &webs[2u * TONE_WIDTH])
                       : tone_language_put(line, language, text.symbols, &loss);
        }
        corpus_gate_released(&text);
    }
    if (!ok)
    {
        mmgr_line_put(line, "  the pool cannot hold the measurement\n");
        return 1;
    }
    return 0;
}
