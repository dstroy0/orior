// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_command_line_help.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/command_line_help.c
//
// Its cases come from the first suite test_command_line.
//
// test_command_line.c: the help's lines wrapped preserving every word and the width, the help staying within its width
// and naming every command, a run exiting as its program does, a job named by its id, the tail of its id or its title,
// and the values a run's words set on a job
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/command_line_internal.h"
#include "ui/cli/src/command_line/commands.h"
#include "ui/cli/src/comms/comms.h"
#include "ui/cli/src/comms/interface.h"
#include "ui/cli/src/runs/runner.h"
#include "ui/cli/src/tests/test_runs.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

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

static CliItem s_items[CLI_ITEMS_MAX];

// a line of a wrapping recorded
static void line_recorded(const CliEachLineSizeCfg *args)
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
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_commands.read, CliCommandsCfg, .err_msg = &err_msg));
    VerbaLinea help = {s_help, sizeof(s_help) - 1u, 0ULL};
    EMBED_CALL(cli_command_line_out_err_msg_shell_internal.help, CliCommandLineOutErrMsgShellCtx, .out = &help);
    s_help[help.at] = '\0';
}

void setUp(void)
{
    cli_unity_begun();
    s_lines.count = 0u;
}

void tearDown(void)
{
}

void test_a_long_usage_wraps_onto_more_than_one_line(void)
{
    EMBED_CALL(cli_command_line_text_each_internal.help_wrap, CliCommandLineTextEachCtx, .text = s_usage,
               .width = 40ULL, .indent = 2ULL, .each = line_recorded, .context = &s_lines);
    TEST_ASSERT_GREATER_THAN_UINT(1u, s_lines.count);
}

void test_every_wrapped_line_is_40_characters_at_max(void)
{
    EMBED_CALL(cli_command_line_text_each_internal.help_wrap, CliCommandLineTextEachCtx, .text = s_usage,
               .width = 40ULL, .indent = 2ULL, .each = line_recorded, .context = &s_lines);
    for (unsigned int at = 0u; at < s_lines.count; at += 1u)
    {
        TEST_ASSERT_LESS_OR_EQUAL_UINT64(40ULL, EMBED_CALL(cli_text_size_byte.characters, CliTextSizeByteCfg,
                                                           .text = s_lines.line[at],
                                                           .size = CLI_UNITY_LENGTH(s_lines.line[at])));
    }
}

void test_every_line_after_the_first_is_indented_two_spaces(void)
{
    EMBED_CALL(cli_command_line_text_each_internal.help_wrap, CliCommandLineTextEachCtx, .text = s_usage,
               .width = 40ULL, .indent = 2ULL, .each = line_recorded, .context = &s_lines);
    for (unsigned int at = 1u; at < s_lines.count; at += 1u)
    {
        TEST_ASSERT_TRUE(
            cellul.starts(&(CatenaFinitaCfg){.src = s_lines.line[at], .other = "  ", .cap = CLI_POOL_BYTES}));
        TEST_ASSERT_FALSE(
            cellul.starts(&(CatenaFinitaCfg){.src = s_lines.line[at], .other = "   ", .cap = CLI_POOL_BYTES}));
    }
}

void test_the_lines_trimmed_and_joined_restore_the_text(void)
{
    char joined[512];
    VerbaLinea whole = {joined, sizeof(joined), 0ULL};
    EMBED_CALL(cli_command_line_text_each_internal.help_wrap, CliCommandLineTextEachCtx, .text = s_usage,
               .width = 40ULL, .indent = 2ULL, .each = line_recorded, .context = &s_lines);
    for (unsigned int at = 0u; at < s_lines.count; at += 1u)
    {
        unsigned long long from = 0ULL;
        unsigned long long to = 0ULL;
        EMBED_CALL(cli_text_size_from_u_64s.trim, CliTextSizeFromU64sCfg, .text = s_lines.line[at],
                   .size = CLI_UNITY_LENGTH(s_lines.line[at]), .from_u64s = &from, .to_u64s = &to);
        mmgr_line_put(&whole, (at > 0u) ? " " : "");
        mmgr_line_put_n(&whole, s_lines.line[at] + from, to - from);
    }
    CLI_TEST_ASSERT_TEXT(s_usage, joined, whole.at);
}

void test_a_short_text_is_one_line(void)
{
    EMBED_CALL(cli_command_line_text_each_internal.help_wrap, CliCommandLineTextEachCtx, .text = "short",
               .width = 40ULL, .indent = 2ULL, .each = line_recorded, .context = &s_lines);
    TEST_ASSERT_EQUAL_UINT(1u, s_lines.count);
    TEST_ASSERT_EQUAL_STRING("short", s_lines.line[0]);
}

void test_every_line_of_the_help_is_within_its_width(void)
{
    help_written();
    for (const char *line = s_help; *line != '\0';)
    {
        const char *const end = cellul.chr(&(CatenaFinitaCfg){.src = line, .cap = CLI_POOL_BYTES, .byte = '\n'});
        // a line end inside the help, at or past the line's start
        const unsigned long long size = (end != NULL) ? (unsigned long long)(end - line) : CLI_UNITY_LENGTH(line);
        TEST_ASSERT_LESS_OR_EQUAL_UINT64(
            CLI_HELP_WIDTH, EMBED_CALL(cli_text_size_byte.characters, CliTextSizeByteCfg, .text = line, .size = size));
        line += size + ((end != NULL) ? 1u : 0u);
    }
}

void test_the_help_names_every_command_of_every_menu(void)
{
    help_written();
    for (unsigned int menu = 0u; menu < cli_menus(); menu += 1u)
    {
        char word[CLI_LABEL_MAX_LEN];
        EMBED_CALL(cli_commands_menu_word.menu_word, CliCommandsMenuWordCfg, .menu = menu, .word_out = word);
        const unsigned int items = EMBED_CALL(cli_commands_menu_capacity.menu_items, CliCommandsMenuCapacityCfg,
                                              .menu = menu, .items = s_items, .capacity = CLI_ITEMS_MAX);
        for (unsigned int at = 0u; at < items; at += 1u)
        {
            char usage[CLI_LABEL_MAX_LEN * 2u + 16u];
            VerbaLinea line = {usage, sizeof(usage), 0ULL};
            mmgr_line_put(&line, "imp ");
            mmgr_line_put(&line, word);
            mmgr_line_ch(&line, ' ');
            mmgr_line_put(&line, s_items[at].command);
            (void)mmgr_line_finish(&line);
            CLI_TEST_ASSERT_CONTAINS(usage, s_help);
        }
    }
}
