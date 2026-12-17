// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_executables_steps.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/programs/executables_steps.c
//
// Each case puts a program of one build type in a catalog of its own, its job and then its steps. The case reads the
// steps back as one line. Whether Meson sets up Visual Studio's environment is a stand-in, which a case names
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/catalog.h"
#include "ui/cli/src/messages/messages.h"
#include "ui/cli/src/programs/executables_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

static int s_vsenv;

static int vsenv_given(void)
{
    return s_vsenv;
}

static const CliExecutablesHostNs s_test_host = {.vsenv = vsenv_given};

#define cli_executables_host s_test_host
#include "ui/cli/src/programs/executables_steps.c"
#undef cli_executables_host

// ---- the catalog ----

static CliJob s_jobs[4];
static CliParam s_params[64];
static CliStep s_steps[64];
static CliArg s_args[512];
static unsigned int s_lists[512];
static char s_text[1u << 16u];
static CliCatalog s_catalog;
static char s_root[CLI_PATH_MAX_LEN];
static CliExecutable s_exe;

// the catalog emptied, with room for `jobs` jobs
static void catalog_emptied(unsigned int jobs)
{
    EMBED_CALL(cli_catalog_jobs_max.begin, CliCatalogJobsMaxCfg, .catalog = &s_catalog, .jobs = s_jobs,
               .jobs_max = jobs, .params = s_params, .params_max = 64u, .steps = s_steps, .steps_max = 64u,
               .request = s_args, .args_max = 512u, .lists = s_lists, .lists_max = 512u, .text_out = s_text,
               .text_max = sizeof(s_text));
}

static const char *text_of(unsigned int place)
{
    return EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = &s_catalog, .text_u32 = place);
}

// the program `type` named `name`, of the script `script` under the tree, with `detail`
static void exe_set(unsigned int type, const char *name, const char *script, const char *detail)
{
    s_exe = (CliExecutable){0};
    s_exe.type = type;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_exe.name, .src = name, .cap = CLI_NAME_MAX_LEN});
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = script, .joined = s_exe.script);
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_exe.detail, .src = detail, .cap = CLI_PATH_MAX_LEN});
}

// The job begun and its steps put, read back as one line. Each step shows its program and its tool's text. Each
// argument shows its type's number and its texts, each after a space, then its words after `+`
static const char *steps_read(void)
{
    static char s_read[8192];
    catalog_emptied(4u);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_executables_job_begin, CliExecutablesRootCtx, .root = s_root, .exe = &s_exe,
                                .title = "build", .catalog = &s_catalog));
    EMBED_CALL(cli_executables_steps, CliExecutablesRootCtx, .root = s_root, .exe = &s_exe, .catalog = &s_catalog);
    VerbaLinea line = {s_read, sizeof(s_read), 0ULL};
    const CliJob *const job = &s_catalog.job[0];
    for (unsigned int step = 0u; step < job->steps; step += 1u)
    {
        const CliStep *const one = &s_catalog.step[job->step_first + step];
        mmgr_line_put(&line, (step > 0u) ? "\n[" : "[");
        mmgr_line_put(&line, (one->program == CLI_PROGRAM_TOOL)    ? "tool "
                             : (one->program == CLI_PROGRAM_ORIOR) ? "orior"
                                                                   : "created");
        mmgr_line_put(&line, text_of(one->text));
        mmgr_line_put(&line, one->system ? " system]" : "]");
        for (unsigned int arg = 0u; arg < one->args; arg += 1u)
        {
            const CliArg *const each = &s_catalog.arg[one->first + arg];
            mmgr_line_put(&line, " (");
            mmgr_line_decimal(&line, each->type, 1u);
            for (unsigned int part = 0u; part < 4u; part += 1u)
            {
                const char *const text = text_of(each->text[part]);
                if (text[0] != '\0')
                {
                    mmgr_line_ch(&line, ' ');
                    mmgr_line_put(&line, text);
                }
            }
            for (unsigned int word = 0u; word < each->words; word += 1u)
            {
                mmgr_line_put(&line, " +");
                mmgr_line_put(&line, text_of(s_catalog.list[each->first + word]));
            }
            mmgr_line_ch(&line, ')');
        }
    }
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    return s_read;
}

static const char *about(void)
{
    return text_of(s_catalog.job[0].about);
}

// `text` with the tree's folder put where `{root}` is, its backslashes as slashes, as Go's step writes it
static const char *rooted(const char *text)
{
    static char s_slashed[CLI_PATH_MAX_LEN];
    VerbaLinea slashed = {s_slashed, sizeof(s_slashed), 0ULL};
    (void)EMBED_CALL(cli_text_from.append_swap, CliTextFromCfg, .out = &slashed, .text = s_root, .from = '\\',
                     .to = '/');
    (void)mmgr_line_finish(&slashed);
    static char s_filled[4096];
    VerbaLinea line = {s_filled, sizeof(s_filled), 0ULL};
    EMBED_CALL(cli_text_out_name.append_fill, CliTextOutNameCfg, .out = &line, .text = text, .name = "{root}",
               .value = s_slashed);
    (void)mmgr_line_finish(&line);
    return s_filled;
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("executables_steps", s_root);
    s_vsenv = 0;
}

void tearDown(void)
{
}

// ---- cli_executables_job_begin and cli_executables_steps ----

void test_a_cargo_binary_builds_with_cargo(void)
{
    exe_set(CLI_TYPE_CARGO, "tool", "Cargo.toml", "");
    const char *const read = steps_read();
    CLI_TEST_ASSERT_CONTAINS("[tool rust] (17 .) (0 build) (0 --bin) (0 tool) (2 --profile profile)", read);
    CLI_TEST_ASSERT_CONTAINS("(15 --target target this machine) (7 profile release +--config "
                             "+build.rustflags=['--remap-path-prefix=",
                             read);
    CLI_TEST_ASSERT_CONTAINS("(7 trace verbose +-vv) (19 rust) (18)", read);
    CLI_TEST_ASSERT_CONTAINS("\n[created] (11 then run)\n[created system] (11 then run as the system runs it)", read);
    CLI_TEST_ASSERT_CONTAINS("cargo builds the tool binary of Cargo.toml", about());
    TEST_ASSERT_EQUAL_STRING("executable/Cargo.toml:tool", text_of(s_catalog.job[0].id));
}

void test_a_cmake_target_asks_for_the_file_api_then_configures_and_builds(void)
{
    exe_set(CLI_TYPE_CMAKE, "app", "sub/CMakeLists.txt", "");
    const char *const read = steps_read();
    CLI_TEST_ASSERT_CONTAINS("[tool cmake] (0 -E) (0 make_directory) (6 ", read);
    CLI_TEST_ASSERT_CONTAINS("config /.cmake/api/v1/query/codemodel-v2) (18)", read);
    CLI_TEST_ASSERT_CONTAINS("[tool cmake] (0 -S) (0 sub) (0 -B)", read);
    CLI_TEST_ASSERT_CONTAINS("(6 -DCMAKE_BUILD_TYPE= config) (7 trace verbose +--log-level=VERBOSE) (18)", read);
    CLI_TEST_ASSERT_CONTAINS("(0 --target) (0 app) (0 --config) (1 config) (7 trace verbose +--verbose) (18)", read);
    TEST_ASSERT_EQUAL_UINT(7u, s_catalog.job[0].steps);
    CLI_TEST_ASSERT_CONTAINS("CMake configures sub/CMakeLists.txt into ", about());
}

void test_a_meson_executable_sets_up_and_compiles(void)
{
    exe_set(CLI_TYPE_MESON, "app", "meson.build", "");
    const char *const read = steps_read();
    CLI_TEST_ASSERT_CONTAINS("[tool meson] (0 setup) (0 --reconfigure) (6 ", read);
    CLI_TEST_ASSERT_CONTAINS("(0 .) (6 --buildtype= buildtype) (18)", read);
    CLI_TEST_ASSERT_CONTAINS("[tool meson] (0 compile) (0 -C) (6 ", read);
    CLI_TEST_ASSERT_CONTAINS("(0 app) (7 trace verbose +--verbose) (18)", read);
    TEST_ASSERT_NULL(cellul.find(
        &(CatenaFinitaCfg){.src = read, .cap = CLI_POOL_BYTES, .other = "--vsenv", .other_cap = CLI_POOL_BYTES}));
    CLI_TEST_ASSERT_CONTAINS("Meson sets up meson.build in ", about());
}

void test_a_meson_executable_with_visual_studios_environment_hides_cl(void)
{
    s_vsenv = 1;
    exe_set(CLI_TYPE_MESON, "app", "meson.build", "");
    const char *const read = steps_read();
    CLI_TEST_ASSERT_CONTAINS("(6 --buildtype= buildtype) (0 --vsenv) (10 cl) (18)", read);
    CLI_TEST_ASSERT_CONTAINS("(7 trace verbose +--verbose) (10 cl) (18)", read);
}

void test_a_go_package_builds_into_its_systems_folder(void)
{
    exe_set(CLI_TYPE_GO, "cmd", "go.mod", "");
    const char *const read = steps_read();
    CLI_TEST_ASSERT_CONTAINS("[tool go] (5 GOOS) (5 GOARCH) (16 CGO_ENABLED as Go chooses) (19 go) (0 build) "
                             "(0 -trimpath) (7 trace verbose +-v +-x) (0 -o) (14 build/exe/{GOOS}-{GOARCH}/) (0 .) "
                             "(18)",
                             read);
    CLI_TEST_ASSERT_CONTAINS("go builds the . package of go.mod", about());
}

void test_a_go_package_in_a_folder_builds_there_into_the_trees_folder(void)
{
    exe_set(CLI_TYPE_GO, "cmd", "svc/go.mod", "./cmd/svc");
    const char *const read = steps_read();
    CLI_TEST_ASSERT_CONTAINS("(0 build) (0 -C) (0 svc) (0 -trimpath)", read);
    CLI_TEST_ASSERT_CONTAINS(rooted("(14 {root}/build/exe/{GOOS}-{GOARCH}/) (0 ./cmd/svc)"), read);
    CLI_TEST_ASSERT_CONTAINS("go builds the ./cmd/svc package of svc/go.mod", about());
}

void test_a_dotnet_project_builds_or_publishes_one_file(void)
{
    exe_set(CLI_TYPE_DOTNET, "app", "app.csproj", "");
    const char *const read = steps_read();
    CLI_TEST_ASSERT_CONTAINS("[tool dotnet] (8 DOTNET_CLI_TELEMETRY_OPTOUT 1) (8 DOTNET_NOLOGO 1) (7 output files "
                             "+build) (7 output one file +publish) (0 app.csproj) (0 -c) (1 configuration)",
                             read);
    CLI_TEST_ASSERT_CONTAINS("+--self-contained +true +-p:PublishSingleFile=true "
                             "+-p:IncludeNativeLibrariesForSelfExtract=true) (7 configuration Release "
                             "+-p:ContinuousIntegrationBuild=true) (7 trace verbose +-v +detailed) (18)",
                             read);
    CLI_TEST_ASSERT_CONTAINS("dotnet builds app.csproj by the configuration chosen", about());
}

void test_a_zig_build_takes_its_optimize_where_it_has_one(void)
{
    exe_set(CLI_TYPE_ZIG, "app", "build.zig", "");
    CLI_TEST_ASSERT_CONTAINS("[tool zig] (0 build) (0 --build-file) (0 build.zig) (7 trace verbose +--verbose) (18)",
                             steps_read());
    CLI_TEST_ASSERT_CONTAINS("zig builds build.zig into its zig-out", about());
    s_exe.optimize = 1;
    CLI_TEST_ASSERT_CONTAINS("(7 trace verbose +--verbose) (6 -Doptimize= optimize) (18)", steps_read());
}

void test_a_pyinstaller_spec_freezes_into_its_folders_dist(void)
{
    exe_set(CLI_TYPE_PYINSTALLER, "app", "app.spec", "app");
    CLI_TEST_ASSERT_CONTAINS("[tool python] (0 -m) (0 PyInstaller) (0 --noconfirm) (7 trace verbose +--log-level "
                             "+DEBUG) (0 --distpath) (0 dist) (0 --workpath) (0 build) (0 app.spec) (18)",
                             steps_read());
    CLI_TEST_ASSERT_CONTAINS("freezes app.spec into app.", about());
    exe_set(CLI_TYPE_PYINSTALLER, "app", "pkg/app.spec", "app");
    CLI_TEST_ASSERT_CONTAINS("(0 --distpath) (0 pkg/dist) (0 --workpath) (0 pkg/build) (0 pkg/app.spec)", steps_read());
    CLI_TEST_ASSERT_CONTAINS("freezes pkg/app.spec into pkg/app.", about());
}

void test_a_node_bin_builds_with_node_bun_or_deno(void)
{
    exe_set(CLI_TYPE_NPM, "cli", "package.json", "bin/cli.js");
    const char *const read = steps_read();
    CLI_TEST_ASSERT_CONTAINS("[orior] (11 with node) (0 sea) (0 bin/cli.js) (0 build/exe/cli) (0 module) (18)", read);
    CLI_TEST_ASSERT_CONTAINS("[tool bun] (11 with bun) (0 build) (0 --compile) (0 bin/cli.js) (0 --outfile) "
                             "(0 build/exe/cli) (18)",
                             read);
    CLI_TEST_ASSERT_CONTAINS("[tool deno] (11 with deno) (0 compile) (0 -A) (7 trace verbose +--log-level=debug) "
                             "(0 --output) (0 build/exe/cli) (0 bin/cli.js) (18)",
                             read);
    CLI_TEST_ASSERT_CONTAINS("Builds the cli bin of package.json into build/exe/cli", about());
}

void test_a_commonjs_bin_is_no_module_and_deno_detects_it(void)
{
    exe_set(CLI_TYPE_NPM, "cli", "package.json", "bin/cli.js");
    s_exe.commonjs = 1;
    const char *const read = steps_read();
    CLI_TEST_ASSERT_CONTAINS("(0 build/exe/cli) (18)\n[tool bun]", read);
    CLI_TEST_ASSERT_CONTAINS("(0 -A) (0 --unstable-detect-cjs)", read);
}

void test_a_program_of_no_type_only_runs(void)
{
    exe_set(CLI_TYPE_NONE, "x", "x.txt", "");
    TEST_ASSERT_EQUAL_STRING("[created] (11 then run)\n[created system] (11 then run as the system runs it)",
                             steps_read());
    TEST_ASSERT_EQUAL_STRING("", about());
}

void test_a_job_in_a_full_catalog_begins_nothing(void)
{
    exe_set(CLI_TYPE_ZIG, "app", "build.zig", "");
    catalog_emptied(0u);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_executables_job_begin, CliExecutablesRootCtx, .root = s_root, .exe = &s_exe,
                                 .title = "build", .catalog = &s_catalog));
}
