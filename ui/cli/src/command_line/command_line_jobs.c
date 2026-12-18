// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// command_line_jobs.c: the tree's jobs at the command line. The call lists them, each about cut to the terminal's
// width, and whole anywhere else. It shows one with its values and the line that each step runs. It runs one here, with
// its steps on the terminal and its output as it comes.
//
// Where a terminal of the window's started this, the call reports the run to the window, on a channel of its own under
// runs. Also the tree's tests listed, a Python test as pytest names it, each with its line, or as JSON
#include "../../../../includes/comms/interface.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/runner/runner.h"
#include "../tests/testing.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/command_line/command_line_internal.h"
#include "../../../../includes/pool/pool.h"

// a test written after those written
static void jobs_test_write(const CliTestEachCfg *args)
{
    const CliTest *test = args->test;
    VerbaLinea *const out = args->context;
    mmgr_line_put(out, (out->at > 1ULL) ? "," : "");
    EMBED_CALL(cli_testing.test_write, CliTestingCfg, .test = test, .out = out);
}

// a test reported as its id and its line
static void jobs_test_print(const CliTestEachCfg *args)
{
    unsigned int *const count = args->context;
    char line[CLI_PATH_MAX_LEN * 2u];
    VerbaLinea out = {line, sizeof(line), 0ULL};
    mmgr_line_put(&out, args->test->id);
    mmgr_line_put(&out, "  line ");
    mmgr_line_decimal(&out, args->test->line + 1u, 1u);
    EMBED_CALL(cli_command_line_text_size_internal.out_line, CliCommandLineTextSizeCtx, .text = line,
               .size = mmgr_line_ok(&out) ? out.at : 0ULL);
    *count += 1u;
}

int cli_tests_list(const CliCommandLineRootCtx *args)
{
    const char *root = args->root;
    int json = 0;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        json = json || cellul.eq(&(CatenaFinitaCfg){.src = args->words[at], .other = "--json", .cap = CLI_POOL_BYTES});
    }
    if (json)
    {
        // the tests found, their tree and the tree written again, a cell taken for the listing
        typedef struct
        {
            char found[1u << 22u];
            char pretty[1u << 23u];
            CliJsonNode node[1u << 17u];
            char text[1u << 22u];
            CfgJsonToken token[1u << 17u];
            CliJson json;
        } CliTestsListWorkState;
        CliTestsListWorkState *const work_state =
            g_platform_guard->temporary_buf_alloc(sizeof(*work_state), g_cli_command_line_owner);
        if (work_state == NULL)
        {
            EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx,
                       .text = cli_message("command-line-jobs.not-enough-memory-list"));
            return CLI_NO_CODE;
        }
        VerbaLinea found = {work_state->found, sizeof(work_state->found), 0ULL};
        mmgr_line_ch(&found, '[');
        EMBED_CALL(cli_testing_root.tests_find, CliTestingRootCfg, .root = root, .each = jobs_test_write,
                   .context = &found);
        mmgr_line_ch(&found, ']');
        EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &work_state->json,
                   .node_json_node_pointer = work_state->node,
                   .nodes_max = sizeof(work_state->node) / sizeof(work_state->node[0]), .text_out = work_state->text,
                   .text_max = sizeof(work_state->text));
        char quiet[256];
        VerbaLinea ignored = {quiet, sizeof(quiet), 0ULL};
        const unsigned int tree = EMBED_CALL(
            cli_json_tree_text_size_tokens.json_read, CliJsonTreeTextSizeTokensCfg, .json = &work_state->json,
            .text = work_state->found, .size = found.at, .tokens = work_state->token,
            .tokens_max = sizeof(work_state->token) / sizeof(work_state->token[0]), .err_msg = &ignored);
        VerbaLinea pretty = {work_state->pretty, sizeof(work_state->pretty), 0ULL};
        if (tree != CLI_JSON_NONE)
        {
            EMBED_CALL(cli_json_tree_node_out.json_write, CliJsonTreeNodeOutCfg, .json_read = &work_state->json,
                       .node = tree, .out = &pretty, .indent = 2u, .sorted = 0);
        }
        // The tree holds at most 4 MiB of text and 131072 nodes, which the pretty form writes with a few bytes of
        // indent each. Thus it always fits its 8 MiB
        EMBED_CALL(cli_command_line_text_size_internal.out_line, // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                   CliCommandLineTextSizeCtx, .text = work_state->pretty,
                   .size = mmgr_line_ok(&pretty) ? pretty.at : 0ULL);
        g_platform_guard->buf_release(work_state, g_cli_command_line_owner);
        return 0;
    }
    unsigned int list_entries = 0u;
    EMBED_CALL(cli_testing_root.tests_find, CliTestingRootCfg, .root = root, .each = jobs_test_print,
               .context = &list_entries);
    if (list_entries == 0u)
    {
        EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx,
                   .text = cli_message("command-line-jobs.project-contains-no-test"));
        return CLI_NO_CODE;
    }
    return 0;
}

// What one call of cli_jobs_list works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    unsigned int list_result[CLI_LINE_JOBS];
} CliJobsListCell;

// cli_jobs_list, working in `cell`
static int cli_jobs_list_with(const CliCommandLineWordCtx *args, CliJobsListCell *cell)
{
    const CliCatalog *const catalog = cli_command_line_word_internal.catalog(args);
    unsigned int count = 0u;
    unsigned long long pad = 0ULL;
    for (unsigned int at = 0u; (at < catalog->jobs) && (count < CLI_LINE_JOBS); at += 1u)
    {
        const CliJob *const job = &catalog->job[at];
        const char *const id =
            EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog, .text_u32 = job->id);
        if ((args->word_text != NULL) &&
            !EMBED_CALL(cli_command_line_internal.contains_word, CliCommandLineCtx, .text = id,
                        .word_text = args->word_text) &&
            !EMBED_CALL(cli_command_line_internal.contains_word, CliCommandLineCtx,
                        .text = EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog,
                                           .text_u32 = job->title),
                        .word_text = args->word_text) &&
            !EMBED_CALL(cli_command_line_internal.contains_word, CliCommandLineCtx,
                        .text = EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog,
                                           .text_u32 = job->about),
                        .word_text = args->word_text))
        {
            continue;
        }
        cell->list_result[count] = at;
        count += 1u;
        const unsigned long long characters =
            EMBED_CALL(cli_text_size_byte.characters, CliTextSizeByteCfg, .text = id,
                       .size = cellul.len(&(CatenaFinitaCfg){.src = id, .cap = CLI_POOL_BYTES}));
        pad = (characters > pad) ? characters : pad;
    }
    if (count == 0u)
    {
        EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx,
                   .text = cli_message("command-line-jobs.no-job-contains-word"));
        return CLI_NO_CODE;
    }
    pad = (pad < 48ULL) ? pad : 48ULL;
    const unsigned long long width = cli_width();
    const unsigned long long capacity = (width > pad + 2ULL) ? width - (pad + 2ULL) : 0ULL;
    // written to a terminal, the call cuts each about to the line. Written anywhere else, it is whole
    const int terminal = cli_output_terminal();
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const CliJob *const job = &catalog->job[cell->list_result[at]];
        const char *const id =
            EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog, .text_u32 = job->id);
        const char *const about =
            EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog, .text_u32 = job->about);
        char line_text[1u << 16u];
        VerbaLinea line = {line_text, sizeof(line_text), 0ULL};
        mmgr_line_put(&line, id);
        for (unsigned long long characters =
                 EMBED_CALL(cli_text_size_byte.characters, CliTextSizeByteCfg, .text = id,
                            .size = cellul.len(&(CatenaFinitaCfg){.src = id, .cap = CLI_POOL_BYTES}));
             characters < pad; characters += 1ULL)
        {
            mmgr_line_ch(&line, ' ');
        }
        mmgr_line_put(&line, "  ");
        if (!terminal)
        {
            mmgr_line_put(&line, about);
        }
        else if (capacity >= 20ULL)
        {
            EMBED_CALL(cli_command_line_text_size_internal.cut, CliCommandLineTextSizeCtx, .text = about,
                       .size = cellul.len(&(CatenaFinitaCfg){.src = about, .cap = CLI_POOL_BYTES}), .max = capacity,
                       .out = &line);
        }
        const unsigned long long size = mmgr_line_ok(&line) ? line.at : 0ULL;
        EMBED_CALL(cli_command_line_text_size_internal.out_line, CliCommandLineTextSizeCtx, .text = line_text,
                   .size =
                       EMBED_CALL(cli_text_size_byte.trimmed_end, CliTextSizeByteCfg, .text = line_text, .size = size));
    }
    return 0;
}

int cli_jobs_list(const CliCommandLineWordCtx *args)
{
    CliJobsListCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_cli_command_line_owner);
    if (cell == NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    const int done = cli_jobs_list_with(args, cell);
    g_platform_guard->buf_release(cell, g_cli_command_line_owner);
    return done;
}

// a line of a displayed job written
static void jobs_line_out(const CliEachLineSizeCfg *args)
{
    unsigned long long size = args->size;
    EMBED_CALL(cli_command_line_text_size_internal.out_line, CliCommandLineTextSizeCtx, .text = args->line,
               .size = size);
}

// a step's line written as the job's runs show it
static void jobs_show(const CliEachDisplayedCfg *args)
{
    char line[1u << 16u];
    VerbaLinea out = {line, sizeof(line), 0ULL};
    mmgr_line_put(&out, "  $ ");
    mmgr_line_put(&out, args->displayed);
    EMBED_CALL(cli_command_line_text_size_internal.out_line, CliCommandLineTextSizeCtx, .text = line,
               .size = mmgr_line_ok(&out) ? out.at : 0ULL);
}

void cli_job_show(const CliCommandLineRootCtx *args)
{
    const CliCatalog *catalog = args->catalog;
    const CliJob *const one = &catalog->job[args->job];
    const unsigned int max = cli_width();
    char line_text[1u << 16u];
    EMBED_CALL(
        cli_command_line_internal.out, CliCommandLineCtx,
        .text = EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog, .text_u32 = one->id));
    VerbaLinea line = {line_text, sizeof(line_text), 0ULL};
    mmgr_line_put(&line, "  title  ");
    mmgr_line_put(&line, EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog,
                                    .text_u32 = one->title));
    EMBED_CALL(cli_command_line_text_size_internal.out_line, CliCommandLineTextSizeCtx, .text = line_text,
               .size = line.at);
    line.at = 0ULL;
    mmgr_line_put(&line, "  file   ");
    mmgr_line_put(&line, EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog,
                                    .text_u32 = one->file));
    EMBED_CALL(cli_command_line_text_size_internal.out_line, CliCommandLineTextSizeCtx, .text = line_text,
               .size = line.at);
    const char *const about =
        EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog, .text_u32 = one->about);
    if (about[0] != '\0')
    {
        EMBED_CALL(cli_command_line_internal.out, CliCommandLineCtx, .text = "");
        EMBED_CALL(cli_command_line_text_internal.wrap, CliCommandLineTextCtx, .text = about,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = about, .cap = CLI_POOL_BYTES}), .lead = "  ",
                   .max = max, .each = jobs_line_out, .context = NULL);
    }
    if (one->params > 0u)
    {
        EMBED_CALL(cli_command_line_internal.out, CliCommandLineCtx, .text = "");
        EMBED_CALL(cli_command_line_internal.out, CliCommandLineCtx, .text = "values");
        for (unsigned int at = 0u; at < one->params; at += 1u)
        {
            const CliParam *const param = &catalog->param[one->param_first + at];
            const char *const fallback = EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg,
                                                    .catalog_read = catalog, .text_u32 = param->fallback);
            line.at = 0ULL;
            mmgr_line_put(&line, "  ");
            mmgr_line_put(&line, EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog,
                                            .text_u32 = param->key));
            mmgr_line_put(&line, "  ");
            mmgr_line_put(&line, param->type);
            mmgr_line_put(&line, param->required ? "  required" : "");
            if (fallback[0] != '\0')
            {
                mmgr_line_put(&line, "  default ");
                mmgr_line_put(&line, fallback);
            }
            EMBED_CALL(cli_command_line_text_size_internal.out_line, CliCommandLineTextSizeCtx, .text = line_text,
                       .size = mmgr_line_ok(&line) ? line.at : 0ULL);
            if (param->choices == 0u)
            {
                continue;
            }
            char choices_text[1u << 16u];
            VerbaLinea choices = {choices_text, sizeof(choices_text), 0ULL};
            for (unsigned int choice = 0u; choice < param->choices; choice += 1u)
            {
                mmgr_line_put(&choices, (choice > 0u) ? ", " : "");
                mmgr_line_put(&choices,
                              EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog,
                                         .text_u32 = catalog->list[param->first + choice]));
            }
            EMBED_CALL(cli_command_line_text_internal.wrap, CliCommandLineTextCtx, .text = choices_text,
                       .size = mmgr_line_ok(&choices) ? choices.at : 0ULL, .lead = "      ", .max = max,
                       .each = jobs_line_out, .context = NULL);
        }
    }
    EMBED_CALL(cli_command_line_internal.out, CliCommandLineCtx, .text = "");
    EMBED_CALL(cli_command_line_internal.out, CliCommandLineCtx, .text = "runs");
    char why[4096];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    CliValues *const values = g_platform_guard->temporary_buf_alloc(sizeof(*values), g_cli_command_line_owner);
    if (values == NULL)
    {
        mmgr_line_put(&err_msg, cli_message("command-line-jobs.cells-cannot-meet-values"));
    }
    const int displayed =
        (values != NULL) &&
        EMBED_CALL(cli_command_line_catalog_internal.job_values, CliCommandLineCatalogCtx, .catalog = catalog,
                   .job = args->job, .words = NULL, .count = 0u, .values = values, .err_msg = &err_msg) &&
        EMBED_CALL(cli_runner_err_msg_root.show, CliRunnerErrMsgRootCfg, .root = args->root, .catalog = catalog,
                   .job = args->job, .values = values, .each = jobs_show, .context = NULL, .err_msg = &err_msg);
    g_platform_guard->buf_release(values, g_cli_command_line_owner);
    if (!displayed)
    {
        line.at = 0ULL;
        mmgr_line_put(&line, "  ");
        mmgr_line_put_n(&line, why, mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
        // the reason's 4 KiB always fits the line's 64 KiB
        EMBED_CALL(cli_command_line_text_size_internal.out_line, // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                   CliCommandLineTextSizeCtx, .text = line_text, .size = mmgr_line_ok(&line) ? line.at : 0ULL);
    }
}

// How a run ended: the code its end gave, and whether it ended
typedef struct
{
    int has_code;
    long long code;
    int ended;
} CliLineRun;

typedef struct
{
    const char *lead;
    const char *text;
} CommandLineJobsCtx;
// a line of the errors led by `lead`
EMBED_INLINE void jobs_err_prefix(const CommandLineJobsCtx *args)
{
    const char *text = args->text;
    char line_text[1u << 16u];
    VerbaLinea line = {line_text, sizeof(line_text), 0ULL};
    mmgr_line_put(&line, args->lead);
    mmgr_line_put(&line, text);
    EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx, .text = line_text,
               .size = mmgr_line_ok(&line) ? line.at : 0ULL);
}

// what a run prints: each line to the terminal, and its end, the pages it wrote and the program it made
static void jobs_run_event(const CliEachEventCfg *args)
{
    // a blob the run's writer placed is the panel's, and the command line shows the console alone
    if (args->event->type == CLI_RUN_EVENT_START)
    {
        return;
    }
    if (args->event->type == CLI_RUN_EVENT_LINE)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->event->stream, .other = "stdout", .cap = CLI_POOL_BYTES}))
        {
            EMBED_CALL(cli_command_line_internal.out, CliCommandLineCtx, .text = args->event->text);
        }
        else if (cellul.eq(&(CatenaFinitaCfg){.src = args->event->stream, .other = "command", .cap = CLI_POOL_BYTES}))
        {
            EMBED_CALL(jobs_err_prefix, CommandLineJobsCtx, .lead = "$ ", .text = args->event->text);
        }
        else
        {
            EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx, .text = args->event->text);
        }
        return;
    }
    for (unsigned int at = 0u; at < args->event->view_count; at += 1u)
    {
        EMBED_CALL(jobs_err_prefix, CommandLineJobsCtx, .lead = "page ", .text = args->event->views[at]);
    }
    if (args->event->made != NULL)
    {
        EMBED_CALL(jobs_err_prefix, CommandLineJobsCtx, .lead = "made ", .text = args->event->made);
    }
    CliLineRun *const ended = args->context;
    ended->has_code = args->event->has_code;
    ended->code = args->event->code;
    ended->ended = 1;
}

int cli_job_run(const CliCommandLineRootCtx *args)
{
    const char *root = args->root;
    const CliCatalog *catalog = args->catalog;
    unsigned int job = args->job;
    char why[4096];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    CliValues *const values = g_platform_guard->temporary_buf_alloc(sizeof(*values), g_cli_command_line_owner);
    if ((values == NULL) ||
        !EMBED_CALL(cli_command_line_catalog_internal.job_values, CliCommandLineCatalogCtx, .catalog = catalog,
                    .job = job, .words = args->words, .count = args->count, .values = values, .err_msg = &err_msg))
    {
        mmgr_line_put(&err_msg, (values == NULL) ? cli_message("command-line-jobs.cells-cannot-meet-values-2") : "");
        EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx, .text = why,
                   .size = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
        g_platform_guard->buf_release(values, g_cli_command_line_owner);
        return CLI_WRONG;
    }
    // how the run ended, which the sink's context carries to each event
    CliLineRun ended = {0, 0LL, 0};
    cli_runs_attach();
    const CliRunSink sink = {jobs_run_event, &ended};
    unsigned long long run = 0ULL;
    err_msg.at = 0ULL;
    const int started =
        EMBED_CALL(cli_runner_err_msg.runs_start, CliRunnerErrMsgCfg, .sink = sink, .root = root, .catalog = catalog,
                   .job = job, .values = values, .run_number_pointer = &run, .err_msg = &err_msg);
    g_platform_guard->buf_release(values, g_cli_command_line_owner);
    if (!started)
    {
        EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx, .text = why,
                   .size = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
        return CLI_WRONG;
    }
    EMBED_CALL(cli_runner_err_msg_run_number.runs_wait, CliRunnerErrMsgRunNumberCfg, .run_number = run);
    // the call cuts the code to the system's exit code
    return (ended.ended && ended.has_code) ? (int)ended.code : CLI_NO_CODE;
}
