// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_executables_dotnet.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/programs/executables_dotnet.c
#include "includes/callback_cfg/callback_cfg.h"
#include "includes/messages/messages.h"
#include "includes/executables/executables_internal.h"
#include "includes/json_tree/json_tree.h"
#include "includes/text/text.h"
#include "includes/system_calls/query_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// The system's DOTNET_ROOT, NULL for none, and the places where .NET installs for every user, two at max. Also the
// program that a .NET build made, NULL where the call finds none
static const char *s_dotnet_root;
static const char *s_installed[2];
static unsigned int s_installed_count;
static const char *s_artifact;
// The folder of a PyInstaller spec, and whether its warnings are there. Also the modules that PyInstaller did not
// find, each with its importers
static const char *s_spec_folder;
static int s_warned;
static const char *const *s_modules;
static unsigned int s_module_count;
// the temporary cells of the programs' owner that the test's guard grants before it refuses one, ~0u for all
static unsigned int s_grants;

static int environment_given(const QueryNameValueCtx *args)
{
    if (s_dotnet_root == NULL)
    {
        return 0;
    }
    memor.cpy(
        &(MemoriaCfg){.dst = args->value_out, .src = s_dotnet_root, .bytes = CLI_UNITY_LENGTH(s_dotnet_root) + 1u});
    return 1;
}

static unsigned int installed_given(const CliExecutablesSystemPositionsCtx *args)
{
    for (unsigned int at = 0u; at < s_installed_count; at += 1u)
    {
        memor.cpy(&(MemoriaCfg){
            .dst = args->positions[at], .src = s_installed[at], .bytes = CLI_UNITY_LENGTH(s_installed[at]) + 1u});
    }
    return s_installed_count;
}

static int artifact_given(const CliExecutablesNameOutErrMsgCtx *args)
{
    if (s_artifact == NULL)
    {
        mmgr_line_put(args->err_msg, "no program");
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->out, .src = s_artifact, .bytes = CLI_UNITY_LENGTH(s_artifact) + 1u});
    return 1;
}

static char *warn_given(const CliExecutablesSpecCtx *args)
{
    memor.cpy(
        &(MemoriaCfg){.dst = args->folder_out, .src = s_spec_folder, .bytes = CLI_UNITY_LENGTH(s_spec_folder) + 1u});
    if (!s_warned)
    {
        return NULL;
    }
    char *const warned = g_platform_guard->temporary_buf_alloc(8u, g_cli_executables_owner);
    memor.cpy(&(MemoriaCfg){.dst = warned, .src = "warned", .bytes = 7u});
    return warned;
}

// each module and its importers passed to the call, two texts a module in s_modules
static void missing_given(const CliExecutablesTextEachCtx *args)
{
    for (unsigned int at = 0u; at < s_module_count; at += 1u)
    {
        const char *const module = s_modules[2u * at];
        const char *const importers = s_modules[(2u * at) + 1u];
        args->each_callback(&(CliEachModuleImportersCfg){.context = args->context,
                                                         .module = module,
                                                         .module_length = CLI_UNITY_LENGTH(module),
                                                         .importers = importers,
                                                         .importers_length = CLI_UNITY_LENGTH(importers)});
    }
}

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses a temporary cell of the programs' owner once s_grants runs out
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;

static void *temporary_counted(size_t size, const CellOwner *owner)
{
    if ((owner == g_cli_executables_owner) && (s_grants != ~0u))
    {
        if (s_grants == 0u)
        {
            return NULL;
        }
        s_grants -= 1u;
    }
    return pool_guard()->temporary_buf_alloc(size, owner);
}

// whether the test's search for a byte finds a colon at the start of its text
static int s_colon_first;

// the last of a byte in a text as the tree finds it, a colon at the text's start where the case asks
static const char *last_given(const CliTextByteCfg *args)
{
    return (s_colon_first && (args->byte == ':')) ? args->text : cli_text_byte.last(args);
}

static CliTextByteNs s_test_byte;
static const QueryNameValueNs s_test_environment = {.environment_read = environment_given};
static CliExecutablesHostNs s_test_host;
static const CliExecutablesNameOutErrMsgNs s_test_artifact = {.dotnet_artifact = artifact_given};
static const CliExecutablesSpecNs s_test_spec = {.pyinstaller_warn = warn_given};
static const CliExecutablesTextEachNs s_test_missing = {.pyinstaller_missing = missing_given};

// the source compiled here, with the test's environment, places of .NET, programs, PyInstaller and guard
#define query_name_value_internal s_test_environment
#define cli_executables_host s_test_host
#define cli_executables_name_out_err_msg_internal s_test_artifact
#define cli_executables_spec_internal s_test_spec
#define cli_executables_text_each_internal s_test_missing
#define g_platform_guard s_test_guard
#define cli_text_byte s_test_byte
#include "ui/cli/src/programs/executables_dotnet.c"
#undef cli_text_byte
#undef query_name_value_internal
#undef cli_executables_host
#undef cli_executables_name_out_err_msg_internal
#undef cli_executables_spec_internal
#undef cli_executables_text_each_internal
#undef g_platform_guard

// the folder of a case's tree, and what the call printed, each line after a `|`
static char s_dir[CLI_PATH_MAX_LEN];
static char s_printed[8192];
static VerbaLinea s_print = {s_printed, sizeof(s_printed), 0ULL};

static void line_printed(const CliEachLineSizeCfg *args)
{
    VerbaLinea *const out = args->context;
    mmgr_line_ch(out, '|');
    mmgr_line_put_n(out, args->line, args->size);
    (void)mmgr_line_finish(out);
}

// the full path of `name` in the case's tree into `path`
static void path_of(const char *name, char *path)
{
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_dir, .relative = name, .joined = path);
}

// the folder `name` of the case's tree made
static void folder_made(const char *name)
{
    char path[CLI_PATH_MAX_LEN];
    path_of(name, path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path));
}

// what the call advises of the build of the job `id`, printed into s_printed
static void advised(const char *id)
{
    s_print.at = 0ULL;
    s_printed[0] = '\0';
    cli_executables_built_advice(&(CliExecutablesRootCfg){
        .root = s_dir, .id = id, .lines = NULL, .sink = {.print = line_printed, .context = &s_print}});
}

// the runtimeconfig.json of the case's program App.dll written from `text`, and the program named
static void config_written(const char *text)
{
    static char s_program[CLI_PATH_MAX_LEN];
    cli_unity_file(s_dir, "App.runtimeconfig.json", text);
    path_of("App.dll", s_program);
    s_artifact = s_program;
}

void setUp(void)
{
    cli_unity_begun();
    static char s_root[CLI_PATH_MAX_LEN];
    static char s_global[CLI_PATH_MAX_LEN];
    cli_unity_folder("executables_dotnet", s_dir);
    path_of("root", s_root);
    path_of("global", s_global);
    s_dotnet_root = s_root;
    s_installed[0] = s_global;
    s_installed_count = 1u;
    s_artifact = NULL;
    s_spec_folder = s_dir;
    s_warned = 1;
    s_modules = NULL;
    s_module_count = 0u;
    s_grants = ~0u;
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_counted;
    s_test_host = cli_executables_host;
    s_test_host.dotnet_installed = installed_given;
    s_test_byte = cli_text_byte;
    s_test_byte.last = last_given;
    s_colon_first = 0;
    folder_made("root/shared/Microsoft.NETCore.App/8.0.0");
    folder_made("root/shared/Microsoft.NETCore.App/8.1.0");
    folder_made("root/shared/Microsoft.NETCore.App/7.9.9");
    folder_made("root/shared/Microsoft.NETCore.App/preview");
    folder_made("global/shared/Microsoft.AspNetCore.App/8.1.0");
    folder_made("global/shared/Old.App/6.0");
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

void test_a_job_that_is_no_program_or_names_none_gets_no_advice(void)
{
    advised("tests/Cargo.toml:app");
    advised("executable/Cargo.toml");
    advised("executable/Cargo.toml:app");
    advised("executable/App.csproj:App");
    TEST_ASSERT_EQUAL_STRING("", s_printed);
    s_colon_first = 1;
    config_written("{\"runtimeOptions\": {\"framework\": {\"name\": \"A\", \"version\": \"1\"}}}");
    advised("executable/App.csproj:App");
    TEST_ASSERT_EQUAL_STRING("", s_printed);
}

void test_a_dotnet_program_whose_runtime_no_place_has_names_it_and_the_places(void)
{
    config_written(
        "{\"runtimeOptions\": {\"framework\": {\"name\": \"Microsoft.NETCore.App\", \"version\": \"8.2.0\"}}}");
    advised("executable/App.csproj:App");
    CLI_TEST_ASSERT_CONTAINS("App.dll", s_printed);
    CLI_TEST_ASSERT_CONTAINS("Microsoft.NETCore.App", s_printed);
    CLI_TEST_ASSERT_CONTAINS("8.2.0", s_printed);
    CLI_TEST_ASSERT_CONTAINS(s_dotnet_root, s_printed);
    CLI_TEST_ASSERT_CONTAINS(", ", s_printed);
    CLI_TEST_ASSERT_CONTAINS(s_installed[0], s_printed);
}

void test_a_place_with_a_version_as_new_with_the_same_first_number_has_the_runtime(void)
{
    config_written("{\"runtimeOptions\": {\"frameworks\": [{\"name\": \"Microsoft.NETCore.App\", \"version\": "
                   "\"8.0-rc\"}, {\"name\": \"Microsoft.AspNetCore.App\", \"version\": \"8.0.9\"}, {\"name\": "
                   "\"Old.App\", \"version\": \"6..0\"}]}}");
    advised("executable/App.csproj:App");
    TEST_ASSERT_EQUAL_STRING("", s_printed);
}

void test_a_version_shorter_than_the_one_wanted_or_of_another_first_number_is_too_old(void)
{
    config_written("{\"runtimeOptions\": {\"frameworks\": [{\"name\": \"Old.App\", \"version\": \"6.0.1\"}, {\"name\": "
                   "\"Microsoft.NETCore.App\", \"version\": \"9.0\"}, {\"name\": \"Microsoft.NETCore.App\", "
                   "\"version\": \"x.99999999999\"}]}}");
    advised("executable/App.csproj:App");
    CLI_TEST_ASSERT_CONTAINS("Old.App", s_printed);
    CLI_TEST_ASSERT_CONTAINS("9.0", s_printed);
}

void test_a_framework_with_no_name_version_or_numbers_is_passed_over(void)
{
    config_written("{\"runtimeOptions\": {\"frameworks\": [{\"name\": \"Old.App\"}, {\"version\": \"1\"}, {\"name\": "
                   "\"Old.App\", \"version\": \"x.99999999999\"}], \"framework\": 7}}");
    s_dotnet_root = NULL;
    s_installed_count = 0u;
    advised("executable/App.csproj:App");
    CLI_TEST_ASSERT_CONTAINS("Old.App", s_printed);
    CLI_TEST_ASSERT_NOT_CONTAINS("|", s_printed + 1);
}

void test_a_program_with_its_runtime_in_it_or_no_config_or_no_cell_gets_no_advice(void)
{
    config_written("{\"runtimeOptions\": {\"includedFrameworks\": [], \"framework\": {\"name\": \"A\", \"version\": "
                   "\"1\"}}}");
    advised("executable/App.csproj:App");
    config_written("{}");
    advised("executable/App.csproj:App");
    config_written("{\"runtimeOptions\": {\"framework\": {\"name\": \"A\", \"version\": \"1\"}}}");
    s_grants = 0u;
    advised("executable/App.csproj:App");
    TEST_ASSERT_EQUAL_STRING("", s_printed);
}

// a path of `length` bytes, a slash and then `letter` repeated, into `path`
static void long_path(char *path, unsigned long long length, char letter)
{
    memor.set(&(MemoriaCfg){.dst = path, .val = (unsigned char)letter, .bytes = length});
    path[0] = '/';
    path[length] = '\0';
}

void test_a_place_too_long_to_hold_its_frameworks_has_none(void)
{
    static char s_root_long[CLI_PATH_MAX_LEN];
    static char s_global_long[CLI_PATH_MAX_LEN];
    long_path(s_root_long, CLI_PATH_MAX_LEN - 4u, 'r');
    long_path(s_global_long, CLI_PATH_MAX_LEN - 24u, 'g');
    s_dotnet_root = s_root_long;
    s_installed[0] = s_global_long;
    config_written("{\"runtimeOptions\": {\"framework\": {\"name\": \"Microsoft.NETCore.App\", \"version\": "
                   "\"8.0\"}}}");
    advised("executable/App.csproj:App");
    CLI_TEST_ASSERT_CONTAINS("Microsoft.NETCore.App", s_printed);
}

void test_a_programs_config_is_named_from_its_own_name_wherever_it_lies(void)
{
    static char s_long[CLI_PATH_MAX_LEN + 8u];
    s_print.at = 0ULL;
    EMBED_CALL(cli_dotnet_missing, ExecutablesDotnetCtx, .file = "C:\\out\\App.dll",
               .sink = {.print = line_printed, .context = &s_print});
    EMBED_CALL(cli_dotnet_missing, ExecutablesDotnetCtx, .file = "App",
               .sink = {.print = line_printed, .context = &s_print});
    EMBED_CALL(cli_dotnet_missing, ExecutablesDotnetCtx, .file = "",
               .sink = {.print = line_printed, .context = &s_print});
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'a', .bytes = sizeof(s_long) - 1u});
    s_long[sizeof(s_long) - 1u] = '\0';
    EMBED_CALL(cli_dotnet_missing, ExecutablesDotnetCtx, .file = s_long,
               .sink = {.print = line_printed, .context = &s_print});
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_print.at);
}

void test_a_runtime_not_found_names_the_program_by_its_last_part(void)
{
    static const char s_framework[] = "{\"name\": \"A\", \"version\": \"1\"}";
    char why[128];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    CliJson json;
    const unsigned int root =
        EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg, .json = &json,
                   .text = s_framework, .size = sizeof(s_framework) - 1u, .nodes_more = 0u, .text_more = 0ULL,
                   .err_msg = &err_msg, .owner = g_cli_executables_owner);
    s_print.at = 0ULL;
    cli_framework_check_print(&(ExecutablesDotnetCtx){.json = &json,
                                                      .framework = root,
                                                      .positions = NULL,
                                                      .position_count = 0u,
                                                      .file = "C:\\out\\App.dll",
                                                      .sink = {.print = line_printed, .context = &s_print}});
    cli_framework_check_print(&(ExecutablesDotnetCtx){.json = &json,
                                                      .framework = root,
                                                      .positions = NULL,
                                                      .position_count = 0u,
                                                      .file = "Plain.dll",
                                                      .sink = {.print = line_printed, .context = &s_print}});
    g_platform_guard->buf_release(json.node, g_cli_executables_owner);
    CLI_TEST_ASSERT_CONTAINS("App.dll", s_printed);
    CLI_TEST_ASSERT_NOT_CONTAINS("out", s_printed);
    CLI_TEST_ASSERT_CONTAINS("Plain.dll", s_printed);
}

void test_a_module_pyinstaller_missed_that_the_trees_own_code_imports_is_named_with_its_importer(void)
{
    static const char *s_list[18];
    static char s_script[CLI_PATH_MAX_LEN + 16u];
    static char s_elsewhere[CLI_PATH_MAX_LEN + 16u];
    char script[CLI_PATH_MAX_LEN];
    cli_unity_file(s_dir, "mine.py", "import requests\n");
    cli_unity_file(s_dir, "run.py", "import toml\n");
    folder_made("pkg");
    cli_unity_file(s_dir, "pkg/__init__.py", "");
    folder_made("plain");
    path_of("run.py", script);
    VerbaLinea line = {s_script, sizeof(s_script), 0ULL};
    mmgr_line_put(&line, script);
    mmgr_line_put(&line, " (top-level)");
    (void)mmgr_line_finish(&line);
    line = (VerbaLinea){s_elsewhere, sizeof(s_elsewhere), 0ULL};
    mmgr_line_put(&line, s_dir);
    mmgr_line_put(&line, "x/run.py (top-level)");
    (void)mmgr_line_finish(&line);
    const char *const list[18] = {"requests", "os (optional), mine (top-level)",
                                  "yaml",     "nosplit, ab (x), plain.mod (delayed), notthere (top-level)",
                                  "toml",     s_script,
                                  "six",      s_elsewhere,
                                  "lxml",     "pkg.sub (top-level), other (top-level)",
                                  "attr",     "__main__ (top-level)",
                                  "idna",     "run.py (top-level)",
                                  "certifi",  "sub/run.py (conditional, optional)",
                                  "zope",     ".hidden (top-level)"};
    memor.cpy(&(MemoriaCfg){.dst = s_list, .src = list, .bytes = sizeof(list)});
    s_modules = s_list;
    s_module_count = 9u;
    advised("executable/app.spec:app");
    CLI_TEST_ASSERT_CONTAINS("requests", s_printed);
    CLI_TEST_ASSERT_CONTAINS("mine", s_printed);
    CLI_TEST_ASSERT_NOT_CONTAINS("yaml", s_printed);
    CLI_TEST_ASSERT_CONTAINS("toml", s_printed);
    CLI_TEST_ASSERT_NOT_CONTAINS("six", s_printed);
    CLI_TEST_ASSERT_CONTAINS("lxml", s_printed);
    CLI_TEST_ASSERT_CONTAINS("pkg.sub", s_printed);
    CLI_TEST_ASSERT_CONTAINS("attr", s_printed);
    CLI_TEST_ASSERT_CONTAINS("idna", s_printed);
    CLI_TEST_ASSERT_NOT_CONTAINS("certifi", s_printed);
    CLI_TEST_ASSERT_NOT_CONTAINS("zope", s_printed);
    s_warned = 0;
    advised("executable/sub/app.spec:app");
    CLI_TEST_ASSERT_CONTAINS("requests", s_printed);
}

void test_a_script_is_the_trees_own_only_under_the_specs_folder(void)
{
    static char s_back[CLI_PATH_MAX_LEN + 16u];
    static char s_other[CLI_PATH_MAX_LEN + 16u];
    VerbaLinea line = {s_back, sizeof(s_back), 0ULL};
    mmgr_line_put(&line, s_dir);
    mmgr_line_put(&line, "\\run.py (top-level)");
    (void)mmgr_line_finish(&line);
    line = (VerbaLinea){s_other, sizeof(s_other), 0ULL};
    mmgr_line_put(&line, "/");
    for (unsigned long long at = 0ULL; at < (CLI_UNITY_LENGTH(s_dir) + 4ULL); at += 1ULL)
    {
        mmgr_line_ch(&line, 'z');
    }
    mmgr_line_put(&line, "/run.py (top-level)");
    (void)mmgr_line_finish(&line);
    cli_unity_file(s_dir, "ab.py", "import tiny\n");
    const char *const list[14] = {"short",  "/a.py (top-level)", "back", s_back,           "other", s_other,
                                  "spaced", "a b (x)",           "tiny", "ab (top-level)", "eight", "abcdefgh.x (x)",
                                  "odd",    "odd.x (x)"};
    folder_made("odd.py");
    s_modules = list;
    s_module_count = 7u;
    advised("executable/app.spec:app");
    CLI_TEST_ASSERT_NOT_CONTAINS("short", s_printed);
    CLI_TEST_ASSERT_CONTAINS("back", s_printed);
    CLI_TEST_ASSERT_NOT_CONTAINS("other", s_printed);
    CLI_TEST_ASSERT_NOT_CONTAINS("spaced", s_printed);
    CLI_TEST_ASSERT_CONTAINS("tiny", s_printed);
    CLI_TEST_ASSERT_NOT_CONTAINS("eight", s_printed);
    CLI_TEST_ASSERT_CONTAINS("odd", s_printed);
    const char *const same[2] = {"same", "/t/f.py (top-level)"};
    s_spec_folder = "/t/f.py";
    s_modules = same;
    s_module_count = 1u;
    advised("executable/app.spec:app");
    CLI_TEST_ASSERT_CONTAINS("same", s_printed);
}

void test_a_module_whose_place_is_too_long_to_name_is_not_the_trees_own(void)
{
    static char s_folder[CLI_PATH_MAX_LEN];
    static char s_deep[CLI_PATH_MAX_LEN];
    static char s_top[256];
    static char s_importer[300];
    const char *const one[2] = {"far", "m (top-level)"};
    s_modules = one;
    s_module_count = 1u;
    long_path(s_folder, CLI_PATH_MAX_LEN - 2u, 'f');
    s_spec_folder = s_folder;
    advised("executable/app.spec:app");
    long_path(s_folder, CLI_PATH_MAX_LEN - 4u, 'f');
    advised("executable/app.spec:app");
    TEST_ASSERT_EQUAL_STRING("", s_printed);
    // a real folder whose path leaves no room for its __init__.py
    VerbaLinea line = {s_deep, sizeof(s_deep), 0ULL};
    mmgr_line_put(&line, s_dir);
    while (line.at < 840ULL)
    {
        mmgr_line_put(&line, "/ddddddddddddddddddddddddddddddddddddddddddddddddd");
    }
    (void)mmgr_line_finish(&line);
    const unsigned long long top = CLI_PATH_MAX_LEN - 10ULL - line.at;
    memor.set(&(MemoriaCfg){.dst = s_top, .val = 'm', .bytes = top});
    s_top[top] = '\0';
    char made[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_deep, .relative = s_top, .joined = made);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = made));
    line = (VerbaLinea){s_importer, sizeof(s_importer), 0ULL};
    mmgr_line_put(&line, s_top);
    mmgr_line_put(&line, ".sub (top-level)");
    (void)mmgr_line_finish(&line);
    const char *const deep[2] = {"deep", s_importer};
    s_modules = deep;
    s_spec_folder = s_deep;
    advised("executable/app.spec:app");
    TEST_ASSERT_EQUAL_STRING("", s_printed);
}
