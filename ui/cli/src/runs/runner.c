// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// runner.c: the programs that a job's steps run, and a step's command made from its arguments and the given values.
// Also the line that the window shows for it, and whether values suit a job
#include "runner.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../toolchains/toolchains.h"
#include "../command_line/cli_internal.h"

void cli_command_begin(const CliRunnerCfg *args)
{
    args->command->words.count = 0u;
    args->command->words.used = 0u;
    args->command->words.full = 0;
    args->command->words.word_text[0] = NULL;
    args->command->has_folder = 0;
    args->command->folder[0] = '\0';
    args->command->settings = 0u;
    args->command->used = 0u;
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &args->command->words,
               .word_text = args->program);
}

void cli_command_word(const CliRunnerCommandWordCfg *args)
{
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &args->command->words,
               .word_text = args->word_text);
}

typedef struct
{
    CliCommand *command;
    const char *text;
    const char *name;
    char *path;
    char character;
    const char *variable;
    char *text_out;
    embed_word capacity;
    CliWords *words;
    const CliValues *values;
    const char *key;
} RunnerCtx;
// a text stored among the command's: where it starts, NULL where it does not fit
EMBED_INLINE const char *cli_text_store(const RunnerCtx *args)
{
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = CLI_POOL_BYTES}) + 1ULL;
    if ((args->command->used + size) > CLI_COMMAND_TEXT)
    {
        args->command->words.full = 1;
        return NULL;
    }
    char *const at = args->command->text + args->command->used;
    memor.cpy(&(MemoriaCfg){.dst = at, .src = args->text, .bytes = size});
    // the texts are below CLI_COMMAND_TEXT
    args->command->used += (unsigned int)size;
    return at;
}

void cli_command_set(const CliRunnerCommandNameCfg *args)
{
    const char *value = args->value;
    for (unsigned int at = 0u; at < args->command->settings; at += 1u)
    {
        if (cellul.eq(
                &(CatenaFinitaCfg){.src = args->command->setting[at].name, .other = args->name, .cap = CLI_POOL_BYTES}))
        {
            args->command->setting[at].value =
                (value != NULL) ? EMBED_CALL(cli_text_store, RunnerCtx, .command = args->command, .text = value) : NULL;
            return;
        }
    }
    if (args->command->settings >= CLI_COMMAND_SETTINGS)
    {
        args->command->words.full = 1;
        return;
    }
    const PlatformSetting setting = {
        EMBED_CALL(cli_text_store, RunnerCtx, .command = args->command, .text = args->name),
        (value != NULL) ? EMBED_CALL(cli_text_store, RunnerCtx, .command = args->command, .text = value) : NULL};
    args->command->setting[args->command->settings] = setting;
    args->command->settings += (setting.name != NULL) ? 1u : 0u;
}

int cli_command_sets(const CliRunnerNameCommandCfg *args)
{
    for (unsigned int at = 0u; at < args->command_read->settings; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){
                .src = args->command_read->setting[at].name, .other = args->name, .cap = CLI_POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

void cli_command_folder(const CliRunnerCommandFolderCfg *args)
{
    memor.cpy(&(MemoriaCfg){.dst = args->command->folder,
                            .src = args->folder,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->folder, .cap = CLI_POOL_BYTES}) + 1u});
    args->command->has_folder = 1;
}

void cli_lines_clear(const CliRunLinesCfg *args)
{
    (void)anularis.init(&(AnularisCfg){
        .ring = &args->lines->text, .buf = args->lines->text_bytes, .capacity = CLI_LINES_TEXT, .segment_count = 1u});
    (void)anularis.init(&(AnularisCfg){.ring = &args->lines->line,
                                       .buf = (embed_u8 *)(void *)args->lines->line_bytes,
                                       .capacity = (unsigned long long)CLI_LINES_MAX * sizeof(CliRunnerLine),
                                       .segment_count = CLI_LINES_MAX,
                                       .segment_bytes = sizeof(CliRunnerLine)});
    args->lines->text_put = 0u;
    args->lines->text_taken = 0u;
    args->lines->positioned = 1;
}

void cli_lines_append(const CliRunnerLinesCfg *args)
{
    CliRunLines *const lines = args->lines;
    // the text ring keeps one byte back. Thus a line fills it at max less that byte
    if (args->length >= CLI_LINES_TEXT)
    {
        return;
    }
    if (!lines->positioned)
    {
        cli_lines_clear(&(CliRunLinesCfg){.lines = lines});
    }
    // the oldest lines let go until the rings have the room: a line's record released and its bytes consumed
    while ((anularis.seg_inflight(&(AnularisCfg){.ring = &lines->line}) != 0u) &&
           ((anularis.seg_inflight(&(AnularisCfg){.ring = &lines->line}) == CLI_LINES_MAX) ||
            (anularis.vacant(&(AnularisCfg){.ring = &lines->text}) < args->length)))
    {
        size_t front = 0u;
        (void)anularis.seg_front(&(AnularisCfg){.ring = &lines->line, .out_index = &front});
        const unsigned int oldest = lines->line_bytes[front].length;
        anularis.consume(&(AnularisCfg){.ring = &lines->text, .bytes = oldest});
        lines->text_taken += oldest;
        anularis.seg_release(&(AnularisCfg){.ring = &lines->line});
    }
    const unsigned int start = lines->text_put;
    (void)anularis.put(
        &(AnularisCfg){.ring = &lines->text, .src = (const embed_u8 *)(const void *)args->text, .bytes = args->length});
    // a line is below CLI_LINES_TEXT, checked above
    lines->text_put += (unsigned int)args->length;
    size_t segment = 0u;
    (void)anularis.seg_next(&(AnularisCfg){.ring = &lines->line, .out_index = &segment});
    lines->line_bytes[segment] = (CliRunnerLine){start, (unsigned int)args->length};
    anularis.seg_publish(&(AnularisCfg){.ring = &lines->line});
}

unsigned int cli_lines_count(const CliRunnerLinesIndexCfg *args)
{
    // the lines in flight are at max CLI_LINES_MAX, inside an unsigned int; the ring's entries take the ring's
    // address unqualified, and a count moves nothing
    return args->lines_read->positioned
               ? (unsigned int)anularis.seg_inflight(&(AnularisCfg){.ring = &((CliRunLines *)args->lines_read)->line})
               : 0u;
}

// the record of the line `index` past the oldest: the segment that far past the line ring's front
EMBED_INLINE CliRunnerLine cli_lines_record(const CliRunnerLinesIndexCfg *args)
{
    // the ring's entries take the ring's address unqualified, and a front read moves nothing
    CliRunLines *const lines = (CliRunLines *)args->lines_read;
    size_t front = 0u;
    (void)anularis.seg_front(&(AnularisCfg){.ring = &lines->line, .out_index = &front});
    return lines->line_bytes[MMGR_RING_WRAP(front + args->index, CLI_LINES_MAX)];
}

unsigned long long cli_lines_longest(const CliRunnerLinesIndexCfg *args)
{
    const unsigned int count = cli_lines_count(args);
    unsigned long long longest = 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const CliRunnerLine line =
            EMBED_CALL(cli_lines_record, CliRunnerLinesIndexCfg, .lines_read = args->lines_read, .index = at);
        longest = (line.length > longest) ? line.length : longest;
    }
    return longest;
}

unsigned long long cli_lines_read(const CliRunnerLinesIndexCfg *args)
{
    // the ring's entries take the ring's address unqualified, and a peek moves nothing
    CliRunLines *const lines = (CliRunLines *)args->lines_read;
    const CliRunnerLine line = cli_lines_record(args);
    if ((args->out != NULL) && (args->capacity != 0ULL))
    {
        // the line's bytes out of the text ring, ahead of its tail by the bytes put before them less the bytes consumed
        // since. That difference wraps right in the unsigned int
        const unsigned long long copied = (line.length < args->capacity) ? line.length : args->capacity - 1ULL;
        anularis.peek(&(AnularisCfg){.ring = &lines->text,
                                     .offset = line.start - lines->text_taken,
                                     .dst = (embed_u8 *)(void *)args->out,
                                     .bytes = copied});
        args->out[copied] = '\0';
    }
    return line.length;
}

// The bash that runs the tree's scripts: the one ORIOR_BASH or Toolchains names, else the one the system offers
int cli_runner_bash(const CliRunnerNameCfg *args)
{
    if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_BASH",
                   .value_out = args->path, .capacity = CLI_PATH_MAX_LEN) ||
        EMBED_CALL(cli_toolchains_id_path.chosen_program, CliToolchainsIdPathCfg, .id = "bash", .path = args->path))
    {
        return 1;
    }
    return cli_runner_system.system_bash(args);
}

void cli_runner_python(const CliRunnerNameCfg *args)
{
    if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_PYTHON",
                   .value_out = args->path, .capacity = CLI_PATH_MAX_LEN) ||
        EMBED_CALL(cli_toolchains_id_path.chosen_program, CliToolchainsIdPathCfg, .id = "python", .path = args->path))
    {
        return;
    }
    VerbaLinea line = {args->path, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, g_cli_system_facts.python_name);
    (void)mmgr_line_finish(&line);
}

int cli_runner_build(const CliRunnerNameCfg *args)
{
    VerbaLinea line = {args->path, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->root);
    mmgr_line_put(&line, "/build/");
    mmgr_line_put(&line, args->name);
    mmgr_line_put(&line, g_cli_system_facts.program_end);
    if ((mmgr_line_finish(&line) != 0ULL) &&
        EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = args->path))
    {
        return 1;
    }
    cli_message_put(&(CliMessageCfg){.id = "runner.no-under-build-run",
                                     .out = args->err_msg,
                                     .names = (const char *const[]){"name", "program_end"},
                                     .values = (const char *const[]){args->name, g_cli_system_facts.program_end},
                                     .count = 2u});
    return 0;
}

EMBED_INLINE int cli_space(const RunnerCtx *args)
{
    return (args->character == ' ') || ((args->character >= '\t') && (args->character <= '\r'));
}

// What one call of cli_runner_shell_words works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    char word[CLI_WORDS_TEXT];
} CliRunnerShellWordsCell;

// cli_runner_shell_words, working in `cell`
static int cli_runner_shell_words_with(const CliRunnerTextCfg *args, CliRunnerShellWordsCell *cell)
{
    unsigned long long length = 0ULL;
    int started = 0;
    char quote = '\0';
    const char *at = args->text;
    while (at[0] != '\0')
    {
        const char character = at[0];
        if ((quote != '\0') && (character == quote))
        {
            quote = '\0';
        }
        else if ((quote == '"') && (character == '\\'))
        {
            cell->word[length] = (at[1] != '\0') ? at[1] : '\\';
            length += (length + 1u < sizeof(cell->word)) ? 1ULL : 0ULL;
            at += (at[1] != '\0') ? 1 : 0;
        }
        else if (quote != '\0')
        {
            cell->word[length] = character;
            length += (length + 1u < sizeof(cell->word)) ? 1ULL : 0ULL;
        }
        else if ((character == '\'') || (character == '"'))
        {
            quote = character;
            started = 1;
        }
        else if (EMBED_CALL(cli_space, RunnerCtx, .character = character))
        {
            if (started)
            {
                cell->word[length] = '\0';
                EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = args->words,
                           .word_text = cell->word);
                length = 0ULL;
                started = 0;
            }
        }
        else
        {
            cell->word[length] = character;
            length += (length + 1u < sizeof(cell->word)) ? 1ULL : 0ULL;
            started = 1;
        }
        at += 1;
    }
    if (quote != '\0')
    {
        cli_message_put(&(CliMessageCfg){.id = "runner.quote-left-open",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"text"},
                                         .values = (const char *const[]){args->text},
                                         .count = 1u});
        return 0;
    }
    if (started)
    {
        cell->word[length] = '\0';
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = args->words,
                   .word_text = cell->word);
    }
    return 1;
}

int cli_runner_shell_words(const CliRunnerTextCfg *args)
{
    CliRunnerShellWordsCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_cli_runs_owner);
    if (cell == NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    const int done = cli_runner_shell_words_with(args, cell);
    g_platform_guard->buf_release(cell, g_cli_runs_owner);
    return done;
}

EMBED_INLINE int cli_runner_text_words(const RunnerCtx *args);

// What one call of cli_runner_program_words works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    char text[QUERY_ENVIRONMENT_MAX_LEN];
} CliRunnerProgramWordsCell;

// cli_runner_program_words, working in `cell`
static int cli_runner_program_words_with(const CliRunnerVariableCfg *args, CliRunnerProgramWordsCell *cell)
{
    const int words_read = EMBED_CALL(cli_runner_text_words, RunnerCtx, .variable = args->variable,
                                      .text_out = cell->text, .capacity = sizeof(cell->text), .words = args->words);
    return words_read;
}

int cli_runner_program_words(const CliRunnerVariableCfg *args)
{
    CliRunnerProgramWordsCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_cli_runs_owner);
    if (cell == NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    const int done = cli_runner_program_words_with(args, cell);
    g_platform_guard->buf_release(cell, g_cli_runs_owner);
    return done;
}

// the program that `variable` names, read into `text`, sized for `capacity`, with its words put into `words`. 1, or 0
// where it has no value or names none
EMBED_INLINE int cli_runner_text_words(const RunnerCtx *args)
{
    char *text = args->text_out;
    embed_word capacity = args->capacity;
    CliWords *words = args->words;
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = args->variable,
                    .value_out = text, .capacity = capacity))
    {
        return 0;
    }
    // the path's white space at either end left off, the bytes that cli_space holds
    const size_t length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES});
    const char *const from =
        text + cellul.span(&(CatenaFinitaCfg){.src = text, .cap = length, .other = CLI_TEXT_WHITE});
    char *const to = text + length -
                     cellul.span_last(&(CatenaFinitaCfg){
                         .src = from, .cap = length - (size_t)(from - text), .other = CLI_TEXT_WHITE});
    to[0] = '\0';
    if (EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = from))
    {
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                   .word_text = from);
        return 1;
    }
    char err_buf[CLI_PATH_MAX_LEN];
    VerbaLinea err_msg = {err_buf, sizeof(err_buf), 0ULL};
    return EMBED_CALL(cli_runner_text.shell_words, CliRunnerTextCfg, .text = from, .words = words,
                      .err_msg = &err_msg) &&
           (words->count != 0u);
}

int cli_runner_runs(const CliRunnerCommandCfg *args)
{
    for (unsigned int at = 0u; at < args->step->args; at += 1u)
    {
        const CliArg *const arg = &args->catalog->arg[args->step->first + at];
        const char *const key = EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = args->catalog,
                                           .text_u32 = arg->text[0]);
        const char *const supplied =
            EMBED_CALL(cli_catalog_key.values_first, CliCatalogKeyCfg, .values = args->values, .key = key);
        if ((arg->type == CLI_ARG_ONLY) &&
            ((supplied == NULL) || (!cellul.eq(&(CatenaFinitaCfg){
                                       .src = supplied,
                                       .other = EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg,
                                                           .catalog_read = args->catalog, .text_u32 = arg->text[1]),
                                       .cap = CLI_POOL_BYTES}))))
        {
            return 0;
        }
        if ((arg->type == CLI_ARG_INPUT) && ((supplied == NULL) || (supplied[0] == '\0')))
        {
            return 0;
        }
    }
    return 1;
}

int cli_runner_check(const CliRunnerErrMsgCfg *args)
{
    const CliJob *const job_at = &args->catalog->job[args->job];
    for (unsigned int at = 0u; at < job_at->params; at += 1u)
    {
        const CliParam *const param = &args->catalog->param[job_at->param_first + at];
        const char *const key = EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = args->catalog,
                                           .text_u32 = param->key);
        unsigned int count = 0u;
        const unsigned int *const items = EMBED_CALL(cli_catalog_key.values_get, CliCatalogKeyCfg,
                                                     .values = args->values, .key = key, .count = &count);
        int supplied = 0;
        for (unsigned int each = 0u; each < count; each += 1u)
        {
            supplied = supplied || (EMBED_CALL(cli_catalog_text_values.values_at, CliCatalogTextValuesCfg,
                                               .values = args->values, .text_u32 = items[each])[0] != '\0');
        }
        if (param->required && !supplied)
        {
            cli_message_put(&(CliMessageCfg){.id = "runner.needs-value",
                                             .out = args->err_msg,
                                             .names = (const char *const[]){"key"},
                                             .values = (const char *const[]){key},
                                             .count = 1u});
            return 0;
        }
        if ((!cellul.eq(&(CatenaFinitaCfg){.src = param->type, .other = "choice", .cap = CLI_POOL_BYTES})) &&
            (!cellul.eq(&(CatenaFinitaCfg){.src = param->type, .other = "many", .cap = CLI_POOL_BYTES})))
        {
            continue;
        }
        for (unsigned int each = 0u; each < count; each += 1u)
        {
            const char *const value = EMBED_CALL(cli_catalog_text_values.values_at, CliCatalogTextValuesCfg,
                                                 .values = args->values, .text_u32 = items[each]);
            int among = value[0] == '\0';
            for (unsigned int choice = 0u; !among && (choice < param->choices); choice += 1u)
            {
                among = cellul.eq(&(CatenaFinitaCfg){
                    .src = EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = args->catalog,
                                      .text_u32 = args->catalog->list[param->first + choice]),
                    .other = value,
                    .cap = CLI_POOL_BYTES});
            }
            if (!among)
            {
                cli_message_put(&(CliMessageCfg){.id = "runner.not-one-s-values",
                                                 .out = args->err_msg,
                                                 .names = (const char *const[]){"value", "key"},
                                                 .values = (const char *const[]){value, key},
                                                 .count = 2u});
                return 0;
            }
        }
    }
    return 1;
}
