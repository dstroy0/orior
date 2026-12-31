// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// corpus_gate.c: the scripts of each language, the language in the name of a file, and the check of a text against them
#include "corpus_gate.h"
#include "../text_corpus/text_corpus.h"
#include "../unicode_class/unicode_class.h"
#include "cellularum_laboro/cellularum_laboro.h"

#define LATIN UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_LATIN)
#define CYRILLIC UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_CYRILLIC)
#define ARABIC UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_ARABIC)
#define DEVANAGARI UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_DEVANAGARI)

// a start of a name, and the scripts of what has it
typedef struct
{
    const char *start;
    unsigned int scripts;
} CorpusGateName;

// A language in two scripts passes in each of them. Serbian is Cyrillic and Latin, and a Latin text of it is whole
static const CorpusGateName s_languages[] = {
    {"arabic", ARABIC},
    {"persian", ARABIC},
    {"urdu", ARABIC},
    {"uyghur", ARABIC},
    {"sindhi", ARABIC},
    {"pashto", ARABIC},
    {"hebrew", UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_HEBREW)},
    {"amharic", UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_ETHIOPIC)},
    {"divehi", UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_THAANA)},
    {"greek", UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_GREEK)},
    {"russian", CYRILLIC},
    {"ukrainian", CYRILLIC},
    {"bulgarian", CYRILLIC},
    {"tajik", CYRILLIC},
    {"serbian", CYRILLIC | LATIN},
    {"tatar", CYRILLIC | LATIN},
    {"kazakh", CYRILLIC | LATIN},
    {"azerbaijani", CYRILLIC | LATIN},
    {"uzbek", CYRILLIC | LATIN},
    {"punjabi", UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_GURMUKHI) | ARABIC},
    {"hindi", DEVANAGARI},
    {"marathi", DEVANAGARI},
    {"nepali", DEVANAGARI},
    {"sanskrit", DEVANAGARI},
    {"bengali", UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_BENGALI)},
    {"gujarati", UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_GUJARATI)},
    {"oriya", UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_ORIYA)},
    {"sinhala", UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_SINHALA)},
    {"tamil", UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_TAMIL)},
    {"telugu", UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_TELUGU)},
    {"kannada", UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_KANNADA)},
    {"malayalam", UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_MALAYALAM)},
    {"thai", UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_THAI)},
    {"burmese", UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_MYANMAR)},
    {"khmer", UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_KHMER)},
    {"lao", UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_LAO)},
    {"korean", UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_HANGUL)},
    {"chinese", UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_CJK)},
    {"georgian", UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_GEORGIAN)},
    {"armenian", UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_ARMENIAN)},
    {"japanese", UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_CJK) | UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_HIRAGANA) |
                     UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_KATAKANA)},
    {"english", LATIN},
    {"french", LATIN},
    {"german", LATIN},
    {"spanish", LATIN},
    {"italian", LATIN},
    {"portuguese", LATIN},
    {"dutch", LATIN},
    {"swedish", LATIN},
    {"danish", LATIN},
    {"norwegian", LATIN},
    {"icelandic", LATIN},
    {"finnish", LATIN},
    {"estonian", LATIN},
    {"hungarian", LATIN},
    {"polish", LATIN},
    {"czech", LATIN},
    {"slovenian", LATIN},
    {"croatian", LATIN},
    {"slovak", LATIN},
    {"romanian", LATIN},
    {"albanian", LATIN},
    {"turkish", LATIN},
    {"vietnamese", LATIN},
    {"indonesian", LATIN},
    {"malay", LATIN},
    {"tagalog", LATIN},
    {"cebuano", LATIN},
    {"swahili", LATIN},
    {"afrikaans", LATIN},
    {"welsh", LATIN},
    {"irish", LATIN},
    {"breton", LATIN},
    {"catalan", LATIN},
    {"esperanto", LATIN},
    {"latin", LATIN},
    {"maori", LATIN},
    {"malagasy", LATIN},
    {"haitian", LATIN},
    {"somali", LATIN},
    {"hausa", LATIN},
    {"lithuanian", LATIN},
    {"latvian", LATIN},
    {"bosnian", LATIN},
};

// a start of a name, and the language of what has it
typedef struct
{
    const char *start;
    const char *language;
} CorpusGateCollection;

// The collections of one language, whose names do not say it
static const CorpusGateCollection s_collections[] = {
    {"author_", "english"},  {"recipe_", "english"}, {"rule_", "english"},    {"kind_", "english"},
    {"english_", "english"}, {"frecipe_", "french"}, {"finnish_", "finnish"}, {"german_", "german"},
    {"greek_", "greek"},     {"french_", "french"},  {"spanish_", "spanish"},
};

// The prefixes that a name of a language comes after. The table has `para2_` before `para_`
static const char *const s_prefixes[] = {"lang_", "wiki_", "para2_", "para_", "drav_", "cc_", "source_", "sinitic_"};

#define CORPUS_GATE_ITEMS(table_) ((unsigned int)(EMBED_SIZEOF(table_) / EMBED_SIZEOF((table_)[0])))

static embed_word corpus_gate_length(const char *text)
{
    return EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
}

static int corpus_gate_starts(const char *text, const char *start)
{
    return EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = start,
                      .other_cap = PLATFORM_TEXT_TO_TERMINATOR)
               ? 1
               : 0;
}

// the name of the file with no folder before it
static const char *corpus_gate_base(const char *path)
{
    const char *const slash =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '/');
    const char *const past = (slash != EMBED_NULL) ? &slash[1] : path;
    const char *const back =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = past, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\\');
    return (back != EMBED_NULL) ? &back[1] : past;
}

// the row of the language that the name of a file gives, or EMBED_NULL
static const CorpusGateName *corpus_gate_named(const char *path)
{
    const CorpusGateName *found = EMBED_NULL;
    const char *stem = corpus_gate_base(path);
    int collection = 0;
    for (unsigned int at = 0u; !collection && (at < CORPUS_GATE_ITEMS(s_collections)); at += 1u)
    {
        collection = corpus_gate_starts(stem, s_collections[at].start);
        stem = collection ? s_collections[at].language : stem;
    }
    for (unsigned int at = 0u; !collection && (at < CORPUS_GATE_ITEMS(s_prefixes)); at += 1u)
    {
        if (corpus_gate_starts(stem, s_prefixes[at]))
        {
            stem = &stem[corpus_gate_length(s_prefixes[at])];
            break;
        }
    }
    // the longest language that the name starts with, as "malayalam" starts with "malay"
    embed_word longest = 0u;
    for (unsigned int at = 0u; at < CORPUS_GATE_ITEMS(s_languages); at += 1u)
    {
        const embed_word bytes = corpus_gate_length(s_languages[at].start);
        if ((bytes > longest) && corpus_gate_starts(stem, s_languages[at].start))
        {
            longest = bytes;
            found = &s_languages[at];
        }
    }
    return found;
}

unsigned int corpus_gate_scripts(const char *path)
{
    const CorpusGateName *const found = corpus_gate_named(path);
    return (found != EMBED_NULL) ? found->scripts : 0u;
}

const char *corpus_gate_language(const char *path)
{
    const CorpusGateName *const found = corpus_gate_named(path);
    return (found != EMBED_NULL) ? found->start : EMBED_NULL;
}

unsigned int corpus_gate_cut(unsigned int *symbols, unsigned int count, unsigned int scripts)
{
    unsigned int kept = 0u;
    int broken = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int symbol = symbols[at];
        const UnicodeClass found = unicode_class(symbol);
        if (unicode_space(symbol) ||
            ((found.type == UNICODE_TYPE_LETTER) && ((scripts & UNICODE_SCRIPT_BIT(found.script)) == 0u)))
        {
            broken = 1;
            continue;
        }
        // The space takes the place of at least one symbol that is out, and so the write stays behind the read
        if (broken && (kept != 0u))
        {
            symbols[kept] = ' ';
            kept += 1u;
        }
        broken = 0;
        symbols[kept] = symbol;
        kept += 1u;
    }
    return kept;
}

void corpus_gate_released(CorpusGateText *text)
{
    if (text == EMBED_NULL)
    {
        return;
    }
    platform_cell_released(text->symbols, text->place);
    text->symbols = EMBED_NULL;
    text->count = 0u;
}

unsigned int corpus_gate_own(const unsigned int *symbols, unsigned int count, unsigned int scripts,
                             unsigned int *letters)
{
    unsigned int own = 0u;
    unsigned int held = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const UnicodeClass found = unicode_class(symbols[at]);
        const int letter = found.type == UNICODE_TYPE_LETTER;
        held += letter ? 1u : 0u;
        own += (letter && ((scripts & UNICODE_SCRIPT_BIT(found.script)) != 0u)) ? 1u : 0u;
    }
    *letters = held;
    return own;
}

int corpus_gate_reaches(unsigned int own, unsigned int letters, unsigned int hundredths)
{
    // both sides are whole, and below 2^39
    return ((unsigned long long)own * 100ULL) >= ((unsigned long long)letters * hundredths);
}

int corpus_gate_checked(CorpusGateText *text, const char *path, int clean)
{
    const unsigned int scripts = corpus_gate_scripts(path);
    if (scripts == 0u)
    {
        text->answer = CORPUS_GATE_UNKNOWN;
        return 1;
    }
    text->own = corpus_gate_own(text->symbols, text->count, scripts, &text->letters);
    if ((text->letters < CORPUS_GATE_LETTERS) || corpus_gate_reaches(text->own, text->letters, CORPUS_GATE_WHOLE))
    {
        text->answer = (text->letters < CORPUS_GATE_LETTERS) ? CORPUS_GATE_SHORT : CORPUS_GATE_PURE;
        return 1;
    }
    const int low = !corpus_gate_reaches(text->own, text->letters, CORPUS_GATE_FLOOR);
    if (clean)
    {
        text->count = corpus_gate_cut(text->symbols, text->count, scripts);
        text->answer = low ? CORPUS_GATE_CUT_LOW : CORPUS_GATE_CUT;
        return 1;
    }
    text->answer = low ? CORPUS_GATE_REFUSED : CORPUS_GATE_LEFT;
    return !low;
}

int corpus_gate_read(const CorpusGateCfg *args)
{
    CorpusGateText *const text = args->text;
    *text = (CorpusGateText){.answer = CORPUS_GATE_UNREAD, .place = args->place};
    if (!text_corpus_file(&(TextCorpusFileCfg){.path = args->path,
                                               .cap = args->cap,
                                               .place = args->place,
                                               .symbols = &text->symbols,
                                               .count = &text->count}))
    {
        return 0;
    }
    const int passed = corpus_gate_checked(text, args->path, args->clean);
    if (!passed)
    {
        corpus_gate_released(text);
    }
    return passed;
}

void corpus_gate_note_put(VerbaLinea *line, const char *path, const CorpusGateText *text)
{
    const int cut = (text->answer == CORPUS_GATE_CUT) || (text->answer == CORPUS_GATE_CUT_LOW);
    mmgr_line_put(line, corpus_gate_base(path));
    if (text->answer == CORPUS_GATE_UNREAD)
    {
        mmgr_line_put(line, ": did not read");
        return;
    }
    if (text->answer == CORPUS_GATE_UNKNOWN)
    {
        mmgr_line_put(line, ": no script known for it, unchecked");
        return;
    }
    if (text->answer == CORPUS_GATE_SHORT)
    {
        mmgr_line_put(line, ": too few letters to check");
        return;
    }
    mmgr_line_put(line,
                  ((text->answer == CORPUS_GATE_REFUSED) || (text->answer == CORPUS_GATE_CUT_LOW)) ? ": only " : ": ");
    // the share as text. A text with an answer past this point has letters
    mmgr_line_fixed(line, (double)text->own / (double)text->letters, 3u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " its own writing");
    if (text->answer == CORPUS_GATE_REFUSED)
    {
        mmgr_line_put(line, ", below ");
        mmgr_line_fixed(line, (double)CORPUS_GATE_FLOOR / 100.0, 2u, 0u, EMBED_FALSE);
        mmgr_line_put(line, ", errored");
    }
    if (text->answer == CORPUS_GATE_LEFT)
    {
        mmgr_line_put(line, ", left as it is");
    }
    if (cut)
    {
        mmgr_line_put(line, ", cut to it, ");
        mmgr_line_decimal(line, text->count, 1u);
        mmgr_line_put(line, " characters left");
    }
}
