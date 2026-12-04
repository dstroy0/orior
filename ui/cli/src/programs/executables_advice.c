// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// executables_advice.c: what the call can report of the cause of a failed build, where its lines show one that impero
// knows. Also what it can report of how a run of the program that a build made ended. On Windows, that is the codes
// that the system ends a program with when it cannot load its DLLs. Also a frozen Python program's module that is not
// in it. That is one that PyInstaller found nowhere, or one that the program imports by its name as it runs, which
// PyInstaller cannot see
#include "../command_line/callback_cfg.h"
#include "../messages/messages.h"
#include "../text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "executables_internal.h"

typedef struct
{
    QuerySink sink;
    const char *text;
    const CliRunLines *lines;
    const char *mark;
    const char *id;
    char *script;
} ExecutablesAdviceCtx;

// a line printed through `sink`
EMBED_INLINE void cli_print(const ExecutablesAdviceCtx *args)
{
    EMBED_CALL(args->sink.print, CliEachLineSizeCfg, .context = args->sink.context, .line = args->text,
               .size = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = CLI_POOL_BYTES}));
}

// whether a line of the build contains `mark`
EMBED_INLINE int cli_has(const ExecutablesAdviceCtx *args)
{
    const CliRunLines *lines = args->lines;
    const unsigned int count =
        EMBED_CALL(cli_runner_lines_index.lines_count, CliRunnerLinesIndexCfg, .lines_read = lines);
    const unsigned long long longest =
        EMBED_CALL(cli_runner_lines_index.lines_longest, CliRunnerLinesIndexCfg, .lines_read = lines);
    // each line read out of the run's rings into one temporary cell sized for the longest
    char *const read =
        (count != 0u) ? g_platform_guard->temporary_buf_alloc(longest + 1ULL, g_cli_executables_owner) : NULL;
    int found = 0;
    for (unsigned int at = 0u; !found && (read != NULL) && (at < count); at += 1u)
    {
        (void)EMBED_CALL(cli_runner_lines_index.lines_read, CliRunnerLinesIndexCfg, .lines_read = lines, .index = at,
                         .out = read, .capacity = longest + 1ULL);
        found = cellul.find(&(CatenaFinitaCfg){
                    .src = read, .cap = CLI_POOL_BYTES, .other = args->mark, .other_cap = CLI_POOL_BYTES}) != NULL;
    }
    g_platform_guard->persistent_buf_release(read, g_cli_executables_owner);
    return found;
}

// the script of an executable's job id into `script`, sized for CLI_PATH_MAX_LEN, and its name: NULL where the id
// is no executable's job's
EMBED_INLINE const char *cli_id_parts(const ExecutablesAdviceCtx *args)
{
    const char *const colon =
        EMBED_CALL(cli_text_byte.last, CliTextByteCfg, .text = args->id,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->id, .cap = CLI_POOL_BYTES}), .byte = ':');
    if ((!cellul.starts(&(CatenaFinitaCfg){.src = args->id, .other = "executable/", .cap = CLI_POOL_BYTES})) ||
        (colon == NULL) || (colon < (args->id + 11)))
    {
        return NULL;
    }
    VerbaLinea line = {args->script, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put_n(&line, args->id + 11, (unsigned long long)(colon - (args->id + 11)));
    mmgr_line_finish(&line);
    return colon + 1;
}

void cli_executables_advice(const CliExecutablesRootCfg *args)
{
    const CliRunLines *lines = args->lines;
    char script[CLI_PATH_MAX_LEN];
    if (EMBED_CALL(cli_id_parts, ExecutablesAdviceCtx, .id = args->id, .script = script) == NULL)
    {
        return;
    }
    const char *const base =
        (EMBED_CALL(cli_text_byte.last, CliTextByteCfg, .text = script,
                    .length_value = cellul.len(&(CatenaFinitaCfg){.src = script, .cap = CLI_POOL_BYTES}),
                    .byte = '/') != NULL)
            ? (EMBED_CALL(cli_text_byte.last, CliTextByteCfg, .text = script,
                          .length_value = cellul.len(&(CatenaFinitaCfg){.src = script, .cap = CLI_POOL_BYTES}),
                          .byte = '/') +
               1)
            : script;
    const unsigned int type =
        EMBED_CALL(cli_executables_name_out_folder_internal.type_get, CliExecutablesNameOutFolderCtx, .name = base);
    char print_buf[CLI_PATH_MAX_LEN * 2u];
    if ((type == CLI_TYPE_DOTNET) && (EMBED_CALL(cli_has, ExecutablesAdviceCtx, .lines = lines, .mark = "NU1100") ||
                                      EMBED_CALL(cli_has, ExecutablesAdviceCtx, .lines = lines, .mark = "NU1101")))
    {
        const char *const arguments[5] = {"nuget", "list", "source", "--format", "short"};
        CliRunResult *const run_result = cli_run_result_alloc();
        char why[CLI_PATH_MAX_LEN];
        VerbaLinea failed = {why, sizeof(why), 0ULL};
        const int list_entries =
            EMBED_CALL(cli_executables_name_internal.output, CliExecutablesNameCtx, .tool = "dotnet", .name = "dotnet",
                       .request = arguments, .count = 5u, .folder = NULL, .run_result = run_result, .err_msg = &failed);
        const char *from = run_result->out;
        unsigned long long length = run_result->out_size;
        EMBED_CALL(cli_executables_text_length_internal.scan_trim, CliExecutablesTextLengthCtx, .text_pointer = &from,
                   .length_pointer = &length);
        if (list_entries &&
            ((length == 0ULL) || (cellul.find(&(CatenaFinitaCfg){.src = run_result->out,
                                                                 .cap = CLI_POOL_BYTES,
                                                                 .other = "No sources found",
                                                                 .other_cap = CLI_POOL_BYTES}) != NULL)))
        {
            EMBED_CALL(cli_print, ExecutablesAdviceCtx, .sink = args->sink,
                       .text =
                           "NuGet has no package source to fetch the build's packages from; `dotnet nuget add source "
                           "https://api.nuget.org/v3/index.json -n nuget.org` adds nuget.org");
        }
        EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
    }
    if (type == CLI_TYPE_CARGO)
    {
        // the target that lacks Rust's standard library, as the line that reports so names it
        const char *target = NULL;
        unsigned long long target_length = 0ULL;
        const unsigned int count =
            EMBED_CALL(cli_runner_lines_index.lines_count, CliRunnerLinesIndexCfg, .lines_read = lines);
        const unsigned long long longest =
            EMBED_CALL(cli_runner_lines_index.lines_longest, CliRunnerLinesIndexCfg, .lines_read = lines);
        // each line read out of the run's rings into one temporary cell sized for the longest. The cell holds the
        // target's name until the call prints it
        char *const read =
            (count != 0u) ? g_platform_guard->temporary_buf_alloc(longest + 1ULL, g_cli_executables_owner) : NULL;
        for (unsigned int at = 0u; (target == NULL) && (read != NULL) && (at < count); at += 1u)
        {
            (void)EMBED_CALL(cli_runner_lines_index.lines_read, CliRunnerLinesIndexCfg, .lines_read = lines,
                             .index = at, .out = read, .capacity = longest + 1ULL);
            const char *const line = read;
            const char *const opened = cellul.find(
                &(CatenaFinitaCfg){.src = line, .cap = CLI_POOL_BYTES, .other = "the `", .other_cap = CLI_POOL_BYTES});
            if ((opened == NULL) || (cellul.find(&(CatenaFinitaCfg){.src = line,
                                                                    .cap = CLI_POOL_BYTES,
                                                                    .other = "target may not be installed",
                                                                    .other_cap = CLI_POOL_BYTES}) == NULL))
            {
                continue;
            }
            target = opened + 5;
            const char *const closed =
                cellul.chr(&(CatenaFinitaCfg){.src = target, .cap = CLI_POOL_BYTES, .byte = '`'});
            target_length = (closed != NULL) ? (unsigned long long)(closed - target)
                                             : cellul.len(&(CatenaFinitaCfg){.src = target, .cap = CLI_POOL_BYTES});
        }
        VerbaLinea line = {print_buf, sizeof(print_buf), 0ULL};
        if (target != NULL)
        {
            cli_message_put(&(CliMessageCfg){.id = "executables-advice.rust-target-missing",
                                             .out = &line,
                                             .names = (const char *const[]){"target"},
                                             .values = (const char *const[]){target},
                                             .sizes = (const unsigned long long[]){target_length},
                                             .count = 1u});
            mmgr_line_finish(&line);
            EMBED_CALL(cli_print, ExecutablesAdviceCtx, .sink = args->sink, .text = print_buf);
        }
        else if ((EMBED_CALL(cli_has, ExecutablesAdviceCtx, .lines = lines, .mark = "linker `") &&
                  (EMBED_CALL(cli_has, ExecutablesAdviceCtx, .lines = lines, .mark = "not found") ||
                   EMBED_CALL(cli_has, ExecutablesAdviceCtx, .lines = lines, .mark = "failed"))) ||
                 EMBED_CALL(cli_has, ExecutablesAdviceCtx, .lines = lines, .mark = "linking with `"))
        {
            EMBED_CALL(cli_print, ExecutablesAdviceCtx, .sink = args->sink,
                       .text =
                           "linking for the target chosen needs that system's linker: the musl targets link here with "
                           "rust-lld, and a Linux GNU or macOS target links with cargo-zigbuild where it is installed");
        }
        g_platform_guard->persistent_buf_release(read, g_cli_executables_owner);
    }
    if ((type == CLI_TYPE_PYINSTALLER) &&
        EMBED_CALL(cli_has, ExecutablesAdviceCtx, .lines = lines, .mark = "No module named PyInstaller"))
    {
        char python[CLI_PATH_MAX_LEN];
        char why[CLI_NAME_MAX_LEN];
        VerbaLinea failed = {why, sizeof(why), 0ULL};
        if (!EMBED_CALL(cli_executables_tool.program, CliExecutablesToolCfg, .tool = "python", .name = "python",
                        .path = python, .err_msg = &failed))
        {
            memor.cpy(
                &(MemoriaCfg){.dst = python,
                              .src = "python",
                              .bytes = cellul.len(&(CatenaFinitaCfg){.src = "python", .cap = CLI_POOL_BYTES}) + 1u});
        }
        VerbaLinea line = {print_buf, sizeof(print_buf), 0ULL};
        cli_message_put(&(CliMessageCfg){.id = "executables-advice.pyinstaller-missing",
                                         .out = &line,
                                         .names = (const char *const[]){"python"},
                                         .values = (const char *const[]){python},
                                         .count = 1u});
        mmgr_line_finish(&line);
        EMBED_CALL(cli_print, ExecutablesAdviceCtx, .sink = args->sink, .text = print_buf);
    }
}

char *cli_pyinstaller_warn(const CliExecutablesSpecCtx *args)
{
    if (!EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = args->spec,
                    .out = args->folder_out))
    {
        memor.cpy(&(MemoriaCfg){.dst = args->folder_out,
                                .src = ".",
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = ".", .cap = CLI_POOL_BYTES}) + 1u});
    }
    const char *base;
    if (EMBED_CALL(cli_text_byte.last, CliTextByteCfg, .text = args->spec,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->spec, .cap = CLI_POOL_BYTES}),
                   .byte = '/') != NULL)
    {
        base = EMBED_CALL(cli_text_byte.last, CliTextByteCfg, .text = args->spec,
                          .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->spec, .cap = CLI_POOL_BYTES}),
                          .byte = '/') +
               1;
    }
    else if (EMBED_CALL(cli_text_byte.last, CliTextByteCfg, .text = args->spec,
                        .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->spec, .cap = CLI_POOL_BYTES}),
                        .byte = '\\') != NULL)
    {
        base = EMBED_CALL(cli_text_byte.last, CliTextByteCfg, .text = args->spec,
                          .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->spec, .cap = CLI_POOL_BYTES}),
                          .byte = '\\') +
               1;
    }
    else
    {
        base = args->spec;
    }
    const char *dot = NULL;
    const unsigned long long dot_end =
        (base[0] != '\0')
            ? EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = base + 1,
                         .at = cellul.len(&(CatenaFinitaCfg){.src = base + 1, .cap = CLI_POOL_BYTES}), .set = ".")
            : 0ULL;
    dot = (dot_end != 0ULL) ? (base + dot_end) : NULL;
    char stem[CLI_NAME_MAX_LEN];
    VerbaLinea stemmed = {stem, sizeof(stem), 0ULL};
    mmgr_line_put_n(&stemmed, base,
                    (dot != NULL) ? (unsigned long long)(dot - base)
                                  : cellul.len(&(CatenaFinitaCfg){.src = base, .cap = CLI_POOL_BYTES}));
    mmgr_line_finish(&stemmed);
    char path[CLI_PATH_MAX_LEN];
    VerbaLinea line = {path, sizeof(path), 0ULL};
    mmgr_line_put(&line, args->folder_out);
    mmgr_line_put(&line, "/build/");
    mmgr_line_put(&line, stem);
    mmgr_line_put(&line, "/warn-");
    mmgr_line_put(&line, stem);
    mmgr_line_put(&line, ".txt");
    return (mmgr_line_finish(&line) != 0ULL)
               ? EMBED_CALL(cli_executables_walk_internal.text_alloc, CliExecutablesWalkCtx, .path = path)
               : NULL;
}

void cli_pyinstaller_missing(const CliExecutablesTextEachCtx *args)
{
    const char *text = args->text;
    static const char s_head[] = "missing module named ";
    static const char s_by[] = " - imported by ";
    for (const char *line = text; line[0] != '\0';)
    {
        const char *stop = line;
        stop += EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = stop, .at = 0ULL,
                           .size = cellul.len(&(CatenaFinitaCfg){.src = stop, .cap = CLI_POOL_BYTES}), .set = "\n");
        const char *const end = ((stop > line) && (stop[-1] == '\r')) ? (stop - 1) : stop;
        const unsigned long long length = (unsigned long long)(end - line);
        if ((length > (sizeof(s_head) - 1u)) &&
            (memor.cmp(&(MemoriaCfg){.src = line, .other = s_head, .bytes = sizeof(s_head) - 1u}) == 0))
        {
            const char *const rest = line + sizeof(s_head) - 1u;
            const char *by = rest;
            while (((by + sizeof(s_by) - 1u) <= end) &&
                   (memor.cmp(&(MemoriaCfg){.src = by, .other = s_by, .bytes = sizeof(s_by) - 1u}) != 0))
            {
                by += 1;
            }
            if ((by + sizeof(s_by) - 1u) <= end)
            {
                const char *module = rest;
                unsigned long long module_length = (unsigned long long)(by - rest);
                EMBED_CALL(cli_executables_text_length_internal.scan_trim, CliExecutablesTextLengthCtx,
                           .text_pointer = &module, .length_pointer = &module_length);
                {
                    const unsigned long long lead =
                        EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = module,
                                   .at = 0ULL, .size = module_length, .set = "'");
                    module += lead;
                    module_length -= lead;
                }
                module_length = EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg, .text = module,
                                           .at = module_length, .set = "'");
                const char *const importers = by + sizeof(s_by) - 1u;
                EMBED_CALL(args->each_callback, CliEachModuleImportersCfg, .context = args->context, .module = module,
                           .module_length = module_length, .importers = importers,
                           .importers_length = (unsigned long long)(end - importers));
            }
        }
        line = (stop[0] != '\0') ? (stop + 1) : stop;
    }
}

// A module looked for among those PyInstaller did not find: its name, or its first part, and whether it is one
typedef struct
{
    const char *module;
    unsigned long long length;
    const char *top;
    unsigned long long top_length;
    int found;
} CliUnfound;

static void cli_unfound_each(const CliEachModuleImportersCfg *args)
{
    CliUnfound *const unfound = (CliUnfound *)args->context;
    unfound->found =
        unfound->found ||
        ((args->module_length == unfound->length) &&
         (memor.cmp(&(MemoriaCfg){.src = args->module, .other = unfound->module, .bytes = args->module_length}) ==
          0)) ||
        ((args->module_length == unfound->top_length) &&
         (memor.cmp(&(MemoriaCfg){.src = args->module, .other = unfound->top, .bytes = args->module_length}) == 0));
}

// The fullest module name the Python files beside a spec write out in quotes that starts with `module`, as
// `importlib.import_module("email.mime.text")` does for `email.mime`
typedef struct
{
    const char *folder;
    const char *module;
    unsigned long long length;
    char best[CLI_NAME_MAX_LEN];
} CliFullest;

static void cli_fullest_each(const CliEachNameIsFolderCfg *args)
{
    const char *name = args->name;
    CliFullest *const fullest = (CliFullest *)args->context;
    const unsigned long long name_length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_POOL_BYTES});
    char path[CLI_PATH_MAX_LEN];
    if (args->is_folder || (name_length < 3ULL) ||
        (!cellul.eq(&(CatenaFinitaCfg){.src = name + name_length - 3ULL, .other = ".py", .cap = CLI_POOL_BYTES})) ||
        !EMBED_CALL(cli_executables_name_out_folder_internal.join, CliExecutablesNameOutFolderCtx,
                    .folder = fullest->folder, .name = name, .out = path))
    {
        return;
    }
    char *const text = EMBED_CALL(cli_executables_walk_internal.text_alloc, CliExecutablesWalkCtx, .path = path);
    if (text == NULL)
    {
        return;
    }
    static const char s_quotes[2] = {'"', '\''};
    for (unsigned int quote = 0u; quote < 2u; quote += 1u)
    {
        // the pieces between each opening quote and the one that closes it
        const char *at = cellul.chr(&(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES, .byte = s_quotes[quote]});
        while (at != NULL)
        {
            const char *const piece = at + 1;
            const char *const end =
                cellul.chr(&(CatenaFinitaCfg){.src = piece, .cap = CLI_POOL_BYTES, .byte = s_quotes[quote]});
            const unsigned long long length = (end != NULL)
                                                  ? (unsigned long long)(end - piece)
                                                  : cellul.len(&(CatenaFinitaCfg){.src = piece, .cap = CLI_POOL_BYTES});
            int named = 1;
            unsigned long long character = 0ULL;
            while (named && (character < length))
            {
                const char one = piece[character];
                // Explicit cast reads the byte as its code point
                named = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_ALPHA, .byte = (embed_u8)one}) ||
                        (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)one})) || (one == '_') ||
                        (one == '.') || ((unsigned char)one >= 0x80u);
                character += 1ULL;
            }
            const int starts =
                (length >= fullest->length) &&
                (memor.cmp(&(MemoriaCfg){.src = piece, .other = fullest->module, .bytes = fullest->length}) == 0) &&
                ((length == fullest->length) || (piece[fullest->length] == '.'));
            if (named && starts &&
                (length > cellul.len(&(CatenaFinitaCfg){.src = fullest->best, .cap = CLI_POOL_BYTES})))
            {
                VerbaLinea line = {fullest->best, sizeof(fullest->best), 0ULL};
                mmgr_line_put_n(&line, piece, length);
                mmgr_line_finish(&line);
            }
            at = (end != NULL)
                     ? cellul.chr(&(CatenaFinitaCfg){.src = end + 1, .cap = CLI_POOL_BYTES, .byte = s_quotes[quote]})
                     : NULL;
        }
    }
    g_platform_guard->persistent_buf_release(text, g_cli_executables_owner);
}

// What one call of cli_executables_run_result_advice works in, a cell of the temporary tier that the call takes and
// gives back
typedef struct
{
    CliFullest fullest;
} CliExecutablesRunResultAdviceCell;

// cli_executables_run_result_advice, working in `cell`
static void cli_executables_run_result_advice_with(const CliExecutablesRootCfg *args,
                                                   CliExecutablesRunResultAdviceCell *cell)
{
    const CliRunLines *lines = args->lines;
    char print_buf[CLI_PATH_MAX_LEN * 2u];
    const char *const reason = cli_executables_host.unstarted(args);
    if (reason != NULL)
    {
        VerbaLinea line = {print_buf, sizeof(print_buf), 0ULL};
        cli_message_put(&(CliMessageCfg){.id = "executables-advice.program-not-started",
                                         .out = &line,
                                         .names = (const char *const[]){"reason"},
                                         .values = (const char *const[]){reason},
                                         .count = 1u});
        mmgr_line_finish(&line);
        EMBED_CALL(cli_print, ExecutablesAdviceCtx, .sink = args->sink, .text = print_buf);
    }
    char spec[CLI_PATH_MAX_LEN];
    const unsigned long long spec_length =
        (EMBED_CALL(cli_id_parts, ExecutablesAdviceCtx, .id = args->id, .script = spec) != NULL)
            ? cellul.len(&(CatenaFinitaCfg){.src = spec, .cap = CLI_POOL_BYTES})
            : 0ULL;
    if ((spec_length < 5ULL) ||
        (!cellul.eq(&(CatenaFinitaCfg){.src = spec + spec_length - 5ULL, .other = ".spec", .cap = CLI_POOL_BYTES})))
    {
        return;
    }
    char path[CLI_PATH_MAX_LEN];
    char folder[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_executables_name_out_folder_internal.join, CliExecutablesNameOutFolderCtx, .folder = args->root,
               .name = spec, .out = path);
    char *const warned = EMBED_CALL(cli_executables_spec_internal.pyinstaller_warn, CliExecutablesSpecCtx, .spec = path,
                                    .folder_out = folder);
    const char *const warn = (warned != NULL) ? warned : "";
    const unsigned int count =
        EMBED_CALL(cli_runner_lines_index.lines_count, CliRunnerLinesIndexCfg, .lines_read = lines);
    const unsigned long long longest =
        EMBED_CALL(cli_runner_lines_index.lines_longest, CliRunnerLinesIndexCfg, .lines_read = lines);
    // each line read out of the run's rings into one temporary cell sized for the longest
    char *const read =
        (count != 0u) ? g_platform_guard->temporary_buf_alloc(longest + 1ULL, g_cli_executables_owner) : NULL;
    for (unsigned int at = 0u; (read != NULL) && (at < count); at += 1u)
    {
        (void)EMBED_CALL(cli_runner_lines_index.lines_read, CliRunnerLinesIndexCfg, .lines_read = lines, .index = at,
                         .out = read, .capacity = longest + 1ULL);
        const char *const rest = cellul.find(&(CatenaFinitaCfg){
            .src = read, .cap = CLI_POOL_BYTES, .other = "No module named ", .other_cap = CLI_POOL_BYTES});
        if (rest == NULL)
        {
            continue;
        }
        const char *module = rest + 16;
        unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = module, .cap = CLI_POOL_BYTES});
        EMBED_CALL(cli_executables_text_length_internal.scan_trim, CliExecutablesTextLengthCtx, .text_pointer = &module,
                   .length_pointer = &length);
        {
            const unsigned long long lead = EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg,
                                                       .text = module, .at = 0ULL, .size = length, .set = "'");
            module += lead;
            length -= lead;
        }
        length = EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg, .text = module, .at = length,
                            .set = "'");
        {
            const unsigned long long lead = EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg,
                                                       .text = module, .at = 0ULL, .size = length, .set = "\"");
            module += lead;
            length -= lead;
        }
        length = EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg, .text = module, .at = length,
                            .set = "\"");
        if (length == 0ULL)
        {
            continue;
        }
        unsigned long long top = 0ULL;
        top = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = module, .at = top,
                         .size = length, .set = ".");
        CliUnfound unfound = {module, length, module, top, 0};
        EMBED_CALL(cli_executables_text_each_internal.pyinstaller_missing, CliExecutablesTextEachCtx, .text = warn,
                   .each_callback = cli_unfound_each, .context = &unfound);
        VerbaLinea line = {print_buf, sizeof(print_buf), 0ULL};
        if (unfound.found)
        {
            mmgr_line_put_n(&line, module, length);
            mmgr_line_put(&line,
                          " is not in the frozen program: PyInstaller found it nowhere in the Python that ran it; "
                          "install it there and build again");
        }
        else
        {
            cell->fullest.folder = folder;
            cell->fullest.module = module;
            cell->fullest.length = length;
            VerbaLinea best = {cell->fullest.best, sizeof(cell->fullest.best), 0ULL};
            mmgr_line_put_n(&best, module, length);
            mmgr_line_finish(&best);
            EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = folder,
                       .each = cli_fullest_each, .context_bytess = &cell->fullest);
            cli_message_put(&(CliMessageCfg){.id = "executables-advice.module-frozen-program-imports",
                                             .out = &line,
                                             .names = (const char *const[]){"best", "spec"},
                                             .values = (const char *const[]){cell->fullest.best, spec},
                                             .count = 2u});
        }
        mmgr_line_finish(&line);
        EMBED_CALL(cli_print, ExecutablesAdviceCtx, .sink = args->sink, .text = print_buf);
    }
    g_platform_guard->persistent_buf_release(read, g_cli_executables_owner);
    g_platform_guard->persistent_buf_release(warned, g_cli_executables_owner);
}

void cli_executables_run_result_advice(const CliExecutablesRootCfg *args)
{
    CliExecutablesRunResultAdviceCell *const cell =
        g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_cli_executables_owner);
    if (cell == NULL)
    {
        return;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    cli_executables_run_result_advice_with(args, cell);
    g_platform_guard->persistent_buf_release(cell, g_cli_executables_owner);
}
