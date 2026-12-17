// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_plugins_palette.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/plugins/plugins_palette.c
//
// Its cases come from the first suite test_plugins.
//
// test_plugins.c: every bundled plugin reads and names itself, a file opens by its name, its path or its extension, a
// name becomes an id, a plugin from nothing contains what was requested, a plugin from another has its grammar,
// creating writes once and replaces only when requested, a grammar is made whole from the tree's tables, and a plugin
// serves each folder containing its table
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/editor/highlight.h"
#include "ui/cli/src/plugins/plugin_catalog.h"
#include "ui/cli/src/plugins/plugins.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_out[1u << 18u];

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// a color of a palette written `name=value` on a line of the line `context`
static void color_listed(const CliPluginColorCfg *args)
{
    VerbaLinea *const line = args->context;
    mmgr_line_put(line, args->name);
    mmgr_line_ch(line, '=');
    mmgr_line_put(line, args->value);
    mmgr_line_ch(line, '\n');
}

// the id of a plugin with a palette written on a line of the line `context`
static void palette_id_listed(const CliPluginIdCfg *args)
{
    VerbaLinea *const line = args->context;
    mmgr_line_put(line, args->id);
    mmgr_line_ch(line, '\n');
}

void test_every_plugin_with_a_palette_is_listed_and_the_c_palette_names_its_keyword_color(void)
{
    VerbaLinea ids = {s_out, sizeof(s_out), 0ULL};
    EMBED_CALL(cli_plugins_each_id.palettes_each, CliPluginsEachIdCfg, .each = palette_id_listed, .context = &ids);
    (void)mmgr_line_finish(&ids);
    CLI_TEST_ASSERT_CONTAINS("c\n", s_out);
    CLI_TEST_ASSERT_CONTAINS("python\n", s_out);
    VerbaLinea colors = {s_out, sizeof(s_out), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_plugins_id_each.palette_each, CliPluginsIdEachCfg, .id = "c", .each = color_listed,
                                .context = &colors));
    (void)mmgr_line_finish(&colors);
    CLI_TEST_ASSERT_CONTAINS("keyword=#a48cffff\n", s_out);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_plugins_id_each.palette_each, CliPluginsIdEachCfg, .id = "no-such-plugin",
                                 .each = color_listed, .context = &colors));
}

void test_a_palette_color_set_is_written_into_the_readers_copy_of_the_plugin(void)
{
    char home[CLI_PATH_MAX_LEN];
    cli_unity_folder("plugins_palette_home", home);
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_plugins_id_name_value.palette_set, CliPluginsIdNameValueCfg, .id = "c",
                                .name = "keyword", .value = "#11223344"));
    VerbaLinea colors = {s_out, sizeof(s_out), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_plugins_id_each.palette_each, CliPluginsIdEachCfg, .id = "c", .each = color_listed,
                                .context = &colors));
    (void)mmgr_line_finish(&colors);
    CLI_TEST_ASSERT_CONTAINS("keyword=#11223344\n", s_out);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_plugins_id_name_value.palette_set, CliPluginsIdNameValueCfg,
                                 .id = "no-such-plugin", .name = "keyword", .value = "#11223344"));
}
