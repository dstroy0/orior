// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_watch_read.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/watch_read.c
//
// Its cases come from the first suite test_watch.
//
// test_watch.c: the checks of the watch. A batch reports which folders and files changed. On Windows and on Linux, the
// system reports a written file and a new one. A poll of the tree finds what changed since the last poll. An entry that
// the patterns of the watch hide still marks its folder changed as it comes or goes. The watch leaves out the whole
// write of a hidden file
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/base/error_frame/error_note.h"
#include "includes/base/job_ring/job_ring.h"
#include "ui/cli/src/editor/watch_internal.h"
#include "ui/cli/src/text/patterns.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_seen[1u << 14u];

static VerbaLinea s_seen_line = {s_seen, EMBED_SIZEOF(s_seen), 0ULL};

static char s_root[PATH_MAX_LEN];

// the tree `name`, its src/a.rs written, into s_root
static void tree_written(const char *name)
{
    char src[PATH_MAX_LEN];
    cli_unity_folder(name, s_root);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "src", .joined = src);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = src));
    cli_unity_file(s_root, "src/a.rs", "one");
}

// a change reported, `path type` appended to the others, `|` between them
static void change_recorded(const EachPathTypeCfg *args)
{
    mmgr_line_put(&s_seen_line, (s_seen_line.at > 0ULL) ? "|" : "");
    mmgr_line_put(&s_seen_line, args->path);
    mmgr_line_ch(&s_seen_line, ' ');
    mmgr_line_decimal(&s_seen_line, args->type, 1u);
}

// the test fixture: a first poll of the tree, one file changed, one file added, then a second poll. The changes go
// into s_seen with a NUL terminator. The fixture runs once per process: a tree's first reading stays in memory until
// its process ends
static void tree_polled(void)
{
    static int s_polled = 0;
    if (s_polled)
    {
        return;
    }
    s_polled = 1;
    tree_written("watch_poll");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_watch_internal.first_read_state, CliWatchCtx, .root = s_root));
    cli_unity_file(s_root, "src/a.rs", "a longer text");
    cli_unity_file(s_root, "src/b.rs", "three");
    s_seen_line.at = 0ULL;
    EMBED_CALL(cli_watch_internal.read_again, CliWatchCtx, .root = s_root, .emit = change_recorded,
               .context = EMBED_NULL);
    (void)mmgr_line_finish(&s_seen_line);
}

// the seen changes contain `path` with `type`
static void assert_seen(const char *path, unsigned int type)
{
    char required[PATH_MAX_LEN];
    VerbaLinea line = {required, EMBED_SIZEOF(required), 0ULL};
    mmgr_line_put(&line, path);
    mmgr_line_ch(&line, ' ');
    mmgr_line_decimal(&line, type, 1u);
    (void)mmgr_line_finish(&line);
    CLI_TEST_ASSERT_CONTAINS(required, s_seen);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_poll_finds_a_written_file(void)
{
    tree_polled();
    assert_seen("src/a.rs", CHANGE_MODIFIED);
}

void test_a_poll_finds_a_new_file(void)
{
    tree_polled();
    assert_seen("src/b.rs", CHANGE_ADDED);
}
