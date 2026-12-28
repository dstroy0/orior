// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// text_corpus.c: the texts of a folder. One walk counts the names and a second keeps them, as the walk of zarr_shard.c
// does. A sort puts the names in order. Each file then maps, and its symbols go to a cell of their count.
#include "text_corpus.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"
#include "text/utf8/utf8.h"

#define TEXT_CORPUS_SUFFIX ".txt"
#define TEXT_CORPUS_SUFFIX_OF_BYTES ".sym"
// the bytes of either suffix
#define TEXT_CORPUS_SUFFIX_BYTES 4u
// the character that takes the place of bytes that are no character
#define TEXT_CORPUS_REPLACED 0xFFFDu

// A walk of the folder. The first pass has no `labels` and counts. The second keeps each label, at max `most` of them
typedef struct
{
    const TextCorpusCfg *args;
    embed_word prefix_bytes;
    TextCorpusLanguage *labels;
    unsigned int most;
    unsigned int count;
    int ok;
} TextCorpusWalk;

static embed_word text_corpus_length(const char *text)
{
    return EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
}

static int text_corpus_same(const char *left, const char *right)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = left, .cap = TEXT_CORPUS_NAME, .other = right,
                      .other_cap = TEXT_CORPUS_NAME)
               ? 1
               : 0;
}

static const char *text_corpus_suffix(const TextCorpusCfg *args)
{
    return args->bytes ? TEXT_CORPUS_SUFFIX_OF_BYTES : TEXT_CORPUS_SUFFIX;
}

static void text_corpus_entry(void *context, const char *name, int folder)
{
    TextCorpusWalk *const walk = (TextCorpusWalk *)context;
    const embed_word bytes = text_corpus_length(name);
    if ((folder != 0) || (bytes < (walk->prefix_bytes + TEXT_CORPUS_SUFFIX_BYTES)))
    {
        return;
    }
    const embed_word kept = bytes - TEXT_CORPUS_SUFFIX_BYTES;
    const embed_iword prefix_differs = EMBED_CALL(memor.cmp, MemoriaCfg, .src = name, .other = walk->args->prefix,
                                                  .bytes = walk->prefix_bytes);
    const embed_iword suffix_differs = EMBED_CALL(memor.cmp, MemoriaCfg, .src = &name[kept],
                                                  .other = text_corpus_suffix(walk->args),
                                                  .bytes = TEXT_CORPUS_SUFFIX_BYTES);
    if ((prefix_differs != 0) || (suffix_differs != 0))
    {
        return;
    }
    if ((kept >= TEXT_CORPUS_NAME) || ((walk->labels != EMBED_NULL) && (walk->count == walk->most)))
    {
        walk->ok = 0;
        return;
    }
    TextCorpusLanguage label = {{0}};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = label.name, .src = name, .bytes = kept);
    if ((walk->args->skip != EMBED_NULL) && text_corpus_same(label.name, walk->args->skip))
    {
        return;
    }
    if (walk->labels != EMBED_NULL)
    {
        walk->labels[walk->count] = label;
    }
    walk->count += 1u;
}

// The names fill to their bound with zeros. The order of the whole bound is then the order of the names
static int text_corpus_name_order(const void *left, const void *right)
{
    const embed_iword differs =
        EMBED_CALL(memor.cmp, MemoriaCfg, .src = left, .other = right, .bytes = TEXT_CORPUS_NAME);
    return (differs == 0) ? 0 : ((differs < 0) ? -1 : 1);
}

static int text_corpus_names_sorted(TextCorpusLanguage *names, unsigned int count, unsigned int place)
{
    if (count < 2u)
    {
        return 1;
    }
    void *const spare = platform_cell_taken((unsigned long long)count * EMBED_SIZEOF(TextCorpusLanguage), place,
                                            PLATFORM_TIER_TEMPORARY);
    if (spare == EMBED_NULL)
    {
        return 0;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = names, .bytes = EMBED_SIZEOF(TextCorpusLanguage), .scratch = spare,
                     .count = (embed_word)count, .order = text_corpus_name_order);
    platform_cell_released(spare, place);
    return 1;
}

// The bytes at `at` that start one character and do not finish it. The first byte sets how many bytes can follow, and
// the bounds of the second byte. It is at least 1
static unsigned long long text_corpus_broken(const unsigned char *bytes, unsigned long long size, unsigned long long at)
{
    const unsigned char lead = bytes[at];
    unsigned int follows = 0u;
    unsigned char low = 0x80u;
    unsigned char high = 0xBFu;
    if ((lead >= 0xC2u) && (lead <= 0xDFu))
    {
        follows = 1u;
    }
    else if ((lead >= 0xE0u) && (lead <= 0xEFu))
    {
        follows = 2u;
        low = (lead == 0xE0u) ? 0xA0u : low;
        high = (lead == 0xEDu) ? 0x9Fu : high;
    }
    else if ((lead >= 0xF0u) && (lead <= 0xF4u))
    {
        follows = 3u;
        low = (lead == 0xF0u) ? 0x90u : low;
        high = (lead == 0xF4u) ? 0x8Fu : high;
    }
    unsigned long long taken = 1ULL;
    while ((taken <= follows) && ((at + taken) < size) && (bytes[at + taken] >= low) && (bytes[at + taken] <= high))
    {
        taken += 1ULL;
        low = 0x80u;
        high = 0xBFu;
    }
    return taken;
}

unsigned int text_corpus_symbols(const unsigned char *bytes, unsigned long long size, unsigned int *symbols,
                                 unsigned int cap)
{
    unsigned int count = 0u;
    unsigned long long at = 0ULL;
    while ((at < size) && (count < cap))
    {
        const Utf8AtCfg here = {.text = (const char *)bytes, .at = at, .size = size};
        if (utf8_whole(&here) == 0ULL)
        {
            symbols[count] = TEXT_CORPUS_REPLACED;
            at += text_corpus_broken(bytes, size, at);
        }
        else
        {
            unsigned long long taken = 0ULL;
            const unsigned int symbol = utf8_character(
                &(Utf8AtCfg){.text = (const char *)bytes, .at = at, .size = size, .length = &taken});
            at += taken;
            at += ((symbol == '\r') && (at < size) && (bytes[at] == '\n')) ? 1ULL : 0ULL;
            symbols[count] = ((symbol == '\r') || (symbol == '\n')) ? (unsigned int)' ' : symbol;
        }
        count += 1u;
    }
    return count;
}

unsigned int text_corpus_byte_symbols(const unsigned char *bytes, unsigned long long size, unsigned int *symbols,
                                      unsigned int cap)
{
    const unsigned long long most = (size < cap) ? size : cap;
    unsigned int count = 0u;
    for (unsigned long long at = 0ULL; at < most; at += 1ULL)
    {
        const unsigned char byte = bytes[at];
        at += ((byte == '\r') && ((at + 1ULL) < most) && (bytes[at + 1ULL] == '\n')) ? 1ULL : 0ULL;
        symbols[count] = ((byte == '\r') || (byte == '\n')) ? (unsigned int)' ' : byte;
        count += 1u;
    }
    return count;
}

// The file of `label` into the next text of the corpus. A text below the least takes no place. 1, or 0 where the system
// does not map the file or the pool cannot meet the symbols
static int text_corpus_text_read(const TextCorpusCfg *args, const TextCorpusLanguage *label, unsigned int *symbols)
{
    char path[TEXT_CORPUS_PATH];
    VerbaLinea line = mmgr_line_over(path, TEXT_CORPUS_PATH);
    mmgr_line_put(&line, args->folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, label->name);
    mmgr_line_put(&line, text_corpus_suffix(args));
    const int formed = mmgr_line_ok(&line);
    (void)mmgr_line_finish(&line);
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = formed ? platform_file_mapped(path, &size) : EMBED_NULL;
    if (bytes == EMBED_NULL)
    {
        return 0;
    }
    const unsigned int count = args->bytes ? text_corpus_byte_symbols(bytes, size, symbols, args->cap)
                                           : text_corpus_symbols(bytes, size, symbols, args->cap);
    platform_file_unmapped(bytes, size);
    if (count < args->least)
    {
        return 1;
    }
    TextCorpus *const corpus = args->corpus;
    TextCorpusText *const text = &corpus->texts[corpus->text_count];
    // The symbols last as long as the corpus, past this call: the persistent tier
    text->symbols = (unsigned int *)platform_cell_taken((unsigned long long)count * EMBED_SIZEOF(unsigned int),
                                                        args->place, PLATFORM_TIER_PERSISTENT);
    if (text->symbols == EMBED_NULL)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text->symbols, .src = symbols,
               .bytes = (embed_word)count * EMBED_SIZEOF(unsigned int));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text->label, .src = label->name, .bytes = TEXT_CORPUS_NAME);
    text->count = count;
    corpus->text_count += 1u;
    return 1;
}

// the language in a label: what the prefix leaves, and with a number, what comes before the last "_"
static TextCorpusLanguage text_corpus_language(const TextCorpusCfg *args, const char *label)
{
    const char *const stem = &label[text_corpus_length(args->prefix)];
    embed_word bytes = text_corpus_length(stem);
    const char *const cut = (args->numbered != 0) ? EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = stem,
                                                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '_')
                                                  : EMBED_NULL;
    bytes = (cut != EMBED_NULL) ? (embed_word)(cut - stem) : bytes;
    TextCorpusLanguage language = {{0}};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = language.name, .src = stem, .bytes = bytes);
    return language;
}

// each language of the texts once and in order, and the place of each text's language
static int text_corpus_languages(const TextCorpusCfg *args)
{
    TextCorpus *const corpus = args->corpus;
    if (corpus->text_count == 0u)
    {
        return 1;
    }
    // The languages last as long as the corpus, past this call: the persistent tier
    corpus->languages = (TextCorpusLanguage *)platform_cell_cleared(
        corpus->text_count, EMBED_SIZEOF(TextCorpusLanguage), args->place, PLATFORM_TIER_PERSISTENT);
    if (corpus->languages == EMBED_NULL)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < corpus->text_count; at += 1u)
    {
        corpus->languages[at] = text_corpus_language(args, corpus->texts[at].label);
    }
    if (!text_corpus_names_sorted(corpus->languages, corpus->text_count, args->place))
    {
        return 0;
    }
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < corpus->text_count; at += 1u)
    {
        if ((kept == 0u) || (text_corpus_name_order(&corpus->languages[kept - 1u], &corpus->languages[at]) != 0))
        {
            corpus->languages[kept] = corpus->languages[at];
            kept += 1u;
        }
    }
    corpus->language_count = kept;
    for (unsigned int at = 0u; at < corpus->text_count; at += 1u)
    {
        const TextCorpusLanguage language = text_corpus_language(args, corpus->texts[at].label);
        unsigned int low = 0u;
        unsigned int high = kept;
        while ((low + 1u) < high)
        {
            const unsigned int middle = low + ((high - low) / 2u);
            const int past = text_corpus_name_order(&corpus->languages[middle], &language) > 0;
            high = past ? middle : high;
            low = past ? low : middle;
        }
        corpus->texts[at].language = low;
    }
    return 1;
}

void text_corpus_released(TextCorpus *corpus)
{
    if (corpus == EMBED_NULL)
    {
        return;
    }
    const unsigned int place = corpus->place;
    platform_cell_released(corpus->languages, place);
    for (unsigned int at = corpus->text_count; at > 0u; at -= 1u)
    {
        platform_cell_released(corpus->texts[at - 1u].symbols, place);
    }
    platform_cell_released(corpus->texts, place);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = corpus, .bytes = EMBED_SIZEOF(*corpus), .val = 0u);
    corpus->place = place;
}

int text_corpus_read(const TextCorpusCfg *args)
{
    if ((args == EMBED_NULL) || (args->corpus == EMBED_NULL) || (args->folder == EMBED_NULL) ||
        (args->prefix == EMBED_NULL) || (args->cap == 0u))
    {
        return 0;
    }
    TextCorpus *const corpus = args->corpus;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = corpus, .bytes = EMBED_SIZEOF(*corpus), .val = 0u);
    corpus->place = args->place;
    TextCorpusWalk walk = {.args = args, .prefix_bytes = text_corpus_length(args->prefix), .ok = 1};
    if (!platform_folder_listed(args->folder, text_corpus_entry, &walk) || !walk.ok)
    {
        return 0;
    }
    const unsigned int named = walk.count;
    if (named == 0u)
    {
        return 1;
    }
    // The texts last as long as the corpus, past this call: the persistent tier
    corpus->texts = (TextCorpusText *)platform_cell_cleared(named, EMBED_SIZEOF(TextCorpusText), args->place,
                                                            PLATFORM_TIER_PERSISTENT);
    TextCorpusLanguage *const labels = (TextCorpusLanguage *)platform_cell_cleared(
        named, EMBED_SIZEOF(TextCorpusLanguage), args->place, PLATFORM_TIER_TEMPORARY);
    unsigned int *const symbols = (unsigned int *)platform_cell_taken(
        (unsigned long long)args->cap * EMBED_SIZEOF(unsigned int), args->place, PLATFORM_TIER_TEMPORARY);
    int ok = (corpus->texts != EMBED_NULL) && (labels != EMBED_NULL) && (symbols != EMBED_NULL);
    if (ok)
    {
        walk.labels = labels;
        walk.most = named;
        walk.count = 0u;
        // a folder that changes between the two walks has another count, and the read refuses it
        ok = platform_folder_listed(args->folder, text_corpus_entry, &walk) && walk.ok && (walk.count == named);
    }
    ok = ok && text_corpus_names_sorted(labels, named, args->place);
    for (unsigned int at = 0u; ok && (at < named); at += 1u)
    {
        ok = text_corpus_text_read(args, &labels[at], symbols);
    }
    platform_cell_released(symbols, args->place);
    platform_cell_released(labels, args->place);
    ok = ok && text_corpus_languages(args);
    if (!ok)
    {
        text_corpus_released(corpus);
    }
    return ok;
}

int text_corpus_file(const TextCorpusFileCfg *args)
{
    *args->symbols = EMBED_NULL;
    *args->count = 0u;
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = platform_file_mapped(args->path, &size);
    if (bytes == EMBED_NULL)
    {
        return 0;
    }
    // a text holds no more symbols than bytes
    const unsigned long long most = ((args->cap != 0u) && (args->cap < size)) ? args->cap : size;
    const int fits = most <= 0xFFFFFFFFULL;
    // The caller keeps the symbols past this call: the persistent tier
    unsigned int *const symbols =
        fits ? (unsigned int *)platform_cell_taken(most * EMBED_SIZEOF(unsigned int), args->place,
                                                   PLATFORM_TIER_PERSISTENT)
             : EMBED_NULL;
    if (symbols != EMBED_NULL)
    {
        // Explicit cast to the width of a count, which `fits` holds the value to
        *args->count = text_corpus_symbols(bytes, size, symbols, (unsigned int)most);
        *args->symbols = symbols;
    }
    platform_file_unmapped(bytes, size);
    return symbols != EMBED_NULL;
}
