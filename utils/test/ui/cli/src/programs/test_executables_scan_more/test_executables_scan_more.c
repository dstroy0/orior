// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_executables_scan_more.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/programs/executables_scan_more.c
//
// Zig's names of both forms of its calls, and a spec's program by whether it collects a folder. A
// package's bins by name, and the program of a .NET project of an exe
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/catalog.h"
#include "ui/cli/src/programs/executables_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_dotnet_project[] = "app/Hello.csproj";

static CliNames s_names;

// the names s_names contains, joined by `|`, each `name=value` where `values`, asserted against `required`
static void assert_names(int values, const char *required)
{
    char out[1024];
    VerbaLinea line = {out, sizeof(out), 0ULL};
    for (unsigned int at = 0u; at < s_names.count; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? "|" : "");
        mmgr_line_put(&line, s_names.name[at]);
        if (values)
        {
            mmgr_line_ch(&line, '=');
            mmgr_line_put(&line, s_names.value[at]);
        }
    }
    CLI_TEST_ASSERT_TEXT(required, out, line.at);
}

// `path` joined under `folder`, in a static text, with the program's file name for this platform
static const char *program_in(const char *folder, const char *program)
{
    static char s_requested[CLI_PATH_MAX_LEN];
    char file[CLI_NAME_MAX_LEN];
    VerbaLinea line = {s_requested, sizeof(s_requested), 0ULL};
    EMBED_CALL(cli_executables_name_out_folder_internal.program_file, CliExecutablesNameOutFolderCtx, .name = program,
               .out = file);
    mmgr_line_put(&line, folder);
    mmgr_line_put(&line, file);
    (void)mmgr_line_finish(&line);
    return s_requested;
}

void setUp(void)
{
    cli_unity_begun();
    s_names.count = 0u;
}

void tearDown(void)
{
}

void test_zigs_names_are_read_from_both_forms_of_its_calls(void)
{
    static const char s_zig[] = "const exe = b.addExecutable(.{\n    .name = \"zg\",\n    .root_module = "
                                "b.createModule(.{ .imports = &.{ .{ .name = \"other\", .module = mod } } }),\n});\n// "
                                "b.addExecutable(.{ .name = \"commented\" });\nconst old = b.addExecutable(\"older\", "
                                "\"src/main.zig\");\n";
    EMBED_CALL(cli_executables_names_internal.zig_exes, CliExecutablesNamesCtx, .text = s_zig, .names = &s_names);
    assert_names(0, "zg|older");
}

void test_a_spec_of_one_file_names_its_program(void)
{
    char exe[CLI_NAME_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_executables_text_exe_internal.spec_init, CliExecutablesTextExeCtx,
                   .text = "a = Analysis(['app.py'])\npyz = PYZ(a.pure)\nexe = EXE(pyz, a.scripts, a.binaries, "
                           "name='app', console=True)\n",
                   .exe_capacity = exe, .path_out = path));
    TEST_ASSERT_EQUAL_STRING("app", exe);
    TEST_ASSERT_EQUAL_STRING(program_in("dist/", "app"), path);
}

void test_a_spec_that_collects_a_folder_names_its_program_in_the_folder(void)
{
    char exe[CLI_NAME_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_executables_text_exe_internal.spec_init, CliExecutablesTextExeCtx,
                   .text = "a = Analysis(['app.py'])\nexe = EXE(pyz, exclude_binaries=True, name=\"app\")\ncoll = "
                           "COLLECT(exe, a.binaries, name=\"bundle\")\n",
                   .exe_capacity = exe, .path_out = path));
    TEST_ASSERT_EQUAL_STRING("app", exe);
    TEST_ASSERT_EQUAL_STRING(program_in("dist/bundle/", "app"), path);
}

void test_another_type_of_spec_names_no_program(void)
{
    char exe[CLI_NAME_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    TEST_ASSERT_FALSE(EMBED_CALL(cli_executables_text_exe_internal.spec_init, CliExecutablesTextExeCtx,
                                 .text = "Name: rpm-spec\nVersion: 1\n", .exe_capacity = exe, .path_out = path));
}

void test_a_package_names_its_one_bin_by_its_name(void)
{
    int module = 0;
    EMBED_CALL(cli_executables_names_text_module_internal.npm_bins, CliExecutablesNamesTextModuleCtx,
               .text = "{\"name\":\"@x/greet\",\"bin\":\"cli.js\"}", .names = &s_names, .module = &module);
    assert_names(1, "greet=cli.js");
}

void test_a_package_names_its_bins(void)
{
    int module = 0;
    EMBED_CALL(cli_executables_names_text_module_internal.npm_bins, CliExecutablesNamesTextModuleCtx,
               .text = "{\"name\":\"tools\",\"bin\":{\"a\":\"a.js\",\"b\":\"bin/b.mjs\"}}", .names = &s_names,
               .module = &module);
    assert_names(1, "a=a.js|b=bin/b.mjs");
}

void test_a_package_with_no_bins_names_none(void)
{
    int module = 0;
    EMBED_CALL(cli_executables_names_text_module_internal.npm_bins, CliExecutablesNamesTextModuleCtx,
               .text = "{\"name\":\"lib\"}", .names = &s_names, .module = &module);
    TEST_ASSERT_EQUAL_UINT(0u, s_names.count);
}

void test_each_script_is_read_in_cells_released_after_it(void)
{
    int module = 0;
    EMBED_CALL(cli_executables_names_text_module_internal.npm_bins, CliExecutablesNamesTextModuleCtx,
               .text = "{\"name\":\"lib\"}", .names = &s_names, .module = &module);
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_cli_executables_owner));
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_owner_high_water(g_cli_executables_owner));
}

void test_a_dotnet_exe_projects_program_has_its_name(void)
{
    char out[CLI_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(
        cli_executables_text_out_internal.dotnet_program, CliExecutablesTextOutCtx, .project = s_dotnet_project,
        .text = "<Project><PropertyGroup><OutputType>Exe</OutputType></PropertyGroup></Project>", .out = out));
    TEST_ASSERT_EQUAL_STRING("Hello", out);
}

void test_a_dotnet_exe_projects_program_has_the_assemblys_name(void)
{
    char out[CLI_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(cli_executables_text_out_internal.dotnet_program, CliExecutablesTextOutCtx,
                                .project = s_dotnet_project,
                                .text = "<OutputType>WinExe</OutputType><AssemblyName>hi</AssemblyName>", .out = out));
    TEST_ASSERT_EQUAL_STRING("hi", out);
}

void test_an_assembly_name_of_properties_is_ignored(void)
{
    char out[CLI_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(
        cli_executables_text_out_internal.dotnet_program, CliExecutablesTextOutCtx, .project = s_dotnet_project,
        .text = "<OutputType>Exe</OutputType><AssemblyName>$(Name)x</AssemblyName>", .out = out));
    TEST_ASSERT_EQUAL_STRING("Hello", out);
}

void test_a_dotnet_library_has_no_program(void)
{
    char out[CLI_PATH_MAX_LEN];
    TEST_ASSERT_FALSE(EMBED_CALL(cli_executables_text_out_internal.dotnet_program, CliExecutablesTextOutCtx,
                                 .project = s_dotnet_project, .text = "<OutputType>Library</OutputType>", .out = out));
}
