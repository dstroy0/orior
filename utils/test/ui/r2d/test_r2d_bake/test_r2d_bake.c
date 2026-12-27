// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_r2d_bake.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/r2d/r2d_bake.c
//
// The word `bake` of r2d writes the sheet of a skeleton into a folder. For a game, it writes the sheet of each skeleton
// that an atlas of the game names. It passes an atlas that names a sheet. A refusal goes to the errors with its path,
// its line and its reason. The source is a source of r2d and not of the library, and so the suite compiles it in
#include "includes/platform/platform.h"
#include "includes/text/messages/messages.h"
#include "ui/r2d/r2d_bake.c"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// what the command wrote on its errors
static char s_err_text[1u << 16u];
static VerbaLinea s_err = {s_err_text, EMBED_SIZEOF(s_err_text), 0ULL};
// the folder of the case
static char s_root[PATH_MAX_LEN];

// the errors of r2d, which main.c writes to the standard error, kept for the case
void r2d_said(const R2dCfg *args)
{
    mmgr_line_put(&s_err, args->text);
    (void)mmgr_line_finish(&s_err);
}

// a skeleton of one square that moves, which bakes into one page
static const char s_square[] = "skeleton dot\n"
                               "x -8\n"
                               "y -8\n"
                               "size 16 16\n"
                               "fps 2\n"
                               "bone root\n"
                               "slot root.body attachment square\n"
                               "skin default\n"
                               "attachment root.body.square region\n"
                               "rect -4 -4 8 8 color ff0000ff\n"
                               "end\n"
                               "end\n"
                               "animation move\n"
                               "time 0\n"
                               "root.translate(px 0 0)\n"
                               "time 1\n"
                               "root.translate(px 4 0)\n"
                               "end\n";

// The words `r2d bake` with the `count` words after them. The answer is the exit of the program
static int baked(const char *path, const char *folder, int count)
{
    // Explicit casts give the words as program_main takes them. The bake reads its words and writes none of them
    char *words[4] = {"r2d", "bake", (char *)(embed_word)path, (char *)(embed_word)folder};
    return EMBED_CALL(r2d_baked, R2dWordsCfg, .count = count + 1, .words = words);
}

// the path of `name` in the folder of the case, into `out`
static void at_root(const char *name, char *out)
{
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = name, .joined = out);
}

// whether the file at `name` in the folder of the case is there
static int there(const char *name)
{
    char path[PATH_MAX_LEN];
    at_root(name, path);
    unsigned long long size = 0ULL;
    return platform_file_size(path, &size);
}

void setUp(void)
{
    cli_unity_begun();
    s_err.at = 0ULL;
    s_err_text[0] = '\0';
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

void test_a_skeleton_bakes_its_atlas_and_page_into_the_folder(void)
{
    char path[PATH_MAX_LEN];
    char out[PATH_MAX_LEN];
    cli_unity_folder("programs_skeleton", s_root);
    cli_unity_file(s_root, "dot.skeleton", s_square);
    at_root("dot.skeleton", path);
    at_root("out", out);
    TEST_ASSERT_EQUAL_INT(0, baked(path, out, 3));
    TEST_ASSERT_TRUE(there("out/dot.atlas"));
    TEST_ASSERT_TRUE(there("out/dot.png"));
    TEST_ASSERT_EQUAL_STRING("", s_err_text);
}

void test_a_game_bakes_each_skeleton_that_its_atlases_name_and_passes_a_sheet(void)
{
    char path[PATH_MAX_LEN];
    char out[PATH_MAX_LEN];
    cli_unity_folder("programs_game", s_root);
    at_root("art", path);
    TEST_ASSERT_TRUE(platform_folders_made(path, 0755u));
    cli_unity_file(s_root, "art/dot.skeleton", s_square);
    cli_unity_file(s_root, "fight.game", "game fight\nview 32 24\natlas dot art/dot.skeleton\natlas old old.atlas\n");
    at_root("fight.game", path);
    at_root("out", out);
    TEST_ASSERT_EQUAL_INT(0, baked(path, out, 3));
    TEST_ASSERT_TRUE(there("out/dot.atlas"));
    TEST_ASSERT_TRUE(there("out/dot.png"));
    TEST_ASSERT_FALSE(there("out/old.atlas"));
    TEST_ASSERT_EQUAL_STRING("", s_err_text);
}

void test_a_game_that_does_not_read_gives_its_line_and_its_reason(void)
{
    char path[PATH_MAX_LEN];
    char out[PATH_MAX_LEN];
    cli_unity_folder("programs_game_bad", s_root);
    cli_unity_file(s_root, "bad.game", "game bad\nview 32 24\nwobble 3\n");
    at_root("bad.game", path);
    at_root("out", out);
    TEST_ASSERT_EQUAL_INT(1, baked(path, out, 3));
    CLI_TEST_ASSERT_CONTAINS("bad.game:3: a statement, a key, an event, a verb or a word has no meaning here\n",
                             s_err_text);
    TEST_ASSERT_FALSE(there("out"));
}

void test_a_skeleton_of_a_game_that_does_not_read_fails_the_bake_and_the_next_still_bakes(void)
{
    char path[PATH_MAX_LEN];
    char out[PATH_MAX_LEN];
    cli_unity_folder("programs_game_lost", s_root);
    cli_unity_file(s_root, "dot.skeleton", s_square);
    cli_unity_file(s_root, "lost.game", "game lost\nview 32 24\natlas gone gone.skeleton\natlas dot dot.skeleton\n");
    at_root("lost.game", path);
    at_root("out", out);
    TEST_ASSERT_EQUAL_INT(1, baked(path, out, 3));
    CLI_TEST_ASSERT_CONTAINS("gone.skeleton: a file does not read\n", s_err_text);
    TEST_ASSERT_TRUE(there("out/dot.atlas"));
}

void test_a_game_that_is_not_there_does_not_read(void)
{
    char path[PATH_MAX_LEN];
    char out[PATH_MAX_LEN];
    cli_unity_folder("programs_game_none", s_root);
    at_root("none.game", path);
    at_root("out", out);
    TEST_ASSERT_EQUAL_INT(1, baked(path, out, 3));
    CLI_TEST_ASSERT_CONTAINS("none.game: a file does not read\n", s_err_text);
}

void test_a_bake_with_no_folder_gives_its_usage(void)
{
    TEST_ASSERT_EQUAL_INT(2, baked("dot.skeleton", EMBED_NULL, 2));
    CLI_TEST_ASSERT_CONTAINS(command_line_message("r2d.bake-usage"), s_err_text);
}
