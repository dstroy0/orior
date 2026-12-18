// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_compile_db_program.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/builds/compile_db_program.c
#include "ui/cli/src/builds/compile_db_internal.h"
#include "includes/json_tree/json_tree.h"
#include "includes/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the temporary cells of the compile owner that the test's guard grants before it refuses one, ~0u for all
static unsigned int s_grants;

// the guard of the pool and the facts of the system as the tree gives them, read before the test's take their names
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

static const CliSystemFacts *facts_given(void)
{
    return &g_cli_system_facts;
}

// The test's guard: the pool's, which refuses a temporary cell of the compile owner once s_grants runs out
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
// the test's facts of the system, whose case folding a case sets
static CliSystemFacts s_test_facts;

static void *temporary_counted(size_t size, const CellOwner *owner)
{
    if ((owner == g_cli_compile_owner) && (s_grants != ~0u))
    {
        if (s_grants == 0u)
        {
            return NULL;
        }
        s_grants -= 1u;
    }
    return pool_guard()->temporary_buf_alloc(size, owner);
}

// Whether the test's stamp of a file refuses it, and whether its parent of a folder refuses it. Also the parent it
// gives in place of the real one, NULL for the real one
static int s_stamp_refused;
// whether the test's next stamp fills the pool, so that the pool refuses the read of the file it stamps
static int s_stamp_fills;
static int s_parent_refused;
static const char *s_parent;

// a file's stamp as the tree reads it, refused where the case asks, the pool filled after it where it asks that
static int stamp_given(const CliCompileDbPathStampedCtx *args)
{
    const int stamped = !s_stamp_refused && cli_compile_db_path_stamped_internal.compile_stamp(args);
    if (s_stamp_fills)
    {
        s_stamp_fills = 0;
        cli_unity_pool_filled(g_cli_text_owner);
    }
    return stamped;
}

// a folder's parent as the tree finds it, refused or given in its place where the case asks
static int parent_given(const CliPathOutTypeCtx *args)
{
    if (s_parent != NULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->out, .src = s_parent, .bytes = CLI_UNITY_LENGTH(s_parent) + 1u});
        return 1;
    }
    return !s_parent_refused && cli_path_out_type_internal.path_parent(args);
}

static const CliCompileDbPathStampedNs s_test_stamped = {.compile_stamp = stamp_given};
static const CliPathOutTypeNs s_test_parent = {.path_parent = parent_given};

// the source compiled here, with the test's guard, facts of the system, stamps and parents
#define g_platform_guard s_test_guard
#define g_cli_system_facts s_test_facts
#define cli_compile_db_path_stamped_internal s_test_stamped
#define cli_path_out_type_internal s_test_parent
#include "ui/cli/src/builds/compile_db_program.c"
#undef g_platform_guard
#undef g_cli_system_facts
#undef cli_compile_db_path_stamped_internal
#undef cli_path_out_type_internal

// the folder of a case's tree, the source the case looks for, and the program the search finds
static char s_dir[CLI_PATH_MAX_LEN];
static char s_main[CLI_PATH_MAX_LEN];
static CliProgram s_program;

// the full path of `name` in `folder` into `path`
static void path_in(const char *folder, const char *name, char *path)
{
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = folder, .relative = name, .joined = path);
}

// the file `name` in `folder`, written from `text` with each `@` in it the next of `values` in JSON's quotes
static void filled(const char *folder, const char *name, const char *text, const char *const *values)
{
    static char s_text[1u << 14u];
    VerbaLinea line = {s_text, sizeof(s_text), 0ULL};
    unsigned int value = 0u;
    for (const char *at = text; at[0] != '\0'; at += 1)
    {
        if (at[0] == '@')
        {
            EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &line,
                       .text = values[value], .length = CLI_UNITY_LENGTH(values[value]));
            value += 1u;
        }
        else
        {
            mmgr_line_ch(&line, at[0]);
        }
    }
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&line));
    cli_unity_file(folder, name, s_text);
}

// the folder `name` under `top` of the case's tree made, and its full path into `path`
static void folder_made(const char *top, const char *name, char *path)
{
    char under[CLI_PATH_MAX_LEN];
    path_in(s_dir, top, under);
    path_in(under, name, path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path));
}

// the CMake build `name` of the case's tree made, its path into `build` and its reply folder's into `reply`
static void cmake_made(const char *name, char *build, char *reply)
{
    folder_made("build/cmake", name, build);
    path_in(build, ".cmake/api/v1/reply", reply);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = reply));
}

// the Meson build `name` of the case's tree made, its path into `build` and its folder of facts' into `info`
static void meson_made(const char *name, char *build, char *info)
{
    folder_made("build/meson", name, build);
    path_in(build, "meson-info", info);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = info));
}

// the program that makes the case's source looked for in its tree: 1, or 0 where the search finds none
static int searched(void)
{
    return cli_compile_db_program_get(&(CliCompileDbRootFileCfg){.root = s_dir, .file = s_main, .program = &s_program});
}

#define TEST_INDEX                                                                                                     \
    "{\"reply\": {\"codemodel-v2\": {\"jsonFile\": \"cm.json\"}, \"toolchains-v1\": {\"jsonFile\": \"tc.json\"}}}"

void setUp(void)
{
    cli_unity_begun();
    s_grants = ~0u;
    s_stamp_refused = 0;
    s_stamp_fills = 0;
    s_parent_refused = 0;
    s_parent = NULL;
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_counted;
    s_test_facts = *facts_given();
    memor.set(&(MemoriaCfg){.dst = &s_program, .val = 0, .bytes = sizeof(s_program)});
    cli_unity_folder("compile_db_program", s_dir);
    path_in(s_dir, "src/main.c", s_main);
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

void test_a_cmake_target_that_makes_the_source_gives_its_program_of_the_folders_configuration(void)
{
    char build[CLI_PATH_MAX_LEN];
    char reply[CLI_PATH_MAX_LEN];
    char program[CLI_PATH_MAX_LEN];
    cmake_made("debug", build, reply);
    cli_unity_file(reply, "index-1.json", TEST_INDEX);
    filled(
        reply, "cm.json",
        "{\"paths\": {\"source\": @, \"build\": @}, \"configurations\": [{\"name\": \"Release\", \"targets\": []}, "
        "{\"name\": 7}, {\"name\": \"Debug\", \"targets\": [{\"jsonFile\": \"lib.json\"}, {\"jsonFile\": "
        "\"missing.json\"}, {\"name\": \"nofile\"}, {\"jsonFile\": \"other.json\"}, {\"jsonFile\": \"probe.json\"}]}]}",
        (const char *const[]){s_dir, build});
    cli_unity_file(reply, "lib.json", "{\"type\": \"STATIC_LIBRARY\"}");
    cli_unity_file(reply, "other.json",
                   "{\"name\": \"other\", \"type\": \"EXECUTABLE\", \"sources\": [{\"path\": \"src/other.c\"}], "
                   "\"artifacts\": [{\"path\": \"bin/other\"}]}");
    cli_unity_file(reply, "probe.json",
                   "{\"name\": \"probe\", \"type\": \"EXECUTABLE\", \"sources\": [{\"path\": 7}, {\"path\": "
                   "\"src/other.c\"}, {\"path\": \"src/main.c\", \"compileGroupIndex\": 0}], \"compileGroups\": "
                   "[{\"language\": \"C\"}], \"artifacts\": [{\"path\": 5}, {\"path\": \"bin/probe.pdb\"}, {\"path\": "
                   "\"bin/probe.lib\"}, {\"path\": \"bin/probe\"}]}");
    cli_unity_file(reply, "tc.json",
                   "{\"toolchains\": [{\"language\": 7}, {\"language\": \"CXX\", \"compiler\": {\"id\": \"MSVC\"}}, "
                   "{\"language\": \"C\", \"compiler\": {\"id\": \"GNU\"}}]}");
    TEST_ASSERT_TRUE(searched());
    path_in(build, "bin/probe", program);
    TEST_ASSERT_EQUAL_STRING("cmake", s_program.tool);
    TEST_ASSERT_EQUAL_STRING(build, s_program.build);
    TEST_ASSERT_EQUAL_STRING("probe", s_program.target);
    TEST_ASSERT_EQUAL_STRING("Debug", s_program.config);
    TEST_ASSERT_EQUAL_STRING(program, s_program.program);
    TEST_ASSERT_EQUAL_STRING("GNU", s_program.compiler);
}

void test_a_cmake_target_with_no_name_group_or_toolchains_gives_its_program_as_it_can(void)
{
    char build[CLI_PATH_MAX_LEN];
    char reply[CLI_PATH_MAX_LEN];
    char program[CLI_PATH_MAX_LEN];
    cmake_made("Build", build, reply);
    path_in(s_dir, "out/p", program);
    cli_unity_file(reply, "index-1.json", "{\"reply\": {\"codemodel-v2\": {\"jsonFile\": \"cm.json\"}}}");
    filled(reply, "cm.json",
           "{\"paths\": {\"source\": @, \"build\": @}, \"configurations\": [{\"name\": 7, \"targets\": [{\"jsonFile\": "
           "\"none.json\"}, {\"jsonFile\": \"short.json\"}, {\"jsonFile\": \"whole.json\"}]}]}",
           (const char *const[]){s_dir, build});
    cli_unity_file(reply, "none.json",
                   "{\"type\": \"EXECUTABLE\", \"sources\": [{\"path\": \"src/main.c\"}], \"artifacts\": [{\"path\": "
                   "\"p.pdb\"}]}");
    cli_unity_file(reply, "short.json",
                   "{\"type\": \"EXECUTABLE\", \"sources\": [{\"path\": \"src/main.c\", \"compileGroupIndex\": 3}], "
                   "\"compileGroups\": [], \"artifacts\": [{\"path\": \"x\"}]}");
    filled(reply, "whole.json",
           "{\"type\": \"EXECUTABLE\", \"sources\": [{\"path\": @}], \"artifacts\": [{\"path\": @}]}",
           (const char *const[]){s_main, program});
    TEST_ASSERT_TRUE(searched());
    TEST_ASSERT_EQUAL_STRING(program, s_program.program);
    TEST_ASSERT_EQUAL_STRING("", s_program.target);
    TEST_ASSERT_EQUAL_STRING("", s_program.config);
    TEST_ASSERT_EQUAL_STRING("", s_program.compiler);
}

void test_a_cmake_build_named_with_no_folder_gives_its_program_under_that_name(void)
{
    char build[CLI_PATH_MAX_LEN];
    char reply[CLI_PATH_MAX_LEN];
    char program[CLI_PATH_MAX_LEN];
    cmake_made("g", build, reply);
    cli_unity_file(reply, "index-1.json", TEST_INDEX);
    filled(reply, "cm.json",
           "{\"paths\": {\"source\": @, \"build\": \"debug\"}, \"configurations\": [{\"name\": \"Debug\", \"targets\": "
           "[{\"jsonFile\": \"t.json\"}]}]}",
           (const char *const[]){s_dir});
    cli_unity_file(reply, "t.json",
                   "{\"name\": \"t\", \"type\": \"EXECUTABLE\", \"sources\": [{\"path\": \"src/main.c\"}], "
                   "\"artifacts\": [{\"path\": \"t\"}]}");
    TEST_ASSERT_TRUE(searched());
    path_in("debug", "t", program);
    TEST_ASSERT_EQUAL_STRING(program, s_program.program);
    TEST_ASSERT_EQUAL_STRING("Debug", s_program.config);
}

void test_a_cmake_reply_with_no_index_model_or_paths_gives_no_program(void)
{
    char build[CLI_PATH_MAX_LEN];
    char reply[CLI_PATH_MAX_LEN];
    cmake_made("a", build, reply);
    cmake_made("b", build, reply);
    cli_unity_file(reply, "index-1.json", "{");
    cmake_made("c", build, reply);
    cli_unity_file(reply, "index-1.json", "{\"reply\": {}}");
    cmake_made("d", build, reply);
    cli_unity_file(reply, "index-1.json", TEST_INDEX);
    cli_unity_file(reply, "cm.json", "{\"paths\": {\"build\": \"x\"}}");
    cmake_made("e", build, reply);
    cli_unity_file(reply, "index-1.json", TEST_INDEX);
    cli_unity_file(reply, "cm.json", "{\"paths\": {\"source\": \"x\"}}");
    TEST_ASSERT_FALSE(searched());
}

void test_a_meson_executable_that_makes_the_source_gives_its_program_and_compilers_type(void)
{
    char build[CLI_PATH_MAX_LEN];
    char info[CLI_PATH_MAX_LEN];
    char app[CLI_PATH_MAX_LEN];
    char other[CLI_PATH_MAX_LEN];
    meson_made("debug", build, info);
    path_in(build, "app", app);
    filled(info, "intro-targets.json",
           "[{\"type\": \"shared_library\"}, {\"type\": \"executable\", \"name\": \"none\", \"filename\": [\"x\"], "
           "\"target_sources\": [{\"sources\": [\"src/other.c\"]}]}, {\"type\": \"executable\", \"name\": \"nofile\", "
           "\"filename\": [7], \"target_sources\": [{\"sources\": [7, @]}]}, {\"type\": \"executable\", \"name\": "
           "\"app\", \"filename\": [@], \"target_sources\": [{\"compiler\": [\"/usr/bin/clang-18\"], \"sources\": "
           "[@]}]}]",
           (const char *const[]){s_main, app, s_main});
    meson_made("release", build, info);
    path_in(build, "r", other);
    filled(info, "intro-targets.json",
           "[{\"type\": \"executable\", \"filename\": [@], \"target_sources\": [{\"sources\": [@]}]}]",
           (const char *const[]){other, s_main});
    meson_made("none", build, info);
    meson_made("bad", build, info);
    cli_unity_file(info, "intro-targets.json", "[");
    TEST_ASSERT_TRUE(searched());
    TEST_ASSERT_EQUAL_STRING("meson", s_program.tool);
    TEST_ASSERT_EQUAL_STRING("app", s_program.target);
    TEST_ASSERT_EQUAL_STRING("debug", s_program.config);
    TEST_ASSERT_EQUAL_STRING(app, s_program.program);
    TEST_ASSERT_EQUAL_STRING("Clang", s_program.compiler);
}

void test_a_build_whose_stamp_or_folder_the_tree_refuses_gives_no_program(void)
{
    char build[CLI_PATH_MAX_LEN];
    char reply[CLI_PATH_MAX_LEN];
    char info[CLI_PATH_MAX_LEN];
    cmake_made("debug", build, reply);
    cli_unity_file(reply, "index-1.json", TEST_INDEX);
    meson_made("debug", build, info);
    filled(info, "intro-targets.json",
           "[{\"type\": \"executable\", \"filename\": [\"a\"], \"target_sources\": [{\"sources\": [@]}]}]",
           (const char *const[]){s_main});
    s_stamp_refused = 1;
    TEST_ASSERT_FALSE(searched());
    s_stamp_refused = 0;
    s_parent_refused = 1;
    TEST_ASSERT_FALSE(searched());
}

void test_a_cmake_index_whose_cell_the_pool_refuses_gives_no_program(void)
{
    char build[CLI_PATH_MAX_LEN];
    char reply[CLI_PATH_MAX_LEN];
    cmake_made("debug", build, reply);
    cli_unity_file(reply, "index-1.json", TEST_INDEX);
    s_stamp_fills = 1;
    TEST_ASSERT_FALSE(searched());
}

void test_a_meson_list_of_targets_whose_cell_the_pool_refuses_gives_no_program(void)
{
    char build[CLI_PATH_MAX_LEN];
    char info[CLI_PATH_MAX_LEN];
    meson_made("debug", build, info);
    filled(info, "intro-targets.json",
           "[{\"type\": \"executable\", \"filename\": [\"a\"], \"target_sources\": [{\"sources\": [@]}]}]",
           (const char *const[]){s_main});
    s_stamp_fills = 1;
    TEST_ASSERT_FALSE(searched());
}

void test_a_meson_build_whose_folder_has_no_parent_is_its_own_configuration(void)
{
    char build[CLI_PATH_MAX_LEN];
    char info[CLI_PATH_MAX_LEN];
    meson_made("debug", build, info);
    filled(info, "intro-targets.json",
           "[{\"type\": \"executable\", \"filename\": [\"a\"], \"target_sources\": [{\"sources\": [@]}]}]",
           (const char *const[]){s_main});
    s_parent = "plain";
    TEST_ASSERT_TRUE(searched());
    TEST_ASSERT_EQUAL_STRING("plain", s_program.build);
    TEST_ASSERT_EQUAL_STRING("plain", s_program.config);
}

void test_a_meson_compilers_type_is_named_by_its_stem(void)
{
    TEST_ASSERT_EQUAL_STRING(
        "MSVC", EMBED_CALL(cli_meson_compiler_type, CompileDbProgramCtx, .compiler_read = "C:\\VS\\bin\\CL.exe"));
    TEST_ASSERT_EQUAL_STRING("Clang",
                             EMBED_CALL(cli_meson_compiler_type, CompileDbProgramCtx, .compiler_read = "clang"));
    TEST_ASSERT_EQUAL_STRING("GNU", EMBED_CALL(cli_meson_compiler_type, CompileDbProgramCtx, .compiler_read = "gcc"));
    TEST_ASSERT_EQUAL_STRING("GNU", EMBED_CALL(cli_meson_compiler_type, CompileDbProgramCtx, .compiler_read = ""));
    TEST_ASSERT_EQUAL_STRING("GNU", EMBED_CALL(cli_meson_compiler_type, CompileDbProgramCtx, .compiler_read = ".cl"));
}

void test_a_program_with_debugging_information_or_built_later_ranks_higher(void)
{
    static CliProgramSearch s_search;
    CliProgram program;
    memor.set(&(MemoriaCfg){.dst = &s_search, .val = 0, .bytes = sizeof(s_search)});
    memor.cpy(&(MemoriaCfg){.dst = program.target, .src = "first", .bytes = 6u});
    EMBED_CALL(cli_program_append, CompileDbProgramCtx, .search = &s_search, .debugging = 1, .time = 5ULL,
               .program = &program);
    memor.cpy(&(MemoriaCfg){.dst = program.target, .src = "plain", .bytes = 6u});
    EMBED_CALL(cli_program_append, CompileDbProgramCtx, .search = &s_search, .debugging = 0, .time = 9ULL,
               .program = &program);
    memor.cpy(&(MemoriaCfg){.dst = program.target, .src = "older", .bytes = 6u});
    EMBED_CALL(cli_program_append, CompileDbProgramCtx, .search = &s_search, .debugging = 1, .time = 4ULL,
               .program = &program);
    TEST_ASSERT_EQUAL_STRING("first", s_search.best.target);
    memor.cpy(&(MemoriaCfg){.dst = program.target, .src = "later", .bytes = 6u});
    EMBED_CALL(cli_program_append, CompileDbProgramCtx, .search = &s_search, .debugging = 1, .time = 5ULL,
               .program = &program);
    TEST_ASSERT_EQUAL_STRING("later", s_search.best.target);
}

void test_a_path_on_a_system_that_folds_case_is_compared_in_lower_case(void)
{
    char out[CLI_PATH_MAX_LEN];
    s_test_facts.case_folded = 1;
    EMBED_CALL(cli_same, CompileDbProgramCtx, .path = "C:\\Src\\Main.C", .out = out);
    TEST_ASSERT_EQUAL_STRING("c:/src/main.c", out);
    s_test_facts.case_folded = 0;
    EMBED_CALL(cli_same, CompileDbProgramCtx, .path = "C:\\Src\\Main.C", .out = out);
    TEST_ASSERT_EQUAL_STRING("C:/Src/Main.C", out);
}

void test_a_search_whose_cells_the_pool_refuses_gives_no_program(void)
{
    cli_unity_pool_filled(g_cli_compile_owner);
    TEST_ASSERT_FALSE(searched());
    cli_unity_pool_emptied();
    s_grants = 1u;
    TEST_ASSERT_FALSE(searched());
}

void test_a_configuration_is_one_of_two_in_either_case_and_one_past_a_names_room_is_neither(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_one_get, CompileDbProgramCtx, .text = "Debug", .one = "debug", .other = "x"));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_one_get, CompileDbProgramCtx, .text = "RelWithDebInfo", .one = "debug",
                                .other = "relwithdebinfo"));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_one_get, CompileDbProgramCtx, .text = "Release", .one = "debug", .other = "x"));
    static char s_long[CLI_NAME_MAX_LEN + 1u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'd', .bytes = CLI_NAME_MAX_LEN});
    TEST_ASSERT_FALSE(EMBED_CALL(cli_one_get, CompileDbProgramCtx, .text = s_long, .one = "debug", .other = "x"));
    // the call reads a name one byte shorter, and it is neither
    s_long[CLI_NAME_MAX_LEN - 1u] = '\0';
    TEST_ASSERT_FALSE(EMBED_CALL(cli_one_get, CompileDbProgramCtx, .text = s_long, .one = "debug", .other = "x"));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_one_get, CompileDbProgramCtx, .text = s_long, .one = "debug", .other = s_long));
}
