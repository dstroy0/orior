// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// report.c: whether errors file on their own, stored in settings.json in orior's own folder with the window's own
// settings kept as they are. Also what identifies the reporter, struck from a report, an error's fingerprint, and the
// run's recent errors
#include "report.h"
#include "../../../../includes/job_ring/job_ring.h"
#include "embed_types.h"
#include "../command_line/cli_internal_calls.h"

#include "../../../../includes/pool/pool.h"
#include "../command_line/rings.h"
#include "../../../../includes/messages/messages.h"
#include "../text/json_tree.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "memoria_anularis/memoria_anularis.h"

// The jobs of the reports, on a claim and job ring of their own
static CliJobRing s_report_jobs = CLI_JOB_RING_INIT(s_report_jobs);

// `run` with `context` run as one job of the reports
static void cli_report_run(void (*run)(void *context), void *context)
{
    cli_job_ring_run(&s_report_jobs, run, context);
}

// the latest errors kept for a report that requests them, and the max bytes of each. The nodes and the bytes of texts
// that a tree of the settings keeps over for the answer, beyond its copy of the settings. Also the extra bytes that the
// code takes for the written settings and a struck text
#define CLI_REPORT_ERROR (1u << 16u)
#define CLI_REPORT_ANSWER_NODES 4u
#define CLI_REPORT_ANSWER_TEXT 64ULL
#define CLI_REPORT_STRUCK_MORE 64ULL

// the run's recent errors, movable cells each of its error's bytes with their end. They are the segments of MMgr's
// ring, which only a job of the reports reads and writes. The code lays the ring out over its part of the rings block
// at the first error. Its segments are a power of two over the max kept
EMBED_STATIC_ASSERT(MMGR_RING_POW2(CLI_REPORT_RETAIN_RING) && (CLI_REPORT_RETAIN_RING >= CLI_REPORT_RETAIN_MAX),
                    "the errors ring's segments are a power of two over the errors retained");
static mmgr_ring s_errors_ring;
static const CarcerMovableEntry **s_errors;
static int s_errors_positioned;

// settings.json read and written whole, in a job of the reports

int cli_report_category_know(const CliReportCategoryTextCfg *args)
{
    static const char *const s_categories[4] = {"library", "cli", "ui", "unknown"};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->category, .other = s_categories[at], .cap = CLI_POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

typedef struct
{
    char *path;
    CliJson *json;
    int copied;
    int *on;
    char character;
    const char *text;
    const char *found;
    const char *put;
    VerbaLinea *out;
    char **struck;
} ReportCtx;
// settings.json's path into `path`, sized for CLI_PATH_MAX_LEN: 1, or 0 where impero has no folder of its own
EMBED_INLINE int cli_settings_path(const ReportCtx *args)
{
    char home[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = home))
    {
        return 0;
    }
    VerbaLinea line = {args->path, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, home);
    mmgr_line_put(&line, "/settings.json");
    return mmgr_line_finish(&line) != 0ULL;
}

// settings.json read, in a job of the reports, into a tree of its own sized to it. Where `copied` is 1, the tree has
// capacity over for a copy of it and the answer. Its object, or CLI_JSON_NONE where it is not there or does not read.
// Then the tree keeps capacity for the answer alone where `copied` is 1. The code releases the tree through
// buf_release
EMBED_INLINE unsigned int cli_settings(const ReportCtx *args)
{
    CliJson *json = args->json;
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = json, .node_json_node_pointer = NULL,
               .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    char path[CLI_PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(cli_settings_path, ReportCtx, .path = path)
                                           ? EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = path,
                                                        .size_pointer = &size, .owner = g_cli_machine_owner)
                                           : NULL;
    // the code reads the file's bytes as its text
    const char *const text = (const char *)bytes;
    const unsigned int tokens =
        (args->copied && (bytes != NULL))
            ? EMBED_CALL(cli_json_tree_text.json_tokens_count, CliJsonTreeTextCfg, .text = text, .size = size)
            : 0u;
    char why[CLI_NAME_MAX_LEN];
    VerbaLinea reason = {why, sizeof(why), 0ULL};
    unsigned int read;
    if (bytes != NULL)
    {
        read =
            EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg, .json = json,
                       .text = text, .size = size, .nodes_more = args->copied ? (tokens + CLI_REPORT_ANSWER_NODES) : 0u,
                       .text_more = args->copied ? (size + CLI_REPORT_ANSWER_TEXT) : 0ULL, .err_msg = &reason,
                       .owner = g_cli_machine_owner);
    }
    else
    {
        read = CLI_JSON_NONE;
    }
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_cli_machine_owner);
    const unsigned int root = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                         .node = read, .type = CFG_JSON_OBJECT)
                                  ? read
                                  : CLI_JSON_NONE;
    if (args->copied && (root == CLI_JSON_NONE))
    {
        g_platform_guard->buf_release(json->node, mmgr_owner_of_buf(platform_pool_series(), json->node));
        EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = json,
                   .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
        (void)EMBED_CALL(cli_json_tree_nodes_max.json_reserve, CliJsonTreeNodesMaxCfg, .json = json,
                         .nodes_max = CLI_REPORT_ANSWER_NODES, .text_max = CLI_REPORT_ANSWER_TEXT,
                         .owner = g_cli_machine_owner);
    }
    return root;
}

// the reporter's answer: 1 with it into `on`, or 0 where they have not answered
EMBED_INLINE int cli_answer(const ReportCtx *args)
{
    int *on = args->on;
    CliJson json;
    const unsigned int root = EMBED_CALL(cli_settings, ReportCtx, .json = &json, .copied = 0);
    const unsigned int answer = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                           .object = root, .name = "auto_report");
    const int answered = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &json,
                                    .node = answer, .type = CFG_JSON_TRUE) ||
                         EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &json,
                                    .node = answer, .type = CFG_JSON_FALSE);
    *on = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &json, .node = answer,
                     .type = CFG_JSON_TRUE);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return answered;
}

static int cli_report_auto_run(void)
{
    char none[CLI_NAME_MAX_LEN];
    int on = 0;
    return !EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_NO_REPORTS",
                       .value_out = none, .capacity = sizeof(none)) &&
           EMBED_CALL(cli_answer, ReportCtx, .on = &on) && on;
}

// One call of cli_report_auto as a job of the report: its arguments, and its result as the job ends
typedef struct
{
    int result;
} CliReportJobReportAuto;

// the job of cli_report_auto, run by the thread that holds the claim of the report
static void cli_report_auto_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliReportJobReportAuto *const call = (CliReportJobReportAuto *)context;
    call->result = cli_report_auto_run();
}

int cli_report_auto(void)
{
    CliReportJobReportAuto call = {0};
    cli_report_run(cli_report_auto_job, &call);
    return call.result;
}

static int cli_report_prompt_run(void)
{
    int on = 0;
    return EMBED_CALL(cli_answer, ReportCtx, .on = &on);
}

// One call of cli_report_prompt as a job of the report: its arguments, and its result as the job ends
typedef struct
{
    int result;
} CliReportJobReportPrompt;

// the job of cli_report_prompt, run by the thread that holds the claim of the report
static void cli_report_prompt_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliReportJobReportPrompt *const call = (CliReportJobReportPrompt *)context;
    call->result = cli_report_prompt_run();
}

int cli_report_prompt(void)
{
    CliReportJobReportPrompt call = {0};
    cli_report_run(cli_report_prompt_job, &call);
    return call.result;
}

void cli_report_prompt_once(void)
{
    char none[CLI_NAME_MAX_LEN];
    if (cli_report_prompt() ||
        EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_NO_REPORTS",
                   .value_out = none, .capacity = sizeof(none)) ||
        !query_terminal_is() || !cli_errors_terminal())
    {
        return;
    }
    // the question that the code asks the reporter once, at installation or on the first run
    const char *const prompt = cli_message("report.ask-file-errors");
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = prompt,
               .length = cellul.len(&(CatenaFinitaCfg){.src = prompt, .cap = CLI_ERR_MSG_MAX_LEN}));
    char answer[CLI_NAME_MAX_LEN];
    const unsigned long long length = EMBED_CALL(query_capacity_line_internal.terminal_line_read, QueryCapacityLineCtx,
                                                 .line = answer, .capacity = sizeof(answer));
    if (length == QRY_MEMBER_UNREAD)
    {
        return;
    }
    const char *from = answer;
    from +=
        EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = from, .at = 0ULL,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = from, .cap = CLI_POOL_BYTES}), .set = CLI_TEXT_WHITE);
    const int on = !((from[0] == 'n') || (from[0] == 'N'));
    char why[CLI_PATH_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_report_on.set_auto, CliReportOnCfg, .on = on, .err_msg = &err_msg))
    {
        mmgr_line_ch(&err_msg, '\n');
        EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = why,
                   .length = err_msg.at);
    }
}

static int cli_report_set_auto_run(const CliReportOnCfg *args)
{
    char path[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_settings_path, ReportCtx, .path = path))
    {
        mmgr_line_put(args->err_msg, cli_message("report.impero-cannot-find-settings"));
        return 0;
    }
    char folder[CLI_PATH_MAX_LEN];
    if (EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = path, .out = folder) &&
        !EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder))
    {
        cli_message_put(&(CliMessageCfg){.id = "history.cannot-make",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"folder"},
                                         .values = (const char *const[]){folder},
                                         .count = 1u});
        return 0;
    }
    CliJson json;
    const unsigned int settings_node = EMBED_CALL(cli_settings, ReportCtx, .json = &json, .copied = 1);
    // the answer first, then the window's own settings as they are
    const unsigned int made =
        EMBED_CALL(cli_json_tree_type.json_init, CliJsonTreeTypeCfg, .json = &json, .type = CFG_JSON_OBJECT);
    EMBED_CALL(cli_json_tree_object_name.json_set, CliJsonTreeObjectNameCfg, .json = &json, .object = made,
               .name = "auto_report",
               .value = EMBED_CALL(cli_json_tree_type.json_init, CliJsonTreeTypeCfg, .json = &json,
                                   .type = args->on ? CFG_JSON_TRUE : CFG_JSON_FALSE));
    for (unsigned int member = (settings_node != CLI_JSON_NONE) ? json.node[settings_node].first : CLI_JSON_NONE;
         member != CLI_JSON_NONE; member = json.node[member].next)
    {
        const char *const key = json.text + json.node[member].key;
        if (!cellul.eq(&(CatenaFinitaCfg){.src = key, .other = "auto_report", .cap = CLI_POOL_BYTES}))
        {
            EMBED_CALL(cli_json_tree_object_name.json_set, CliJsonTreeObjectNameCfg, .json = &json, .object = made,
                       .name = key,
                       .value = EMBED_CALL(cli_json_tree.json_copy, CliJsonTreeCfg, .json = &json, .node = member));
        }
    }
    const unsigned long long out_capacity = EMBED_CALL(cli_json_tree_node_out.json_pretty_capacity,
                                                       CliJsonTreeNodeOutCfg, .json_read = &json, .indent = 2u);
    char *const out_cell = g_platform_guard->temporary_buf_alloc(out_capacity, g_cli_machine_owner);
    VerbaLinea out = mmgr_line_over(out_cell, out_capacity);
    const int begun = out.out != NULL;
    EMBED_CALL(cli_json_tree_node_out.json_write, CliJsonTreeNodeOutCfg, .json_read = &json, .node = made, .out = &out,
               .indent = 2u, .sorted = 0);
    const int written = begun && !json.full && mmgr_line_ok(&out) &&
                        EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                   .bytes = out.out, .size = out.at);
    g_platform_guard->buf_release(out.out, g_cli_machine_owner);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    if (!written)
    {
        cli_message_put(&(CliMessageCfg){.id = "deploy-tar.cannot-write",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"path"},
                                         .values = (const char *const[]){path},
                                         .count = 1u});
    }
    return written;
}

// One call of cli_report_set_auto as a job of the report: its arguments, and its result as the job ends
typedef struct
{
    const CliReportOnCfg *args;
    int result;
} CliReportJobReportSetAuto;

// the job of cli_report_set_auto, run by the thread that holds the claim of the report
static void cli_report_set_auto_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliReportJobReportSetAuto *const call = (CliReportJobReportSetAuto *)context;
    call->result = cli_report_set_auto_run(call->args);
}

int cli_report_set_auto(const CliReportOnCfg *args)
{
    CliReportJobReportSetAuto call = {args, 0};
    cli_report_run(cli_report_set_auto_job, &call);
    return call.result;
}

// `text` with every `found` in it, ASCII's case aside, put as `put`, into `out`
EMBED_INLINE void cli_on_replace(const ReportCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->found, .cap = CLI_POOL_BYTES});
    const char *at = args->text;
    const char *const end = args->text + cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = CLI_POOL_BYTES});
    while (at < end)
    {
        const char *const hit = (length != 0ULL) ? cellul.find(&(CatenaFinitaCfg){.src = at,
                                                                                  .cap = (embed_word)(end - at) + 1u,
                                                                                  .other = args->found,
                                                                                  .other_cap = (embed_word)length + 1u,
                                                                                  .ci = 1})
                                                 : NULL;
        const char *const stop = (hit != NULL) ? hit : end;
        mmgr_line_put_n(args->out, at, (embed_word)(stop - at));
        if (hit == NULL)
        {
            break;
        }
        mmgr_line_put(args->out, args->put);
        at = hit + length;
    }
    mmgr_line_finish(args->out);
}

// `found`, three characters or more, struck from the text that `*struck` contains, as `put`. The code strikes it as it
// is, with its slashes forward, and with them back. Each pass goes into a cell of its own sized to the text, with the
// one before given back. Where the pool refuses a cell, the code lets the text go whole, and nothing that it contained
// goes out unstruck
EMBED_INLINE void cli_strike(const ReportCtx *args)
{
    char **struck = args->struck;
    if (cellul.len(&(CatenaFinitaCfg){.src = args->found, .cap = CLI_POOL_BYTES}) < 3u)
    {
        return;
    }
    char forms[3][CLI_PATH_MAX_LEN];
    for (unsigned int form = 0u; form < 3u; form += 1u)
    {
        memor.cpy(
            &(MemoriaCfg){.dst = forms[form],
                          .src = args->found,
                          .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->found, .cap = CLI_POOL_BYTES}) + 1u});
        if (form != 0u)
        {
            EMBED_CALL(cli_text_size_from.swap, CliTextSizeFromCfg, .text_out = forms[form],
                       .size = cellul.len(&(CatenaFinitaCfg){.src = forms[form], .cap = CLI_POOL_BYTES}),
                       .from = (form == 1u) ? '\\' : '/', .to = (form == 1u) ? '/' : '\\');
        }
        const char *const text = (*struck != NULL) ? *struck : "";
        // every place the form is puts `put` in its stead, a form of at least 3 bytes located at max once in
        // each 3 of the text
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES});
        const unsigned long long capacity =
            length + ((length / 3ULL) * cellul.len(&(CatenaFinitaCfg){.src = args->put, .cap = CLI_POOL_BYTES})) +
            CLI_REPORT_STRUCK_MORE;
        char *const out_cell = g_platform_guard->temporary_buf_alloc(capacity, g_cli_machine_owner);
        VerbaLinea out = mmgr_line_over(out_cell, capacity);
        EMBED_CALL(cli_on_replace, ReportCtx, .text = text, .found = forms[form], .put = args->put, .out = &out);
        g_platform_guard->buf_release(*struck, g_cli_machine_owner);
        *struck = mmgr_line_ok(&out) ? out_cell : NULL;
        if (*struck == NULL)
        {
            g_platform_guard->buf_release(out_cell, g_cli_machine_owner);
        }
    }
}

void cli_report_scrub(const CliReportTextCfg *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = CLI_POOL_BYTES});
    char *struck = g_platform_guard->temporary_buf_alloc(length + 1ULL, g_cli_machine_owner);
    if (struck != NULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = struck, .src = args->text, .bytes = length + 1u});
    }
    if (args->root != NULL)
    {
        EMBED_CALL(cli_strike, ReportCtx, .struck = &struck, .found = args->root, .put = "<project>");
    }
    static const char *const s_homes[2] = {"USERPROFILE", "HOME"};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        char home[CLI_PATH_MAX_LEN];
        if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = s_homes[at],
                       .value_out = home, .capacity = sizeof(home)))
        {
            EMBED_CALL(cli_strike, ReportCtx, .struck = &struck, .found = home, .put = "~");
        }
    }
    static const char *const s_users[2] = {"USERNAME", "USER"};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        char name[CLI_NAME_MAX_LEN];
        if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = s_users[at],
                        .value_out = name, .capacity = sizeof(name)))
        {
            continue;
        }
        static const char *const s_slashes[2] = {"\\", "/"};
        for (unsigned int slash = 0u; slash < 2u; slash += 1u)
        {
            char found[CLI_NAME_MAX_LEN + 4u];
            char put[16];
            VerbaLinea line = {found, sizeof(found), 0ULL};
            mmgr_line_put(&line, s_slashes[slash]);
            mmgr_line_put(&line, name);
            mmgr_line_put(&line, s_slashes[slash]);
            mmgr_line_finish(&line);
            VerbaLinea user = {put, sizeof(put), 0ULL};
            mmgr_line_put(&user, s_slashes[slash]);
            mmgr_line_put(&user, "<user>");
            mmgr_line_put(&user, s_slashes[slash]);
            mmgr_line_finish(&user);
            EMBED_CALL(cli_strike, ReportCtx, .struck = &struck, .found = found, .put = put);
        }
    }
    mmgr_line_put(args->out, (struck != NULL) ? struck : "");
    g_platform_guard->buf_release(struck, g_cli_machine_owner);
}

void cli_report_fingerprint(const CliReportCategoryTextCfg *args)
{
    unsigned long long hash = 0xcbf29ce484222325ULL;
    for (const char *at = args->category; at[0] != '\0'; at += 1)
    {
        hash = (hash ^ (unsigned char)at[0]) * 0x100000001b3ULL;
    }
    for (const char *at = args->text; at[0] != '\0'; at += 1)
    {
        // Explicit cast reads the byte as its code point
        if (!(ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)at[0]})))
        {
            hash = (hash ^ (unsigned char)at[0]) * 0x100000001b3ULL;
        }
    }
    VerbaLinea line = {args->out_capacity, 17u, 0ULL};
    mmgr_line_hex(&line, hash, 16u);
    mmgr_line_finish(&line);
}

static void cli_report_save_run(const CliReportTextCfg *args)
{
    char *const line_cell = g_platform_guard->temporary_buf_alloc(CLI_REPORT_ERROR, g_cli_machine_owner);
    if (line_cell == NULL)
    {
        return;
    }
    VerbaLinea line = {line_cell, CLI_REPORT_ERROR, 0ULL};
    EMBED_CALL(cli_report_text.scrub, CliReportTextCfg, .text = args->text, .root = args->root, .out = &line);
    // an error stored is its first CLI_REPORT_ERROR bytes at max
    line.at = (line.at < CLI_REPORT_ERROR) ? line.at : (CLI_REPORT_ERROR - 1u);
    line.out[(line.at < line.capacity) ? line.at : (line.capacity - 1u)] = '\0';
    const CarcerMovableEntry *const stored = g_platform_guard->movable_buf_alloc(line.at + 1ULL, g_cli_machine_owner);
    if (stored != NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = stored, .offset = 0ULL, .src = line.out, .bytes = line.at + 1ULL});
    }
    g_platform_guard->buf_release(line_cell, g_cli_machine_owner);
    if (stored == NULL)
    {
        return;
    }
    if (!s_errors_positioned)
    {
        s_errors = (const CarcerMovableEntry **)(void *)EMBED_CALL(cli_rings.part, CliRingsPartCfg,
                                                                   .part = CLI_RINGS_REPORT_ERRORS);
        s_errors_positioned = anularis.init(&(AnularisCfg){.ring = &s_errors_ring,
                                                           .buf = (embed_u8 *)(void *)s_errors,
                                                           .capacity = CLI_REPORT_ERRORS_RING_BYTES,
                                                           .segment_count = CLI_REPORT_RETAIN_RING,
                                                           .segment_bytes = sizeof(s_errors[0])});
    }
    // the max retained located, the oldest's cell let go and its segment released
    if (anularis.seg_inflight(&(AnularisCfg){.ring = &s_errors_ring}) == CLI_REPORT_RETAIN_MAX)
    {
        size_t front = 0u;
        (void)anularis.seg_front(&(AnularisCfg){.ring = &s_errors_ring, .out_index = &front});
        (void)g_platform_guard->movable_buf_release(s_errors[front], g_cli_machine_owner);
        anularis.seg_release(&(AnularisCfg){.ring = &s_errors_ring});
    }
    size_t segment = 0u;
    (void)anularis.seg_next(&(AnularisCfg){.ring = &s_errors_ring, .out_index = &segment});
    s_errors[segment] = stored;
    anularis.seg_publish(&(AnularisCfg){.ring = &s_errors_ring});
}

// One call of cli_report_save as a job of the report: its arguments, and its result as the job ends
typedef struct
{
    const CliReportTextCfg *args;
} CliReportJobReportSave;

// the job of cli_report_save, run by the thread that holds the claim of the report
static void cli_report_save_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliReportJobReportSave *const call = (const CliReportJobReportSave *)context;
    cli_report_save_run(call->args);
}

void cli_report_save(const CliReportTextCfg *args)
{
    CliReportJobReportSave call = {args};
    cli_report_run(cli_report_save_job, &call);
}

static void cli_report_recent_run(const CliReportRootOutCfg *args)
{
    if (!s_errors_positioned)
    {
        return;
    }
    size_t front = 0u;
    (void)anularis.seg_front(&(AnularisCfg){.ring = &s_errors_ring, .out_index = &front});
    const size_t count = anularis.seg_inflight(&(AnularisCfg){.ring = &s_errors_ring});
    char *const copied = g_platform_guard->temporary_buf_alloc(CLI_REPORT_ERROR, g_cli_machine_owner);
    for (size_t at = 0u; (copied != NULL) && (at < count); at += 1u)
    {
        const CarcerMovableEntry *const stored = s_errors[MMGR_RING_WRAP(front + at, CLI_REPORT_RETAIN_RING)];
        const unsigned long long length =
            g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){.cell = stored, .offset = 0ULL});
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = stored, .offset = 0ULL, .dst = copied, .bytes = length + 1ULL});
        mmgr_line_put(args->out, (at != 0u) ? "\n\n" : "");
        mmgr_line_put(args->out, copied);
    }
    g_platform_guard->buf_release(copied, g_cli_machine_owner);
}

// One call of cli_report_recent as a job of the report: its arguments, and its result as the job ends
typedef struct
{
    const CliReportRootOutCfg *args;
} CliReportJobReportRecent;

// the job of cli_report_recent, run by the thread that holds the claim of the report
static void cli_report_recent_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliReportJobReportRecent *const call = (const CliReportJobReportRecent *)context;
    cli_report_recent_run(call->args);
}

void cli_report_recent(const CliReportRootOutCfg *args)
{
    CliReportJobReportRecent call = {args};
    cli_report_run(cli_report_recent_job, &call);
}

const char *cli_report_panic_category(const CliReportCfg *args)
{
    for (const char *line = args->trace; line[0] != '\0';)
    {
        const char *stop = line;
        stop += EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = stop, .at = 0ULL,
                           .size = cellul.len(&(CatenaFinitaCfg){.src = stop, .cap = CLI_POOL_BYTES}), .set = "\n");
        char category_buf[CLI_PATH_MAX_LEN];
        VerbaLinea category_line = {category_buf, sizeof(category_buf), 0ULL};
        mmgr_line_put_n(&category_line, line, (unsigned long long)(stop - line));
        mmgr_line_finish(&category_line);
        line = (stop[0] != '\0') ? (stop + 1) : stop;
        if (cellul.find(&(CatenaFinitaCfg){
                .src = category_buf, .cap = CLI_POOL_BYTES, .other = "tabvla_lib::", .other_cap = CLI_POOL_BYTES}) !=
            NULL)
        {
            return "ui";
        }
        if ((cellul.find(&(CatenaFinitaCfg){
                 .src = category_buf, .cap = CLI_POOL_BYTES, .other = "impero::cli::", .other_cap = CLI_POOL_BYTES}) !=
             NULL) ||
            (cellul.find(&(CatenaFinitaCfg){
                 .src = category_buf, .cap = CLI_POOL_BYTES, .other = "impero::main", .other_cap = CLI_POOL_BYTES}) !=
             NULL))
        {
            return "cli";
        }
        if ((cellul.find(&(CatenaFinitaCfg){
                 .src = category_buf, .cap = CLI_POOL_BYTES, .other = "impero::", .other_cap = CLI_POOL_BYTES}) !=
             NULL) &&
            (cellul.find(&(CatenaFinitaCfg){.src = category_buf,
                                            .cap = CLI_POOL_BYTES,
                                            .other = "impero::report::",
                                            .other_cap = CLI_POOL_BYTES}) == NULL))
        {
            return "library";
        }
    }
    return "unknown";
}
