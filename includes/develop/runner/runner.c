// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// runner.c: the programs that a job's steps run, and a step's command made from its arguments and the given values.
// Also the line that the window shows for it, and whether values suit a job
#include "runner.h"
#include "../../program/command_line/command_line_base.h"
#include "../../text/messages/messages.h"
#include "../../text/text.h"
#include "../toolchains/toolchains.h"

void runner_command_begin(const RunnerCfg *args)
{
    args->command->words.count = 0u;
    args->command->words.used = 0u;
    args->command->words.full = 0;
    args->command->words.word_text[0] = EMBED_NULL;
    args->command->has_folder = 0;
    args->command->folder[0] = '\0';
    args->command->settings = 0u;
    args->command->used = 0u;
    EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = &args->command->words,
               .word_text = args->program);
}

void runner_command_word(const RunnerCommandWordCfg *args)
{
    EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = &args->command->words,
               .word_text = args->word_text);
}

typedef struct
{
    Command *command;
    const char *text;
    const char *name;
    char *path;
    char character;
    const char *variable;
    char *text_out;
    embed_word capacity;
    Words *words;
    const Values *values;
    const char *key;
} RunnerCtx;
// a text stored among the command's: where it starts, EMBED_NULL where it does not fit
EMBED_INLINE const char *json_tree_text_store(const RunnerCtx *args)
{
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES}) + 1ULL;
    if ((args->command->used + size) > COMMAND_TEXT)
    {
        args->command->words.full = 1;
        return EMBED_NULL;
    }
    char *const at = args->command->text + args->command->used;
    memor.cpy(&(MemoriaCfg){.dst = at, .src = args->text, .bytes = size});
    // the texts are below COMMAND_TEXT
    args->command->used += (unsigned int)size;
    return at;
}

void runner_command_set(const RunnerCommandNameCfg *args)
{
    const char *value = args->value;
    for (unsigned int at = 0u; at < args->command->settings; at += 1u)
    {
        if (cellul.eq(
                &(CatenaFinitaCfg){.src = args->command->setting[at].name, .other = args->name, .cap = POOL_BYTES}))
        {
            args->command->setting[at].value =
                (value != EMBED_NULL)
                    ? EMBED_CALL(json_tree_text_store, RunnerCtx, .command = args->command, .text = value)
                    : EMBED_NULL;
            return;
        }
    }
    if (args->command->settings >= COMMAND_SETTINGS)
    {
        args->command->words.full = 1;
        return;
    }
    const PlatformSetting setting = {
        EMBED_CALL(json_tree_text_store, RunnerCtx, .command = args->command, .text = args->name),
        (value != EMBED_NULL) ? EMBED_CALL(json_tree_text_store, RunnerCtx, .command = args->command, .text = value)
                              : EMBED_NULL};
    args->command->setting[args->command->settings] = setting;
    args->command->settings += (setting.name != EMBED_NULL) ? 1u : 0u;
}

int runner_command_sets(const RunnerNameCommandCfg *args)
{
    for (unsigned int at = 0u; at < args->command_read->settings; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){
                .src = args->command_read->setting[at].name, .other = args->name, .cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

void runner_command_folder(const RunnerCommandFolderCfg *args)
{
    memor.cpy(&(MemoriaCfg){.dst = args->command->folder,
                            .src = args->folder,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->folder, .cap = POOL_BYTES}) + 1u});
    args->command->has_folder = 1;
}

void lines_clear(const RunLinesCfg *args)
{
    (void)anularis.init(&(AnularisCfg){
        .ring = &args->lines->text, .buf = args->lines->text_bytes, .capacity = LINES_TEXT, .segment_count = 1u});
    (void)anularis.init(&(AnularisCfg){.ring = &args->lines->line,
                                       .buf = (embed_u8 *)(void *)args->lines->line_bytes,
                                       .capacity = (unsigned long long)LINES_MAX * EMBED_SIZEOF(RunnerLine),
                                       .segment_count = LINES_MAX,
                                       .segment_bytes = EMBED_SIZEOF(RunnerLine)});
    args->lines->text_put = 0u;
    args->lines->text_taken = 0u;
    args->lines->positioned = 1;
}

void runner_lines_append(const RunnerLinesCfg *args)
{
    RunLines *const lines = args->lines;
    // the text ring keeps one byte back. Thus a line fills it at max less that byte
    if (args->length >= LINES_TEXT)
    {
        return;
    }
    if (!lines->positioned)
    {
        lines_clear(&(RunLinesCfg){.lines = lines});
    }
    // the oldest lines let go until the rings have the room: a line's record released and its bytes consumed
    while ((anularis.seg_inflight(&(AnularisCfg){.ring = &lines->line}) != 0u) &&
           ((anularis.seg_inflight(&(AnularisCfg){.ring = &lines->line}) == LINES_MAX) ||
            (anularis.vacant(&(AnularisCfg){.ring = &lines->text}) < args->length)))
    {
        embed_word front = 0u;
        (void)anularis.seg_front(&(AnularisCfg){.ring = &lines->line, .out_index = &front});
        const unsigned int oldest = lines->line_bytes[front].length;
        anularis.consume(&(AnularisCfg){.ring = &lines->text, .bytes = oldest});
        lines->text_taken += oldest;
        anularis.seg_release(&(AnularisCfg){.ring = &lines->line});
    }
    const unsigned int start = lines->text_put;
    (void)anularis.put(
        &(AnularisCfg){.ring = &lines->text, .src = (const embed_u8 *)(const void *)args->text, .bytes = args->length});
    // a line is below LINES_TEXT, checked above
    lines->text_put += (unsigned int)args->length;
    embed_word segment = 0u;
    (void)anularis.seg_next(&(AnularisCfg){.ring = &lines->line, .out_index = &segment});
    lines->line_bytes[segment] = (RunnerLine){start, (unsigned int)args->length};
    anularis.seg_publish(&(AnularisCfg){.ring = &lines->line});
}

unsigned int runner_lines_count(const RunnerLinesIndexCfg *args)
{
    // the lines in flight are at max LINES_MAX, inside an unsigned int; the ring's entries take the ring's
    // address unqualified, and a count moves nothing
    return args->lines_read->positioned
               ? (unsigned int)anularis.seg_inflight(&(AnularisCfg){.ring = &((RunLines *)args->lines_read)->line})
               : 0u;
}

// the record of the line `index` past the oldest: the segment that far past the line ring's front
EMBED_INLINE RunnerLine lines_record(const RunnerLinesIndexCfg *args)
{
    // the ring's entries take the ring's address unqualified, and a front read moves nothing
    RunLines *const lines = (RunLines *)args->lines_read;
    embed_word front = 0u;
    (void)anularis.seg_front(&(AnularisCfg){.ring = &lines->line, .out_index = &front});
    return lines->line_bytes[MMGR_RING_WRAP(front + args->index, LINES_MAX)];
}

unsigned long long runner_lines_longest(const RunnerLinesIndexCfg *args)
{
    const unsigned int count = runner_lines_count(args);
    unsigned long long longest = 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const RunnerLine line =
            EMBED_CALL(lines_record, RunnerLinesIndexCfg, .lines_read = args->lines_read, .index = at);
        longest = (line.length > longest) ? line.length : longest;
    }
    return longest;
}

unsigned long long runner_lines_read(const RunnerLinesIndexCfg *args)
{
    // the ring's entries take the ring's address unqualified, and a peek moves nothing
    RunLines *const lines = (RunLines *)args->lines_read;
    const RunnerLine line = lines_record(args);
    if ((args->out != EMBED_NULL) && (args->capacity != 0ULL))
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
int runner_bash(const RunnerNameCfg *args)
{
    if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_BASH",
                   .value_out = args->path, .capacity = PATH_MAX_LEN) ||
        EMBED_CALL(toolchains_id_path.chosen_program, ToolchainsIdPathCfg, .id = "bash", .path = args->path))
    {
        return 1;
    }
    return runner_system.system_bash(args);
}

void runner_python(const RunnerNameCfg *args)
{
    if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_PYTHON",
                   .value_out = args->path, .capacity = PATH_MAX_LEN) ||
        EMBED_CALL(toolchains_id_path.chosen_program, ToolchainsIdPathCfg, .id = "python", .path = args->path))
    {
        return;
    }
    VerbaLinea line = {args->path, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, system_facts()->python_name);
    (void)mmgr_line_finish(&line);
}

int runner_build(const RunnerNameCfg *args)
{
    VerbaLinea line = {args->path, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->root);
    mmgr_line_put(&line, "/build/");
    mmgr_line_put(&line, args->name);
    mmgr_line_put(&line, system_facts()->program_end);
    if ((mmgr_line_finish(&line) != 0ULL) &&
        EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = args->path))
    {
        return 1;
    }
    command_line_message_put(&(MessageCfg){.id = "runner.no-under-build-run",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"name", "program_end"},
                                           .values = (const char *const[]){args->name, system_facts()->program_end},
                                           .count = 2u});
    return 0;
}

EMBED_INLINE int runner_space(const RunnerCtx *args)
{
    return (args->character == ' ') || ((args->character >= '\t') && (args->character <= '\r'));
}

// What one call of runner_shell_words works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    char word[WORDS_TEXT];
} RunnerShellWordsCell;

// runner_shell_words, working in `cell`
static int runner_shell_words_with(const RunnerTextCfg *args, RunnerShellWordsCell *cell)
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
            length += (length + 1u < EMBED_SIZEOF(cell->word)) ? 1ULL : 0ULL;
            at += (at[1] != '\0') ? 1 : 0;
        }
        else if (quote != '\0')
        {
            cell->word[length] = character;
            length += (length + 1u < EMBED_SIZEOF(cell->word)) ? 1ULL : 0ULL;
        }
        else if ((character == '\'') || (character == '"'))
        {
            quote = character;
            started = 1;
        }
        else if (EMBED_CALL(runner_space, RunnerCtx, .character = character))
        {
            if (started)
            {
                cell->word[length] = '\0';
                EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = args->words,
                           .word_text = cell->word);
                length = 0ULL;
                started = 0;
            }
        }
        else
        {
            cell->word[length] = character;
            length += (length + 1u < EMBED_SIZEOF(cell->word)) ? 1ULL : 0ULL;
            started = 1;
        }
        at += 1;
    }
    if (quote != '\0')
    {
        command_line_message_put(&(MessageCfg){.id = "runner.quote-left-open",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"text"},
                                               .values = (const char *const[]){args->text},
                                               .count = 1u});
        return 0;
    }
    if (started)
    {
        cell->word[length] = '\0';
        EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = args->words,
                   .word_text = cell->word);
    }
    return 1;
}

int runner_shell_words(const RunnerTextCfg *args)
{
    RunnerShellWordsCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_runs_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = runner_shell_words_with(args, cell);
    g_platform_guard->buf_release(cell, g_runs_owner);
    return done;
}

EMBED_INLINE int runner_text_words(const RunnerCtx *args);

// What one call of runner_program_words works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    char text[QUERY_ENVIRONMENT_MAX_LEN];
} RunnerProgramWordsCell;

// runner_program_words, working in `cell`
static int runner_program_words_with(const RunnerVariableCfg *args, RunnerProgramWordsCell *cell)
{
    const int words_read = EMBED_CALL(runner_text_words, RunnerCtx, .variable = args->variable, .text_out = cell->text,
                                      .capacity = EMBED_SIZEOF(cell->text), .words = args->words);
    return words_read;
}

int runner_program_words(const RunnerVariableCfg *args)
{
    RunnerProgramWordsCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_runs_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = runner_program_words_with(args, cell);
    g_platform_guard->buf_release(cell, g_runs_owner);
    return done;
}

// the program that `variable` names, read into `text`, sized for `capacity`, with its words put into `words`. 1, or 0
// where it has no value or names none
EMBED_INLINE int runner_text_words(const RunnerCtx *args)
{
    char *text = args->text_out;
    embed_word capacity = args->capacity;
    Words *words = args->words;
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = args->variable,
                    .value_out = text, .capacity = capacity))
    {
        return 0;
    }
    // the path's white space at either end left off, the bytes that runner_space holds
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES});
    const char *const from = text + cellul.span(&(CatenaFinitaCfg){.src = text, .cap = length, .other = TEXT_WHITE});
    char *const to = text + length -
                     cellul.span_last(&(CatenaFinitaCfg){
                         .src = from, .cap = length - (embed_word)(from - text), .other = TEXT_WHITE});
    to[0] = '\0';
    if (EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = from))
    {
        EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = words, .word_text = from);
        return 1;
    }
    char err_buf[PATH_MAX_LEN];
    VerbaLinea err_msg = {err_buf, EMBED_SIZEOF(err_buf), 0ULL};
    return EMBED_CALL(runner_text.shell_words, RunnerTextCfg, .text = from, .words = words, .err_msg = &err_msg) &&
           (words->count != 0u);
}

int runner_runs(const RunnerCommandCfg *args)
{
    for (unsigned int at = 0u; at < args->step->args; at += 1u)
    {
        const Arg *const arg = &args->catalog->arg[args->step->first + at];
        const char *const key =
            EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = args->catalog, .text_u32 = arg->text[0]);
        const char *const supplied =
            EMBED_CALL(catalog_key.values_first, CatalogKeyCfg, .values = args->values, .key = key);
        if ((arg->type == ARG_ONLY) &&
            ((supplied == EMBED_NULL) ||
             (!cellul.eq(
                 &(CatenaFinitaCfg){.src = supplied,
                                    .other = EMBED_CALL(catalog_text_table.at, CatalogTextCfg,
                                                        .catalog_read = args->catalog, .text_u32 = arg->text[1]),
                                    .cap = POOL_BYTES}))))
        {
            return 0;
        }
        if ((arg->type == ARG_INPUT) && ((supplied == EMBED_NULL) || (supplied[0] == '\0')))
        {
            return 0;
        }
    }
    return 1;
}

int runner_check(const RunnerErrMsgCfg *args)
{
    const CatalogJob *const job_at = &args->catalog->job[args->job];
    for (unsigned int at = 0u; at < job_at->params; at += 1u)
    {
        const Param *const param = &args->catalog->param[job_at->param_first + at];
        const char *const key =
            EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = args->catalog, .text_u32 = param->key);
        unsigned int count = 0u;
        const unsigned int *const items =
            EMBED_CALL(catalog_key.values_get, CatalogKeyCfg, .values = args->values, .key = key, .count = &count);
        int supplied = 0;
        for (unsigned int each = 0u; each < count; each += 1u)
        {
            supplied = supplied || (EMBED_CALL(catalog_text_values.values_at, CatalogTextValuesCfg,
                                               .values = args->values, .text_u32 = items[each])[0] != '\0');
        }
        if (param->required && !supplied)
        {
            command_line_message_put(&(MessageCfg){.id = "runner.needs-value",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"key"},
                                                   .values = (const char *const[]){key},
                                                   .count = 1u});
            return 0;
        }
        if ((!cellul.eq(&(CatenaFinitaCfg){.src = param->type, .other = "choice", .cap = POOL_BYTES})) &&
            (!cellul.eq(&(CatenaFinitaCfg){.src = param->type, .other = "many", .cap = POOL_BYTES})))
        {
            continue;
        }
        for (unsigned int each = 0u; each < count; each += 1u)
        {
            const char *const value = EMBED_CALL(catalog_text_values.values_at, CatalogTextValuesCfg,
                                                 .values = args->values, .text_u32 = items[each]);
            int among = value[0] == '\0';
            for (unsigned int choice = 0u; !among && (choice < param->choices); choice += 1u)
            {
                among = cellul.eq(&(CatenaFinitaCfg){
                    .src = EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = args->catalog,
                                      .text_u32 = args->catalog->list[param->first + choice]),
                    .other = value,
                    .cap = POOL_BYTES});
            }
            if (!among)
            {
                command_line_message_put(&(MessageCfg){.id = "runner.not-one-s-values",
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
