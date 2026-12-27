// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// at_terminal_tests.c: the tree's tests run at the terminal and waited for. The code reports each failed test with the
// first line that it printed, and each file's coverage and the counts. It refuses a run that ran no test or failed one.
// Also the settings that a file or a folder syncs, taken in: each named file and setting, or every one that differs.
// Last, an import undone
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../machine/settings_sync.h"
#include "../tests/test_runs.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "at_terminal.h"
#include "embed_types.h"

// Lines that a run prints, kept in a buffer through the run: the line grown to them, and how many the buffer holds
typedef struct
{
    PlatformText line;
    unsigned long long lines;
} CliTestLines;
// the max files and settings that one import takes, and the max bytes of the lines that a run's failed tests or its
// coverage print. Also the max bytes of the synced settings, written as their differences or as an import
#define CLI_AT_TERMINAL_ALLOCATED 4096u
#define CLI_AT_TERMINAL_LINES (1u << 20u)
#define CLI_AT_TERMINAL_TRANSFERRED (8ULL << 20u)

// What one run of tests reported, a record of the call that runs it. That is the failed tests and the coverage,
// each a line, and the counts once it finishes. Then whether the counts are good, and whether it finished, an atomic
// word that the thread of the events stores after the rest. The waiter waits on the wake
typedef struct
{
    CliTestLines failed;
    CliTestLines covered;
    char counts[4096];
    unsigned long long counts_used;
    int good;
    embed_atomic_u32 done;
    Wake wake;
} CliTestsReport;

typedef struct
{
    CliTestLines *lines;
    const char *text;
    unsigned long long size;
    VerbaLinea *into;
    const Json *json;
    unsigned int node;
    const char *name;
    unsigned int done;
    Json *json_out;
    PlatformText *grown;
    CliTestsReport *report;
} AtTerminalTestsCtx;
// `size` bytes of `text` put after the lines buffered, a line of its own, a line past the max the lines contain left
// out
EMBED_INLINE void tests_line_append(const AtTerminalTestsCtx *args)
{
    CliTestLines *lines = args->lines;
    if (platform_text_size(&lines->line) + args->size + 1ULL > CLI_AT_TERMINAL_LINES)
    {
        return;
    }
    mmgr_line_put(&lines->line.line, (lines->lines > 0ULL) ? "\n" : "");
    mmgr_line_put_n(&lines->line.line, args->text, args->size);
    lines->lines += 1ULL;
}

// the line of the lines buffered begun, grown to them up to the max they hold
EMBED_INLINE void tests_lines_begin(const AtTerminalTestsCtx *args)
{
    CliTestLines *lines = args->lines;
    platform_text_begun(&lines->line, CLI_AT_TERMINAL_LINES + 1ULL, platform_place_g_command_line_owner,
                        PLATFORM_TIER_TEMPORARY);
    lines->lines = 0ULL;
}

// the buffered lines written into `into`, with a line's end after them where the buffer holds any, and their cell given
// back
EMBED_INLINE void tests_lines_write(const AtTerminalTestsCtx *args)
{
    if (mmgr_line_ok(&args->lines->line.line) && (args->lines->lines > 0ULL))
    {
        (void)mmgr_line_put_n(args->into, args->lines->line.cell, platform_text_size(&args->lines->line));
        mmgr_line_ch(args->into, '\n');
    }
    platform_text_ended(&args->lines->line);
    args->lines->lines = 0ULL;
}

// a whole number member of `node` in `json`, 0 where it has none
EMBED_INLINE unsigned long long tests_integer(const AtTerminalTestsCtx *args)
{
    const Json *json = args->json;
    unsigned int node = args->node;
    const char *name = args->name;
    const unsigned int member =
        EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json, .object = node, .name = name);
    unsigned long long value = 0ULL;
    const char *const digits = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                          .node = member, .type = CFG_JSON_NUMBER)
                                   ? json->text + json->node[member].text
                                   : "";
    value = EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = digits, .at = 0ULL,
                       .size = cellul.len(&(CatenaFinitaCfg){.src = digits, .cap = POOL_BYTES}), .end = EMBED_NULL);
    return value;
}

// the counts of a run's end written, `{passed} passed, {failed} failed, {skipped} skipped in {seconds} s`, the
// seconds to a tenth, and what it printed after a colon where it printed anything
EMBED_INLINE void tests_counts(const AtTerminalTestsCtx *args)
{
    const Json *json = args->json;
    VerbaLinea line = {args->report->counts, EMBED_SIZEOF(args->report->counts), 0ULL};
    const unsigned long long passed = EMBED_CALL(tests_integer, AtTerminalTestsCtx, .report = args->report,
                                                 .json = json, .node = args->done, .name = "passed");
    const unsigned long long failed = EMBED_CALL(tests_integer, AtTerminalTestsCtx, .report = args->report,
                                                 .json = json, .node = args->done, .name = "failed");
    const unsigned long long skipped = EMBED_CALL(tests_integer, AtTerminalTestsCtx, .report = args->report,
                                                  .json = json, .node = args->done, .name = "skipped");
    const unsigned int seconds = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                            .object = args->done, .name = "seconds");
    const char *const written = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                           .node = seconds, .type = CFG_JSON_NUMBER)
                                    ? json->text + json->node[seconds].text
                                    : "0";
    // the seconds to a tenth: the whole seconds, then the tenths rounded from the hundredths
    unsigned long long whole = 0ULL;
    unsigned long long at = 0ULL;
    whole = EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = written, .at = 0ULL,
                       .size = cellul.len(&(CatenaFinitaCfg){.src = written, .cap = POOL_BYTES}), .end = &at);
    unsigned long long tenths = 0ULL;
    if (written[at] == '.')
    {
        // Explicit cast reads the byte as its code point
        const unsigned long long tenth =
            (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)written[at + 1u]}))
                ? (unsigned long long)(written[at + 1u] - '0')
                : 0ULL;
        const int up =
            (tenth < 10ULL) && (written[at + 1u] != '\0') && (written[at + 2u] >= '5') && (written[at + 2u] <= '9');
        tenths = tenth + (up ? 1ULL : 0ULL);
    }
    whole += tenths / 10ULL;
    command_line_message_put(
        &(MessageCfg){.id = "at-terminal-tests.counts",
                      .out = &line,
                      .number_names = (const char *const[]){"passed", "failed", "skipped", "seconds", "tenths"},
                      .numbers = (const unsigned long long[]){passed, failed, skipped, whole, tenths % 10ULL},
                      .number_count = 5u});
    unsigned long long size = 0ULL;
    const char *const err_text =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                      .object = args->done, .name = "message"),
                   .length_pointer = &size);
    if ((err_text != EMBED_NULL) && (size > 0ULL))
    {
        mmgr_line_put(&line, ": ");
        mmgr_line_put_n(&line, err_text, size);
    }
    args->report->counts_used = mmgr_line_ok(&line) ? line.at : 0ULL;
    args->report->good = (failed == 0ULL) && (passed + skipped > 0ULL);
}

// what a run reports, taken and read into a tree of its size, given back after. That is a failed test, a file's
// coverage, and the counts at its end
static void tests_event(const EachJsonSizeCfg *args)
{
    // Explicit cast reads the context of the sink as the report of the run
    CliTestsReport *const report = (CliTestsReport *)args->context;
    unsigned long long size = args->size;
    Json tree;
    Json *const json = &tree;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    char quiet[256];
    VerbaLinea ignored = {quiet, EMBED_SIZEOF(quiet), 0ULL};
    const unsigned int root = EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg,
                                         .json = json, .text = args->json, .size = size, .nodes_more = 0u,
                                         .text_more = 0ULL, .err_msg = &ignored, .owner = g_command_line_owner);
    const char *const type = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = json, .object = root, .name = "type"),
                                        .length_pointer = EMBED_NULL);
    const char *const what = (type != EMBED_NULL) ? type : "";
    if (cellul.eq(&(CatenaFinitaCfg){.src = what, .other = "result", .cap = POOL_BYTES}))
    {
        const unsigned int outcome = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                                .object = root, .name = "outcome");
        const char *const how = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                           .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                              .json_read = json, .object = outcome, .name = "outcome"),
                                           .length_pointer = EMBED_NULL);
        if ((how != EMBED_NULL) && (cellul.eq(&(CatenaFinitaCfg){.src = how, .other = "failed", .cap = POOL_BYTES})))
        {
            char line[8192];
            VerbaLinea failed = {line, EMBED_SIZEOF(line), 0ULL};
            unsigned long long message_size = 0ULL;
            const char *const id =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                           .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                              .object = outcome, .name = "id"),
                           .length_pointer = EMBED_NULL);
            const char *const message =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                           .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                              .object = outcome, .name = "message"),
                           .length_pointer = &message_size);
            const char *const output = (message != EMBED_NULL) ? message : "";
            unsigned long long first = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = output,
                                                  .at = 0ULL, .size = message_size, .set = "\n");
            first -= ((first > 0ULL) && (output[first - 1ULL] == '\r')) ? 1ULL : 0ULL;
            mmgr_line_put(&failed, "FAILED ");
            mmgr_line_put(&failed, (id != EMBED_NULL) ? id : "");
            mmgr_line_put(&failed, ": ");
            mmgr_line_put_n(&failed, output, first);
            EMBED_CALL(tests_line_append, AtTerminalTestsCtx, .report = report, .lines = &report->failed, .text = line,
                       .size = mmgr_line_ok(&failed) ? failed.at : 0ULL);
        }
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = what, .other = "coverage", .cap = POOL_BYTES}))
    {
        const unsigned int files = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                              .object = root, .name = "files");
        for (unsigned int file = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                            .node = files, .type = CFG_JSON_ARRAY)
                                     ? json->node[files].first
                                     : JSON_NONE;
             file != JSON_NONE; file = json->node[file].next)
        {
            const unsigned int run_result = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                       .json_read = json, .object = file, .name = "ran");
            const unsigned int missed = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                                   .object = file, .name = "missed");
            const unsigned int ran_count = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg,
                                                      .json_read = json, .node = run_result, .type = CFG_JSON_ARRAY)
                                               ? json->node[run_result].count
                                               : 0u;
            const unsigned int missed_count = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg,
                                                         .json_read = json, .node = missed, .type = CFG_JSON_ARRAY)
                                                  ? json->node[missed].count
                                                  : 0u;
            const char *const name =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                           .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                              .object = file, .name = "file"),
                           .length_pointer = EMBED_NULL);
            char line[PATH_MAX_LEN + 64u];
            VerbaLinea covered = {line, EMBED_SIZEOF(line), 0ULL};
            command_line_message_put(
                &(MessageCfg){.id = "at-terminal-tests.lines-ran",
                              .out = &covered,
                              .names = (const char *const[]){"name"},
                              .values = (const char *const[]){(name != EMBED_NULL) ? name : ""},
                              .count = 1u,
                              .number_names = (const char *const[]){"ran_count", "missed_count"},
                              .numbers = (const unsigned long long[]){(unsigned long long)(ran_count),
                                                                      (unsigned long long)(ran_count + missed_count)},
                              .number_count = 2u});
            EMBED_CALL(tests_line_append, AtTerminalTestsCtx, .report = report, .lines = &report->covered, .text = line,
                       .size = mmgr_line_ok(&covered) ? covered.at : 0ULL);
        }
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = what, .other = "done", .cap = POOL_BYTES}))
    {
        EMBED_CALL(tests_counts, AtTerminalTestsCtx, .report = report, .json = json, .done = root);
        EMBED_ATOMIC_STORE(&report->done, 1u);
        EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &report->wake);
    }
    g_platform_guard->buf_release(json->node, mmgr_owner_of_buf(platform_pool_series(), json->node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
}

int cli_at_terminal_tests(const CliAtTerminalRootCfg *args)
{
    const char *root = args->root;
    const char *const *supplied = args->supplied;
    unsigned int count = args->count;
    int cover = args->cover;
    VerbaLinea *err_msg = args->err_msg;
    CliTestsReport record = {.counts_used = 0ULL, .good = 0, .wake = WAKE_INIT};
    CliTestsReport *const report = &record;
    EMBED_ATOMIC_STORE(&report->done, 0u);
    EMBED_CALL(tests_lines_begin, AtTerminalTestsCtx, .report = report, .lines = &report->failed);
    EMBED_CALL(tests_lines_begin, AtTerminalTestsCtx, .report = report, .lines = &report->covered);
    const CliJsonSink sink = {tests_event, report};
    unsigned long long run = 0ULL;
    if (!EMBED_CALL(cli_test_runs_root.start, CliTestRunsRootCfg, .root = root, .supplied = supplied, .count = count,
                    .parallel = 1, .cover = cover, .sink = sink, .number = &run, .err_msg = err_msg))
    {
        platform_text_ended(&report->failed.line);
        report->failed.lines = 0ULL;
        platform_text_ended(&report->covered.line);
        report->covered.lines = 0ULL;
        return 0;
    }
    unsigned int wake_seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &report->wake);
    while (!EMBED_ATOMIC_LOAD(&report->done))
    {
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &report->wake, .seen = wake_seen);
        wake_seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &report->wake);
    }
    VerbaLinea *const into = report->good ? args->out : err_msg;
    EMBED_CALL(tests_lines_write, AtTerminalTestsCtx, .report = report, .lines = &report->failed, .into = into);
    EMBED_CALL(tests_lines_write, AtTerminalTestsCtx, .report = report, .lines = &report->covered, .into = into);
    mmgr_line_put_n(into, report->counts, report->counts_used);
    const int good = report->good;
    return good;
}

// what the line `grown` wrote, read into `json`, a tree of its size, and the line ended. The tree's root, or
// JSON_NONE with an empty tree where the code could not parse the text or its tree
EMBED_INLINE unsigned int tests_tree_get(const AtTerminalTestsCtx *args)
{
    Json *json = args->json_out;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    char quiet[256];
    VerbaLinea ignored = {quiet, EMBED_SIZEOF(quiet), 0ULL};
    const unsigned int root =
        mmgr_line_ok(&args->grown->line)
            ? EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = json,
                         .text = args->grown->cell, .size = platform_text_size(args->grown), .nodes_more = 0u,
                         .text_more = 0ULL, .err_msg = &ignored, .owner = g_command_line_owner)
            : JSON_NONE;
    platform_text_ended(args->grown);
    return root;
}

// the import of `args` with the settings it reads in `there`, a cell of the call: 1, or 0 with why given
static int at_terminal_alloc_into(const CliAtTerminalCountCfg *args, CliTransferred *there)
{
    const char *home = args->home;
    const char *from = args->from;
    unsigned int count = args->count;
    VerbaLinea *out = args->out;
    VerbaLinea *err_msg = args->err_msg;
    if (!EMBED_CALL(cli_settings_sync_from.read, CliSettingsSyncFromCfg, .from = from, .there_out = there,
                    .err_msg = err_msg))
    {
        return 0;
    }
    PlatformText differences;
    platform_text_begun(&differences, CLI_AT_TERMINAL_TRANSFERRED, platform_place_g_command_line_owner,
                        PLATFORM_TIER_TEMPORARY);
    EMBED_CALL(cli_settings_sync_home.differences, CliSettingsSyncHomeCfg, .home = home, .there = there,
               .out = &differences.line);
    Json tree;
    Json *const json = &tree;
    const unsigned int all = EMBED_CALL(tests_tree_get, AtTerminalTestsCtx, .json_out = json, .grown = &differences);
    // a place and a key are each a node of the differences: as many as their nodes, and settings.json, contain them
    const unsigned int capacity =
        ((json->nodes + 1u) < CLI_AT_TERMINAL_ALLOCATED) ? (json->nodes + 1u) : CLI_AT_TERMINAL_ALLOCATED;
    const char **const chosen_positions =
        g_platform_guard->temporary_buf_alloc(2ULL * capacity * EMBED_SIZEOF(const char *), g_command_line_owner);
    if (chosen_positions == EMBED_NULL)
    {
        g_platform_guard->buf_release(json->node, mmgr_owner_of_buf(platform_pool_series(), json->node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = json,
                   .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
        mmgr_line_put(err_msg, command_line_message("at-terminal-tests.not-enough-memory-list"));
        return 0;
    }
    const char **const chosen_keys = chosen_positions + capacity;
    unsigned int positions = 0u;
    unsigned int keys = 0u;
    for (unsigned int one = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = all,
                                       .type = CFG_JSON_ARRAY)
                                ? json->node[all].first
                                : JSON_NONE;
         one != JSON_NONE; one = json->node[one].next)
    {
        const char *const place =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                          .object = one, .name = "place"),
                       .length_pointer = EMBED_NULL);
        const char *const how = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                           .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                              .json_read = json, .object = one, .name = "how"),
                                           .length_pointer = EMBED_NULL);
        int required = (count == 0u);
        {
            unsigned int at = 0u;
            while (!required && (place != EMBED_NULL) && (at < count))
            {
                required = (cellul.eq(&(CatenaFinitaCfg){.src = args->chosen[at], .other = place, .cap = POOL_BYTES}));
                at += 1u;
            }
        }
        if ((place != EMBED_NULL) && (how != EMBED_NULL) &&
            (!cellul.eq(&(CatenaFinitaCfg){.src = how, .other = "here", .cap = POOL_BYTES})) &&
            (!cellul.eq(&(CatenaFinitaCfg){.src = place, .other = "settings.json", .cap = POOL_BYTES})) && required &&
            (positions < capacity))
        {
            chosen_positions[positions] = place;
            positions += 1u;
        }
        const unsigned int settings = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                                 .object = one, .name = "settings");
        for (unsigned int setting = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                               .node = settings, .type = CFG_JSON_ARRAY)
                                        ? json->node[settings].first
                                        : JSON_NONE;
             setting != JSON_NONE; setting = json->node[setting].next)
        {
            const char *const key =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                           .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                              .object = setting, .name = "key"),
                           .length_pointer = EMBED_NULL);
            int named = (count == 0u);
            unsigned int at = 0u;
            while (!named && (key != EMBED_NULL) && (at < count))
            {
                named = (cellul.eq(&(CatenaFinitaCfg){.src = args->chosen[at], .other = key, .cap = POOL_BYTES}));
                at += 1u;
            }
            if ((key != EMBED_NULL) && named && (keys < capacity))
            {
                chosen_keys[keys] = key;
                keys += 1u;
            }
        }
    }
    if ((keys > 0u) && (positions < capacity))
    {
        chosen_positions[positions] = "settings.json";
        positions += 1u;
    }
    int done = 1;
    if (positions == 0u)
    {
        command_line_message_put(&(MessageCfg){.id = "at-terminal-tests.contains-settings-machine",
                                               .out = out,
                                               .names = (const char *const[]){"from"},
                                               .values = (const char *const[]){from},
                                               .count = 1u});
    }
    else
    {
        PlatformText allocating;
        platform_text_begun(&allocating, CLI_AT_TERMINAL_TRANSFERRED, platform_place_g_command_line_owner,
                            PLATFORM_TIER_TEMPORARY);
        done = EMBED_CALL(cli_settings_sync_home.take, CliSettingsSyncHomeCfg, .home = home, .from = from,
                          .there = there, .positions = chosen_positions, .count = positions, .keys = chosen_keys,
                          .key_count = keys, .out = &allocating.line, .err_msg = err_msg);
        Json consumed_tree;
        const unsigned int consumed =
            EMBED_CALL(tests_tree_get, AtTerminalTestsCtx, .json_out = &consumed_tree, .grown = &allocating);
        if (done)
        {
            const unsigned int files = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                  .json_read = &consumed_tree, .object = consumed, .name = "files");
            const unsigned int reserved = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg,
                                                     .json_read = &consumed_tree, .node = files, .type = CFG_JSON_ARRAY)
                                              ? consumed_tree.node[files].count
                                              : 0u;
            unsigned long long id_size = 0ULL;
            const char *const id =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &consumed_tree,
                           .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                              .json_read = &consumed_tree, .object = consumed, .name = "id"),
                           .length_pointer = &id_size);
            command_line_message_put(&(MessageCfg){.id = (reserved == 1u) ? "at-terminal-tests.imported-file"
                                                                          : "at-terminal-tests.imported-files",
                                                   .out = out,
                                                   .names = (const char *const[]){"from", "id"},
                                                   .values = (const char *const[]){from, (id != EMBED_NULL) ? id : ""},
                                                   .sizes = (const unsigned long long[]){MESSAGE_WHOLE, id_size},
                                                   .count = 2u,
                                                   .number_names = (const char *const[]){"count"},
                                                   .numbers = (const unsigned long long[]){reserved},
                                                   .number_count = 1u});
        }
        g_platform_guard->buf_release(consumed_tree.node,
                                      mmgr_owner_of_buf(platform_pool_series(), consumed_tree.node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&consumed_tree),
                   .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    }
    g_platform_guard->buf_release(chosen_positions, g_command_line_owner);
    g_platform_guard->buf_release(json->node, mmgr_owner_of_buf(platform_pool_series(), json->node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return done;
}

int cli_at_terminal_alloc(const CliAtTerminalCountCfg *args)
{
    // the settings that the import reads, a cell of this call
    CliTransferred *const there = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*there), g_command_line_owner);
    if (there == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("at-terminal-tests.cell-settings-import-read"));
        return 0;
    }
    // the read of the settings takes an empty record, each place and value EMBED_NULL
    memor.set(&(MemoriaCfg){.dst = there, .val = 0, .bytes = EMBED_SIZEOF(*there)});
    const int done = at_terminal_alloc_into(args, there);
    g_platform_guard->buf_release(there, g_command_line_owner);
    return done;
}

int cli_at_terminal_undo(const CliAtTerminalCfg *args)
{
    const char *home = args->home;
    const char *id = args->id;
    VerbaLinea *out = args->out;
    VerbaLinea *err_msg = args->err_msg;
    PlatformText allocating;
    platform_text_begun(&allocating, CLI_AT_TERMINAL_TRANSFERRED, platform_place_g_command_line_owner,
                        PLATFORM_TIER_TEMPORARY);
    const int done = EMBED_CALL(cli_settings_sync_home_out.undo, CliSettingsSyncHomeOutCfg, .home = home, .id = id,
                                .out = &allocating.line, .err_msg = err_msg);
    Json tree;
    const unsigned int consumed =
        EMBED_CALL(tests_tree_get, AtTerminalTestsCtx, .json_out = &tree, .grown = &allocating);
    if (done)
    {
        unsigned long long size = 0ULL;
        const char *const from =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &tree,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &tree,
                                          .object = consumed, .name = "from"),
                       .length_pointer = &size);
        command_line_message_put(&(MessageCfg){.id = "at-terminal-tests.import-undone",
                                               .out = out,
                                               .names = (const char *const[]){"from"},
                                               .values = (const char *const[]){(from != EMBED_NULL) ? from : ""},
                                               .sizes = (const unsigned long long[]){size},
                                               .count = 1u});
    }
    g_platform_guard->buf_release(tree.node, mmgr_owner_of_buf(platform_pool_series(), tree.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&tree),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return done;
}
