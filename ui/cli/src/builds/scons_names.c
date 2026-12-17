// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scons_names.c: what an SConstruct or SConscript declares about names and of other files. That is the names that its
// `Import` calls take, each word of their strings. Also the names that it exports, by `Export`'s strings, keywords and
// bare names, and by the strings of an `exports` given to an `SConscript` call. Last, the SConscripts that its
// `SConscript` calls read, by the strings of their first argument or by their `dirs`. The call joins each to their
// `name`, `SConscript` where the `SConscript` call gives none
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/text/text.h"
#include "scons_internal.h"

// The hand that the call passes an import to: the function and its context
typedef struct
{
    CliSconsSpan each;
    void *context;
} CliSconsHand;

// each word of a string passed to the hand
static void names_word_dispatch(const CliSconsSpanCfg *args)
{
    const CliSconsHand *const hand = args->context;
    const char *const text = args->file->text;
    unsigned long long walk = 0ULL;
    unsigned long long word_text = 0ULL;
    unsigned long long length = 0ULL;
    while (EMBED_CALL(cli_text_size_length.word_text, CliTextSizeLengthCfg, .text = text + args->from,
                      .size = args->to - args->from, .at_pointer = &walk, .word_text = &word_text, .length = &length))
    {
        EMBED_CALL(hand->each, CliSconsSpanCfg, .file = args->file, .context = hand->context,
                   .from = args->from + word_text, .to = args->from + word_text + length);
    }
}

// the strings of an `Import` call's arguments passed on, word by word
static void names_import_call(const CliSconsSpanCfg *args)
{
    void *context = args->context;
    unsigned long long from = args->from;
    unsigned long long to = args->to;
    EMBED_CALL(cli_scons_each_internal.strings, CliSconsEachCtx, .file = args->file, .from = from, .to = to,
               .each = names_word_dispatch, .context = context);
}

void cli_scons_import(const CliSconsNameCtx *args)
{
    CliSconsHand hand = {args->each, args->context};
    EMBED_CALL(cli_scons_name_internal.calls, CliSconsNameCtx, .file = args->file, .name = "Import",
               .each = names_import_call, .context = &hand);
}

// The hand that the call passes an exported name to: the function and its context
typedef struct
{
    void (*named)(const CliEachNameSizeCfg *args);
    void *context;
} CliSconsNamed;

// each word of a string passed on as an exported name
static void names_exported_words(const CliSconsSpanCfg *args)
{
    const CliSconsNamed *const hand = args->context;
    const char *const text = args->file->text;
    unsigned long long walk = 0ULL;
    unsigned long long word_text = 0ULL;
    unsigned long long length = 0ULL;
    while (EMBED_CALL(cli_text_size_length.word_text, CliTextSizeLengthCfg, .text = text + args->from,
                      .size = args->to - args->from, .at_pointer = &walk, .word_text = &word_text, .length = &length))
    {
        EMBED_CALL(hand->named, CliEachNameSizeCfg, .context = hand->context, .name = text + args->from + word_text,
                   .size = length);
    }
}

// an argument of an `Export` call: its keyword's name, or its strings' words and its bare name
static void names_export_argument(const CliSconsSpanCfg *args)
{
    void *context = args->context;
    unsigned long long from = args->from;
    unsigned long long to = args->to;
    const CliSconsNamed *const hand = context;
    const char *const text = args->file->text;
    unsigned long long name = 0ULL;
    unsigned long long name_size = 0ULL;
    unsigned long long value = 0ULL;
    if (EMBED_CALL(cli_scons_from_internal.keyword, CliSconsFromCtx, .file = args->file, .from = from, .to = to,
                   .name_u64s = &name, .name_size = &name_size, .value = &value))
    {
        EMBED_CALL(hand->named, CliEachNameSizeCfg, .context = hand->context, .name = text + name, .size = name_size);
        return;
    }
    EMBED_CALL(cli_scons_each_internal.strings, CliSconsEachCtx, .file = args->file, .from = from, .to = to,
               .each = names_exported_words, .context = context);
    unsigned long long bare_from = 0ULL;
    unsigned long long bare_to = 0ULL;
    EMBED_CALL(cli_text_size_from_u_64s.trim, CliTextSizeFromU64sCfg, .text = text + from, .size = to - from,
               .from_u64s = &bare_from, .to_u64s = &bare_to);
    if (bare_to == bare_from)
    {
        return;
    }
    for (unsigned long long walk = from + bare_from; walk < from + bare_to;)
    {
        unsigned long long length = 0ULL;
        if (!EMBED_CALL(cli_each_character.build_word_character, CliEachLetterCfg,
                        .character = EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = text,
                                                .size = from + bare_to, .at = walk, .length = &length)))
        {
            return;
        }
        walk += length;
    }
    EMBED_CALL(hand->named, CliEachNameSizeCfg, .context = hand->context, .name = text + from + bare_from,
               .size = bare_to - bare_from);
}

// the arguments of an `Export` call
static void names_export_call(const CliSconsSpanCfg *args)
{
    void *context = args->context;
    unsigned long long from = args->from;
    unsigned long long to = args->to;
    EMBED_CALL(cli_scons_each_internal.arguments, CliSconsEachCtx, .file = args->file, .from = from, .to = to,
               .each = names_export_argument, .context = context);
}

// an argument of an `SConscript` call: the strings of an `exports` keyword's value
static void names_exports_argument(const CliSconsSpanCfg *args)
{
    void *context = args->context;
    unsigned long long from = args->from;
    unsigned long long to = args->to;
    unsigned long long name = 0ULL;
    unsigned long long name_size = 0ULL;
    unsigned long long value = 0ULL;
    if (EMBED_CALL(cli_scons_from_internal.keyword, CliSconsFromCtx, .file = args->file, .from = from, .to = to,
                   .name_u64s = &name, .name_size = &name_size, .value = &value) &&
        (name_size == 7u) &&
        (memor.cmp(&(MemoriaCfg){.src = args->file->text + name, .other = "exports", .bytes = 7u}) == 0))
    {
        EMBED_CALL(cli_scons_each_internal.strings, CliSconsEachCtx, .file = args->file, .from = value, .to = to,
                   .each = names_exported_words, .context = context);
    }
}

// the arguments of an `SConscript` call, for what it exports
static void names_exports_call(const CliSconsSpanCfg *args)
{
    void *context = args->context;
    unsigned long long from = args->from;
    unsigned long long to = args->to;
    EMBED_CALL(cli_scons_each_internal.arguments, CliSconsEachCtx, .file = args->file, .from = from, .to = to,
               .each = names_exports_argument, .context = context);
}

void cli_scons_export(const CliSconsContextCtx *args)
{
    void *context = args->context;
    CliSconsNamed hand = {args->named, context};
    EMBED_CALL(cli_scons_name_internal.calls, CliSconsNameCtx, .file = args->file, .name = "Export",
               .each = names_export_call, .context = &hand);
    EMBED_CALL(cli_scons_name_internal.calls, CliSconsNameCtx, .file = args->file, .name = "SConscript",
               .each = names_exports_call, .context = &hand);
}

// the max arguments of one `SConscript` call and strings of its `dirs` read
#define CLI_SCONS_ARGUMENTS 256u

// An `SConscript` call as the call reads it: its arguments' spans, and how many. Also the name that the call joins its
// `dirs` to, and the scripts' hand
typedef struct
{
    unsigned long long from[CLI_SCONS_ARGUMENTS];
    unsigned long long to[CLI_SCONS_ARGUMENTS];
    unsigned int count;
    const char *name;
    unsigned long long name_size;
    CliSconsScript each;
    void *context;
} CliSconsCall;

// a string of `dirs` passed on as a script, its slashes at its end left off and the call's name joined to it
static void names_dir_string(const CliSconsSpanCfg *args)
{
    const CliSconsCall *const call = args->context;
    const char *const text = args->file->text;
    unsigned long long end = args->to;
    end = (args->from + EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg,
                                   .text = text + args->from, .at = end - args->from, .set = "/"));
    char written_text[1u << 12u];
    VerbaLinea written = {written_text, sizeof(written_text), 0ULL};
    mmgr_line_put_n(&written, text + args->from, end - args->from);
    mmgr_line_ch(&written, '/');
    mmgr_line_put_n(&written, call->name, call->name_size);
    if (mmgr_line_ok(&written))
    {
        EMBED_CALL(call->each, CliSconsScriptCfg, .context = call->context, .written = written_text, .size = written.at,
                   .from = args->from, .to = args->to);
    }
}

// an argument's span recorded
static void names_argument_store(const CliSconsSpanCfg *args)
{
    CliSconsCall *const call = args->context;
    if (call->count < CLI_SCONS_ARGUMENTS)
    {
        call->from[call->count] = args->from;
        call->to[call->count] = args->to;
        call->count += 1u;
    }
}

// a string of the first argument passed on as a script
static void names_script_string(const CliSconsSpanCfg *args)
{
    const CliSconsCall *const call = args->context;
    EMBED_CALL(call->each, CliSconsScriptCfg, .context = call->context, .written = args->file->text + args->from,
               .size = args->to - args->from, .from = args->from, .to = args->to);
}

// the first string from `from` to `to`, into `first`: 1, or 0 where there is none
static void names_first_string(const CliSconsSpanCfg *args)
{
    unsigned long long *const first = args->context;
    if (first[2] == 0u)
    {
        first[0] = args->from;
        first[1] = args->to;
        first[2] = 1u;
    }
}

// the scripts an `SConscript` call reads
static void names_script_call(const CliSconsSpanCfg *args)
{
    const void *context = args->context;
    unsigned long long from = args->from;
    unsigned long long to = args->to;
    CliSconsCall inner = {.count = 0u};
    const CliSconsCall *const outer = context;
    const char *const text = args->file->text;
    inner.each = outer->each;
    inner.context = outer->context;
    EMBED_CALL(cli_scons_each_internal.arguments, CliSconsEachCtx, .file = args->file, .from = from, .to = to,
               .each = names_argument_store, .context = &inner);
    const char *name = "SConscript";
    unsigned long long name_size = 10u;
    unsigned long long dirs_from = 0ULL;
    unsigned long long dirs_to = 0ULL;
    int dirs = 0;
    for (unsigned int at = 0u; at < inner.count; at += 1u)
    {
        unsigned long long key = 0ULL;
        unsigned long long key_size = 0ULL;
        unsigned long long value = 0ULL;
        if (EMBED_CALL(cli_scons_from_internal.keyword, CliSconsFromCtx, .file = args->file, .from = inner.from[at],
                       .to = inner.to[at], .name_u64s = &key, .name_size = &key_size, .value = &value))
        {
            if ((key_size == 4u) && (memor.cmp(&(MemoriaCfg){.src = text + key, .other = "dirs", .bytes = 4u}) == 0))
            {
                dirs = 1;
                dirs_from = value;
                dirs_to = inner.to[at];
            }
            else if ((key_size == 4u) &&
                     (memor.cmp(&(MemoriaCfg){.src = text + key, .other = "name", .bytes = 4u}) == 0))
            {
                unsigned long long first[3] = {0ULL, 0ULL, 0ULL};
                EMBED_CALL(cli_scons_each_internal.strings, CliSconsEachCtx, .file = args->file, .from = value,
                           .to = inner.to[at], .each = names_first_string, .context = first);
                const int found = first[2] != 0u;
                name = found ? (text + first[0]) : name;
                name_size = found ? (first[1] - first[0]) : name_size;
            }
            continue;
        }
        const unsigned long long lead =
            inner.from[at] + EMBED_CALL(cli_text_size_from_u_64s.lead, CliTextSizeFromU64sCfg,
                                        .text = text + inner.from[at], .size = inner.to[at] - inner.from[at]);
        if ((at == 0u) && (lead < inner.to[at]) && ((text[lead] == '"') || (text[lead] == '\'') || (text[lead] == '[')))
        {
            EMBED_CALL(cli_scons_each_internal.strings, CliSconsEachCtx, .file = args->file, .from = inner.from[at],
                       .to = inner.to[at], .each = names_script_string, .context = &inner);
        }
    }
    if (dirs)
    {
        inner.name = name;
        inner.name_size = name_size;
        EMBED_CALL(cli_scons_each_internal.strings, CliSconsEachCtx, .file = args->file, .from = dirs_from,
                   .to = dirs_to, .each = names_dir_string, .context = &inner);
    }
}

void cli_scons_read_scripts(const CliSconsContextEachScriptCtx *args)
{
    CliSconsScript each = args->each_scons_script;
    void *context = args->context;
    CliSconsCall outer = {.count = 0u, .each = each, .context = context};
    EMBED_CALL(cli_scons_name_internal.calls, CliSconsNameCtx, .file = args->file, .name = "SConscript",
               .each = names_script_call, .context = &outer);
}
