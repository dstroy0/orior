// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_executables_advice.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/programs/executables_advice.c
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/messages/messages.h"
#include "ui/cli/src/programs/executables_internal.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// What the test's calls give: the output of dotnet and whether it ran, the python they find, and why a program did
// not start
static const char *s_dotnet_out;
static int s_dotnet_ran;
static const char *s_python;
static const char *s_unstarted;

// the output of dotnet as the test gives it, in a cell of the runs' owner, as a run puts it
static int output_given(const CliExecutablesNameCtx *args)
{
    if (!s_dotnet_ran)
    {
        return 0;
    }
    const unsigned long long size = CLI_UNITY_LENGTH(s_dotnet_out);
    char *const out = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_cli_runs_owner);
    TEST_ASSERT_NOT_NULL(out);
    memor.cpy(&(MemoriaCfg){.dst = out, .src = s_dotnet_out, .bytes = size + 1ULL});
    args->run_result->out = out;
    args->run_result->out_size = size;
    return 1;
}

// python where the test finds it, 0 where it does not
static int program_given(const CliExecutablesToolCfg *args)
{
    if (s_python == NULL)
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->path, .src = s_python, .bytes = CLI_UNITY_LENGTH(s_python) + 1ULL});
    return 1;
}

// why the program did not start, as the test gives it
static const char *unstarted_given(const CliExecutablesRootCfg *args)
{
    (void)args;
    return s_unstarted;
}

// a text read as the tree reads it, NULL for a file that ends in refused.py, as where the read fails
static char *text_given(const CliExecutablesWalkCtx *args)
{
    const unsigned long long length = CLI_UNITY_LENGTH(args->path);
    if ((length >= 10ULL) &&
        cellul.eq(&(CatenaFinitaCfg){.src = args->path + length - 10ULL, .other = "refused.py", .cap = CLI_POOL_BYTES}))
    {
        return NULL;
    }
    return cli_text_alloc(args);
}

// whether the test's walk gives a name of a file past the length of a path after the folder's own names
static int s_name_past_a_path;

static int folder_each_given(const QueryFolderEachCtx *args)
{
    const int walked = query_folder_each(args);
    if (s_name_past_a_path)
    {
        static char s_name[CLI_PATH_MAX_LEN];
        memor.set(&(MemoriaCfg){.dst = s_name, .val = 'n', .bytes = CLI_PATH_MAX_LEN - 4u});
        memor.cpy(&(MemoriaCfg){.dst = s_name + CLI_PATH_MAX_LEN - 4u, .src = ".py", .bytes = 4u});
        args->each(&(CliEachNameIsFolderCfg){.context = args->context_bytess, .name = s_name, .is_folder = 0});
    }
    return walked;
}

static const QueryFolderEachNs s_test_folder_each = {.folder_each = folder_each_given};

// whether the test's search gives the start of a text as its last colon, before the job's word ends
static int s_colon_first;

static const char *last_given(const CliTextByteCfg *args)
{
    return (s_colon_first && (args->byte == ':')) ? args->text : cli_text_last(args);
}

static const CliTextByteNs s_test_text_byte = {.last = last_given, .hex_digit = cli_text_hex_digit};
static const CliExecutablesNameNs s_test_name = {.output = output_given};
static const CliExecutablesWalkNs s_test_walk = {.pending_append = cli_executables_pending_append,
                                                 .found_append = cli_executables_found_append,
                                                 .walk_alloc = cli_executables_walk_alloc,
                                                 .text_alloc = text_given};
static const CliExecutablesToolNs s_test_tool = {.program = program_given};
static const CliExecutablesHostNs s_test_host = {
    .vsenv = cli_executables_vsenv, .dotnet_installed = cli_executables_dotnet_installed, .unstarted = unstarted_given};

// the source compiled here, with the test's calls of dotnet, of python and of the host
#define cli_executables_name_internal s_test_name
#define cli_executables_tool s_test_tool
#define cli_executables_host s_test_host
#define cli_executables_walk_internal s_test_walk
#define query_folder_each_internal s_test_folder_each
#define cli_text_byte s_test_text_byte
#include "ui/cli/src/programs/executables_advice.c"
#undef cli_text_byte
#undef cli_executables_walk_internal
#undef query_folder_each_internal
#undef cli_executables_name_internal
#undef cli_executables_tool
#undef cli_executables_host

// the lines of the build, over bytes of the suite's own
static CliRunLines s_lines;
static embed_u8 s_lines_text[CLI_LINES_TEXT];
static CliRunnerLine s_lines_records[CLI_LINES_MAX];
// what the advice printed, each line after a `|`
static char s_printed[4096];
static VerbaLinea s_print = {s_printed, sizeof(s_printed), 0ULL};
// the folder of a case's files
static char s_dir[CLI_PATH_MAX_LEN];

static void line_printed(const CliEachLineSizeCfg *args)
{
    VerbaLinea *const out = args->context;
    mmgr_line_ch(out, '|');
    mmgr_line_put_n(out, args->line, args->size);
}

// a line of the build
static void line_built(const char *text)
{
    EMBED_CALL(cli_runner_lines.lines_append, CliRunnerLinesCfg, .lines = &s_lines, .text = text,
               .length = CLI_UNITY_LENGTH(text));
}

// the advice of a failed build of the job `id`
static void advised(const char *id)
{
    cli_executables_advice(&(CliExecutablesRootCfg){
        .root = s_dir, .id = id, .lines = &s_lines, .sink = {.print = line_printed, .context = &s_print}});
    TEST_ASSERT_TRUE(mmgr_line_finish(&s_print) != 0ULL || (s_print.at == 0ULL));
}

// the advice of a run of the job `id`
static void run_advised(const char *id)
{
    cli_executables_run_result_advice(&(CliExecutablesRootCfg){
        .root = s_dir, .id = id, .lines = &s_lines, .sink = {.print = line_printed, .context = &s_print}});
    (void)mmgr_line_finish(&s_print);
}

// the text printed is the line of the message `id` alone
static void assert_printed_message(const char *id)
{
    char required[1024];
    VerbaLinea line = {required, sizeof(required), 0ULL};
    mmgr_line_ch(&line, '|');
    mmgr_line_put(&line, cli_message(id));
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(required, s_printed);
}

// the modules that a warn file names and their importers, `module<importers>` joined by `|`
static void module_listed(const CliEachModuleImportersCfg *args)
{
    VerbaLinea *const out = args->context;
    mmgr_line_ch(out, '|');
    mmgr_line_put_n(out, args->module, args->module_length);
    mmgr_line_ch(out, '<');
    mmgr_line_put_n(out, args->importers, args->importers_length);
    mmgr_line_ch(out, '>');
}

// the modules of `text`, asserted against `required`
static void assert_missing(const char *text, const char *required)
{
    char out[1024];
    VerbaLinea line = {out, sizeof(out), 0ULL};
    EMBED_CALL(cli_executables_text_each_internal.pyinstaller_missing, CliExecutablesTextEachCtx, .text = text,
               .each_callback = module_listed, .context = &line);
    CLI_TEST_ASSERT_TEXT(required, out, line.at);
}

// the folder `name` under the case's folder, made
static void folder_made(const char *name)
{
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_dir, .relative = name, .joined = path);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path);
}

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = &s_lines, .val = 0, .bytes = sizeof(s_lines)});
    s_lines.text_bytes = s_lines_text;
    s_lines.line_bytes = s_lines_records;
    s_print.at = 0ULL;
    s_printed[0] = '\0';
    s_dotnet_out = "";
    s_dotnet_ran = 1;
    s_python = "/usr/bin/python3";
    s_unstarted = NULL;
    s_name_past_a_path = 0;
    s_colon_first = 0;
    cli_unity_folder("executables_advice", s_dir);
    folder_made("build");
    folder_made("build/app");
    folder_made("pkg");
}

void tearDown(void)
{
}

void test_a_job_that_is_no_build_of_an_executable_gets_no_advice(void)
{
    line_built("error NU1101: Unable to find package");
    advised("run/app.csproj:app");
    advised("executable/app.csproj");
    advised("executable:x");
    TEST_ASSERT_EQUAL_STRING("", s_printed);
}

void test_a_job_whose_last_colon_comes_before_its_word_ends_gets_no_advice(void)
{
    s_colon_first = 1;
    line_built("error NU1101: Unable to find package");
    advised("executable/app.csproj:app");
    TEST_ASSERT_EQUAL_STRING("", s_printed);
}

void test_a_dotnet_build_missing_a_package_with_no_nuget_source_says_to_add_one(void)
{
    line_built("error NU1101: Unable to find package Foo");
    advised("executable/app.csproj:app");
    assert_printed_message("executables-advice.nuget-no-source");
}

void test_a_dotnet_build_whose_sources_list_none_says_to_add_one(void)
{
    s_dotnet_out = "No sources found.";
    line_built("error NU1100: Unable to resolve Foo");
    advised("executable/src/app.fsproj:app");
    assert_printed_message("executables-advice.nuget-no-source");
}

void test_a_dotnet_build_with_a_nuget_source_gets_no_advice(void)
{
    s_dotnet_out = "  E nuget.org [https://api.nuget.org/v3/index.json]\n";
    line_built("error NU1101: Unable to find package Foo");
    advised("executable/app.vbproj:app");
    TEST_ASSERT_EQUAL_STRING("", s_printed);
}

void test_a_dotnet_build_whose_source_list_did_not_run_gets_no_advice(void)
{
    s_dotnet_ran = 0;
    line_built("error NU1101: Unable to find package Foo");
    advised("executable/app.csproj:app");
    TEST_ASSERT_EQUAL_STRING("", s_printed);
}

void test_a_dotnet_build_that_failed_another_way_gets_no_advice(void)
{
    line_built("error CS1002: ; expected");
    advised("executable/app.csproj:app");
    advised("executable/app.csproj:app");
    TEST_ASSERT_EQUAL_STRING("", s_printed);
}

void test_a_cargo_build_missing_a_target_names_the_target(void)
{
    line_built("error[E0463]: can't find crate for `core`");
    line_built("  = note: the `x86_64-unknown-none` target may not be installed");
    advised("executable/Cargo.toml:app");
    CLI_TEST_ASSERT_CONTAINS("x86_64-unknown-none", s_printed);
    CLI_TEST_ASSERT_NOT_CONTAINS("target may not", s_printed);
}

void test_a_cargo_target_whose_quote_does_not_close_runs_to_the_end_of_its_line(void)
{
    line_built("the `riscv32imc target may not be installed");
    advised("executable/sub/Cargo.toml:app");
    CLI_TEST_ASSERT_CONTAINS("riscv32imc target may not be installed", s_printed);
}

void test_a_cargo_build_whose_linker_is_not_found_or_failed_says_to_set_one(void)
{
    line_built("error: linker `aarch64-linux-gnu-gcc` not found");
    advised("executable/Cargo.toml:app");
    assert_printed_message("executables-advice.cross-linker");
}

void test_a_cargo_build_whose_linker_failed_says_to_set_one(void)
{
    line_built("error: linker `cc` failed: exit status 1");
    advised("executable/Cargo.toml:app");
    assert_printed_message("executables-advice.cross-linker");
}

void test_a_cargo_build_that_failed_linking_says_to_set_a_linker(void)
{
    line_built("error: linking with `cc` exited");
    advised("executable/Cargo.toml:app");
    assert_printed_message("executables-advice.cross-linker");
}

void test_a_cargo_build_that_failed_another_way_gets_no_advice(void)
{
    line_built("the `x` thing");
    line_built("error: linker `cc` is odd");
    advised("executable/Cargo.toml:app");
    TEST_ASSERT_EQUAL_STRING("", s_printed);
}

void test_a_cargo_build_whose_linker_line_names_no_cause_says_to_set_one_where_linking_failed(void)
{
    line_built("error: linker `cc` is odd");
    line_built("error: linking with `cc` exited");
    advised("executable/Cargo.toml:app");
    assert_printed_message("executables-advice.cross-linker");
}

void test_a_cargo_build_with_a_linker_line_alone_or_its_causes_alone_gets_no_advice(void)
{
    line_built("error: linker `cc` is odd");
    advised("executable/Cargo.toml:app");
    line_built("cc: not found");
    line_built("the build failed");
    advised("executable/Cargo.toml:app");
    assert_printed_message("executables-advice.cross-linker");
}

void test_a_cargo_build_with_no_lines_gets_no_advice(void)
{
    advised("executable/Cargo.toml:app");
    TEST_ASSERT_EQUAL_STRING("", s_printed);
}

void test_a_build_of_a_spec_without_pyinstaller_names_the_python_to_install_it_with(void)
{
    line_built("ModuleNotFoundError: No module named PyInstaller");
    advised("executable/app.spec:app");
    CLI_TEST_ASSERT_CONTAINS("/usr/bin/python3", s_printed);
}

void test_a_build_of_a_spec_without_pyinstaller_names_python_where_none_is_found(void)
{
    s_python = NULL;
    line_built("No module named PyInstaller");
    advised("executable/app.spec:app");
    CLI_TEST_ASSERT_CONTAINS("python", s_printed);
}

void test_a_build_of_a_spec_that_failed_another_way_gets_no_advice(void)
{
    line_built("No module named numpy");
    advised("executable/app.spec:app");
    advised("executable/CMakeLists.txt:app");
    TEST_ASSERT_EQUAL_STRING("", s_printed);
}

void test_a_spec_has_its_warn_file_beside_it_under_build(void)
{
    char folder[CLI_PATH_MAX_LEN];
    char spec[CLI_PATH_MAX_LEN];
    VerbaLinea line = {spec, sizeof(spec), 0ULL};
    cli_unity_file(s_dir, "build/app/warn-app.txt", "missing module named x - imported by y\n");
    mmgr_line_put(&line, s_dir);
    mmgr_line_put(&line, "/app.spec");
    (void)mmgr_line_finish(&line);
    char *const warned = EMBED_CALL(cli_executables_spec_internal.pyinstaller_warn, CliExecutablesSpecCtx, .spec = spec,
                                    .folder_out = folder);
    TEST_ASSERT_NOT_NULL(warned);
    TEST_ASSERT_EQUAL_STRING("missing module named x - imported by y\n", warned);
    TEST_ASSERT_EQUAL_STRING(s_dir, folder);
    g_platform_guard->buf_release(warned, g_cli_executables_owner);
}

void test_a_spec_named_alone_has_its_warn_file_under_the_folder_of_the_moment(void)
{
    char folder[CLI_PATH_MAX_LEN];
    TEST_ASSERT_NULL(EMBED_CALL(cli_executables_spec_internal.pyinstaller_warn, CliExecutablesSpecCtx,
                                .spec = "no_such_app.spec", .folder_out = folder));
    TEST_ASSERT_EQUAL_STRING(".", folder);
}

void test_a_spec_named_with_a_backslash_or_no_extension_reads_its_stem(void)
{
    char folder[CLI_PATH_MAX_LEN];
    TEST_ASSERT_NULL(EMBED_CALL(cli_executables_spec_internal.pyinstaller_warn, CliExecutablesSpecCtx,
                                .spec = "sub\\.hidden", .folder_out = folder));
    TEST_ASSERT_NULL(EMBED_CALL(cli_executables_spec_internal.pyinstaller_warn, CliExecutablesSpecCtx, .spec = "",
                                .folder_out = folder));
}

void test_a_warn_file_lists_each_missing_module_with_its_importers(void)
{
    assert_missing("W: no x\r\nmissing module named 'a.b' - imported by c, d\r\nmissing module named e - imported "
                   "by f\nmissing module named g\nmissing module named \nmissing module named h - imported by i",
                   "|a.b<c, d>|e<f>|h<i>");
}

void test_a_spec_past_the_length_of_a_path_has_no_warn_file(void)
{
    char folder[CLI_PATH_MAX_LEN];
    char spec[CLI_PATH_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = spec, .val = 'a', .bytes = CLI_PATH_MAX_LEN - 6u});
    memor.cpy(&(MemoriaCfg){.dst = spec + CLI_PATH_MAX_LEN - 6u, .src = ".spec", .bytes = 6u});
    TEST_ASSERT_NULL(EMBED_CALL(cli_executables_spec_internal.pyinstaller_warn, CliExecutablesSpecCtx, .spec = spec,
                                .folder_out = folder));
}

void test_a_spec_in_a_folder_past_the_length_of_a_path_has_no_warn_file(void)
{
    char folder[CLI_PATH_MAX_LEN];
    char spec[CLI_PATH_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = spec, .val = 'd', .bytes = CLI_PATH_MAX_LEN - 12u});
    memor.cpy(&(MemoriaCfg){.dst = spec + CLI_PATH_MAX_LEN - 12u, .src = "/a.spec", .bytes = 8u});
    TEST_ASSERT_NULL(EMBED_CALL(cli_executables_spec_internal.pyinstaller_warn, CliExecutablesSpecCtx, .spec = spec,
                                .folder_out = folder));
}

void test_a_warn_file_line_longer_than_the_heading_that_does_not_start_with_it_names_no_module(void)
{
    assert_missing("this line is longer than the heading of a missing module\n", "");
}

void test_a_warn_file_of_no_missing_module_lists_none(void)
{
    assert_missing("", "");
    assert_missing("\n\n", "");
}

void test_a_run_that_did_not_start_says_why(void)
{
    s_unstarted = "the program is not there";
    run_advised("executable/CMakeLists.txt:app");
    CLI_TEST_ASSERT_CONTAINS("the program is not there", s_printed);
}

void test_a_run_of_no_spec_gets_no_advice_on_modules(void)
{
    line_built("No module named foo");
    run_advised("executable/CMakeLists.txt:app");
    run_advised("executable/a:app");
    run_advised("run/x.spec:app");
    TEST_ASSERT_EQUAL_STRING("", s_printed);
}

void test_a_module_that_pyinstaller_did_not_find_is_named_missing(void)
{
    cli_unity_file(s_dir, "build/app/warn-app.txt", "missing module named foo - imported by main\n");
    line_built("ModuleNotFoundError: No module named 'foo.bar'");
    line_built("ModuleNotFoundError: No module named \"foo\"");
    run_advised("executable/app.spec:app");
    CLI_TEST_ASSERT_CONTAINS("foo.bar", s_printed);
    CLI_TEST_ASSERT_NOT_CONTAINS("app.spec", s_printed);
}

void test_a_module_that_the_program_imports_by_name_names_the_fullest_name_the_files_write(void)
{
    cli_unity_file(s_dir, "build/app/warn-app.txt", "missing module named other - imported by main\n");
    cli_unity_file(s_dir, "main.py",
                   "import importlib\nm = importlib.import_module(\"email.mime.text\")\nn = 'email.mime'\nx = "
                   "'email.mime text'\ny = \"emailmime\"\nz = 'email.mime.t\xc3\xa9xts'\nw = 'unclosed");
    cli_unity_file(s_dir, "ab", "x");
    cli_unity_file(s_dir, "notes.txt", "'email.mime.text.long'");
    cli_unity_file(s_dir, "pkg/inner.py", "'email.mime.text.longer'");
    line_built("ModuleNotFoundError: No module named 'email.mime'");
    run_advised("executable/app.spec:app");
    CLI_TEST_ASSERT_CONTAINS("email.mime.t\xc3\xa9xts", s_printed);
    CLI_TEST_ASSERT_CONTAINS("app.spec", s_printed);
}

void test_a_module_that_pyinstaller_did_not_find_by_its_name_or_its_top_is_named_missing(void)
{
    cli_unity_file(s_dir, "build/app/warn-app.txt",
                   "missing module named fob.bar - imported by m\nmissing module named foo.bar - imported by m\n"
                   "missing module named fox - imported by m\nmissing module named foo - imported by m\n");
    line_built("No module named foo.bar");
    line_built("No module named foo.baz");
    run_advised("executable/app.spec:app");
    CLI_TEST_ASSERT_CONTAINS("foo.bar", s_printed);
    CLI_TEST_ASSERT_CONTAINS("foo.baz", s_printed);
    CLI_TEST_ASSERT_NOT_CONTAINS("hiddenimports", s_printed);
}

void test_the_fullest_name_takes_digits_and_underscores_and_a_dot_after_the_module_alone(void)
{
    cli_unity_file(s_dir, "build/app/warn-app.txt", "");
    cli_unity_file(s_dir, "main.py", "a = 'mod_2.sub_3'\nb = 'mod_2xyz_longer'\nc = 'mod'\nd = 'other_one'\n");
    s_name_past_a_path = 1;
    cli_unity_file(s_dir, "refused.py", "'mod_2.sub_3.deeper_still'");
    line_built("No module named mod_2");
    run_advised("executable/app.spec:app");
    CLI_TEST_ASSERT_CONTAINS("mod_2.sub_3", s_printed);
    CLI_TEST_ASSERT_NOT_CONTAINS("deeper", s_printed);
    CLI_TEST_ASSERT_NOT_CONTAINS("xyz", s_printed);
}

void test_a_run_line_that_names_no_module_is_passed_over(void)
{
    cli_unity_file(s_dir, "build/app/warn-app.txt", "");
    line_built("No module named ''");
    line_built("all is well");
    run_advised("executable/app.spec:app");
    TEST_ASSERT_EQUAL_STRING("", s_printed);
}

void test_a_run_of_a_spec_with_no_lines_or_no_warn_file_gets_no_advice(void)
{
    run_advised("executable/app.spec:app");
    line_built("No module named foo");
    run_advised("executable/gone.spec:gone");
    CLI_TEST_ASSERT_CONTAINS("foo", s_printed);
}

void test_a_run_advice_whose_cell_the_pool_refuses_says_nothing(void)
{
    s_unstarted = "the program is not there";
    cli_unity_pool_filled(g_cli_executables_owner);
    run_advised("executable/CMakeLists.txt:app");
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_STRING("", s_printed);
}

void test_a_build_advice_whose_cells_the_pool_refuses_reads_no_line(void)
{
    line_built("error NU1101: Unable to find package Foo");
    line_built("the `x86_64-unknown-none` target may not be installed");
    cli_unity_pool_filled(g_cli_executables_owner);
    advised("executable/app.csproj:app");
    advised("executable/Cargo.toml:app");
    cli_unity_pool_emptied();
    CLI_TEST_ASSERT_NOT_CONTAINS("x86_64", s_printed);
}
