// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// commands_keys.c: the calls of commands_keys.h, with the steps that only they take
#include "commands_keys.h"
#include "../../base/job_ring/job_ring.h"
#include "../../base/pool/pool.h"
#include "../../base/system_calls/command_line_base_calls.h"
#include "../../develop/deploy/devcontainer.h"
#include "../../formats/cfg_json/cfg_json.h"
#include "../../text/json_tree/json_tree.h"
#include "../../text/messages/messages.h"
#include "../../text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "commands.h"
#include "embed_types.h"
#include "reader_menus.h"

static const char *commands_mods_read(const CommandsCtx *args);

// the `bytes` more of `held` claimed. Returns where they start, or TEXT_NONE where the cells refuse the growth.
// Where they outgrow a cell, the code puts one of twice the capacity in its place until they fit. It copies the bytes
// through and gives the old back
unsigned long long commands_cell_claim(const CommandsCtx *args)
{
    if (args->held->used + args->bytes > args->held->capacity)
    {
        unsigned long long capacity = (args->held->capacity != 0ULL) ? args->held->capacity : 1024ULL;
        while (capacity < args->held->used + args->bytes)
        {
            capacity *= 2ULL;
        }
        const CarcerMovableEntry *const grown = g_platform_guard->movable_buf_alloc(capacity, g_command_line_owner);
        if (grown == EMBED_NULL)
        {
            return TEXT_NONE;
        }
        for (unsigned long long at = 0ULL; at < args->held->used; at += LABEL_MAX_LEN)
        {
            char piece[LABEL_MAX_LEN];
            const unsigned long long left = args->held->used - at;
            const unsigned long long size = (left < EMBED_SIZEOF(piece)) ? left : EMBED_SIZEOF(piece);
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = args->held->cell, .offset = (embed_word)at, .dst = piece, .bytes = (embed_word)size});
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = grown, .offset = (embed_word)at, .src = piece, .bytes = (embed_word)size});
        }
        if (args->held->cell != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_release(args->held->cell, g_command_line_owner);
        }
        args->held->cell = grown;
        args->held->capacity = capacity;
    }
    const unsigned long long at = args->held->used;
    args->held->used += args->bytes;
    return at;
}

// `length` bytes of `text` and a zero after them written at the end of `held`: where they start, or TEXT_NONE
// where the cells refuse the growth
unsigned long long commands_text_put(const CommandsCtx *args)
{
    const unsigned long long at =
        EMBED_CALL(commands_cell_claim, CommandsCtx, .held = args->held, .bytes = args->length + 1ULL);
    if (at == TEXT_NONE)
    {
        return at;
    }
    const char zero = '\0';
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = args->held->cell, .offset = (embed_word)at, .src = args->text, .bytes = (embed_word)args->length});
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = args->held->cell, .offset = (embed_word)(at + args->length), .src = &zero, .bytes = 1u});
    return at;
}

// a character in lower case
char commands_lower(const CommandsCtx *args)
{
    // Explicit cast reads the byte as its code point
    return (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_UPPER, .byte = (embed_u8)args->character}))
               ? (char)(args->character - 'A' + 'a')
               : args->character;
}

// whether the key `name` is `required`
int commands_is(const CommandsCtx *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = args->required, .cap = 32ULL});
}

// a key's name read: whether Alt is down, whether any other modifier is, and the key's own name after them
const char *commands_key_read(const CommandsCtx *args)
{
    const char *name = args->name;
    *args->alt = 0;
    *args->modded = 0;
    for (;;)
    {
        if (cellul.starts(&(CatenaFinitaCfg){.src = name, .other = "Alt+", .cap = 64ULL}))
        {
            *args->alt = 1;
            name += 4;
        }
        else if (cellul.starts(&(CatenaFinitaCfg){.src = name, .other = "Mod+", .cap = 64ULL}))
        {
            *args->modded = 1;
            name += 4;
        }
        else if (cellul.starts(&(CatenaFinitaCfg){.src = name, .other = "Shift+", .cap = 64ULL}))
        {
            *args->modded = 1;
            name += 6;
        }
        else
        {
            return name;
        }
    }
}

// the modifiers of a key's name read off its front, into `mods`, with Ctrl and Mod the same bit. Also the key's own
// name after them, with its bytes into `rest`
static const char *commands_mods_read(const CommandsCtx *args)
{
    const char *name = args->name;
    unsigned long long length = args->length;
    static const struct
    {
        const char *mark;
        unsigned long long bytes;
        unsigned int bit;
    } s_marks[] = {{"Ctrl+", 5ULL, 1u}, {"Mod+", 4ULL, 1u}, {"Alt+", 4ULL, 2u}, {"Shift+", 6ULL, 4u}};
    *args->mods = 0u;
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_marks) / EMBED_SIZEOF(s_marks[0]));)
    {
        if ((length >= s_marks[at].bytes) &&
            (memor.cmp(&(MemoriaCfg){.src = name, .other = s_marks[at].mark, .bytes = s_marks[at].bytes}) == 0))
        {
            *args->mods |= s_marks[at].bit;
            name += s_marks[at].bytes;
            length -= s_marks[at].bytes;
            at = 0u;
        }
        else
        {
            at += 1u;
        }
    }
    *args->rest = length;
    return name;
}

// Whether the `bytes` of the stroke `text` name the `length` bytes of the stroke `name`. A stroke is one press, its
// modifiers and its key
int commands_stroke_is(const CommandsCtx *args)
{
    unsigned int keys_mods = 0u;
    unsigned long long keys_rest = 0ULL;
    const char *const keys_key = EMBED_CALL(commands_mods_read, CommandsCtx, .name = args->text, .length = args->bytes,
                                            .mods = &keys_mods, .rest = &keys_rest);
    unsigned int mods = 0u;
    unsigned long long rest = 0ULL;
    const char *const key = EMBED_CALL(commands_mods_read, CommandsCtx, .name = args->name, .length = args->length,
                                       .mods = &mods, .rest = &rest);
    return (keys_rest != 0ULL) && (keys_rest == rest) && (keys_mods == mods) &&
           (memor.cmp(&(MemoriaCfg){.src = keys_key, .other = key, .bytes = rest}) == 0);
}

// the bytes of the first stroke of `left` bytes at `text`, up to its space, all of them where no space comes
unsigned long long commands_stroke_bytes(const char *text, unsigned long long left)
{
    const char *const space = cellul.chr(&(CatenaFinitaCfg){.src = text, .cap = (embed_word)left, .byte = ' '});
    // a space found lies inside the text
    return (space != EMBED_NULL) ? (unsigned long long)(space - text) : left;
}

// Whether the keys `keys` are a chord whose first stroke names the one stroke `name`
int commands_chord_first(const char *keys, const char *name)
{
    const unsigned long long keys_left = cellul.len(&(CatenaFinitaCfg){.src = keys, .cap = LABEL_MAX_LEN});
    const unsigned long long keys_stroke = commands_stroke_bytes(keys, keys_left);
    return (keys_stroke < keys_left) &&
           EMBED_CALL(commands_stroke_is, CommandsCtx, .text = keys, .bytes = keys_stroke, .name = name,
                      .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = 64ULL}));
}
