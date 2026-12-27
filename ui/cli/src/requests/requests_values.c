// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// requests_values.c: the environment files of a file of requests, each the nearest beside it or in a folder above it
// within the tree. Also the values of an environment that they give, the private file's over the shared file's, and
// `$shared` under the environment's own. Then whether an environment checks the peer's certificate. Last, the reader's
// private file made
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "requests_internal.h"

#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

// the bytes that the call takes a values' pool with, and that it writes a value as JSON in
#define CLI_REQUESTS_OBJECT_CAPACITY (1ULL << 20u)

// The environment file read, a tree in a cell sized to it, and the names of the environments. They are a record of the
// call that reads them, which gives both back before it returns
typedef struct
{
    Json json;
    CliRequestsValues names;
} CliRequestsEnvironments;

// the environment files, the shared one first
static const char *const s_files[2] = {CLI_REQUESTS_PUBLIC, CLI_REQUESTS_PRIVATE};

typedef struct
{
    const char *path;
    const char *base;
    const char *file;
    VerbaLinea *err_msg;
    const char *root;
    char (*relative)[PATH_MAX_LEN];
    int *has;
    CliRequestsValues *values;
    unsigned int member;
    const char *ignore;
    int *joined;
    CliRequestsEnvironments *environments;
} RequestsValuesCtx;
// 1 where `path` is `base` or is under it
EMBED_INLINE int values_under(const RequestsValuesCtx *args)
{
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = args->base, .cap = POOL_BYTES});
    return EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = args->path, .other_pointer = args->base,
                      .size = length) &&
           ((args->path[length] == '\0') || (args->path[length] == '/') || (args->path[length] == '\\'));
}

int cli_requests_nearest(const CliRequestsRootCtx *args)
{
    char file[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = args->root, .relative = args->path, .joined = file,
                    .err_msg = &err_msg) ||
        !EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = file, .out = folder))
    {
        return 0;
    }
    while (EMBED_CALL(values_under, RequestsValuesCtx, .path = folder, .base = args->root))
    {
        VerbaLinea line = {args->found, PATH_MAX_LEN, 0ULL};
        mmgr_line_put(&line, folder);
        mmgr_line_ch(&line, '/');
        mmgr_line_put(&line, args->name);
        if ((mmgr_line_finish(&line) != 0ULL) &&
            EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = args->found))
        {
            return 1;
        }
        char above[PATH_MAX_LEN];
        if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = folder, .out = above))
        {
            return 0;
        }
        memor.cpy(&(MemoriaCfg){.dst = folder, .src = above, .bytes = EMBED_SIZEOF(folder)});
    }
    return 0;
}

// the environment file at `file` read into the tree of the call: its object, or JSON_NONE with why given
EMBED_INLINE unsigned int values_read(const RequestsValuesCtx *args)
{
    VerbaLinea *err_msg = args->err_msg;
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = args->file,
                                                  .size_pointer = &size, .owner = g_requests_owner);
    if ((bytes == EMBED_NULL) ||
        !EMBED_CALL(json_tree_size.utf8_valid, JsonTreeSizeCfg, .bytes = (const char *)bytes, .size = size))
    {
        g_platform_guard->buf_release((void *)(embed_word)bytes, g_requests_owner);
        command_line_message_put(&(MessageCfg){.id = "devcontainer-plan.cannot-read",
                                               .out = err_msg,
                                               .names = (const char *const[]){"file"},
                                               .values = (const char *const[]){args->file},
                                               .count = 1u});
        return JSON_NONE;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea read_err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    g_platform_guard->buf_release(args->environments->json.node,
                                  mmgr_owner_of_buf(platform_pool_series(), args->environments->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&args->environments->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    const unsigned int object =
        EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &args->environments->json,
                   .text = (const char *)bytes, .size = size, .nodes_more = 0u, .text_more = 0ULL,
                   .err_msg = &read_err_msg, .owner = g_requests_owner);
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_requests_owner);
    if (object == JSON_NONE)
    {
        mmgr_line_put(err_msg, args->file);
        mmgr_line_put(err_msg, ": ");
        mmgr_line_put_n(err_msg, why, read_err_msg.at);
        return JSON_NONE;
    }
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &args->environments->json,
                    .node = object, .type = CFG_JSON_OBJECT))
    {
        command_line_message_put(&(MessageCfg){.id = "requests-values.contains-no-object-environments",
                                               .out = err_msg,
                                               .names = (const char *const[]){"file"},
                                               .values = (const char *const[]){args->file},
                                               .count = 1u});
        return JSON_NONE;
    }
    return object;
}

int cli_requests_value_append(const CliRequestsNameCtx *args)
{
    unsigned int at = 0u;
    while ((at < args->values->count) &&
           ((args->values->name[at].size != args->name_size) ||
            (memor.cmp(&(MemoriaCfg){.src = args->values->text + args->values->name[at].at,
                                     .other = args->name,
                                     .bytes = (embed_word)args->name_size}) != 0)))
    {
        at += 1u;
    }
    const unsigned long long needed =
        args->value_size + 1u + ((at == args->values->count) ? (args->name_size + 1u) : 0u);
    if (args->values->text == EMBED_NULL)
    {
        // the pool is the call's own, taken once at its max
        args->values->text = g_platform_guard->temporary_buf_alloc(CLI_REQUESTS_TEXT, g_requests_owner);
        args->values->capacity = (args->values->text != EMBED_NULL) ? CLI_REQUESTS_TEXT : 0ULL;
    }
    if ((args->values->text == EMBED_NULL) || (args->values->used + needed > args->values->capacity) ||
        (at == CLI_REQUESTS_VALUES))
    {
        return 0;
    }
    if (at == args->values->count)
    {
        args->values->name[at].at = args->values->used;
        args->values->name[at].size = args->name_size;
        memor.cpy(&(MemoriaCfg){
            .dst = args->values->text + args->values->used, .src = args->name, .bytes = (embed_word)args->name_size});
        args->values->text[args->values->used + args->name_size] = '\0';
        args->values->used += args->name_size + 1u;
        args->values->count += 1u;
    }
    args->values->value[at].at = args->values->used;
    args->values->value[at].size = args->value_size;
    memor.cpy(&(MemoriaCfg){
        .dst = args->values->text + args->values->used, .src = args->value, .bytes = (embed_word)args->value_size});
    args->values->text[args->values->used + args->value_size] = '\0';
    args->values->used += args->value_size + 1u;
    return 1;
}

const CliRequestsText *cli_requests_value(const CliRequestsSizeNameCtx *args)
{
    for (unsigned int at = 0u; at < args->values_read->count; at += 1u)
    {
        if ((args->values_read->name[at].size == args->size) &&
            (memor.cmp(&(MemoriaCfg){.src = args->values_read->text + args->values_read->name[at].at,
                                     .other = args->name,
                                     .bytes = (embed_word)args->size}) == 0))
        {
            return &args->values_read->value[at];
        }
    }
    return EMBED_NULL;
}

// the reason the values of an environment did not fit
EMBED_INLINE void values_full_err(const RequestsValuesCtx *args)
{
    mmgr_line_put(args->err_msg, command_line_message("requests-values.values-environment-larger-than"));
}

// the names of the environments of the file at `path`, put in the names of the call. Also the tree's paths of
// the shared file and the private one into `relative`, where `has` shows it is there. 1, or 0 with why given
EMBED_INLINE int values_list(const RequestsValuesCtx *args)
{
    const char *root = args->root;
    const char *path = args->path;
    char (*relative)[PATH_MAX_LEN] = args->relative;
    int read = 1;
    int fits = 1;
    g_platform_guard->buf_release(args->environments->names.text, g_requests_owner);
    args->environments->names.text = EMBED_NULL;
    args->environments->names.capacity = 0ULL;
    args->environments->names.used = 0ULL;
    args->environments->names.count = 0u;
    unsigned int at = 0u;
    while (read && fits && (at < 2u))
    {
        char file[PATH_MAX_LEN];
        args->has[at] = EMBED_CALL(cli_requests_root_internal.nearest, CliRequestsRootCtx, .root = root, .path = path,
                                   .name = s_files[at], .found = file);
        if (!args->has[at])
        {
            at += 1u;
            continue;
        }
        const unsigned int object = EMBED_CALL(values_read, RequestsValuesCtx, .environments = args->environments,
                                               .file = file, .err_msg = args->err_msg);
        read = (object != JSON_NONE);
        for (unsigned int member = read ? args->environments->json.node[object].first : JSON_NONE;
             fits && (member != JSON_NONE); member = args->environments->json.node[member].next)
        {
            const char *const key = args->environments->json.text + args->environments->json.node[member].key;
            fits = (cellul.eq(&(CatenaFinitaCfg){.src = key, .other = "$shared", .cap = POOL_BYTES})) ||
                   EMBED_CALL(cli_requests_name_internal.value_append, CliRequestsNameCtx,
                              .values = &args->environments->names, .name = key,
                              .name_size = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = POOL_BYTES}), .value = "",
                              .value_size = 0ULL);
        }
        EMBED_CALL(path_root_internal.relative, PathRootCtx, .root = root, .path = file, .relative_out = relative[at]);
        at += 1u;
    }
    if (!fits)
    {
        values_full_err(args);
    }
    return read && fits;
}

int cli_requests_environments(const CliRequestsTextCfg *args)
{
    // the environment file of this call and the names of its environments
    CliRequestsEnvironments environments_read;
    memor.set(&(MemoriaCfg){.dst = &environments_read, .val = 0, .bytes = EMBED_SIZEOF(environments_read)});
    CliRequestsEnvironments *const environments = &environments_read;
    char relative[2][PATH_MAX_LEN];
    int has[2] = {0, 0};
    const int list_entries =
        EMBED_CALL(values_list, RequestsValuesCtx, .environments = environments, .root = args->root, .path = args->path,
                   .relative = relative, .has = has, .err_msg = args->err_msg);
    if (list_entries)
    {
        mmgr_line_put(args->out, "{\"names\":[");
        for (unsigned int at = 0u; at < environments->names.count; at += 1u)
        {
            mmgr_line_put(args->out, (at > 0u) ? "," : "");
            EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = args->out,
                       .text = environments->names.text + environments->names.name[at].at,
                       .length = environments->names.name[at].size);
        }
        static const char *const keys[2] = {"],\"shared\":", ",\"private\":"};
        for (unsigned int index = 0u; index < 2u; index += 1u)
        {
            mmgr_line_put(args->out, keys[index]);
            if (has[index])
            {
                EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = args->out,
                           .text = relative[index],
                           .length = cellul.len(&(CatenaFinitaCfg){.src = relative[index], .cap = POOL_BYTES}));
            }
            else
            {
                mmgr_line_put(args->out, "null");
            }
        }
        mmgr_line_ch(args->out, '}');
    }
    g_platform_guard->buf_release(environments->names.text, g_requests_owner);
    environments->names.text = EMBED_NULL;
    environments->names.capacity = 0ULL;
    environments->names.used = 0ULL;
    environments->names.count = 0u;
    g_platform_guard->buf_release(environments->json.node,
                                  mmgr_owner_of_buf(platform_pool_series(), environments->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&environments->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return list_entries;
}

// a value of the tree, a string as its characters and any other as JSON on one line, put as `name` in `values`. 1, or 0
// where it does not fit
EMBED_INLINE int values_member_append(const RequestsValuesCtx *args)
{
    CliRequestsValues *values = args->values;
    const char *const key = args->environments->json.text + args->environments->json.node[args->member].key;
    unsigned long long length = 0ULL;
    const char *const text =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &args->environments->json,
                   .node = args->member, .length_pointer = &length);
    if (text != EMBED_NULL)
    {
        return EMBED_CALL(cli_requests_name_internal.value_append, CliRequestsNameCtx, .values = values, .name = key,
                          .name_size = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = POOL_BYTES}), .value = text,
                          .value_size = length);
    }
    PlatformText written;
    platform_text_begun(&written, CLI_REQUESTS_OBJECT_CAPACITY, platform_place_g_requests_owner,
                        PLATFORM_TIER_TEMPORARY);
    if (written.cell == EMBED_NULL)
    {
        return 0;
    }
    EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = &args->environments->json,
               .node = args->member, .out = &written.line, .indent = 0u, .sorted = 0);
    const int put = mmgr_line_ok(&written.line) &&
                    EMBED_CALL(cli_requests_name_internal.value_append, CliRequestsNameCtx, .values = values,
                               .name = key, .name_size = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = POOL_BYTES}),
                               .value = written.cell, .value_size = platform_text_size(&written));
    platform_text_ended(&written);
    return put;
}

int cli_requests_values(const CliRequestsErrMsgRootCtx *args)
{
    // the environment file of this call and the names of its environments
    CliRequestsEnvironments environments_read;
    memor.set(&(MemoriaCfg){.dst = &environments_read, .val = 0, .bytes = EMBED_SIZEOF(environments_read)});
    CliRequestsEnvironments *const environments = &environments_read;
    g_platform_guard->buf_release(args->values->text, g_requests_owner);
    args->values->text = EMBED_NULL;
    args->values->capacity = 0ULL;
    args->values->used = 0ULL;
    args->values->count = 0u;
    int read = 1;
    int fits = 1;
    unsigned int at = 0u;
    while (read && fits && (at < 2u))
    {
        char file[PATH_MAX_LEN];
        if (!EMBED_CALL(cli_requests_root_internal.nearest, CliRequestsRootCtx, .root = args->root, .path = args->path,
                        .name = s_files[at], .found = file))
        {
            at += 1u;
            continue;
        }
        const unsigned int object = EMBED_CALL(values_read, RequestsValuesCtx, .environments = environments,
                                               .file = file, .err_msg = args->err_msg);
        read = (object != JSON_NONE);
        for (unsigned int group = 0u; read && fits && (group < ((args->env != EMBED_NULL) ? 2u : 1u)); group += 1u)
        {
            const unsigned int set =
                EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &environments->json,
                           .object = object, .name = (group == 0u) ? "$shared" : args->env);
            for (unsigned int member =
                     EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &environments->json,
                                .node = set, .type = CFG_JSON_OBJECT)
                         ? environments->json.node[set].first
                         : JSON_NONE;
                 fits && (member != JSON_NONE); member = environments->json.node[member].next)
            {
                fits = EMBED_CALL(values_member_append, RequestsValuesCtx, .environments = environments,
                                  .values = args->values, .member = member);
            }
        }
        at += 1u;
    }
    g_platform_guard->buf_release(environments->json.node,
                                  mmgr_owner_of_buf(platform_pool_series(), environments->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&environments->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    if (!fits)
    {
        EMBED_CALL(values_full_err, RequestsValuesCtx, .environments = environments, .err_msg = args->err_msg);
    }
    return read && fits;
}

int cli_requests_verifies(const CliRequestsErrMsgRootCtx *args)
{
    // the environment file of this call and the names of its environments
    CliRequestsEnvironments environments_read;
    memor.set(&(MemoriaCfg){.dst = &environments_read, .val = 0, .bytes = EMBED_SIZEOF(environments_read)});
    CliRequestsEnvironments *const environments = &environments_read;
    if (args->env == EMBED_NULL)
    {
        return 1;
    }
    int verifies = 1;
    unsigned int at = 0u;
    while (verifies && (at < 2u))
    {
        char file[PATH_MAX_LEN];
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        const unsigned int object =
            EMBED_CALL(cli_requests_root_internal.nearest, CliRequestsRootCtx, .root = args->root, .path = args->path,
                       .name = s_files[at], .found = file)
                ? EMBED_CALL(values_read, RequestsValuesCtx, .environments = environments, .file = file,
                             .err_msg = &err_msg)
                : JSON_NONE;
        const unsigned int set = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                            .json_read = &environments->json, .object = object, .name = args->env);
        const unsigned int ssl =
            EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &environments->json, .object = set,
                       .name = "SSLConfiguration");
        verifies = !EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &environments->json,
                               .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                  .json_read = &environments->json, .object = ssl,
                                                  .name = "verifyHostCertificate"),
                               .type = CFG_JSON_FALSE);
        at += 1u;
    }
    g_platform_guard->buf_release(environments->json.node,
                                  mmgr_owner_of_buf(platform_pool_series(), environments->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&environments->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return verifies;
}

// whether the .gitignore at `ignore` has a line that, trimmed, names the reader's private file; and whether it ends
// in a newline or is empty, into `joined`
EMBED_INLINE int values_ignore(const RequestsValuesCtx *args)
{
    int *joined = args->joined;
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = args->ignore,
                                                  .size_pointer = &size, .owner = g_requests_owner);
    const char *const list_entries = (const char *)bytes;
    const unsigned long long length = (bytes != EMBED_NULL) ? size : 0ULL;
    *joined = (length == 0ULL) || (list_entries[length - 1u] == '\n');
    int named = 0;
    for (unsigned long long at = 0ULL; !named && (at < length);)
    {
        const TextLine bounds =
            EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = list_entries, .at = at, .size = length);
        unsigned long long end = bounds.stop;
        unsigned long long start = at;
        at = bounds.next;
        EMBED_CALL(cli_requests_text_start_internal.trim, CliRequestsTextStartCtx, .text = list_entries,
                   .start = &start, .end = &end);
        static const char *const names[3] = {CLI_REQUESTS_PRIVATE, "/" CLI_REQUESTS_PRIVATE, "*.private.env.json"};
        for (unsigned int name = 0u; name < 3u; name += 1u)
        {
            named =
                named ||
                ((cellul.len(&(CatenaFinitaCfg){.src = names[name], .cap = POOL_BYTES}) == end - start) &&
                 (memor.cmp(&(MemoriaCfg){
                      .src = list_entries + start, .other = names[name], .bytes = (embed_word)(end - start)}) == 0));
        }
    }
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_requests_owner);
    return named;
}

// the reader's private file written at `file`: an empty set for each environment named in the names of the call, or for
// `dev` where none is. It goes as serde_json's pretty writer lays out the object. 1, or 0 where the call could not
// write it
EMBED_INLINE int values_private_write(const RequestsValuesCtx *args)
{
    PlatformText object_grown;
    platform_text_begun(&object_grown, CLI_REQUESTS_OBJECT_CAPACITY, platform_place_g_requests_owner,
                        PLATFORM_TIER_TEMPORARY);
    VerbaLinea *const object_line = &object_grown.line;
    if (object_grown.cell == EMBED_NULL)
    {
        return 0;
    }
    mmgr_line_ch(object_line, '{');
    for (unsigned int at = 0u; at < args->environments->names.count; at += 1u)
    {
        mmgr_line_put(object_line, (at > 0u) ? ",\n  " : "\n  ");
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = object_line,
                   .text = args->environments->names.text + args->environments->names.name[at].at,
                   .length = args->environments->names.name[at].size);
        mmgr_line_put(object_line, ": {}");
    }
    if (args->environments->names.count == 0u)
    {
        mmgr_line_put(object_line, "\n  \"dev\": {}");
    }
    mmgr_line_put(object_line, "\n}\n");
    const int written = mmgr_line_ok(object_line) &&
                        EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = args->file,
                                   .bytes = object_grown.cell, .size = platform_text_size(&object_grown));
    platform_text_ended(&object_grown);
    return written;
}

int cli_requests_private_init(const CliRequestsTextCfg *args)
{
    // the environment file of this call and the names of its environments
    CliRequestsEnvironments environments_read;
    memor.set(&(MemoriaCfg){.dst = &environments_read, .val = 0, .bytes = EMBED_SIZEOF(environments_read)});
    CliRequestsEnvironments *const environments = &environments_read;
    char file[PATH_MAX_LEN];
    char relative[2][PATH_MAX_LEN];
    if (EMBED_CALL(cli_requests_root_internal.nearest, CliRequestsRootCtx, .root = args->root, .path = args->path,
                   .name = CLI_REQUESTS_PRIVATE, .found = file))
    {
        EMBED_CALL(path_root_internal.relative, PathRootCtx, .root = args->root, .path = file,
                   .relative_out = relative[0]);
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = args->out, .text = relative[0],
                   .length = cellul.len(&(CatenaFinitaCfg){.src = relative[0], .cap = POOL_BYTES}));
        return 1;
    }
    char inside[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = args->root, .relative = args->path, .joined = inside,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = inside, .out = folder))
    {
        mmgr_line_put(args->err_msg, command_line_message("requests-ready.file-no-folder"));
        return 0;
    }
    VerbaLinea made = {file, EMBED_SIZEOF(file), 0ULL};
    mmgr_line_put(&made, folder);
    mmgr_line_put(&made, "/" CLI_REQUESTS_PRIVATE);
    char ignore[PATH_MAX_LEN];
    VerbaLinea ignore_line = {ignore, EMBED_SIZEOF(ignore), 0ULL};
    mmgr_line_put(&ignore_line, args->root);
    mmgr_line_put(&ignore_line, "/.gitignore");
    if ((mmgr_line_finish(&made) == 0ULL) || (mmgr_line_finish(&ignore_line) == 0ULL))
    {
        command_line_message_put(&(MessageCfg){.id = "requests-values.path-too-long",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){args->path},
                                               .count = 1u});
        return 0;
    }
    int has[2] = {0, 0};
    int done = EMBED_CALL(values_list, RequestsValuesCtx, .environments = environments, .root = args->root,
                          .path = args->path, .relative = relative, .has = has, .err_msg = args->err_msg);
    int joined = 1;
    const char *failed = EMBED_NULL;
    if (done && !EMBED_CALL(values_ignore, RequestsValuesCtx, .environments = environments, .ignore = ignore,
                            .joined = &joined))
    {
        // the call gives a tree with no .gitignore one, which an empty file's `joined` leaves to the second write to
        // make
        const int fresh = !EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = ignore);
        done =
            (joined || EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = ignore, .bytes = "\n",
                                  .size = 1ULL, .fresh = 0)) &&
            EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = ignore,
                       .bytes = CLI_REQUESTS_PRIVATE "\n", .size = EMBED_SIZEOF(CLI_REQUESTS_PRIVATE), .fresh = fresh);
        failed = done ? EMBED_NULL : ignore;
    }
    if (done)
    {
        done = EMBED_CALL(values_private_write, RequestsValuesCtx, .environments = environments, .file = file);
        failed = done ? EMBED_NULL : file;
    }
    g_platform_guard->buf_release(environments->names.text, g_requests_owner);
    environments->names.text = EMBED_NULL;
    environments->names.capacity = 0ULL;
    environments->names.used = 0ULL;
    environments->names.count = 0u;
    g_platform_guard->buf_release(environments->json.node,
                                  mmgr_owner_of_buf(platform_pool_series(), environments->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&environments->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    if (failed != EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "requests-values.cannot-write",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"failed"},
                                               .values = (const char *const[]){failed},
                                               .count = 1u});
    }
    if (done)
    {
        EMBED_CALL(path_root_internal.relative, PathRootCtx, .root = args->root, .path = file,
                   .relative_out = relative[0]);
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = args->out, .text = relative[0],
                   .length = cellul.len(&(CatenaFinitaCfg){.src = relative[0], .cap = POOL_BYTES}));
    }
    return done;
}
