// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-008
//
// Does the one clean success rest on a use of letters that two languages share? For Section 4.13 of
// theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh click_letters [corpora]
//
// Zulu and Xhosa are 0.0756 apart, the closest pair that any example here measures. The program nguni_test takes it for
// a test with no confound left: a close pair, one script, one text and one set of translators.
//
// There is a confound, and it is in the script. Nguni languages write their click consonants with c, x and q. No other
// language here uses those letters so, and clicks are common in ordinary Nguni words. The two languages share a
// convention that nothing else in the corpus shares. Three letters then have a frequency unlike every other Latin
// alphabet, and this measurement follows a surface of that type everywhere else.
//
// The program measures two things. The first is how often each language in the Latin alphabet uses those letters. It
// says whether the convention is as distinct as it must be. The second is the same pair with those three letters out of
// every language alike. It says whether the pair stays close without them.
//
// If it stays close, the pair was about the languages. If it does not, the closest pair here is two conventions that
// agree, and no test here was free of a confound.
#include "compute/instrument/corpus_gate/corpus_gate.h"
#include "compute/instrument/symbol_web/symbol_web.h"
#include "compute/instrument/text_corpus/text_corpus.h"
#include "compute/instrument/unicode_class/unicode_class.h"
#include "memoria_operor/memoria_operor.h"

#include "../language_report.h"

#define CLICK_PLACE platform_place_g_program_owner
#define CLICK_LENGTH 700000u
#define CLICK_RANKS 64u
#define CLICK_WIDTH (CLICK_RANKS * CLICK_RANKS)
// the least languages for a report, and the least letters for a share
#define CLICK_LEAST 6u
#define CLICK_LETTERS_LEAST 1000u
#define CLICK_AFRICAN 6u
#define CLICK_BESIDE 9u
#define CLICK_FILES (CLICK_AFRICAN + CLICK_BESIDE)
#define CLICK_PAIRS 6u
#define CLICK_COUNT 3u

static const char *const s_african[CLICK_AFRICAN] = {"zulu", "xhosa", "shona", "somali", "wolof", "afrikaans"};
// languages in the Latin alphabet from the same translated text, for what those letters do in the ordinary
static const char *const s_beside[CLICK_BESIDE] = {"english",    "spanish",    "french",   "german",  "swedish",
                                                   "indonesian", "vietnamese", "romanian", "albanian"};

static const char *const s_pairs[CLICK_PAIRS][2] = {{"zulu", "xhosa"},  {"zulu", "shona"},     {"zulu", "somali"},
                                                    {"xhosa", "wolof"}, {"english", "german"}, {"spanish", "french"}};

// a language, its text, and its uses of c, x and q in a thousand letters
typedef struct
{
    const char *name;
    unsigned int *symbols;
    unsigned int count;
    int measured;
    double uses[CLICK_COUNT];
    double together;
} ClickText;

// the texts at 4 bytes a symbol and twice the length, a cut copy of one, its ranks and four squares
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

static int click_order(const void *left, const void *right)
{
    // the name is the first member of both records, and the order of the rows reads the name alone
    const LanguageFamilyRow one = {.name = ((const ClickText *)left)->name};
    const LanguageFamilyRow other = {.name = ((const ClickText *)right)->name};
    return language_report_row_order(&one, &other);
}

// the place of a symbol among c, x and q in either case, or CLICK_COUNT where it is none of them
static unsigned int click_letter(unsigned int symbol)
{
    static const char letters[CLICK_COUNT] = {'c', 'x', 'q'};
    unsigned int at = 0u;
    // the case of a letter of ASCII is the bit 0x20
    while ((at < CLICK_COUNT) && ((symbol | 0x20u) != (unsigned int)letters[at]))
    {
        at += 1u;
    }
    return at;
}

// Each text of the names whose file is there and holds half the length, cut to the length. The count of the texts
static unsigned int click_read(const char *folder, const char *prefix, const char *const *names, unsigned int count,
                               ClickText *texts, unsigned int kept)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        char path[TEXT_CORPUS_PATH];
        CorpusGateText text;
        if (!language_report_path(path, TEXT_CORPUS_PATH, folder, prefix, names[at]) ||
            !corpus_gate_read(
                &(CorpusGateCfg){.path = path, .cap = CLICK_LENGTH * 2u, .place = CLICK_PLACE, .text = &text}))
        {
            continue;
        }
        if (text.count < (CLICK_LENGTH / 2u))
        {
            corpus_gate_released(&text);
            continue;
        }
        texts[kept] = (ClickText){.name = names[at],
                                  .symbols = text.symbols,
                                  .count = (text.count < CLICK_LENGTH) ? text.count : CLICK_LENGTH};
        kept += 1u;
    }
    return kept;
}

static void click_uses(ClickText *text)
{
    unsigned int found[CLICK_COUNT + 1u] = {0u};
    unsigned int letters = 0u;
    for (unsigned int at = 0u; at < text->count; at += 1u)
    {
        letters += (unicode_class(text->symbols[at]).type == UNICODE_TYPE_LETTER) ? 1u : 0u;
        found[click_letter(text->symbols[at])] += 1u;
    }
    text->measured = letters >= CLICK_LETTERS_LEAST;
    for (unsigned int at = 0u; text->measured && (at < CLICK_COUNT); at += 1u)
    {
        text->uses[at] = (1000.0 * (double)found[at]) / (double)letters;
        text->together += text->uses[at];
    }
}

static int click_nguni(const ClickText *text)
{
    const LanguageFamilyRow row = {.name = text->name};
    const LanguageFamilyCfg one = {.rows = &row, .row_count = 1u};
    return (language_report_row(&one, "zulu") == 0u) || (language_report_row(&one, "xhosa") == 0u);
}

static void click_uses_put(VerbaLinea *line, ClickText *texts, unsigned int count)
{
    mmgr_line_put(line, "  how often c, x and q are used, per thousand characters\n  ");
    language_report_name(line, "language", 14u);
    language_report_name(line, "c", 9u);
    language_report_name(line, "x", 9u);
    language_report_name(line, "q", 9u);
    mmgr_line_put(line, "the three together\n");
    double sums[2] = {0.0, 0.0};
    unsigned int held[2] = {0u, 0u};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        click_uses(&texts[at]);
        if (!texts[at].measured)
        {
            continue;
        }
        mmgr_line_put(line, "  ");
        language_report_name(line, texts[at].name, 14u);
        for (unsigned int letter = 0u; letter < CLICK_COUNT; letter += 1u)
        {
            language_report_number(line, texts[at].uses[letter], 2u, 9u);
            mmgr_line_ch(line, ' ');
        }
        mmgr_line_fixed(line, texts[at].together, 2u, 0u, EMBED_FALSE);
        mmgr_line_ch(line, '\n');
        const unsigned int side = click_nguni(&texts[at]) ? 1u : 0u;
        sums[side] += texts[at].together;
        held[side] += 1u;
    }
    if ((held[0] != 0u) && (held[1] != 0u))
    {
        mmgr_line_put(line, "\n  the two nguni languages use them ");
        mmgr_line_fixed(line, (sums[1] / (double)held[1]) / (sums[0] / (double)held[0]), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(line, " times as often as the rest\n");
    }
}

// The square of a text as it is, and its square with the three letters out. `room` holds the cut text
static int click_webs(const ClickText *text, unsigned int *room, double *plain, double *stripped)
{
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < text->count; at += 1u)
    {
        if (click_letter(text->symbols[at]) == CLICK_COUNT)
        {
            room[kept] = text->symbols[at];
            kept += 1u;
        }
    }
    const int made = language_report_web(text->symbols, text->count, CLICK_RANKS, CLICK_PLACE, plain);
    const int cut = language_report_web(room, kept, CLICK_RANKS, CLICK_PLACE, stripped);
    return (made < cut) ? made : cut;
}

// Each pair whose two languages are there, as written and with the letters out. 1, or 0 where the pool has no room
static int click_pairs_put(VerbaLinea *line, const ClickText *texts, unsigned int count)
{
    LanguageFamilyRow rows[CLICK_FILES];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        rows[at] = (LanguageFamilyRow){.name = texts[at].name};
    }
    const LanguageFamilyCfg field = {.rows = rows, .row_count = count};
    // four squares and the room of a cut text, to the end of this call: the temporary tier
    double *const webs = (double *)platform_cell_taken(4ULL * CLICK_WIDTH * EMBED_SIZEOF(double), CLICK_PLACE,
                                                       PLATFORM_TIER_TEMPORARY);
    unsigned int *const room = (unsigned int *)platform_cell_taken(CLICK_LENGTH * EMBED_SIZEOF(unsigned int),
                                                                   CLICK_PLACE, PLATFORM_TIER_TEMPORARY);
    int ok = (webs != EMBED_NULL) && (room != EMBED_NULL);
    mmgr_line_put(line, "\n  the pairing, with those characters retained and with them gone from every language\n  ");
    language_report_name(line, "", 26u);
    language_report_name(line, "as written", 11u);
    mmgr_line_put(line, "c, x, q removed\n");
    for (unsigned int pair = 0u; ok && (pair < CLICK_PAIRS); pair += 1u)
    {
        const unsigned int one = language_report_row(&field, s_pairs[pair][0]);
        const unsigned int other = language_report_row(&field, s_pairs[pair][1]);
        if ((one == count) || (other == count))
        {
            continue;
        }
        const int first = click_webs(&texts[one], room, webs, &webs[2u * CLICK_WIDTH]);
        const int second = click_webs(&texts[other], room, &webs[CLICK_WIDTH], &webs[3u * CLICK_WIDTH]);
        ok = (first != LANGUAGE_WEB_NO_ROOM) && (second != LANGUAGE_WEB_NO_ROOM);
        if ((first != LANGUAGE_WEB_MADE) || (second != LANGUAGE_WEB_MADE))
        {
            continue;
        }
        char label[32];
        VerbaLinea words = mmgr_line_over(label, EMBED_SIZEOF(label));
        mmgr_line_put(&words, s_pairs[pair][0]);
        mmgr_line_put(&words, " to ");
        mmgr_line_put(&words, s_pairs[pair][1]);
        (void)mmgr_line_finish(&words);
        mmgr_line_put(line, "  ");
        language_report_name(line, label, 26u);
        language_report_number(line, symbol_web_distance(webs, &webs[CLICK_WIDTH], CLICK_WIDTH), 4u, 11u);
        mmgr_line_ch(line, ' ');
        mmgr_line_fixed(line, symbol_web_distance(&webs[2u * CLICK_WIDTH], &webs[3u * CLICK_WIDTH], CLICK_WIDTH), 4u,
                        0u, EMBED_FALSE);
        mmgr_line_ch(line, '\n');
    }
    platform_cell_released(room, CLICK_PLACE);
    platform_cell_released(webs, CLICK_PLACE);
    return ok;
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    ClickText texts[CLICK_FILES];
    ClickText spare[CLICK_FILES];
    unsigned int count = click_read(folder, "afr_", s_african, CLICK_AFRICAN, texts, 0u);
    count = click_read(folder, "para_", s_beside, CLICK_BESIDE, texts, count);
    if (count < CLICK_LEAST)
    {
        mmgr_line_put(line, "  only ");
        mmgr_line_decimal(line, count, 1u);
        mmgr_line_put(line, " languages loaded\n");
        return 0;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = texts, .bytes = EMBED_SIZEOF(ClickText), .scratch = spare,
                     .count = (embed_word)count, .order = click_order);
    click_uses_put(line, texts, count);
    if (!click_pairs_put(line, texts, count))
    {
        mmgr_line_put(line, "  the pool cannot hold the measurement\n");
        return 1;
    }
    return 0;
}
