// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// command_line_bridge.c: the bridge at the command line. That is its keys listed, each with how many pairs it has and
// how many of them are open and closed. Where the reader gives a word, the list holds only the keys that contain it.
// Also one key displayed whole: its pairs with their verdicts and notes, the name that each .klm gives it, and each
// ruleset's entries of it. Every line has the file and line that the call reads it from
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/command_line_internal.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../editor/bridge.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"

// The command's work state, a cell taken as it starts and given back as it ends. It holds the bridge's tree, in a cell
// of its own, and a printed line
typedef struct
{
    Json json;
    char line[1u << 16u];
} CliBridgeWorkState;

typedef struct
{
    unsigned int node;
    const char *name;
    VerbaLinea *out;
    const char *path;
    const VerbaLinea *line;
    unsigned int key;
    unsigned int bridge;
    const char *root;
    const char *word_text;
    CliBridgeWorkState *work_state;
} CommandLineBridgeCtx;
// a string member of a node, the empty text where it has none
EMBED_INLINE const char *bridge_text(const CommandLineBridgeCtx *args)
{
    unsigned int node = args->node;
    const char *name = args->name;
    const char *const text =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &args->work_state->json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                      .json_read = &args->work_state->json, .object = node, .name = name),
                   .length_pointer = EMBED_NULL);
    return (text != EMBED_NULL) ? text : "";
}

// `{path}:{line}` written, the line counted from 1, of a node's `line`, counted from 0
EMBED_INLINE void bridge_at(const CommandLineBridgeCtx *args)
{
    unsigned int node = args->node;
    const unsigned int line = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                         .json_read = &args->work_state->json, .object = node, .name = "line");
    unsigned long long number = 0ULL;
    if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &args->work_state->json, .node = line,
                   .type = CFG_JSON_NUMBER))
    {
        const JsonTreeJsonNode *const one = &args->work_state->json.node[line];
        for (unsigned long long at = 0ULL; at < one->length; at += 1ULL)
        {
            const char digit = args->work_state->json.text[one->text + at];
            // Explicit cast reads the byte as its code point
            if (!(ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)digit})))
            {
                break;
            }
            number = number * 10ULL + (unsigned long long)(digit - '0');
        }
    }
    mmgr_line_put(args->out, args->path);
    mmgr_line_ch(args->out, ':');
    mmgr_line_decimal(args->out, number + 1ULL, 1u);
}

// the line written, its spaces at the end not
EMBED_INLINE void bridge_out(const CommandLineBridgeCtx *args)
{
    const unsigned long long size = mmgr_line_ok(args->line) ? args->line->at : 0ULL;
    EMBED_CALL(command_line_text_size_internal.out_line, CommandLineTextSizeCtx, .text = args->line->out,
               .size = EMBED_CALL(text_size_byte.trimmed_end, TextSizeByteCfg, .text = args->line->out, .size = size));
}

// how many pairs a key has, and how many of them are open and closed, the empty text for a key with none
EMBED_INLINE void bridge_pair_counts(const CommandLineBridgeCtx *args)
{
    const unsigned int pairs = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                          .json_read = &args->work_state->json, .object = args->key, .name = "pairs");
    const unsigned int count = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg,
                                          .json_read = &args->work_state->json, .node = pairs, .type = CFG_JSON_ARRAY)
                                   ? args->work_state->json.node[pairs].count
                                   : 0u;
    if (count == 0u)
    {
        return;
    }
    unsigned int open = 0u;
    unsigned int closed = 0u;
    for (unsigned int pair = args->work_state->json.node[pairs].first; pair != JSON_NONE;
         pair = args->work_state->json.node[pair].next)
    {
        const unsigned int verdict =
            EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &args->work_state->json,
                       .object = pair, .name = "verdict");
        if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &args->work_state->json,
                       .node = verdict, .type = CFG_JSON_OBJECT))
        {
            open += (cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(bridge_text, CommandLineBridgeCtx,
                                                                    .work_state = args->work_state, .node = verdict,
                                                                    .name = "word"),
                                                  .other = "open",
                                                  .cap = POOL_BYTES}))
                        ? 1u
                        : 0u;
            closed += (cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(bridge_text, CommandLineBridgeCtx,
                                                                      .work_state = args->work_state, .node = verdict,
                                                                      .name = "word"),
                                                    .other = "closed",
                                                    .cap = POOL_BYTES}))
                          ? 1u
                          : 0u;
        }
    }
    mmgr_line_decimal(args->out, count, 1u);
    mmgr_line_put(args->out, " pairs, ");
    mmgr_line_decimal(args->out, open, 1u);
    mmgr_line_put(args->out, " open, ");
    mmgr_line_decimal(args->out, closed, 1u);
    mmgr_line_put(args->out, " closed");
}

// the key's pairs, each with its verdict and its notes
EMBED_INLINE void bridge_pairs(const CommandLineBridgeCtx *args)
{
    const char *name = args->name;
    VerbaLinea line = {args->work_state->line, EMBED_SIZEOF(args->work_state->line), 0ULL};
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, "  ");
    EMBED_CALL(bridge_at, CommandLineBridgeCtx, .work_state = args->work_state, .out = &line, .path = args->path,
               .node = args->key);
    EMBED_CALL(bridge_out, CommandLineBridgeCtx, .work_state = args->work_state, .line = &line);
    const unsigned int pairs = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                          .json_read = &args->work_state->json, .object = args->key, .name = "pairs");
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &args->work_state->json,
                    .node = pairs, .type = CFG_JSON_ARRAY) ||
        (args->work_state->json.node[pairs].count == 0u))
    {
        EMBED_CALL(command_line_internal.out, CommandLineCommandLineCtx,
                   .text = command_line_message("command-line-bridge.no-pairs"));
        return;
    }
    for (unsigned int pair = args->work_state->json.node[pairs].first; pair != JSON_NONE;
         pair = args->work_state->json.node[pair].next)
    {
        line.at = 0ULL;
        mmgr_line_put(&line, "  ");
        mmgr_line_put(&line, EMBED_CALL(bridge_text, CommandLineBridgeCtx, .work_state = args->work_state, .node = pair,
                                        .name = "first"));
        mmgr_line_put(&line, " ~ ");
        mmgr_line_put(&line, EMBED_CALL(bridge_text, CommandLineBridgeCtx, .work_state = args->work_state, .node = pair,
                                        .name = "second"));
        mmgr_line_put(&line, "  ");
        const unsigned int verdict =
            EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &args->work_state->json,
                       .object = pair, .name = "verdict");
        if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &args->work_state->json,
                       .node = verdict, .type = CFG_JSON_OBJECT))
        {
            char verdict_text[1u << 12u];
            VerbaLinea verdict_line = {verdict_text, EMBED_SIZEOF(verdict_text), 0ULL};
            mmgr_line_put(&verdict_line, EMBED_CALL(bridge_text, CommandLineBridgeCtx, .work_state = args->work_state,
                                                    .node = verdict, .name = "word"));
            mmgr_line_ch(&verdict_line, ' ');
            mmgr_line_put(&verdict_line, EMBED_CALL(bridge_text, CommandLineBridgeCtx, .work_state = args->work_state,
                                                    .node = verdict, .name = "rest"));
            unsigned long long from = 0ULL;
            unsigned long long to = 0ULL;
            EMBED_CALL(text_size_from_u_64s.trim, TextSizeFromU64sCfg, .text = verdict_text,
                       .size = mmgr_line_ok(&verdict_line) ? verdict_line.at : 0ULL, .from_u64s = &from,
                       .to_u64s = &to);
            mmgr_line_put_n(&line, verdict_text + from, to - from);
        }
        mmgr_line_put(&line, "  ");
        EMBED_CALL(bridge_at, CommandLineBridgeCtx, .work_state = args->work_state, .out = &line, .path = args->path,
                   .node = pair);
        EMBED_CALL(bridge_out, CommandLineBridgeCtx, .work_state = args->work_state, .line = &line);
        const unsigned int notes = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                              .json_read = &args->work_state->json, .object = pair, .name = "notes");
        const unsigned int first =
            EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &args->work_state->json,
                       .node = notes, .type = CFG_JSON_ARRAY)
                ? args->work_state->json.node[notes].first
                : JSON_NONE;
        for (unsigned int note = first; note != JSON_NONE; note = args->work_state->json.node[note].next)
        {
            line.at = 0ULL;
            mmgr_line_put(&line, "    ");
            mmgr_line_put(&line, EMBED_CALL(bridge_text, CommandLineBridgeCtx, .work_state = args->work_state,
                                            .node = note, .name = "word"));
            mmgr_line_ch(&line, ' ');
            mmgr_line_put(&line, EMBED_CALL(bridge_text, CommandLineBridgeCtx, .work_state = args->work_state,
                                            .node = note, .name = "rest"));
            EMBED_CALL(bridge_out, CommandLineBridgeCtx, .work_state = args->work_state, .line = &line);
        }
    }
}

// the name each .klm gives the key, with its type and what breaks it
EMBED_INLINE void bridge_maps(const CommandLineBridgeCtx *args)
{
    const char *name = args->name;
    const unsigned int maps = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                         .json_read = &args->work_state->json, .object = args->bridge, .name = "maps");
    const unsigned int first = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg,
                                          .json_read = &args->work_state->json, .node = maps, .type = CFG_JSON_ARRAY)
                                   ? args->work_state->json.node[maps].first
                                   : JSON_NONE;
    int any = 0;
    for (unsigned int map = first; map != JSON_NONE; map = args->work_state->json.node[map].next)
    {
        const unsigned int names = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                              .json_read = &args->work_state->json, .object = map, .name = "names");
        const unsigned int named_first =
            EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &args->work_state->json,
                       .node = names, .type = CFG_JSON_OBJECT)
                ? args->work_state->json.node[names].first
                : JSON_NONE;
        for (unsigned int entry = named_first; entry != JSON_NONE; entry = args->work_state->json.node[entry].next)
        {
            const char *const named = args->work_state->json.text + args->work_state->json.node[entry].key;
            const char *const key = EMBED_CALL(bridge_text, CommandLineBridgeCtx, .work_state = args->work_state,
                                               .node = entry, .name = "key");
            if ((!cellul.eq(&(CatenaFinitaCfg){.src = key, .other = name, .cap = POOL_BYTES})) &&
                (!cellul.eq(&(CatenaFinitaCfg){.src = named, .other = name, .cap = POOL_BYTES})))
            {
                continue;
            }
            if (!any)
            {
                EMBED_CALL(command_line_internal.out, CommandLineCommandLineCtx, .text = "maps");
                any = 1;
            }
            VerbaLinea line = {args->work_state->line, EMBED_SIZEOF(args->work_state->line), 0ULL};
            mmgr_line_put(&line, "  ");
            mmgr_line_put(&line, EMBED_CALL(bridge_text, CommandLineBridgeCtx, .work_state = args->work_state,
                                            .node = map, .name = "language"));
            mmgr_line_put(&line, "  ");
            mmgr_line_put(&line, named);
            if ((key[0] != '\0') && (!cellul.eq(&(CatenaFinitaCfg){.src = key, .other = named, .cap = POOL_BYTES})))
            {
                mmgr_line_put(&line, " -> ");
                mmgr_line_put(&line, key);
            }
            const unsigned int type = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                 .json_read = &args->work_state->json, .object = entry, .name = "type");
            if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &args->work_state->json,
                           .node = type, .type = CFG_JSON_OBJECT))
            {
                mmgr_line_put(&line, "  ");
                mmgr_line_put(&line, EMBED_CALL(bridge_text, CommandLineBridgeCtx, .work_state = args->work_state,
                                                .node = type, .name = "rest"));
            }
            const unsigned int breaks =
                EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &args->work_state->json,
                           .object = entry, .name = "breaks");
            const unsigned int broken_first =
                EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &args->work_state->json,
                           .node = breaks, .type = CFG_JSON_ARRAY)
                    ? args->work_state->json.node[breaks].first
                    : JSON_NONE;
            for (unsigned int broken = broken_first; broken != JSON_NONE;
                 broken = args->work_state->json.node[broken].next)
            {
                mmgr_line_put(&line, "  breaks ");
                mmgr_line_put(&line, EMBED_CALL(bridge_text, CommandLineBridgeCtx, .work_state = args->work_state,
                                                .node = broken, .name = "rest"));
            }
            mmgr_line_put(&line, "  ");
            EMBED_CALL(bridge_at, CommandLineBridgeCtx, .work_state = args->work_state, .out = &line,
                       .path = EMBED_CALL(bridge_text, CommandLineBridgeCtx, .work_state = args->work_state,
                                          .node = map, .name = "path"),
                       .node = entry);
            EMBED_CALL(command_line_text_size_internal.out_line, CommandLineTextSizeCtx, .text = args->work_state->line,
                       .size = mmgr_line_ok(&line) ? line.at : 0ULL);
        }
    }
}

// each ruleset's entries of the key's name, each with its type
EMBED_INLINE void bridge_rulesets(const CommandLineBridgeCtx *args)
{
    const char *name = args->name;
    const unsigned int rulesets =
        EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &args->work_state->json,
                   .object = args->bridge, .name = "rulesets");
    const unsigned int first =
        EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &args->work_state->json,
                   .node = rulesets, .type = CFG_JSON_ARRAY)
            ? args->work_state->json.node[rulesets].first
            : JSON_NONE;
    int any = 0;
    for (unsigned int ruleset = first; ruleset != JSON_NONE; ruleset = args->work_state->json.node[ruleset].next)
    {
        const char *const path = EMBED_CALL(bridge_text, CommandLineBridgeCtx, .work_state = args->work_state,
                                            .node = ruleset, .name = "path");
        const char *const slash =
            EMBED_CALL(text_byte.last, TextByteCfg, .text = path,
                       .length_value = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}), .byte = '/');
        const char *const file = (slash != EMBED_NULL) ? slash + 1 : path;
        const unsigned int entries =
            EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &args->work_state->json,
                       .object = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                            .json_read = &args->work_state->json, .object = ruleset, .name = "entries"),
                       .name = name);
        const unsigned int entry_first =
            EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &args->work_state->json,
                       .node = entries, .type = CFG_JSON_ARRAY)
                ? args->work_state->json.node[entries].first
                : JSON_NONE;
        for (unsigned int entry = entry_first; entry != JSON_NONE; entry = args->work_state->json.node[entry].next)
        {
            if (!any)
            {
                EMBED_CALL(command_line_internal.out, CommandLineCommandLineCtx, .text = "rulesets");
                any = 1;
            }
            VerbaLinea line = {args->work_state->line, EMBED_SIZEOF(args->work_state->line), 0ULL};
            mmgr_line_put(&line, "  ");
            mmgr_line_put(&line, file);
            mmgr_line_put(&line, "  ");
            mmgr_line_put(&line, EMBED_CALL(bridge_text, CommandLineBridgeCtx, .work_state = args->work_state,
                                            .node = entry, .name = "type"));
            mmgr_line_put(&line, "  ");
            EMBED_CALL(bridge_at, CommandLineBridgeCtx, .work_state = args->work_state, .out = &line, .path = path,
                       .node = entry);
            EMBED_CALL(command_line_text_size_internal.out_line, CommandLineTextSizeCtx, .text = args->work_state->line,
                       .size = mmgr_line_ok(&line) ? line.at : 0ULL);
        }
    }
}

EMBED_INLINE int bridge_words(const CommandLineBridgeCtx *args)
{
    const char *root = args->root;
    const char *word_text = args->word_text;
    const unsigned int bridge =
        EMBED_CALL(cli_bridge.read, CliBridgeCfg, .json = &args->work_state->json, .root = root);
    const unsigned int klq = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                        .json_read = &args->work_state->json, .object = bridge, .name = "klq");
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &args->work_state->json, .node = klq,
                    .type = CFG_JSON_OBJECT))
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea why_line = {why, EMBED_SIZEOF(why), 0ULL};
        command_line_message_put(&(MessageCfg){.id = "command-line-bridge.no-klq",
                                               .out = &why_line,
                                               .names = (const char *const[]){"folder"},
                                               .values = (const char *const[]){CLI_BRIDGE_DIR},
                                               .count = 1u});
        (void)mmgr_line_finish(&why_line);
        EMBED_CALL(command_line_internal.err, CommandLineCommandLineCtx, .text = why);
        return NO_CODE;
    }
    const unsigned int keys = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                         .json_read = &args->work_state->json, .object = klq, .name = "keys");
    if (word_text != EMBED_NULL)
    {
        const unsigned int key = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                            .json_read = &args->work_state->json, .object = keys, .name = word_text);
        if (key != JSON_NONE)
        {
            EMBED_CALL(bridge_pairs, CommandLineBridgeCtx, .work_state = args->work_state,
                       .path = EMBED_CALL(bridge_text, CommandLineBridgeCtx, .work_state = args->work_state,
                                          .node = klq, .name = "path"),
                       .name = word_text, .key = key);
            EMBED_CALL(bridge_maps, CommandLineBridgeCtx, .work_state = args->work_state, .bridge = bridge,
                       .name = word_text);
            EMBED_CALL(bridge_rulesets, CommandLineBridgeCtx, .work_state = args->work_state, .bridge = bridge,
                       .name = word_text);
            return 0;
        }
    }
    const unsigned int first = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg,
                                          .json_read = &args->work_state->json, .node = keys, .type = CFG_JSON_OBJECT)
                                   ? args->work_state->json.node[keys].first
                                   : JSON_NONE;
    unsigned long long pad = 0ULL;
    unsigned int count = 0u;
    for (unsigned int key = first; key != JSON_NONE; key = args->work_state->json.node[key].next)
    {
        const char *const name = args->work_state->json.text + args->work_state->json.node[key].key;
        if ((word_text == EMBED_NULL) || EMBED_CALL(command_line_internal.contains_word, CommandLineCommandLineCtx,
                                                    .text = name, .word_text = word_text))
        {
            const unsigned long long characters =
                EMBED_CALL(text_size_byte.characters, TextSizeByteCfg, .text = name,
                           .size = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}));
            pad = (characters > pad) ? characters : pad;
            count += 1u;
        }
    }
    if (count == 0u)
    {
        EMBED_CALL(command_line_internal.err, CommandLineCommandLineCtx,
                   .text = command_line_message("command-line-bridge.no-key-contains-word"));
        return NO_CODE;
    }
    for (unsigned int key = first; key != JSON_NONE; key = args->work_state->json.node[key].next)
    {
        const char *const name = args->work_state->json.text + args->work_state->json.node[key].key;
        if ((word_text != EMBED_NULL) && !EMBED_CALL(command_line_internal.contains_word, CommandLineCommandLineCtx,
                                                     .text = name, .word_text = word_text))
        {
            continue;
        }
        VerbaLinea line = {args->work_state->line, EMBED_SIZEOF(args->work_state->line), 0ULL};
        mmgr_line_put(&line, name);
        for (unsigned long long characters =
                 EMBED_CALL(text_size_byte.characters, TextSizeByteCfg, .text = name,
                            .size = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}));
             characters < pad; characters += 1ULL)
        {
            mmgr_line_ch(&line, ' ');
        }
        mmgr_line_put(&line, "  ");
        EMBED_CALL(bridge_pair_counts, CommandLineBridgeCtx, .work_state = args->work_state, .key = key, .out = &line);
        EMBED_CALL(bridge_out, CommandLineBridgeCtx, .work_state = args->work_state, .line = &line);
    }
    return 0;
}

int command_line_bridge_words(const CommandLineWordCtx *args)
{
    CliBridgeWorkState *const work_state =
        g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*work_state), g_command_line_owner);
    if (work_state == EMBED_NULL)
    {
        EMBED_CALL(command_line_internal.err, CommandLineCommandLineCtx,
                   .text = command_line_message("command-line-bridge.not-enough-memory-show"));
        return NO_CODE;
    }
    const int code = EMBED_CALL(bridge_words, CommandLineBridgeCtx, .work_state = work_state, .root = args->root,
                                .word_text = args->word_text);
    g_platform_guard->buf_release(work_state->json.node,
                                  mmgr_owner_of_buf(platform_pool_series(), work_state->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&work_state->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    g_platform_guard->buf_release(work_state, g_command_line_owner);
    return code;
}
