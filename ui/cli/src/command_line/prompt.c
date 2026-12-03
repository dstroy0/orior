// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// prompt.c: the one ask. Its sentence, its statement and its buttons' labels are in the ask's own bytes, with their
// ends. The call lays them out as the ask opens, and cuts the sentence and the statement each to
// CLI_PROMPT_STATEMENT_MAX bytes. Its field is in a cell of its own, with the size of the typed characters. The count
// of its characters follows each change.
//
// Its rows are types, a number a row, laid out as the ask opens. An answer passes the field's text to the continuation,
// with the ask already cleared. Thus the continuation can open another
#include "prompt.h"
#include "job_ring.h"

// the bytes the sentence, the statement and the labels take at max, each with its end
#define PROMPT_TEXTS                                                                                                   \
    ((2ULL * (CLI_PROMPT_STATEMENT_MAX + 1ULL)) +                                                                      \
     ((unsigned long long)CLI_PROMPT_CHOICES * (CLI_PROMPT_LABEL_MAX + 1ULL)))

// The ask: its texts, and the sentence's and the statement's bytes and places in them. Also the buttons' labels in
// them, with their bytes and how many. Then its mode, its field and the characters that the field carries, and its
// continuation with its context. Last, whether it is, and its rows' types and how many
typedef struct
{
    char texts[PROMPT_TEXTS];
    const char *sentence;
    unsigned long long sentence_length;
    const char *statement;
    unsigned long long statement_length;
    const char *choice[CLI_PROMPT_CHOICES];
    unsigned long long choice_length[CLI_PROMPT_CHOICES];
    unsigned int choices;
    unsigned int mode;
    CliTyped field;
    char text[CLI_PROMPT_FIELD_MAX];
    unsigned long long characters;
    void (*then)(const CliPromptCfg *args);
    void *context;
    int asked;
    unsigned int row_type[4];
    unsigned int rows;
} Prompt;

static Prompt s_prompt;

// The jobs of the ask, on a claim and job ring of their own. Only a job reads and writes them
static CliJobRing s_prompt_jobs = CLI_JOB_RING_INIT(s_prompt_jobs);

typedef struct
{
    const char *text;
    unsigned long long size;
} PromptCtx;

// the characters of `size` bytes of `text`, each a lead byte of UTF-8
EMBED_INLINE unsigned long long characters_counted(const PromptCtx *args)
{
    unsigned long long characters = 0ULL;
    for (unsigned long long at = 0ULL; at < args->size; at += 1ULL)
    {
        // a byte read as its bits
        const unsigned char byte = (unsigned char)args->text[at];
        characters += ((byte & 0xC0u) != 0x80u) ? 1ULL : 0ULL;
    }
    return characters;
}

static void cli_prompt_close_run(const CliPromptCfg *args)
{
    (void)args;
    EMBED_CALL(cli_typed.release, CliTypedCfg, .typed = &s_prompt.field, .owner = g_cli_command_line_owner);
    memor.set(&(MemoriaCfg){.dst = &s_prompt, .val = 0, .bytes = sizeof(s_prompt)});
}

// One cli_prompt_close as a job: what the caller asks
typedef struct
{
    const CliPromptCfg *args;
} CliPromptCloseJob;

static void cli_prompt_close_job(void *context)
{
    const CliPromptCloseJob *const job = context;
    cli_prompt_close_run(job->args);
}

void cli_prompt_close(const CliPromptCfg *args)
{
    CliPromptCloseJob job = {args};
    cli_job_ring_run(&s_prompt_jobs, cli_prompt_close_job, &job);
}

// the field's text copied out of the typed text's cell into the prompt's own buffer, which the rows read, and its
// characters counted
EMBED_INLINE void field_refreshed(const PromptCtx *args)
{
    (void)args;
    const unsigned long long length = EMBED_CALL(cli_typed.copy, CliTypedCfg, .typed = &s_prompt.field,
                                                 .dst = s_prompt.text, .capacity = sizeof(s_prompt.text));
    s_prompt.characters = EMBED_CALL(characters_counted, PromptCtx, .text = s_prompt.text, .size = length);
}

static int cli_prompt_open_run(const CliPromptCfg *args)
{
    EMBED_CALL(cli_prompt.close, CliPromptCfg, .at = 0u);
    const unsigned int count = (args->count < CLI_PROMPT_CHOICES) ? args->count : CLI_PROMPT_CHOICES;
    const unsigned long long sentence_length =
        (args->sentence != NULL)
            ? cellul.len(&(CatenaFinitaCfg){.src = args->sentence, .cap = CLI_PROMPT_STATEMENT_MAX})
            : 0ULL;
    const unsigned long long statement_whole =
        (args->statement != NULL)
            ? ((args->statement_size != 0ULL)
                   ? args->statement_size
                   : cellul.len(&(CatenaFinitaCfg){.src = args->statement, .cap = CLI_PROMPT_STATEMENT_MAX}))
            : 0ULL;
    const unsigned long long statement_length =
        (statement_whole < CLI_PROMPT_STATEMENT_MAX) ? statement_whole : CLI_PROMPT_STATEMENT_MAX;
    char *const cell = s_prompt.texts;
    unsigned long long used = 0ULL;
    s_prompt.sentence = cell;
    s_prompt.sentence_length = sentence_length;
    if (sentence_length != 0ULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = cell, .src = args->sentence, .bytes = sentence_length});
    }
    cell[sentence_length] = '\0';
    used = sentence_length + 1ULL;
    s_prompt.statement = (args->statement != NULL) ? cell + used : NULL;
    s_prompt.statement_length = statement_length;
    if (statement_length != 0ULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = cell + used, .src = args->statement, .bytes = statement_length});
    }
    cell[used + statement_length] = '\0';
    used += statement_length + 1ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned long long length =
            cellul.len(&(CatenaFinitaCfg){.src = args->choices[at], .cap = CLI_PROMPT_LABEL_MAX});
        memor.cpy(&(MemoriaCfg){.dst = cell + used, .src = args->choices[at], .bytes = length + 1ULL});
        s_prompt.choice[at] = cell + used;
        s_prompt.choice_length[at] = length;
        used += length + 1ULL;
    }
    s_prompt.choices = count;
    s_prompt.mode = args->mode;
    s_prompt.then = args->then;
    s_prompt.context = args->context;
    s_prompt.asked = 1;
    if (args->preset != NULL)
    {
        EMBED_CALL(cli_typed.put, CliTypedCfg, .typed = &s_prompt.field, .text = args->preset,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = args->preset, .cap = CLI_PROMPT_FIELD_MAX}),
                   .max = CLI_PROMPT_FIELD_MAX, .owner = g_cli_command_line_owner);
    }
    EMBED_CALL(field_refreshed, PromptCtx, .size = 0ULL);
    // the rows as the mode lays them out: the sentence, and the statement where the ask has one. Also the field where
    // the mode takes one, and the buttons where there are any
    unsigned int rows = 0u;
    s_prompt.row_type[rows] = CLI_PROMPT_ROW_SENTENCE;
    rows += 1u;
    if (s_prompt.statement != NULL)
    {
        s_prompt.row_type[rows] = CLI_PROMPT_ROW_STATEMENT;
        rows += 1u;
    }
    if (args->mode != CLI_PROMPT_CONFIRM)
    {
        s_prompt.row_type[rows] = CLI_PROMPT_ROW_FIELD;
        rows += 1u;
    }
    if (count != 0u)
    {
        s_prompt.row_type[rows] = CLI_PROMPT_ROW_BUTTONS;
        rows += 1u;
    }
    s_prompt.rows = rows;
    return 1;
}

// One cli_prompt_open as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliPromptCfg *args;
    int out;
} CliPromptOpenJob;

static void cli_prompt_open_job(void *context)
{
    CliPromptOpenJob *const job = context;
    job->out = cli_prompt_open_run(job->args);
}

int cli_prompt_open(const CliPromptCfg *args)
{
    CliPromptOpenJob job = {args, 0};
    cli_job_ring_run(&s_prompt_jobs, cli_prompt_open_job, &job);
    return job.out;
}

// The ask that an answer took out of the store: the button `at`, the field and its text, and the continuation with
// its context. It is a cell of the temporary tier that the answer takes and gives back
typedef struct
{
    unsigned int at;
    CliTyped field;
    char text[CLI_PROMPT_FIELD_MAX];
    void (*then)(const CliPromptCfg *args);
    void *context;
} CliPromptAnswered;

// One take of the ask as a job: the button `at`, or the first button where `enter` is 1 and none where it has none.
// Then the cell that the ask goes into, and whether the job took it
typedef struct
{
    unsigned int at;
    int enter;
    CliPromptAnswered *answered;
    int out;
} PromptTakeJob;

// The ask taken out of the store into the job's cell, and the store cleared. The field's cell goes with it, and the
// caller releases it. Thus the continuation can open the next ask
static void prompt_take_job(void *context)
{
    PromptTakeJob *const job = context;
    // Enter takes the first choice, or none where the prompt has no choices
    const unsigned int entered = (s_prompt.choices != 0u) ? 0u : CLI_PROMPT_NONE;
    const unsigned int at = job->enter ? entered : job->at;
    if (!s_prompt.asked || ((at >= s_prompt.choices) && (at != CLI_PROMPT_NONE)))
    {
        return;
    }
    job->answered->at = at;
    job->answered->field = s_prompt.field;
    memor.cpy(&(MemoriaCfg){.dst = job->answered->text, .src = s_prompt.text, .bytes = sizeof(s_prompt.text)});
    job->answered->then = s_prompt.then;
    job->answered->context = s_prompt.context;
    memor.set(&(MemoriaCfg){.dst = &s_prompt, .val = 0, .bytes = sizeof(s_prompt)});
    job->out = 1;
}

typedef struct
{
    unsigned int at;
    int enter;
} PromptAnswerCtx;

// The ask answered with the button `at`, or with Enter's button where `enter` is 1. Its continuation runs outside the
// jobs of the ask, and its field's cell goes back after it. 1, or 0 where no ask took the answer
static int prompt_answered(const PromptAnswerCtx *args)
{
    CliPromptAnswered *const answered =
        g_platform_guard->temporary_buf_alloc(sizeof(*answered), g_cli_command_line_owner);
    if (answered == NULL)
    {
        return 0;
    }
    PromptTakeJob job = {args->at, args->enter, answered, 0};
    cli_job_ring_run(&s_prompt_jobs, prompt_take_job, &job);
    if (job.out && (answered->then != NULL))
    {
        EMBED_CALL(answered->then, CliPromptCfg, .at = answered->at, .text = answered->text,
                   .size = answered->field.length, .context = answered->context);
    }
    if (job.out)
    {
        EMBED_CALL(cli_typed.release, CliTypedCfg, .typed = &answered->field, .owner = g_cli_command_line_owner);
    }
    g_platform_guard->persistent_buf_release(answered, g_cli_command_line_owner);
    return job.out;
}

int cli_prompt_answer(const CliPromptCfg *args)
{
    return EMBED_CALL(prompt_answered, PromptAnswerCtx, .at = args->at, .enter = 0);
}

static int cli_prompt_asked_run(const CliPromptCfg *args)
{
    return s_prompt.asked && ((args->context == NULL) || (args->context == s_prompt.context));
}

// One cli_prompt_asked as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliPromptCfg *args;
    int out;
} CliPromptAskedJob;

static void cli_prompt_asked_job(void *context)
{
    CliPromptAskedJob *const job = context;
    job->out = cli_prompt_asked_run(job->args);
}

int cli_prompt_asked(const CliPromptCfg *args)
{
    CliPromptAskedJob job = {args, 0};
    cli_job_ring_run(&s_prompt_jobs, cli_prompt_asked_job, &job);
    return job.out;
}

static unsigned int cli_prompt_row_count_run(const CliPromptRowsCfg *args)
{
    (void)args;
    return s_prompt.rows;
}

// One cli_prompt_row_count as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliPromptRowsCfg *args;
    unsigned int out;
} CliPromptRowCountJob;

static void cli_prompt_row_count_job(void *context)
{
    CliPromptRowCountJob *const job = context;
    job->out = cli_prompt_row_count_run(job->args);
}

unsigned int cli_prompt_row_count(const CliPromptRowsCfg *args)
{
    CliPromptRowCountJob job = {args, 0};
    cli_job_ring_run(&s_prompt_jobs, cli_prompt_row_count_job, &job);
    return job.out;
}

static int cli_prompt_row_read_run(const CliPromptRowsCfg *args)
{
    if (args->at >= s_prompt.rows)
    {
        return 0;
    }
    CliPromptRow *const row = args->row;
    *row = (CliPromptRow){0};
    row->type = s_prompt.row_type[args->at];
    switch (row->type)
    {
    case CLI_PROMPT_ROW_SENTENCE:
        row->text = s_prompt.sentence;
        row->length = s_prompt.sentence_length;
        return 1;
    case CLI_PROMPT_ROW_STATEMENT:
        row->text = s_prompt.statement;
        row->length = s_prompt.statement_length;
        return 1;
    case CLI_PROMPT_ROW_FIELD:
        row->secret = s_prompt.mode == CLI_PROMPT_PASSWORD;
        row->characters = s_prompt.characters;
        row->text = row->secret ? NULL : s_prompt.text;
        row->length = row->secret ? 0ULL : s_prompt.field.length;
        return 1;
    default:
        for (unsigned int at = 0u; at < s_prompt.choices; at += 1u)
        {
            row->choice[at] = s_prompt.choice[at];
            row->choice_length[at] = s_prompt.choice_length[at];
        }
        row->choices = s_prompt.choices;
        return 1;
    }
}

// One cli_prompt_row_read as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliPromptRowsCfg *args;
    int out;
} CliPromptRowReadJob;

static void cli_prompt_row_read_job(void *context)
{
    CliPromptRowReadJob *const job = context;
    job->out = cli_prompt_row_read_run(job->args);
}

int cli_prompt_row_read(const CliPromptRowsCfg *args)
{
    CliPromptRowReadJob job = {args, 0};
    cli_job_ring_run(&s_prompt_jobs, cli_prompt_row_read_job, &job);
    return job.out;
}

static void cli_prompt_type_run(const CliPromptInputCfg *args)
{
    if (!s_prompt.asked || (s_prompt.mode == CLI_PROMPT_CONFIRM))
    {
        return;
    }
    EMBED_CALL(cli_typed.put, CliTypedCfg, .typed = &s_prompt.field, .text = args->text, .size = args->size,
               .max = CLI_PROMPT_FIELD_MAX, .owner = g_cli_command_line_owner);
    EMBED_CALL(field_refreshed, PromptCtx, .size = 0ULL);
}

// One cli_prompt_type as a job: what the caller asks
typedef struct
{
    const CliPromptInputCfg *args;
} CliPromptTypeJob;

static void cli_prompt_type_job(void *context)
{
    const CliPromptTypeJob *const job = context;
    cli_prompt_type_run(job->args);
}

void cli_prompt_type(const CliPromptInputCfg *args)
{
    CliPromptTypeJob job = {args};
    cli_job_ring_run(&s_prompt_jobs, cli_prompt_type_job, &job);
}

// the last character of the ask's field erased, where an ask is open, as a job
static void prompt_erase_job(void *context)
{
    (void)context;
    if (s_prompt.asked)
    {
        EMBED_CALL(cli_typed.erase, CliTypedCfg, .typed = &s_prompt.field, .owner = g_cli_command_line_owner);
        EMBED_CALL(field_refreshed, PromptCtx, .size = 0ULL);
    }
}

int cli_prompt_key(const CliPromptInputCfg *args)
{
    if (!EMBED_CALL(cli_prompt.asked, CliPromptCfg, .context = NULL))
    {
        return 0;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Backspace", .cap = 16ULL}))
    {
        cli_job_ring_run(&s_prompt_jobs, prompt_erase_job, NULL);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Enter", .cap = 16ULL}))
    {
        (void)EMBED_CALL(prompt_answered, PromptAnswerCtx, .at = 0u, .enter = 1);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Escape", .cap = 16ULL}))
    {
        EMBED_CALL(cli_prompt.close, CliPromptCfg, .at = 0u);
        return 1;
    }
    return 0;
}
