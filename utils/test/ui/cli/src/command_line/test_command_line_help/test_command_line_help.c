// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_command_line_help.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/command_line_help.c
//
// Its cases come from the first suite test_command_line.
//
// test_command_line.c: the help's lines wrapped preserving every word and the width, the help staying within its width
// and naming every command, a run exiting as its program does, a job named by its id, the tail of its id or its title,
// and the values a run's words set on a job
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/runner/runner.h"
#include "includes/network/comms/comms.h"
#include "includes/network/comms/interface.h"
#include "includes/program/command_line/command_line_internal.h"
#include "includes/program/command_line/commands.h"
#include "includes/text/text.h"
#include "ui/cli/src/tests/test_runs.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// What the command line wrote out, a line each with a newline after it. The source compiles here too. Stand-ins
// record its writes to the command line's output, and a stand-in of the pool's guard refuses the temporary cell a
// case names
static char s_written[1u << 16u];
static unsigned long long s_written_at;

static void written_put(const char *text, unsigned long long size)
{
    VerbaLinea line = {s_written, EMBED_SIZEOF(s_written), s_written_at};
    mmgr_line_put_n(&line, text, size);
    mmgr_line_ch(&line, '\n');
    if (mmgr_line_finish(&line) != 0ULL)
    {
        s_written_at = line.at;
    }
}

static void out_given(const CommandLineCommandLineCtx *args)
{
    written_put(args->text, CLI_UNITY_LENGTH(args->text));
}

static void out_line_given(const CommandLineTextSizeCtx *args)
{
    written_put(args->text, args->size);
}

static const CommandLineNsTable s_test_out = {.out = out_given};
static const CommandLineTextSizeNs s_test_out_line = {.out_line = out_line_given};

static unsigned int s_refused;
static unsigned int s_taken;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static void *temporary_given(embed_word size, const CellOwner *owner)
{
    s_taken += 1u;
    return (s_taken == s_refused) ? EMBED_NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

#define command_line_internal s_test_out
#define command_line_text_size_internal s_test_out_line
#define g_platform_guard s_test_guard
#include "ui/cli/src/command_line/command_line_help.c"
#undef command_line_internal
#undef command_line_text_size_internal
#undef g_platform_guard

// the max lines and messages a case records
#define RECORDED_LINES 64u

// The lines a wrapping wrote
typedef struct
{
    char line[RECORDED_LINES][256];
    unsigned int count;
} WrappedLines;

static const char s_usage[] = "imp file new-plugin <name> --ext <ext,...> [--from <plugin>] [--line-comment <text>] "
                              "[--keywords <a,b>]";

static WrappedLines s_lines;

static char s_help[1u << 18u];

static CommandLineItem s_items[ITEMS_MAX];

// a line of a wrapping recorded
static void line_recorded(const EachLineSizeCfg *args)
{
    WrappedLines *const lines = args->context;
    if ((lines->count < RECORDED_LINES) && (args->size < 256ULL))
    {
        memor.cpy(&(MemoriaCfg){.dst = lines->line[lines->count], .src = args->line, .bytes = args->size});
        lines->line[lines->count][args->size] = '\0';
        lines->count += 1u;
    }
}

// the help written into s_help, the menus read first
static void help_written(void)
{
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &err_msg));
    VerbaLinea help = {s_help, EMBED_SIZEOF(s_help) - 1u, 0ULL};
    EMBED_CALL(command_line_out_err_msg_shell_internal.help, CommandLineOutErrMsgShellCtx, .out = &help);
    s_help[help.at] = '\0';
}

void setUp(void)
{
    cli_unity_begun();
    s_lines.count = 0u;
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_refused = 0u;
    s_taken = 0u;
    s_written[0] = '\0';
    s_written_at = 0ULL;
}

void tearDown(void)
{
}

void test_a_long_usage_wraps_onto_more_than_one_line(void)
{
    EMBED_CALL(command_line_text_each_internal.help_wrap, CommandLineTextEachCtx, .text = s_usage, .width = 40ULL,
               .indent = 2ULL, .each = line_recorded, .context = &s_lines);
    TEST_ASSERT_GREATER_THAN_UINT(1u, s_lines.count);
}

void test_every_wrapped_line_is_40_characters_at_max(void)
{
    EMBED_CALL(command_line_text_each_internal.help_wrap, CommandLineTextEachCtx, .text = s_usage, .width = 40ULL,
               .indent = 2ULL, .each = line_recorded, .context = &s_lines);
    for (unsigned int at = 0u; at < s_lines.count; at += 1u)
    {
        TEST_ASSERT_LESS_OR_EQUAL_UINT64(40ULL, EMBED_CALL(text_size_byte.characters, TextSizeByteCfg,
                                                           .text = s_lines.line[at],
                                                           .size = CLI_UNITY_LENGTH(s_lines.line[at])));
    }
}

void test_every_line_after_the_first_is_indented_two_spaces(void)
{
    EMBED_CALL(command_line_text_each_internal.help_wrap, CommandLineTextEachCtx, .text = s_usage, .width = 40ULL,
               .indent = 2ULL, .each = line_recorded, .context = &s_lines);
    for (unsigned int at = 1u; at < s_lines.count; at += 1u)
    {
        TEST_ASSERT_TRUE(cellul.starts(&(CatenaFinitaCfg){.src = s_lines.line[at], .other = "  ", .cap = POOL_BYTES}));
        TEST_ASSERT_FALSE(
            cellul.starts(&(CatenaFinitaCfg){.src = s_lines.line[at], .other = "   ", .cap = POOL_BYTES}));
    }
}

void test_the_lines_trimmed_and_joined_restore_the_text(void)
{
    char joined[512];
    VerbaLinea whole = {joined, EMBED_SIZEOF(joined), 0ULL};
    EMBED_CALL(command_line_text_each_internal.help_wrap, CommandLineTextEachCtx, .text = s_usage, .width = 40ULL,
               .indent = 2ULL, .each = line_recorded, .context = &s_lines);
    for (unsigned int at = 0u; at < s_lines.count; at += 1u)
    {
        unsigned long long from = 0ULL;
        unsigned long long to = 0ULL;
        EMBED_CALL(text_size_from_u_64s.trim, TextSizeFromU64sCfg, .text = s_lines.line[at],
                   .size = CLI_UNITY_LENGTH(s_lines.line[at]), .from_u64s = &from, .to_u64s = &to);
        mmgr_line_put(&whole, (at > 0u) ? " " : "");
        mmgr_line_put_n(&whole, s_lines.line[at] + from, to - from);
    }
    CLI_TEST_ASSERT_TEXT(s_usage, joined, whole.at);
}

void test_a_short_text_is_one_line(void)
{
    EMBED_CALL(command_line_text_each_internal.help_wrap, CommandLineTextEachCtx, .text = "short", .width = 40ULL,
               .indent = 2ULL, .each = line_recorded, .context = &s_lines);
    TEST_ASSERT_EQUAL_UINT(1u, s_lines.count);
    TEST_ASSERT_EQUAL_STRING("short", s_lines.line[0]);
}

void test_every_line_of_the_help_is_within_its_width(void)
{
    help_written();
    for (const char *line = s_help; *line != '\0';)
    {
        const char *const end = cellul.chr(&(CatenaFinitaCfg){.src = line, .cap = POOL_BYTES, .byte = '\n'});
        // a line end inside the help, at or past the line's start
        const unsigned long long size = (end != EMBED_NULL) ? (unsigned long long)(end - line) : CLI_UNITY_LENGTH(line);
        TEST_ASSERT_LESS_OR_EQUAL_UINT64(
            HELP_WIDTH, EMBED_CALL(text_size_byte.characters, TextSizeByteCfg, .text = line, .size = size));
        line += size + ((end != EMBED_NULL) ? 1u : 0u);
    }
}

void test_the_help_names_every_command_of_every_menu(void)
{
    help_written();
    for (unsigned int menu = 0u; menu < command_line_menus(); menu += 1u)
    {
        char word[LABEL_MAX_LEN];
        EMBED_CALL(commands_menu_word.menu_word, CommandsMenuWordCfg, .menu = menu, .word_out = word);
        const unsigned int items = EMBED_CALL(commands_menu_capacity.menu_items, CommandsMenuCapacityCfg, .menu = menu,
                                              .items = s_items, .capacity = ITEMS_MAX);
        for (unsigned int at = 0u; at < items; at += 1u)
        {
            char usage[LABEL_MAX_LEN * 2u + 16u];
            VerbaLinea line = {usage, EMBED_SIZEOF(usage), 0ULL};
            mmgr_line_put(&line, "imp ");
            mmgr_line_put(&line, word);
            mmgr_line_ch(&line, ' ');
            mmgr_line_put(&line, s_items[at].command);
            (void)mmgr_line_finish(&line);
            CLI_TEST_ASSERT_CONTAINS(usage, s_help);
        }
    }
}

// the completion script for `shell` written into s_help: 1 where the shell is one the call writes for
static int completions_for(const char *shell)
{
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    VerbaLinea out = {s_help, EMBED_SIZEOF(s_help) - 1u, 0ULL};
    const int written = EMBED_CALL(command_line_out_err_msg_shell_internal.completions, CommandLineOutErrMsgShellCtx,
                                   .out = &out, .err_msg = &err_msg, .shell = shell);
    s_help[out.at] = '\0';
    if (!written)
    {
        (void)mmgr_line_finish(&err_msg);
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_help, .src = why, .cap = EMBED_SIZEOF(s_help)});
    }
    return written;
}

void test_each_shell_gets_its_completion_script_and_another_says_so(void)
{
    help_written();
    TEST_ASSERT_TRUE(completions_for("bash"));
    CLI_TEST_ASSERT_CONTAINS("complete -o default -F _orior orior", s_help);
    TEST_ASSERT_TRUE(completions_for("zsh"));
    CLI_TEST_ASSERT_CONTAINS("bashcompinit", s_help);
    TEST_ASSERT_TRUE(completions_for("fish"));
    CLI_TEST_ASSERT_CONTAINS("__fish_use_subcommand", s_help);
    TEST_ASSERT_TRUE(completions_for("powershell"));
    CLI_TEST_ASSERT_CONTAINS("Register-ArgumentCompleter", s_help);
    TEST_ASSERT_FALSE(completions_for("tcsh"));
    CLI_TEST_ASSERT_CONTAINS("tcsh", s_help);
}

void test_the_keys_of_each_menus_commands_are_written_under_its_title(void)
{
    help_written();
    command_line_keys();
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, s_written_at);
    CLI_TEST_ASSERT_CONTAINS("  ", s_written);
}

void test_the_words_after_a_menu_are_its_commands_and_its_jobs(void)
{
    help_written();
    char word[LABEL_MAX_LEN];
    unsigned int written_most = 0u;
    for (unsigned int menu = 0u; menu < command_line_menus(); menu += 1u)
    {
        EMBED_CALL(commands_menu_word.menu_word, CommandsMenuWordCfg, .menu = menu, .word_out = word);
        s_written_at = 0ULL;
        command_line_next_words(&(CommandLineNamedCtx){.named = EMBED_NULL, .menu_word = word});
        written_most = (s_written_at > written_most) ? (unsigned int)s_written_at : written_most;
    }
    TEST_ASSERT_GREATER_THAN_UINT(0u, written_most);
    // a word that names no menu has none
    s_written_at = 0ULL;
    command_line_next_words(&(CommandLineNamedCtx){.named = EMBED_NULL, .menu_word = "no-such-menu"});
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_written_at);
}

void test_with_no_cell_the_help_and_the_words_write_nothing_of_their_rows(void)
{
    help_written();
    s_refused = 1u;
    s_taken = 0u;
    char word[LABEL_MAX_LEN];
    EMBED_CALL(commands_menu_word.menu_word, CommandsMenuWordCfg, .menu = 0u, .word_out = word);
    command_line_next_words(&(CommandLineNamedCtx){.named = EMBED_NULL, .menu_word = word});
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_written_at);
    s_taken = 0u;
    VerbaLinea help = {s_help, EMBED_SIZEOF(s_help) - 1u, 0ULL};
    EMBED_CALL(command_line_out_err_msg_shell_internal.help, CommandLineOutErrMsgShellCtx, .out = &help);
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, help.at);
}
