// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// report.c: whether errors file on their own, stored in settings.json in orior's own folder with the window's own
// settings kept as they are. Also what identifies the reporter, struck from a report, an error's fingerprint, and the
// run's recent errors
#include "report.h"
#include "../job_ring/job_ring.h"
#include "embed_types.h"
#include "../command_line/command_line_base_calls.h"

#include "../pool/pool.h"
#include "../command_line/rings.h"
#include "../messages/messages.h"
#include "../json_tree/json_tree.h"
#include "../text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "memoria_anularis/memoria_anularis.h"

// The jobs of the reports, on a claim and job ring of their own
static JobRing s_report_jobs = JOB_RING_INIT(s_report_jobs);

// `run` with `context` run as one job of the reports
static void report_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_report_jobs, run, context);
}

// the latest errors kept for a report that requests them, and the max bytes of each. The nodes and the bytes of texts
// that a tree of the settings keeps over for the answer, beyond its copy of the settings. Also the extra bytes that the
// code takes for the written settings and a struck text
#define REPORT_ERROR (1u << 16u)
#define REPORT_ANSWER_NODES 4u
#define REPORT_ANSWER_TEXT 64ULL
#define REPORT_STRUCK_MORE 64ULL

// the run's recent errors, movable cells each of its error's bytes with their end. They are the segments of MMgr's
// ring, which only a job of the reports reads and writes. The code lays the ring out over its part of the rings block
// at the first error. Its segments are a power of two over the max kept
EMBED_STATIC_ASSERT(MMGR_RING_POW2(REPORT_RETAIN_RING) && (REPORT_RETAIN_RING >= REPORT_RETAIN_MAX),
                    "the errors ring's segments are a power of two over the errors retained");
static mmgr_ring s_errors_ring;
static const CarcerMovableEntry **s_errors;
static int s_errors_positioned;

// settings.json read and written whole, in a job of the reports

int report_category_know(const ReportCategoryTextCfg *args)
{
    static const char *const s_categories[4] = {"library", "cli", "ui", "unknown"};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->category, .other = s_categories[at], .cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

typedef struct
{
    char *path;
    Json *json;
    int copied;
    int *on;
    char character;
    const char *text;
    const char *found;
    const char *put;
    VerbaLinea *out;
    char **struck;
} ReportCtx;
// settings.json's path into `path`, sized for PATH_MAX_LEN: 1, or 0 where impero has no folder of its own
EMBED_INLINE int settings_path(const ReportCtx *args)
{
    char home[PATH_MAX_LEN];
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = home))
    {
        return 0;
    }
    VerbaLinea line = {args->path, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, home);
    mmgr_line_put(&line, "/settings.json");
    return mmgr_line_finish(&line) != 0ULL;
}

// settings.json read, in a job of the reports, into a tree of its own sized to it. Where `copied` is 1, the tree has
// capacity over for a copy of it and the answer. Its object, or JSON_NONE where it is not there or does not read.
// Then the tree keeps capacity for the answer alone where `copied` is 1. The code releases the tree through
// buf_release
EMBED_INLINE unsigned int machine_settings(const ReportCtx *args)
{
    Json *json = args->json;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = json, .node_json_node_pointer = NULL,
               .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    char path[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(settings_path, ReportCtx, .path = path)
                                           ? EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                        .size_pointer = &size, .owner = g_machine_owner)
                                           : NULL;
    // the code reads the file's bytes as its text
    const char *const text = (const char *)bytes;
    const unsigned int tokens =
        (args->copied && (bytes != NULL))
            ? EMBED_CALL(json_tree_text.json_tokens_count, JsonTreeTextCfg, .text = text, .size = size)
            : 0u;
    char why[NAME_MAX_LEN];
    VerbaLinea reason = {why, sizeof(why), 0ULL};
    unsigned int read;
    if (bytes != NULL)
    {
        read =
            EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = json,
                       .text = text, .size = size, .nodes_more = args->copied ? (tokens + REPORT_ANSWER_NODES) : 0u,
                       .text_more = args->copied ? (size + REPORT_ANSWER_TEXT) : 0ULL, .err_msg = &reason,
                       .owner = g_machine_owner);
    }
    else
    {
        read = JSON_NONE;
    }
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_machine_owner);
    const unsigned int root = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                         .node = read, .type = CFG_JSON_OBJECT)
                                  ? read
                                  : JSON_NONE;
    if (args->copied && (root == JSON_NONE))
    {
        g_platform_guard->buf_release(json->node, mmgr_owner_of_buf(platform_pool_series(), json->node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = json,
                   .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
        (void)EMBED_CALL(json_tree_nodes_max.json_reserve, JsonTreeNodesMaxCfg, .json = json,
                         .nodes_max = REPORT_ANSWER_NODES, .text_max = REPORT_ANSWER_TEXT,
                         .owner = g_machine_owner);
    }
    return root;
}

// the reporter's answer: 1 with it into `on`, or 0 where they have not answered
EMBED_INLINE int machine_answer(const ReportCtx *args)
{
    int *on = args->on;
    Json json;
    const unsigned int root = EMBED_CALL(machine_settings, ReportCtx, .json = &json, .copied = 0);
    const unsigned int answer = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                           .object = root, .name = "auto_report");
    const int answered = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json,
                                    .node = answer, .type = CFG_JSON_TRUE) ||
                         EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json,
                                    .node = answer, .type = CFG_JSON_FALSE);
    *on = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json, .node = answer,
                     .type = CFG_JSON_TRUE);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return answered;
}

static int report_auto_run(void)
{
    char none[NAME_MAX_LEN];
    int on = 0;
    return !EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_NO_REPORTS",
                       .value_out = none, .capacity = sizeof(none)) &&
           EMBED_CALL(machine_answer, ReportCtx, .on = &on) && on;
}

// One call of report_auto as a job of the report: its arguments, and its result as the job ends
typedef struct
{
    int result;
} ReportJobReportAuto;

// the job of report_auto, run by the thread that holds the claim of the report
static void report_auto_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ReportJobReportAuto *const call = (ReportJobReportAuto *)context;
    call->result = report_auto_run();
}

int report_auto(void)
{
    ReportJobReportAuto call = {0};
    report_run(report_auto_job, &call);
    return call.result;
}

static int report_prompt_run(void)
{
    int on = 0;
    return EMBED_CALL(machine_answer, ReportCtx, .on = &on);
}

// One call of report_prompt as a job of the report: its arguments, and its result as the job ends
typedef struct
{
    int result;
} ReportJobReportPrompt;

// the job of report_prompt, run by the thread that holds the claim of the report
static void report_prompt_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ReportJobReportPrompt *const call = (ReportJobReportPrompt *)context;
    call->result = report_prompt_run();
}

int report_prompt(void)
{
    ReportJobReportPrompt call = {0};
    report_run(report_prompt_job, &call);
    return call.result;
}

void report_prompt_once(void)
{
    char none[NAME_MAX_LEN];
    if (report_prompt() ||
        EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_NO_REPORTS",
                   .value_out = none, .capacity = sizeof(none)) ||
        !query_terminal_is() || !errors_terminal())
    {
        return;
    }
    // the question that the code asks the reporter once, at installation or on the first run
    const char *const prompt = command_line_message("report.ask-file-errors");
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = prompt,
               .length = cellul.len(&(CatenaFinitaCfg){.src = prompt, .cap = ERR_MSG_MAX_LEN}));
    char answer[NAME_MAX_LEN];
    const unsigned long long length = EMBED_CALL(query_capacity_line_internal.terminal_line_read, QueryCapacityLineCtx,
                                                 .line = answer, .capacity = sizeof(answer));
    if (length == QRY_MEMBER_UNREAD)
    {
        return;
    }
    const char *from = answer;
    from +=
        EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = from, .at = 0ULL,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = from, .cap = POOL_BYTES}), .set = TEXT_WHITE);
    const int on = !((from[0] == 'n') || (from[0] == 'N'));
    char why[PATH_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(report_on.set_auto, ReportOnCfg, .on = on, .err_msg = &err_msg))
    {
        mmgr_line_ch(&err_msg, '\n');
        EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = why,
                   .length = err_msg.at);
    }
}

static int report_set_auto_run(const ReportOnCfg *args)
{
    char path[PATH_MAX_LEN];
    if (!EMBED_CALL(settings_path, ReportCtx, .path = path))
    {
        mmgr_line_put(args->err_msg, command_line_message("report.impero-cannot-find-settings"));
        return 0;
    }
    char folder[PATH_MAX_LEN];
    if (EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = path, .out = folder) &&
        !EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder))
    {
        command_line_message_put(&(MessageCfg){.id = "history.cannot-make",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"folder"},
                                         .values = (const char *const[]){folder},
                                         .count = 1u});
        return 0;
    }
    Json json;
    const unsigned int settings_node = EMBED_CALL(machine_settings, ReportCtx, .json = &json, .copied = 1);
    // the answer first, then the window's own settings as they are
    const unsigned int made =
        EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = &json, .type = CFG_JSON_OBJECT);
    EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = &json, .object = made,
               .name = "auto_report",
               .value = EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = &json,
                                   .type = args->on ? CFG_JSON_TRUE : CFG_JSON_FALSE));
    for (unsigned int member = (settings_node != JSON_NONE) ? json.node[settings_node].first : JSON_NONE;
         member != JSON_NONE; member = json.node[member].next)
    {
        const char *const key = json.text + json.node[member].key;
        if (!cellul.eq(&(CatenaFinitaCfg){.src = key, .other = "auto_report", .cap = POOL_BYTES}))
        {
            EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = &json, .object = made,
                       .name = key,
                       .value = EMBED_CALL(json_tree.json_copy, JsonTreeCfg, .json = &json, .node = member));
        }
    }
    const unsigned long long out_capacity = EMBED_CALL(json_tree_node_out.json_pretty_capacity,
                                                       JsonTreeNodeOutCfg, .json_read = &json, .indent = 2u);
    char *const out_cell = g_platform_guard->temporary_buf_alloc(out_capacity, g_machine_owner);
    VerbaLinea out = mmgr_line_over(out_cell, out_capacity);
    const int begun = out.out != NULL;
    EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = &json, .node = made, .out = &out,
               .indent = 2u, .sorted = 0);
    const int written = begun && !json.full && mmgr_line_ok(&out) &&
                        EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                   .bytes = out.out, .size = out.at);
    g_platform_guard->buf_release(out.out, g_machine_owner);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    if (!written)
    {
        command_line_message_put(&(MessageCfg){.id = "deploy-tar.cannot-write",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"path"},
                                         .values = (const char *const[]){path},
                                         .count = 1u});
    }
    return written;
}

// One call of report_set_auto as a job of the report: its arguments, and its result as the job ends
typedef struct
{
    const ReportOnCfg *args;
    int result;
} ReportJobReportSetAuto;

// the job of report_set_auto, run by the thread that holds the claim of the report
static void report_set_auto_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ReportJobReportSetAuto *const call = (ReportJobReportSetAuto *)context;
    call->result = report_set_auto_run(call->args);
}

int report_set_auto(const ReportOnCfg *args)
{
    ReportJobReportSetAuto call = {args, 0};
    report_run(report_set_auto_job, &call);
    return call.result;
}

// `text` with every `found` in it, ASCII's case aside, put as `put`, into `out`
EMBED_INLINE void on_replace(const ReportCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->found, .cap = POOL_BYTES});
    const char *at = args->text;
    const char *const end = args->text + cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES});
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
EMBED_INLINE void strike(const ReportCtx *args)
{
    char **struck = args->struck;
    if (cellul.len(&(CatenaFinitaCfg){.src = args->found, .cap = POOL_BYTES}) < 3u)
    {
        return;
    }
    char forms[3][PATH_MAX_LEN];
    for (unsigned int form = 0u; form < 3u; form += 1u)
    {
        memor.cpy(
            &(MemoriaCfg){.dst = forms[form],
                          .src = args->found,
                          .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->found, .cap = POOL_BYTES}) + 1u});
        if (form != 0u)
        {
            EMBED_CALL(text_size_from.swap, TextSizeFromCfg, .text_out = forms[form],
                       .size = cellul.len(&(CatenaFinitaCfg){.src = forms[form], .cap = POOL_BYTES}),
                       .from = (form == 1u) ? '\\' : '/', .to = (form == 1u) ? '/' : '\\');
        }
        const char *const text = (*struck != NULL) ? *struck : "";
        // every place the form is puts `put` in its stead, a form of at least 3 bytes located at max once in
        // each 3 of the text
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES});
        const unsigned long long capacity =
            length + ((length / 3ULL) * cellul.len(&(CatenaFinitaCfg){.src = args->put, .cap = POOL_BYTES})) +
            REPORT_STRUCK_MORE;
        char *const out_cell = g_platform_guard->temporary_buf_alloc(capacity, g_machine_owner);
        VerbaLinea out = mmgr_line_over(out_cell, capacity);
        EMBED_CALL(on_replace, ReportCtx, .text = text, .found = forms[form], .put = args->put, .out = &out);
        g_platform_guard->buf_release(*struck, g_machine_owner);
        *struck = mmgr_line_ok(&out) ? out_cell : NULL;
        if (*struck == NULL)
        {
            g_platform_guard->buf_release(out_cell, g_machine_owner);
        }
    }
}

void report_scrub(const ReportTextCfg *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES});
    char *struck = g_platform_guard->temporary_buf_alloc(length + 1ULL, g_machine_owner);
    if (struck != NULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = struck, .src = args->text, .bytes = length + 1u});
    }
    if (args->root != NULL)
    {
        EMBED_CALL(strike, ReportCtx, .struck = &struck, .found = args->root, .put = "<project>");
    }
    static const char *const s_homes[2] = {"USERPROFILE", "HOME"};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        char home[PATH_MAX_LEN];
        if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = s_homes[at],
                       .value_out = home, .capacity = sizeof(home)))
        {
            EMBED_CALL(strike, ReportCtx, .struck = &struck, .found = home, .put = "~");
        }
    }
    static const char *const s_users[2] = {"USERNAME", "USER"};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        char name[NAME_MAX_LEN];
        if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = s_users[at],
                        .value_out = name, .capacity = sizeof(name)))
        {
            continue;
        }
        static const char *const s_slashes[2] = {"\\", "/"};
        for (unsigned int slash = 0u; slash < 2u; slash += 1u)
        {
            char found[NAME_MAX_LEN + 4u];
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
            EMBED_CALL(strike, ReportCtx, .struck = &struck, .found = found, .put = put);
        }
    }
    mmgr_line_put(args->out, (struck != NULL) ? struck : "");
    g_platform_guard->buf_release(struck, g_machine_owner);
}

void report_fingerprint(const ReportCategoryTextCfg *args)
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

static void report_save_run(const ReportTextCfg *args)
{
    char *const line_cell = g_platform_guard->temporary_buf_alloc(REPORT_ERROR, g_machine_owner);
    if (line_cell == NULL)
    {
        return;
    }
    VerbaLinea line = {line_cell, REPORT_ERROR, 0ULL};
    EMBED_CALL(machine_report_text.scrub, ReportTextCfg, .text = args->text, .root = args->root, .out = &line);
    // an error stored is its first REPORT_ERROR bytes at max
    line.at = (line.at < REPORT_ERROR) ? line.at : (REPORT_ERROR - 1u);
    line.out[(line.at < line.capacity) ? line.at : (line.capacity - 1u)] = '\0';
    const CarcerMovableEntry *const stored = g_platform_guard->movable_buf_alloc(line.at + 1ULL, g_machine_owner);
    if (stored != NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = stored, .offset = 0ULL, .src = line.out, .bytes = line.at + 1ULL});
    }
    g_platform_guard->buf_release(line_cell, g_machine_owner);
    if (stored == NULL)
    {
        return;
    }
    if (!s_errors_positioned)
    {
        s_errors = (const CarcerMovableEntry **)(void *)EMBED_CALL(command_line_rings.part, RingsPartCfg,
                                                                   .part = RINGS_REPORT_ERRORS);
        s_errors_positioned = anularis.init(&(AnularisCfg){.ring = &s_errors_ring,
                                                           .buf = (embed_u8 *)(void *)s_errors,
                                                           .capacity = REPORT_ERRORS_RING_BYTES,
                                                           .segment_count = REPORT_RETAIN_RING,
                                                           .segment_bytes = sizeof(s_errors[0])});
    }
    // the max retained located, the oldest's cell let go and its segment released
    if (anularis.seg_inflight(&(AnularisCfg){.ring = &s_errors_ring}) == REPORT_RETAIN_MAX)
    {
        size_t front = 0u;
        (void)anularis.seg_front(&(AnularisCfg){.ring = &s_errors_ring, .out_index = &front});
        (void)g_platform_guard->movable_buf_release(s_errors[front], g_machine_owner);
        anularis.seg_release(&(AnularisCfg){.ring = &s_errors_ring});
    }
    size_t segment = 0u;
    (void)anularis.seg_next(&(AnularisCfg){.ring = &s_errors_ring, .out_index = &segment});
    s_errors[segment] = stored;
    anularis.seg_publish(&(AnularisCfg){.ring = &s_errors_ring});
}

// One call of report_save as a job of the report: its arguments, and its result as the job ends
typedef struct
{
    const ReportTextCfg *args;
} ReportJobReportSave;

// the job of report_save, run by the thread that holds the claim of the report
static void report_save_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const ReportJobReportSave *const call = (const ReportJobReportSave *)context;
    report_save_run(call->args);
}

void report_save(const ReportTextCfg *args)
{
    ReportJobReportSave call = {args};
    report_run(report_save_job, &call);
}

static void report_recent_run(const ReportRootOutCfg *args)
{
    if (!s_errors_positioned)
    {
        return;
    }
    size_t front = 0u;
    (void)anularis.seg_front(&(AnularisCfg){.ring = &s_errors_ring, .out_index = &front});
    const size_t count = anularis.seg_inflight(&(AnularisCfg){.ring = &s_errors_ring});
    char *const copied = g_platform_guard->temporary_buf_alloc(REPORT_ERROR, g_machine_owner);
    for (size_t at = 0u; (copied != NULL) && (at < count); at += 1u)
    {
        const CarcerMovableEntry *const stored = s_errors[MMGR_RING_WRAP(front + at, REPORT_RETAIN_RING)];
        const unsigned long long length =
            g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){.cell = stored, .offset = 0ULL});
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = stored, .offset = 0ULL, .dst = copied, .bytes = length + 1ULL});
        mmgr_line_put(args->out, (at != 0u) ? "\n\n" : "");
        mmgr_line_put(args->out, copied);
    }
    g_platform_guard->buf_release(copied, g_machine_owner);
}

// One call of report_recent as a job of the report: its arguments, and its result as the job ends
typedef struct
{
    const ReportRootOutCfg *args;
} ReportJobReportRecent;

// the job of report_recent, run by the thread that holds the claim of the report
static void report_recent_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const ReportJobReportRecent *const call = (const ReportJobReportRecent *)context;
    report_recent_run(call->args);
}

void report_recent(const ReportRootOutCfg *args)
{
    ReportJobReportRecent call = {args};
    report_run(report_recent_job, &call);
}

const char *report_panic_category(const ReportCfg *args)
{
    for (const char *line = args->trace; line[0] != '\0';)
    {
        const char *stop = line;
        stop += EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = stop, .at = 0ULL,
                           .size = cellul.len(&(CatenaFinitaCfg){.src = stop, .cap = POOL_BYTES}), .set = "\n");
        char category_buf[PATH_MAX_LEN];
        VerbaLinea category_line = {category_buf, sizeof(category_buf), 0ULL};
        mmgr_line_put_n(&category_line, line, (unsigned long long)(stop - line));
        mmgr_line_finish(&category_line);
        line = (stop[0] != '\0') ? (stop + 1) : stop;
        if (cellul.find(&(CatenaFinitaCfg){
                .src = category_buf, .cap = POOL_BYTES, .other = "tabvla_lib::", .other_cap = POOL_BYTES}) !=
            NULL)
        {
            return "ui";
        }
        if ((cellul.find(&(CatenaFinitaCfg){
                 .src = category_buf, .cap = POOL_BYTES, .other = "impero::cli::", .other_cap = POOL_BYTES}) !=
             NULL) ||
            (cellul.find(&(CatenaFinitaCfg){
                 .src = category_buf, .cap = POOL_BYTES, .other = "impero::main", .other_cap = POOL_BYTES}) !=
             NULL))
        {
            return "cli";
        }
        if ((cellul.find(&(CatenaFinitaCfg){
                 .src = category_buf, .cap = POOL_BYTES, .other = "impero::", .other_cap = POOL_BYTES}) !=
             NULL) &&
            (cellul.find(&(CatenaFinitaCfg){.src = category_buf,
                                            .cap = POOL_BYTES,
                                            .other = "impero::report::",
                                            .other_cap = POOL_BYTES}) == NULL))
        {
            return "library";
        }
    }
    return "unknown";
}
