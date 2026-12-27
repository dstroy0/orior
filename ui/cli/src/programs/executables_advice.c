// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// executables_advice.c: what the call can report of the cause of a failed build, where its lines show one that impero
// knows. Also what it can report of how a run of the program that a build made ended. On Windows, that is the codes
// that the system ends a program with when it cannot load its DLLs. Also a frozen Python program's module that is not
// in it. That is one that PyInstaller found nowhere, or one that the program imports by its name as it runs, which
// PyInstaller cannot see
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/develop/executables/executables_internal.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"

typedef struct
{
    QuerySink sink;
    const char *text;
    const RunLines *lines;
    const char *mark;
    const char *id;
    char *script;
} ExecutablesAdviceCtx;

// a line printed through `sink`
EMBED_INLINE void cli_print(const ExecutablesAdviceCtx *args)
{
    EMBED_CALL(args->sink.print, EachLineSizeCfg, .context = args->sink.context, .line = args->text,
               .size = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES}));
}

// whether a line of the build contains `mark`
EMBED_INLINE int cli_has(const ExecutablesAdviceCtx *args)
{
    const RunLines *lines = args->lines;
    const unsigned int count = EMBED_CALL(runner_lines_index.lines_count, RunnerLinesIndexCfg, .lines_read = lines);
    const unsigned long long longest =
        EMBED_CALL(runner_lines_index.lines_longest, RunnerLinesIndexCfg, .lines_read = lines);
    // each line read out of the run's rings into one temporary cell sized for the longest
    char *const read =
        (count != 0u) ? g_platform_guard->temporary_buf_alloc(longest + 1ULL, g_executables_owner) : EMBED_NULL;
    int found = 0;
    for (unsigned int at = 0u; !found && (read != EMBED_NULL) && (at < count); at += 1u)
    {
        (void)EMBED_CALL(runner_lines_index.lines_read, RunnerLinesIndexCfg, .lines_read = lines, .index = at,
                         .out = read, .capacity = longest + 1ULL);
        found = cellul.find(&(CatenaFinitaCfg){
                    .src = read, .cap = POOL_BYTES, .other = args->mark, .other_cap = POOL_BYTES}) != EMBED_NULL;
    }
    g_platform_guard->buf_release(read, g_executables_owner);
    return found;
}

// the script of an executable's job id into `script`, sized for PATH_MAX_LEN, and its name: EMBED_NULL where the id
// is no executable's job's
EMBED_INLINE const char *cli_id_parts(const ExecutablesAdviceCtx *args)
{
    const char *const colon =
        EMBED_CALL(text_byte.last, TextByteCfg, .text = args->id,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->id, .cap = POOL_BYTES}), .byte = ':');
    if ((!cellul.starts(&(CatenaFinitaCfg){.src = args->id, .other = "executable/", .cap = POOL_BYTES})) ||
        (colon == EMBED_NULL) || (colon < (args->id + 11)))
    {
        return EMBED_NULL;
    }
    VerbaLinea line = {args->script, PATH_MAX_LEN, 0ULL};
    mmgr_line_put_n(&line, args->id + 11, (unsigned long long)(colon - (args->id + 11)));
    mmgr_line_finish(&line);
    return colon + 1;
}

void executables_advice(const ExecutablesRootCfg *args)
{
    const RunLines *lines = args->lines;
    char script[PATH_MAX_LEN];
    if (EMBED_CALL(cli_id_parts, ExecutablesAdviceCtx, .id = args->id, .script = script) == EMBED_NULL)
    {
        return;
    }
    const char *const base =
        (EMBED_CALL(text_byte.last, TextByteCfg, .text = script,
                    .length_value = cellul.len(&(CatenaFinitaCfg){.src = script, .cap = POOL_BYTES}),
                    .byte = '/') != EMBED_NULL)
            ? (EMBED_CALL(text_byte.last, TextByteCfg, .text = script,
                          .length_value = cellul.len(&(CatenaFinitaCfg){.src = script, .cap = POOL_BYTES}),
                          .byte = '/') +
               1)
            : script;
    const unsigned int type =
        EMBED_CALL(executables_name_out_folder_internal.type_get, ExecutablesNameOutFolderCtx, .name = base);
    char print_buf[PATH_MAX_LEN * 2u];
    if ((type == TYPE_DOTNET) && (EMBED_CALL(cli_has, ExecutablesAdviceCtx, .lines = lines, .mark = "NU1100") ||
                                  EMBED_CALL(cli_has, ExecutablesAdviceCtx, .lines = lines, .mark = "NU1101")))
    {
        const char *const arguments[5] = {"nuget", "list", "source", "--format", "short"};
        RunResult *const run_result = run_result_alloc();
        char why[PATH_MAX_LEN];
        VerbaLinea failed = {why, EMBED_SIZEOF(why), 0ULL};
        const int list_entries = EMBED_CALL(executables_name_internal.output, ExecutablesNameCtx, .tool = "dotnet",
                                            .name = "dotnet", .request = arguments, .count = 5u, .folder = EMBED_NULL,
                                            .run_result = run_result, .err_msg = &failed);
        const char *from = run_result->out;
        unsigned long long length = run_result->out_size;
        EMBED_CALL(executables_text_length_internal.scan_trim, ExecutablesTextLengthCtx, .text_pointer = &from,
                   .length_pointer = &length);
        if (list_entries &&
            ((length == 0ULL) ||
             (cellul.find(&(CatenaFinitaCfg){
                  .src = run_result->out, .cap = POOL_BYTES, .other = "No sources found", .other_cap = POOL_BYTES}) !=
              EMBED_NULL)))
        {
            EMBED_CALL(cli_print, ExecutablesAdviceCtx, .sink = args->sink,
                       .text = command_line_message("executables-advice.nuget-no-source"));
        }
        EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    }
    if (type == TYPE_CARGO)
    {
        // the target that lacks Rust's standard library, as the line that reports so names it
        const char *target = EMBED_NULL;
        unsigned long long target_length = 0ULL;
        const unsigned int count = EMBED_CALL(runner_lines_index.lines_count, RunnerLinesIndexCfg, .lines_read = lines);
        const unsigned long long longest =
            EMBED_CALL(runner_lines_index.lines_longest, RunnerLinesIndexCfg, .lines_read = lines);
        // each line read out of the run's rings into one temporary cell sized for the longest. The cell holds the
        // target's name until the call prints it
        char *const read =
            (count != 0u) ? g_platform_guard->temporary_buf_alloc(longest + 1ULL, g_executables_owner) : EMBED_NULL;
        for (unsigned int at = 0u; (target == EMBED_NULL) && (read != EMBED_NULL) && (at < count); at += 1u)
        {
            (void)EMBED_CALL(runner_lines_index.lines_read, RunnerLinesIndexCfg, .lines_read = lines, .index = at,
                             .out = read, .capacity = longest + 1ULL);
            const char *const line = read;
            const char *const opened = cellul.find(
                &(CatenaFinitaCfg){.src = line, .cap = POOL_BYTES, .other = "the `", .other_cap = POOL_BYTES});
            if ((opened == EMBED_NULL) || (cellul.find(&(CatenaFinitaCfg){.src = line,
                                                                          .cap = POOL_BYTES,
                                                                          .other = "target may not be installed",
                                                                          .other_cap = POOL_BYTES}) == EMBED_NULL))
            {
                continue;
            }
            target = opened + 5;
            const char *const closed = cellul.chr(&(CatenaFinitaCfg){.src = target, .cap = POOL_BYTES, .byte = '`'});
            target_length = (closed != EMBED_NULL) ? (unsigned long long)(closed - target)
                                                   : cellul.len(&(CatenaFinitaCfg){.src = target, .cap = POOL_BYTES});
        }
        VerbaLinea line = {print_buf, EMBED_SIZEOF(print_buf), 0ULL};
        if (target != EMBED_NULL)
        {
            command_line_message_put(&(MessageCfg){.id = "executables-advice.rust-target-missing",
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
                       .text = command_line_message("executables-advice.cross-linker"));
        }
        g_platform_guard->buf_release(read, g_executables_owner);
    }
    if ((type == TYPE_PYINSTALLER) &&
        EMBED_CALL(cli_has, ExecutablesAdviceCtx, .lines = lines, .mark = "No module named PyInstaller"))
    {
        char python[PATH_MAX_LEN];
        char why[NAME_MAX_LEN];
        VerbaLinea failed = {why, EMBED_SIZEOF(why), 0ULL};
        if (!EMBED_CALL(executables_tool.program, ExecutablesToolCfg, .tool = "python", .name = "python",
                        .path = python, .err_msg = &failed))
        {
            memor.cpy(&(MemoriaCfg){.dst = python,
                                    .src = "python",
                                    .bytes = cellul.len(&(CatenaFinitaCfg){.src = "python", .cap = POOL_BYTES}) + 1u});
        }
        VerbaLinea line = {print_buf, EMBED_SIZEOF(print_buf), 0ULL};
        command_line_message_put(&(MessageCfg){.id = "executables-advice.pyinstaller-missing",
                                               .out = &line,
                                               .names = (const char *const[]){"python"},
                                               .values = (const char *const[]){python},
                                               .count = 1u});
        mmgr_line_finish(&line);
        EMBED_CALL(cli_print, ExecutablesAdviceCtx, .sink = args->sink, .text = print_buf);
    }
}

char *executables_pyinstaller_warn(const ExecutablesSpecCtx *args)
{
    if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = args->spec, .out = args->folder_out))
    {
        memor.cpy(&(MemoriaCfg){.dst = args->folder_out,
                                .src = ".",
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = ".", .cap = POOL_BYTES}) + 1u});
    }
    const char *base;
    if (EMBED_CALL(text_byte.last, TextByteCfg, .text = args->spec,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->spec, .cap = POOL_BYTES}),
                   .byte = '/') != EMBED_NULL)
    {
        base = EMBED_CALL(text_byte.last, TextByteCfg, .text = args->spec,
                          .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->spec, .cap = POOL_BYTES}),
                          .byte = '/') +
               1;
    }
    else if (EMBED_CALL(text_byte.last, TextByteCfg, .text = args->spec,
                        .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->spec, .cap = POOL_BYTES}),
                        .byte = '\\') != EMBED_NULL)
    {
        base = EMBED_CALL(text_byte.last, TextByteCfg, .text = args->spec,
                          .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->spec, .cap = POOL_BYTES}),
                          .byte = '\\') +
               1;
    }
    else
    {
        base = args->spec;
    }
    const char *dot = EMBED_NULL;
    const unsigned long long dot_end =
        (base[0] != '\0')
            ? EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = base + 1,
                         .at = cellul.len(&(CatenaFinitaCfg){.src = base + 1, .cap = POOL_BYTES}), .set = ".")
            : 0ULL;
    dot = (dot_end != 0ULL) ? (base + dot_end) : EMBED_NULL;
    char stem[NAME_MAX_LEN];
    VerbaLinea stemmed = {stem, EMBED_SIZEOF(stem), 0ULL};
    mmgr_line_put_n(&stemmed, base,
                    (dot != EMBED_NULL) ? (unsigned long long)(dot - base)
                                        : cellul.len(&(CatenaFinitaCfg){.src = base, .cap = POOL_BYTES}));
    mmgr_line_finish(&stemmed);
    char path[PATH_MAX_LEN];
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&line, args->folder_out);
    mmgr_line_put(&line, "/build/");
    mmgr_line_put(&line, stem);
    mmgr_line_put(&line, "/warn-");
    mmgr_line_put(&line, stem);
    mmgr_line_put(&line, ".txt");
    return (mmgr_line_finish(&line) != 0ULL)
               ? EMBED_CALL(executables_walk_internal.text_alloc, ExecutablesWalkCtx, .path = path)
               : EMBED_NULL;
}

void executables_pyinstaller_missing(const ExecutablesTextEachCtx *args)
{
    const char *text = args->text;
    static const char s_head[] = "missing module named ";
    static const char s_by[] = " - imported by ";
    for (const char *line = text; line[0] != '\0';)
    {
        const char *stop = line;
        stop += EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = stop, .at = 0ULL,
                           .size = cellul.len(&(CatenaFinitaCfg){.src = stop, .cap = POOL_BYTES}), .set = "\n");
        const char *const end = ((stop > line) && (stop[-1] == '\r')) ? (stop - 1) : stop;
        const unsigned long long length = (unsigned long long)(end - line);
        if ((length > (EMBED_SIZEOF(s_head) - 1u)) &&
            (memor.cmp(&(MemoriaCfg){.src = line, .other = s_head, .bytes = EMBED_SIZEOF(s_head) - 1u}) == 0))
        {
            const char *const rest = line + EMBED_SIZEOF(s_head) - 1u;
            const char *by = rest;
            while (((by + EMBED_SIZEOF(s_by) - 1u) <= end) &&
                   (memor.cmp(&(MemoriaCfg){.src = by, .other = s_by, .bytes = EMBED_SIZEOF(s_by) - 1u}) != 0))
            {
                by += 1;
            }
            if ((by + EMBED_SIZEOF(s_by) - 1u) <= end)
            {
                const char *module = rest;
                unsigned long long module_length = (unsigned long long)(by - rest);
                EMBED_CALL(executables_text_length_internal.scan_trim, ExecutablesTextLengthCtx,
                           .text_pointer = &module, .length_pointer = &module_length);
                {
                    const unsigned long long lead =
                        EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = module, .at = 0ULL,
                                   .size = module_length, .set = "'");
                    module += lead;
                    module_length -= lead;
                }
                module_length = EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = module,
                                           .at = module_length, .set = "'");
                const char *const importers = by + EMBED_SIZEOF(s_by) - 1u;
                EMBED_CALL(args->each_callback, EachModuleImportersCfg, .context = args->context, .module = module,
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

static void cli_unfound_each(const EachModuleImportersCfg *args)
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
    char best[NAME_MAX_LEN];
} CliFullest;

static void cli_fullest_each(const EachNameIsFolderCfg *args)
{
    const char *name = args->name;
    CliFullest *const fullest = (CliFullest *)args->context;
    const unsigned long long name_length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES});
    char path[PATH_MAX_LEN];
    if (args->is_folder || (name_length < 3ULL) ||
        (!cellul.eq(&(CatenaFinitaCfg){.src = name + name_length - 3ULL, .other = ".py", .cap = POOL_BYTES})) ||
        !EMBED_CALL(executables_name_out_folder_internal.join, ExecutablesNameOutFolderCtx, .folder = fullest->folder,
                    .name = name, .out = path))
    {
        return;
    }
    char *const text = EMBED_CALL(executables_walk_internal.text_alloc, ExecutablesWalkCtx, .path = path);
    if (text == EMBED_NULL)
    {
        return;
    }
    static const char s_quotes[2] = {'"', '\''};
    for (unsigned int quote = 0u; quote < 2u; quote += 1u)
    {
        // the pieces between each opening quote and the one that closes it
        const char *at = cellul.chr(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES, .byte = s_quotes[quote]});
        while (at != EMBED_NULL)
        {
            const char *const piece = at + 1;
            const char *const end =
                cellul.chr(&(CatenaFinitaCfg){.src = piece, .cap = POOL_BYTES, .byte = s_quotes[quote]});
            const unsigned long long length = (end != EMBED_NULL)
                                                  ? (unsigned long long)(end - piece)
                                                  : cellul.len(&(CatenaFinitaCfg){.src = piece, .cap = POOL_BYTES});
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
            if (named && starts && (length > cellul.len(&(CatenaFinitaCfg){.src = fullest->best, .cap = POOL_BYTES})))
            {
                VerbaLinea line = {fullest->best, EMBED_SIZEOF(fullest->best), 0ULL};
                mmgr_line_put_n(&line, piece, length);
                mmgr_line_finish(&line);
            }
            at = (end != EMBED_NULL)
                     ? cellul.chr(&(CatenaFinitaCfg){.src = end + 1, .cap = POOL_BYTES, .byte = s_quotes[quote]})
                     : EMBED_NULL;
        }
    }
    g_platform_guard->buf_release(text, g_executables_owner);
}

// What one call of executables_run_result_advice works in, a cell of the temporary tier that the call takes and
// gives back
typedef struct
{
    CliFullest fullest;
} CliExecutablesRunResultAdviceCell;

// executables_run_result_advice, working in `cell`
static void cli_executables_run_result_advice_with(const ExecutablesRootCfg *args,
                                                   CliExecutablesRunResultAdviceCell *cell)
{
    const RunLines *lines = args->lines;
    char print_buf[PATH_MAX_LEN * 2u];
    const char *const reason = executables_host.unstarted(args);
    if (reason != EMBED_NULL)
    {
        VerbaLinea line = {print_buf, EMBED_SIZEOF(print_buf), 0ULL};
        command_line_message_put(&(MessageCfg){.id = "executables-advice.program-not-started",
                                               .out = &line,
                                               .names = (const char *const[]){"reason"},
                                               .values = (const char *const[]){reason},
                                               .count = 1u});
        mmgr_line_finish(&line);
        EMBED_CALL(cli_print, ExecutablesAdviceCtx, .sink = args->sink, .text = print_buf);
    }
    char spec[PATH_MAX_LEN];
    const unsigned long long spec_length =
        (EMBED_CALL(cli_id_parts, ExecutablesAdviceCtx, .id = args->id, .script = spec) != EMBED_NULL)
            ? cellul.len(&(CatenaFinitaCfg){.src = spec, .cap = POOL_BYTES})
            : 0ULL;
    if ((spec_length < 5ULL) ||
        (!cellul.eq(&(CatenaFinitaCfg){.src = spec + spec_length - 5ULL, .other = ".spec", .cap = POOL_BYTES})))
    {
        return;
    }
    char path[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    EMBED_CALL(executables_name_out_folder_internal.join, ExecutablesNameOutFolderCtx, .folder = args->root,
               .name = spec, .out = path);
    char *const warned =
        EMBED_CALL(executables_spec_internal.pyinstaller_warn, ExecutablesSpecCtx, .spec = path, .folder_out = folder);
    const char *const warn = (warned != EMBED_NULL) ? warned : "";
    const unsigned int count = EMBED_CALL(runner_lines_index.lines_count, RunnerLinesIndexCfg, .lines_read = lines);
    const unsigned long long longest =
        EMBED_CALL(runner_lines_index.lines_longest, RunnerLinesIndexCfg, .lines_read = lines);
    // each line read out of the run's rings into one temporary cell sized for the longest
    char *const read =
        (count != 0u) ? g_platform_guard->temporary_buf_alloc(longest + 1ULL, g_executables_owner) : EMBED_NULL;
    for (unsigned int at = 0u; (read != EMBED_NULL) && (at < count); at += 1u)
    {
        (void)EMBED_CALL(runner_lines_index.lines_read, RunnerLinesIndexCfg, .lines_read = lines, .index = at,
                         .out = read, .capacity = longest + 1ULL);
        const char *const rest = cellul.find(
            &(CatenaFinitaCfg){.src = read, .cap = POOL_BYTES, .other = "No module named ", .other_cap = POOL_BYTES});
        if (rest == EMBED_NULL)
        {
            continue;
        }
        const char *module = rest + 16;
        unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = module, .cap = POOL_BYTES});
        EMBED_CALL(executables_text_length_internal.scan_trim, ExecutablesTextLengthCtx, .text_pointer = &module,
                   .length_pointer = &length);
        {
            const unsigned long long lead = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg,
                                                       .text = module, .at = 0ULL, .size = length, .set = "'");
            module += lead;
            length -= lead;
        }
        length =
            EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = module, .at = length, .set = "'");
        {
            const unsigned long long lead = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg,
                                                       .text = module, .at = 0ULL, .size = length, .set = "\"");
            module += lead;
            length -= lead;
        }
        length =
            EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = module, .at = length, .set = "\"");
        if (length == 0ULL)
        {
            continue;
        }
        unsigned long long top = 0ULL;
        top = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = module, .at = top, .size = length,
                         .set = ".");
        CliUnfound unfound = {module, length, module, top, 0};
        EMBED_CALL(executables_text_each_internal.pyinstaller_missing, ExecutablesTextEachCtx, .text = warn,
                   .each_callback = cli_unfound_each, .context = &unfound);
        VerbaLinea line = {print_buf, EMBED_SIZEOF(print_buf), 0ULL};
        if (unfound.found)
        {
            command_line_message_put(&(MessageCfg){.id = "executables-advice.module-missing",
                                                   .out = &line,
                                                   .names = (const char *const[]){"module"},
                                                   .values = (const char *const[]){module},
                                                   .sizes = (const unsigned long long[]){length},
                                                   .count = 1u});
        }
        else
        {
            cell->fullest.folder = folder;
            cell->fullest.module = module;
            cell->fullest.length = length;
            VerbaLinea best = {cell->fullest.best, EMBED_SIZEOF(cell->fullest.best), 0ULL};
            mmgr_line_put_n(&best, module, length);
            mmgr_line_finish(&best);
            EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = folder,
                       .each = cli_fullest_each, .context_bytess = &cell->fullest);
            command_line_message_put(&(MessageCfg){.id = "executables-advice.module-frozen-program-imports",
                                                   .out = &line,
                                                   .names = (const char *const[]){"best", "spec"},
                                                   .values = (const char *const[]){cell->fullest.best, spec},
                                                   .count = 2u});
        }
        mmgr_line_finish(&line);
        EMBED_CALL(cli_print, ExecutablesAdviceCtx, .sink = args->sink, .text = print_buf);
    }
    g_platform_guard->buf_release(read, g_executables_owner);
    g_platform_guard->buf_release(warned, g_executables_owner);
}

void executables_run_result_advice(const ExecutablesRootCfg *args)
{
    CliExecutablesRunResultAdviceCell *const cell =
        g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_executables_owner);
    if (cell == EMBED_NULL)
    {
        return;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    cli_executables_run_result_advice_with(args, cell);
    g_platform_guard->buf_release(cell, g_executables_owner);
}
