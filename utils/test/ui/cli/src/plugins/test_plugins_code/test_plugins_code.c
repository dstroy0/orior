// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_plugins_code.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/plugins/plugins_code.c
//
// Its cases come from the first suite test_plugins.
//
// test_plugins.c: every bundled plugin reads and names itself, a file opens by its name, its path or its extension, a
// name becomes an id, a plugin from nothing contains what was requested, a plugin from another has its grammar,
// creating writes once and replaces only when requested, a grammar is made whole from the tree's tables, and a plugin
// serves each folder containing its table
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/program/plugins/plugins.h"
#include "ui/cli/src/editor/highlight.h"
#include "ui/cli/src/plugins/plugin_catalog.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// `text` written to the file `name` of the folder `folder`, the folders it is in made
static void file_written(const char *folder, const char *name, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = name, .joined = path);
    for (char *at = path + CLI_UNITY_LENGTH(folder) + 1u; at[0] != '\0'; at += 1)
    {
        if (at[0] == '/')
        {
            at[0] = '\0';
            EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path);
            at[0] = '/';
        }
    }
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                        .bytes = text, .size = CLI_UNITY_LENGTH(text)),
                             name);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_plugins_code_is_read_from_its_folder_with_its_manifest_in_hand(void)
{
    static const char s_manifest[] =
        "{\"id\": \"inline\", \"name\": \"Inline\", \"version\": \"1.0.0\", \"type\": \"script\", \"main\": \"a.js\"}";
    static const char s_outside[] = "{\"id\": \"inline\", \"name\": \"Inline\", \"version\": \"1.0.0\", \"type\": "
                                    "\"script\", \"main\": \"../a.js\"}";
    char dir[PATH_MAX_LEN];
    char code[256];
    char why[PATH_MAX_LEN * 2u];
    VerbaLinea out = {code, EMBED_SIZEOF(code), 0ULL};
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_unity_folder("plugins_code_in", dir);
    file_written(dir, "a.js", "const a = 1;");
    TEST_ASSERT_TRUE(EMBED_CALL(plugins_id.code_in, PluginsIdCfg, .id = "inline", .folder_read = dir,
                                .text = s_manifest, .size = EMBED_SIZEOF(s_manifest) - 1u, .out = &out,
                                .err_msg = &err_msg));
    (void)mmgr_line_finish(&out);
    TEST_ASSERT_EQUAL_STRING("const a = 1;", code);
    out.at = 0ULL;
    TEST_ASSERT_FALSE(EMBED_CALL(plugins_id.code_in, PluginsIdCfg, .id = "inline", .folder_read = dir,
                                 .text = s_outside, .size = EMBED_SIZEOF(s_outside) - 1u, .out = &out,
                                 .err_msg = &err_msg));
}
