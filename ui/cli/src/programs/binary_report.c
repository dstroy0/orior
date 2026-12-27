// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// binary_report.c: what a report on a program reports, line by line, and the libraries it finds through a PATH copied
// beside the program
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "binary.h"

// The data of one line of a report: the catalog ID of its sentence, and the library, folder or version as `name`.
// Then the program that loads the library as `by`, or EMBED_NULL, and a path as `at`
typedef struct
{
    QuerySink sink;
    const char *message;
    const char *name;
    const char *by;
    const char *at;
} BinaryReportCtx;

// one line of a report reported. The sentence gets the library, with its loader where it has one, as `{library}`.
// It also gets `at` as `{path}` and `name` as `{name}`
EMBED_INLINE void cli_report_line_print(const BinaryReportCtx *args)
{
    char library[PATH_MAX_LEN];
    VerbaLinea library_line = {library, EMBED_SIZEOF(library), 0ULL};
    if (args->by != EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "binary-report.library-loaded-by",
                                               .out = &library_line,
                                               .names = (const char *const[]){"library", "loader"},
                                               .values = (const char *const[]){args->name, args->by},
                                               .count = 2u});
    }
    else
    {
        mmgr_line_put(&library_line, args->name);
    }
    (void)mmgr_line_finish(&library_line);
    char line[PATH_MAX_LEN * 2u];
    VerbaLinea made = {line, EMBED_SIZEOF(line), 0ULL};
    command_line_message_put(&(MessageCfg){.id = args->message,
                                           .out = &made,
                                           .names = (const char *const[]){"library", "path", "name"},
                                           .values = (const char *const[]){library, args->at, args->name},
                                           .count = 3u});
    const unsigned long long length = mmgr_line_finish(&made);
    EMBED_CALL(args->sink.print, EachLineSizeCfg, .context = args->sink.context, .line = line, .size = length);
}

void cli_binary_report_print(const CliBinaryReportCfg *args)
{
    // each way that the reader finds a library, and the catalog ID of its sentence
    static const char *const s_found[CLI_FOUND_MISSING + 1u] = {
        [CLI_FOUND_ORIOR_PATH] = "binary-report.found-impero-path",
        [CLI_FOUND_SYSTEM_PATH] = "binary-report.found-system-path",
        [CLI_FOUND_MISSING] = "binary-report.not-found",
        [CLI_FOUND_DEBUG_RUNTIME] = "binary-report.debug-runtime",
        [CLI_FOUND_REDISTRIBUTABLE] = "binary-report.redistributable",
        [CLI_FOUND_BUILD_PATH] = "binary-report.build-rpath",
    };
    for (unsigned int at = 0u; at < args->report_read->libraries; at += 1u)
    {
        const CliLibrary *const one = &args->report_read->library[at];
        if ((one->found <= CLI_FOUND_MISSING) && (s_found[one->found] != EMBED_NULL))
        {
            EMBED_CALL(cli_report_line_print, BinaryReportCtx, .sink = args->sink, .message = s_found[one->found],
                       .name = one->name, .by = one->by, .at = one->has_at ? one->at : "");
        }
    }
    for (unsigned int at = 0u; at < args->report_read->build_paths; at += 1u)
    {
        EMBED_CALL(cli_report_line_print, BinaryReportCtx, .sink = args->sink, .message = "binary-report.build-path",
                   .name = args->report_read->build_path[at], .by = EMBED_NULL, .at = "");
    }
    if (args->report_read->has_glibc)
    {
        const char *const version =
            (cellul.starts(&(CatenaFinitaCfg){.src = args->report_read->glibc, .other = "GLIBC_", .cap = POOL_BYTES}))
                ? (args->report_read->glibc + 6)
                : args->report_read->glibc;
        EMBED_CALL(cli_report_line_print, BinaryReportCtx, .sink = args->sink, .message = "binary-report.glibc",
                   .name = version, .by = EMBED_NULL, .at = "");
    }
}

// What one call of cli_binary_print works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    CliBinaryReport report;
} CliBinaryPrintCell;

// cli_binary_print, working in `cell`
static int cli_binary_print_with(const CliBinaryPathOriorPathCountCfg *args, CliBinaryPrintCell *cell)
{
    QuerySink sink = args->sink;
    char err_buf[PATH_MAX_LEN];
    VerbaLinea err_msg = {err_buf, EMBED_SIZEOF(err_buf), 0ULL};
    const int read =
        EMBED_CALL(cli_binary_path_orior_path.read, CliBinaryPathOriorPathCfg, .path = args->path,
                   .orior_path = args->orior_path, .count = args->count, .report = &cell->report, .err_msg = &err_msg);
    if (read)
    {
        EMBED_CALL(cli_binary_report.report_print, CliBinaryReportCfg, .report_read = &cell->report, .sink = sink);
    }
    return read;
}

int cli_binary_print(const CliBinaryPathOriorPathCountCfg *args)
{
    CliBinaryPrintCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_executables_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = cli_binary_print_with(args, cell);
    g_platform_guard->buf_release(cell, g_executables_owner);
    return done;
}

int cli_binary_copy_adjacent(const CliBinaryPathCfg *args)
{
    char folder[PATH_MAX_LEN];
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = PATH_MAX_LEN});
    if (length == PATH_MAX_LEN)
    {
        command_line_message_put(&(MessageCfg){.id = "binary.path-too-long",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){args->path},
                                               .count = 1u});
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = folder, .src = args->path, .bytes = length + 1u});
    char *cut = folder + cellul.len(&(CatenaFinitaCfg){.src = folder, .cap = POOL_BYTES});
    cut = folder + EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = folder,
                              .at = (unsigned long long)(cut - folder), .set = "/\\");
    if (cut == folder)
    {
        mmgr_line_put(args->err_msg, command_line_message("binary-report.program-no-folder"));
        return 0;
    }
    cut[-1] = '\0';
    for (unsigned int at = 0u; at < args->report_read->libraries; at += 1u)
    {
        const CliLibrary *const one = &args->report_read->library[at];
        if (!one->has_at || ((one->found != CLI_FOUND_ORIOR_PATH) && (one->found != CLI_FOUND_SYSTEM_PATH)))
        {
            continue;
        }
        char to[PATH_MAX_LEN];
        VerbaLinea line = {to, EMBED_SIZEOF(to), 0ULL};
        mmgr_line_put(&line, folder);
        mmgr_line_ch(&line, '/');
        mmgr_line_put(&line, one->name);
        if ((mmgr_line_finish(&line) == 0ULL) ||
            !EMBED_CALL(query_from_internal.file_copy, QueryFromCtx, .from = one->at, .to = to))
        {
            command_line_message_put(&(MessageCfg){.id = "binary-report.cannot-copy",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"at"},
                                                   .values = (const char *const[]){one->at},
                                                   .count = 1u});
            return 0;
        }
        EMBED_CALL(args->copied, EachNameCfg, .context = args->context, .name = one->name);
    }
    return 1;
}
