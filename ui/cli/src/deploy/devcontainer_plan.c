// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// devcontainer_plan.c: a description's JSON read: its strings, members and lists, and its variables read in. Also the
// plan's texts that the call stores it in
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/text/plain_json.h"
#include "../../../../includes/formats/cfg_json/cfg_json.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "devcontainer_internal.h"

// the max bytes a description contains and the max tokens it reads into
#define CLI_DESCRIPTION_BYTES (1u << 20u)

#define CLI_DESCRIPTION_TOKENS 65536u

int cli_plan_description_read(const CliDevcontainerCtx *args)
{
    args->description->full = 0;
    unsigned long long size = 0ULL;
    const unsigned char *const raw = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = args->file,
                                                .size_pointer = &size, .owner = g_devcontainer_owner);
    if ((raw == EMBED_NULL) || (size > CLI_DESCRIPTION_BYTES))
    {
        g_platform_guard->buf_release((void *)(embed_word)raw, g_devcontainer_owner);
        command_line_message_put(&(MessageCfg){.id = "devcontainer-plan.cannot-read",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"file"},
                                               .values = (const char *const[]){args->file},
                                               .count = 1u});
        return 0;
    }
    // plain JSON is the description with its comments and its commas at the end left out, never longer
    args->description->plain = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_devcontainer_owner);
    VerbaLinea plain = mmgr_line_over(args->description->plain, size + 1ULL);
    // the description's bytes read as the text they are
    EMBED_CALL(text_plain_json, TextPlainJsonCfg, .text = (const char *)raw, .size = size,
               .plain = &plain);
    g_platform_guard->buf_release((void *)(embed_word)raw, g_devcontainer_owner);
    const unsigned int counted = mmgr_line_ok(&plain) ? EMBED_CALL(json_tree_text.json_tokens_count, JsonTreeTextCfg,
                                                                   .text = args->description->plain, .size = plain.at)
                                                      : 0u;
    unsigned int tokens;
    if (counted < CLI_DESCRIPTION_TOKENS)
    {
        if (counted != 0u)
        {
            tokens = counted;
        }
        else
        {
            tokens = 1u;
        }
    }
    else
    {
        tokens = CLI_DESCRIPTION_TOKENS;
    }
    args->description->tokens =
        mmgr_line_ok(&plain) ? g_platform_guard->temporary_buf_alloc(tokens * EMBED_SIZEOF(*args->description->tokens),
                                                                     g_devcontainer_owner)
                             : EMBED_NULL;
    CfgJsonParse parse = {0u, 0u, 0u, EMBED_NULL};
    if ((args->description->tokens != EMBED_NULL) &&
        cfg_json_parse_metadata(args->description->plain, plain.at, args->description->tokens, tokens, &parse))
    {
        return 1;
    }
    if ((args->description->plain == EMBED_NULL) || (mmgr_line_ok(&plain) && (args->description->tokens == EMBED_NULL)))
    {
        cli_plan_description_free(args->description);
        command_line_message_put(&(MessageCfg){.id = "devcontainer-plan.not-enough-memory",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"file"},
                                               .values = (const char *const[]){args->file},
                                               .count = 1u});
        return 0;
    }
    cli_plan_description_free(args->description);
    mmgr_line_put(args->err_msg, args->file);
    mmgr_line_put(args->err_msg, ": ");
    if (!mmgr_line_ok(&plain))
    {
        mmgr_line_put(args->err_msg, command_line_message("devcontainer-plan.longer-than-description-read"));
        return 0;
    }
    command_line_message_put(&(MessageCfg){
        .id = "devcontainer-plan.line-column",
        .out = args->err_msg,
        .names = (const char *const[]){"reason"},
        .values =
            (const char *const[]){(parse.reason != EMBED_NULL) ? parse.reason
                                                               : command_line_message("devcontainer-plan.not-json")},
        .count = 1u,
        .number_names = (const char *const[]){"line", "column"},
        .numbers = (const unsigned long long[]){(unsigned long long)(parse.line), (unsigned long long)(parse.column)},
        .number_count = 2u});
    return 0;
}

void cli_plan_description_free(CliDevcontainerDescription *description)
{
    g_platform_guard->buf_release(description->tokens, g_devcontainer_owner);
    g_platform_guard->buf_release(description->plain, g_devcontainer_owner);
    description->tokens = EMBED_NULL;
    description->plain = EMBED_NULL;
}

int cli_plan_overflow(const CliDevcontainerDescription *description)
{
    return description->full;
}

// The call records a string too long to decode as none, and refuses the plan
int cli_plan_string(const CliDevcontainerValueOutCtx *args)
{
    if ((args->value == 0u) || (args->description->tokens[args->value].type != CFG_JSON_STRING))
    {
        return 0;
    }
    if (!cfg_json_string(args->description->plain, &args->description->tokens[args->value], args->out,
                         CLI_STRING_MAX_LEN))
    {
        args->description->full = 1;
        return 0;
    }
    return 1;
}

unsigned int cli_plan_member(const CliDevcontainerNameCtx *args)
{
    return cfg_json_member(args->description->plain, args->description->tokens, 0u, args->name);
}

unsigned int cli_plan_member_get(const CliDevcontainerNameCtx *args)
{
    return (args->object == 0u)
               ? 0u
               : cfg_json_member(args->description->plain, args->description->tokens, args->object, args->name);
}

unsigned int cli_plan_strings(const CliDevcontainerValueCtx *args)
{
    if ((args->value != 0u) && (args->description->tokens[args->value].type == CFG_JSON_STRING) &&
        (args->capacity != 0u))
    {
        args->tokens[0] = args->value;
        return 1u;
    }
    unsigned int count = 0u;
    unsigned int at = args->value + 1u;
    for (unsigned int each = 0u;
         (args->value != 0u) && (args->description->tokens[args->value].type == CFG_JSON_ARRAY) &&
         (each < args->description->tokens[args->value].count) && (count < args->capacity);
         each += 1u)
    {
        if (args->description->tokens[at].type == CFG_JSON_STRING)
        {
            args->tokens[count] = at;
            count += 1u;
        }
        at = args->description->tokens[at].next;
    }
    return count;
}

typedef struct
{
    unsigned int one;
    unsigned int other;
    unsigned int object;
    unsigned int *keys;
    unsigned int *values;
    unsigned int capacity;
    const char *path;
    Plan *plan;
    unsigned int value;
    PlanCommand *commands;
    unsigned int *count;
    const CliPlanPositions *positions;
    CliDevcontainerDescription *description;
} DevcontainerPlanCtx;
// whether two keys have the same writing
EMBED_INLINE int cli_same_key(const DevcontainerPlanCtx *args)
{
    unsigned int other = args->other;
    const embed_word size = args->description->tokens[args->one].end - args->description->tokens[args->one].start;
    return ((args->description->tokens[other].end - args->description->tokens[other].start) == size) &&
           (memor.cmp(&(MemoriaCfg){.src = args->description->plain + args->description->tokens[args->one].start,
                                    .other = args->description->plain + args->description->tokens[other].start,
                                    .bytes = size}) == 0);
}

// each member of the object at token `object` once, as a JSON object contains it: where its key first is, with the
// value of its last. The count, and each key and value token into `keys` and `values`
EMBED_INLINE unsigned int cli_members(const DevcontainerPlanCtx *args)
{
    unsigned int count = 0u;
    unsigned int key = args->object + 1u;
    for (unsigned int member = 0u;
         (args->object != 0u) && (args->description->tokens[args->object].type == CFG_JSON_OBJECT) &&
         (member < args->description->tokens[args->object].count);
         member += 1u)
    {
        unsigned int seen = 0u;
        while ((seen < count) && !EMBED_CALL(cli_same_key, DevcontainerPlanCtx, .description = args->description,
                                             .one = args->keys[seen], .other = key))
        {
            seen += 1u;
        }
        if (seen < count)
        {
            args->values[seen] = key + 1u;
        }
        else if (count < args->capacity)
        {
            args->keys[count] = key;
            args->values[count] = key + 1u;
            count += 1u;
        }
        else
        {
            args->description->full = 1;
        }
        key = args->description->tokens[key + 1u].next;
    }
    return count;
}

// The empty text at 0 where `text` does not fit
unsigned int cli_plan_append(const CliDevcontainerPlanTextCtx *args)
{
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES}) + 1ULL;
    if ((args->plan->used + size) > PLAN_TEXT)
    {
        args->description->full = 1;
        return 0u;
    }
    const unsigned int at = args->plan->used;
    memor.cpy(&(MemoriaCfg){.dst = args->plan->text + at, .src = args->text, .bytes = size});
    // the size is below PLAN_TEXT, checked above
    args->plan->used += (unsigned int)size;
    return at;
}

void cli_plan_list(const CliDevcontainerPlanTextCtx *args)
{
    if (args->list->count >= PLAN_LIST_MAX)
    {
        args->description->full = 1;
        return;
    }
    args->list->at[args->list->count] = cli_devcontainer_plan_text_internal.plan_append(args);
    args->list->count += 1u;
}

// the last part of `path`, after its last separator
EMBED_INLINE const char *cli_last_part(const DevcontainerPlanCtx *args)
{
    const char *last = args->path + cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES});
    last = args->path + EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->path,
                                   .at = (unsigned long long)(last - args->path), .set = "/\\");
    return last;
}

// A variable the description does not know, and `${` with no `}` after it, are as they are
void cli_plan_expand(const CliDevcontainerOutCtx *args)
{
    VerbaLinea line = {args->out, CLI_STRING_MAX_LEN, 0ULL};
    const char *rest = args->text;
    const char *open =
        cellul.find(&(CatenaFinitaCfg){.src = rest, .cap = POOL_BYTES, .other = "${", .other_cap = POOL_BYTES});
    while (open != EMBED_NULL)
    {
        mmgr_line_put_n(&line, rest, (unsigned long long)(open - rest));
        const char *const close = cellul.chr(&(CatenaFinitaCfg){.src = open, .cap = POOL_BYTES, .byte = '}'});
        if (close == EMBED_NULL)
        {
            rest = open;
            break;
        }
        char named[CLI_STRING_MAX_LEN];
        VerbaLinea name_line = {named, EMBED_SIZEOF(named), 0ULL};
        mmgr_line_put_n(&name_line, open + 2, (unsigned long long)(close - open - 2));
        mmgr_line_finish(&name_line);
        if (cellul.eq(&(CatenaFinitaCfg){.src = named, .other = "localWorkspaceFolder", .cap = POOL_BYTES}))
        {
            mmgr_line_put(&line, args->positions->root);
        }
        else if (cellul.eq(
                     &(CatenaFinitaCfg){.src = named, .other = "localWorkspaceFolderBasename", .cap = POOL_BYTES}))
        {
            mmgr_line_put(&line, EMBED_CALL(cli_last_part, DevcontainerPlanCtx, .description = args->description,
                                            .path = args->positions->root));
        }
        else if (cellul.eq(&(CatenaFinitaCfg){.src = named, .other = "containerWorkspaceFolder", .cap = POOL_BYTES}))
        {
            mmgr_line_put(&line, args->positions->folder);
        }
        else if (cellul.eq(
                     &(CatenaFinitaCfg){.src = named, .other = "containerWorkspaceFolderBasename", .cap = POOL_BYTES}))
        {
            const char *const slash = EMBED_CALL(
                text_byte.last, TextByteCfg, .text = args->positions->folder,
                .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->positions->folder, .cap = POOL_BYTES}),
                .byte = '/');
            mmgr_line_put(&line, (slash != EMBED_NULL) ? (slash + 1) : args->positions->folder);
        }
        else if (cellul.starts(&(CatenaFinitaCfg){.src = named, .other = "localEnv:", .cap = POOL_BYTES}))
        {
            const char *const name = named + 9;
            char *const colon = cellul.chr(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES, .byte = ':'});
            const char *const fallback = (colon != EMBED_NULL) ? (colon + 1) : "";
            if (colon != EMBED_NULL)
            {
                colon[0] = '\0';
            }
            if (!EMBED_CALL(query_name_out_internal.environment_write, QueryNameOutCtx, .name = name, .out = &line))
            {
                mmgr_line_put(&line, fallback);
            }
        }
        else
        {
            mmgr_line_put_n(&line, open, (unsigned long long)(close - open) + 1ULL);
        }
        rest = close + 1;
        open = cellul.find(&(CatenaFinitaCfg){.src = rest, .cap = POOL_BYTES, .other = "${", .other_cap = POOL_BYTES});
    }
    mmgr_line_put(&line, rest);
    args->description->full = args->description->full || !mmgr_line_ok(&line);
    mmgr_line_finish(&line);
}

// `path` alone where it is whole, else after `base` and the separator `base` writes
void cli_plan_join(const CliDevcontainerOutBaseCtx *args)
{
    const int whole = EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = args->path) != 0ULL;
    VerbaLinea line = {args->out, PATH_MAX_LEN, 0ULL};
    if (!whole)
    {
        const char *const forward = EMBED_CALL(
            text_byte.last, TextByteCfg, .text = args->base,
            .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->base, .cap = POOL_BYTES}), .byte = '/');
        const char *const backward = EMBED_CALL(
            text_byte.last, TextByteCfg, .text = args->base,
            .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->base, .cap = POOL_BYTES}), .byte = '\\');
        mmgr_line_put(&line, args->base);
        mmgr_line_ch(&line,
                     ((backward != EMBED_NULL) && ((forward == EMBED_NULL) || (backward > forward))) ? '\\' : '/');
    }
    mmgr_line_put(&line, args->path);
    args->description->full = args->description->full || !mmgr_line_ok(&line);
    mmgr_line_finish(&line);
}

// a command that the description runs, as the value at token `value` writes it. A string is a shell's line, an array a
// program's words, and an object each of its values in turn
static void cli_commands_get(const DevcontainerPlanCtx *args)
{
    Plan *plan = args->plan;
    unsigned int value = args->value;
    unsigned int *count = args->count;
    char word[CLI_STRING_MAX_LEN];
    const CfgJsonType type = args->description->tokens[value].type;
    if ((type == CFG_JSON_STRING) || (type == CFG_JSON_ARRAY))
    {
        if (*count >= PLAN_COMMANDS_MAX)
        {
            args->description->full = 1;
            return;
        }
        unsigned int tokens[PLAN_LIST_MAX];
        const unsigned int words =
            EMBED_CALL(cli_devcontainer_value_internal.plan_strings, CliDevcontainerValueCtx,
                       .description = args->description, .value = value, .tokens = tokens, .capacity = PLAN_LIST_MAX);
        const PlanCommand command = {type == CFG_JSON_STRING, plan->words.count, words};
        for (unsigned int at = 0u; at < words; at += 1u)
        {
            if (EMBED_CALL(cli_devcontainer_value_out_internal.plan_string, CliDevcontainerValueOutCtx,
                           .description = args->description, .value = tokens[at], .out = word))
            {
                EMBED_CALL(cli_devcontainer_plan_text_internal.plan_list, CliDevcontainerPlanTextCtx,
                           .description = args->description, .plan = plan, .list = &plan->words, .text = word);
            }
        }
        args->commands[*count] = command;
        *count += 1u;
    }
    else if (type == CFG_JSON_OBJECT)
    {
        unsigned int keys[PLAN_LIST_MAX];
        unsigned int values[PLAN_LIST_MAX];
        const unsigned int members =
            EMBED_CALL(cli_members, DevcontainerPlanCtx, .description = args->description, .object = value,
                       .keys = keys, .values = values, .capacity = PLAN_LIST_MAX);
        for (unsigned int at = 0u; at < members; at += 1u)
        {
            EMBED_CALL(cli_commands_get, DevcontainerPlanCtx, .description = args->description, .plan = plan,
                       .value = values[at], .commands = args->commands, .count = count);
        }
    }
}

void cli_plan_commands(const CliDevcontainerPlanCtx *args)
{
    const unsigned int value = EMBED_CALL(cli_devcontainer_name_internal.plan_member, CliDevcontainerNameCtx,
                                          .description = args->description, .name = args->key);
    if ((value != 0u) && (args->description->tokens[value].type != CFG_JSON_NULL))
    {
        EMBED_CALL(cli_commands_get, DevcontainerPlanCtx, .description = args->description, .plan = args->plan,
                   .value = value, .commands = args->commands, .count = args->count);
    }
}

void cli_plan_pairs(const CliDevcontainerObjectCtx *args)
{
    char key_read[CLI_STRING_MAX_LEN];
    char value_read[CLI_STRING_MAX_LEN];
    char read_read[CLI_STRING_MAX_LEN];
    unsigned int keys[PLAN_LIST_MAX];
    unsigned int values[PLAN_LIST_MAX];
    const unsigned int members =
        EMBED_CALL(cli_members, DevcontainerPlanCtx, .description = args->description, .object = args->object,
                   .keys = keys, .values = values, .capacity = PLAN_LIST_MAX);
    for (unsigned int at = 0u; at < members; at += 1u)
    {
        if (cfg_json_string(args->description->plain, &args->description->tokens[keys[at]], key_read,
                            EMBED_SIZEOF(key_read)) &&
            EMBED_CALL(cli_devcontainer_value_out_internal.plan_string, CliDevcontainerValueOutCtx,
                       .description = args->description, .value = values[at], .out = value_read))
        {
            EMBED_CALL(cli_devcontainer_out_internal.plan_expand, CliDevcontainerOutCtx,
                       .description = args->description, .text = value_read, .positions = args->positions,
                       .out = read_read);
            EMBED_CALL(cli_devcontainer_plan_text_internal.plan_list, CliDevcontainerPlanTextCtx,
                       .description = args->description, .plan = args->plan, .list = args->list, .text = key_read);
            EMBED_CALL(cli_devcontainer_plan_text_internal.plan_list, CliDevcontainerPlanTextCtx,
                       .description = args->description, .plan = args->plan, .list = args->list, .text = read_read);
        }
    }
}

// a mount as `mounts` names it, read: a string as docker takes it, or an object of its parts joined `key=value,...`
EMBED_INLINE void cli_mount_get(const DevcontainerPlanCtx *args)
{
    Plan *plan = args->plan;
    unsigned int value = args->value;
    const CliPlanPositions *positions = args->positions;
    char mount[CLI_STRING_MAX_LEN];
    char read[CLI_STRING_MAX_LEN];
    char part[CLI_STRING_MAX_LEN];
    char key[CLI_STRING_MAX_LEN];
    if (EMBED_CALL(cli_devcontainer_value_out_internal.plan_string, CliDevcontainerValueOutCtx,
                   .description = args->description, .value = value, .out = mount))
    {
        EMBED_CALL(cli_devcontainer_out_internal.plan_expand, CliDevcontainerOutCtx, .description = args->description,
                   .text = mount, .positions = positions, .out = read);
        EMBED_CALL(cli_devcontainer_plan_text_internal.plan_list, CliDevcontainerPlanTextCtx,
                   .description = args->description, .plan = plan, .list = &plan->mounts, .text = read);
        return;
    }
    if (args->description->tokens[value].type != CFG_JSON_OBJECT)
    {
        return;
    }
    VerbaLinea line = {mount, EMBED_SIZEOF(mount), 0ULL};
    unsigned int keys[PLAN_LIST_MAX];
    unsigned int values[PLAN_LIST_MAX];
    const unsigned int members = EMBED_CALL(cli_members, DevcontainerPlanCtx, .description = args->description,
                                            .object = value, .keys = keys, .values = values, .capacity = PLAN_LIST_MAX);
    unsigned int written = 0u;
    for (unsigned int at = 0u; at < members; at += 1u)
    {
        if (!EMBED_CALL(cli_devcontainer_value_out_internal.plan_string, CliDevcontainerValueOutCtx,
                        .description = args->description, .value = values[at], .out = part))
        {
            continue;
        }
        if (written != 0u)
        {
            mmgr_line_ch(&line, ',');
        }
        args->description->full =
            args->description->full ||
            !cfg_json_string(args->description->plain, &args->description->tokens[keys[at]], key, EMBED_SIZEOF(key));
        mmgr_line_put(&line, key);
        mmgr_line_ch(&line, '=');
        mmgr_line_put(&line, part);
        written += 1u;
    }
    args->description->full = args->description->full || !mmgr_line_ok(&line);
    mmgr_line_finish(&line);
    EMBED_CALL(cli_devcontainer_out_internal.plan_expand, CliDevcontainerOutCtx, .description = args->description,
               .text = mount, .positions = positions, .out = read);
    EMBED_CALL(cli_devcontainer_plan_text_internal.plan_list, CliDevcontainerPlanTextCtx,
               .description = args->description, .plan = plan, .list = &plan->mounts, .text = read);
}

void cli_plan_mounts(const CliDevcontainerObjectCtx *args)
{
    const unsigned int mounts = EMBED_CALL(cli_devcontainer_name_internal.plan_member, CliDevcontainerNameCtx,
                                           .description = args->description, .name = "mounts");
    unsigned int at = mounts + 1u;
    for (unsigned int each = 0u; (mounts != 0u) && (args->description->tokens[mounts].type == CFG_JSON_ARRAY) &&
                                 (each < args->description->tokens[mounts].count);
         each += 1u)
    {
        EMBED_CALL(cli_mount_get, DevcontainerPlanCtx, .description = args->description, .plan = args->plan,
                   .value = at, .positions = args->positions);
        at = args->description->tokens[at].next;
    }
}
