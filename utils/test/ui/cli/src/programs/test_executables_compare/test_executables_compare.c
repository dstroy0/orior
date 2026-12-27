// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_executables_compare.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/programs/executables_compare.c
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/base/pool/pool.h"
#include "includes/develop/executables/executables_internal.h"
#include "includes/develop/toolchains/toolchains.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "ui/cli/src/code/git.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// What the test's calls give: the tree's commit, whether its tree is clean and whether git answers. Also the folder
// that the job names, and where dotnet is, EMBED_NULL for nowhere
static const char *s_commit;
static int s_clean;
static int s_git_answers;
static const char *s_folder;
static const char *s_dotnet;

static int head_given(const CliGitRootCommitCfg *args)
{
    const unsigned long long length = CLI_UNITY_LENGTH(s_commit);
    const unsigned long long copied = (length < NAME_MAX_LEN) ? length : NAME_MAX_LEN - 1ULL;
    memor.cpy(&(MemoriaCfg){.dst = args->commit, .src = s_commit, .bytes = copied});
    args->commit[copied] = '\0';
    *args->clean = s_clean;
    return s_git_answers;
}

static const char *first_given(const ExecutablesKeyCtx *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->key, .other = "folder", .cap = POOL_BYTES}) ? s_folder
                                                                                                 : args->fallback;
}

static int dotnet_given(const ExecutablesToolCfg *args)
{
    if (s_dotnet == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, "no dotnet");
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->path, .src = s_dotnet, .bytes = CLI_UNITY_LENGTH(s_dotnet) + 1u});
    return 1;
}

static const CliGitRootCommitNs s_test_git = {.head = head_given};
static const ExecutablesKeyNs s_test_key = {.first = first_given};
static const ExecutablesToolNs s_test_tool = {.program = dotnet_given};

// the source compiled here, with the test's git, values of the job and dotnet
#define cli_git_root_commit s_test_git
#define executables_key_internal s_test_key
#define executables_tool s_test_tool
#include "ui/cli/src/programs/executables_compare.c"
#undef cli_git_root_commit
#undef executables_key_internal
#undef executables_tool

// what the comparison printed, and the folder of a case's tree
static char s_printed[4096];
static VerbaLinea s_print = {s_printed, EMBED_SIZEOF(s_printed), 0ULL};
static char s_dir[PATH_MAX_LEN];
// the command a case makes, and the line shown for it
static Command s_command;
static char s_shown[4096];
static VerbaLinea s_show = {s_shown, EMBED_SIZEOF(s_shown), 0ULL};

static void line_printed(const EachLineSizeCfg *args)
{
    VerbaLinea *const out = args->context;
    mmgr_line_ch(out, '|');
    mmgr_line_put_n(out, args->line, args->size);
}

// the full path of `name` in the case's tree into `path`
static void path_of(const char *name, char *path)
{
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_dir, .relative = name, .joined = path);
}

// the folder `name` of the case's tree made
static void folder_made(const char *name)
{
    char path[PATH_MAX_LEN];
    path_of(name, path);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path);
}

// `size` bytes written to the file `name` of the case's tree
static void bytes_written(const char *name, const unsigned char *bytes, unsigned long long size)
{
    char path[PATH_MAX_LEN];
    path_of(name, path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = bytes, .size = size));
}

// the build of the program `file` of the job `id` compared, what it printed in s_printed
static void compared(const char *id, const char *file)
{
    s_print.at = 0ULL;
    executables_compare_build(
        &(ExecutablesCfg){.root = s_dir, .id = id, .sink = {.print = line_printed, .context = &s_print}, .file = file});
    (void)mmgr_line_finish(&s_print);
}

// the folder of the last build of the job, under the commit
#define TEST_KEPT "build/orior/builds/executable_Cargo.toml_app/0123456789abcdef"

// the folders of the last build made
static void kept_folders_made(void)
{
    folder_made("build");
    folder_made("build/orior");
    folder_made("build/orior/builds");
    folder_made("build/orior/builds/executable_Cargo.toml_app");
    folder_made(TEST_KEPT);
}

// the run command of the program `file`, on the system's PATH where `system`
static void command_made(const char *file, int system)
{
    s_show.at = 0ULL;
    executables_run_command(&(ExecutablesValuesCfg){.values = EMBED_NULL,
                                                    .root = s_dir,
                                                    .file = file,
                                                    .system = system,
                                                    .command = &s_command,
                                                    .displayed_verba_linea_pointer = &s_show});
    (void)mmgr_line_finish(&s_show);
}

// the value of the setting `name` of the command, EMBED_NULL where it has none
static const char *setting_of(const char *name)
{
    for (unsigned int at = 0u; at < s_command.settings; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = s_command.setting[at].name, .other = name, .cap = POOL_BYTES}))
        {
            return s_command.setting[at].value;
        }
    }
    return EMBED_NULL;
}

void setUp(void)
{
    cli_unity_begun();
    s_commit = "0123456789abcdef";
    s_clean = 1;
    s_git_answers = 1;
    s_folder = "";
    s_dotnet = "/usr/share/dotnet/dotnet";
    s_printed[0] = '\0';
    s_shown[0] = '\0';
    memor.set(&(MemoriaCfg){.dst = &s_command, .val = 0, .bytes = EMBED_SIZEOF(s_command)});
    cli_unity_folder("executables_compare", s_dir);
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

void test_a_build_of_a_tree_that_is_not_clean_or_not_in_git_compares_nothing(void)
{
    char file[PATH_MAX_LEN];
    cli_unity_file(s_dir, "app", "program");
    path_of("app", file);
    s_clean = 0;
    compared("executable/Cargo.toml:app", file);
    s_clean = 1;
    s_git_answers = 0;
    compared("executable/Cargo.toml:app", file);
    TEST_ASSERT_EQUAL_STRING("", s_printed);
}

void test_a_job_whose_id_passes_the_room_of_a_path_compares_nothing(void)
{
    static char s_id[PATH_MAX_LEN + 200u];
    VerbaLinea line = {s_id, EMBED_SIZEOF(s_id), 0ULL};
    mmgr_line_put(&line, "executable/");
    for (unsigned int at = 0u; at < (PATH_MAX_LEN + 150u); at += 1u)
    {
        mmgr_line_ch(&line, 's');
    }
    mmgr_line_put(&line, ":app");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    char file[PATH_MAX_LEN];
    cli_unity_file(s_dir, "app", "program");
    path_of("app", file);
    compared(s_id, file);
    TEST_ASSERT_EQUAL_STRING("", s_printed);
}

void test_the_first_build_of_a_commit_is_kept_for_the_next(void)
{
    char file[PATH_MAX_LEN];
    char kept[PATH_MAX_LEN];
    char read[64];
    cli_unity_file(s_dir, "app", "program");
    path_of("app", file);
    compared("executable/Cargo.toml:app", file);
    TEST_ASSERT_EQUAL_STRING("", s_printed);
    path_of(TEST_KEPT "/app", kept);
    const unsigned long long size = qry_member_file_read(kept, (unsigned char *)read, EMBED_SIZEOF(read) - 1u);
    read[size] = '\0';
    TEST_ASSERT_EQUAL_STRING("program", read);
}

void test_a_build_the_same_as_the_last_says_so(void)
{
    char file[PATH_MAX_LEN];
    kept_folders_made();
    cli_unity_file(s_dir, TEST_KEPT "/app", "program");
    folder_made("out");
    cli_unity_file(s_dir, "out/app", "program");
    path_of("out/app", file);
    compared("executable/Cargo.toml:app", file);
    CLI_TEST_ASSERT_CONTAINS("app", s_printed);
    CLI_TEST_ASSERT_CONTAINS("0123456789", s_printed);
    CLI_TEST_ASSERT_NOT_CONTAINS("0123456789a", s_printed);
}

void test_a_build_that_differs_names_its_first_ranges_and_the_bytes(void)
{
    char file[PATH_MAX_LEN];
    kept_folders_made();
    cli_unity_file(s_dir, TEST_KEPT "/app", "aaaaaaaaaaaa");
    cli_unity_file(s_dir, "app", "aXaXaXaXaaaaaaa");
    path_of("app", file);
    compared("executable/Cargo.toml:app", file);
    CLI_TEST_ASSERT_CONTAINS("0x1\xE2\x80\x93"
                             "0x2, 0x3\xE2\x80\x93"
                             "0x4, 0x5\xE2\x80\x93"
                             "0x6",
                             s_printed);
    CLI_TEST_ASSERT_NOT_CONTAINS("0x7", s_printed);
    CLI_TEST_ASSERT_CONTAINS("7", s_printed);
}

void test_a_build_that_ends_in_a_difference_or_runs_shorter_names_that_range(void)
{
    char file[PATH_MAX_LEN];
    kept_folders_made();
    cli_unity_file(s_dir, TEST_KEPT "/app", "aaaaaa");
    cli_unity_file(s_dir, "app", "aaaX");
    path_of("app", file);
    compared("executable/Cargo.toml:app", file);
    CLI_TEST_ASSERT_CONTAINS("0x3\xE2\x80\x93"
                             "0x4, 0x4\xE2\x80\x93"
                             "0x6",
                             s_printed);
}

void test_a_windows_program_whose_time_stamp_changed_names_the_field_and_the_linkers_flag(void)
{
    static unsigned char s_old[0x100];
    static unsigned char s_now[0x100];
    char file[PATH_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = s_old, .val = 0, .bytes = EMBED_SIZEOF(s_old)});
    s_old[0] = 'M';
    s_old[1] = 'Z';
    s_old[0x3c] = 0x80u;
    memor.cpy(&(MemoriaCfg){.dst = s_old + 0x80, .src = "RxyzRich", .bytes = 8u});
    memor.cpy(&(MemoriaCfg){.dst = s_now, .src = s_old, .bytes = EMBED_SIZEOF(s_now)});
    s_now[0x89] = 0x55u;
    kept_folders_made();
    bytes_written(TEST_KEPT "/app.exe", s_old, EMBED_SIZEOF(s_old));
    bytes_written("app.exe", s_now, EMBED_SIZEOF(s_now));
    path_of("app.exe", file);
    compared("executable/Cargo.toml:app", file);
    CLI_TEST_ASSERT_CONTAINS(command_line_message("executables-compare.header-timestamp"), s_printed);
    CLI_TEST_ASSERT_CONTAINS(command_line_message("executables-compare.msvc-brepro-hint"), s_printed);
}

void test_a_windows_program_with_no_rich_header_or_a_change_past_its_stamp_gets_no_hint(void)
{
    static unsigned char s_old[0x100];
    static unsigned char s_now[0x100];
    char file[PATH_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = s_old, .val = 0, .bytes = EMBED_SIZEOF(s_old)});
    s_old[0] = 'M';
    s_old[1] = 'Z';
    s_old[0x3c] = 0x80u;
    s_old[0x86] = 'R';
    memor.cpy(&(MemoriaCfg){.dst = s_now, .src = s_old, .bytes = EMBED_SIZEOF(s_now)});
    s_now[0x89] = 0x55u;
    s_now[0xf0] = 0x55u;
    kept_folders_made();
    bytes_written(TEST_KEPT "/app.exe", s_old, EMBED_SIZEOF(s_old));
    bytes_written("app.exe", s_now, EMBED_SIZEOF(s_now));
    path_of("app.exe", file);
    compared("executable/Cargo.toml:app", file);
    CLI_TEST_ASSERT_CONTAINS(command_line_message("executables-compare.header-timestamp"), s_printed);
    CLI_TEST_ASSERT_NOT_CONTAINS(command_line_message("executables-compare.msvc-brepro-hint"), s_printed);
    s_old[0x3c] = 0xf8u;
    memor.cpy(&(MemoriaCfg){.dst = s_now, .src = s_old, .bytes = EMBED_SIZEOF(s_now)});
    memor.cpy(&(MemoriaCfg){.dst = s_old + 0xfd, .src = "Ric", .bytes = 3u});
    memor.cpy(&(MemoriaCfg){.dst = s_now + 0xfd, .src = "Rid", .bytes = 3u});
    bytes_written(TEST_KEPT "/app.exe", s_old, EMBED_SIZEOF(s_old));
    bytes_written("app.exe", s_now, EMBED_SIZEOF(s_now));
    compared("executable/Cargo.toml:app", file);
    CLI_TEST_ASSERT_NOT_CONTAINS(command_line_message("executables-compare.msvc-brepro-hint"), s_printed);
}

void test_a_program_named_with_a_backslash_or_alone_is_kept_by_its_name(void)
{
    char file[PATH_MAX_LEN];
    cli_unity_file(s_dir, "app", "program");
    path_of("app", file);
    file[CLI_UNITY_LENGTH(file) - 4u] = '\\';
    compared("executable/Cargo.toml:app", file);
    compared("executable/Cargo.toml:app", "no_such_program");
    TEST_ASSERT_EQUAL_STRING("", s_printed);
}

// the id of a job `length` bytes long, all of the letter i
static const char *id_of(unsigned long long length)
{
    static char s_id[PATH_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = s_id, .val = 'i', .bytes = length});
    s_id[length] = '\0';
    return s_id;
}

void test_a_build_whose_kept_folder_cannot_be_named_or_made_keeps_nothing(void)
{
    static char s_name[400];
    char file[PATH_MAX_LEN];
    cli_unity_file(s_dir, "app", "program");
    path_of("app", file);
    const unsigned long long folder = CLI_UNITY_LENGTH(s_dir) + 20ULL;
    compared(id_of(PATH_MAX_LEN - 10u), file);
    s_commit = "cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc"
               "cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc";
    compared(id_of(PATH_MAX_LEN - folder - 100ULL), file);
    memor.set(&(MemoriaCfg){.dst = s_name, .val = 'n', .bytes = EMBED_SIZEOF(s_name) - 1u});
    s_name[0] = '/';
    s_name[EMBED_SIZEOF(s_name) - 1u] = '\0';
    compared(id_of(PATH_MAX_LEN - folder - 300ULL), s_name);
    s_commit = "0123456789abcdef";
    cli_unity_file(s_dir, "build", "a file in the place of the folder");
    compared("executable/Cargo.toml:app", file);
    TEST_ASSERT_EQUAL_STRING("", s_printed);
}

void test_a_run_takes_the_trees_env_in_order(void)
{
    char file[PATH_MAX_LEN];
    cli_unity_file(s_dir, ".env",
                   "# comment\n\nexport A=1\nB = \"two words\"\nC='three'\nD=\"open\nE=bare # note\nF\nG-H=no\n"
                   "  =empty\n\xc3\xa9t\xc3\xa9=summer\nA1=x\nK_L=y\nJ=\nI=end#tag");
    path_of("app", file);
    command_made(file, 1);
    TEST_ASSERT_EQUAL_STRING("1", setting_of("A"));
    TEST_ASSERT_EQUAL_STRING("two words", setting_of("B"));
    TEST_ASSERT_EQUAL_STRING("three", setting_of("C"));
    TEST_ASSERT_EQUAL_STRING("open", setting_of("D"));
    TEST_ASSERT_EQUAL_STRING("bare", setting_of("E"));
    TEST_ASSERT_EQUAL_STRING("summer", setting_of("\xc3\xa9t\xc3\xa9"));
    TEST_ASSERT_EQUAL_STRING("end#tag", setting_of("I"));
    TEST_ASSERT_EQUAL_STRING("x", setting_of("A1"));
    TEST_ASSERT_EQUAL_STRING("y", setting_of("K_L"));
    TEST_ASSERT_EQUAL_STRING("", setting_of("J"));
    TEST_ASSERT_NULL(setting_of("F"));
    TEST_ASSERT_NULL(setting_of("G-H"));
    CLI_TEST_ASSERT_CONTAINS("A=\xe2\x80\xa6 B=\xe2\x80\xa6", s_shown);
    TEST_ASSERT_NOT_NULL(setting_of("PATH"));
    CLI_TEST_ASSERT_CONTAINS(command_line_message("executables-compare.system-path"), s_shown);
    CLI_TEST_ASSERT_CONTAINS(" app", s_shown);
}

void test_a_run_in_the_jobs_folder_goes_there_first(void)
{
    s_folder = "sub";
    command_made("/elsewhere/app", 0);
    TEST_ASSERT_TRUE(s_command.has_folder);
    CLI_TEST_ASSERT_CONTAINS("/sub", s_command.folder);
    CLI_TEST_ASSERT_CONTAINS("cd sub &&", s_shown);
    CLI_TEST_ASSERT_CONTAINS(" /elsewhere/app", s_shown);
}

void test_a_dotnet_program_with_its_runtime_config_runs_with_dotnets_root(void)
{
    char file[PATH_MAX_LEN];
    cli_unity_file(s_dir, "Hello.runtimeconfig.json", "{}");
    path_of("Hello.dll", file);
    command_made(file, 0);
    TEST_ASSERT_EQUAL_STRING("/usr/share/dotnet", setting_of("DOTNET_ROOT"));
    CLI_TEST_ASSERT_CONTAINS("DOTNET_ROOT=/usr/share/dotnet Hello.dll", s_shown);
}

void test_a_program_with_no_runtime_config_or_no_dotnet_runs_without_dotnets_root(void)
{
    char file[PATH_MAX_LEN];
    path_of("Hello.dll", file);
    command_made(file, 0);
    TEST_ASSERT_NULL(setting_of("DOTNET_ROOT"));
    cli_unity_file(s_dir, "Hello.runtimeconfig.json", "{}");
    s_dotnet = EMBED_NULL;
    command_made(file, 0);
    TEST_ASSERT_NULL(setting_of("DOTNET_ROOT"));
    s_dotnet = "dotnet";
    command_made(file, 0);
    TEST_ASSERT_NULL(setting_of("DOTNET_ROOT"));
    command_made("C:\\out\\Hello.dll", 0);
    command_made("Hello", 0);
    command_made("", 0);
    TEST_ASSERT_NULL(setting_of("DOTNET_ROOT"));
}

void test_a_program_named_past_a_path_takes_no_runtime_config(void)
{
    static char s_file[PATH_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = s_file, .val = 'f', .bytes = EMBED_SIZEOF(s_file) - 1u});
    s_file[EMBED_SIZEOF(s_file) - 1u] = '\0';
    command_made(s_file, 0);
    TEST_ASSERT_NULL(setting_of("DOTNET_ROOT"));
}

void test_a_run_whose_cells_the_pool_refuses_takes_no_env_and_no_path(void)
{
    char file[PATH_MAX_LEN];
    cli_unity_file(s_dir, ".env", "A=1\n");
    path_of("app", file);
    cli_unity_pool_filled(g_programs_owner);
    command_made(file, 1);
    cli_unity_pool_emptied();
    TEST_ASSERT_NULL(setting_of("A"));
}

void test_a_build_named_with_backslashes_alone_is_named_by_its_last_part(void)
{
    compared("executable/Cargo.toml:app", "C:\\out\\app");
    TEST_ASSERT_EQUAL_STRING("", s_printed);
}

void test_a_short_commit_is_named_whole_and_bytes_in_a_row_are_one_range(void)
{
    char file[PATH_MAX_LEN];
    s_commit = "abc";
    folder_made("build");
    folder_made("build/orior");
    folder_made("build/orior/builds");
    folder_made("build/orior/builds/executable_Cargo.toml_app");
    folder_made("build/orior/builds/executable_Cargo.toml_app/abc");
    cli_unity_file(s_dir, "build/orior/builds/executable_Cargo.toml_app/abc/app", "aaaa");
    cli_unity_file(s_dir, "app", "aXXa");
    path_of("app", file);
    compared("executable/Cargo.toml:app", file);
    CLI_TEST_ASSERT_CONTAINS("0x1\xE2\x80\x93"
                             "0x3",
                             s_printed);
    CLI_TEST_ASSERT_NOT_CONTAINS("0x2", s_printed);
    CLI_TEST_ASSERT_CONTAINS("abc", s_printed);
}

// the last build and this one of a program of 0x100 bytes, kept and written, this one with the byte at `changed`
// changed
static void builds_written(const unsigned char *old, unsigned int changed, char *file)
{
    static unsigned char s_now[0x100];
    memor.cpy(&(MemoriaCfg){.dst = s_now, .src = old, .bytes = EMBED_SIZEOF(s_now)});
    s_now[changed] = 0x55u;
    kept_folders_made();
    bytes_written(TEST_KEPT "/app.exe", old, 0x100ULL);
    bytes_written("app.exe", s_now, EMBED_SIZEOF(s_now));
    path_of("app.exe", file);
}

void test_a_windows_program_with_no_r_before_its_stamp_gets_no_hint(void)
{
    static unsigned char s_old[0x100];
    char file[PATH_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = s_old, .val = 0, .bytes = EMBED_SIZEOF(s_old)});
    s_old[0] = 'M';
    s_old[1] = 'Z';
    s_old[0x3c] = 0x80u;
    builds_written(s_old, 0x89u, file);
    compared("executable/Cargo.toml:app", file);
    CLI_TEST_ASSERT_CONTAINS(command_line_message("executables-compare.header-timestamp"), s_printed);
    CLI_TEST_ASSERT_NOT_CONTAINS(command_line_message("executables-compare.msvc-brepro-hint"), s_printed);
}

void test_a_windows_program_of_msvcs_linker_whose_stamp_is_the_same_gets_no_hint(void)
{
    static unsigned char s_old[0x100];
    char file[PATH_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = s_old, .val = 0, .bytes = EMBED_SIZEOF(s_old)});
    s_old[0] = 'M';
    s_old[1] = 'Z';
    s_old[0x3c] = 0xf0u;
    memor.cpy(&(MemoriaCfg){.dst = s_old + 0x80, .src = "Rich", .bytes = 4u});
    builds_written(s_old, 0x20u, file);
    compared("executable/Cargo.toml:app", file);
    CLI_TEST_ASSERT_NOT_CONTAINS(command_line_message("executables-compare.header-timestamp"), s_printed);
    CLI_TEST_ASSERT_NOT_CONTAINS(command_line_message("executables-compare.msvc-brepro-hint"), s_printed);
}

void test_a_program_that_starts_with_no_dos_header_is_no_windows_program(void)
{
    static unsigned char s_old[0x100];
    char file[PATH_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = s_old, .val = 0, .bytes = EMBED_SIZEOF(s_old)});
    s_old[0] = 'M';
    s_old[1] = 'A';
    s_old[0x3c] = 0x80u;
    builds_written(s_old, 0x89u, file);
    compared("executable/Cargo.toml:app", file);
    CLI_TEST_ASSERT_NOT_CONTAINS(command_line_message("executables-compare.header-timestamp"), s_printed);
    s_old[0] = 'X';
    builds_written(s_old, 0x89u, file);
    compared("executable/Cargo.toml:app", file);
    CLI_TEST_ASSERT_NOT_CONTAINS(command_line_message("executables-compare.header-timestamp"), s_printed);
}

void test_a_run_whose_root_is_too_long_for_its_env_takes_none(void)
{
    static char s_root[PATH_MAX_LEN];
    cli_unity_file(s_dir, ".env", "A=1\n");
    memor.set(&(MemoriaCfg){.dst = s_root, .val = 'r', .bytes = PATH_MAX_LEN - 3u});
    s_root[0] = '/';
    s_root[PATH_MAX_LEN - 3u] = '\0';
    s_show.at = 0ULL;
    executables_run_command(&(ExecutablesValuesCfg){.values = EMBED_NULL,
                                                    .root = s_root,
                                                    .file = "app",
                                                    .system = 0,
                                                    .command = &s_command,
                                                    .displayed_verba_linea_pointer = &s_show});
    (void)mmgr_line_finish(&s_show);
    TEST_ASSERT_NULL(setting_of("A"));
    TEST_ASSERT_EQUAL_STRING("app", s_shown);
}

void test_a_run_of_the_root_or_of_a_name_past_it_shows_how_it_is_named(void)
{
    char file[PATH_MAX_LEN];
    VerbaLinea line = {file, EMBED_SIZEOF(file), 0ULL};
    command_made(s_dir, 0);
    mmgr_line_put(&line, s_dir);
    mmgr_line_put(&line, "\\app");
    (void)mmgr_line_finish(&line);
    command_made(file, 0);
    CLI_TEST_ASSERT_NOT_CONTAINS(s_dir, s_shown);
    line.at = 0ULL;
    mmgr_line_put(&line, s_dir);
    mmgr_line_put(&line, "x");
    (void)mmgr_line_finish(&line);
    command_made(file, 0);
    CLI_TEST_ASSERT_CONTAINS(file, s_shown);
}
