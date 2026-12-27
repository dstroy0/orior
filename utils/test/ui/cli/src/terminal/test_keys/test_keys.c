// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_keys.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/terminal/keys.c
//
// Its cases come from the first suite test_terminal.
//
// test_terminal.c: an xterm reads a shell's output into a text paged over a file, a line each of its screen's rows:
// characters at the cursor, the SGR of their style before them, the cursor moved, lines erased, the lines that leave
// the main screen's top as it scrolls joining the history above it and the history cleared, the history beyond the
// lines retained taken out of the text's head, the text written through to its file, the second screen's rows after the
// main screen's, the answers to where the cursor is, the folder a shell reports, wrapping at the last column,
// characters past ASCII cut between two reads, a column's place among a line's units and a line's characters with its
// sequences left out; a shell started in a pseudo-terminal, what it writes drained onto its xterm, text typed while it
// starts sent once it settles, and its end printed; and the terminal's tabs, the panel opened on a tab whose shell
// starts as its pane is sized, the keys it takes and those it lets go to the window, the panel and its panes as they
// are, the panel's place stored as the window ends and read back as it starts, a tab's shell started in its folder, its
// file in the folder the settings name with the defaults written there, and the rows located at the end written through
// to its file; and the panel's menu, Split Terminal displayed on while a shell is beside the one displayed, opened
// where it was asked for
#include "embed_types.h"
#include "includes/base/pool/pool.h"
#include "includes/develop/editor/document.h"
#include "includes/develop/editor/view.h"
#include "includes/develop/terminal/shells.h"
#include "includes/develop/terminal/terminal_tabs.h"
#include "includes/develop/terminal/xterm.h"
#include "includes/program/machine/state.h"
#include "ui/cli/src/editor/pages.h"
#include "ui/cli/src/terminal/keys.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_text[1024];

// the key of the text the xterm writes into, and the folder and the file the text pages over. Then whether a text
// is under the key
static const char *const s_key = "terminal-check";

static char s_folder[PATH_MAX_LEN];

static char s_path[PATH_MAX_LEN];

static int s_folder_created;

static int s_stored;

// the bytes the key `name` sends with the modifiers `mods` into s_text, ended by a 0: 1, or 0 where it sends nothing
static int key_sent(const char *name, unsigned int mods, int application_cursor)
{
    // Explicit cast takes the length of a key's name, which an unsigned int counts
    const unsigned int size = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES});
    VerbaLinea out = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    const int sends = EMBED_CALL(cli_terminal_key.bytes, CliTerminalKeyCfg, .name = name, .name_size = size,
                                 .mods = mods, .application_cursor = application_cursor, .out = &out);
    (void)mmgr_line_finish(&out);
    return sends;
}

void setUp(void)
{
    cli_unity_begun();
    if (!s_folder_created)
    {
        s_folder_created = 1;
        cli_unity_folder("terminal", s_folder);
    }
}

void tearDown(void)
{
    if (s_stored)
    {
        EMBED_CALL(editor_document.release, DocumentCfg, .key = s_key);
        EMBED_CALL(cli_pages.release, CliPagesCfg, .key = s_key);
        (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = s_path);
        s_stored = 0;
    }
}

void test_the_cursor_keys_send_plain_application_and_modified_sequences(void)
{
    TEST_ASSERT_TRUE(key_sent("Up", 0u, 0));
    TEST_ASSERT_EQUAL_STRING("\x1b[A", s_text);
    TEST_ASSERT_TRUE(key_sent("Up", 0u, 1));
    TEST_ASSERT_EQUAL_STRING("\x1bOA", s_text);
    TEST_ASSERT_TRUE(key_sent("Left", CLI_TERMINAL_MOD_CONTROL, 0));
    TEST_ASSERT_EQUAL_STRING("\x1b[1;5D", s_text);
    TEST_ASSERT_TRUE(key_sent("End", CLI_TERMINAL_MOD_SHIFT | CLI_TERMINAL_MOD_ALT, 1));
    TEST_ASSERT_EQUAL_STRING("\x1b[1;4F", s_text);
}

void test_the_keys_with_sequences_of_their_own_send_them_alt_putting_an_escape_first(void)
{
    TEST_ASSERT_TRUE(key_sent("Tab", CLI_TERMINAL_MOD_SHIFT, 0));
    TEST_ASSERT_EQUAL_STRING("\x1b[Z", s_text);
    TEST_ASSERT_TRUE(key_sent("Enter", CLI_TERMINAL_MOD_ALT, 0));
    TEST_ASSERT_EQUAL_STRING("\x1b\r", s_text);
    TEST_ASSERT_TRUE(key_sent("F5", 0u, 0));
    TEST_ASSERT_EQUAL_STRING("\x1b[15~", s_text);
    TEST_ASSERT_TRUE(key_sent("Backspace", CLI_TERMINAL_MOD_CONTROL, 0));
    TEST_ASSERT_EQUAL_STRING("\x08", s_text);
}

void test_control_sends_control_characters_and_alt_an_escape_and_the_character(void)
{
    TEST_ASSERT_TRUE(key_sent("A", CLI_TERMINAL_MOD_CONTROL, 0));
    TEST_ASSERT_EQUAL_STRING("\x01", s_text);
    TEST_ASSERT_TRUE(key_sent("[", CLI_TERMINAL_MOD_CONTROL, 0));
    TEST_ASSERT_EQUAL_STRING("\x1b", s_text);
    TEST_ASSERT_TRUE(key_sent("Space", CLI_TERMINAL_MOD_CONTROL, 0));
    TEST_ASSERT_EQUAL_UINT(0u, (unsigned int)s_text[0]);
    TEST_ASSERT_TRUE(key_sent("/", CLI_TERMINAL_MOD_CONTROL | CLI_TERMINAL_MOD_SHIFT, 0));
    TEST_ASSERT_EQUAL_STRING("\x7f", s_text);
    TEST_ASSERT_TRUE(key_sent("A", CLI_TERMINAL_MOD_ALT, 0));
    TEST_ASSERT_EQUAL_STRING("\x1b"
                             "a",
                             s_text);
    TEST_ASSERT_TRUE(key_sent("A", CLI_TERMINAL_MOD_ALT | CLI_TERMINAL_MOD_SHIFT, 0));
    TEST_ASSERT_EQUAL_STRING("\x1b"
                             "A",
                             s_text);
    TEST_ASSERT_FALSE(key_sent("A", 0u, 0));
    TEST_ASSERT_FALSE(key_sent("2", CLI_TERMINAL_MOD_CONTROL, 0));
}
