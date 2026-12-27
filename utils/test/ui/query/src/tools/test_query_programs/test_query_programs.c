// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_query_programs.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/query/src/tools/query_programs.c
//
// Every role has a name that a reader can read. A file without the ending of the system's programs is not the program
// on the PATH. The search finds no cl past the room that the call gives
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/base/system_calls/query_internal.h"
#include "includes/develop/tools/tools.c"
#include "includes/platform/platform.h"
#include "includes/program/command_line/command_line_base.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- stand-ins ----
//
// Stand-ins take the PATH, a full path, and Visual Studio's folders under C:\, with the cl files in them. Every other
// folder and file is the tree's own

// The PATH that the read gives, EMBED_NULL for the system's own, and whether the read fails. Then the full path that
// the call gives, EMBED_NULL for the tree's own, and whether it fails
static const char *s_path_given;
static int s_path_refused;
static const char *s_full_given;
static int s_full_refused;
// whether Visual Studio's folders hold their cl files, and whether they hold names past a path's room
static int s_cl_there;
static int s_long_names;

static int environment_given(const QueryNameValueCtx *args)
{
    if (s_path_refused)
    {
        return 0;
    }
    if (s_path_given == EMBED_NULL)
    {
        return query_environment_read(args);
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->value_out, .src = s_path_given, .cap = args->capacity});
    return 1;
}

static int full_given(const QueryCapacityPathCtx *args)
{
    if (s_full_refused)
    {
        return 0;
    }
    if (s_full_given == EMBED_NULL)
    {
        return query_path_full(args);
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->full, .src = s_full_given, .cap = args->capacity});
    return 1;
}

// Visual Studio's folders: each a parent, a name in it and whether that is a folder. The parents and the cl files take
// the system's separator
static char s_build_tools[QUERY_PATH_MAX_LEN];
static char s_studio[QUERY_PATH_MAX_LEN];
static char s_year[QUERY_PATH_MAX_LEN];
static char s_msvc[QUERY_PATH_MAX_LEN];
static char s_cl[3][QUERY_PATH_MAX_LEN];
static char s_long[QUERY_PATH_MAX_LEN];

// `parts`, `count` of them, joined with the system's separator into `out`
static void parts_joined(const char *const *parts, unsigned int count, char *out)
{
    VerbaLinea line = {out, QUERY_PATH_MAX_LEN, 0ULL};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (at != 0u)
        {
            mmgr_line_ch(&line, system_facts()->path_separator);
        }
        mmgr_line_put(&line, parts[at]);
    }
    (void)mmgr_line_finish(&line);
}

static void studio_written(void)
{
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = s_build_tools,
                           .src = "C:\\Program Files (x86)\\Microsoft Visual Studio\\2022\\BuildTools\\VC\\Tools\\MSVC",
                           .cap = EMBED_SIZEOF(s_build_tools)});
    (void)cellul.copy(&(CatenaFinitaCfg){
        .dst = s_studio, .src = "C:\\Program Files\\Microsoft Visual Studio", .cap = EMBED_SIZEOF(s_studio)});
    parts_joined((const char *const[]){s_studio, "2022"}, 2u, s_year);
    parts_joined((const char *const[]){s_year, "Community\\VC\\Tools\\MSVC"}, 2u, s_msvc);
    parts_joined((const char *const[]){s_build_tools, "14.40\\bin\\Hostx64\\x64\\cl.exe"}, 2u, s_cl[0]);
    parts_joined((const char *const[]){s_build_tools, "14.38\\bin\\Hostx64\\x64\\cl.exe"}, 2u, s_cl[1]);
    parts_joined((const char *const[]){s_msvc, "14.41\\bin\\Hostx64\\x64\\cl.exe"}, 2u, s_cl[2]);
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'v', .bytes = EMBED_SIZEOF(s_long) - 1u});
    s_long[EMBED_SIZEOF(s_long) - 1u] = '\0';
}

// whether `text` is `other`
static int same(const char *text, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = text, .other = other, .cap = POOL_BYTES});
}

static int folder_each_given(const QueryFolderEachCtx *args)
{
    if (!cellul.starts(&(CatenaFinitaCfg){.src = args->folder, .other = "C:\\", .cap = POOL_BYTES}))
    {
        return query_folder_each(args);
    }
    static const struct
    {
        int parent;
        const char *name;
        int is_folder;
    } s_rows[6] = {{0, "14.40", 1}, {0, "14.38", 1},     {0, "notes.txt", 0},
                   {1, "2022", 1},  {2, "Community", 1}, {3, "14.41", 1}};
    const char *const parents[4] = {s_build_tools, s_studio, s_year, s_msvc};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        if (same(args->folder, parents[s_rows[at].parent]))
        {
            args->each(&(EachNameIsFolderCfg){
                .context = args->context_bytess, .name = s_rows[at].name, .is_folder = s_rows[at].is_folder});
        }
    }
    // a name past a path's room at each depth that walks a level
    if (s_long_names && (same(args->folder, s_build_tools) || same(args->folder, s_year)))
    {
        args->each(&(EachNameIsFolderCfg){.context = args->context_bytess, .name = s_long, .is_folder = 1});
    }
    return 1;
}

static int is_file_given(const QueryPathSecondsCtx *args)
{
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        if (same(args->path, s_cl[at]))
        {
            return s_cl_there;
        }
    }
    return query_is_file(args);
}

static const QueryNameValueNs s_test_environment = {.environment_read = environment_given};
static const QueryCapacityPathNs s_test_full = {.path_full = full_given};
static const QueryFolderEachNs s_test_folders = {.folder_each = folder_each_given};
static const QueryPathSecondsNs s_test_files = {
    .remove = query_remove, .is_file = is_file_given, .is_folder = query_is_folder, .modify = query_modify};

// the source compiled here, with the test's PATH, paths and folders
#define query_name_value_internal s_test_environment
#define query_capacity_path_internal s_test_full
#define query_folder_each_internal s_test_folders
#define query_path_seconds_internal s_test_files
#include "ui/query/src/tools/query_programs.c"
#undef query_name_value_internal
#undef query_capacity_path_internal
#undef query_folder_each_internal
#undef query_path_seconds_internal

static void programs_set_up(void)
{
    s_path_given = EMBED_NULL;
    s_path_refused = 0;
    s_full_given = EMBED_NULL;
    s_full_refused = 0;
    s_cl_there = 1;
    s_long_names = 0;
    studio_written();
}

static QueryPrograms s_programs;

void setUp(void)
{
    cli_unity_begun();
    s_programs = query_on_path();
    programs_set_up();
}

void tearDown(void)
{
}

void test_every_role_has_a_readable_name(void)
{
    // the role count is a small enumerator
    for (unsigned int role = 0u; role < (unsigned int)QUERY_ROLE_COUNT; role += 1u)
    {
        const char *const name = EMBED_CALL(query_table.role_name, QueryCfg, .role = (QueryRole)role);
        TEST_ASSERT_NOT_NULL(name);
        TEST_ASSERT_NOT_EQUAL('\0', name[0]);
        CLI_TEST_ASSERT_NOT_CONTAINS("Role", name);
    }
}

// ---- query_in_folder ----

// the PATH before the test, put back after it
static char s_saved_path[QUERY_ENVIRONMENT_MAX_LEN];

void test_a_file_without_the_systems_ending_is_not_the_program(void)
{
    // Docker for Windows puts a shell script `docker` beside `docker.exe`, and Windows cannot start the script
    char folder[PATH_MAX_LEN];
    cli_unity_folder("query_programs_ending", folder);
    char ended[64];
    VerbaLinea ended_line = {ended, EMBED_SIZEOF(ended), 0ULL};
    mmgr_line_put(&ended_line, "docker");
    mmgr_line_put(&ended_line, system_facts()->program_end);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&ended_line));
    cli_unity_file(folder, "docker", "#!/usr/bin/env sh\n");
    cli_unity_file(folder, ended, "program\n");
    const int had_path = platform_environment("PATH", s_saved_path, EMBED_SIZEOF(s_saved_path)) != 0ULL;
    TEST_ASSERT_TRUE(platform_environment_set("PATH", folder));
    char path[PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int found =
        EMBED_CALL(s_programs.program, QueryEachRolePathCapacityErrMsgCfg, .context = s_programs.context,
                   .role = QUERY_ROLE_DOCKER, .path = path, .capacity = EMBED_SIZEOF(path), .err_msg = &err_msg);
    TEST_ASSERT_TRUE(platform_environment_set("PATH", had_path ? s_saved_path : ""));
    TEST_ASSERT_TRUE(found);
    const unsigned long long length = CLI_UNITY_LENGTH(path);
    const unsigned long long ended_length = CLI_UNITY_LENGTH(ended);
    TEST_ASSERT_TRUE(length > ended_length);
    TEST_ASSERT_EQUAL_CHAR(system_facts()->path_separator, path[length - ended_length - 1u]);
    TEST_ASSERT_EQUAL_STRING(ended, path + (length - ended_length));
}

// ---- query_cl_install ----

void test_a_cl_past_the_room_given_is_not_found(void)
{
    // Windows's MSVC folders give a path longer than the room. Elsewhere the search finds no cl
    char path[16];
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    path[8] = 'z';
    TEST_ASSERT_FALSE(EMBED_CALL(s_programs.program, QueryEachRolePathCapacityErrMsgCfg, .context = s_programs.context,
                                 .role = QUERY_ROLE_CL, .path = path, .capacity = 8u, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_CHAR('z', path[8]);
}

// ---- the programs on a PATH of the case ----

// the case's two folders of programs, and the PATH over them: an empty folder, then the first, then the second
static char s_first[QUERY_PATH_MAX_LEN];
static char s_second[QUERY_PATH_MAX_LEN];
static char s_run_path[3u * QUERY_PATH_MAX_LEN];
static char s_found[QUERY_PATH_MAX_LEN];
static char s_why[256];

static void path_written(void)
{
    char root[QUERY_PATH_MAX_LEN];
    cli_unity_folder("query_programs_path", root);
    parts_joined((const char *const[]){root, "first"}, 2u, s_first);
    parts_joined((const char *const[]){root, "second"}, 2u, s_second);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = s_first));
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = s_second));
    VerbaLinea line = {s_run_path, EMBED_SIZEOF(s_run_path), 0ULL};
    mmgr_line_ch(&line, system_facts()->list_separator);
    mmgr_line_ch(&line, system_facts()->list_separator);
    mmgr_line_put(&line, s_first);
    mmgr_line_ch(&line, system_facts()->list_separator);
    mmgr_line_put(&line, s_second);
    (void)mmgr_line_finish(&line);
    s_path_given = s_run_path;
}

// the program `name`, with the system's ending, written into `folder`
static void program_written(const char *folder, const char *name)
{
    char file[64];
    VerbaLinea line = {file, EMBED_SIZEOF(file), 0ULL};
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, system_facts()->program_end);
    (void)mmgr_line_finish(&line);
    cli_unity_file(folder, file, "program\n");
}

// the program of `role` found into s_found, in a room of `capacity`: whether it is, with why into s_why
static int found_of(QueryRole role, embed_word capacity)
{
    VerbaLinea err_msg = {s_why, EMBED_SIZEOF(s_why), 0ULL};
    s_found[0] = '\0';
    const int found = EMBED_CALL(s_programs.program, QueryEachRolePathCapacityErrMsgCfg, .context = s_programs.context,
                                 .role = role, .path = s_found, .capacity = capacity, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    return found;
}

// `name` with the system's ending in `folder`
static const char *in_folder(const char *folder, const char *name)
{
    static char s_path[QUERY_PATH_MAX_LEN];
    char file[64];
    VerbaLinea line = {file, EMBED_SIZEOF(file), 0ULL};
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, system_facts()->program_end);
    (void)mmgr_line_finish(&line);
    parts_joined((const char *const[]){folder, file}, 2u, s_path);
    return s_path;
}

void test_a_role_past_the_roles_has_a_name_and_no_program(void)
{
    TEST_ASSERT_EQUAL_STRING("a program", EMBED_CALL(query_table.role_name, QueryCfg, .role = (QueryRole)99));
    path_written();
    TEST_ASSERT_FALSE(found_of((QueryRole)99, EMBED_SIZEOF(s_found)));
    TEST_ASSERT_EQUAL_STRING("a program was not found on the PATH", s_why);
}

void test_each_name_of_a_role_is_looked_for_in_every_folder_before_the_next(void)
{
    path_written();
    program_written(s_first, "cc");
    program_written(s_second, "clang");
    TEST_ASSERT_TRUE(found_of(QUERY_ROLE_C, EMBED_SIZEOF(s_found)));
    TEST_ASSERT_EQUAL_STRING(in_folder(s_second, "clang"), s_found);
    program_written(s_first, "g++");
    TEST_ASSERT_TRUE(found_of(QUERY_ROLE_CXX, EMBED_SIZEOF(s_found)));
    TEST_ASSERT_EQUAL_STRING(in_folder(s_first, "g++"), s_found);
    program_written(s_second, system_facts()->python_name);
    TEST_ASSERT_TRUE(found_of(QUERY_ROLE_PYTHON, EMBED_SIZEOF(s_found)));
    TEST_ASSERT_EQUAL_STRING(in_folder(s_second, system_facts()->python_name), s_found);
    program_written(s_second, "docker");
    TEST_ASSERT_TRUE(found_of(QUERY_ROLE_DOCKER, EMBED_SIZEOF(s_found)));
    TEST_ASSERT_EQUAL_STRING(in_folder(s_second, "docker"), s_found);
}

void test_a_program_past_the_room_or_with_no_path_read_is_not_found(void)
{
    path_written();
    program_written(s_second, "clang");
    TEST_ASSERT_FALSE(found_of(QUERY_ROLE_C, 8u));
    TEST_ASSERT_FALSE(found_of(QUERY_ROLE_DOCKER, EMBED_SIZEOF(s_found)));
    TEST_ASSERT_EQUAL_STRING("docker was not found on the PATH", s_why);
    s_path_refused = 1;
    TEST_ASSERT_FALSE(found_of(QUERY_ROLE_C, EMBED_SIZEOF(s_found)));
    TEST_ASSERT_EQUAL_STRING("the C compiler was not found on the PATH", s_why);
}

void test_a_program_beside_nvcc_is_in_the_folder_of_nvccs_real_file(void)
{
    path_written();
    program_written(s_first, "nvcc");
    program_written(s_first, "nvdisasm");
    TEST_ASSERT_TRUE(found_of(QUERY_ROLE_NVDISASM, EMBED_SIZEOF(s_found)));
    TEST_ASSERT_EQUAL_STRING(in_folder(s_first, "nvdisasm"), s_found);
    TEST_ASSERT_FALSE(found_of(QUERY_ROLE_CUOBJDUMP, EMBED_SIZEOF(s_found)));
    TEST_ASSERT_EQUAL_STRING("cuobjdump was not found on the PATH", s_why);
}

void test_nothing_is_beside_an_nvcc_not_found_or_with_no_folder(void)
{
    path_written();
    TEST_ASSERT_FALSE(found_of(QUERY_ROLE_NVDISASM, EMBED_SIZEOF(s_found)));
    program_written(s_first, "nvcc");
    program_written(s_first, "nvdisasm");
    s_full_refused = 1;
    TEST_ASSERT_FALSE(found_of(QUERY_ROLE_NVDISASM, EMBED_SIZEOF(s_found)));
    s_full_refused = 0;
    // a full path with no folder, and one in the top folder alone
    s_full_given = "nvcc";
    TEST_ASSERT_FALSE(found_of(QUERY_ROLE_NVDISASM, EMBED_SIZEOF(s_found)));
    static char s_top[4] = {'?', 'n', 'v', '\0'};
    s_top[0] = system_facts()->path_separator;
    s_full_given = s_top;
    TEST_ASSERT_FALSE(found_of(QUERY_ROLE_NVDISASM, EMBED_SIZEOF(s_found)));
}

void test_cl_off_the_path_is_the_newest_under_visual_studios_folders(void)
{
    path_written();
    TEST_ASSERT_TRUE(found_of(QUERY_ROLE_CL, EMBED_SIZEOF(s_found)));
    // of the three, the path that sorts last
    TEST_ASSERT_EQUAL_STRING(s_cl[2], s_found);
    s_long_names = 1;
    TEST_ASSERT_TRUE(found_of(QUERY_ROLE_CL, EMBED_SIZEOF(s_found)));
    TEST_ASSERT_EQUAL_STRING(s_cl[2], s_found);
}

void test_cl_on_the_path_is_found_first_and_none_where_neither_has_one(void)
{
    path_written();
    program_written(s_first, "cl");
    TEST_ASSERT_TRUE(found_of(QUERY_ROLE_CL, EMBED_SIZEOF(s_found)));
    TEST_ASSERT_EQUAL_STRING(in_folder(s_first, "cl"), s_found);
    path_written();
    s_cl_there = 0;
    TEST_ASSERT_FALSE(found_of(QUERY_ROLE_CL, EMBED_SIZEOF(s_found)));
    TEST_ASSERT_EQUAL_STRING("cl was not found on the PATH", s_why);
}
