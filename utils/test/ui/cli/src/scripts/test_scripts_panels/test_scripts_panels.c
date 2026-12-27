// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_scripts_panels.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/scripts/scripts_panels.c
#include "includes/base/job_ring/job_ring.h"
#include "includes/base/pool/pool.h"
#include "includes/program/command_line/command_line.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "ui/cli/src/scripts/scripts_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- stand-ins ----
//
// Stand-ins take the ask of a plugin's command, the start of the worker's thread, the notices, the pool's passes and
// the pool's next cells. The case drives the worker on its own thread. The pool refuses the pass that the worker takes
// after the case's presses, and the worker returns

// the asks: their count, the last command, value and fields, and whether the next ask fails
static unsigned int s_asks;
static char s_asked[CLI_SCRIPTS_PANEL_COMMAND];
static char s_asked_value[CLI_SCRIPTS_PANEL_VALUE];
static char s_asked_fields[1u << 15u];
static int s_ask_failed;
static const char *s_ask_why;
// whether the worker's thread starts, and how many starts the panels asked for
static int s_thread_refused;
static unsigned int s_starts;
// the notices posted, and the passes that the pool grants before it refuses one
static unsigned int s_notices;
static unsigned int s_passes;
// whether the pool refuses its next movable cell and its next temporary cell. Then whether a temporary cell adds fields
// to the panel "p" of "plug" as the pool takes it
static int s_movable_refused;
static int s_temporary_refused;
static int s_fields_grow;

static int ask_given(const CliScriptsCfg *args)
{
    s_asks += 1u;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_asked, .src = args->name, .cap = EMBED_SIZEOF(s_asked)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_asked_value, .src = args->value, .cap = EMBED_SIZEOF(s_asked_value)});
    VerbaLinea fields = {s_asked_fields, EMBED_SIZEOF(s_asked_fields), 0ULL};
    mmgr_line_put_n(&fields, (args->fields != EMBED_NULL) ? args->fields : "", args->fields_length);
    (void)mmgr_line_finish(&fields);
    // an answer past the worker's line, which the worker lets go as it fills
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        mmgr_line_put(args->answer, "an answer of more bytes than the worker keeps, ");
    }
    if (s_ask_failed)
    {
        mmgr_line_put(args->err_msg, (s_ask_why != EMBED_NULL) ? s_ask_why : "");
        return 0;
    }
    return 1;
}

static const CliScriptsNs s_test_scripts = {.ask = ask_given,
                                            .stop = cli_scripts_stop,
                                            .running = cli_scripts_running,
                                            .quiet = cli_scripts_quiet,
                                            .timed = cli_scripts_timed};

static int thread_given(const ThreadCtx *args)
{
    (void)args;
    s_starts += 1u;
    return !s_thread_refused;
}

static const ThreadNs s_test_thread = {
    .thread_start = thread_given, .job_start = thread_job_start, .job_waited = thread_job_waited};

static void notice_given(const NoticesCfg *args)
{
    (void)args;
    s_notices += 1u;
}

static int pass_given(PlatformPoolPass *pass)
{
    if (s_passes == 0u)
    {
        return 0;
    }
    s_passes -= 1u;
    return platform_pool_pass_entered(pass);
}

// The worker's waits: their count. A wait presses the row 1 of the panel on display, as the reader would, and the
// worker takes it at once
static unsigned int s_waits;

static void wait_given(const WakeCtx *args)
{
    (void)args;
    s_waits += 1u;
    (void)cli_scripts_panels_press(&(CliScriptsPanelsCfg){.source = CLI_SCRIPTS_PRESS_ROW, .at = 1u});
}

static const WakeNs s_test_wake = {.wake_all = system_calls_wake_all,
                                   .wake_read = system_calls_wake_read,
                                   .wake_wait_seen = wait_given,
                                   .wake_wait_for = system_calls_wake_wait_for,
                                   .wake_wait_seen_for = system_calls_wake_wait_seen_for};

// The test's guard: the pool's, which refuses its next movable or temporary cell where the case asks
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;

static const CarcerMovableEntry *movable_given(embed_word size, const CellOwner *owner)
{
    if (s_movable_refused)
    {
        s_movable_refused = 0;
        return EMBED_NULL;
    }
    return g_platform_guard->movable_buf_alloc(size, owner);
}

static void fields_grown(void);

static void *temporary_given(embed_word size, const CellOwner *owner)
{
    if (s_temporary_refused)
    {
        s_temporary_refused = 0;
        return EMBED_NULL;
    }
    if (s_fields_grow)
    {
        s_fields_grow = 0;
        fields_grown();
    }
    return g_platform_guard->temporary_buf_alloc(size, owner);
}

// the source compiled here, with the test's asks, threads, notices, passes and guard
#define cli_scripts s_test_scripts
#define thread_internal s_test_thread
#define notice_post notice_given
#define platform_pool_pass_entered pass_given
#define g_platform_guard s_test_guard
#define wake_internal s_test_wake
#include "ui/cli/src/scripts/scripts_panels.c"
#undef cli_scripts
#undef thread_internal
#undef notice_post
#undef platform_pool_pass_entered
#undef g_platform_guard
#undef wake_internal

void setUp(void)
{
    cli_unity_begun();
    s_guard = *g_platform_guard;
    s_guard.movable_buf_alloc = movable_given;
    s_guard.temporary_buf_alloc = temporary_given;
    s_asks = 0u;
    s_asked[0] = '\0';
    s_asked_value[0] = '\0';
    s_asked_fields[0] = '\0';
    s_ask_failed = 0;
    s_ask_why = EMBED_NULL;
    s_thread_refused = 0;
    s_starts = 0u;
    s_notices = 0u;
    s_passes = 0u;
    s_movable_refused = 0;
    s_temporary_refused = 0;
    s_fields_grow = 0;
    s_waits = 0u;
    cli_scripts_panels_end();
    (void)cli_scripts_panels_step();
    // no press waits, and none claims the worker
    s_press_first = 0u;
    s_press_count = 0u;
    s_press_started = 0;
}

void tearDown(void)
{
    cli_scripts_panels_end();
}

// ---- a panel's rows, its show, its presses and its fields ----

static CliScriptsPanelRow s_rows[8];
static CliScriptsPanelPart s_tabs[2];
static CliScriptsPanelPart s_actions[2];
static char s_why[1024];

// the row `at`: its type, name, detail, command and value
static void row_put(unsigned int at, unsigned int type, const char *name, const char *detail, const char *command,
                    const char *value)
{
    memor.set(&(MemoriaCfg){.dst = &s_rows[at], .val = 0, .bytes = EMBED_SIZEOF(s_rows[at])});
    s_rows[at].type = type;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_rows[at].name, .src = name, .cap = CLI_SCRIPTS_PANEL_NAME});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_rows[at].detail, .src = detail, .cap = CLI_SCRIPTS_PANEL_DETAIL});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_rows[at].command, .src = command, .cap = CLI_SCRIPTS_PANEL_COMMAND});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_rows[at].value, .src = value, .cap = CLI_SCRIPTS_PANEL_VALUE});
}

// a part: its label, command and value
static CliScriptsPanelPart part(const char *label, const char *command, const char *value)
{
    CliScriptsPanelPart made;
    memor.set(&(MemoriaCfg){.dst = &made, .val = 0, .bytes = EMBED_SIZEOF(made)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = made.label, .src = label, .cap = CLI_SCRIPTS_PANEL_LABEL});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = made.command, .src = command, .cap = CLI_SCRIPTS_PANEL_COMMAND});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = made.value, .src = value, .cap = CLI_SCRIPTS_PANEL_VALUE});
    return made;
}

// the panel `panel` of `id` shown with `rows` of s_rows, two tabs and two actions: whether the show took it
static int shown(const char *id, const char *panel, unsigned int rows)
{
    VerbaLinea why = {s_why, EMBED_SIZEOF(s_why), 0ULL};
    const int took = cli_scripts_panels_show(&(CliScriptsPanelsCfg){.id = id,
                                                                    .panel = panel,
                                                                    .title = "Title",
                                                                    .tabs = s_tabs,
                                                                    .tab_count = 2u,
                                                                    .actions = s_actions,
                                                                    .action_count = 2u,
                                                                    .rows = s_rows,
                                                                    .row_count = rows,
                                                                    .err_msg = &why});
    (void)mmgr_line_finish(&why);
    return took;
}

// The panel "p" of "plug": a heading, an item with a command, two fields with commands, and an item with none
static void panel_given(void)
{
    row_put(0u, CLI_SCRIPTS_ROW_HEADING, "Head", "", "", "");
    row_put(1u, CLI_SCRIPTS_ROW_ITEM, "Item", "", "item.run", "{\"a\":1}");
    row_put(2u, CLI_SCRIPTS_ROW_FIELD, "user", "ann", "field.go", "");
    row_put(3u, CLI_SCRIPTS_ROW_FIELD, "pass", "x\xc3\xa9", "", "");
    row_put(4u, CLI_SCRIPTS_ROW_ITEM, "Quiet", "", "", "");
    s_tabs[0] = part("One", "tab.one", "1");
    s_tabs[1] = part("Two", "", "");
    s_actions[0] = part("Go", "act.go", "");
    s_actions[1] = part("Stop", "act.stop", "2");
    TEST_ASSERT_TRUE(shown("plug", "p", 5u));
}

// a press of the part `source` at `at`: whether it sends a command, and whether a field took the keys into `keys`
static int pressed(unsigned int source, unsigned int at, int *keys)
{
    return cli_scripts_panels_press(&(CliScriptsPanelsCfg){.source = source, .at = at, .keys_out = keys});
}

void test_a_panel_shows_in_the_place_of_its_last_show_and_new_ones_come_after_up_to_the_max(void)
{
    panel_given();
    TEST_ASSERT_EQUAL_UINT(CLI_SCRIPTS_PANELS_MOVED | CLI_SCRIPTS_PANELS_CAME, cli_scripts_panels_step());
    // a show again keeps the field that has the keys where its row is still there, and lets it go where not
    int keys = 0;
    TEST_ASSERT_FALSE(pressed(CLI_SCRIPTS_PRESS_ROW, 3u, &keys));
    TEST_ASSERT_TRUE(keys);
    TEST_ASSERT_TRUE(shown("plug", "p", 5u));
    CliScriptsPanelRow row;
    TEST_ASSERT_TRUE(cli_scripts_panels_row(&(CliScriptsPanelsCfg){.at = 3u, .row_out = &row}));
    TEST_ASSERT_TRUE(row.focused);
    TEST_ASSERT_TRUE(shown("plug", "p", 2u));
    TEST_ASSERT_EQUAL_UINT(2u, cli_scripts_panels_rows());
    TEST_ASSERT_FALSE(cli_scripts_panels_row(&(CliScriptsPanelsCfg){.at = 2u, .row_out = &row}));
    // a panel with no rows takes no cell, and a cell the pool refuses fails the show
    TEST_ASSERT_TRUE(shown("plug", "empty", 0u));
    s_movable_refused = 1;
    TEST_ASSERT_FALSE(shown("plug", "refused", 1u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("scripts-calls.no-memory-call"), s_why);
    // the panels fill to their max, and the show refuses one more and gives its cell back
    char name[16];
    for (unsigned int at = cli_scripts_panels_count(); at < CLI_SCRIPTS_PANELS; at += 1u)
    {
        VerbaLinea named = {name, EMBED_SIZEOF(name), 0ULL};
        mmgr_line_put(&named, "n");
        mmgr_line_decimal(&named, at, 1u);
        (void)mmgr_line_finish(&named);
        TEST_ASSERT_TRUE(shown("plug", name, 1u));
    }
    TEST_ASSERT_FALSE(shown("plug", "one more", 1u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("scripts-calls.too-many-panels"), s_why);
}

void test_a_hidden_panel_gives_its_place_to_the_last_and_the_display_follows(void)
{
    panel_given();
    TEST_ASSERT_TRUE(shown("plug", "q", 1u));
    TEST_ASSERT_TRUE(shown("plug", "r", 1u));
    // r on display. A hide of no panel changes nothing, and a hide of p puts r in its place, still on display
    cli_scripts_panels_hide(&(CliScriptsPanelsCfg){.id = "plug", .panel = "none"});
    TEST_ASSERT_EQUAL_UINT(3u, cli_scripts_panels_count());
    cli_scripts_panels_hide(&(CliScriptsPanelsCfg){.id = "plug", .panel = "p"});
    TEST_ASSERT_EQUAL_UINT(2u, cli_scripts_panels_count());
    TEST_ASSERT_EQUAL_UINT(0u, cli_scripts_panels_displayed());
    // a hide of a panel that is neither on display nor last leaves the display
    TEST_ASSERT_TRUE(shown("plug", "s", 1u));
    cli_scripts_panels_choose(&(CliScriptsPanelsCfg){.at = 2u});
    cli_scripts_panels_hide(&(CliScriptsPanelsCfg){.id = "plug", .panel = "q"});
    TEST_ASSERT_EQUAL_UINT(1u, cli_scripts_panels_displayed());
    // the panel on display hidden puts the one before it on display, and the first stays first
    cli_scripts_panels_choose(&(CliScriptsPanelsCfg){.at = 0u});
    cli_scripts_panels_hide(&(CliScriptsPanelsCfg){.id = "plug", .panel = "r"});
    TEST_ASSERT_EQUAL_UINT(0u, cli_scripts_panels_displayed());
    cli_scripts_panels_hide(&(CliScriptsPanelsCfg){.id = "plug", .panel = "s"});
    TEST_ASSERT_EQUAL_UINT(CLI_SCRIPTS_PANEL_NONE, cli_scripts_panels_displayed());
}

void test_each_press_waits_for_the_worker_and_a_row_a_tab_or_an_action_sends_its_command(void)
{
    panel_given();
    int keys = 0;
    // a heading, an item with no command, a tab with none, and parts past the last send nothing
    TEST_ASSERT_FALSE(pressed(CLI_SCRIPTS_PRESS_ROW, 0u, &keys));
    TEST_ASSERT_FALSE(pressed(CLI_SCRIPTS_PRESS_ROW, 4u, &keys));
    TEST_ASSERT_FALSE(pressed(CLI_SCRIPTS_PRESS_TAB, 1u, &keys));
    TEST_ASSERT_FALSE(pressed(CLI_SCRIPTS_PRESS_ROW, 9u, &keys));
    TEST_ASSERT_FALSE(pressed(CLI_SCRIPTS_PRESS_TAB, 9u, &keys));
    TEST_ASSERT_FALSE(pressed(CLI_SCRIPTS_PRESS_ACTION, 9u, EMBED_NULL));
    // with no field that has the keys, a press of the field sends nothing
    TEST_ASSERT_FALSE(pressed(CLI_SCRIPTS_PRESS_FOCUSED, 0u, EMBED_NULL));
    // the first press claims the worker's start, which the system refuses, and the next claims it again
    s_thread_refused = 1;
    TEST_ASSERT_TRUE(pressed(CLI_SCRIPTS_PRESS_ROW, 1u, &keys));
    TEST_ASSERT_FALSE(keys);
    TEST_ASSERT_EQUAL_UINT(1u, s_starts);
    s_thread_refused = 0;
    TEST_ASSERT_TRUE(pressed(CLI_SCRIPTS_PRESS_TAB, 0u, EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(2u, s_starts);
    TEST_ASSERT_TRUE(pressed(CLI_SCRIPTS_PRESS_ACTION, 1u, EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(2u, s_starts);
    // presses past the ring's room wait for none
    while (s_press_count < CLI_SCRIPTS_PRESSES)
    {
        TEST_ASSERT_TRUE(pressed(CLI_SCRIPTS_PRESS_ACTION, 0u, EMBED_NULL));
    }
    TEST_ASSERT_FALSE(pressed(CLI_SCRIPTS_PRESS_ACTION, 0u, EMBED_NULL));
    // the worker asks each press in the order that it came, with the fields of its panel. A command with no value
    // goes with null, and the pass that the pool refuses ends the worker
    s_passes = 4u;
    panels_work(EMBED_NULL);
    TEST_ASSERT_EQUAL_UINT(4u, s_asks);
    TEST_ASSERT_EQUAL_STRING("act.go", s_asked);
    TEST_ASSERT_EQUAL_STRING("null", s_asked_value);
    TEST_ASSERT_EQUAL_STRING("{\"user\":\"ann\",\"pass\":\"x\xc3\xa9\"}", s_asked_fields);
}

void test_an_ask_that_fails_posts_why_and_a_panel_with_no_fields_asks_with_none(void)
{
    panel_given();
    // an ask that fails with why posts it, and one with no why posts nothing
    s_ask_failed = 1;
    s_ask_why = "it broke";
    TEST_ASSERT_TRUE(pressed(CLI_SCRIPTS_PRESS_ROW, 1u, EMBED_NULL));
    TEST_ASSERT_TRUE(pressed(CLI_SCRIPTS_PRESS_ROW, 1u, EMBED_NULL));
    s_passes = 1u;
    panels_work(EMBED_NULL);
    TEST_ASSERT_EQUAL_UINT(1u, s_notices);
    s_ask_why = EMBED_NULL;
    s_passes = 1u;
    TEST_ASSERT_TRUE(pressed(CLI_SCRIPTS_PRESS_ROW, 1u, EMBED_NULL));
    TEST_ASSERT_TRUE(pressed(CLI_SCRIPTS_PRESS_ROW, 1u, EMBED_NULL));
    panels_work(EMBED_NULL);
    TEST_ASSERT_EQUAL_UINT(1u, s_notices);
    // fields with no cell fail the ask before it goes, and say why
    s_ask_failed = 0;
    s_temporary_refused = 1;
    s_passes = 1u;
    TEST_ASSERT_TRUE(pressed(CLI_SCRIPTS_PRESS_ROW, 1u, EMBED_NULL));
    TEST_ASSERT_TRUE(pressed(CLI_SCRIPTS_PRESS_ROW, 1u, EMBED_NULL));
    panels_work(EMBED_NULL);
    TEST_ASSERT_EQUAL_UINT(2u, s_notices);
    TEST_ASSERT_EQUAL_UINT(2u, s_asks);
    // a panel with no fields asks with none
    row_put(0u, CLI_SCRIPTS_ROW_ITEM, "Only", "", "only.run", "");
    TEST_ASSERT_TRUE(shown("plug", "p", 1u));
    TEST_ASSERT_TRUE(pressed(CLI_SCRIPTS_PRESS_ROW, 0u, EMBED_NULL));
    TEST_ASSERT_TRUE(pressed(CLI_SCRIPTS_PRESS_ROW, 0u, EMBED_NULL));
    s_passes = 1u;
    panels_work(EMBED_NULL);
    TEST_ASSERT_EQUAL_STRING("only.run", s_asked);
    TEST_ASSERT_EQUAL_STRING("", s_asked_fields);
}

// Three fields put on the panel "p" of "plug" as the pool takes the cell of its fields. Each name and detail is
// control bytes at their max, which the JSON escapes to six bytes each. Thus they pass the room that the count of two
// fields gave
static void fields_grown(void)
{
    static char s_name[CLI_SCRIPTS_PANEL_NAME];
    static char s_detail[CLI_SCRIPTS_PANEL_DETAIL];
    memor.set(&(MemoriaCfg){.dst = s_name, .val = 1, .bytes = EMBED_SIZEOF(s_name) - 1u});
    memor.set(&(MemoriaCfg){.dst = s_detail, .val = 1, .bytes = EMBED_SIZEOF(s_detail) - 1u});
    for (unsigned int at = 5u; at < 8u; at += 1u)
    {
        row_put(at, CLI_SCRIPTS_ROW_FIELD, s_name, s_detail, "", "");
    }
    TEST_ASSERT_TRUE(shown("plug", "p", 8u));
}

void test_fields_that_grow_between_their_count_and_their_write_are_counted_again(void)
{
    panel_given();
    TEST_ASSERT_TRUE(pressed(CLI_SCRIPTS_PRESS_ROW, 1u, EMBED_NULL));
    TEST_ASSERT_TRUE(pressed(CLI_SCRIPTS_PRESS_ROW, 1u, EMBED_NULL));
    // the panel gains its three fields as the pool takes the first cell. The write passes that cell, and the call
    // counts the five fields again
    s_fields_grow = 1;
    s_passes = 1u;
    panels_work(EMBED_NULL);
    TEST_ASSERT_EQUAL_UINT(1u, s_asks);
    TEST_ASSERT_EQUAL_STRING_LEN("{\"user\":\"ann\",\"pass\":\"x\xc3\xa9\",\"\\u0001", s_asked_fields, 30u);
    TEST_ASSERT_EQUAL_UINT8('}', s_asked_fields[CLI_UNITY_LENGTH(s_asked_fields) - 1u]);
}

void test_a_panel_hidden_before_the_worker_takes_its_press_asks_with_no_fields(void)
{
    panel_given();
    TEST_ASSERT_TRUE(pressed(CLI_SCRIPTS_PRESS_ROW, 1u, EMBED_NULL));
    TEST_ASSERT_TRUE(pressed(CLI_SCRIPTS_PRESS_ROW, 1u, EMBED_NULL));
    cli_scripts_panels_hide(&(CliScriptsPanelsCfg){.id = "plug", .panel = "p"});
    s_passes = 1u;
    panels_work(EMBED_NULL);
    TEST_ASSERT_EQUAL_UINT(1u, s_asks);
    TEST_ASSERT_EQUAL_STRING("", s_asked_fields);
}

void test_a_worker_with_no_press_waits_until_one_comes(void)
{
    panel_given();
    // the worker finds no press and waits. The press of the wait comes, and the pass that the pool refuses ends it
    panels_work(EMBED_NULL);
    TEST_ASSERT_EQUAL_UINT(1u, s_waits);
    TEST_ASSERT_EQUAL_UINT(0u, s_asks);
}

void test_a_press_with_no_panel_on_display_or_on_a_field_s_row_that_changed_sends_nothing(void)
{
    // with no panel, a press sends nothing, and the keys go nowhere
    TEST_ASSERT_FALSE(pressed(CLI_SCRIPTS_PRESS_ROW, 0u, EMBED_NULL));
    TEST_ASSERT_FALSE(cli_scripts_panels_key(&(CliScriptsPanelsCfg){.name = "Tab"}));
    panel_given();
    // The field of row 2 takes the keys, and a show again puts an item in its row. The keys stay on the row, which is
    // no field, and a press of the field sends nothing
    TEST_ASSERT_FALSE(pressed(CLI_SCRIPTS_PRESS_ROW, 2u, EMBED_NULL));
    row_put(2u, CLI_SCRIPTS_ROW_ITEM, "Now an item", "", "item.now", "");
    TEST_ASSERT_TRUE(shown("plug", "p", 5u));
    TEST_ASSERT_FALSE(pressed(CLI_SCRIPTS_PRESS_FOCUSED, 0u, EMBED_NULL));
}

void test_a_panel_named_by_another_plugin_or_with_no_title_is_its_own(void)
{
    panel_given();
    // the same panel's name from another plugin is another panel, and a show with no title has an empty one
    VerbaLinea why = {s_why, EMBED_SIZEOF(s_why), 0ULL};
    TEST_ASSERT_TRUE(cli_scripts_panels_show(&(CliScriptsPanelsCfg){
        .id = "other", .panel = "p", .title = EMBED_NULL, .rows = s_rows, .row_count = 1u, .err_msg = &why}));
    TEST_ASSERT_EQUAL_UINT(2u, cli_scripts_panels_count());
    char title[CLI_SCRIPTS_PANEL_TITLE];
    TEST_ASSERT_TRUE(cli_scripts_panels_title(&(CliScriptsPanelsCfg){.at = 0u, .title_out = title}));
    TEST_ASSERT_EQUAL_STRING("Title", title);
    TEST_ASSERT_TRUE(cli_scripts_panels_title(&(CliScriptsPanelsCfg){.at = 1u, .title_out = title}));
    TEST_ASSERT_EQUAL_STRING("", title);
    // with three panels and the first on display, a hide of the second leaves the display on the first
    TEST_ASSERT_TRUE(shown("plug", "third", 1u));
    cli_scripts_panels_choose(&(CliScriptsPanelsCfg){.at = 0u});
    cli_scripts_panels_hide(&(CliScriptsPanelsCfg){.id = "other", .panel = "p"});
    TEST_ASSERT_EQUAL_UINT(0u, cli_scripts_panels_displayed());
    // the panel on display past the first hidden puts the one before it on display
    TEST_ASSERT_TRUE(shown("plug", "fourth", 1u));
    cli_scripts_panels_hide(&(CliScriptsPanelsCfg){.id = "plug", .panel = "fourth"});
    TEST_ASSERT_EQUAL_UINT(1u, cli_scripts_panels_displayed());
}

// the keys `name` given to the field that has them: whether it took them
static int keyed(const char *name)
{
    return cli_scripts_panels_key(&(CliScriptsPanelsCfg){.name = name});
}

// the text of the row `at`'s detail
static const char *detail_of(unsigned int at)
{
    static CliScriptsPanelRow s_row;
    TEST_ASSERT_TRUE(cli_scripts_panels_row(&(CliScriptsPanelsCfg){.at = at, .row_out = &s_row}));
    return s_row.detail;
}

void test_a_field_with_the_keys_takes_text_erases_characters_and_passes_the_keys_on(void)
{
    panel_given();
    // with no field that has the keys, the keys and the text go nowhere
    TEST_ASSERT_FALSE(keyed("Tab"));
    cli_scripts_panels_type(&(CliScriptsPanelsCfg){.text = "z", .size = 1u});
    // a press of the field gives it the keys, and the text goes after its own, to the first control character
    int keys = 0;
    TEST_ASSERT_FALSE(pressed(CLI_SCRIPTS_PRESS_ROW, 2u, &keys));
    TEST_ASSERT_TRUE(keys);
    cli_scripts_panels_type(&(CliScriptsPanelsCfg){.text = "ie\tx", .size = 4u});
    TEST_ASSERT_EQUAL_STRING("annie", detail_of(2u));
    cli_scripts_panels_type(&(CliScriptsPanelsCfg){.text = "\t", .size = 1u});
    // a text past the field's room changes nothing
    static char s_long[CLI_SCRIPTS_PANEL_DETAIL];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'l', .bytes = EMBED_SIZEOF(s_long) - 1u});
    cli_scripts_panels_type(&(CliScriptsPanelsCfg){.text = s_long, .size = EMBED_SIZEOF(s_long) - 1u});
    TEST_ASSERT_EQUAL_STRING("annie", detail_of(2u));
    // Backspace erases a character, Enter sends the field's command, and another key is not the field's
    TEST_ASSERT_TRUE(keyed("Backspace"));
    TEST_ASSERT_EQUAL_STRING("anni", detail_of(2u));
    TEST_ASSERT_TRUE(keyed("Enter"));
    TEST_ASSERT_EQUAL_UINT(1u, s_press_count);
    TEST_ASSERT_FALSE(keyed("Home"));
    // Tab gives the keys to the next field, and from the last to the first; a field of a character of two bytes
    // erases both
    TEST_ASSERT_TRUE(keyed("Tab"));
    TEST_ASSERT_TRUE(keyed("Backspace"));
    TEST_ASSERT_EQUAL_STRING("x", detail_of(3u));
    TEST_ASSERT_TRUE(keyed("Backspace"));
    TEST_ASSERT_TRUE(keyed("Backspace"));
    TEST_ASSERT_EQUAL_STRING("", detail_of(3u));
    // a field with no command sends nothing on Enter
    TEST_ASSERT_TRUE(keyed("Enter"));
    TEST_ASSERT_EQUAL_UINT(1u, s_press_count);
    TEST_ASSERT_TRUE(keyed("Tab"));
    TEST_ASSERT_TRUE(cli_scripts_panels_row(&(CliScriptsPanelsCfg){.at = 2u, .row_out = &(CliScriptsPanelRow){0}}));
    // a long text erases its last character from no further back than a character's bytes
    cli_scripts_panels_type(&(CliScriptsPanelsCfg){.text = "\x80\x80\x80\x80\x80", .size = 5u});
    TEST_ASSERT_TRUE(keyed("Backspace"));
    TEST_ASSERT_EQUAL_UINT64(5ULL, CLI_UNITY_LENGTH(detail_of(2u)));
}

void test_the_parts_the_title_and_a_choice_read_the_panel_on_display(void)
{
    CliScriptsPanelPart parts[CLI_SCRIPTS_PANEL_PARTS];
    // with no panel on display, the parts and the rows are none, and no title is past the last
    TEST_ASSERT_EQUAL_UINT(0u, cli_scripts_panels_parts(&(CliScriptsPanelsCfg){.on = 0, .parts_out = parts}));
    TEST_ASSERT_EQUAL_UINT(0u, cli_scripts_panels_rows());
    char title[CLI_SCRIPTS_PANEL_TITLE];
    TEST_ASSERT_FALSE(cli_scripts_panels_title(&(CliScriptsPanelsCfg){.at = 0u, .title_out = title}));
    panel_given();
    TEST_ASSERT_EQUAL_UINT(2u, cli_scripts_panels_parts(&(CliScriptsPanelsCfg){.on = 1, .parts_out = parts}));
    TEST_ASSERT_EQUAL_STRING("Go", parts[0].label);
    TEST_ASSERT_EQUAL_UINT(2u, cli_scripts_panels_parts(&(CliScriptsPanelsCfg){.on = 0, .parts_out = parts}));
    TEST_ASSERT_EQUAL_STRING("One", parts[0].label);
    // a choice of the panel on display, or past the last, changes nothing
    (void)cli_scripts_panels_step();
    cli_scripts_panels_choose(&(CliScriptsPanelsCfg){.at = 0u});
    cli_scripts_panels_choose(&(CliScriptsPanelsCfg){.at = 5u});
    TEST_ASSERT_EQUAL_UINT(0u, cli_scripts_panels_step());
}
