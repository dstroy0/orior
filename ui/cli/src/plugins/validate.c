// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// validate.c: a file validated with a tool plugin. That is the prover found, and the file checked as a copy. Then each
// barrier that stops the check, lifted a step, and the copy checked again, as far as each barrier's ceiling
#include "../command_line/pool.h"
#include "validate_internal.h"

#include "../messages/messages.h"
#include "../text/text.h"

CliValidateWorkState *cli_validate_work_taken(void)
{
    // the work lives within one validation: a cell of the temporary tier
    CliValidateWorkState *const work = g_platform_guard->temporary_buf_alloc(sizeof(*work), g_cli_plugins_owner);
    if (work == NULL)
    {
        return NULL;
    }
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &work->json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &work->manifest,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    work->output = NULL;
    work->output_size = 0ULL;
    return work;
}

unsigned int cli_validate_key_get(const CliValidateAtCtx *args)
{
    const GuiTool *const tool = &args->work->tool;
    unsigned int key = 0u;
    while ((key < args->at) &&
           (!cellul.eq(&(CatenaFinitaCfg){
               .src = tool->barriers[key].name, .other = tool->barriers[args->at].name, .cap = CLI_POOL_BYTES})))
    {
        key += 1u;
    }
    return key;
}

unsigned int cli_validate_grown_keys(const CliValidateCtx *args)
{
    const GuiTool *const tool = &args->work->tool;
    unsigned int count = 0u;
    for (unsigned int key = 0u; key < tool->barrier_count; key += 1u)
    {
        if (!args->work->has_grown[key])
        {
            continue;
        }
        unsigned int place = count;
        while ((place > 0u) && (EMBED_CALL(cli_text_size_one.order, CliTextSizeOneCfg,
                                           .one = tool->barriers[args->keys[place - 1u]].name,
                                           .other_pointer = tool->barriers[key].name) > 0))
        {
            args->keys[place] = args->keys[place - 1u];
            place -= 1u;
        }
        args->keys[place] = key;
        count += 1u;
    }
    return count;
}

typedef struct
{
    const char *path;
    char *project;
    const CliWords *words;
    unsigned int from;
    unsigned int settings;
    double seconds;
    const int *hit;
    unsigned int hits;
    char (*names)[CLI_NAME_MAX_LEN];
    unsigned long long *values;
    const char *text;
    unsigned long long size;
    const char *program;
    const char *copy;
    const char *project_read;
    VerbaLinea *err_msg;
    VerbaLinea *report;
    CliValidateWorkState *work;
} ValidateCtx;
// the folder above `path`, nearest first, that contains one of the files that the tool's run names as the mark of a
// project. It goes into `project`, sized for CLI_PATH_MAX_LEN. 1, or 0 where none does
EMBED_INLINE int validate_project_get(const ValidateCtx *args)
{
    const char *path = args->path;
    const CliJson *const json = &args->work->json;
    const unsigned int marks = args->work->tool.project;
    char here[CLI_PATH_MAX_LEN];
    char above[CLI_PATH_MAX_LEN];
    int has = EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = path, .out = here);
    while (has)
    {
        for (unsigned int index = 0u; EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                                 .json_read = json, .array = marks, .index = index) != CLI_JSON_NONE;
             index += 1u)
        {
            char marked[CLI_PATH_MAX_LEN];
            EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = here,
                       .relative = EMBED_CALL(
                           cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                           .node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                              .json_read = json, .array = marks, .index = index),
                           .length_pointer = NULL),
                       .joined = marked);
            if (EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = marked))
            {
                memor.cpy(&(MemoriaCfg){.dst = args->project, .src = here, .bytes = CLI_PATH_MAX_LEN});
                return 1;
            }
        }
        has = EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = here, .out = above);
        memor.cpy(&(MemoriaCfg){.dst = here, .src = above, .bytes = CLI_PATH_MAX_LEN});
    }
    return 0;
}

// a check written as `{"settings", "seconds", "errors", "barriers"}`, a comma before it where it is not the first
EMBED_INLINE void validate_check_print(const ValidateCtx *args)
{
    VerbaLinea out = {args->work->checks + args->work->checks_size, CLI_VALIDATE_CHECKS_TEXT - args->work->checks_size,
                      0ULL};
    const CliProverMessages *const messages = &args->work->last;
    mmgr_line_put(&out, (args->work->checks_size > 0ULL) ? ",{\"settings\":[" : "{\"settings\":[");
    for (unsigned int at = 0u; at < args->settings; at += 1u)
    {
        mmgr_line_put(&out, (at > 0u) ? "," : "");
        EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &out,
                   .text = args->words->word_text[args->from + at],
                   .length = cellul.len(
                       &(CatenaFinitaCfg){.src = args->words->word_text[args->from + at], .cap = CLI_POOL_BYTES}));
    }
    unsigned long long errors = 0ULL;
    for (unsigned int at = 0u; at < messages->count; at += 1u)
    {
        errors += (messages->message[at].severity == 1u) ? 1ULL : 0ULL;
    }
    mmgr_line_put(&out, "],\"seconds\":");
    EMBED_CALL(cli_json_tree_out_value.json_double, CliJsonTreeOutValueCfg, .out = &out, .value_f64 = args->seconds);
    mmgr_line_put(&out, ",\"errors\":");
    mmgr_line_decimal(&out, errors, 1u);
    mmgr_line_put(&out, ",\"barriers\":[");
    const GuiTool *const tool = &args->work->tool;
    for (unsigned int at = 0u; at < args->hits; at += 1u)
    {
        // the call writes once a name that the one before it wrote
        if ((at > 0u) && (cellul.eq(&(CatenaFinitaCfg){.src = tool->barriers[args->hit[at]].name,
                                                       .other = tool->barriers[args->hit[at - 1u]].name,
                                                       .cap = CLI_POOL_BYTES})))
        {
            continue;
        }
        mmgr_line_put(&out, (at > 0u) ? "," : "");
        EMBED_CALL(
            cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &out,
            .text = tool->barriers[args->hit[at]].name,
            .length = cellul.len(&(CatenaFinitaCfg){.src = tool->barriers[args->hit[at]].name, .cap = CLI_POOL_BYTES}));
    }
    mmgr_line_put(&out, "]}");
    if (mmgr_line_ok(&out))
    {
        args->work->checks_size += out.at;
    }
}

// the limits that stop the check grown a step, each as far as its ceiling, its stops at the ceiling retained: 1 where
// any moved
EMBED_INLINE int validate_grow(const ValidateCtx *args)
{
    const GuiTool *const tool = &args->work->tool;
    int moved = 0;
    for (unsigned int at = 0u; at < args->hits; at += 1u)
    {
        const CliBarrier *const barrier = &tool->barriers[args->hit[at]];
        const unsigned int key = EMBED_CALL(cli_validate_at_internal.key_get, CliValidateAtCtx, .work = args->work,
                                            .at = (unsigned int)args->hit[at]);
        const unsigned long long now = args->work->has_grown[key] ? args->work->grown[key] : barrier->start;
        if (now >= barrier->ceiling)
        {
            args->work->stuck[key] = 1;
            args->work->stuck_at[key] = barrier->ceiling;
            continue;
        }
        const unsigned long long step = (barrier->grow > 2ULL) ? barrier->grow : 2ULL;
        // the step saturates where it would wrap, as Rust's saturating_mul does
        const unsigned long long times = (now > ~0ULL / step) ? ~0ULL : now * step;
        const unsigned long long next = (times < barrier->ceiling) ? times : barrier->ceiling;
        if (!args->work->has_grown[key] || (args->work->grown[key] != next))
        {
            args->work->grown[key] = next;
            args->work->has_grown[key] = 1;
            moved = 1;
        }
    }
    return moved;
}

// the options that the grown limits set, by their names, each limit's barrier lifted by `-D<name>=...`. A later one of
// a name takes the place of an earlier one. They go into `names` and `values`. Their count
EMBED_INLINE unsigned int validate_options(const ValidateCtx *args)
{
    const GuiTool *const tool = &args->work->tool;
    unsigned int keys[CLI_VALIDATE_BARRIERS];
    const unsigned int grown =
        EMBED_CALL(cli_validate_internal.grown_keys, CliValidateCtx, .work = args->work, .keys = keys);
    unsigned int count = 0u;
    for (unsigned int key = 0u; key < grown; key += 1u)
    {
        const char *const lift = tool->barriers[keys[key]].lift;
        if (!cellul.starts(&(CatenaFinitaCfg){.src = lift, .other = "-D", .cap = CLI_POOL_BYTES}))
        {
            continue;
        }
        char name[CLI_NAME_MAX_LEN];
        const char *const equal = cellul.chr(&(CatenaFinitaCfg){.src = lift + 2, .cap = CLI_POOL_BYTES, .byte = '='});
        const embed_word length = (equal != NULL)
                                      ? (embed_word)(equal - lift - 2)
                                      : cellul.len(&(CatenaFinitaCfg){.src = lift + 2, .cap = CLI_POOL_BYTES});
        if (length >= sizeof(name))
        {
            continue;
        }
        memor.cpy(&(MemoriaCfg){.dst = name, .src = lift + 2, .bytes = length});
        name[length] = '\0';
        unsigned int place = 0u;
        while ((place < count) && (EMBED_CALL(cli_text_size_one.order, CliTextSizeOneCfg, .one = args->names[place],
                                              .other_pointer = name) < 0))
        {
            place += 1u;
        }
        if ((place == count) ||
            (!cellul.eq(&(CatenaFinitaCfg){.src = args->names[place], .other = name, .cap = CLI_POOL_BYTES})))
        {
            memor.move_up(&(MemoriaCfg){.dst = args->names[place + 1u],
                                        .src = args->names[place],
                                        .bytes = (count - place) * sizeof(args->names[0])});
            memor.move_up(&(MemoriaCfg){.dst = &args->values[place + 1u],
                                        .src = &args->values[place],
                                        .bytes = (count - place) * sizeof(args->values[0])});
            memor.cpy(&(MemoriaCfg){.dst = args->names[place], .src = name, .bytes = length + 1u});
            count += 1u;
        }
        args->values[place] = args->work->grown[keys[key]];
    }
    return count;
}

// the checks run on a copy of the file at `copy`. Each barrier that stops one grows a step, and the call checks the
// copy again. That goes on until none stops it, none moves, or one runs out of time, or past CLI_VALIDATE_CHECKS
// checks. 1, or 0 with why given
EMBED_INLINE int validate_checks_run(const ValidateCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    const char *program = args->program;
    const char *project = args->project_read;
    VerbaLinea *err_msg = args->err_msg;
    unsigned long long values[CLI_VALIDATE_BARRIERS];
    for (unsigned int check = 0u; check < CLI_VALIDATE_CHECKS; check += 1u)
    {
        const unsigned int options = EMBED_CALL(validate_options, ValidateCtx, .work = args->work,
                                                .names = args->work->checks_names, .values = values);
        const char *names[CLI_VALIDATE_BARRIERS];
        for (unsigned int at = 0u; at < options; at += 1u)
        {
            names[at] = args->work->checks_names[at];
        }
        VerbaLinea own = {args->work->own, CLI_VALIDATE_OWN, 0ULL};
        const unsigned long long copied =
            EMBED_CALL(cli_validate_text_size_internal.copy_get, CliValidateTextSizeCtx, .work = args->work,
                       .text = text, .size = size, .names = names, .values = values, .count = options, .changed = &own);
        args->work->own_size = mmgr_line_ok(&own) ? own.at : 0ULL;
        if ((copied > CLI_VALIDATE_COPY) ||
            !EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = args->copy,
                        .bytes = args->work->copy, .size = copied))
        {
            cli_message_put(&(CliMessageCfg){.id = "validate.cannot-write",
                                             .out = err_msg,
                                             .names = (const char *const[]){"copy"},
                                             .values = (const char *const[]){args->copy},
                                             .count = 1u});
            return 0;
        }
        unsigned int from = 0u;
        unsigned int settings = 0u;
        char dir[CLI_PATH_MAX_LEN];
        double seconds = 0.0;
        if (!EMBED_CALL(cli_validate_program_internal.command_for, CliValidateProgramCtx, .work = args->work,
                        .program = program, .file = args->copy, .project = project, .words = &args->work->checks_words,
                        .from = &from, .settings = &settings, .dir = dir, .err_msg = err_msg) ||
            !EMBED_CALL(cli_validate_err_msg_internal.check, CliValidateErrMsgCtx, .work = args->work,
                        .words_read = &args->work->checks_words, .dir_read = dir, .seconds = &seconds,
                        .err_msg = err_msg))
        {
            return 0;
        }
        EMBED_CALL(cli_validate_size_internal.messages_get, CliValidateSizeCtx, .work = args->work,
                   .output = args->work->output, .size = args->work->output_size, .messages = &args->work->last);
        if (!args->work->run_result)
        {
            memor.cpy(
                &(MemoriaCfg){.dst = &args->work->first, .src = &args->work->last, .bytes = sizeof(args->work->first)});
            args->work->run_result = 1;
        }
        unsigned int hits = 0u;
        for (unsigned int at = 0u; at < args->work->last.count; at += 1u)
        {
            const CliProverMessage *const message = &args->work->last.message[at];
            const int barrier =
                (message->severity == 1u)
                    ? EMBED_CALL(cli_validate_messages_internal.barrier_get, CliValidateMessagesCtx, .work = args->work,
                                 .messages_read = &args->work->last, .message = message)
                    : -1;
            if (barrier >= 0)
            {
                args->work->checks_hit[hits] = barrier;
                hits += 1u;
            }
        }
        EMBED_CALL(validate_check_print, ValidateCtx, .work = args->work, .words = &args->work->checks_words,
                   .from = from, .settings = settings, .seconds = seconds, .hit = args->work->checks_hit, .hits = hits);
        if (args->work->late || (hits == 0u) ||
            !EMBED_CALL(validate_grow, ValidateCtx, .work = args->work, .hit = args->work->checks_hit, .hits = hits))
        {
            break;
        }
    }
    return 1;
}

// the validation with the file's text read, in the work of the call: 1, or 0 with why given
EMBED_INLINE int validate_text(const ValidateCtx *args)
{
    const char *path = args->path;
    const char *text = args->text;
    unsigned long long size = args->size;
    VerbaLinea *report = args->report;
    const GuiTool *const tool = &args->work->tool;
    CliJson *const json = &args->work->manifest;
    g_platform_guard->persistent_buf_release(json->node, mmgr_owner_of_buf(platform_pool_series(), json->node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = json, .node_json_node_pointer = NULL,
               .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    const unsigned int manifest = EMBED_CALL(cli_toolchains_json_nodes_more.manifest, CliToolchainsJsonNodesMoreCfg,
                                             .json_out = json, .nodes_more = 0u, .text_more = 0ULL);
    unsigned int chain = CLI_JSON_NONE;
    for (unsigned int index = 0u; (chain == CLI_JSON_NONE) &&
                                  (EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                              .json_read = json, .array = manifest, .index = index) != CLI_JSON_NONE);
         index += 1u)
    {
        const unsigned int one = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                            .json_read = json, .array = manifest, .index = index);
        const char *const id =
            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                          .object = one, .name = "id"),
                       .length_pointer = NULL);
        chain = ((id != NULL) &&
                 (cellul.eq(&(CatenaFinitaCfg){.src = id, .other = tool->toolchain, .cap = CLI_POOL_BYTES})))
                    ? one
                    : CLI_JSON_NONE;
    }
    if (chain == CLI_JSON_NONE)
    {
        cli_message_put(&(CliMessageCfg){.id = "validate.toolchain-manifest-no",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"toolchain"},
                                         .values = (const char *const[]){tool->toolchain},
                                         .count = 1u});
        return 0;
    }
    unsigned int count = 0u;
    char (*const folders)[CLI_PATH_MAX_LEN] = cli_toolchains_path_allocated(&count, g_cli_plugins_owner);
    EMBED_CALL(cli_toolchains_json.find, CliToolchainsJsonCfg, .json = json, .tool = chain,
               .path_callback = (const char (*)[CLI_PATH_MAX_LEN])folders, .count = count, .found = &args->work->found);
    g_platform_guard->persistent_buf_release(folders, g_cli_plugins_owner);
    if (!args->work->found.has_program)
    {
        const char *const name =
            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                          .object = chain, .name = "name"),
                       .length_pointer = NULL);
        cli_message_put(&(CliMessageCfg){.id = "validate.not-found-use-file",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"toolchain"},
                                         .values = (const char *const[]){(name != NULL) ? name : tool->toolchain},
                                         .count = 1u});
        return 0;
    }
    char project[CLI_PATH_MAX_LEN];
    const int has_project =
        EMBED_CALL(validate_project_get, ValidateCtx, .work = args->work, .path = path, .project = project);
    if (!EMBED_CALL(cli_validate_text_internal.code_get, CliValidateTextCtx, .work = args->work, .text = text,
                    .size = size))
    {
        cli_message_put(&(CliMessageCfg){.id = "validate.larger-than-impero-supports",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"path"},
                                         .values = (const char *const[]){path},
                                         .count = 1u});
        return 0;
    }
    cli_validate_words_get(args->work);
    args->work->theorem_count = 0u;
    if (tool->audited)
    {
        cli_validate_theorems_in(args->work);
    }
    const unsigned long long lines =
        EMBED_CALL(cli_text_size_byte.count, CliTextSizeByteCfg, .text = text, .size = size, .byte = '\n');
    args->work->lines = lines + (((size > 0ULL) && (text[size - 1ULL] != '\n')) ? 1ULL : 0ULL);
    char folder[CLI_PATH_MAX_LEN];
    char copy_name[CLI_PATH_MAX_LEN];
    char copy[CLI_PATH_MAX_LEN];
    // the file's name, past the last byte that the system reads between a path's parts
    const char *const base = path + EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = path,
                                               .at = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_POOL_BYTES}),
                                               .set = g_cli_system_facts.path_separators);
    const char *const dot =
        EMBED_CALL(cli_text_byte.last, CliTextByteCfg, .text = base,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = base, .cap = CLI_POOL_BYTES}), .byte = '.');
    const embed_word stem = ((dot != NULL) && (dot > base))
                                ? (embed_word)(dot - base)
                                : cellul.len(&(CatenaFinitaCfg){.src = base, .cap = CLI_POOL_BYTES});
    VerbaLinea copy_line = {copy_name, sizeof(copy_name), 0ULL};
    mmgr_line_ch(&copy_line, '.');
    mmgr_line_put_n(&copy_line, base, stem);
    mmgr_line_put(&copy_line, ".validate.");
    mmgr_line_decimal(&copy_line, cli_process_own(), 1u);
    mmgr_line_put(&copy_line, ".lean");
    mmgr_line_finish(&copy_line);
    if (EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = path, .out = folder))
    {
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = folder, .relative = copy_name, .joined = copy);
    }
    else
    {
        memor.cpy(&(MemoriaCfg){.dst = copy, .src = copy_name, .bytes = sizeof(copy)});
    }
    const int run_result = EMBED_CALL(validate_checks_run, ValidateCtx, .work = args->work, .text = text, .size = size,
                                      .program = args->work->found.program, .copy = copy,
                                      .project_read = has_project ? project : NULL, .err_msg = args->err_msg);
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = copy);
    if (!run_result)
    {
        return 0;
    }
    EMBED_CALL(cli_validate_project_internal.report, CliValidateProjectCtx, .work = args->work, .path = path,
               .project = has_project ? project : NULL, .report = report);
    return 1;
}

int cli_on_validate(const CliValidatePathCfg *args)
{
    CliValidateWorkState *const work = cli_validate_work_taken();
    if (work == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("validate.not-enough-memory-validate"));
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = work->has_grown, .val = 0, .bytes = sizeof(work->has_grown)});
    memor.set(&(MemoriaCfg){.dst = work->stuck, .val = 0, .bytes = sizeof(work->stuck)});
    memor.set(&(MemoriaCfg){.dst = work->lifted, .val = 0, .bytes = sizeof(work->lifted)});
    work->checks_size = 0ULL;
    work->own_size = 0ULL;
    work->finding_count = 0u;
    work->finding_used = 0ULL;
    work->first.count = 0u;
    work->last.count = 0u;
    work->run_result = 0;
    work->late = 0;
    int validated = 0;
    if (!EMBED_CALL(cli_validate_id_internal.tool_read, CliValidateIdCtx, .work = work, .id = args->id_read))
    {
        cli_message_put(&(CliMessageCfg){.id = "validate.no-tool-plugin",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"id_read"},
                                         .values = (const char *const[]){args->id_read},
                                         .count = 1u});
    }
    else
    {
        unsigned long long size = 0ULL;
        const unsigned char *const bytes = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = args->path,
                                                      .size_pointer = &size, .owner = g_cli_plugins_owner);
        if ((bytes == NULL) ||
            !EMBED_CALL(cli_json_tree_size.utf8_valid, CliJsonTreeSizeCfg, .bytes = (const char *)bytes, .size = size))
        {
            cli_message_put(&(CliMessageCfg){.id = "pages.cannot-read",
                                             .out = args->err_msg,
                                             .names = (const char *const[]){"path"},
                                             .values = (const char *const[]){args->path},
                                             .count = 1u});
        }
        else
        {
            validated =
                EMBED_CALL(validate_text, ValidateCtx, .work = work, .path = args->path, .text = (const char *)bytes,
                           .size = size, .report = args->report, .err_msg = args->err_msg);
        }
        g_platform_guard->persistent_buf_release((void *)(embed_word)bytes, g_cli_plugins_owner);
    }
    g_platform_guard->persistent_buf_release(work->json.node,
                                             mmgr_owner_of_buf(platform_pool_series(), work->json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&work->json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    g_platform_guard->persistent_buf_release(work->manifest.node,
                                             mmgr_owner_of_buf(platform_pool_series(), work->manifest.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&work->manifest),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    g_platform_guard->persistent_buf_release(work->output, g_cli_plugins_owner);
    g_platform_guard->persistent_buf_release(work, g_cli_plugins_owner);
    return validated;
}
