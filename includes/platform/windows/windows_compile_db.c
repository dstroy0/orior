// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_compile_db.c: Visual Studio's environment, as its vcvars64.bat sets it, read once for a program that runs as
// cl does
#include "../../text/text.h"
#include "memoria_operor/memoria_operor.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "../../pool/pool.h"
#include "../../system_calls/system_calls.h"
#include "../../system_calls/query_calls.h"
#include "../../compile_db/compile_db_calls.h"
#include "../../json_tree/json_tree_calls.h"

#if defined(_WIN32)

// Visual Studio's environment as the one read takes it, whether the read ran, and whether it found one
static CliVsEnvironment s_vs;
static int s_vs_read;
static int s_vs_found;

// Visual Studio's environment read from vcvars64.bat: 1, or 0 where the machine has none
static int cli_vs_read(void)
{
    char base[CLI_PATH_MAX_LEN];
    char vswhere[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ProgramFiles(x86)",
                    .value_out = base, .capacity = sizeof(base)))
    {
        return 0;
    }
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = base,
               .relative = "Microsoft Visual Studio/Installer/vswhere.exe", .joined = vswhere);
    const char *const vswhere_args[9] = {
        vswhere,     "-latest",          "-products",
        "*",         "-requires",        "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
        "-property", "installationPath", NULL};
    CliRunResult *const run_result = cli_run_result_alloc();
    char why[CLI_NAME_MAX_LEN];
    VerbaLinea unstarted = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_words_internal.run, CliWordsCtx, .words = vswhere_args, .folder = NULL, .settings = NULL,
                    .count = 0u, .run_result = run_result, .err_msg = &unstarted))
    {
        EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
        return 0;
    }
    // the installation's path, the whitespace at either end left off
    const unsigned long long from =
        EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = run_result->out, .at = 0ULL,
                   .size = run_result->out_size, .set = CLI_TEXT_WHITE);
    const unsigned long long back =
        EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg, .text = run_result->out,
                   .at = run_result->out_size, .set = CLI_TEXT_WHITE);
    const unsigned long long to = (back > from) ? back : from;
    char place[CLI_PATH_MAX_LEN];
    const unsigned long long length = ((to - from) < CLI_PATH_MAX_LEN) ? (to - from) : 0ULL;
    memor.cpy(&(MemoriaCfg){.dst = place, .src = run_result->out + from, .bytes = length});
    place[length] = '\0';
    char vcvars[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = place, .relative = "VC/Auxiliary/Build/vcvars64.bat",
               .joined = vcvars);
    if ((length == 0ULL) || !EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = vcvars))
    {
        EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
        return 0;
    }
    char line[CLI_PATH_MAX_LEN * 2u];
    VerbaLinea called = {line, sizeof(line), 0ULL};
    mmgr_line_put(&called, "call \"");
    mmgr_line_put(&called, vcvars);
    mmgr_line_put(&called, "\" >nul && set");
    mmgr_line_finish(&called);
    const char *const shell[5] = {"cmd", "/d", "/c", line, NULL};
    unstarted.at = 0ULL;
    if (!EMBED_CALL(cli_words_internal.run, CliWordsCtx, .words = shell, .folder = NULL, .settings = NULL, .count = 0u,
                    .run_result = run_result, .err_msg = &unstarted) ||
        (run_result->code != 0LL))
    {
        EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
        return 0;
    }
    VerbaLinea vs_text = {s_vs.text, sizeof(s_vs.text), 0ULL};
    int include = 0;
    s_vs.count = 0u;
    for (unsigned long long at = 0ULL; at < run_result->out_size;)
    {
        const CliTextLine bounds = EMBED_CALL(cli_text_at.line_at, CliTextAtCfg, .text = run_result->out, .at = at,
                                              .size = run_result->out_size);
        const unsigned long long end = bounds.stop;
        unsigned long long size = end - at;
        size -= bounds.stop - bounds.cut;
        const char *const row = run_result->out + at;
        at = end + 1ULL;
        const char *const equals = memor.chr(&(MemoriaCfg){.src = row, .val = '=', .bytes = size});
        if ((equals == NULL) || (s_vs.count >= 1024u))
        {
            continue;
        }
        // the name before the equals sign and the value after it
        const unsigned long long name_size = (unsigned long long)(equals - row);
        const char *const name = vs_text.out + vs_text.at;
        EMBED_CALL(cli_json_tree_length_out.lossy, CliJsonTreeLengthOutCfg, .out = &vs_text,
                   .text_bytes = (const unsigned char *)row, .length = name_size);
        mmgr_line_ch(&vs_text, '\0');
        const char *const value = vs_text.out + vs_text.at;
        EMBED_CALL(cli_json_tree_length_out.lossy, CliJsonTreeLengthOutCfg, .out = &vs_text,
                   .text_bytes = (const unsigned char *)equals + 1, .length = size - name_size - 1ULL);
        mmgr_line_ch(&vs_text, '\0');
        if (!mmgr_line_ok(&vs_text))
        {
            break;
        }
        s_vs.name[s_vs.count] = name;
        s_vs.value[s_vs.count] = value;
        s_vs.count += 1u;
        // the environment counts where it sets INCLUDE, in either case
        include =
            include || cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "include", .cap = CLI_POOL_BYTES, .ci = 1});
    }
    EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
    return include;
}

const CliVsEnvironment *cli_compile_db_vs_environment(void)
{
    if (!s_vs_read)
    {
        s_vs_found = cli_vs_read();
        s_vs_read = 1;
    }
    return s_vs_found ? &s_vs : NULL;
}
#endif
