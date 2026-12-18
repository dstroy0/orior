// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// command_line_files.c: `imp run run-file`, a file run with its language's toolchain, in bash at the tree's top folder.
// It runs attached to this terminal, and exits with its code. Then `imp run validate`: each file validated with the
// tool plugin for its language, with what it found and its verdict printed, or the whole report as JSON. Last,
// `imp edit format`: each file formatted in place with its language's formatter. With --check, it names each that would
// change
#include "../code/git.h"
#include "../../../../includes/messages/messages.h"
#include "../plugins/validate.h"
#include "../runs/run_file.h"
#include "../../../../includes/runner/runner.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "../../../../includes/text/text.h"
#include "../toolchains/format.h"
#include "../../../../includes/toolchains/toolchains.h"
#include "../../../../includes/command_line/command_line_internal.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/command_line/cli_internal_calls.h"

// A command's work state, a cell taken as the command starts and given back as it ends. That is the tree that the call
// reads a text into, a printed line, a read file, and what the call makes of it
typedef struct
{
    CliJsonNode node[1u << 16u];
    char tree_text[1u << 24u];
    CfgJsonToken token[1u << 16u];
    CliJson json;
    char line[1u << 16u];
    char read[1u << 24u];
    char made[1u << 24u];
} CliFilesWorkState;

// the command's work state taken: its cell, or NULL reported on the errors
static CliFilesWorkState *files_work_state_take(void)
{
    CliFilesWorkState *const work_state =
        g_platform_guard->temporary_buf_alloc(sizeof(*work_state), g_cli_command_line_owner);
    if (work_state == NULL)
    {
        EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx,
                   .text = cli_message("command-line-files.not-enough-memory-file"));
    }
    return work_state;
}

typedef struct
{
    const char *text;
    unsigned long long size;
    const char *message;
    const char *one;
    const char *three;
    const char *word_text;
    char *full;
    const char *named;
    const char *const *words;
    unsigned int count;
    VerbaLinea *out;
    unsigned int node;
    const char *name;
    const char *between;
    const char *file;
    unsigned int report;
    const char *flag;
    int *flagged;
    int check;
    CliFilesWorkState *work_state;
} CommandLineFilesCtx;
// `text` read as JSON into the tree: its node, or CLI_JSON_NONE
EMBED_INLINE unsigned int files_tree(const CommandLineFilesCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &args->work_state->json,
               .node_json_node_pointer = args->work_state->node,
               .nodes_max = sizeof(args->work_state->node) / sizeof(args->work_state->node[0]),
               .text_out = args->work_state->tree_text, .text_max = sizeof(args->work_state->tree_text));
    char why[256];
    VerbaLinea ignored = {why, sizeof(why), 0ULL};
    return EMBED_CALL(cli_json_tree_text_size_tokens.json_read, CliJsonTreeTextSizeTokensCfg,
                      .json = &args->work_state->json, .text = text, .size = size, .tokens = args->work_state->token,
                      .tokens_max = sizeof(args->work_state->token) / sizeof(args->work_state->token[0]),
                      .err_msg = &ignored);
}

// a line of the errors: the message `message`, with the file `one` and the reason `three` in their places
EMBED_INLINE void files_err(const CommandLineFilesCtx *args)
{
    VerbaLinea line = {args->work_state->line, sizeof(args->work_state->line), 0ULL};
    cli_message_put(
        &(CliMessageCfg){.id = args->message,
                         .out = &line,
                         .names = (const char *const[]){"file", "why"},
                         .values = (const char *const[]){args->one, (args->three != NULL) ? args->three : ""},
                         .count = 2u});
    EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx, .text = args->work_state->line,
               .size = mmgr_line_ok(&line) ? line.at : 0ULL);
}

// a word naming a file made a full path into `full`, the word as it is where it cannot be
EMBED_INLINE void files_full(const CommandLineFilesCtx *args)
{
    char *full = args->full;
    if (!EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = args->word_text, .full = full,
                    .capacity = CLI_PATH_MAX_LEN))
    {
        const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->word_text, .cap = CLI_POOL_BYTES});
        const unsigned long long copied_len = (size < CLI_PATH_MAX_LEN) ? size : CLI_PATH_MAX_LEN - 1ULL;
        memor.cpy(&(MemoriaCfg){.dst = full, .src = args->word_text, .bytes = copied_len});
        full[copied_len] = '\0';
    }
}

// What one call of files_run_words works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    char path[CLI_PATH_TEXT];
} CliFilesRunWordsCell;

// files_run_words, working in `cell`
EMBED_INLINE int files_run_words_with(const CommandLineFilesCtx *args, CliFilesRunWordsCell *cell)
{
    const char *named = args->named;
    const char *const *words = args->words;
    unsigned int count = args->count;
    if (count != 1u)
    {
        EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx,
                   .text = cli_message("command-line-files.run-file-needs-one"));
        return CLI_WRONG;
    }
    char root_text[CLI_PATH_MAX_LEN];
    char err_buf[4096];
    VerbaLinea err_msg = {err_buf, sizeof(err_buf), 0ULL};
    if (!EMBED_CALL(cli_command_line_named.tree, CliCommandLineNamedCfg, .named = named, .root = root_text,
                    .err_msg = &err_msg))
    {
        EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx, .text = err_buf,
                   .size = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
        return CLI_NO_CODE;
    }
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(files_full, CommandLineFilesCtx, .work_state = args->work_state, .word_text = words[0], .full = path);
    char language[CLI_NAME_MAX_LEN];
    if (!EMBED_CALL(cli_format_table.language_get, CliFormatCfg, .path = path, .id = language))
    {
        EMBED_CALL(files_err, CommandLineFilesCtx, .work_state = args->work_state,
                   .message = "command-line-files.no-runner", .one = words[0]);
        return CLI_NO_CODE;
    }
    VerbaLinea run = {args->work_state->read, sizeof(args->work_state->read), 0ULL};
    if (!EMBED_CALL(cli_run_file.line, CliRunFileCfg, .root = root_text, .path = path, .language = language,
                    .out = &run, .err_msg = &err_msg))
    {
        EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx, .text = err_buf,
                   .size = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
        return CLI_NO_CODE;
    }
    const unsigned int tree = EMBED_CALL(files_tree, CommandLineFilesCtx, .work_state = args->work_state,
                                         .text = args->work_state->read, .size = mmgr_line_ok(&run) ? run.at : 0ULL);
    const char *const line = EMBED_CALL(
        cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &args->work_state->json,
        .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &args->work_state->json,
                           .object = tree, .name = "line"),
        .length_pointer = NULL);
    char bash[CLI_PATH_MAX_LEN];
    if ((line == NULL) || !EMBED_CALL(cli_runner_name.bash, CliRunnerNameCfg, .path = bash, .err_msg = &err_msg))
    {
        EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx, .text = err_buf,
                   .size = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
        return CLI_NO_CODE;
    }
    EMBED_CALL(files_err, CommandLineFilesCtx, .work_state = args->work_state,
               .message = "command-line-files.command-shown", .one = line);
    EMBED_CALL(cli_toolchains_count_path.run_path, CliToolchainsCountPathCfg, .path = cell->path,
               .size = sizeof(cell->path));
    const PlatformSetting setting = {"PATH", cell->path};
    const char *const command[4] = {bash, "-c", line, NULL};
    long long run_result = 0LL;
    err_msg.at = 0ULL;
    int code = CLI_NO_CODE;
    if (!EMBED_CALL(cli_words_err_msg_settings_internal.spawn_share, CliWordsErrMsgSettingsCtx, .words = command,
                    .settings = &setting, .count = 1u, .code = &run_result, .err_msg = &err_msg))
    {
        EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx, .text = err_buf,
                   .size = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
    }
    else if (run_result >= 0LL)
    {
        // an exit code is the system's int
        code = (int)run_result;
    }
    return code;
}

EMBED_INLINE int files_run_words(const CommandLineFilesCtx *args)
{
    CliFilesRunWordsCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_cli_command_line_owner);
    if (cell == NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    const int done = files_run_words_with(args, cell);
    g_platform_guard->buf_release(cell, g_cli_command_line_owner);
    return done;
}

// the first item of the array member of `node` named `name`, or CLI_JSON_NONE where it has none
EMBED_INLINE unsigned int files_first(const CommandLineFilesCtx *args)
{
    const unsigned int array =
        EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &args->work_state->json,
                   .object = args->node, .name = args->name);
    return EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &args->work_state->json,
                      .node = array, .type = CFG_JSON_ARRAY)
               ? args->work_state->json.node[array].first
               : CLI_JSON_NONE;
}

// the strings of an array member joined by `between`
EMBED_INLINE void files_join(const CommandLineFilesCtx *args)
{
    const unsigned int first = EMBED_CALL(files_first, CommandLineFilesCtx, .work_state = args->work_state,
                                          .node = args->node, .name = args->name);
    for (unsigned int item = first; item != CLI_JSON_NONE; item = args->work_state->json.node[item].next)
    {
        const char *const text = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                            .json_read = &args->work_state->json, .node = item, .length_pointer = NULL);
        mmgr_line_put(args->out, (item != first) ? args->between : "");
        mmgr_line_put(args->out, (text != NULL) ? text : "");
    }
}

// a number member, as written, read; 0 where it has none
EMBED_INLINE double files_number(const CommandLineFilesCtx *args)
{
    unsigned int node = args->node;
    const char *name = args->name;
    const unsigned int number = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                           .json_read = &args->work_state->json, .object = node, .name = name);
    if (!EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &args->work_state->json,
                    .node = number, .type = CFG_JSON_NUMBER))
    {
        return 0.0;
    }
    char text[64];
    const unsigned long long length = args->work_state->json.node[number].length;
    const unsigned long long copied_len = (length < sizeof(text)) ? length : sizeof(text) - 1u;
    memor.cpy(&(MemoriaCfg){.dst = text,
                            .src = args->work_state->json.text + args->work_state->json.node[number].text,
                            .bytes = copied_len});
    text[copied_len] = '\0';
    return cellul.to_double(&(TransfiguroCfg){.src = text});
}

// `value` as a whole number, its fraction dropped. A report may write any number, and C leaves undefined a conversion
// outside an unsigned long long's range. Thus a value below 0, or one that is not a number, gives 0. One of 2^64 or
// more gives the greatest whole number
static unsigned long long files_whole(double value)
{
    if (!(value >= 0.0))
    {
        return 0ULL;
    }
    return (value >= 18446744073709551616.0) ? ~0ULL : (unsigned long long)value;
}

// the text member of `node` named `name`, or NULL where it has none
EMBED_INLINE const char *files_member_text(const CommandLineFilesCtx *args)
{
    return EMBED_CALL(
        cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &args->work_state->json,
        .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &args->work_state->json,
                           .object = args->node, .name = args->name),
        .length_pointer = NULL);
}

// the work state's line printed on the output
EMBED_INLINE void files_line_print(const CommandLineFilesCtx *args)
{
    EMBED_CALL(cli_command_line_text_size_internal.out_line, CliCommandLineTextSizeCtx, .text = args->work_state->line,
               .size = mmgr_line_ok(args->out) ? args->out->at : 0ULL);
}

// a check of a report printed: its settings, "as it is" where it gives none, and its seconds to a tenth. Also its count
// of errors, and the barriers that stopped it, where any did
EMBED_INLINE void files_check_print(const CommandLineFilesCtx *args)
{
    const unsigned int check = args->node;
    char settings[CLI_ERR_MSG_MAX_LEN];
    char barriers[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea settings_line = {settings, sizeof(settings), 0ULL};
    VerbaLinea barriers_line = {barriers, sizeof(barriers), 0ULL};
    if (EMBED_CALL(files_first, CommandLineFilesCtx, .work_state = args->work_state, .node = check,
                   .name = "settings") == CLI_JSON_NONE)
    {
        mmgr_line_put(&settings_line, cli_message("command-line-files.message"));
    }
    EMBED_CALL(files_join, CommandLineFilesCtx, .work_state = args->work_state, .out = &settings_line, .node = check,
               .name = "settings", .between = " ");
    (void)mmgr_line_finish(&settings_line);
    const double seconds =
        EMBED_CALL(files_number, CommandLineFilesCtx, .work_state = args->work_state, .node = check, .name = "seconds");
    // the seconds to a tenth, rounded
    const unsigned long long tenths = files_whole(seconds * 10.0 + 0.5);
    const double errors =
        EMBED_CALL(files_number, CommandLineFilesCtx, .work_state = args->work_state, .node = check, .name = "errors");
    const int stopped = EMBED_CALL(files_first, CommandLineFilesCtx, .work_state = args->work_state, .node = check,
                                   .name = "barriers") != CLI_JSON_NONE;
    if (stopped)
    {
        EMBED_CALL(files_join, CommandLineFilesCtx, .work_state = args->work_state, .out = &barriers_line,
                   .node = check, .name = "barriers", .between = ", ");
    }
    (void)mmgr_line_finish(&barriers_line);
    const char *const one_error =
        stopped ? "command-line-files.checked-error-stopped" : "command-line-files.checked-error";
    const char *const errors_id =
        stopped ? "command-line-files.checked-errors-stopped" : "command-line-files.checked-errors";
    VerbaLinea line = {args->work_state->line, sizeof(args->work_state->line), 0ULL};
    // a count of errors is a whole number
    cli_message_put(
        &(CliMessageCfg){.id = (errors == 1.0) ? one_error : errors_id,
                         .out = &line,
                         .names = (const char *const[]){"settings", "barriers"},
                         .values = (const char *const[]){settings, barriers},
                         .count = 2u,
                         .number_names = (const char *const[]){"seconds", "tenths", "errors"},
                         .numbers = (const unsigned long long[]){tenths / 10ULL, tenths % 10ULL, files_whole(errors)},
                         .number_count = 3u});
    EMBED_CALL(files_line_print, CommandLineFilesCtx, .work_state = args->work_state, .out = &line);
}

// a finding's message `text` printed after what the line `out` holds. Its first line that is not blank goes there. Each
// other line that is not blank goes on a line of its own, set in by four spaces, with a line's carriage return dropped.
// Where every line is blank, the call prints `out` as it is
EMBED_INLINE void files_message_print(const CommandLineFilesCtx *args)
{
    VerbaLinea *const line = args->out;
    const char *rest = args->text;
    int head = 1;
    for (;;)
    {
        const char *const end = cellul.chr(&(CatenaFinitaCfg){.src = rest, .cap = CLI_POOL_BYTES, .byte = '\n'});
        const unsigned long long size = (end != NULL)
                                            ? (unsigned long long)(end - rest)
                                            : cellul.len(&(CatenaFinitaCfg){.src = rest, .cap = CLI_POOL_BYTES});
        unsigned long long from = 0ULL;
        unsigned long long to = 0ULL;
        EMBED_CALL(cli_text_size_from_u_64s.trim, CliTextSizeFromU64sCfg, .text = rest, .size = size,
                   .from_u64s = &from, .to_u64s = &to);
        if ((to > from) && !head)
        {
            line->at = 0ULL;
            mmgr_line_put(line, "    ");
        }
        if (to > from)
        {
            const unsigned long long len = ((size > 0ULL) && (rest[size - 1ULL] == '\r')) ? size - 1ULL : size;
            mmgr_line_put_n(line, rest, len);
            EMBED_CALL(files_line_print, CommandLineFilesCtx, .work_state = args->work_state, .out = line);
            head = 0;
        }
        if (end == NULL)
        {
            break;
        }
        rest = end + 1;
    }
    if (head)
    {
        EMBED_CALL(files_line_print, CommandLineFilesCtx, .work_state = args->work_state, .out = line);
    }
}

// a finding of a report printed: the file, its line and column counted from 1, its type and its message. Then what it
// lifted, where it gives it, on a line of its own set in by four spaces
EMBED_INLINE void files_finding_print(const CommandLineFilesCtx *args)
{
    const unsigned int finding = args->node;
    const char *const type = EMBED_CALL(files_member_text, CommandLineFilesCtx, .work_state = args->work_state,
                                        .node = finding, .name = "type");
    const char *const message = EMBED_CALL(files_member_text, CommandLineFilesCtx, .work_state = args->work_state,
                                           .node = finding, .name = "message");
    const char *const lifted = EMBED_CALL(files_member_text, CommandLineFilesCtx, .work_state = args->work_state,
                                          .node = finding, .name = "lifted");
    VerbaLinea line = {args->work_state->line, sizeof(args->work_state->line), 0ULL};
    mmgr_line_put(&line, args->file);
    mmgr_line_ch(&line, ':');
    // a line and a column counted from 0 are whole numbers
    mmgr_line_decimal(&line,
                      (unsigned long long)EMBED_CALL(files_number, CommandLineFilesCtx, .work_state = args->work_state,
                                                     .node = finding, .name = "line") +
                          1ULL,
                      1u);
    mmgr_line_ch(&line, ':');
    mmgr_line_decimal(&line,
                      (unsigned long long)EMBED_CALL(files_number, CommandLineFilesCtx, .work_state = args->work_state,
                                                     .node = finding, .name = "col") +
                          1ULL,
                      1u);
    mmgr_line_put(&line, ": ");
    mmgr_line_put(&line, (type != NULL) ? type : "");
    mmgr_line_put(&line, ": ");
    EMBED_CALL(files_message_print, CommandLineFilesCtx, .work_state = args->work_state, .out = &line,
               .text = (message != NULL) ? message : "");
    if (lifted != NULL)
    {
        line.at = 0ULL;
        mmgr_line_put(&line, "    ");
        mmgr_line_put(&line, lifted);
        EMBED_CALL(files_line_print, CommandLineFilesCtx, .work_state = args->work_state, .out = &line);
    }
}

// each check of a report printed, then each finding, then the file's verdict
EMBED_INLINE void files_report_print(const CommandLineFilesCtx *args)
{
    for (unsigned int check = EMBED_CALL(files_first, CommandLineFilesCtx, .work_state = args->work_state,
                                         .node = args->report, .name = "checks");
         check != CLI_JSON_NONE; check = args->work_state->json.node[check].next)
    {
        EMBED_CALL(files_check_print, CommandLineFilesCtx, .work_state = args->work_state, .node = check);
    }
    for (unsigned int finding = EMBED_CALL(files_first, CommandLineFilesCtx, .work_state = args->work_state,
                                           .node = args->report, .name = "findings");
         finding != CLI_JSON_NONE; finding = args->work_state->json.node[finding].next)
    {
        EMBED_CALL(files_finding_print, CommandLineFilesCtx, .work_state = args->work_state, .node = finding,
                   .file = args->file);
    }
    const int passes =
        EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &args->work_state->json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                      .json_read = &args->work_state->json, .object = args->report, .name = "passes"),
                   .type = CFG_JSON_TRUE);
    const char *const verdict = EMBED_CALL(
        cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &args->work_state->json,
        .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &args->work_state->json,
                           .object = args->report, .name = "verdict"),
        .length_pointer = NULL);
    VerbaLinea line = {args->work_state->line, sizeof(args->work_state->line), 0ULL};
    mmgr_line_put(&line, args->file);
    mmgr_line_put(&line, passes ? ": passes: " : ": fails: ");
    mmgr_line_put(&line, (verdict != NULL) ? verdict : "");
    EMBED_CALL(cli_command_line_text_size_internal.out_line, CliCommandLineTextSizeCtx, .text = args->work_state->line,
               .size = mmgr_line_ok(&line) ? line.at : 0ULL);
}

// whether `flag` is among the words, and whether every other word names a file, with one there at least
EMBED_INLINE int files_words(const CommandLineFilesCtx *args)
{
    int *flagged = args->flagged;
    unsigned int files = 0u;
    *flagged = 0;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->words[at], .other = args->flag, .cap = CLI_POOL_BYTES}))
        {
            *flagged = 1;
            continue;
        }
        if (cellul.starts(&(CatenaFinitaCfg){.src = args->words[at], .other = "--", .cap = CLI_POOL_BYTES}))
        {
            return 0;
        }
        files += 1u;
    }
    return files > 0u;
}

EMBED_INLINE int files_validate(const CommandLineFilesCtx *args)
{
    int json = 0;
    if (!EMBED_CALL(files_words, CommandLineFilesCtx, .work_state = args->work_state, .words = args->words,
                    .count = args->count, .flag = "--json", .flagged = &json))
    {
        EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx,
                   .text = cli_message("command-line-files.validate-needs-json-files"));
        return CLI_WRONG;
    }
    int code = 0;
    char err_buf[4096];
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const char *const file = args->words[at];
        if (cellul.eq(&(CatenaFinitaCfg){.src = file, .other = "--json", .cap = CLI_POOL_BYTES}))
        {
            continue;
        }
        char path[CLI_PATH_MAX_LEN];
        EMBED_CALL(files_full, CommandLineFilesCtx, .work_state = args->work_state, .word_text = file, .full = path);
        char language[CLI_NAME_MAX_LEN];
        char tool[CLI_NAME_MAX_LEN];
        if (!EMBED_CALL(cli_format_table.language_get, CliFormatCfg, .path = path, .id = language) ||
            !EMBED_CALL(cli_validate.tool_for, CliValidateCfg, .language = language, .id = tool))
        {
            EMBED_CALL(files_err, CommandLineFilesCtx, .work_state = args->work_state,
                       .message = "command-line-files.no-validator", .one = file);
            code = CLI_NO_CODE;
            continue;
        }
        VerbaLinea report = {args->work_state->read, sizeof(args->work_state->read), 0ULL};
        VerbaLinea err_msg = {err_buf, sizeof(err_buf), 0ULL};
        if (!EMBED_CALL(cli_validate_path.validate, CliValidatePathCfg, .id_read = tool, .path = path,
                        .report = &report, .err_msg = &err_msg))
        {
            (void)mmgr_line_finish(&err_msg);
            EMBED_CALL(files_err, CommandLineFilesCtx, .work_state = args->work_state,
                       .message = "command-line-files.file-error", .one = file, .three = err_buf);
            code = CLI_NO_CODE;
            continue;
        }
        const unsigned int tree =
            EMBED_CALL(files_tree, CommandLineFilesCtx, .work_state = args->work_state, .text = args->work_state->read,
                       .size = mmgr_line_ok(&report) ? report.at : 0ULL);
        if (!EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &args->work_state->json,
                        .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                           .json_read = &args->work_state->json, .object = tree, .name = "passes"),
                        .type = CFG_JSON_TRUE))
        {
            code = CLI_NO_CODE;
        }
        if (json)
        {
            VerbaLinea pretty = {args->work_state->made, sizeof(args->work_state->made), 0ULL};
            if (tree != CLI_JSON_NONE)
            {
                EMBED_CALL(cli_json_tree_node_out.json_write, CliJsonTreeNodeOutCfg,
                           .json_read = &args->work_state->json, .node = tree, .out = &pretty, .indent = 2u,
                           .sorted = 0);
            }
            EMBED_CALL(cli_command_line_text_size_internal.out_line, CliCommandLineTextSizeCtx,
                       .text = args->work_state->made, .size = mmgr_line_ok(&pretty) ? pretty.at : 0ULL);
            continue;
        }
        EMBED_CALL(files_report_print, CommandLineFilesCtx, .work_state = args->work_state, .file = file,
                   .report = tree);
    }
    return code;
}

// the file named `file` formatted in place with its language's formatter. With `check`, the call names it on the output
// where it would change. 0, or CLI_NO_CODE where the call does not know, read, format or write it. With `check`,
// CLI_NO_CODE also where it would change
EMBED_INLINE int files_format_file(const CommandLineFilesCtx *args)
{
    char err_buf[4096];
    const char *const file = args->file;
    char full[CLI_PATH_MAX_LEN];
    EMBED_CALL(files_full, CommandLineFilesCtx, .work_state = args->work_state, .word_text = file, .full = full);
    char language[CLI_NAME_MAX_LEN];
    if (!EMBED_CALL(cli_format_table.language_get, CliFormatCfg, .path = file, .id = language))
    {
        EMBED_CALL(files_err, CommandLineFilesCtx, .work_state = args->work_state,
                   .message = "command-line-files.no-formatter", .one = file);
        return CLI_NO_CODE;
    }
    const unsigned long long size =
        qry_member_file_read(file, (unsigned char *)args->work_state->read, sizeof(args->work_state->read));
    if ((size == QRY_MEMBER_UNREAD) ||
        !EMBED_CALL(cli_json_tree_size.utf8_valid, CliJsonTreeSizeCfg, .bytes = args->work_state->read, .size = size))
    {
        EMBED_CALL(files_err, CommandLineFilesCtx, .work_state = args->work_state,
                   .message = "command-line-files.cannot-read", .one = file);
        return CLI_NO_CODE;
    }
    VerbaLinea formatted = {args->work_state->made, sizeof(args->work_state->made), 0ULL};
    VerbaLinea err_msg = {err_buf, sizeof(err_buf), 0ULL};
    if (!EMBED_CALL(cli_format_path.format, CliFormatPathCfg, .path = full, .language = language,
                    .text = args->work_state->read, .length = size, .out = &formatted, .err_msg = &err_msg))
    {
        EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx, .text = err_buf,
                   .size = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
        return CLI_NO_CODE;
    }
    unsigned long long length = 0ULL;
    const char *const text = EMBED_CALL(
        cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &args->work_state->json,
        .node = EMBED_CALL(files_tree, CommandLineFilesCtx, .work_state = args->work_state,
                           .text = args->work_state->made, .size = mmgr_line_ok(&formatted) ? formatted.at : 0ULL),
        .length_pointer = &length);
    if ((text != NULL) && (length == size) &&
        (memor.cmp(&(MemoriaCfg){.src = text, .other = args->work_state->read, .bytes = size}) == 0))
    {
        return 0;
    }
    VerbaLinea line = {args->work_state->line, sizeof(args->work_state->line), 0ULL};
    if (args->check)
    {
        cli_message_put(&(CliMessageCfg){.id = "command-line-files.would-change",
                                         .out = &line,
                                         .names = (const char *const[]){"file"},
                                         .values = (const char *const[]){file},
                                         .count = 1u});
        EMBED_CALL(files_line_print, CommandLineFilesCtx, .work_state = args->work_state, .out = &line);
        return CLI_NO_CODE;
    }
    if ((text == NULL) || !EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = file,
                                      .bytes = text, .size = length))
    {
        EMBED_CALL(files_err, CommandLineFilesCtx, .work_state = args->work_state,
                   .message = "command-line-files.cannot-write", .one = file);
        return CLI_NO_CODE;
    }
    cli_message_put(&(CliMessageCfg){.id = "command-line-files.formatted",
                                     .out = &line,
                                     .names = (const char *const[]){"file"},
                                     .values = (const char *const[]){file},
                                     .count = 1u});
    EMBED_CALL(files_line_print, CommandLineFilesCtx, .work_state = args->work_state, .out = &line);
    return 0;
}

EMBED_INLINE int files_format(const CommandLineFilesCtx *args)
{
    int check = 0;
    if (!EMBED_CALL(files_words, CommandLineFilesCtx, .work_state = args->work_state, .words = args->words,
                    .count = args->count, .flag = "--check", .flagged = &check))
    {
        EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx,
                   .text = cli_message("command-line-files.format-needs-check-files"));
        return CLI_WRONG;
    }
    int code = 0;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const char *const file = args->words[at];
        if (!cellul.eq(&(CatenaFinitaCfg){.src = file, .other = "--check", .cap = CLI_POOL_BYTES}) &&
            (EMBED_CALL(files_format_file, CommandLineFilesCtx, .work_state = args->work_state, .file = file,
                        .check = check) != 0))
        {
            code = CLI_NO_CODE;
        }
    }
    return code;
}

int cli_run_file_words(const CliCommandLineWordsCountCtx *args)
{
    CliFilesWorkState *const work_state = files_work_state_take();
    if (work_state == NULL)
    {
        return CLI_NO_CODE;
    }
    const int code = EMBED_CALL(files_run_words, CommandLineFilesCtx, .work_state = work_state, .named = args->named,
                                .words = args->words, .count = args->count);
    g_platform_guard->buf_release(work_state, g_cli_command_line_owner);
    return code;
}

int cli_validate_files(const CliCommandLineWordsCountCtx *args)
{
    CliFilesWorkState *const work_state = files_work_state_take();
    if (work_state == NULL)
    {
        return CLI_NO_CODE;
    }
    const int code = EMBED_CALL(files_validate, CommandLineFilesCtx, .work_state = work_state, .words = args->words,
                                .count = args->count);
    g_platform_guard->buf_release(work_state, g_cli_command_line_owner);
    return code;
}

int cli_format_files(const CliCommandLineWordsCountCtx *args)
{
    CliFilesWorkState *const work_state = files_work_state_take();
    if (work_state == NULL)
    {
        return CLI_NO_CODE;
    }
    const int code = EMBED_CALL(files_format, CommandLineFilesCtx, .work_state = work_state, .words = args->words,
                                .count = args->count);
    g_platform_guard->buf_release(work_state, g_cli_command_line_owner);
    return code;
}
