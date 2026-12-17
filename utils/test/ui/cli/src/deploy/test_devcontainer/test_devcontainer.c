// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_devcontainer.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/deploy/devcontainer.c
//
// Its cases come from the first suite test_devcontainer.
//
// test_devcontainer.c: an image's container mounts the tree and runs its commands there, a Dockerfile is built from its
// context with its args, a compose description brings up its service, and a description with nothing to build reports
// so
#include "ui/cli/src/deploy/devcontainer_internal.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CliPlan s_plan;

static char s_dir[CLI_PATH_MAX_LEN];

static char s_base[CLI_PATH_MAX_LEN];

static char s_error[512];

static VerbaLinea s_err_msg;

// the folder `folder` with `description` written at `at` in it, its path into s_dir and its last name into s_base
static void tree_written(const char *folder, const char *description, const char *at)
{
    char path[CLI_PATH_MAX_LEN];
    cli_unity_folder(folder, s_dir);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_dir, .relative = ".devcontainer", .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path));
    cli_unity_file(s_dir, at, description);
    const char *const slash = EMBED_CALL(cli_text_byte.last, CliTextByteCfg, .text = s_dir,
                                         .length_value = CLI_UNITY_LENGTH(s_dir), .byte = '/');
    const char *const backslash = EMBED_CALL(cli_text_byte.last, CliTextByteCfg, .text = s_dir,
                                             .length_value = CLI_UNITY_LENGTH(s_dir), .byte = '\\');
    const char *const base = (backslash > slash) ? backslash + 1 : ((slash != NULL) ? slash + 1 : s_dir);
    memor.cpy(&(MemoriaCfg){.dst = s_base, .src = base, .bytes = CLI_UNITY_LENGTH(base) + 1ULL});
}

// an image's description read into s_plan
static void image_planned(void)
{
    tree_written("devcontainer_image",
                 "{\n  // the image\n  \"image\": \"python:3.12\",\n  \"containerEnv\": { \"TREE\": "
                 "\"${containerWorkspaceFolder}\" },\n"
                 "  \"mounts\": [{ \"source\": \"cache\", \"target\": \"/cache\", \"type\": \"volume\" }],\n"
                 "  \"runArgs\": [\"--cap-add=SYS_PTRACE\"],\n  \"postCreateCommand\": \"pip install -e .\",\n"
                 "  \"postStartCommand\": [\"git\", \"status\"],\n}\n",
                 ".devcontainer/devcontainer.json");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_devcontainer_root.plan, CliDevcontainerRootCfg, .root = s_dir, .plan_out = &s_plan,
                                .err_msg = &s_err_msg));
}

void setUp(void)
{
    cli_unity_begun();
    s_err_msg = (VerbaLinea){s_error, sizeof(s_error), 0ULL};
}

void tearDown(void)
{
}

void test_the_container_is_named_for_the_tree(void)
{
    char named[CLI_PATH_MAX_LEN];
    image_planned();
    EMBED_CALL(cli_devcontainer_root_name.name, CliDevcontainerRootNameCfg, .root = s_dir, .name = named);
    TEST_ASSERT_EQUAL_STRING(
        EMBED_CALL(cli_devcontainer_plan_at.plan_text, CliDevcontainerPlanAtCfg, .plan = &s_plan, .at = s_plan.name),
        named);
}

void test_json_with_comments_and_trailing_commas_is_made_plain(void)
{
    static const char s_text[] = "{\n  // the image\n  \"image\": \"a//b\", /* kept? no */\n  \"list\": [1, 2,],\n}\n";
    char buffer[256];
    VerbaLinea plain = {buffer, sizeof(buffer), 0ULL};
    EMBED_CALL(cli_devcontainer_text.plain_json, CliDevcontainerTextCfg, .text = s_text, .size = sizeof(s_text) - 1u,
               .plain = &plain);
    (void)mmgr_line_finish(&plain);
    CLI_TEST_ASSERT_CONTAINS("\"image\": \"a//b\"", buffer);
    CLI_TEST_ASSERT_CONTAINS("\"list\": [1, 2]", buffer);
    TEST_ASSERT_NULL(
        cellul.find(&(CatenaFinitaCfg){.src = buffer, .other = "// the", .cap = sizeof(buffer), .other_cap = 7ULL}));
    TEST_ASSERT_NULL(
        cellul.find(&(CatenaFinitaCfg){.src = buffer, .other = "kept?", .cap = sizeof(buffer), .other_cap = 6ULL}));
    TEST_ASSERT_NULL(
        cellul.find(&(CatenaFinitaCfg){.src = buffer, .other = ",\n}", .cap = sizeof(buffer), .other_cap = 4ULL}));
}
