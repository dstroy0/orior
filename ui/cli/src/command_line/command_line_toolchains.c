// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// command_line_toolchains.c: `imp file toolchains`. With no words, it lists every toolchain as impero finds it, a group
// at a time, with its version where it reports one. It also says whether impero itself is on the PATH.
//
// The word `install` opens a tool's install page, or runs in this terminal the line that its makers give to install it.
// The word `add-path` puts on the reader's PATH the folder that has its program, or orior's own. The word `use` has imp
// run a tool from a folder, and `forget` drops that folder. The word `where` prints the path of a tool's program alone,
// for a script to run it. The words `add` and `add-group` add a toolchain or a group of the reader's, and `remove` and
// `remove-group` take one out again
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/runner/runner.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/program/command_line/command_line_internal.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

// the max bytes of a line of the listing or a tool's setup line, and of the toolchains found as JSON
#define CLI_TOOLCHAINS_LINE (PATH_MAX_LEN * 4u)
#define CLI_TOOLCHAINS_FOUND (1u << 20u)

typedef struct
{
    const VerbaLinea *line;
    unsigned int tool;
    const char *name;
    unsigned long long pixel_width;
    int done;
    const VerbaLinea *out;
    const VerbaLinea *err_msg;
    const char *id;
    VerbaLinea *out_out;
    VerbaLinea *err_msg_out;
    // the found toolchains, read as a tree while the call lists them
    const Json *json;
} CommandLineToolchainsCtx;
// a line put out; an empty line where it did not fit
EMBED_INLINE void toolchains_line_out(const CommandLineToolchainsCtx *args)
{
    EMBED_CALL(command_line_text_size_internal.out_line, CommandLineTextSizeCtx, .text = args->line->out,
               .size = mmgr_line_ok(args->line) ? args->line->at : 0ULL);
}

// What the listing is writing: the toolchains found, the widest id among them, and the tree that holds them
typedef struct
{
    unsigned int found;
    unsigned long long pixel_width;
    const Json *json;
} CliToolchainsListing;

// a string member of a toolchain found, EMBED_NULL where it has none
EMBED_INLINE const char *toolchains_text(const CommandLineToolchainsCtx *args)
{
    const char *name = args->name;
    return EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                      .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                         .object = args->tool, .name = name),
                      .length_pointer = EMBED_NULL);
}

// a toolchain written: its id, its state as the reader reads it, and its version and program, else its install page
EMBED_INLINE void toolchains_print(const CommandLineToolchainsCtx *args)
{
    static const char *const s_states[4][2] = {{"env", "command-line-toolchains.state-named"},
                                               {"chosen", "command-line-toolchains.state-chosen"},
                                               {"path", "command-line-toolchains.state-on-path"},
                                               {"found", "command-line-toolchains.state-not-on-path"}};
    const char *const state =
        EMBED_CALL(toolchains_text, CommandLineToolchainsCtx, .json = args->json, .tool = args->tool, .name = "state");
    const char *displayed = command_line_message("command-line-toolchains.state-missing");
    for (unsigned int at = 0u; (at < 4u) && (state != EMBED_NULL); at += 1u)
    {
        displayed = (cellul.eq(&(CatenaFinitaCfg){.src = state, .other = s_states[at][0], .cap = POOL_BYTES}))
                        ? command_line_message(s_states[at][1])
                        : displayed;
    }
    const char *const id =
        EMBED_CALL(toolchains_text, CommandLineToolchainsCtx, .json = args->json, .tool = args->tool, .name = "id");
    const char *const program = EMBED_CALL(toolchains_text, CommandLineToolchainsCtx, .json = args->json,
                                           .tool = args->tool, .name = "program");
    const char *const version = EMBED_CALL(toolchains_text, CommandLineToolchainsCtx, .json = args->json,
                                           .tool = args->tool, .name = "version");
    const char *const install = EMBED_CALL(toolchains_text, CommandLineToolchainsCtx, .json = args->json,
                                           .tool = args->tool, .name = "install");
    char text[CLI_TOOLCHAINS_LINE];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    const char *const named = (id != EMBED_NULL) ? id : "";
    mmgr_line_put(&line, "  ");
    mmgr_line_put(&line, named);
    for (unsigned long long characters =
             EMBED_CALL(text_size_byte.characters, TextSizeByteCfg, .text = named,
                        .size = cellul.len(&(CatenaFinitaCfg){.src = named, .cap = POOL_BYTES}));
         characters < args->pixel_width; characters += 1ULL)
    {
        mmgr_line_ch(&line, ' ');
    }
    mmgr_line_put(&line, "  ");
    mmgr_line_put(&line, displayed);
    for (unsigned long long characters = cellul.len(&(CatenaFinitaCfg){.src = displayed, .cap = POOL_BYTES});
         characters < 11ULL; characters += 1ULL)
    {
        mmgr_line_ch(&line, ' ');
    }
    mmgr_line_put(&line, "  ");
    if ((program != EMBED_NULL) && (version != EMBED_NULL))
    {
        mmgr_line_put(&line, version);
        mmgr_line_put(&line, "  ");
        mmgr_line_put(&line, program);
    }
    else if (program != EMBED_NULL)
    {
        mmgr_line_put(&line, program);
    }
    else if (install != EMBED_NULL)
    {
        mmgr_line_put(&line, "install: ");
        mmgr_line_put(&line, install);
    }
    EMBED_CALL(toolchains_line_out, CommandLineToolchainsCtx, .line = &line);
}

// a group written, and each toolchain found in it
static void toolchains_group(const EachGroupCfg *args)
{
    const CliToolchainsListing *const list_entries = args->context;
    char text[CLI_TOOLCHAINS_LINE];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_ch(&line, '\n');
    mmgr_line_put(&line, args->group);
    EMBED_CALL(toolchains_line_out, CommandLineToolchainsCtx, .line = &line);
    int any = 0;
    for (unsigned int tool = list_entries->json->node[list_entries->found].first; tool != JSON_NONE;
         tool = list_entries->json->node[tool].next)
    {
        const char *const tool_group = EMBED_CALL(toolchains_text, CommandLineToolchainsCtx, .json = list_entries->json,
                                                  .tool = tool, .name = "group");
        if ((tool_group != EMBED_NULL) &&
            (cellul.eq(&(CatenaFinitaCfg){.src = tool_group, .other = args->group, .cap = POOL_BYTES})))
        {
            EMBED_CALL(toolchains_print, CommandLineToolchainsCtx, .json = list_entries->json, .tool = tool,
                       .pixel_width = list_entries->pixel_width);
            any = 1;
        }
    }
    if (!any)
    {
        EMBED_CALL(command_line_internal.out, CommandLineCommandLineCtx,
                   .text = command_line_message("command-line-toolchains.none-yet"));
    }
}

// every toolchain as impero finds it, a group at a time, and whether impero is on the PATH
static int toolchains_list(void)
{
    PlatformText found;
    platform_text_begun(&found, CLI_TOOLCHAINS_FOUND, platform_place_g_toolchains_words_owner, PLATFORM_TIER_TEMPORARY);
    EMBED_CALL(toolchains_versions.check, ToolchainsVersionsCfg, .versions = 1, .seen = EMBED_NULL,
               .context_read = EMBED_NULL, .out = &found.line);
    const unsigned long long found_size = (mmgr_line_finish(&found.line) != 0ULL) ? platform_text_size(&found) : 0ULL;
    const char *const found_text = found.cell;
    // the tree that holds the found toolchains, for this listing alone
    Json json;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    char why[512];
    VerbaLinea unread = {why, EMBED_SIZEOF(why), 0ULL};
    CliToolchainsListing list_entries = {
        (found_size != 0ULL) ? EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg,
                                          .json = &json, .text = found_text, .size = found_size, .nodes_more = 0u,
                                          .text_more = 0ULL, .err_msg = &unread, .owner = g_toolchains_words_owner)
                             : JSON_NONE,
        0ULL, &json};
    platform_text_ended(&found);
    if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json, .node = list_entries.found,
                   .type = CFG_JSON_ARRAY))
    {
        for (unsigned int tool = json.node[list_entries.found].first; tool != JSON_NONE; tool = json.node[tool].next)
        {
            const char *const id =
                EMBED_CALL(toolchains_text, CommandLineToolchainsCtx, .json = &json, .tool = tool, .name = "id");
            const unsigned long long size =
                (id != EMBED_NULL) ? cellul.len(&(CatenaFinitaCfg){.src = id, .cap = POOL_BYTES}) : 0ULL;
            list_entries.pixel_width = (size > list_entries.pixel_width) ? size : list_entries.pixel_width;
        }
        EMBED_CALL(toolchains_each.groups, ToolchainsEachCfg, .each = toolchains_group, .context = &list_entries);
    }
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    char folder[PATH_MAX_LEN];
    int on_path = 0;
    char err_buf[1024];
    VerbaLinea err_msg = {err_buf, EMBED_SIZEOF(err_buf), 0ULL};
    if (!EMBED_CALL(toolchains_err_msg_folder_on_path.own, ToolchainsErrMsgFolderOnPathCfg, .folder = folder,
                    .on_path = &on_path, .err_msg = &err_msg))
    {
        EMBED_CALL(command_line_text_size_internal.err_line, CommandLineTextSizeCtx, .text = err_buf,
                   .size = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
        return 0;
    }
    char text[CLI_TOOLCHAINS_LINE];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_ch(&line, '\n');
    command_line_message_put(&(MessageCfg){.id = on_path ? "command-line-toolchains.imp-on-path"
                                                         : "command-line-toolchains.impero-not-on-path",
                                           .out = &line,
                                           .names = (const char *const[]){"folder"},
                                           .values = (const char *const[]){folder},
                                           .count = 1u});
    EMBED_CALL(toolchains_line_out, CommandLineToolchainsCtx, .line = &line);
    return 0;
}

// what a toolchain command did written, 0; or why it did not, NO_CODE
EMBED_INLINE int toolchains_finish(const CommandLineToolchainsCtx *args)
{
    if (args->done)
    {
        EMBED_CALL(command_line_text_size_internal.out_line, CommandLineTextSizeCtx, .text = args->out->out,
                   .size = mmgr_line_ok(args->out) ? args->out->at : 0ULL);
        return 0;
    }
    EMBED_CALL(command_line_text_size_internal.err_line, CommandLineTextSizeCtx, .text = args->err_msg->out,
               .size = mmgr_line_ok(args->err_msg) ? args->err_msg->at : 0ULL);
    return NO_CODE;
}

// tool `id` installed: by the line its makers give, run in bash in this terminal, or its install page opened
EMBED_INLINE int toolchains_install(const CommandLineToolchainsCtx *args)
{
    const char *id = args->id;
    VerbaLinea *out = args->out_out;
    VerbaLinea *err_msg = args->err_msg_out;
    char setup_line[CLI_TOOLCHAINS_LINE];
    VerbaLinea setup = {setup_line, EMBED_SIZEOF(setup_line), 0ULL};
    const int has_setup = EMBED_CALL(toolchains_id_err_msg.setup_line, ToolchainsIdErrMsgCfg, .id = id, .out = &setup,
                                     .err_msg = err_msg);
    if (!has_setup || (mmgr_line_finish(&setup) == 0u))
    {
        err_msg->at = 0ULL;
        char url_text[PATH_MAX_LEN * 4u];
        VerbaLinea url = {url_text, EMBED_SIZEOF(url_text), 0ULL};
        const int opened = EMBED_CALL(toolchains_id_err_msg.open_install, ToolchainsIdErrMsgCfg, .id = id, .out = &url,
                                      .err_msg = err_msg);
        if (opened)
        {
            mmgr_line_put(out, "opened ");
            mmgr_line_put_n(out, url_text, mmgr_line_ok(&url) ? url.at : 0ULL);
        }
        return EMBED_CALL(toolchains_finish, CommandLineToolchainsCtx, .done = opened, .out = out, .err_msg = err_msg);
    }
    char bash[PATH_MAX_LEN];
    // the PATH a setup runs with, as long as the system lets an environment's value be
    char *const path = EMBED_CALL(runner_name.bash, RunnerNameCfg, .path = bash, .err_msg = err_msg)
                           ? g_platform_guard->temporary_buf_alloc(PATH_TEXT, g_toolchains_words_owner)
                           : EMBED_NULL;
    if (path == EMBED_NULL)
    {
        return EMBED_CALL(toolchains_finish, CommandLineToolchainsCtx, .done = 0, .out = out, .err_msg = err_msg);
    }
    char displayed_text[CLI_TOOLCHAINS_LINE + 2u];
    VerbaLinea displayed = {displayed_text, EMBED_SIZEOF(displayed_text), 0ULL};
    mmgr_line_put(&displayed, "$ ");
    mmgr_line_put(&displayed, setup_line);
    // The setup line holds at most CLI_TOOLCHAINS_LINE - 1 bytes, since its finish answered other than 0. With "$ "
    // before it, it fits the CLI_TOOLCHAINS_LINE + 2 bytes of the displayed line, and so that line is always whole
    EMBED_CALL(command_line_text_size_internal.err_line, // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
               CommandLineTextSizeCtx, .text = displayed_text, .size = mmgr_line_ok(&displayed) ? displayed.at : 0ULL);
    EMBED_CALL(toolchains_count_path.run_path, ToolchainsCountPathCfg, .path = path, .size = PATH_TEXT);
    const PlatformSetting setting = {"PATH", path};
    const char *const words[4] = {bash, "-c", setup_line, EMBED_NULL};
    long long code = 0LL;
    const int spawned = EMBED_CALL(words_err_msg_settings_internal.spawn_share, WordsErrMsgSettingsCtx, .words = words,
                                   .settings = &setting, .count = 1u, .code = &code, .err_msg = err_msg);
    g_platform_guard->buf_release(path, g_toolchains_words_owner);
    if (!spawned)
    {
        return EMBED_CALL(toolchains_finish, CommandLineToolchainsCtx, .done = 0, .out = out, .err_msg = err_msg);
    }
    return (code >= 0LL) ? (int)code : NO_CODE;
}

int command_line_toolchains_words(const CommandLineWordsCountCtx *args)
{
    char out_text[PATH_MAX_LEN * 4u];
    char err_buf[PATH_MAX_LEN * 4u];
    VerbaLinea out = {out_text, EMBED_SIZEOF(out_text), 0ULL};
    VerbaLinea err_msg = {err_buf, EMBED_SIZEOF(err_buf), 0ULL};
    const char *const first = (args->count > 0u) ? args->words[0] : EMBED_NULL;
    const char *const second = (args->count > 1u) ? args->words[1] : EMBED_NULL;
    if ((first != EMBED_NULL) && (cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "add", .cap = POOL_BYTES})))
    {
        return EMBED_CALL(toolchains_finish, CommandLineToolchainsCtx,
                          .done = EMBED_CALL(command_line_out_err_msg_internal.toolchain_add, CommandLineOutErrMsgCtx,
                                             .words = args->words + 1, .count = args->count - 1u, .out = &out,
                                             .err_msg = &err_msg),
                          .out = &out, .err_msg = &err_msg);
    }
    if ((first == EMBED_NULL) ||
        ((cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "check", .cap = POOL_BYTES})) && (second == EMBED_NULL)))
    {
        return toolchains_list();
    }
    char folder[PATH_MAX_LEN] = "";
    if ((args->count == 2u) && (cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "add-group", .cap = POOL_BYTES})))
    {
        command_line_message_put(&(MessageCfg){.id = "command-line-toolchains.added-group",
                                               .out = &out,
                                               .names = (const char *const[]){"second"},
                                               .values = (const char *const[]){second},
                                               .count = 1u});
        return EMBED_CALL(toolchains_finish, CommandLineToolchainsCtx,
                          .done = EMBED_CALL(toolchains_err_msg_name.add_group, ToolchainsErrMsgNameCfg, .name = second,
                                             .err_msg = &err_msg),
                          .out = &out, .err_msg = &err_msg);
    }
    if ((args->count == 2u) && (cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "remove", .cap = POOL_BYTES})))
    {
        command_line_message_put(&(MessageCfg){.id = "command-line-toolchains.took-out",
                                               .out = &out,
                                               .names = (const char *const[]){"second"},
                                               .values = (const char *const[]){second},
                                               .count = 1u});
        return EMBED_CALL(
            toolchains_finish, CommandLineToolchainsCtx,
            .done = EMBED_CALL(toolchains_id_err_msg.remove, ToolchainsIdErrMsgCfg, .id = second, .err_msg = &err_msg),
            .out = &out, .err_msg = &err_msg);
    }
    if ((args->count == 2u) &&
        (cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "remove-group", .cap = POOL_BYTES})))
    {
        command_line_message_put(&(MessageCfg){.id = "command-line-toolchains.took-out-group",
                                               .out = &out,
                                               .names = (const char *const[]){"second"},
                                               .values = (const char *const[]){second},
                                               .count = 1u});
        return EMBED_CALL(toolchains_finish, CommandLineToolchainsCtx,
                          .done = EMBED_CALL(toolchains_err_msg_name.remove_group, ToolchainsErrMsgNameCfg,
                                             .name = second, .err_msg = &err_msg),
                          .out = &out, .err_msg = &err_msg);
    }
    if ((args->count == 2u) && (cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "install", .cap = POOL_BYTES})))
    {
        return EMBED_CALL(toolchains_install, CommandLineToolchainsCtx, .id = second, .out_out = &out,
                          .err_msg_out = &err_msg);
    }
    if ((args->count == 2u) && (cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "add-path", .cap = POOL_BYTES})))
    {
        const int added = EMBED_CALL(toolchains_err_msg_folder.add_to_path, ToolchainsErrMsgFolderCfg, .what = second,
                                     .folder = folder, .err_msg = &err_msg);
        command_line_message_put(&(MessageCfg){.id = "command-line-toolchains.your-path-every-terminal",
                                               .out = &out,
                                               .names = (const char *const[]){"folder"},
                                               .values = (const char *const[]){folder},
                                               .count = 1u});
        return EMBED_CALL(toolchains_finish, CommandLineToolchainsCtx, .done = added, .out = &out, .err_msg = &err_msg);
    }
    if ((args->count == 3u) && (cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "use", .cap = POOL_BYTES})))
    {
        char program[PATH_MAX_LEN] = "";
        const int chosen = EMBED_CALL(toolchains_id.choose, ToolchainsIdCfg, .id = second,
                                      .folder_read = args->words[2], .program = program, .err_msg = &err_msg);
        command_line_message_put(&(MessageCfg){.id = "command-line-toolchains.impero-runs",
                                               .out = &out,
                                               .names = (const char *const[]){"program"},
                                               .values = (const char *const[]){program},
                                               .count = 1u});
        return EMBED_CALL(toolchains_finish, CommandLineToolchainsCtx, .done = chosen, .out = &out,
                          .err_msg = &err_msg);
    }
    if (((args->count == 2u) || (args->count == 3u)) &&
        (cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "where", .cap = POOL_BYTES})))
    {
        // the path alone on its line, for a script to read
        return EMBED_CALL(toolchains_finish, CommandLineToolchainsCtx,
                          .done = EMBED_CALL(toolchains_id_program.where, ToolchainsIdProgramCfg, .id = second,
                                             .program = (args->count == 3u) ? args->words[2] : EMBED_NULL, .out = &out,
                                             .err_msg = &err_msg),
                          .out = &out, .err_msg = &err_msg);
    }
    if ((args->count == 2u) && (cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "forget", .cap = POOL_BYTES})))
    {
        command_line_message_put(&(MessageCfg){.id = "command-line-toolchains.impero-looks-path-again",
                                               .out = &out,
                                               .names = (const char *const[]){"second"},
                                               .values = (const char *const[]){second},
                                               .count = 1u});
        return EMBED_CALL(
            toolchains_finish, CommandLineToolchainsCtx,
            .done = EMBED_CALL(toolchains_id_err_msg.forget, ToolchainsIdErrMsgCfg, .id = second, .err_msg = &err_msg),
            .out = &out, .err_msg = &err_msg);
    }
    EMBED_CALL(command_line_internal.err, CommandLineCommandLineCtx,
               .text = command_line_message("command-line-toolchains.usage"));
    return WRONG;
}
