// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_servers_emit.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/servers/servers_emit.c
//
// Its cases come from the first suite test_servers.
//
// test_servers.c: the projects a server is sent are found to six folders down, in order; a check stopped releases its
// files waiting and reports it is done; clangd serves C and names CUDA files as CUDA; the box of rust's server reads
// cargo's folder, runs rustup's and names the setting of its builds' folder; rust-analyzer and pyright find a type
// error in their boxes, which needs the folders of their toolchains; a hover reads as Markdown in each
// shape; a workspace edit reads in either shape; edits are written by UTF-16 columns and preserve line ends; a
// signature names each parameter by its span; a server requesting settings is sent its defaults; a file the check
// releases stores its diagnostics and wakes its checker; a file names another in its includes and imports only; a
// report of an attribute names it and its class; a completion is named by what it inserts; and the check slices a file
// a view's height at a time
#include "embed_atomic.h"
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/servers/servers_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_out[1u << 16u];

static char s_events[16][4096];

static unsigned int s_event_count;

static const CliJson *s_json;

static CliServersSink s_sink;

static char s_passed_on[256];

static unsigned long long s_passed_on_at;

static unsigned int s_check_moves;

static unsigned long long s_check_done;

static unsigned long long s_check_total;

// an event received recorded as `event json`
static void event_recorded(const CliEachEventJsonSizeCfg *args)
{
    if (s_event_count < 16u)
    {
        VerbaLinea line = {s_events[s_event_count], sizeof(s_events[0]), 0ULL};
        mmgr_line_put(&line, args->event);
        mmgr_line_ch(&line, ' ');
        mmgr_line_put_n(&line, args->json, args->size);
        (void)mmgr_line_finish(&line);
        s_event_count += 1u;
    }
}

// a file's diagnostics passed on, how many counted after those passed on before, a comma between
static void diagnostics_counted(const CliServerDiagnosticsCfg *args)
{
    VerbaLinea line = {s_passed_on, sizeof(s_passed_on), s_passed_on_at};
    mmgr_line_put(&line, (line.at > 0ULL) ? "," : "");
    mmgr_line_decimal(&line, args->count, 1u);
    s_passed_on_at = line.at;
    (void)mmgr_line_finish(&line);
}

// how far the tree's check has gone, as it last moved
static void check_counted(const CliServerCheckCfg *args)
{
    s_check_moves += 1u;
    s_check_done = args->done;
    s_check_total = args->total;
}

// `text` read into the shared tree: its root
static unsigned int text_parsed(const char *text)
{
    unsigned int read = CLI_JSON_NONE;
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
    VerbaLinea written = {s_written, sizeof(s_written), 0ULL};
    EMBED_CALL(cli_servers_json_tree_out_internal.workspace_edit_get, CliServersJsonTreeOutCtx, .json = s_json,
               .edit = read, .tree = NULL, .out = &written);
    (void)mmgr_line_finish(&written);
    const unsigned int files = text_parsed(s_written);
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    for (unsigned int at = 0u; EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                          .json_read = s_json, .array = files, .index = at) != CLI_JSON_NONE;
         at += 1u)
    {
        const unsigned int file = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                             .json_read = s_json, .array = files, .index = at);
        const unsigned int edits = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                              .json_read = s_json, .object = file, .name = "edits");
        mmgr_line_put(&out, (at > 0u) ? "|" : "");
        mmgr_line_ch(&out, ':');
        for (unsigned int one = 0u; EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                               .json_read = s_json, .array = edits, .index = one) != CLI_JSON_NONE;
             one += 1u)
        {
            mmgr_line_put(&out, (one > 0u) ? "," : "");
            mmgr_line_put(
                &out, cli_unity_member_text(EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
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
    EMBED_CALL(cli_servers_path_uri_internal.uri_get, CliServersPathUriCtx, .path = "D:\\t\\a.c", .uri_out = uri);
#else
    EMBED_CALL(cli_servers_path_uri_internal.uri_get, CliServersPathUriCtx, .path = "/t/a.c", .uri_out = uri);
#endif
}

void setUp(void)
{
    cli_unity_begun();
    s_sink = (CliServersSink){.emit = event_recorded, .diagnostics = diagnostics_counted, .check_moved = check_counted};
    s_event_count = 0u;
    s_check_moves = 0u;
}

void tearDown(void)
{
}

void test_a_workspace_edits_changes_read_the_first_edit_first(void)
{
    static char s_edit[4096];
    char uri[CLI_PATH_MAX_LEN];
    VerbaLinea line = {s_edit, sizeof(s_edit), 0ULL};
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
    char uri[CLI_PATH_MAX_LEN];
    VerbaLinea line = {s_edit, sizeof(s_edit), 0ULL};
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
    char uri[CLI_PATH_MAX_LEN];
    static char s_edit[4096];
    VerbaLinea line = {s_edit, sizeof(s_edit), 0ULL};
    sample_uri(uri);
    mmgr_line_put(&line, "{\"changes\":{\"");
    mmgr_line_put(&line, uri);
    mmgr_line_put(&line, "\":[");
    edit_written(&line, 1u, "a");
    mmgr_line_put(&line, "]}}");
    (void)mmgr_line_finish(&line);
    (void)files_edited(s_edit);
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_cli_servers_edits_owner));
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_owner_high_water(g_cli_servers_edits_owner));
    // the workspace edits read are a few files of a few edits each, far below the capacity of every edit and file
    TEST_ASSERT_LESS_THAN_UINT64(16384ULL, mmgr_owner_high_water(g_cli_servers_edits_owner));
}

void test_a_report_of_an_attribute_names_it_and_its_class(void)
{
    static const char s_report[] = "Cannot access attribute \"render\" for class \"Saving*\"\n  Attribute \"render\" "
                                   "is unknown";
    const char *name = NULL;
    const char *class_name = NULL;
    unsigned long long name_size = 0ULL;
    unsigned long long class_size = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_servers_length_internal.attribute_get, CliServersLengthCtx, .message = s_report,
                                .length = sizeof(s_report) - 1u, .name_pointer = &name, .name_size = &name_size,
                                .class_name = &class_name, .class_size = &class_size));
    CLI_TEST_ASSERT_TEXT("render", name, name_size);
    CLI_TEST_ASSERT_TEXT("Saving", class_name, class_size);
}

void test_another_report_names_no_attribute(void)
{
    static const char s_other[] = "Import \"x\" could not be resolved";
    const char *name = NULL;
    const char *class_name = NULL;
    unsigned long long name_size = 0ULL;
    unsigned long long class_size = 0ULL;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_servers_length_internal.attribute_get, CliServersLengthCtx, .message = s_other,
                                 .length = sizeof(s_other) - 1u, .name_pointer = &name, .name_size = &name_size,
                                 .class_name = &class_name, .class_size = &class_size));
}
