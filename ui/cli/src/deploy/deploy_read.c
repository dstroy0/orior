// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// deploy_read.c: the deployments deploy.json names, read as serde reads them; the places a deployment sends to; and a
// shell line run at one
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/messages/messages.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "deploy_internal.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"

typedef struct
{
    CliDeployPool *pool;
    const Json *json;
    unsigned int node;
    const char *required;
    VerbaLinea *err_msg;
    const char *field;
    unsigned int entry;
    const char ***texts;
    unsigned int *count;
    CliDeployment *deployment;
    unsigned int character;
    CliDeployRun *run;
    struct CliDeployWork *work;
} DeployReadCtx;

void *cli_deploy_on_position(const CliDeployPoolCtx *args)
{
    // a place of `size` bytes on a word's alignment in the pool's fixed bytes, EMBED_NULL with the pool marked refused
    // where it does not fit
    const unsigned long long at = (args->pool->used + 7u) & ~7ULL;
    if ((at > CLI_DEPLOY_POOL_BYTES) || (args->size > CLI_DEPLOY_POOL_BYTES - at))
    {
        args->pool->refused = 1;
        return EMBED_NULL;
    }
    args->pool->used = at + args->size;
    return args->pool->bytes + at;
}

const char *cli_deploy_text_store(const CliDeployPoolCtx *args)
{
    char *const stored = EMBED_CALL(cli_deploy_pool_internal.place, CliDeployPoolCtx, .work = args->work,
                                    .run = args->run, .pool = args->pool, .size = args->size + 1u);
    if (stored == EMBED_NULL)
    {
        return "";
    }
    memor.cpy(&(MemoriaCfg){.dst = stored, .src = args->text, .bytes = (embed_word)args->size});
    stored[args->size] = '\0';
    return stored;
}

int cli_deploy_order(const CliDeployLeftCtx *args)
{
    const embed_word left_length = cellul.len(&(CatenaFinitaCfg){.src = args->left, .cap = POOL_BYTES});
    const embed_word right_length = cellul.len(&(CatenaFinitaCfg){.src = args->right, .cap = POOL_BYTES});
    // the call compares the shorter text's terminator too: a text sorts before a longer one that begins with it
    const embed_word shorter = (left_length < right_length) ? left_length : right_length;
    const embed_iword order = memor.cmp(&(MemoriaCfg){.src = args->left, .other = args->right, .bytes = shorter + 1u});
    return (order > 0) - (order < 0);
}

// the name serde gives a value's type
EMBED_INLINE const char *read_type(const DeployReadCtx *args)
{
    static const char *const types[7] = {"map", "sequence", "string", "integer", "boolean", "boolean", "null"};
    return types[args->json->node[args->node].type];
}

// that a value is not the type wanted reported, as serde reports it
EMBED_INLINE int read_invalid(const DeployReadCtx *args)
{
    command_line_message_put(&(MessageCfg){.id = "deploy-read.deploy-json-invalid-type",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"read_type", "required"},
                                           .values = (const char *const[]){read_type(args), args->required},
                                           .count = 2u});
    return 0;
}

// the report that a field is not there, as serde reports it
EMBED_INLINE int read_missing(const DeployReadCtx *args)
{
    command_line_message_put(&(MessageCfg){.id = "deploy-read.deploy-json-missing-field",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"field"},
                                           .values = (const char *const[]){args->field},
                                           .count = 1u});
    return 0;
}

// the texts of the list `field` of `entry` into `*texts`, placed in `pool` at their count, that count into `count`:
// 1, or 0 with why given
static int read_texts(const DeployReadCtx *args)
{
    const Json *json = args->json;
    CliDeployPool *pool = args->pool;
    const char ***texts = args->texts;
    unsigned int *count = args->count;
    const unsigned int list = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                         .object = args->entry, .name = args->field);
    *texts = EMBED_NULL;
    *count = 0u;
    if (list == JSON_NONE)
    {
        return 1;
    }
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = list,
                    .type = CFG_JSON_ARRAY))
    {
        return EMBED_CALL(read_invalid, DeployReadCtx, .work = args->work, .run = args->run, .json = json, .node = list,
                          .required = "a sequence", .err_msg = args->err_msg);
    }
    unsigned int items = 0u;
    for (; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json, .array = list,
                      .index = items) != JSON_NONE;
         items += 1u)
    {
        const unsigned int item = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                             .array = list, .index = items);
        if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = item,
                        .type = CFG_JSON_STRING))
        {
            return EMBED_CALL(read_invalid, DeployReadCtx, .work = args->work, .run = args->run, .json = json,
                              .node = item, .required = "a string", .err_msg = args->err_msg);
        }
    }
    if (items == 0u)
    {
        return 1;
    }
    const char **const stored =
        EMBED_CALL(cli_deploy_pool_internal.place, CliDeployPoolCtx, .work = args->work, .run = args->run, .pool = pool,
                   .size = (unsigned long long)items * EMBED_SIZEOF(stored[0]));
    if (stored == EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "deploy-read.deploy-json-more-items",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"field"},
                                               .values = (const char *const[]){args->field},
                                               .count = 1u});
        return 0;
    }
    for (unsigned int at = 0u; at < items; at += 1u)
    {
        stored[at] = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                   .json_read = json, .array = list, .index = at),
                                .length_pointer = EMBED_NULL);
    }
    *texts = stored;
    *count = items;
    return 1;
}

// one deployment of the list read into `deployment`, its lists placed in `pool`: 1, or 0 with why given
EMBED_INLINE int read_deployment(const DeployReadCtx *args)
{
    const Json *json = args->json;
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = args->entry,
                    .type = CFG_JSON_OBJECT))
    {
        return EMBED_CALL(read_invalid, DeployReadCtx, .work = args->work, .run = args->run, .json = json,
                          .node = args->entry, .required = "struct Deployment", .err_msg = args->err_msg);
    }
    const unsigned int name = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                         .object = args->entry, .name = "name");
    const unsigned int from = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                         .object = args->entry, .name = "from");
    const unsigned int retain_node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                                .object = args->entry, .name = "retain");
    const unsigned int in_position = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                                .object = args->entry, .name = "inPlace");
    if (name == JSON_NONE)
    {
        return EMBED_CALL(read_missing, DeployReadCtx, .work = args->work, .run = args->run, .field = "name",
                          .err_msg = args->err_msg);
    }
    if (EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json, .object = args->entry,
                   .name = "to") == JSON_NONE)
    {
        return EMBED_CALL(read_missing, DeployReadCtx, .work = args->work, .run = args->run, .field = "to",
                          .err_msg = args->err_msg);
    }
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = name,
                    .type = CFG_JSON_STRING) ||
        ((from != JSON_NONE) && !EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                            .node = from, .type = CFG_JSON_STRING)))
    {
        return EMBED_CALL(read_invalid, DeployReadCtx, .work = args->work, .run = args->run, .json = json,
                          .node = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                             .node = name, .type = CFG_JSON_STRING)
                                      ? from
                                      : name,
                          .required = "a string", .err_msg = args->err_msg);
    }
    args->deployment->name = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                        .node = name, .length_pointer = EMBED_NULL);
    args->deployment->from = (from != JSON_NONE)
                                 ? EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                              .json_read = json, .node = from, .length_pointer = EMBED_NULL)
                                 : ".";
    args->deployment->retain = 5ULL;
    if (retain_node != JSON_NONE)
    {
        // one answer of whether the node is a number gives both the digits and their count
        const int numeric = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                       .node = retain_node, .type = CFG_JSON_NUMBER);
        const char *const digits = numeric ? (json->text + json->node[retain_node].text) : "";
        const unsigned long long length = numeric ? json->node[retain_node].length : 0ULL;
        unsigned long long value = 0ULL;
        int whole = (length > 0u);
        unsigned long long at = 0ULL;
        while (whole && (at < length))
        {
            // Explicit cast reads the byte as its code point
            whole = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)digits[at]}) &&
                    (value <= (0xffffffffffffffffULL - (unsigned long long)(digits[at] - '0')) / 10u);
            value = whole ? ((value * 10u) + (unsigned long long)(digits[at] - '0')) : value;
            at += 1u;
        }
        if (!whole)
        {
            return EMBED_CALL(read_invalid, DeployReadCtx, .work = args->work, .run = args->run, .json = json,
                              .node = retain_node, .required = "usize", .err_msg = args->err_msg);
        }
        args->deployment->retain = value;
    }
    args->deployment->in_position = 0;
    if (in_position != JSON_NONE)
    {
        if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = in_position,
                        .type = CFG_JSON_TRUE) &&
            !EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = in_position,
                        .type = CFG_JSON_FALSE))
        {
            return EMBED_CALL(read_invalid, DeployReadCtx, .work = args->work, .run = args->run, .json = json,
                              .node = in_position, .required = "a boolean", .err_msg = args->err_msg);
        }
        args->deployment->in_position = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                                   .node = in_position, .type = CFG_JSON_TRUE);
    }
    return EMBED_CALL(read_texts, DeployReadCtx, .work = args->work, .run = args->run, .json = json,
                      .entry = args->entry, .field = "exclude", .pool = args->pool, .texts = &args->deployment->exclude,
                      .count = &args->deployment->excludes, .err_msg = args->err_msg) &&
           EMBED_CALL(read_texts, DeployReadCtx, .work = args->work, .run = args->run, .json = json,
                      .entry = args->entry, .field = "to", .pool = args->pool, .texts = &args->deployment->to,
                      .count = &args->deployment->tos, .err_msg = args->err_msg);
}

int cli_deploy_read(const CliDeployRootCtx *args)
{
    const CliDeployment **deployments = args->deployments;
    unsigned int *count = args->count_pointer;
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = "deploy.json", .joined = path);
    g_platform_guard->buf_release(args->tree->json.node,
                                  mmgr_owner_of_buf(platform_pool_series(), args->tree->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&args->tree->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    args->tree->pool.used = 0ULL;
    args->tree->pool.refused = 0;
    *deployments = EMBED_NULL;
    *count = 0u;
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                  .size_pointer = &size, .owner = g_deploy_owner);
    if ((bytes == EMBED_NULL) ||
        !EMBED_CALL(json_tree_size.utf8_valid, JsonTreeSizeCfg, .bytes = (const char *)bytes, .size = size))
    {
        g_platform_guard->buf_release((void *)(embed_word)bytes, g_deploy_owner);
        return 1;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea read_err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int top =
        EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &args->tree->json,
                   .text = (const char *)bytes, .size = size, .nodes_more = 0u, .text_more = 0ULL,
                   .err_msg = &read_err_msg, .owner = g_deploy_owner);
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_deploy_owner);
    const Json *const json = &args->tree->json;
    if (top == JSON_NONE)
    {
        mmgr_line_put(args->err_msg, command_line_message("deploy-read.deploy-json"));
        mmgr_line_put_n(args->err_msg, why, read_err_msg.at);
        return 0;
    }
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = top,
                    .type = CFG_JSON_OBJECT))
    {
        return EMBED_CALL(read_invalid, DeployReadCtx, .work = args->work, .run = args->run, .json = json, .node = top,
                          .required = "struct Named", .err_msg = args->err_msg);
    }
    const unsigned int list = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                         .object = top, .name = "deployments");
    if (list == JSON_NONE)
    {
        return EMBED_CALL(read_missing, DeployReadCtx, .work = args->work, .run = args->run, .field = "deployments",
                          .err_msg = args->err_msg);
    }
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = list,
                    .type = CFG_JSON_ARRAY))
    {
        return EMBED_CALL(read_invalid, DeployReadCtx, .work = args->work, .run = args->run, .json = json, .node = list,
                          .required = "a sequence", .err_msg = args->err_msg);
    }
    unsigned int items = 0u;
    while (EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json, .array = list,
                      .index = items) != JSON_NONE)
    {
        items += 1u;
    }
    if (items == 0u)
    {
        return 1;
    }
    CliDeployment *const read =
        EMBED_CALL(cli_deploy_pool_internal.place, CliDeployPoolCtx, .work = args->work, .run = args->run,
                   .pool = &args->tree->pool, .size = (unsigned long long)items * EMBED_SIZEOF(read[0]));
    if (read == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("deploy-read.deploy-json-more-deployments"));
        return 0;
    }
    for (unsigned int at = 0u; at < items; at += 1u)
    {
        if (!EMBED_CALL(read_deployment, DeployReadCtx, .work = args->work, .run = args->run, .json = json,
                        .entry = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                            .array = list, .index = at),
                        .pool = &args->tree->pool, .deployment = &read[at], .err_msg = args->err_msg))
        {
            return 0;
        }
    }
    *deployments = read;
    *count = items;
    return 1;
}

// whether a character is white as Rust's char::is_whitespace has it
EMBED_INLINE int read_white(const DeployReadCtx *args)
{
    return ((args->character >= 0x09u) && (args->character <= 0x0du)) || (args->character == 0x20u) ||
           (args->character == 0x85u) || (args->character == 0xa0u) || (args->character == 0x1680u) ||
           ((args->character >= 0x2000u) && (args->character <= 0x200au)) || (args->character == 0x2028u) ||
           (args->character == 0x2029u) || (args->character == 0x202fu) || (args->character == 0x205fu) ||
           (args->character == 0x3000u);
}

int cli_deploy_position(const CliDeployTextCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES});
    unsigned long long start = 0ULL;
    unsigned long long end = 0ULL;
    unsigned int character = 0u;
    for (unsigned long long at = 0ULL; at < length;)
    {
        const unsigned long long reserved = EMBED_CALL(json_tree_length.lossy_character, JsonTreeLengthCfg,
                                                       .text_bytes = (const unsigned char *)args->text,
                                                       .length = length, .at = at, .character = &character);
        start = ((start == at) &&
                 EMBED_CALL(read_white, DeployReadCtx, .work = args->work, .run = args->run, .character = character))
                    ? (at + reserved)
                    : start;
        at += reserved;
        end = EMBED_CALL(read_white, DeployReadCtx, .work = args->work, .run = args->run, .character = character) ? end
                                                                                                                  : at;
    }
    end = (end < start) ? start : end;
    char trimmed[PATH_MAX_LEN];
    const unsigned long long size =
        (end - start < EMBED_SIZEOF(trimmed)) ? (end - start) : (EMBED_SIZEOF(trimmed) - 1u);
    memor.cpy(&(MemoriaCfg){.dst = trimmed, .src = args->text + start, .bytes = (embed_word)size});
    trimmed[size] = '\0';
    // The text is a path where it has a top, or starts at `.`. A drive with no separator after it is a path only where
    // it is the whole text, and any other text is an address. A top of two bytes is a drive, which Windows alone has:
    // elsewhere the top is one `/` or none (posix_files.c)
    const unsigned long long top = EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = trimmed);
    const int here =
        ((top != 0ULL) && ((top != 2ULL) || (size == 2u))) || (trimmed[0] == '.'); // GCOVR_EXCL_BR_WITHOUT_HIT: 3/6
    if (!here)
    {
        args->position_out->here = 0;
        return EMBED_CALL(cli_link_text.address_parse, CliLinkTextCfg, .text = trimmed,
                          .address_out = &args->position_out->address, .err_msg = args->err_msg);
    }
    args->position_out->here = 1;
    VerbaLinea path = {args->position_out->path, EMBED_SIZEOF(args->position_out->path), 0ULL};
    EMBED_CALL(path_join_internal.onto, PathJoinCtx, .root = args->root, .path = trimmed, .out = &path);
    if (mmgr_line_finish(&path) == 0ULL)
    {
        command_line_message_put(&(MessageCfg){.id = "deploy-read.path-too-long",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"trimmed"},
                                               .values = (const char *const[]){trimmed},
                                               .count = 1u});
        return 0;
    }
    return 1;
}

void cli_deploy_position_name(const CliDeploySizeCtx *args)
{
    if (args->place->here)
    {
        mmgr_line_put(args->out, args->place->path);
    }
    else
    {
        EMBED_CALL(cli_link_out.address_text, CliLinkOutCfg, .address = &args->place->address, .out = args->out);
    }
}

const char *cli_deploy_position_folder(const CliDeploySizeCtx *args)
{
    return args->place->here ? args->place->path : args->place->address.folder;
}

int cli_deploy_remote_run(const CliDeploySizeCtx *args)
{
    if (args->place->here)
    {
        mmgr_line_put(args->err_msg, command_line_message("deploy-read.folder-machine-does-not"));
        return 0;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea error_line = {why, EMBED_SIZEOF(why) - 1u, 0ULL};
    if (EMBED_CALL(cli_link_size.remote_run, CliLinkSizeCfg, .address = &args->place->address, .line = args->line_text,
                   .input = args->input, .size = args->size, .out = args->out, .err_msg = &error_line))
    {
        return 1;
    }
    why[error_line.at] = '\0';
    mmgr_line_put_n(args->err_msg, why, error_line.at);
    static const char s_denied[] = "Permission denied";
    static const char s_password[] = "password";
    if (cellul.has(&(CatenaFinitaCfg){
            .src = why, .cap = error_line.at, .other = s_denied, .other_cap = EMBED_SIZEOF(s_denied)}) ||
        cellul.has(&(CatenaFinitaCfg){
            .src = why, .cap = error_line.at, .other = s_password, .other_cap = EMBED_SIZEOF(s_password)}))
    {
        char machine[PATH_MAX_LEN];
        VerbaLinea machine_line = {machine, EMBED_SIZEOF(machine), 0ULL};
        EMBED_CALL(cli_link_out.machine, CliLinkOutCfg, .address = &args->place->address, .out = &machine_line);
        (void)mmgr_line_finish(&machine_line);
        mmgr_line_put(args->err_msg, "; ");
        command_line_message_put(&(MessageCfg){.id = "deploy.password-prompt",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"machine"},
                                               .values = (const char *const[]){machine},
                                               .count = 1u});
    }
    return 0;
}
