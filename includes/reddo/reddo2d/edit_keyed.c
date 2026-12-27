// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_keyed.c: a statement written with a new value for one key. Also a skin statement written with one more name
// or one less name in a list of its keys.
//
// A key and its value are two words. A key that the statement leaves out goes at its end, and a key with no value goes
// out with its value. A quoted value keeps its quotes.
//
// A list of a skin takes the words after its key up to the next key of a skin. A name goes after the last word of the
// list. A list that loses its last name loses its key too
#include "edit.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "statement.h"

// the keys of a skin, each the key of a list
#define KEYED_SKIN_KEYS 6u
static const char *const s_skin_keys[KEYED_SKIN_KEYS] = {"bones", "ik", "transform", "path", "physics", "slider"};

// The statement of the `count` words at `words` onto `out`, with `value_word` for the key `key_word` from the word
// `first` on. A key can stand at each `step` words from there. A `value_word` of EMBED_NULL takes the key and its value
// out
static int keyed_put(const Reddo2dEditCfg *args, const StatementWord *words, unsigned int count, unsigned int first,
                     unsigned int step)
{
    VerbaLinea *const out = args->out;
    const char *const end = args->text + args->length;
    const char *put = args->text;
    int found = 0;
    for (unsigned int at = first; !found && ((at + 1u) < count); at += step)
    {
        if (!statement_word_is(words[at], args->key_word))
        {
            continue;
        }
        const StatementWord value = words[at + 1u];
        // a key out goes with the blanks before it, from the end of the word before it
        const char *const from = (args->value_word != EMBED_NULL) ? statement_word_from(args->text, value)
                                                                  : statement_word_end(end, words[at - 1u]);
        (void)mmgr_line_put_n(out, put, (embed_word)(from - put));
        if (args->value_word != EMBED_NULL)
        {
            mmgr_line_put(out, args->value_word);
        }
        put = statement_word_end(end, value);
        found = 1;
    }
    (void)mmgr_line_put_n(out, put, (embed_word)(end - put));
    if (!found && (args->value_word != EMBED_NULL))
    {
        mmgr_line_ch(out, ' ');
        mmgr_line_put(out, args->key_word);
        mmgr_line_ch(out, ' ');
        mmgr_line_put(out, args->value_word);
    }
    return mmgr_line_ok(out) ? 1 : 0;
}

int reddo2d_edit_attachment_keyed(const Reddo2dEditCfg *args)
{
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    if ((statement_words_split(args->text, args->length, words, &count) != REDDO2D_READ) || (count < 3u) ||
        !statement_word_is(words[0], "attachment"))
    {
        return 0;
    }
    // each key of an attachment has one word as its value. Thus the step passes over the values
    return keyed_put(args, words, count, 3u, 2u);
}

int reddo2d_edit_keyed(const Reddo2dEditCfg *args)
{
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    if ((statement_words_split(args->text, args->length, words, &count) != REDDO2D_READ) || (count < 2u))
    {
        return 0;
    }
    return keyed_put(args, words, count, 2u, 1u);
}

int edit_bone_keyed(const Reddo2dEditCfg *args)
{
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    if ((statement_words_split(args->text, args->length, words, &count) != REDDO2D_READ) || (count < 2u) ||
        !statement_word_is(words[0], "bone"))
    {
        return 0;
    }
    // each key of a bone has one word as its value. Thus the step passes over the values
    int older = 0;
    for (unsigned int at = 2u; (at + 1u) < count; at += 2u)
    {
        older = older || statement_word_is(words[at], "transform");
    }
    Reddo2dEditCfg own = *args;
    const int inherits =
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->key_word, .other = "inherit", .cap = REDDO2D_CHAIN_BYTES);
    own.key_word = (older && inherits) ? "transform" : args->key_word;
    return keyed_put(&own, words, count, 2u, 2u);
}

// 1 where `word` is a key of a skin, else 0
static int keyed_skin_key(StatementWord word)
{
    int key = 0;
    for (unsigned int at = 0u; at < KEYED_SKIN_KEYS; at += 1u)
    {
        key = key || statement_word_is(word, s_skin_keys[at]);
    }
    return key;
}

// The list of the key `key_word` in the `count` words of a skin at `words`. Its key goes into `key_out` and the word
// past its last name into `end_out`. 1, or 0 where the skin has no such key
static int keyed_list_found(const Reddo2dEditCfg *args, const StatementWord *words, unsigned int count,
                            unsigned int *key_out, unsigned int *end_out)
{
    unsigned int key = count;
    for (unsigned int at = 2u; (key == count) && (at < count); at += 1u)
    {
        key = statement_word_is(words[at], args->key_word) ? at : key;
    }
    unsigned int end = (key < count) ? (key + 1u) : count;
    // `export` has a truth after it, and it ends a list too
    while ((end < count) && !keyed_skin_key(words[end]) && !statement_word_is(words[end], "export"))
    {
        end += 1u;
    }
    *key_out = key;
    *end_out = end;
    return key < count;
}

// the name `value_word` in the list from the word `from` to the word `end`, its place, or `end` where it has none
static unsigned int keyed_name_found(const Reddo2dEditCfg *args, const StatementWord *words, unsigned int from,
                                     unsigned int end)
{
    unsigned int found = end;
    for (unsigned int at = from; (found == end) && (at < end); at += 1u)
    {
        found = statement_word_is(words[at], args->value_word) ? at : found;
    }
    return found;
}

// The words of the skin statement at `text` into `words`, and their count into `count`. 1, or 0 where the text is no
// skin statement or `key_word` is no key of a skin
static int keyed_skin_split(const Reddo2dEditCfg *args, StatementWord *words, unsigned int *count)
{
    // a key of a skin is under REDDO2D_CHAIN_BYTES, and so is its length
    const StatementWord key = {
        args->key_word,
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->key_word, .cap = REDDO2D_CHAIN_BYTES)};
    return (statement_words_split(args->text, args->length, words, count) == REDDO2D_READ) && (*count >= 2u) &&
           statement_word_is(words[0], "skin") && keyed_skin_key(key);
}

int reddo2d_edit_skin_linked(const Reddo2dEditCfg *args)
{
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    unsigned int key = 0u;
    unsigned int end = 0u;
    if (!keyed_skin_split(args, words, &count))
    {
        return 0;
    }
    const int listed = keyed_list_found(args, words, count, &key, &end);
    if (listed && (keyed_name_found(args, words, key + 1u, end) != end))
    {
        return 0;
    }
    VerbaLinea *const out = args->out;
    const char *const text_end = args->text + args->length;
    // a list takes the name after its last word, and a skin with no such list takes the key and the name at its end
    const char *const at = listed ? statement_word_end(text_end, words[end - 1u]) : text_end;
    (void)mmgr_line_put_n(out, args->text, (embed_word)(at - args->text));
    mmgr_line_ch(out, ' ');
    if (!listed)
    {
        mmgr_line_put(out, args->key_word);
        mmgr_line_ch(out, ' ');
    }
    mmgr_line_put(out, args->value_word);
    (void)mmgr_line_put_n(out, at, (embed_word)(text_end - at));
    return mmgr_line_ok(out) ? 1 : 0;
}

int reddo2d_edit_skin_unlinked(const Reddo2dEditCfg *args)
{
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    unsigned int key = 0u;
    unsigned int end = 0u;
    if (!keyed_skin_split(args, words, &count) || !keyed_list_found(args, words, count, &key, &end))
    {
        return 0;
    }
    const unsigned int name = keyed_name_found(args, words, key + 1u, end);
    if (name == end)
    {
        return 0;
    }
    // The name goes out with the blanks before it. The last name of a list takes its key out too
    const char *const text_end = args->text + args->length;
    const unsigned int before = ((end - key) == 2u) ? (key - 1u) : (name - 1u);
    const char *const cut = statement_word_end(text_end, words[before]);
    const char *const past = statement_word_end(text_end, words[name]);
    (void)mmgr_line_put_n(args->out, args->text, (embed_word)(cut - args->text));
    (void)mmgr_line_put_n(args->out, past, (embed_word)(text_end - past));
    return mmgr_line_ok(args->out) ? 1 : 0;
}
