// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// entry.c: the macros of text entry on the comms layer (entry.h). The part reads each body into one tree of a fixed
// bound, then checks the whole body before it changes the state. A refusal changes nothing.
//
// The process owns the state, the tree and the part's key. The tree's nodes, texts and tokens are static arrays at a
// compile-time bound, as a body of a bounded list takes a bounded tree
#include "entry.h"
#include "../../../../includes/editor/view.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/comms/comms.h"

// the bytes of a body's texts at most: the candidates of a list whole, and a key for each
#define CLI_ENTRY_TEXTS ((CLI_ENTRY_CANDIDATES + 2u) * CLI_ENTRY_TEXT)

static CliEntry s_entry;
static char s_entry_key[CLI_COMMS_KEY];
static unsigned int s_entry_listener;
static int s_entry_opened;
static CliJsonNode s_entry_nodes[CLI_ENTRY_TOKENS];
static char s_entry_texts[CLI_ENTRY_TEXTS];
static CfgJsonToken s_entry_tokens[CLI_ENTRY_TOKENS];

// A body's tree, and its root object. Then the name of a member and the place of its length
typedef struct
{
    const CliJson *json;
    unsigned int root;
    const char *name;
    unsigned long long *length;
} EntryCtx;

// the characters of the string member `name` of the root, NULL where the root has no such string
EMBED_INLINE const char *entry_string(const EntryCtx *args)
{
    const unsigned int member = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                           .json_read = args->json, .object = args->root, .name = args->name);
    return EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = args->json,
                      .node = member, .length_pointer = args->length);
}

// the composition and the list let go
EMBED_INLINE void entry_emptied(void)
{
    s_entry.length = 0ULL;
    s_entry.compose[0] = '\0';
    s_entry.candidates = 0u;
    s_entry.selected = 0u;
}

// `input/compose`: the text in composition taken whole, or the reason of a refusal
EMBED_INLINE unsigned int entry_composed(const EntryCtx *args)
{
    unsigned long long length = 0ULL;
    const char *const text =
        EMBED_CALL(entry_string, EntryCtx, .json = args->json, .root = args->root, .name = "text", .length = &length);
    if (text == NULL)
    {
        return CLI_ENTRY_NOT_BODY;
    }
    if (length >= CLI_ENTRY_TEXT)
    {
        return CLI_ENTRY_LONG;
    }
    memor.cpy(&(MemoriaCfg){.dst = s_entry.compose, .src = text, .bytes = length});
    s_entry.compose[length] = '\0';
    s_entry.length = length;
    return CLI_ENTRY_TAKEN;
}

// `input/candidates`: each item checked first, then the list taken whole with its first selected. Or the reason of a
// refusal
EMBED_INLINE unsigned int entry_listed(const EntryCtx *args)
{
    const unsigned int items = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                          .json_read = args->json, .object = args->root, .name = "items");
    if (!EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = args->json, .node = items,
                    .type = CFG_JSON_ARRAY))
    {
        return CLI_ENTRY_NOT_BODY;
    }
    const unsigned int count = args->json->node[items].count;
    if (count > CLI_ENTRY_CANDIDATES)
    {
        return CLI_ENTRY_LONG;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int item = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                             .json_read = args->json, .array = items, .index = at);
        unsigned long long length = 0ULL;
        if (EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = args->json,
                       .node = item, .length_pointer = &length) == NULL)
        {
            return CLI_ENTRY_NOT_BODY;
        }
        if (length >= CLI_ENTRY_CANDIDATE)
        {
            return CLI_ENTRY_LONG;
        }
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int item = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                             .json_read = args->json, .array = items, .index = at);
        unsigned long long length = 0ULL;
        const char *const text = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                            .json_read = args->json, .node = item, .length_pointer = &length);
        memor.cpy(&(MemoriaCfg){.dst = s_entry.candidate[at], .src = text, .bytes = length});
        s_entry.candidate[at][length] = '\0';
        s_entry.candidate_length[at] = length;
    }
    s_entry.candidates = count;
    s_entry.selected = 0u;
    return CLI_ENTRY_TAKEN;
}

// `input/select`: the candidate of the number `selected` selected, or the reason of a refusal
EMBED_INLINE unsigned int entry_selected(const EntryCtx *args)
{
    const unsigned int member = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                           .json_read = args->json, .object = args->root, .name = "selected");
    if (!EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = args->json, .node = member,
                    .type = CFG_JSON_NUMBER))
    {
        return CLI_ENTRY_NOT_BODY;
    }
    const CliJsonNode *const node = &args->json->node[member];
    unsigned long long end = 0ULL;
    const unsigned long long selected = EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg,
                                                   .text = args->json->text + node->text, .at = 0ULL,
                                                   .size = node->length, .end = &end);
    // a number of digits alone is whole; a sign, a point or an exponent is no place in the list
    if ((end != node->length) || (end == 0ULL))
    {
        return CLI_ENTRY_NOT_BODY;
    }
    if (selected >= s_entry.candidates)
    {
        return CLI_ENTRY_PAST_LIST;
    }
    // a place in the list is less than CLI_ENTRY_CANDIDATES
    s_entry.selected = (unsigned int)selected;
    return CLI_ENTRY_TAKEN;
}

// `input/commit`: the text typed into the view on display, with the composition and the list let go. Or the reason
// of a refusal
EMBED_INLINE unsigned int entry_committed(const EntryCtx *args)
{
    unsigned long long length = 0ULL;
    const char *const text =
        EMBED_CALL(entry_string, EntryCtx, .json = args->json, .root = args->root, .name = "text", .length = &length);
    if (text == NULL)
    {
        return CLI_ENTRY_NOT_BODY;
    }
    const int displayed = cli_view_displayed();
    char key[CLI_NAME_MAX_LEN];
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const CliViewInput typed = {.type = CLI_VIEW_TEXT, .text = text, .length = length};
    // the place of the view on display is not negative where it is among the views
    const int typed_in = (displayed >= 0) &&
                         cli_view_key(&(CliViewAtCfg){.at = (unsigned int)displayed, .key_out = key}) &&
                         EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = key, .input = &typed,
                                    .err_msg = &err_msg);
    if (!typed_in)
    {
        return CLI_ENTRY_NO_VIEW;
    }
    entry_emptied();
    s_entry.commits += 1ULL;
    return CLI_ENTRY_TAKEN;
}

// a message on a channel under input/, read into the tree and taken by its channel. A refusal counts, with its reason
static int entry_received(const CliCommsRecvCfg *args)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea quiet = {why, sizeof(why), 0ULL};
    CliJson json;
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &json,
               .node_json_node_pointer = s_entry_nodes, .nodes_max = CLI_ENTRY_TOKENS, .text_out = s_entry_texts,
               .text_max = sizeof(s_entry_texts));
    const unsigned int root = EMBED_CALL(cli_json_tree_text_size_tokens.json_read, CliJsonTreeTextSizeTokensCfg,
                                         .json = &json, .text = args->body, .size = args->size,
                                         .tokens = s_entry_tokens, .tokens_max = CLI_ENTRY_TOKENS, .err_msg = &quiet);
    const int object = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &json,
                                  .node = root, .type = CFG_JSON_OBJECT);
    static const char *const s_channels[5] = {"input/compose", "input/candidates", "input/select", "input/commit",
                                              "input/cancel"};
    unsigned int channel = 0u;
    while ((channel < 5u) && !cellul.eq(&(CatenaFinitaCfg){.src = args->channel,
                                                            .other = s_channels[channel],
                                                            .cap = CLI_NAME_MAX_LEN}))
    {
        channel += 1u;
    }
    unsigned int reason = CLI_ENTRY_NOT_BODY;
    if (object && (channel == 0u))
    {
        reason = EMBED_CALL(entry_composed, EntryCtx, .json = &json, .root = root);
    }
    else if (object && (channel == 1u))
    {
        reason = EMBED_CALL(entry_listed, EntryCtx, .json = &json, .root = root);
    }
    else if (object && (channel == 2u))
    {
        reason = EMBED_CALL(entry_selected, EntryCtx, .json = &json, .root = root);
    }
    else if (object && (channel == 3u))
    {
        reason = EMBED_CALL(entry_committed, EntryCtx, .json = &json, .root = root);
    }
    else if (object && (channel == 4u))
    {
        entry_emptied();
        reason = CLI_ENTRY_TAKEN;
    }
    if (reason != CLI_ENTRY_TAKEN)
    {
        s_entry.refused += 1ULL;
        s_entry.reason = reason;
        return 1;
    }
    s_entry.serial += 1ULL;
    return 1;
}

int cli_entry_open(const CliEntryCfg *args)
{
    if (s_entry_opened)
    {
        return 1;
    }
    static const char *const s_listen[1] = {CLI_ENTRY_GRANT};
    const int registered =
        EMBED_CALL(cli_comms_name.comms_register, CliCommsNameCfg, .name = "text entry", .has_process = 0,
                   .listen = s_listen, .listens = 1u, .key_out = s_entry_key, .err_msg = args->err_msg);
    s_entry_opened = registered && EMBED_CALL(cli_comms_channel.listen, CliCommsChannelCfg, .key = s_entry_key,
                                              .channel = CLI_ENTRY_GRANT, .queued = 0, .recv = entry_received,
                                              .context = NULL, .listener = &s_entry_listener,
                                              .err_msg = args->err_msg);
    // a part that listens on nothing leaves
    if (registered && !s_entry_opened)
    {
        EMBED_CALL(cli_comms_process.leave, CliCommsProcessCfg, .key = s_entry_key);
    }
    return s_entry_opened;
}

void cli_entry_close(void)
{
    if (s_entry_opened)
    {
        EMBED_CALL(cli_comms_listener.unlisten, CliCommsListenerCfg, .listener_value = s_entry_listener);
        EMBED_CALL(cli_comms_process.leave, CliCommsProcessCfg, .key = s_entry_key);
    }
    s_entry_opened = 0;
    memor.set(&(MemoriaCfg){.dst = &s_entry, .val = 0, .bytes = sizeof(s_entry)});
}

const CliEntry *cli_entry_state(void)
{
    return &s_entry;
}
