// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// devcontainer_read.c: the tree's dev container read from its description into a plan
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "devcontainer_internal.h"

typedef struct
{
    CliPlan *plan;
    const char *file;
    const char *base;
    const CliPlanPositions *positions;
    const unsigned int *compose;
    unsigned int composes;
    VerbaLinea *err_msg;
    const char *path;
    char *name;
    const char *root;
    CliDevcontainerDescription *description;
} DevcontainerReadCtx;
// what the description says to build the container from, into the plan. 1, or 0 with why
EMBED_INLINE int cli_source_read(const DevcontainerReadCtx *args)
{
    CliPlan *plan = args->plan;
    const char *base = args->base;
    const CliPlanPositions *positions = args->positions;
    char text_read[CLI_STRING_MAX_LEN];
    char read[CLI_STRING_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    if (args->composes != 0u)
    {
        if (!EMBED_CALL(cli_devcontainer_value_out_internal.plan_string, CliDevcontainerValueOutCtx,
                        .description = args->description,
                        .value = EMBED_CALL(cli_devcontainer_name_internal.plan_member, CliDevcontainerNameCtx,
                                            .description = args->description, .name = "service"),
                        .out = text_read))
        {
            cli_message_put(&(CliMessageCfg){.id = "devcontainer-read.names-dockercomposefile-no-service",
                                             .out = args->err_msg,
                                             .names = (const char *const[]){"file"},
                                             .values = (const char *const[]){args->file},
                                             .count = 1u});
            return 0;
        }
        plan->source = CLI_SOURCE_COMPOSE;
        plan->service = EMBED_CALL(cli_devcontainer_plan_text_internal.plan_append, CliDevcontainerPlanTextCtx,
                                   .description = args->description, .plan = plan, .text = text_read);
        for (unsigned int at = 0u; at < args->composes; at += 1u)
        {
            if (EMBED_CALL(cli_devcontainer_value_out_internal.plan_string, CliDevcontainerValueOutCtx,
                           .description = args->description, .value = args->compose[at], .out = text_read))
            {
                EMBED_CALL(cli_devcontainer_out_internal.plan_expand, CliDevcontainerOutCtx,
                           .description = args->description, .text = text_read, .positions = positions, .out = read);
                EMBED_CALL(cli_devcontainer_out_base_internal.plan_join, CliDevcontainerOutBaseCtx,
                           .description = args->description, .base = base, .path = read, .out = path);
                EMBED_CALL(cli_devcontainer_plan_text_internal.plan_list, CliDevcontainerPlanTextCtx,
                           .description = args->description, .plan = plan, .list = &plan->files, .text = path);
            }
        }
        unsigned int tokens[CLI_PLAN_LIST_MAX];
        const unsigned int services = EMBED_CALL(
            cli_devcontainer_value_internal.plan_strings, CliDevcontainerValueCtx, .description = args->description,
            .value = EMBED_CALL(cli_devcontainer_name_internal.plan_member, CliDevcontainerNameCtx,
                                .description = args->description, .name = "runServices"),
            .tokens = tokens, .capacity = CLI_PLAN_LIST_MAX);
        for (unsigned int at = 0u; at < services; at += 1u)
        {
            if (EMBED_CALL(cli_devcontainer_value_out_internal.plan_string, CliDevcontainerValueOutCtx,
                           .description = args->description, .value = tokens[at], .out = text_read))
            {
                EMBED_CALL(cli_devcontainer_plan_text_internal.plan_list, CliDevcontainerPlanTextCtx,
                           .description = args->description, .plan = plan, .list = &plan->services, .text = text_read);
            }
        }
        return 1;
    }
    if (EMBED_CALL(cli_devcontainer_value_out_internal.plan_string, CliDevcontainerValueOutCtx,
                   .description = args->description,
                   .value = EMBED_CALL(cli_devcontainer_name_internal.plan_member, CliDevcontainerNameCtx,
                                       .description = args->description, .name = "image"),
                   .out = text_read))
    {
        plan->source = CLI_SOURCE_IMAGE;
        EMBED_CALL(cli_devcontainer_out_internal.plan_expand, CliDevcontainerOutCtx, .description = args->description,
                   .text = text_read, .positions = positions, .out = read);
        plan->image = EMBED_CALL(cli_devcontainer_plan_text_internal.plan_append, CliDevcontainerPlanTextCtx,
                                 .description = args->description, .plan = plan, .text = read);
        return 1;
    }
    const unsigned int build = EMBED_CALL(cli_devcontainer_name_internal.plan_member, CliDevcontainerNameCtx,
                                          .description = args->description, .name = "build");
    if (!EMBED_CALL(cli_devcontainer_value_out_internal.plan_string, CliDevcontainerValueOutCtx,
                    .description = args->description,
                    .value = EMBED_CALL(cli_devcontainer_name_internal.plan_member_get, CliDevcontainerNameCtx,
                                        .description = args->description, .object = build, .name = "dockerfile"),
                    .out = text_read) &&
        !EMBED_CALL(cli_devcontainer_value_out_internal.plan_string, CliDevcontainerValueOutCtx,
                    .description = args->description,
                    .value = EMBED_CALL(cli_devcontainer_name_internal.plan_member, CliDevcontainerNameCtx,
                                        .description = args->description, .name = "dockerFile"),
                    .out = text_read))
    {
        cli_message_put(&(CliMessageCfg){.id = "devcontainer-read.no-image-build-dockerfile",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"file"},
                                         .values = (const char *const[]){args->file},
                                         .count = 1u});
        return 0;
    }
    plan->source = CLI_SOURCE_BUILD;
    EMBED_CALL(cli_devcontainer_out_internal.plan_expand, CliDevcontainerOutCtx, .description = args->description,
               .text = text_read, .positions = positions, .out = read);
    EMBED_CALL(cli_devcontainer_out_base_internal.plan_join, CliDevcontainerOutBaseCtx,
               .description = args->description, .base = base, .path = read, .out = path);
    plan->dockerfile = EMBED_CALL(cli_devcontainer_plan_text_internal.plan_append, CliDevcontainerPlanTextCtx,
                                  .description = args->description, .plan = plan, .text = path);
    if (!EMBED_CALL(cli_devcontainer_value_out_internal.plan_string, CliDevcontainerValueOutCtx,
                    .description = args->description,
                    .value = EMBED_CALL(cli_devcontainer_name_internal.plan_member_get, CliDevcontainerNameCtx,
                                        .description = args->description, .object = build, .name = "context"),
                    .out = text_read))
    {
        memor.cpy(&(MemoriaCfg){.dst = text_read,
                                .src = ".",
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = ".", .cap = CLI_POOL_BYTES}) + 1u});
    }
    EMBED_CALL(cli_devcontainer_out_internal.plan_expand, CliDevcontainerOutCtx, .description = args->description,
               .text = text_read, .positions = positions, .out = read);
    EMBED_CALL(cli_devcontainer_out_base_internal.plan_join, CliDevcontainerOutBaseCtx,
               .description = args->description, .base = base, .path = read, .out = path);
    plan->context = EMBED_CALL(cli_devcontainer_plan_text_internal.plan_append, CliDevcontainerPlanTextCtx,
                               .description = args->description, .plan = plan, .text = path);
    EMBED_CALL(cli_devcontainer_object_internal.plan_pairs, CliDevcontainerObjectCtx, .description = args->description,
               .plan = plan,
               .object = EMBED_CALL(cli_devcontainer_name_internal.plan_member_get, CliDevcontainerNameCtx,
                                    .description = args->description, .object = build, .name = "args"),
               .positions = positions, .list = &plan->args);
    plan->targeted = EMBED_CALL(
        cli_devcontainer_value_out_internal.plan_string, CliDevcontainerValueOutCtx, .description = args->description,
        .value = EMBED_CALL(cli_devcontainer_name_internal.plan_member_get, CliDevcontainerNameCtx,
                            .description = args->description, .object = build, .name = "target"),
        .out = text_read);
    plan->target = plan->targeted
                       ? EMBED_CALL(cli_devcontainer_plan_text_internal.plan_append, CliDevcontainerPlanTextCtx,
                                    .description = args->description, .plan = plan, .text = text_read)
                       : 0u;
    return 1;
}

// the last part of `path` into `name`, sized for CLI_PATH_MAX_LEN: the separators after it left off, and a drive's
// root none
EMBED_INLINE void cli_last_by_name(const DevcontainerReadCtx *args)
{
    const char *end = args->path + cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_POOL_BYTES});
    end = args->path + EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg, .text = args->path,
                                  .at = (unsigned long long)(end - args->path), .set = "/\\");
    const char *last = end;
    last = args->path + EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = args->path,
                                   .at = (unsigned long long)(last - args->path), .set = "/\\");
    // a last part that is the top of a drive names no folder
    last += (((end - last) == 2) && (EMBED_CALL(cli_path_internal.top, CliPathCtx, .path = last) >= 2ULL)) ? 2 : 0;
    VerbaLinea line = {args->name, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put_n(&line, last, (unsigned long long)(end - last));
    mmgr_line_finish(&line);
}

EMBED_INLINE int cli_plan_read(const DevcontainerReadCtx *args)
{
    const char *root = args->root;
    CliPlan *plan = args->plan;
    VerbaLinea *err_msg = args->err_msg;
    char text_read[CLI_STRING_MAX_LEN];
    char read[CLI_STRING_MAX_LEN];
    char file[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_devcontainer_table.find, CliDevcontainerCfg, .root = root, .file = file))
    {
        cli_message_put(&(CliMessageCfg){.id = "devcontainer-read.no-devcontainer-devcontainer-json",
                                         .out = err_msg,
                                         .names = (const char *const[]){"root"},
                                         .values = (const char *const[]){root},
                                         .count = 1u});
        return 0;
    }
    if (!EMBED_CALL(cli_devcontainer_internal.plan_description_read, CliDevcontainerCtx,
                    .description = args->description, .file = file, .err_msg = err_msg))
    {
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = plan, .val = 0, .bytes = sizeof(*plan)});
    // the text at 0 is the empty one
    plan->used = 1u;
    plan->file = EMBED_CALL(cli_devcontainer_plan_text_internal.plan_append, CliDevcontainerPlanTextCtx,
                            .description = args->description, .plan = plan, .text = file);
    plan->root = EMBED_CALL(cli_devcontainer_plan_text_internal.plan_append, CliDevcontainerPlanTextCtx,
                            .description = args->description, .plan = plan, .text = root);
    char name[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_devcontainer_root_name.name, CliDevcontainerRootNameCfg, .root = root, .name = name);
    plan->name = EMBED_CALL(cli_devcontainer_plan_text_internal.plan_append, CliDevcontainerPlanTextCtx,
                            .description = args->description, .plan = plan, .text = name);
    // the description's folder, or the tree where it is in none
    char base[CLI_PATH_MAX_LEN];
    memor.cpy(&(MemoriaCfg){
        .dst = base, .src = file, .bytes = cellul.len(&(CatenaFinitaCfg){.src = file, .cap = CLI_POOL_BYTES}) + 1u});
    const char *const forward =
        EMBED_CALL(cli_text_byte.last, CliTextByteCfg, .text = base,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = base, .cap = CLI_POOL_BYTES}), .byte = '/');
    const char *const backward =
        EMBED_CALL(cli_text_byte.last, CliTextByteCfg, .text = base,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = base, .cap = CLI_POOL_BYTES}), .byte = '\\');
    const char *const cut = ((backward != NULL) && ((forward == NULL) || (backward > forward))) ? backward : forward;
    if (cut != NULL)
    {
        base[cut - base] = '\0';
    }
    else
    {
        memor.cpy(&(MemoriaCfg){.dst = base,
                                .src = root,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = root, .cap = CLI_POOL_BYTES}) + 1u});
    }
    unsigned int compose[CLI_PLAN_LIST_MAX];
    const unsigned int composes = EMBED_CALL(
        cli_devcontainer_value_internal.plan_strings, CliDevcontainerValueCtx, .description = args->description,
        .value = EMBED_CALL(cli_devcontainer_name_internal.plan_member, CliDevcontainerNameCtx,
                            .description = args->description, .name = "dockerComposeFile"),
        .tokens = compose, .capacity = CLI_PLAN_LIST_MAX);
    const CliPlanPositions outside = {root, ""};
    if (EMBED_CALL(cli_devcontainer_value_out_internal.plan_string, CliDevcontainerValueOutCtx,
                   .description = args->description,
                   .value = EMBED_CALL(cli_devcontainer_name_internal.plan_member, CliDevcontainerNameCtx,
                                       .description = args->description, .name = "workspaceFolder"),
                   .out = text_read))
    {
        EMBED_CALL(cli_devcontainer_out_internal.plan_expand, CliDevcontainerOutCtx, .description = args->description,
                   .text = text_read, .positions = &outside, .out = read);
        plan->folder = EMBED_CALL(cli_devcontainer_plan_text_internal.plan_append, CliDevcontainerPlanTextCtx,
                                  .description = args->description, .plan = plan, .text = read);
    }
    else
    {
        // the tree's folder's name is shorter than a path, and the folder that holds it is shorter than a string
        char tree_name[CLI_PATH_MAX_LEN];
        EMBED_CALL(cli_last_by_name, DevcontainerReadCtx, .description = args->description, .path = root,
                   .name = tree_name);
        VerbaLinea line = {read, sizeof(read), 0ULL};
        mmgr_line_put(&line, (composes != 0u) ? "/" : "/workspaces/");
        mmgr_line_put(&line, (composes != 0u) ? "" : tree_name);
        mmgr_line_finish(&line);
        plan->folder = EMBED_CALL(cli_devcontainer_plan_text_internal.plan_append, CliDevcontainerPlanTextCtx,
                                  .description = args->description, .plan = plan, .text = read);
    }
    const CliPlanPositions positions = {root, plan->text + plan->folder};
    if (!EMBED_CALL(cli_source_read, DevcontainerReadCtx, .description = args->description, .plan = plan, .file = file,
                    .base = base, .positions = &positions, .compose = compose, .composes = composes,
                    .err_msg = err_msg))
    {
        return 0;
    }
    EMBED_CALL(cli_devcontainer_object_internal.plan_pairs, CliDevcontainerObjectCtx, .description = args->description,
               .plan = plan,
               .object = EMBED_CALL(cli_devcontainer_name_internal.plan_member, CliDevcontainerNameCtx,
                                    .description = args->description, .name = "containerEnv"),
               .positions = &positions, .list = &plan->env);
    EMBED_CALL(cli_devcontainer_object_internal.plan_mounts, CliDevcontainerObjectCtx, .description = args->description,
               .plan = plan, .positions = &positions);
    unsigned int tokens[CLI_PLAN_LIST_MAX];
    const unsigned int run_args = EMBED_CALL(
        cli_devcontainer_value_internal.plan_strings, CliDevcontainerValueCtx, .description = args->description,
        .value = EMBED_CALL(cli_devcontainer_name_internal.plan_member, CliDevcontainerNameCtx,
                            .description = args->description, .name = "runArgs"),
        .tokens = tokens, .capacity = CLI_PLAN_LIST_MAX);
    for (unsigned int each = 0u; each < run_args; each += 1u)
    {
        if (EMBED_CALL(cli_devcontainer_value_out_internal.plan_string, CliDevcontainerValueOutCtx,
                       .description = args->description, .value = tokens[each], .out = text_read))
        {
            EMBED_CALL(cli_devcontainer_out_internal.plan_expand, CliDevcontainerOutCtx,
                       .description = args->description, .text = text_read, .positions = &positions, .out = read);
            EMBED_CALL(cli_devcontainer_plan_text_internal.plan_list, CliDevcontainerPlanTextCtx,
                       .description = args->description, .plan = plan, .list = &plan->run_args, .text = read);
        }
    }
    plan->has_user = EMBED_CALL(cli_devcontainer_value_out_internal.plan_string, CliDevcontainerValueOutCtx,
                                .description = args->description,
                                .value = EMBED_CALL(cli_devcontainer_name_internal.plan_member, CliDevcontainerNameCtx,
                                                    .description = args->description, .name = "containerUser"),
                                .out = text_read) ||
                     EMBED_CALL(cli_devcontainer_value_out_internal.plan_string, CliDevcontainerValueOutCtx,
                                .description = args->description,
                                .value = EMBED_CALL(cli_devcontainer_name_internal.plan_member, CliDevcontainerNameCtx,
                                                    .description = args->description, .name = "remoteUser"),
                                .out = text_read);
    plan->user = plan->has_user
                     ? EMBED_CALL(cli_devcontainer_plan_text_internal.plan_append, CliDevcontainerPlanTextCtx,
                                  .description = args->description, .plan = plan, .text = text_read)
                     : 0u;
    EMBED_CALL(cli_devcontainer_plan_internal.plan_commands, CliDevcontainerPlanCtx, .description = args->description,
               .plan = plan, .key = "onCreateCommand", .commands = plan->on_create, .count = &plan->on_creates);
    EMBED_CALL(cli_devcontainer_plan_internal.plan_commands, CliDevcontainerPlanCtx, .description = args->description,
               .plan = plan, .key = "postCreateCommand", .commands = plan->on_create, .count = &plan->on_creates);
    EMBED_CALL(cli_devcontainer_plan_internal.plan_commands, CliDevcontainerPlanCtx, .description = args->description,
               .plan = plan, .key = "postStartCommand", .commands = plan->on_start, .count = &plan->on_starts);
    if (cli_plan_overflow(args->description))
    {
        cli_message_put(&(CliMessageCfg){.id = "devcontainer-read.contains-more-than-plan",
                                         .out = err_msg,
                                         .names = (const char *const[]){"file"},
                                         .values = (const char *const[]){file},
                                         .count = 1u});
        return 0;
    }
    return 1;
}

int cli_devcontainer_plan(const CliDevcontainerRootCfg *args)
{
    CliDevcontainerDescription read = {NULL, NULL, 0};
    CliDevcontainerDescription *const description = &read;
    const int done = EMBED_CALL(cli_plan_read, DevcontainerReadCtx, .description = description, .root = args->root,
                                .plan = args->plan_out, .err_msg = args->err_msg);
    cli_plan_description_free(description);
    return done;
}
