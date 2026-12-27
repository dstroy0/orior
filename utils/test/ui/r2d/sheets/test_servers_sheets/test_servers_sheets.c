// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_servers_sheets.c: the cases of two sources, named below.
// Each function of the sources gets a case that shows what it does. The sources:
// ui/r2d/sheets/servers_sheets.c
// ui/r2d/sheets/servers_sheets_bake.c
//
// A sheet of a case has one page of 2 by 2 pixels, one frame and one animation, each in a movable cell. The store and
// the bake are real, and a job of the ring runs at once on the case's thread. The two sources are sources of r2d and
// not of the library, and so the suite compiles them in
#include "includes/base/arith/arith.h"
#include "includes/develop/servers/servers_internal.h"
#include "ui/r2d/sheets/servers_sheets.c"
#include "ui/r2d/sheets/servers_sheets_bake.c"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the pixels of the page of a case
static const embed_u32 s_page[4] = {0xff0000ffu, 0xff00ff00u, 0xffff0000u, 0xffffffffu};

// the key of the file at `path` into `key`
static void key_of(const char *path, char *key)
{
    EMBED_CALL(servers_path_key_internal.key_get, ServersPathKeyCtx, .path = path, .key_out = key);
}

// a movable cell of `bytes` bytes, filled from `from`
static const CarcerMovableEntry *cell_of(const void *from, embed_word bytes)
{
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(bytes, g_servers_owner);
    TEST_ASSERT_NOT_NULL(cell);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = 0u, .src = from, .bytes = bytes});
    return cell;
}

// the sheet of a case, its frame `x` across on its page
static R2dSheetMade made_of(unsigned int x)
{
    const R2dSheetFrame frame = {0u, x, 0u, 1u, 1u, 0, 0, 125u};
    const R2dSheetSpan span = {"walk", 3u, 9u, 0u, 1u};
    R2dSheetMade made = {0};
    made.head.width = 2u;
    made.head.height = 2u;
    made.head.pages = 1u;
    made.head.page_width[0] = 2u;
    made.head.page_height[0] = 2u;
    made.head.frames = 1u;
    made.head.spans = 1u;
    made.pages[0] = cell_of(s_page, EMBED_SIZEOF(s_page));
    made.frames = cell_of(&frame, EMBED_SIZEOF(frame));
    made.spans = cell_of(&span, EMBED_SIZEOF(span));
    return made;
}

// the sheet of a case put for the file at `path` by the check `run`. 1 where the store takes it
static int put(const char *path, unsigned long long run, unsigned int x)
{
    char key[PATH_MAX_LEN];
    key_of(path, key);
    R2dSheetMade made = made_of(x);
    return r2d_sheets_put(key, run, &made);
}

// the head of the sheet of the file at `path` into `head`
static int head_of(const char *path, R2dSheetHead *head)
{
    return EMBED_CALL(r2d_sheets.head, CliServersSheetsCfg, .path = path, .head_out = head);
}

void setUp(void)
{
    cli_unity_begun();
    r2d_sheets_ended();
}

void tearDown(void)
{
    r2d_sheets_ended();
}

// ---- r2d_sheets_put, r2d_sheets_head, r2d_sheets_count ----

void test_a_put_sheet_reads_back_under_the_count_of_its_put(void)
{
    const unsigned long long before = r2d_sheets_count();
    TEST_ASSERT_TRUE(put("/t/a.skeleton", 1ULL, 1u));
    R2dSheetHead head;
    TEST_ASSERT_TRUE(head_of("/t/a.skeleton", &head));
    TEST_ASSERT_EQUAL_UINT64(before + 1ULL, r2d_sheets_count());
    TEST_ASSERT_EQUAL_UINT64(r2d_sheets_count(), head.puts);
    TEST_ASSERT_EQUAL_UINT(1u, head.pages);
    TEST_ASSERT_FALSE(head_of("/t/b.skeleton", &head));
}

void test_a_put_of_a_lower_check_puts_nothing(void)
{
    TEST_ASSERT_TRUE(put("/t/a.skeleton", 2ULL, 0u));
    const unsigned long long count = r2d_sheets_count();
    TEST_ASSERT_FALSE(put("/t/a.skeleton", 1ULL, 1u));
    TEST_ASSERT_EQUAL_UINT64(count, r2d_sheets_count());
    TEST_ASSERT_TRUE(put("/t/a.skeleton", 2ULL, 1u));
}

void test_a_check_of_the_tree_takes_no_place_of_an_open_file(void)
{
    char path[32];
    for (unsigned int at = 0u; at < R2D_SHEETS; at += 1u)
    {
        VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
        mmgr_line_put(&line, "/t/open");
        mmgr_line_decimal(&line, at, 1u);
        (void)mmgr_line_finish(&line);
        TEST_ASSERT_TRUE(put(path, 1ULL, 0u));
    }
    TEST_ASSERT_FALSE(put("/t/tree.skeleton", 0ULL, 0u));
    R2dSheetHead head;
    TEST_ASSERT_TRUE(head_of("/t/open0", &head));
    TEST_ASSERT_TRUE(put("/t/next.skeleton", 1ULL, 0u));
    TEST_ASSERT_TRUE(head_of("/t/next.skeleton", &head));
}

// ---- r2d_sheets_span, r2d_sheets_frame, r2d_sheets_row ----

void test_the_reads_of_a_sheet_give_its_animation_its_frame_and_its_rows(void)
{
    TEST_ASSERT_TRUE(put("/t/a.skeleton", 1ULL, 1u));
    R2dSheetHead head;
    TEST_ASSERT_TRUE(head_of("/t/a.skeleton", &head));
    R2dSheetSpan span;
    TEST_ASSERT_TRUE(EMBED_CALL(r2d_sheets.span, CliServersSheetsCfg, .path = "/t/a.skeleton", .puts = head.puts,
                                .at = 0u, .span_out = &span));
    TEST_ASSERT_EQUAL_STRING("walk", span.name);
    R2dSheetFrame frame;
    TEST_ASSERT_TRUE(EMBED_CALL(r2d_sheets.frame, CliServersSheetsCfg, .path = "/t/a.skeleton", .puts = head.puts,
                                .at = 0u, .frame_out = &frame));
    TEST_ASSERT_EQUAL_UINT(1u, frame.x);
    embed_u32 row[2] = {0u, 0u};
    TEST_ASSERT_TRUE(EMBED_CALL(r2d_sheets.row, CliServersSheetsCfg, .path = "/t/a.skeleton", .puts = head.puts,
                                .page = 0u, .x = 0u, .y = 1u, .width = 2u, .row_out = row));
    TEST_ASSERT_EQUAL_HEX32(0xffff0000u, row[0]);
    TEST_ASSERT_FALSE(EMBED_CALL(r2d_sheets.row, CliServersSheetsCfg, .path = "/t/a.skeleton", .puts = head.puts,
                                 .page = 0u, .x = 1u, .y = 0u, .width = 2u, .row_out = row));
    TEST_ASSERT_FALSE(EMBED_CALL(r2d_sheets.span, CliServersSheetsCfg, .path = "/t/a.skeleton", .puts = head.puts,
                                 .at = 1u, .span_out = &span));
}

void test_a_read_under_the_count_of_an_older_put_refuses(void)
{
    TEST_ASSERT_TRUE(put("/t/a.skeleton", 1ULL, 1u));
    R2dSheetHead head;
    TEST_ASSERT_TRUE(head_of("/t/a.skeleton", &head));
    TEST_ASSERT_TRUE(put("/t/a.skeleton", 2ULL, 0u));
    R2dSheetFrame frame;
    TEST_ASSERT_FALSE(EMBED_CALL(r2d_sheets.frame, CliServersSheetsCfg, .path = "/t/a.skeleton", .puts = head.puts,
                                 .at = 0u, .frame_out = &frame));
}

// ---- r2d_sheets_baked ----

// the skeleton of the bake cases: a square in an animation of two frames
static const char s_square[] = "skeleton dot\nsize 16 16\nfps 2\nbone root\nslot root.body attachment square\n"
                               "skin default\nattachment root.body.square region\nrect -4 -4 8 8 color ff0000ff\nend\n"
                               "end\nanimation move\ntime 0\nroot.translate(px 0 0)\ntime 1\n"
                               "root.translate(px 4 0)\nend\n";

// the text `text` baked for `path` by the bake `run`
static void baked(const char *path, const char *text, unsigned long long run)
{
    EMBED_CALL(r2d_sheets.baked, CliServersSheetsCfg, .root = "/t", .path = path, .text = text,
               .size = CLI_UNITY_LENGTH(text), .run = run);
}

void test_a_skeleton_bakes_once_for_each_text(void)
{
    baked("/t/dot.skeleton", s_square, 1ULL);
    R2dSheetHead head;
    TEST_ASSERT_TRUE(head_of("/t/dot.skeleton", &head));
    TEST_ASSERT_EQUAL_STRING("dot", head.name);
    TEST_ASSERT_EQUAL_UINT(3u, head.frames);
    TEST_ASSERT_EQUAL_UINT(0u, head.setup);
    const unsigned long long count = r2d_sheets_count();
    baked("/t/dot.skeleton", s_square, 2ULL);
    TEST_ASSERT_EQUAL_UINT64(count, r2d_sheets_count());
}

// the calls that bake_stopped_at_second took
static unsigned int s_stop_calls;

// the stop of a bake at its second call, for the bake of the count 2 alone
static int bake_stopped_at_second(unsigned long long run)
{
    s_stop_calls += 1u;
    return (run == 2ULL) && (s_stop_calls >= 2u);
}

void test_a_bake_that_its_caller_stops_puts_nothing(void)
{
    static const char s_other[] = "skeleton other\nsize 16 16\nfps 2\nbone root\nslot root.body attachment square\n"
                                  "skin default\nattachment root.body.square region\nrect -4 -4 8 8 color ff0000ff\n"
                                  "end\nend\nanimation move\ntime 0\nroot.translate(px 0 0)\ntime 1\n"
                                  "root.translate(px 4 0)\nend\n";
    baked("/t/stop.skeleton", s_square, 1ULL);
    const unsigned long long count = r2d_sheets_count();
    s_stop_calls = 0u;
    EMBED_CALL(r2d_sheets.baked, CliServersSheetsCfg, .root = "/t", .path = "/t/stop.skeleton", .text = s_other,
               .size = CLI_UNITY_LENGTH(s_other), .run = 2ULL, .stopped = bake_stopped_at_second);
    TEST_ASSERT_EQUAL_UINT(2u, s_stop_calls);
    TEST_ASSERT_EQUAL_UINT64(count, r2d_sheets_count());
    R2dSheetHead head;
    TEST_ASSERT_TRUE(head_of("/t/stop.skeleton", &head));
    TEST_ASSERT_EQUAL_STRING("dot", head.name);
    // the same text bakes whole after the stop, and its sheet takes the place of the last one
    EMBED_CALL(r2d_sheets.baked, CliServersSheetsCfg, .root = "/t", .path = "/t/stop.skeleton", .text = s_other,
               .size = CLI_UNITY_LENGTH(s_other), .run = 3ULL, .stopped = bake_stopped_at_second);
    TEST_ASSERT_TRUE(head_of("/t/stop.skeleton", &head));
    TEST_ASSERT_EQUAL_STRING("other", head.name);
}

// the head of the sheet that first_put read, and the count of its calls
static R2dSheetHead s_first_head;
static unsigned int s_first_puts;

// the stop of a bake that never stops
static int bake_never_stopped(unsigned long long run)
{
    (void)run;
    return 0;
}

// the call after the put of the setup pose, which reads the head of that sheet
static void first_put(void)
{
    s_first_puts += 1u;
    (void)head_of("/t/first.skeleton", &s_first_head);
}

void test_a_file_with_no_sheet_gets_its_setup_pose_before_its_animations(void)
{
    s_first_puts = 0u;
    for (unsigned long long run = 1ULL; run <= 2ULL; run += 1ULL)
    {
        EMBED_CALL(r2d_sheets.baked, CliServersSheetsCfg, .root = "/t", .path = "/t/first.skeleton", .text = s_square,
                   .size = CLI_UNITY_LENGTH(s_square), .run = run, .stopped = bake_never_stopped, .put = first_put);
    }
    // the second bake finds the whole sheet of the same text, and puts nothing
    TEST_ASSERT_EQUAL_UINT(1u, s_first_puts);
    TEST_ASSERT_EQUAL_UINT(1u, s_first_head.frames);
    TEST_ASSERT_EQUAL_UINT(0u, s_first_head.setup);
    TEST_ASSERT_EQUAL_UINT(1u, s_first_head.spans);
    R2dSheetHead head;
    TEST_ASSERT_TRUE(head_of("/t/first.skeleton", &head));
    TEST_ASSERT_EQUAL_UINT(3u, head.frames);
}

void test_a_bake_keeps_the_line_of_each_bone_and_its_place_in_each_frame(void)
{
    baked("/t/bones.skeleton", s_square, 1ULL);
    R2dSheetHead head;
    TEST_ASSERT_TRUE(head_of("/t/bones.skeleton", &head));
    TEST_ASSERT_EQUAL_UINT(1u, head.bones);
    TEST_ASSERT_EQUAL_UINT(4u, head.bone_lines[0]);
    Reddo2dBakeBone bones[1];
    TEST_ASSERT_TRUE(EMBED_CALL(r2d_sheets.bones, CliServersSheetsCfg, .path = "/t/bones.skeleton", .puts = head.puts,
                                .at = head.setup, .bones_out = bones));
    TEST_ASSERT_TRUE(arith_abs_f32(bones[0].x0) < 0.01f);
    TEST_ASSERT_TRUE(EMBED_CALL(r2d_sheets.bones, CliServersSheetsCfg, .path = "/t/bones.skeleton", .puts = head.puts,
                                .at = 2u, .bones_out = bones));
    TEST_ASSERT_TRUE(arith_abs_f32(bones[0].x0 - 2.0f) < 0.01f);
    TEST_ASSERT_TRUE(arith_abs_f32(bones[0].y0) < 0.01f);
    TEST_ASSERT_FALSE(EMBED_CALL(r2d_sheets.bones, CliServersSheetsCfg, .path = "/t/bones.skeleton", .puts = head.puts,
                                 .at = 3u, .bones_out = bones));
}

void test_a_refusal_is_a_text_of_the_head_at_its_line(void)
{
    baked("/t/bad.skeleton", "skeleton bad\nwobble 3\n", 1ULL);
    R2dSheetHead head;
    TEST_ASSERT_TRUE(head_of("/t/bad.skeleton", &head));
    TEST_ASSERT_TRUE(cellul.starts(
        &(CatenaFinitaCfg){.src = head.refusal, .cap = EMBED_SIZEOF(head.refusal), .other = "bad.skeleton:2: "}));
    TEST_ASSERT_EQUAL_UINT(0u, head.pages);
}
