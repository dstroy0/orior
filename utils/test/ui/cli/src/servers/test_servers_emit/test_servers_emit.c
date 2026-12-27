// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_servers_emit.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/servers/servers_start.c
//
// The source compiles here under a stand-in of the pool's guard, which refuses the cell that a case names
#include "embed_atomic.h"
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/servers/servers_internal.h"
#include "includes/program/command_line/command_line_base.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the temporary cell at count `s_cell_refused` that the pool refuses, none where 0, and whether it refuses each movable
// cell
static unsigned int s_cell_refused;
static unsigned int s_taken;
static int s_movable_refused;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static void *temporary_given(embed_word size, const CellOwner *owner)
{
    s_taken += 1u;
    return (s_taken == s_cell_refused) ? EMBED_NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

static const CarcerMovableEntry *movable_given(embed_word size, const CellOwner *owner)
{
    return s_movable_refused ? EMBED_NULL : g_platform_guard->movable_buf_alloc(size, owner);
}

#define g_platform_guard s_test_guard
#include "ui/cli/src/servers/servers_changed.c"
#include "ui/cli/src/servers/servers_checkers.c"
#include "ui/cli/src/servers/servers_launch.c"
#include "ui/cli/src/servers/servers_messages.c"
#include "ui/cli/src/servers/servers_owners.c"
#include "ui/cli/src/servers/servers_paths.c"
#include "ui/cli/src/servers/servers_plugin_list.c"
#include "ui/cli/src/servers/servers_quiet.c"
#include "ui/cli/src/servers/servers_start.c"
#undef g_platform_guard

static char s_out[1u << 16u];

static char s_events[16][4096];

static unsigned int s_event_count;

static const Json *s_json;

static ServersSink s_sink;

static char s_passed_on[256];

static unsigned long long s_passed_on_at;

static unsigned int s_check_moves;

static unsigned long long s_check_done;

static unsigned long long s_check_total;

// an event received recorded as `event json`
static void event_recorded(const EachEventJsonSizeCfg *args)
{
    if (s_event_count < 16u)
    {
        VerbaLinea line = {s_events[s_event_count], EMBED_SIZEOF(s_events[0]), 0ULL};
        mmgr_line_put(&line, args->event);
        mmgr_line_ch(&line, ' ');
        mmgr_line_put_n(&line, args->json, args->size);
        (void)mmgr_line_finish(&line);
        s_event_count += 1u;
    }
}

// a file's diagnostics passed on, how many counted after those passed on before, a comma between
static void diagnostics_counted(const ServerDiagnosticsCfg *args)
{
    VerbaLinea line = {s_passed_on, EMBED_SIZEOF(s_passed_on), s_passed_on_at};
    mmgr_line_put(&line, (line.at > 0ULL) ? "," : "");
    mmgr_line_decimal(&line, args->count, 1u);
    s_passed_on_at = line.at;
    (void)mmgr_line_finish(&line);
}

// the progress of the tree's check, at its last move
static void check_counted(const ServerCheckCfg *args)
{
    s_check_moves += 1u;
    s_check_done = args->done;
    s_check_total = args->total;
}

// `text` read into the shared tree: its root
static unsigned int text_parsed(const char *text)
{
    unsigned int read = JSON_NONE;
    s_json = cli_unity_parsed(text, CLI_UNITY_LENGTH(text), &read);
    return read;
}

// an edit's JSON at `line`, writing `text`
static void edit_written(VerbaLinea *out, unsigned int line, const char *text)
{
    mmgr_line_put(out, "{\"range\":{\"start\":{\"line\":");
    mmgr_line_decimal(out, line, 1u);
    mmgr_line_put(out, ",\"character\":0},\"end\":{\"line\":");
    mmgr_line_decimal(out, line, 1u);
    mmgr_line_put(out, ",\"character\":1}},\"newText\":\"");
    mmgr_line_put(out, text);
    mmgr_line_put(out, "\"}");
}

// each file's edits a workspace edit lists, `path:text,text` joined by `|`, in s_out
static const char *files_edited(const char *edit)
{
    static char s_written[4096];
    const unsigned int read = text_parsed(edit);
    VerbaLinea written = {s_written, EMBED_SIZEOF(s_written), 0ULL};
    EMBED_CALL(servers_json_tree_out_internal.workspace_edit_get, ServersJsonTreeOutCtx, .json = s_json, .edit = read,
               .tree = EMBED_NULL, .out = &written);
    (void)mmgr_line_finish(&written);
    const unsigned int files = text_parsed(s_written);
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = s_json,
                                          .array = files, .index = at) != JSON_NONE;
         at += 1u)
    {
        const unsigned int file = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                             .json_read = s_json, .array = files, .index = at);
        const unsigned int edits = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = s_json,
                                              .object = file, .name = "edits");
        mmgr_line_put(&out, (at > 0u) ? "|" : "");
        mmgr_line_ch(&out, ':');
        for (unsigned int one = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                               .json_read = s_json, .array = edits, .index = one) != JSON_NONE;
             one += 1u)
        {
            mmgr_line_put(&out, (one > 0u) ? "," : "");
            mmgr_line_put(&out, cli_unity_member_text(EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                                 .json_read = s_json, .array = edits, .index = one),
                                                      "text"));
        }
    }
    (void)mmgr_line_finish(&out);
    return s_out;
}

// the file URI of this platform's sample path, written into `uri`
static void sample_uri(char *uri)
{
#if defined(_WIN32)
    EMBED_CALL(servers_path_uri_internal.uri_get, ServersPathUriCtx, .path = "D:\\t\\a.c", .uri_out = uri);
#else
    EMBED_CALL(servers_path_uri_internal.uri_get, ServersPathUriCtx, .path = "/t/a.c", .uri_out = uri);
#endif
}

// ---- what the sink of a file's diagnostics gets ----

// the calls of the sink, the count and path of the last, its messages joined by `|`, its report, and whether it takes
// the report
static unsigned int s_reports;
static unsigned int s_count;
static char s_shown[PATH_MAX_LEN];
static char s_messages[4096];
static const CarcerMovableEntry *s_report;
static int s_take;
static ServersSink s_emit_sink;

static void diagnostics_recorded(const ServerDiagnosticsCfg *args)
{
    s_reports += 1u;
    s_count = args->count;
    s_report = args->report;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_shown, .src = args->path, .cap = EMBED_SIZEOF(s_shown)});
    VerbaLinea line = {s_messages, EMBED_SIZEOF(s_messages), 0ULL};
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? "|" : "");
        mmgr_line_put_n(&line, args->item[at].message, args->item[at].message_length);
    }
    (void)mmgr_line_finish(&line);
    *args->taken = s_take;
}

// the folder of the cases' files, and a file's path, key and URI in it
static char s_folder[PATH_MAX_LEN];

typedef struct
{
    char path[PATH_MAX_LEN];
    char key[PATH_MAX_LEN];
    char uri[PATH_MAX_LEN];
} EmitFile;

static void file_named(const char *name, EmitFile *file)
{
    VerbaLinea line = {file->path, EMBED_SIZEOF(file->path), 0ULL};
    mmgr_line_put(&line, s_folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    EMBED_CALL(servers_path_uri_internal.uri_get, ServersPathUriCtx, .path = file->path, .uri_out = file->uri);
    EMBED_CALL(servers_path_key_internal.key_get, ServersPathKeyCtx, .path = file->path, .key_out = file->key);
}

// The path a file's diagnostics show where there is no tree: its URI's path, in a static text. Windows writes it with
// `/` where the file's own path has `\`
static const char *uri_path(const EmitFile *file)
{
    static char s_path[PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(lsp_length_uri.path_get, LspLengthUriCfg, .uri = file->uri,
                                .length = CLI_UNITY_LENGTH(file->uri), .path_out = s_path));
    return s_path;
}

// `path` made whole, as a tree that does not hold it shows it, in a static text. Windows gives it its drive and `\`
static const char *full_of(const char *path)
{
    static char s_full[PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = path,
                                .full = s_full, .capacity = EMBED_SIZEOF(s_full)));
    return s_full;
}

// `text` put in `keyed` for the file
static void stored(Keyed *keyed, const EmitFile *file, const char *text)
{
    TEST_ASSERT_TRUE(servers_store_put(&(KeyedKeyAdjacentCfg){.keyed_out = keyed,
                                                              .key = file->key,
                                                              .adjacent_value = file->uri,
                                                              .text = text,
                                                              .size_value = CLI_UNITY_LENGTH(text)}));
}

// the file's diagnostics emitted to the sink: how many times it got a report
static unsigned int emitted(const EmitFile *file)
{
    s_reports = 0u;
    s_count = 0u;
    s_messages[0] = '\0';
    EMBED_CALL(servers_sink_key_internal.emit_file, ServersSinkKeyCtx, .sink = &s_emit_sink, .key = file->key,
               .uri = file->uri);
    return s_reports;
}

// a server's diagnostic of `message` as JSON, on line `line`
static void diagnostic_written(VerbaLinea *out, unsigned int line, const char *message)
{
    mmgr_line_put(out, "{\"range\":{\"start\":{\"line\":");
    mmgr_line_decimal(out, line, 1u);
    mmgr_line_put(out, ",\"character\":0},\"end\":{\"line\":");
    mmgr_line_decimal(out, line, 1u);
    mmgr_line_put(out, ",\"character\":2}},\"severity\":1,\"message\":\"");
    mmgr_line_put(out, message);
    mmgr_line_put(out, "\"}");
}

// the diagnostics of `messages` as a JSON array, in a static text
static const char *diagnostics_of(const char *const *messages, unsigned int count)
{
    static char s_array[8192];
    VerbaLinea line = {s_array, EMBED_SIZEOF(s_array), 0ULL};
    mmgr_line_ch(&line, '[');
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? "," : "");
        diagnostic_written(&line, at, messages[at]);
    }
    mmgr_line_ch(&line, ']');
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    return s_array;
}

// each store emptied, as a case finds it
static void stores_emptied(void)
{
    Keyed *const stores[4] = {&s_servers_published, &s_servers_checked, &s_servers_input, &s_servers_supplied};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        servers_store_cleared(
            &(KeyedNameCfg){.keyed_out = stores[at], .name = stores[at]->name, .entries_max = stores[at]->entries_max});
    }
}

void setUp(void)
{
    cli_unity_begun();
    s_sink = (ServersSink){.emit = event_recorded, .diagnostics = diagnostics_counted, .check_moved = check_counted};
    s_event_count = 0u;
    s_check_moves = 0u;
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_guard.movable_buf_alloc = movable_given;
    s_cell_refused = 0u;
    s_taken = 0u;
    s_movable_refused = 0;
    s_take = 0;
    s_emit_sink = (ServersSink){.diagnostics = diagnostics_recorded};
    cli_unity_folder("servers_emit", s_folder);
}

void tearDown(void)
{
    stores_emptied();
    unmounted_all();
}

void test_a_workspace_edits_changes_read_the_first_edit_first(void)
{
    static char s_edit[4096];
    char uri[PATH_MAX_LEN];
    VerbaLinea line = {s_edit, EMBED_SIZEOF(s_edit), 0ULL};
    sample_uri(uri);
    mmgr_line_put(&line, "{\"changes\":{\"");
    mmgr_line_put(&line, uri);
    mmgr_line_put(&line, "\":[");
    edit_written(&line, 3u, "b");
    mmgr_line_ch(&line, ',');
    edit_written(&line, 1u, "a");
    mmgr_line_put(&line, "]}}");
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(":a,b", files_edited(s_edit));
}

void test_a_workspace_edits_document_changes_read_a_file_created_not_among_them(void)
{
    static char s_edit[4096];
    char uri[PATH_MAX_LEN];
    VerbaLinea line = {s_edit, EMBED_SIZEOF(s_edit), 0ULL};
    sample_uri(uri);
    mmgr_line_put(&line, "{\"documentChanges\":[{\"textDocument\":{\"uri\":\"");
    mmgr_line_put(&line, uri);
    mmgr_line_put(&line, "\",\"version\":2},\"edits\":[");
    edit_written(&line, 0u, "c");
    mmgr_line_put(&line, "]},{\"type\":\"create\",\"uri\":\"file:///t/b.c\"}]}");
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(":c", files_edited(s_edit));
}

void test_a_workspace_edit_is_in_a_cell_counted_to_its_files_and_edits_and_released(void)
{
    char uri[PATH_MAX_LEN];
    static char s_edit[4096];
    VerbaLinea line = {s_edit, EMBED_SIZEOF(s_edit), 0ULL};
    sample_uri(uri);
    mmgr_line_put(&line, "{\"changes\":{\"");
    mmgr_line_put(&line, uri);
    mmgr_line_put(&line, "\":[");
    edit_written(&line, 1u, "a");
    mmgr_line_put(&line, "]}}");
    (void)mmgr_line_finish(&line);
    (void)files_edited(s_edit);
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_servers_edits_owner));
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_owner_high_water(g_servers_edits_owner));
    // the workspace edits read are a few files of a few edits each, far below the capacity of every edit and file
    TEST_ASSERT_LESS_THAN_UINT64(16384ULL, mmgr_owner_high_water(g_servers_edits_owner));
}

void test_a_report_of_an_attribute_names_it_and_its_class(void)
{
    static const char s_report[] = "Cannot access attribute \"render\" for class \"Saving*\"\n  Attribute \"render\" "
                                   "is unknown";
    const char *name = EMBED_NULL;
    const char *class_name = EMBED_NULL;
    unsigned long long name_size = 0ULL;
    unsigned long long class_size = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(servers_length_internal.attribute_get, ServersLengthCtx, .message = s_report,
                                .length = EMBED_SIZEOF(s_report) - 1u, .name_pointer = &name, .name_size = &name_size,
                                .class_name = &class_name, .class_size = &class_size));
    CLI_TEST_ASSERT_TEXT("render", name, name_size);
    CLI_TEST_ASSERT_TEXT("Saving", class_name, class_size);
}

void test_another_report_names_no_attribute(void)
{
    static const char s_other[] = "Import \"x\" could not be resolved";
    const char *name = EMBED_NULL;
    const char *class_name = EMBED_NULL;
    unsigned long long name_size = 0ULL;
    unsigned long long class_size = 0ULL;
    TEST_ASSERT_FALSE(EMBED_CALL(servers_length_internal.attribute_get, ServersLengthCtx, .message = s_other,
                                 .length = EMBED_SIZEOF(s_other) - 1u, .name_pointer = &name, .name_size = &name_size,
                                 .class_name = &class_name, .class_size = &class_size));
    // no message, a name with no end, no class after the name, and a class with no end
    static const char *const s_broken[4] = {EMBED_NULL, "Cannot access attribute \"render",
                                            "Cannot access attribute \"render\" of \"Saving\"",
                                            "Cannot access attribute \"render\" for class \"Saving"};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        TEST_ASSERT_FALSE(EMBED_CALL(servers_length_internal.attribute_get, ServersLengthCtx, .message = s_broken[at],
                                     .length = (at == 0u) ? 0ULL : CLI_UNITY_LENGTH(s_broken[at]),
                                     .name_pointer = &name, .name_size = &name_size, .class_name = &class_name,
                                     .class_size = &class_size));
    }
}

// ---- servers_emit_file ----

void test_a_files_diagnostics_go_out_its_servers_first_then_each_checkers(void)
{
    EmitFile file;
    file_named("a.py", &file);
    // the server's second report gives its message as an object of a value, and its third gives none
    stored(
        &s_servers_published, &file,
        "[{\"range\":{\"start\":{\"line\":0,\"character\":0},\"end\":{\"line\":0,\"character\":1}},\"severity\":1,"
        "\"message\":\"a\"},{\"range\":{\"start\":{\"line\":1,\"character\":0},\"end\":{\"line\":1,\"character\":1}},"
        "\"severity\":2,\"message\":{\"kind\":\"markdown\",\"value\":\"b\"}}]");
    stored(&s_servers_checked, &file,
           "{\"c1\":[{\"range\":{\"start\":{\"line\":2,\"character\":0},\"end\":{\"line\":2,\"character\":1}},"
           "\"severity\":3,\"message\":\"c\"}],\"c2\":[{\"range\":{\"start\":{\"line\":3,\"character\":0},\"end\":{"
           "\"line\":3,\"character\":1}},\"severity\":4,\"message\":\"d\"}],\"c3\":{}}");
    TEST_ASSERT_EQUAL_UINT(1u, emitted(&file));
    TEST_ASSERT_EQUAL_UINT(4u, s_count);
    TEST_ASSERT_EQUAL_STRING("a|b|c|d", s_messages);
    TEST_ASSERT_EQUAL_STRING(uri_path(&file), s_shown);
    // a sink that takes the report gives it back itself
    s_take = 1;
    TEST_ASSERT_EQUAL_UINT(1u, emitted(&file));
    TEST_ASSERT_NOT_NULL(s_report);
    ServerReportHead head;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_report, .offset = 0ULL, .dst = &head, .bytes = EMBED_SIZEOF(head)});
    TEST_ASSERT_EQUAL_UINT(4u, head.count);
    servers_report_release(&(ServersReportCfg){.report = s_report});
    servers_report_release(&(ServersReportCfg){.report = EMBED_NULL});
}

// The file of a report that a later one crosses, EMBED_NULL where none does. The sink gets the report of the first
// copy, and before that report lands, another reader stores the diagnostics of the server and reports them
static const EmitFile *s_crossed;

static void diagnostics_crossed(const ServerDiagnosticsCfg *args)
{
    const EmitFile *const file = s_crossed;
    s_crossed = EMBED_NULL;
    if (file != EMBED_NULL)
    {
        static const char *const s_later[1] = {"later"};
        stored(&s_servers_published, file, diagnostics_of(s_later, 1u));
        const ServersSink other = {.diagnostics = diagnostics_recorded};
        EMBED_CALL(servers_sink_key_internal.emit_file, ServersSinkKeyCtx, .sink = &other, .key = file->key,
                   .uri = file->uri);
    }
    diagnostics_recorded(args);
}

void test_a_report_that_a_later_one_crosses_does_not_stand_over_it(void)
{
    EmitFile file;
    file_named("crossed.c", &file);
    s_emit_sink = (ServersSink){.diagnostics = diagnostics_crossed};
    s_crossed = &file;
    (void)emitted(&file);
    TEST_ASSERT_EQUAL_STRING("later", s_messages);
    TEST_ASSERT_EQUAL_UINT(1u, s_count);
    // the crossing of another file asks for no report again
    EmitFile other;
    file_named("other.c", &other);
    TEST_ASSERT_EQUAL_UINT(1u, emitted(&other));
}

void test_a_file_with_no_sink_for_diagnostics_or_no_file_uri_or_nothing_stored(void)
{
    EmitFile file;
    file_named("b.py", &file);
    stored(&s_servers_published, &file, diagnostics_of((const char *const[]){"a"}, 1u));
    s_emit_sink.diagnostics = EMBED_NULL;
    TEST_ASSERT_EQUAL_UINT(0u, emitted(&file));
    s_emit_sink.diagnostics = diagnostics_recorded;
    EmitFile untitled = file;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = untitled.uri, .src = "untitled:b", .cap = EMBED_SIZEOF(untitled.uri)});
    TEST_ASSERT_EQUAL_UINT(0u, emitted(&untitled));
    // a file with nothing stored gives a report of none, where it gives one
    EmitFile none;
    file_named("none.py", &none);
    (void)emitted(&none);
    TEST_ASSERT_EQUAL_UINT(0u, s_count);
}

void test_a_file_under_the_tree_or_a_mount_shows_by_its_place_there(void)
{
    EmitFile file;
    file_named("sub/c.py", &file);
    stored(&s_servers_published, &file, diagnostics_of((const char *const[]){"a"}, 1u));
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = s_emit_sink.tree, .src = s_folder, .cap = EMBED_SIZEOF(s_emit_sink.tree)});
    TEST_ASSERT_EQUAL_UINT(1u, emitted(&file));
    TEST_ASSERT_EQUAL_STRING("sub/c.py", s_shown);
    // a tree beside the file shows its whole path
    char beside[PATH_MAX_LEN];
    cli_unity_folder("servers_emit_beside", beside);
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = s_emit_sink.tree, .src = beside, .cap = EMBED_SIZEOF(s_emit_sink.tree)});
    TEST_ASSERT_EQUAL_UINT(1u, emitted(&file));
    TEST_ASSERT_EQUAL_STRING(full_of(uri_path(&file)), s_shown);
    // a mount of the file's folder shows the file by the mount's name
    char mount_name[NAME_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(
        command_line_mount(&(PathErrMsgNameCtx){.path = s_folder, .err_msg = &err_msg, .name_out = mount_name}));
    TEST_ASSERT_EQUAL_UINT(1u, emitted(&file));
    CLI_TEST_ASSERT_CONTAINS("sub/c.py", s_shown);
    TEST_ASSERT_EQUAL_CHAR('@', s_shown[0]);
    // with no tree, the path as it is
    char out_text[PATH_MAX_LEN * 2u];
    VerbaLinea out = {out_text, EMBED_SIZEOF(out_text), 0ULL};
    EMBED_CALL(servers_path_err_msg_internal.tree_path, ServersPathErrMsgCtx, .tree = EMBED_NULL, .path = "x/y.py",
               .out = &out);
    (void)mmgr_line_finish(&out);
    TEST_ASSERT_EQUAL_STRING("x/y.py", out_text);
}

// the path `path` shown from the tree `tree`, in a static text
static const char *shown_from(const char *tree, const char *path)
{
    static char s_text[PATH_MAX_LEN * 2u];
    VerbaLinea out = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    EMBED_CALL(servers_path_err_msg_internal.tree_path, ServersPathErrMsgCtx, .tree = tree, .path = path, .out = &out);
    (void)mmgr_line_finish(&out);
    return s_text;
}

void test_a_path_shows_from_the_tree_or_a_mount_by_each_separator(void)
{
    // the tree itself, and a part of it after `\`, which POSIX keeps in a name and Windows reads as a separator
    char back[PATH_MAX_LEN];
    VerbaLinea line = {back, EMBED_SIZEOF(back), 0ULL};
    mmgr_line_put(&line, s_folder);
    mmgr_line_put(&line, "\\x.py");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    TEST_ASSERT_LESS_THAN_UINT64(CLI_UNITY_LENGTH(s_folder), CLI_UNITY_LENGTH(shown_from(s_folder, s_folder)));
    TEST_ASSERT_LESS_THAN_UINT64(CLI_UNITY_LENGTH(back), CLI_UNITY_LENGTH(shown_from(s_folder, back)));
    // the call takes a path and a tree past a path's room as they come
    static char s_long[PATH_MAX_LEN + 64u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'l', .bytes = EMBED_SIZEOF(s_long) - 1u});
    TEST_ASSERT_EQUAL_STRING(s_long, shown_from("/nowhere", s_long));
    TEST_ASSERT_EQUAL_STRING(full_of("/a/b.py"), shown_from(s_long, "/a/b.py"));
    // a mount that does not hold the file, then one that is the file's folder, and a file after `\` in it
    char beside[PATH_MAX_LEN];
    cli_unity_folder("servers_emit_mount", beside);
    char name[NAME_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(command_line_mount(&(PathErrMsgNameCtx){.path = beside, .err_msg = &err_msg, .name_out = name}));
    TEST_ASSERT_TRUE(command_line_mount(&(PathErrMsgNameCtx){.path = s_folder, .err_msg = &err_msg, .name_out = name}));
    char tree[PATH_MAX_LEN];
    cli_unity_folder("servers_emit_tree", tree);
    TEST_ASSERT_EQUAL_CHAR('@', shown_from(tree, s_folder)[0]);
    TEST_ASSERT_EQUAL_CHAR('@', shown_from(tree, back)[0]);
}

void test_a_report_of_an_attribute_that_the_class_family_sets_is_left_out(void)
{
    EmitFile file;
    file_named("d.py", &file);
    stored(&s_servers_supplied, &file, "Other x\nSaving render\n");
    static char s_long[1200];
    VerbaLinea line = {s_long, EMBED_SIZEOF(s_long), 0ULL};
    mmgr_line_put(&line, "Cannot access attribute \\\"");
    for (unsigned int at = 0u; at < 1050u; at += 1u)
    {
        mmgr_line_ch(&line, 'n');
    }
    mmgr_line_put(&line, "\\\" for class \\\"Saving\\\"");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    stored(&s_servers_published, &file,
           diagnostics_of((const char *const[]){"Cannot access attribute \\\"render\\\" for class \\\"Saving*\\\"",
                                                "Cannot access attribute \\\"paint\\\" for class \\\"Saving\\\"",
                                                "Cannot access attribute \\\"rend\\\" for class \\\"Saving\\\"",
                                                "plain", s_long},
                          5u));
    TEST_ASSERT_EQUAL_UINT(1u, emitted(&file));
    TEST_ASSERT_EQUAL_UINT(4u, s_count);
    CLI_TEST_ASSERT_CONTAINS("\"paint\"", s_messages);
    TEST_ASSERT_NULL(cellul.find(&(CatenaFinitaCfg){
        .src = s_messages, .cap = EMBED_SIZEOF(s_messages), .other = "\"render\"", .other_cap = POOL_BYTES}));
    // A line longer than a window of the reads, a line as long as the one asked for, and a last line with no break.
    // Then a report whose message is an object of a value
    EmitFile other;
    file_named("d2.py", &other);
    static char s_lines[512];
    VerbaLinea lines = {s_lines, EMBED_SIZEOF(s_lines), 0ULL};
    for (unsigned int at = 0u; at < 300u; at += 1u)
    {
        mmgr_line_ch(&lines, 'x');
    }
    mmgr_line_put(&lines, "\nSavinx render\nSaving rendex\nSaving render");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&lines));
    stored(&s_servers_supplied, &other, s_lines);
    stored(&s_servers_published, &other,
           "[{\"range\":{\"start\":{\"line\":0,\"character\":0},\"end\":{\"line\":0,\"character\":1}},\"severity\":1,"
           "\"message\":{\"value\":\"Cannot access attribute \\\"render\\\" for class \\\"Saving\\\"\"}},"
           "{\"range\":{\"start\":{\"line\":1,\"character\":0},\"end\":{\"line\":1,\"character\":1}},\"severity\":1,"
           "\"message\":\"Cannot access attribute \\\"other\\\" for class \\\"Saving\\\"\"}]");
    TEST_ASSERT_EQUAL_UINT(1u, emitted(&other));
    TEST_ASSERT_EQUAL_UINT(1u, s_count);
}

void test_a_name_that_a_build_tool_gives_is_not_reported_undefined(void)
{
    static const char *const s_files[2] = {"SConstruct", "sconscript"};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        EmitFile file;
        file_named(s_files[at], &file);
        cli_unity_file(s_folder, s_files[at], "Import('env')\n");
        stored(&s_servers_published, &file,
               diagnostics_of((const char *const[]){"\\\"env\\\" is not defined", "\\\"Environment\\\" is not defined",
                                                    "\\\"zzz\\\" is not defined", "env is not defined", "\\\""},
                              5u));
        // the code reads the names that the file gives once, then finds them where it stored them
        for (unsigned int again = 0u; again < 2u; again += 1u)
        {
            TEST_ASSERT_EQUAL_UINT(1u, emitted(&file));
            TEST_ASSERT_EQUAL_STRING("\"zzz\" is not defined|env is not defined|\"", s_messages);
        }
    }
    // A report with no message, and one that opens with a quote but does not end as a name with no definition. Then
    // a store of names too full for another file's, which then gives none
    EmitFile more;
    file_named("more/SConstruct", &more);
    char more_folder[PATH_MAX_LEN];
    VerbaLinea folder_line = {more_folder, EMBED_SIZEOF(more_folder), 0ULL};
    mmgr_line_put(&folder_line, s_folder);
    mmgr_line_put(&folder_line, "/more");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&folder_line));
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = more_folder));
    cli_unity_file(more_folder, "SConstruct", "Import('env')\n");
    stored(&s_servers_published, &more,
           "[{\"range\":{\"start\":{\"line\":0,\"character\":0},\"end\":{\"line\":0,\"character\":1}},\"severity\":1},"
           "{\"range\":{\"start\":{\"line\":1,\"character\":0},\"end\":{\"line\":1,\"character\":1}},\"severity\":1,"
           "\"message\":\"\\\"env\\\" is defined in another file\"},"
           "{\"range\":{\"start\":{\"line\":2,\"character\":0},\"end\":{\"line\":2,\"character\":1}},\"severity\":1,"
           "\"message\":\"\\\"env\\\" is not defined\"}]");
    TEST_ASSERT_EQUAL_UINT(1u, emitted(&more));
    TEST_ASSERT_EQUAL_UINT(2u, s_count);
    // a build file of another folder, in a store of names too full for it, gives none
    EmitFile full;
    file_named("full/SConstruct", &full);
    char full_folder[PATH_MAX_LEN];
    VerbaLinea full_line = {full_folder, EMBED_SIZEOF(full_folder), 0ULL};
    mmgr_line_put(&full_line, s_folder);
    mmgr_line_put(&full_line, "/full");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&full_line));
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = full_folder));
    cli_unity_file(full_folder, "SConstruct", "Import('env')\n");
    stored(&s_servers_published, &full, diagnostics_of((const char *const[]){"\\\"env\\\" is not defined"}, 1u));
    const unsigned int room = s_servers_input.entries_max;
    s_servers_input.entries_max = s_servers_input.entries;
    TEST_ASSERT_EQUAL_UINT(1u, emitted(&full));
    s_servers_input.entries_max = room;
    TEST_ASSERT_EQUAL_UINT(1u, s_count);
    // a build file that is not there gives no names
    EmitFile gone;
    file_named("gone/SConstruct", &gone);
    stored(&s_servers_published, &gone, diagnostics_of((const char *const[]){"\\\"env\\\" is not defined"}, 1u));
    TEST_ASSERT_EQUAL_UINT(1u, emitted(&gone));
    TEST_ASSERT_EQUAL_UINT(1u, s_count);
}

void test_a_cell_that_the_pool_refuses_leaves_its_part_out(void)
{
    EmitFile file;
    file_named("e.py", &file);
    stored(&s_servers_published, &file, diagnostics_of((const char *const[]){"a", "b"}, 2u));
    // the copy of the server's text, the tokens, then the diagnostics' cell
    for (unsigned int at = 1u; at <= 3u; at += 1u)
    {
        s_taken = 0u;
        s_cell_refused = at;
        (void)emitted(&file);
        TEST_ASSERT_EQUAL_UINT(0u, s_count);
    }
    s_cell_refused = 0u;
    s_movable_refused = 1;
    TEST_ASSERT_EQUAL_UINT(0u, emitted(&file));
    // the cell of the names that a build file gives, the fourth: the file then gives none
    s_movable_refused = 0;
    EmitFile build;
    file_named("SConstruct", &build);
    cli_unity_file(s_folder, "SConstruct", "Import('env')\n");
    stored(&s_servers_published, &build, diagnostics_of((const char *const[]){"\\\"env\\\" is not defined"}, 1u));
    s_taken = 0u;
    s_cell_refused = 4u;
    TEST_ASSERT_EQUAL_UINT(1u, emitted(&build));
    TEST_ASSERT_EQUAL_UINT(1u, s_count);
}

// ---- servers_published_alloc, servers_emit_reporting_attributes and the stores ----

void test_a_paths_published_diagnostics_are_copied_out(void)
{
    EmitFile file;
    file_named("f.py", &file);
    unsigned long long size = 1ULL;
    TEST_ASSERT_NULL(servers_published_alloc(
        &(ServersPathSizeCtx){.path = file.path, .mapped_size = &size, .owner = g_servers_owner}));
    TEST_ASSERT_EQUAL_UINT64(0ULL, size);
    stored(&s_servers_published, &file, "[]");
    char *const copy = servers_published_alloc(
        &(ServersPathSizeCtx){.path = file.path, .mapped_size = &size, .owner = g_servers_owner});
    TEST_ASSERT_NOT_NULL(copy);
    CLI_TEST_ASSERT_TEXT("[]", copy, size);
    g_platform_guard->buf_release(copy, g_servers_owner);
    s_taken = 0u;
    s_cell_refused = 1u;
    TEST_ASSERT_NULL(servers_published_alloc(
        &(ServersPathSizeCtx){.path = file.path, .mapped_size = &size, .owner = g_servers_owner}));
}

void test_the_files_that_report_an_attribute_go_out_again(void)
{
    EmitFile reporting;
    EmitFile other;
    file_named("g.py", &reporting);
    file_named("h.py", &other);
    stored(&s_servers_published, &reporting,
           diagnostics_of((const char *const[]){"Cannot access attribute \\\"x\\\" for class \\\"C\\\""}, 1u));
    stored(&s_servers_published, &other, diagnostics_of((const char *const[]){"other"}, 1u));
    s_reports = 0u;
    EMBED_CALL(servers_sink_key_internal.emit_reporting_attributes, ServersSinkKeyCtx, .sink = &s_emit_sink);
    TEST_ASSERT_EQUAL_UINT(1u, s_reports);
    TEST_ASSERT_EQUAL_STRING(uri_path(&reporting), s_shown);
    // the cell of the files reporting, refused: none goes out again
    s_reports = 0u;
    s_taken = 0u;
    s_cell_refused = 1u;
    EMBED_CALL(servers_sink_key_internal.emit_reporting_attributes, ServersSinkKeyCtx, .sink = &s_emit_sink);
    TEST_ASSERT_EQUAL_UINT(0u, s_reports);
    // The store takes a key and a URI past a path's room, and the call cuts each to it. The cut URI names no file there
    s_cell_refused = 0u;
    static char s_long_key[PATH_MAX_LEN + 64u];
    static char s_long_uri[PATH_MAX_LEN + 64u];
    memor.set(&(MemoriaCfg){.dst = s_long_key, .val = 'k', .bytes = EMBED_SIZEOF(s_long_key) - 1u});
    memor.set(&(MemoriaCfg){.dst = s_long_uri, .val = 'u', .bytes = EMBED_SIZEOF(s_long_uri) - 1u});
    static const char s_text[] = "[{\"message\":\"Cannot access attribute \\\"x\\\" for class \\\"C\\\"\"}]";
    TEST_ASSERT_TRUE(servers_store_put(&(KeyedKeyAdjacentCfg){.keyed_out = &s_servers_published,
                                                              .key = s_long_key,
                                                              .adjacent_value = s_long_uri,
                                                              .text = s_text,
                                                              .size_value = EMBED_SIZEOF(s_text) - 1u}));
    s_reports = 0u;
    EMBED_CALL(servers_sink_key_internal.emit_reporting_attributes, ServersSinkKeyCtx, .sink = &s_emit_sink);
    TEST_ASSERT_EQUAL_UINT(1u, s_reports);
}

void test_a_stores_entry_goes_once_removed_and_all_once_cleared(void)
{
    EmitFile file;
    file_named("i.py", &file);
    stored(&s_servers_published, &file, "[]");
    servers_store_removed(&(KeyedKeyAdjacentCfg){.keyed_out = &s_servers_published, .key = file.key});
    TEST_ASSERT_EQUAL_UINT(KEYED_NONE, EMBED_CALL(keyed_key_adjacent.find, KeyedKeyAdjacentCfg,
                                                  .keyed = &s_servers_published, .key = file.key));
    stored(&s_servers_published, &file, "[]");
    stores_emptied();
    TEST_ASSERT_EQUAL_UINT(0u, s_servers_published.entries);
}
