// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_cli_pages.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/cli_pages.c
//
// Its cases come from the first suites test_pages and test_terminal.
//
// test_pages.c: the code reads lines as the page splits them, from anywhere in the file. A view gets the lines that it
// needs. A view that wraps gets them by its rows, and a step by the bytes that it reads. Edits go over the file's
// lines, and a save goes through a file beside it
#include "embed_types.h"
#include "includes/base/job_ring/job_workers.h"
#include "includes/base/pool/pool.h"
#include "includes/develop/editor/document.h"
#include "includes/develop/editor/view.h"
#include "includes/develop/terminal/shells.h"
#include "includes/develop/terminal/terminal_tabs.h"
#include "includes/develop/terminal/xterm.h"
#include "includes/program/machine/state.h"
#include "includes/text/text.h"
#include "ui/cli/src/editor/cli_pages.c"
#include "ui/cli/src/editor/pages.h"
#include "ui/cli/src/terminal/keys.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// A shape: its lines, and whether its index is whole
typedef struct
{
    unsigned long long lines;
    int indexed;
} PagesShape;

static char s_out[1u << 20u];

static char s_folder[PATH_MAX_LEN];

static char s_text[1u << 17u];

static char s_error[256];

static int s_folder_created;

// a file of long lines: 1000 bytes each, the first naming its number as "long N"
static char s_long[1u << 19u];

static int s_long_written;

// a file of short lines and then long ones, its lines' bytes on average far less than those of the long ones
static char s_mixed[1u << 21u];

// a file of many short lines, "row N", for a view moving thousands of them a report
static char s_rows[1u << 18u];

static int s_wrapped_run_result;

static int s_wrapped[3];

static int s_mixed_run_result;

static int s_mixed_steps[3];

static int s_wide_run_result;

static int s_wide_opened;

static unsigned long long s_wide_lines;

static char s_wide_found[256];

static char s_wide_find_error[512];

static char s_wide_save_error[512];

static int s_wide_saved;

static int s_wide_sized;

static unsigned long long s_wide_size;

static unsigned long long s_wide_total;

// a whole number member of a node of the shared tree, 0 where it has none
static unsigned long long integer_member(const Json *json, unsigned int node, const char *name)
{
    const unsigned int number =
        EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json, .object = node, .name = name);
    unsigned long long value = 0ULL;
    for (unsigned long long at = 0ULL; EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                                  .node = number, .type = CFG_JSON_NUMBER) &&
                                       (at < json->node[number].length);
         at += 1ULL)
    {
        // a digit's value is below 10
        value = value * 10ULL + (unsigned long long)(json->text[json->node[number].text + at] - '0');
    }
    return value;
}

// a shape written as `{"lines", "indexed", "size"}` read
static PagesShape shape_of(unsigned long long size)
{
    unsigned int shape = JSON_NONE;
    const Json *const json = cli_unity_parsed(s_out, size, &shape);
    const PagesShape read = {integer_member(json, shape, "lines"),
                             EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = json, .object = shape, .name = "indexed"),
                                        .type = CFG_JSON_TRUE)};
    return read;
}

// the shape of `key` once its index is whole, waited for up to five seconds
static PagesShape shape_indexed(const char *key)
{
    const unsigned long long until = clock_milliseconds() + 5000ULL;
    for (;;)
    {
        char why[256];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
        (void)EMBED_CALL(cli_pages_path.shape, CliPagesPathCfg, .key = key, .out = &out, .err_msg = &err_msg);
        const PagesShape shape = shape_of(out.at);
        if (shape.indexed || (clock_milliseconds() > until))
        {
            return shape;
        }
    }
}

// the file `name` of the folder written with `size` bytes of `text`, its path into `path`
static void file_written(const char *name, const char *text, unsigned long long size, char *path)
{
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = name, .joined = path);
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                        .bytes = text, .size = size),
                             name);
}

// a file of 5000 lines of "line N" opened as `key`, indexed
static void lines_file_opened(const char *key)
{
    char path[PATH_MAX_LEN];
    VerbaLinea text = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    for (unsigned int number = 0u; number < 5000u; number += 1u)
    {
        mmgr_line_put(&text, "line ");
        mmgr_line_decimal(&text, number, 1u);
        mmgr_line_put(&text, "\r\n");
    }
    file_written("read.txt", s_text, text.at, path);
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_pages_path.open, CliPagesPathCfg, .key = key, .path = path, .out = &out, .err_msg = &err_msg));
    (void)shape_indexed(key);
}

// the file of long lines written once for the process, its path in `path`
static void long_file_written(char *path)
{
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "long.txt", .joined = path);
    if (!s_long_written)
    {
        VerbaLinea text = {s_long, EMBED_SIZEOF(s_long), 0ULL};
        s_long_written = 1;
        for (unsigned int number = 0u; number < 400u; number += 1u)
        {
            const unsigned long long begun = text.at;
            mmgr_line_put(&text, "long ");
            mmgr_line_decimal(&text, number, 1u);
            while ((text.at - begun) < 1000ULL)
            {
                mmgr_line_ch(&text, 'x');
            }
            mmgr_line_ch(&text, '\n');
        }
        TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                    .bytes = s_long, .size = text.at));
    }
}

// the file of long lines opened as `key`, indexed
static void long_file_opened(const char *key)
{
    char path[PATH_MAX_LEN];
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    long_file_written(path);
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_pages_path.open, CliPagesPathCfg, .key = key, .path = path, .out = &out, .err_msg = &err_msg));
    (void)shape_indexed(key);
}

// a view that wraps its lines at 100 characters reported through its movements, each step's result recorded, once for
// the process
static void wrapped_run_result(void)
{
    CliPagesView view = {100ULL, 20ULL, 0ULL, 90ULL, 130ULL, 0ULL, 0ULL, 0ULL, 100ULL};
    CliPagesPositioned positioned = {0ULL, 0ULL, 0ULL, 0ULL, 0ULL};
    if (s_wrapped_run_result)
    {
        return;
    }
    s_wrapped_run_result = 1;
    long_file_opened("wrapped");
    s_wrapped[0] =
        EMBED_CALL(cli_pages_view.view, CliPagesViewCfg, .key = "wrapped", .view = &view, .positioned = &positioned) &&
        (positioned.from == 99ULL) && (positioned.to == 103ULL);
    view.cached_from = positioned.from;
    view.cached_to = positioned.to;
    s_wrapped[1] =
        EMBED_CALL(cli_pages_view.view, CliPagesViewCfg, .key = "wrapped", .view = &view, .positioned = &positioned) &&
        (positioned.from == 103ULL) && (positioned.to > positioned.from);
    view.top = 200ULL;
    s_wrapped[2] =
        EMBED_CALL(cli_pages_view.view, CliPagesViewCfg, .key = "wrapped", .view = &view, .positioned = &positioned) &&
        (positioned.from >= 290ULL) && (positioned.from <= 299ULL) && (positioned.to >= 302ULL) &&
        (positioned.to <= 310ULL);
    EMBED_CALL(cli_pages.release, CliPagesCfg, .key = "wrapped");
}

// a view reported through a file of short lines and then long ones, each step's result recorded, once for the process
static void mixed_run_result(void)
{
    char path[PATH_MAX_LEN];
    CliPagesView view = {1980ULL, 20ULL, 0ULL, 1960ULL, 2050ULL, 1972ULL, 2008ULL, 0ULL};
    CliPagesPositioned positioned = {0ULL, 0ULL, 0ULL, 0ULL, 0ULL};
    VerbaLinea text = {s_mixed, EMBED_SIZEOF(s_mixed), 0ULL};
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    if (s_mixed_run_result)
    {
        return;
    }
    s_mixed_run_result = 1;
    for (unsigned int number = 0u; number < 2000u; number += 1u)
    {
        mmgr_line_put(&text, "s ");
        mmgr_line_decimal(&text, number, 1u);
        mmgr_line_ch(&text, '\n');
    }
    for (unsigned int number = 0u; number < 60u; number += 1u)
    {
        for (unsigned int at = 0u; at < 20000u; at += 1u)
        {
            mmgr_line_ch(&text, 'x');
        }
        mmgr_line_ch(&text, '\n');
    }
    file_written("mixed.txt", s_mixed, text.at, path);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pages_path.open, CliPagesPathCfg, .key = "mixed", .path = path, .out = &out,
                                .err_msg = &err_msg));
    (void)shape_indexed("mixed");
    s_mixed_steps[0] =
        EMBED_CALL(cli_pages_view.view, CliPagesViewCfg, .key = "mixed", .view = &view, .positioned = &positioned) &&
        (positioned.from == 2008ULL) && ((positioned.to - positioned.from) >= 1ULL) &&
        ((positioned.to - positioned.from) <= 7ULL);
    view.top = 2010ULL;
    view.map_from = 2000ULL;
    view.map_to = 2040ULL;
    view.cached_from = 0ULL;
    view.cached_to = 0ULL;
    (void)EMBED_CALL(cli_pages_view.view, CliPagesViewCfg, .key = "mixed", .view = &view, .positioned = &positioned);
    s_mixed_steps[1] =
        EMBED_CALL(cli_pages_view.view, CliPagesViewCfg, .key = "mixed", .view = &view, .positioned = &positioned) &&
        (positioned.from == 2002ULL) && ((positioned.to - positioned.from) >= 1ULL) &&
        ((positioned.to - positioned.from) <= 7ULL);
    view.cached_from = positioned.from;
    view.cached_to = positioned.to;
    const unsigned long long full_to = positioned.to;
    s_mixed_steps[2] =
        EMBED_CALL(cli_pages_view.view, CliPagesViewCfg, .key = "mixed", .view = &view, .positioned = &positioned) &&
        (positioned.from == full_to) && (positioned.to > positioned.from);
    EMBED_CALL(cli_pages.release, CliPagesCfg, .key = "mixed");
}

// `text` copied into `out`, which holds `capacity` bytes
static void text_stored(char *out, unsigned long long capacity, const char *text, unsigned long long size)
{
    VerbaLinea line = {out, capacity, 0ULL};
    mmgr_line_put_n(&line, text, size);
    (void)mmgr_line_finish(&line);
}

// a file of wide lines past a reading's width opened, searched and saved, what each answered recorded, once for the
// process
static void wide_run_result(void)
{
    static char s_wide[32u * 8192u];
    static const char s_last[] = "the last line\n";
    char path[PATH_MAX_LEN];
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    if (s_wide_run_result)
    {
        return;
    }
    s_wide_run_result = 1;
    memor.set(&(MemoriaCfg){.dst = s_wide, .val = 'w', .bytes = EMBED_SIZEOF(s_wide)});
    for (unsigned int line = 1u; line <= 32u; line += 1u)
    {
        s_wide[(line * 8192u) - 1u] = '\n';
    }
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "wide.txt", .joined = path);
    int written =
        EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = path, .bytes = "", .size = 0ULL, .fresh = 1);
    for (unsigned int part = 0u; written && (part < 282u); part += 1u)
    {
        written = EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = path, .bytes = s_wide,
                             .size = EMBED_SIZEOF(s_wide), .fresh = 0);
    }
    written = written && EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = path, .bytes = s_last,
                                    .size = EMBED_SIZEOF(s_last) - 1u, .fresh = 0);
    s_wide_total = (282ULL * EMBED_SIZEOF(s_wide)) + EMBED_SIZEOF(s_last) - 1u;
    s_wide_opened = written && EMBED_CALL(cli_pages_path.open, CliPagesPathCfg, .key = "wide", .path = path,
                                          .out = &out, .err_msg = &err_msg);
    s_wide_lines = shape_indexed("wide").lines;
    const DocNeedle needle = {"the last", 0, 1, 0};
    out.at = 0ULL;
    err_msg.at = 0ULL;
    (void)EMBED_CALL(cli_pages_out_err_msg_needle.find, CliPagesOutErrMsgNeedleCfg, .key = "wide", .needle = &needle,
                     .max = 10ULL, .out = &out, .err_msg = &err_msg);
    text_stored(s_wide_found, EMBED_SIZEOF(s_wide_found), s_out, out.at);
    text_stored(s_wide_find_error, EMBED_SIZEOF(s_wide_find_error), s_error, err_msg.at);
    out.at = 0ULL;
    err_msg.at = 0ULL;
    s_wide_saved = EMBED_CALL(cli_pages_path.save, CliPagesPathCfg, .key = "wide", .out = &out, .err_msg = &err_msg);
    text_stored(s_wide_save_error, EMBED_SIZEOF(s_wide_save_error), s_error, err_msg.at);
    s_wide_sized = EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = path, .size_pointer = &s_wide_size);
    EMBED_CALL(cli_pages.release, CliPagesCfg, .key = "wide");
}

static void pages_set_up(void)
{
    cli_unity_begun();
    if (!s_folder_created)
    {
        s_folder_created = 1;
        cli_unity_folder("pages", s_folder);
    }
}

static void pages_tear_down(void)
{
}

void test_a_key_past_the_room_of_a_name_is_kept_cut_in_it(void)
{
    static char s_key[PATH_MAX_LEN];
    for (unsigned int at = 0u; (at + 1u) < EMBED_SIZEOF(s_key); at += 1u)
    {
        s_key[at] = 'k';
    }
    s_key[EMBED_SIZEOF(s_key) - 1u] = '\0';
    char path[PATH_MAX_LEN];
    file_written("keyed.txt", "one\ntwo\n", 8ULL, path);
    char shape_text[128];
    VerbaLinea out = {shape_text, EMBED_SIZEOF(shape_text), 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_pages_path.open, CliPagesPathCfg, .key = s_key, .path = path, .out = &out, .err_msg = &err_msg));
    const CliPaged *one = s_cli_paged;
    while ((one != EMBED_NULL) &&
           !cellul.eq(&(CatenaFinitaCfg){.src = one->paged.path, .other = path, .cap = PATH_MAX_LEN}))
    {
        one = one->next;
    }
    TEST_ASSERT_NOT_NULL(one);
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = one->key, .cap = NAME_MAX_LEN});
    char kept[NAME_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = kept, .src = one->key, .bytes = EMBED_SIZEOF(kept)});
    kept[EMBED_SIZEOF(kept) - 1u] = '\0';
    EMBED_CALL(cli_pages.release, CliPagesCfg, .key = kept);
    TEST_ASSERT_EQUAL_UINT64(NAME_MAX_LEN - 1u, length);
}

void test_a_file_ending_in_a_newline_has_an_empty_line_last(void)
{
    lines_file_opened("read");
    const unsigned long long lines = shape_indexed("read").lines;
    EMBED_CALL(cli_pages.release, CliPagesCfg, .key = "read");
    TEST_ASSERT_EQUAL_UINT64(5001ULL, lines);
}

void test_find_reaches_the_first_line_of_a_block_of_characters_of_one_byte_each(void)
{
    const DocNeedle needle = {"line 0", 0, 1, 0};
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    lines_file_opened("read");
    (void)EMBED_CALL(cli_pages_out_err_msg_needle.find, CliPagesOutErrMsgNeedleCfg, .key = "read", .needle = &needle,
                     .max = 10ULL, .out = &out, .err_msg = &err_msg);
    EMBED_CALL(cli_pages.release, CliPagesCfg, .key = "read");
    CLI_TEST_ASSERT_TEXT("[[0,0,6]]", s_out, out.at);
}

void test_a_file_of_long_lines_has_its_lines_counted(void)
{
    long_file_opened("long");
    const unsigned long long lines = shape_indexed("long").lines;
    EMBED_CALL(cli_pages.release, CliPagesCfg, .key = "long");
    TEST_ASSERT_EQUAL_UINT64(401ULL, lines);
}

void test_a_wrapping_view_at_remainder_is_positioned_the_lines_its_rows_need(void)
{
    wrapped_run_result();
    TEST_ASSERT_TRUE(s_wrapped[0]);
}

void test_a_wrapping_view_whose_lines_are_held_is_positioned_the_step_below_them(void)
{
    wrapped_run_result();
    TEST_ASSERT_TRUE(s_wrapped[1]);
}

void test_a_wrapping_view_that_moved_is_positioned_the_lines_it_will_reach_a_few_each_side(void)
{
    wrapped_run_result();
    TEST_ASSERT_TRUE(s_wrapped[2]);
}

void test_a_step_into_long_lines_is_as_many_as_its_bytes_reach(void)
{
    mixed_run_result();
    TEST_ASSERT_TRUE(s_mixed_steps[0]);
}

void test_a_view_at_remainder_among_long_lines_is_positioned_its_rows_as_far_as_its_bytes_reach(void)
{
    mixed_run_result();
    TEST_ASSERT_TRUE(s_mixed_steps[1]);
}

void test_a_view_whose_long_lines_are_complete_is_positioned_the_rows_after_them(void)
{
    mixed_run_result();
    TEST_ASSERT_TRUE(s_mixed_steps[2]);
}

void test_a_view_moving_far_through_short_lines_is_positioned_no_more_than_a_step_each_side(void)
{
    char path[PATH_MAX_LEN];
    CliPagesView view = {19000ULL, 20ULL, 64ULL, 19000ULL, 19020ULL, 0ULL, 0ULL, 0ULL};
    CliPagesPositioned positioned = {0ULL, 0ULL, 0ULL, 0ULL, 0ULL};
    VerbaLinea text = {s_rows, EMBED_SIZEOF(s_rows), 0ULL};
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    for (unsigned int number = 0u; number < 20000u; number += 1u)
    {
        mmgr_line_put(&text, "row ");
        mmgr_line_decimal(&text, number, 1u);
        mmgr_line_ch(&text, '\n');
    }
    file_written("rows.txt", s_rows, text.at, path);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pages_path.open, CliPagesPathCfg, .key = "rows", .path = path, .out = &out,
                                .err_msg = &err_msg));
    (void)shape_indexed("rows");
    (void)EMBED_CALL(cli_pages_view.view, CliPagesViewCfg, .key = "rows", .view = &view, .positioned = &positioned);
    view.top = 14000ULL;
    const int positioned_ok =
        EMBED_CALL(cli_pages_view.view, CliPagesViewCfg, .key = "rows", .view = &view, .positioned = &positioned);
    EMBED_CALL(cli_pages.release, CliPagesCfg, .key = "rows");
    TEST_ASSERT_TRUE(positioned_ok);
    TEST_ASSERT_LESS_OR_EQUAL_UINT64(7992ULL, positioned.from);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(10028ULL, positioned.to);
    TEST_ASSERT_LESS_OR_EQUAL_UINT64(2036ULL, positioned.to - positioned.from);
}

void test_a_file_of_wide_lines_opens_and_is_indexed_complete(void)
{
    wide_run_result();
    TEST_ASSERT_TRUE(s_wide_opened);
    TEST_ASSERT_EQUAL_UINT64(9026ULL, s_wide_lines);
}

void test_find_reaches_the_line_end_a_block_wider_than_a_read_state(void)
{
    wide_run_result();
    TEST_ASSERT_EQUAL_STRING_MESSAGE("[[9024,0,8]]", s_wide_found, s_wide_find_error);
}

void test_a_save_writes_every_byte_of_every_wide_line(void)
{
    wide_run_result();
    TEST_ASSERT_TRUE_MESSAGE(s_wide_saved, s_wide_save_error);
    TEST_ASSERT_TRUE(s_wide_sized);
    TEST_ASSERT_EQUAL_UINT64(s_wide_total, s_wide_size);
}

// ---- a save, and the edits that come while it goes on ----

// the file of the saves, its bytes, and the reason of the last call
static char s_save_path[PATH_MAX_LEN];

static void save_opened(const char *text)
{
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    file_written("saved.txt", text, CLI_UNITY_LENGTH(text), s_save_path);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pages_path.open, CliPagesPathCfg, .key = "saved", .path = s_save_path, .shared = 1,
                                .out = &out, .err_msg = &err_msg));
    (void)shape_indexed("saved");
}

// `text` typed at the start of the line `line` from 0
static void save_typed(unsigned long long line, const char *text)
{
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    const Edit edit = {.from = {line, 0ULL}, .to = {line, 0ULL}, .text = text, .length = CLI_UNITY_LENGTH(text)};
    const Edit *const changes[1] = {&edit};
    const unsigned int edits[1] = {1u};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pages_edit, CliPagesOutErrMsgCfg, .key = "saved", .changes = changes,
                                .edits = edits, .count_u32 = 1u, .err_msg = &err_msg));
}

static void save_begun(void)
{
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE_MESSAGE(
        EMBED_CALL(cli_pages_path.save_begin, CliPagesPathCfg, .key = "saved", .err_msg = &err_msg), s_error);
}

// how the save ended, its reason in s_error
static CliPagesSave save_ended(void)
{
    CliPagesSave state = CLI_PAGES_SAVE_GOES_ON;
    const unsigned long long until = clock_milliseconds() + 20000ULL;
    while ((state == CLI_PAGES_SAVE_GOES_ON) && (clock_milliseconds() < until))
    {
        VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
        state = EMBED_CALL(cli_pages_path.save_state, CliPagesPathCfg, .key = "saved", .err_msg = &err_msg);
        (void)mmgr_line_finish(&err_msg);
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
    return state;
}

// the save ends whole, and a refusal shows its reason
static void save_done(void)
{
    const CliPagesSave state = save_ended();
    TEST_ASSERT_EQUAL_INT_MESSAGE(CLI_PAGES_SAVE_DONE, state, s_error);
}

static void save_file_is(const char *expected)
{
    unsigned long long size = 0ULL;
    TEST_ASSERT_TRUE(platform_file_read(s_save_path, s_out, EMBED_SIZEOF(s_out), &size));
    CLI_TEST_ASSERT_TEXT(expected, s_out, size);
}

static void save_line_is(unsigned long long line, const char *expected)
{
    const char *start = EMBED_NULL;
    unsigned long long count = 0ULL;
    char *const cell = EMBED_CALL(cli_pages_from.lines_alloc, CliPagesFromCfg, .key = "saved", .from = line,
                                  .to = line + 1ULL, .line = &start, .count = &count, .owner = g_checks_owner);
    TEST_ASSERT_NOT_NULL(cell);
    TEST_ASSERT_EQUAL_UINT64(1ULL, count);
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_error, .src = start, .cap = EMBED_SIZEOF(s_error)});
    g_platform_guard->buf_release(cell, g_checks_owner);
    TEST_ASSERT_EQUAL_STRING(expected, s_error);
}

// the text let go, and no file of the save left beside its file
static void save_let_go(void)
{
    EMBED_CALL(cli_pages.release, CliPagesCfg, .key = "saved");
    static const char *const s_beside[3] = {".saved.txt.~", ".saved.txt.~before", ".saved.txt.saving"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        char path[PATH_MAX_LEN];
        unsigned long long size = 0ULL;
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = s_beside[at], .joined = path);
        TEST_ASSERT_FALSE_MESSAGE(platform_file_size(path, &size), s_beside[at]);
    }
}

void test_a_save_begun_ends_on_its_worker_and_is_told_once(void)
{
    save_opened("one\ntwo\n");
    TEST_ASSERT_EQUAL_INT(CLI_PAGES_SAVE_NONE, save_ended());
    save_typed(1ULL, "A ");
    save_begun();
    save_done();
    TEST_ASSERT_EQUAL_INT(CLI_PAGES_SAVE_NONE, save_ended());
    save_file_is("one\nA two\n");
    save_line_is(1ULL, "A two");
    save_let_go();
}

void test_an_edit_while_a_save_goes_on_stays_in_the_text_and_out_of_the_file(void)
{
    save_opened("one\ntwo\nthree\n");
    save_typed(0ULL, "A ");
    save_begun();
    save_typed(2ULL, "B ");
    save_done();
    save_file_is("A one\ntwo\nthree\n");
    save_line_is(0ULL, "A one");
    save_line_is(1ULL, "two");
    save_line_is(2ULL, "B three");
    // an edit after the end, and a second save with an edit of its own while it goes on
    save_typed(1ULL, "C ");
    save_begun();
    save_typed(1ULL, "D ");
    save_done();
    save_file_is("A one\nC two\nB three\n");
    save_line_is(1ULL, "D C two");
    // a save with no edit after it gives the text its own file back
    save_begun();
    save_done();
    save_file_is("A one\nD C two\nB three\n");
    save_line_is(2ULL, "B three");
    save_let_go();
}

// A program that reads the file, as a virus scanner does, holds it open for a short time and lets no rename through on
// Windows. The holder is a handle of the case, which a worker closes
#define SAVE_HELD_MS 150u
static unsigned long long s_save_holder;

static int save_holder_closed(void *job)
{
    (void)job;
    platform_paused(SAVE_HELD_MS);
    return platform_stream_shut(s_save_holder);
}

static EmbedTicketRingSlot s_save_holder_jobs[2];
static JobWorkers s_save_holder_worker = JOB_WORKERS_INIT(save_holder_closed, s_save_holder_jobs, 1u);

static void save_held(void)
{
    s_save_holder = platform_stream_opened(s_save_path, 0);
    TEST_ASSERT_TRUE(s_save_holder != 0ULL);
    TEST_ASSERT_TRUE(job_workers_started(&s_save_holder_worker, 1u) != 0u);
}

void test_a_save_waits_out_a_program_that_reads_the_file(void)
{
    // the rename of the file to its name beside, which an edit during the save asks for
    save_opened("one\ntwo\n");
    save_typed(0ULL, "A ");
    save_held();
    save_begun();
    save_typed(1ULL, "B ");
    embed_u32 ticket = job_workers_push(&s_save_holder_worker, &s_save_holder);
    save_done();
    job_workers_waited(&s_save_holder_worker, ticket);
    save_file_is("A one\ntwo\n");
    // the new file in the place of the file, with no edit
    save_held();
    save_begun();
    ticket = job_workers_push(&s_save_holder_worker, &s_save_holder);
    save_done();
    job_workers_waited(&s_save_holder_worker, ticket);
    save_file_is("A one\nB two\n");
    save_let_go();
}

void test_a_text_let_go_while_its_save_goes_on_has_its_file_saved(void)
{
    save_opened("one\ntwo\n");
    save_typed(0ULL, "A ");
    save_begun();
    save_typed(1ULL, "B ");
    save_let_go();
    save_file_is("A one\ntwo\n");
}

void test_an_edit_waits_for_the_read_of_a_file_that_changed(void)
{
    save_opened("one\ntwo\n");
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = s_save_path,
                                .bytes = "zero\none\ntwo\n", .size = 13ULL));
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    const Edit edit = {.from = {1ULL, 0ULL}, .to = {1ULL, 0ULL}, .text = "x", .length = 1ULL};
    const Edit *const changes[1] = {&edit};
    const unsigned int edits[1] = {1u};
    TEST_ASSERT_FALSE(EMBED_CALL(cli_pages_edit, CliPagesOutErrMsgCfg, .key = "saved", .changes = changes,
                                 .edits = edits, .count_u32 = 1u, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(mmgr_line_finish(&err_msg) != 0ULL);
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    err_msg.at = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pages_path.open, CliPagesPathCfg, .key = "saved", .path = s_save_path, .shared = 1,
                                .out = &out, .err_msg = &err_msg));
    (void)shape_indexed("saved");
    save_typed(1ULL, "x");
    save_line_is(1ULL, "xone");
    save_let_go();
}

void test_the_file_changes_under_an_edit_and_the_text_stays(void)
{
    save_opened("one\ntwo\nthree\n");
    save_typed(2ULL, "A ");
    CliPagesDifference difference;
    // the first difference waits for the copy of the file, and the text has an edit that the file has not
    TEST_ASSERT_TRUE(cli_pages_difference(&(CliPagesDifferenceCfg){
        .key = "saved", .path = s_save_path, .difference = &difference, .owner = g_checks_owner}));
    TEST_ASSERT_EQUAL_UINT64(2ULL, difference.first);
    TEST_ASSERT_EQUAL_UINT64(3ULL, difference.last);
    TEST_ASSERT_EQUAL_STRING("three\n", difference.text);
    g_platform_guard->buf_release(difference.text, g_checks_owner);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = s_save_path,
                                .bytes = "one", .size = 3ULL));
    save_line_is(1ULL, "two");
    save_line_is(2ULL, "A three");
    TEST_ASSERT_TRUE(cli_pages_difference(&(CliPagesDifferenceCfg){
        .key = "saved", .path = s_save_path, .difference = &difference, .owner = g_checks_owner}));
    TEST_ASSERT_EQUAL_UINT64(0ULL, difference.first);
    TEST_ASSERT_EQUAL_UINT64(4ULL, difference.last);
    TEST_ASSERT_FALSE(difference.tail);
    TEST_ASSERT_EQUAL_STRING("one", difference.text);
    g_platform_guard->buf_release(difference.text, g_checks_owner);
    save_let_go();
}

void test_a_save_after_a_save_that_goes_on_has_the_later_text(void)
{
    save_opened("one\n");
    save_typed(0ULL, "A ");
    save_begun();
    save_typed(0ULL, "B ");
    save_begun();
    save_done();
    save_file_is("B A one\n");
    save_line_is(0ULL, "B A one");
    save_let_go();
}

// The worker waits in the first save until the case lets it go on, for SAVE_WAITED_MS at most. `s_save_waited_out` is 1
// where the case did not let it go on in that time
#define SAVE_WAITED_MS 3000ULL
static embed_atomic_u32 s_save_goes_on;
static embed_atomic_u32 s_save_waited_out;

static void save_waited(const ViewWrittenCfg *args)
{
    (void)args;
    const unsigned long long until = clock_milliseconds() + SAVE_WAITED_MS;
    while ((EMBED_ATOMIC_LOAD(&s_save_goes_on) == 0u) && (clock_milliseconds() < until))
    {
        platform_paused(1u);
    }
    (void)EMBED_ATOMIC_ADD_32(&s_save_waited_out, (EMBED_ATOMIC_LOAD(&s_save_goes_on) == 0u) ? 1u : 0u);
}

void test_a_save_of_a_second_text_begins_while_the_first_goes_on(void)
{
    char path[PATH_MAX_LEN];
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    file_written("second.txt", "two\n", 4ULL, path);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pages_path.open, CliPagesPathCfg, .key = "second", .path = path, .shared = 1,
                                .out = &out, .err_msg = &err_msg));
    (void)shape_indexed("second");
    save_opened("one\n");
    save_typed(0ULL, "A ");
    EMBED_ATOMIC_STORE(&s_save_goes_on, 0u);
    EMBED_ATOMIC_STORE(&s_save_waited_out, 0u);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pages_path.save_begin, CliPagesPathCfg, .key = "saved", .written = save_waited,
                                .err_msg = &err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pages_path.save_begin, CliPagesPathCfg, .key = "second", .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_UINT32(0u, EMBED_ATOMIC_LOAD(&s_save_waited_out));
    TEST_ASSERT_EQUAL_INT(CLI_PAGES_SAVE_GOES_ON,
                          EMBED_CALL(cli_pages_path.save_state, CliPagesPathCfg, .key = "saved", .err_msg = &err_msg));
    EMBED_ATOMIC_STORE(&s_save_goes_on, 1u);
    save_done();
    save_file_is("A one\n");
    EMBED_CALL(cli_pages.release, CliPagesCfg, .key = "second");
    save_let_go();
}

// more texts than the saves that go on have places for
#define SAVE_TEXTS 10u

void test_more_saves_than_places_each_write_their_own_file(void)
{
    static char s_keys[SAVE_TEXTS][16];
    static char s_paths[SAVE_TEXTS][PATH_MAX_LEN];
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    for (unsigned int at = 0u; at < SAVE_TEXTS; at += 1u)
    {
        VerbaLinea key = {s_keys[at], EMBED_SIZEOF(s_keys[at]), 0ULL};
        mmgr_line_put(&key, "many");
        mmgr_line_decimal(&key, at, 2u);
        (void)mmgr_line_finish(&key);
        VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
        file_written(s_keys[at], "one\n", 4ULL, s_paths[at]);
        TEST_ASSERT_TRUE(EMBED_CALL(cli_pages_path.open, CliPagesPathCfg, .key = s_keys[at], .path = s_paths[at],
                                    .shared = 1, .out = &out, .err_msg = &err_msg));
        (void)shape_indexed(s_keys[at]);
        const Edit edit = {.from = {0ULL, 0ULL}, .to = {0ULL, 0ULL}, .text = s_keys[at], .length = 6ULL};
        const Edit *const changes[1] = {&edit};
        const unsigned int edits[1] = {1u};
        TEST_ASSERT_TRUE(EMBED_CALL(cli_pages_edit, CliPagesOutErrMsgCfg, .key = s_keys[at], .changes = changes,
                                    .edits = edits, .count_u32 = 1u, .err_msg = &err_msg));
    }
    for (unsigned int at = 0u; at < SAVE_TEXTS; at += 1u)
    {
        TEST_ASSERT_TRUE(
            EMBED_CALL(cli_pages_path.save_begin, CliPagesPathCfg, .key = s_keys[at], .err_msg = &err_msg));
    }
    for (unsigned int at = 0u; at < SAVE_TEXTS; at += 1u)
    {
        // the release waits for the save of its text
        EMBED_CALL(cli_pages.release, CliPagesCfg, .key = s_keys[at]);
        unsigned long long size = 0ULL;
        TEST_ASSERT_TRUE(platform_file_read(s_paths[at], s_out, EMBED_SIZEOF(s_out), &size));
        TEST_ASSERT_EQUAL_UINT64(10ULL, size);
        CLI_TEST_ASSERT_TEXT(s_keys[at], s_out, 6ULL);
    }
}

void test_a_save_that_cannot_write_leaves_the_file_and_the_text(void)
{
    char beside[PATH_MAX_LEN];
    save_opened("one\n");
    save_typed(0ULL, "A ");
    // a folder has the name of the file that the save writes
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = ".saved.txt.saving", .joined = beside);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = beside));
    save_begun();
    TEST_ASSERT_EQUAL_INT(CLI_PAGES_SAVE_REFUSED, save_ended());
    TEST_ASSERT_TRUE(s_error[0] != '\0');
    save_file_is("one\n");
    save_line_is(0ULL, "A one");
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = beside));
    save_begun();
    save_done();
    save_file_is("A one\n");
    save_let_go();
}

void test_a_save_whose_file_cannot_move_beside_leaves_the_file_and_the_text(void)
{
    char before[PATH_MAX_LEN];
    save_opened("one\ntwo\n");
    // a folder has the name that the file takes beside where an edit comes, and no copy of the file has that name
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = ".saved.txt.~before",
               .joined = before);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = before));
    save_typed(0ULL, "A ");
    save_begun();
    save_typed(1ULL, "B ");
    TEST_ASSERT_EQUAL_INT(CLI_PAGES_SAVE_REFUSED, save_ended());
    TEST_ASSERT_TRUE(s_error[0] != '\0');
    save_file_is("one\ntwo\n");
    save_line_is(0ULL, "A one");
    save_line_is(1ULL, "B two");
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = before));
    save_begun();
    save_done();
    save_file_is("A one\nB two\n");
    save_let_go();
}

// ---- the cases of the first suite test_terminal ----

static TerminalXterm s_xterm;

static char terminal_s_text[1024];

// the key of the text the xterm writes into, and the folder and the file the text pages over. Then whether a text
// is under the key
static const char *const s_key = "terminal-check";

static char terminal_s_folder[PATH_MAX_LEN];

static char s_path[PATH_MAX_LEN];

static int terminal_s_folder_created;

static int s_stored;

// the lines the text under s_key holds, as the pages count them
static unsigned long long text_lines(void)
{
    unsigned long long lines = 0ULL;
    int whole = 0;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pages.count, CliPagesCfg, .key = s_key, .lines = &lines, .whole = &whole));
    return lines;
}

// the xterm opened `columns` wide and `rows` tall. It writes into a text of `rows` empty lines and no history. The
// text pages over a file of the suite's folder, and its key is s_key
static void xterm_open(unsigned int columns, unsigned int rows)
{
    char lines[64];
    TEST_ASSERT_LESS_OR_EQUAL_UINT(EMBED_SIZEOF(lines), rows);
    for (unsigned int at = 0u; (at + 1u) < rows; at += 1u)
    {
        lines[at] = '\n';
    }
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = terminal_s_folder, .relative = "xterm.log",
               .joined = s_path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = s_path,
                                .bytes = lines, .size = rows - 1u));
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    char shape_text[128];
    VerbaLinea shape = {shape_text, EMBED_SIZEOF(shape_text), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pages_path.open, CliPagesPathCfg, .key = s_key, .path = s_path, .out = &shape,
                                .err_msg = &err_msg));
    s_stored = 1;
    // the index of so small a file is whole at once or soon after. A wait past ten seconds is a failure, not a hang
    int whole = 0;
    unsigned long long counted = 0ULL;
    static Wake s_index_pause;
    const unsigned long long index_last_ms = clock_milliseconds() + 10000ULL;
    while (EMBED_CALL(cli_pages.count, CliPagesCfg, .key = s_key, .lines = &counted, .whole = &whole) && !whole &&
           (clock_milliseconds() < index_last_ms))
    {
        (void)EMBED_CALL(wake_internal.wake_wait_for, WakeCtx, .wake = &s_index_pause, .milliseconds_u64 = 1ULL);
    }
    TEST_ASSERT_TRUE_MESSAGE(whole, "the index of the xterm's file is whole within ten seconds");
    TEST_ASSERT_TRUE(EMBED_CALL(document_key_from.page, DocumentKeyFromCfg, .key = s_key, .from = 0ULL, .to = ~0ULL));
    TEST_ASSERT_EQUAL_UINT64(rows, text_lines());
    TEST_ASSERT_TRUE(EMBED_CALL(terminal_xterm_size.init, TerminalXtermSizeCfg, .xterm = &s_xterm, .columns = columns,
                                .rows = rows, .key = s_key, .paged = 1, .history = 0ULL));
}

// the bytes of the line `line` of the paged text under `key` into terminal_s_text, as many as terminal_s_text fits and
// ended by a 0: their count
static unsigned long long line_raw(const char *key, unsigned long long line)
{
    const char *start = EMBED_NULL;
    unsigned long long count = 0ULL;
    char *const cell = EMBED_CALL(cli_pages_from.lines_alloc, CliPagesFromCfg, .key = key, .from = line,
                                  .to = line + 1ULL, .line = &start, .count = &count, .owner = g_checks_owner);
    const unsigned long long size = ((cell != EMBED_NULL) && (count != 0ULL))
                                        ? cellul.len(&(CatenaFinitaCfg){.src = start, .cap = POOL_BYTES})
                                        : 0ULL;
    const unsigned long long fits =
        (size < (EMBED_SIZEOF(terminal_s_text) - 1u)) ? size : (EMBED_SIZEOF(terminal_s_text) - 1u);
    memor.cpy(&(MemoriaCfg){.dst = terminal_s_text, .src = start, .bytes = fits});
    terminal_s_text[fits] = '\0';
    g_platform_guard->buf_release(cell, g_checks_owner);
    return fits;
}

// `text`, a C string, read onto the xterm
static void xterm_put(const char *text)
{
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES});
    EMBED_CALL(terminal_xterm_bytes.write, TerminalXtermBytesCfg, .xterm = &s_xterm,
               .bytes = (const unsigned char *)text, .size = size);
}

static void terminal_set_up(void)
{
    cli_unity_begun();
    if (!terminal_s_folder_created)
    {
        terminal_s_folder_created = 1;
        cli_unity_folder("terminal", terminal_s_folder);
    }
}

static void terminal_tear_down(void)
{
    if (s_stored)
    {
        EMBED_CALL(editor_document.release, DocumentCfg, .key = s_key);
        EMBED_CALL(cli_pages.release, CliPagesCfg, .key = s_key);
        (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = s_path);
        s_stored = 0;
    }
}

void test_a_character_past_ascii_is_read_whole_across_two_reads(void)
{
    xterm_open(10u, 2u);
    xterm_put("\xc3");
    xterm_put("\xa9!");
    xterm_put("\xff");
    // the character whole, the mark and the replacement character, which the xterm writes for the ill-formed byte
    TEST_ASSERT_EQUAL_UINT64(6ULL, line_raw(s_key, 0ULL));
    TEST_ASSERT_EQUAL_MEMORY("\xc3\xa9!\xef\xbf\xbd", terminal_s_text, 6u);
    TEST_ASSERT_EQUAL_UINT(3u, s_xterm.cursor.x);
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_pages[] = {
    "test_a_file_ending_in_a_newline_has_an_empty_line_last",
    "test_a_file_of_long_lines_has_its_lines_counted",
    "test_a_file_of_wide_lines_opens_and_is_indexed_complete",
    "test_a_key_past_the_room_of_a_name_is_kept_cut_in_it",
    "test_a_save_after_a_save_that_goes_on_has_the_later_text",
    "test_a_save_begun_ends_on_its_worker_and_is_told_once",
    "test_a_save_that_cannot_write_leaves_the_file_and_the_text",
    "test_a_save_waits_out_a_program_that_reads_the_file",
    "test_a_save_whose_file_cannot_move_beside_leaves_the_file_and_the_text",
    "test_a_save_writes_every_byte_of_every_wide_line",
    "test_a_text_let_go_while_its_save_goes_on_has_its_file_saved",
    "test_an_edit_while_a_save_goes_on_stays_in_the_text_and_out_of_the_file",
    "test_a_step_into_long_lines_is_as_many_as_its_bytes_reach",
    "test_a_view_at_remainder_among_long_lines_is_positioned_its_rows_as_far_as_its_bytes_reach",
    "test_a_view_moving_far_through_short_lines_is_positioned_no_more_than_a_step_each_side",
    "test_a_view_whose_long_lines_are_complete_is_positioned_the_rows_after_them",
    "test_a_wrapping_view_at_remainder_is_positioned_the_lines_its_rows_need",
    "test_a_wrapping_view_that_moved_is_positioned_the_lines_it_will_reach_a_few_each_side",
    "test_a_wrapping_view_whose_lines_are_held_is_positioned_the_step_below_them",
    "test_find_reaches_the_first_line_of_a_block_of_characters_of_one_byte_each",
    "test_find_reaches_the_line_end_a_block_wider_than_a_read_state",
    EMBED_NULL};
static const char *const s_fixture_terminal[] = {"test_a_character_past_ascii_is_read_whole_across_two_reads",
                                                 EMBED_NULL};

// whether the case that runs is among `cases`
static int fixture_holds(const char *const *cases)
{
    for (unsigned int at = 0u; cases[at] != EMBED_NULL; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = Unity.CurrentTestName, .other = cases[at], .cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

void setUp(void)
{
    if (fixture_holds(s_fixture_pages))
    {
        pages_set_up();
    }
    if (fixture_holds(s_fixture_terminal))
    {
        terminal_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_pages))
    {
        pages_tear_down();
    }
    if (fixture_holds(s_fixture_terminal))
    {
        terminal_tear_down();
    }
}
