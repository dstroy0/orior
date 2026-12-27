// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_linux_watch.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/platform/posix/linux/linux_watch.c
//
// The cases call the watch of the system through the library, as each system builds its own. Thus they hold on macOS
// and Windows too, where the system's calls refuse a root that does not fit
#include "includes/program/command_line/command_line_base.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
    watch_system_stop();
}

// a change that the watch reports, which no case waits for
static void change_seen(const EachPathTypeCfg *args)
{
    (void)args;
}

// each folder of the case watched
static int folder_watched(const PathRootCtx *args)
{
    (void)args;
    return 1;
}

// the watch started on `root`: what the call returns
static int watched(const char *root)
{
    return command_line_watch_system_start(
        &(RootContextCtx){.root = root, .context = EMBED_NULL, .emit = change_seen, .folder_watched = folder_watched});
}

void test_a_watch_starts_on_a_tree_and_refuses_an_empty_root_or_one_past_a_paths_room(void)
{
    char tree[PATH_MAX_LEN];
    cli_unity_folder("linux_watch_tree", tree);
    TEST_ASSERT_TRUE(watched(tree));
    watch_system_stop();
    TEST_ASSERT_FALSE(watched(""));
    // a root past the room of a path, which a copy would cut to another folder
    static char s_long[PATH_MAX_LEN + 8u];
    VerbaLinea line = {s_long, EMBED_SIZEOF(s_long), 0ULL};
    mmgr_line_put(&line, tree);
    mmgr_line_ch(&line, '/');
    while (line.at < (EMBED_SIZEOF(s_long) - 2u))
    {
        mmgr_line_ch(&line, 'f');
    }
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&line));
    TEST_ASSERT_FALSE(watched(s_long));
}
