// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_servers_sheets.c: the cases of two sources, named below.
// Each function of the sources gets a case that shows what it does. The sources:
// ui/cli/src/servers/servers_sheets.c
// ui/cli/src/servers/servers_sheets_bake.c
//
// A sheet of a case has one page of 2 by 2 pixels, one frame and one animation, each in a movable cell. The store and
// the bake are real, and a job of the ring runs at once on the case's thread
#include "includes/arith/arith.h"
#include "ui/cli/src/servers/servers_internal.h"
#include "ui/cli/src/servers/servers_sheets_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the pixels of the page of a case
static const embed_u32 s_page[4] = {0xff0000ffu, 0xff00ff00u, 0xffff0000u, 0xffffffffu};

// the key of the file at `path` into `key`
static void key_of(const char *path, char *key)
{
    EMBED_CALL(cli_servers_path_key_internal.key_get, CliServersPathKeyCtx, .path = path, .key_out = key);
}

// a movable cell of `bytes` bytes, filled from `from`
static const CarcerMovableEntry *cell_of(const void *from, size_t bytes)
{
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(bytes, g_cli_servers_owner);
    TEST_ASSERT_NOT_NULL(cell);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = 0u, .src = from, .bytes = bytes});
    return cell;
}

// the sheet of a case, its frame `x` across on its page
static CliSheetMade made_of(unsigned int x)
{
    const CliSheetFrame frame = {0u, x, 0u, 1u, 1u, 0, 0, 125u};
    const CliSheetSpan span = {"walk", 3u, 9u, 0u, 1u};
    CliSheetMade made = {0};
    made.head.width = 2u;
    made.head.height = 2u;
    made.head.pages = 1u;
    made.head.page_width[0] = 2u;
    made.head.page_height[0] = 2u;
    made.head.frames = 1u;
    made.head.spans = 1u;
    made.pages[0] = cell_of(s_page, sizeof(s_page));
    made.frames = cell_of(&frame, sizeof(frame));
    made.spans = cell_of(&span, sizeof(span));
    return made;
}

// the sheet of a case put for the file at `path` by the check `run`. 1 where the store takes it
static int put(const char *path, unsigned long long run, unsigned int x)
{
    char key[CLI_PATH_MAX_LEN];
    key_of(path, key);
    CliSheetMade made = made_of(x);
    return cli_servers_sheets_put(key, run, &made);
}

// the head of the sheet of the file at `path` into `head`
static int head_of(const char *path, CliSheetHead *head)
{
    return EMBED_CALL(cli_servers_sheets.head, CliServersSheetsCfg, .path = path, .head_out = head);
}

void setUp(void)
{
    cli_unity_begun();
    cli_servers_sheets_ended();
}

void tearDown(void)
{
    cli_servers_sheets_ended();
}

// ---- cli_servers_sheets_put, cli_servers_sheets_head, cli_servers_sheets_count ----

void test_a_put_sheet_reads_back_under_the_count_of_its_put(void)
{
    const unsigned long long before = cli_servers_sheets_count();
    TEST_ASSERT_TRUE(put("/t/a.skeleton", 1ULL, 1u));
    CliSheetHead head;
    TEST_ASSERT_TRUE(head_of("/t/a.skeleton", &head));
    TEST_ASSERT_EQUAL_UINT64(before + 1ULL, cli_servers_sheets_count());
    TEST_ASSERT_EQUAL_UINT64(cli_servers_sheets_count(), head.puts);
    TEST_ASSERT_EQUAL_UINT(1u, head.pages);
    TEST_ASSERT_FALSE(head_of("/t/b.skeleton", &head));
}

void test_a_put_of_a_lower_check_puts_nothing(void)
{
    TEST_ASSERT_TRUE(put("/t/a.skeleton", 2ULL, 0u));
    const unsigned long long count = cli_servers_sheets_count();
    TEST_ASSERT_FALSE(put("/t/a.skeleton", 1ULL, 1u));
    TEST_ASSERT_EQUAL_UINT64(count, cli_servers_sheets_count());
    TEST_ASSERT_TRUE(put("/t/a.skeleton", 2ULL, 1u));
}

void test_a_check_of_the_tree_takes_no_place_of_an_open_file(void)
{
    char path[32];
    for (unsigned int at = 0u; at < CLI_SHEETS; at += 1u)
    {
        VerbaLinea line = {path, sizeof(path), 0ULL};
        mmgr_line_put(&line, "/t/open");
        mmgr_line_decimal(&line, at, 1u);
        (void)mmgr_line_finish(&line);
        TEST_ASSERT_TRUE(put(path, 1ULL, 0u));
    }
    TEST_ASSERT_FALSE(put("/t/tree.skeleton", 0ULL, 0u));
    CliSheetHead head;
    TEST_ASSERT_TRUE(head_of("/t/open0", &head));
    TEST_ASSERT_TRUE(put("/t/next.skeleton", 1ULL, 0u));
    TEST_ASSERT_TRUE(head_of("/t/next.skeleton", &head));
}

// ---- cli_servers_sheets_span, cli_servers_sheets_frame, cli_servers_sheets_row ----

void test_the_reads_of_a_sheet_give_its_animation_its_frame_and_its_rows(void)
{
    TEST_ASSERT_TRUE(put("/t/a.skeleton", 1ULL, 1u));
    CliSheetHead head;
    TEST_ASSERT_TRUE(head_of("/t/a.skeleton", &head));
    CliSheetSpan span;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_servers_sheets.span, CliServersSheetsCfg, .path = "/t/a.skeleton",
                                .puts = head.puts, .at = 0u, .span_out = &span));
    TEST_ASSERT_EQUAL_STRING("walk", span.name);
    CliSheetFrame frame;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_servers_sheets.frame, CliServersSheetsCfg, .path = "/t/a.skeleton",
                                .puts = head.puts, .at = 0u, .frame_out = &frame));
    TEST_ASSERT_EQUAL_UINT(1u, frame.x);
    embed_u32 row[2] = {0u, 0u};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_servers_sheets.row, CliServersSheetsCfg, .path = "/t/a.skeleton", .puts = head.puts,
                                .page = 0u, .x = 0u, .y = 1u, .width = 2u, .row_out = row));
    TEST_ASSERT_EQUAL_HEX32(0xffff0000u, row[0]);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_servers_sheets.row, CliServersSheetsCfg, .path = "/t/a.skeleton",
                                 .puts = head.puts, .page = 0u, .x = 1u, .y = 0u, .width = 2u, .row_out = row));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_servers_sheets.span, CliServersSheetsCfg, .path = "/t/a.skeleton",
                                 .puts = head.puts, .at = 1u, .span_out = &span));
}

void test_a_read_under_the_count_of_an_older_put_refuses(void)
{
    TEST_ASSERT_TRUE(put("/t/a.skeleton", 1ULL, 1u));
    CliSheetHead head;
    TEST_ASSERT_TRUE(head_of("/t/a.skeleton", &head));
    TEST_ASSERT_TRUE(put("/t/a.skeleton", 2ULL, 0u));
    CliSheetFrame frame;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_servers_sheets.frame, CliServersSheetsCfg, .path = "/t/a.skeleton",
                                 .puts = head.puts, .at = 0u, .frame_out = &frame));
}

// ---- cli_servers_sheets_baked ----

// the skeleton of the bake cases: a square in an animation of two frames
static const char s_square[] = "skeleton dot\nsize 16 16\nfps 2\nbone root\nslot root.body attachment square\n"
                               "skin default\nattachment root.body.square region\nrect -4 -4 8 8 color ff0000ff\nend\n"
                               "end\nanimation move\ntime 0\nroot.translate(px 0 0)\ntime 1\n"
                               "root.translate(px 4 0)\nend\n";

// the text `text` baked for `path` by the check `run`, its diagnostics into `found`
static void baked(const char *path, const char *text, unsigned long long run, char *found, unsigned long long room)
{
    VerbaLinea out = {found, room, 0ULL};
    EMBED_CALL(cli_servers_sheets.baked, CliServersSheetsCfg, .root = "/t", .path = path, .text = text,
               .size = CLI_UNITY_LENGTH(text), .run = run, .out = &out);
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&out));
}

void test_a_skeleton_bakes_once_for_each_text(void)
{
    char found[1024];
    baked("/t/dot.skeleton", s_square, 1ULL, found, sizeof(found));
    TEST_ASSERT_EQUAL_STRING("[]", found);
    CliSheetHead head;
    TEST_ASSERT_TRUE(head_of("/t/dot.skeleton", &head));
    TEST_ASSERT_EQUAL_STRING("dot", head.name);
    TEST_ASSERT_EQUAL_UINT(3u, head.frames);
    TEST_ASSERT_EQUAL_UINT(0u, head.setup);
    const unsigned long long count = cli_servers_sheets_count();
    baked("/t/dot.skeleton", s_square, 2ULL, found, sizeof(found));
    TEST_ASSERT_EQUAL_UINT64(count, cli_servers_sheets_count());
    TEST_ASSERT_EQUAL_STRING("[]", found);
}

void test_a_bake_keeps_the_line_of_each_bone_and_its_place_in_each_frame(void)
{
    char found[1024];
    baked("/t/bones.skeleton", s_square, 1ULL, found, sizeof(found));
    CliSheetHead head;
    TEST_ASSERT_TRUE(head_of("/t/bones.skeleton", &head));
    TEST_ASSERT_EQUAL_UINT(1u, head.bones);
    TEST_ASSERT_EQUAL_UINT(4u, head.bone_lines[0]);
    Reddo2dBakeBone bones[1];
    TEST_ASSERT_TRUE(EMBED_CALL(cli_servers_sheets.bones, CliServersSheetsCfg, .path = "/t/bones.skeleton",
                                .puts = head.puts, .at = head.setup, .bones_out = bones));
    TEST_ASSERT_TRUE(arith_abs_f32(bones[0].x0) < 0.01f);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_servers_sheets.bones, CliServersSheetsCfg, .path = "/t/bones.skeleton",
                                .puts = head.puts, .at = 2u, .bones_out = bones));
    TEST_ASSERT_TRUE(arith_abs_f32(bones[0].x0 - 2.0f) < 0.01f);
    TEST_ASSERT_TRUE(arith_abs_f32(bones[0].y0) < 0.01f);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_servers_sheets.bones, CliServersSheetsCfg, .path = "/t/bones.skeleton",
                                 .puts = head.puts, .at = 3u, .bones_out = bones));
}

void test_a_refusal_is_a_diagnostic_at_its_line_and_a_text_of_the_head(void)
{
    char found[1024];
    baked("/t/bad.skeleton", "skeleton bad\nwobble 3\n", 1ULL, found, sizeof(found));
    TEST_ASSERT_TRUE(cellul.starts(
        &(CatenaFinitaCfg){.src = found, .cap = sizeof(found), .other = "[{\"range\":{\"start\":{\"line\":1,"}));
    CliSheetHead head;
    TEST_ASSERT_TRUE(head_of("/t/bad.skeleton", &head));
    TEST_ASSERT_TRUE(cellul.starts(
        &(CatenaFinitaCfg){.src = head.refusal, .cap = sizeof(head.refusal), .other = "bad.skeleton:2: "}));
    TEST_ASSERT_EQUAL_UINT(0u, head.pages);
}
