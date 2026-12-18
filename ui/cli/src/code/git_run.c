// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// git_run.c: git started at a tree with the words that trust gives. The call reads its errors on a thread of their own.
// It writes its input on another while it reads its output. Thus none of the three waits on a pipe that the others
// fill. What git gave goes in a work state of the run's own, a cell taken for it
#include "../../../../includes/pool/pool.h"
#include "../machine/trust.h"
#include "embed_types.h"
#include "git_internal.h"
#include "../../../../includes/command_line/cli_internal_calls.h"

#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"

// the max words that git starts with
#define CLI_GIT_WORDS 8192u
// A work state that a run of git takes: what it gave, and what it wrote in a line grown to it. Also the process, and
// the jobs that read its errors and write its input, whose tickets the run waits on. Then the words that it starts with
typedef struct
{
    char err[CLI_GIT_ERR];
    PlatformText out;
    PlatformProgram spawned;
    CliThread reader;
    CliThread writer;
    const char *input;
    unsigned long long length;
    const char *words[CLI_GIT_WORDS];
    CliGitResult result;
} CliGitWorkState;

// the empty gave passed out where the cells cannot meet a run, which every run of git refuses. No call writes it:
// cli_git_result returns before it writes a result that is this one, and cli_git_free lets go of none of it
static const char s_nothing[1] = {'\0'};
// Explicit cast gives the read-only empty text the type of a result's text, which no reader writes
static const CliGitResult s_refused = {(char *)s_nothing, 0ULL, 1, (char *)s_nothing, 0ULL, 0};

void cli_git_text_begin(const CliGitTextCfg *args)
{
    // the read writes into a work cell of the temporary tier; a list read before had its texts released by its holder
    args->text->bytes = g_platform_guard->temporary_buf_alloc(CLI_GIT_TEXT, g_cli_git_owner);
    args->text->cell = NULL;
    args->text->capacity = 0ULL;
    args->text->used = 0ULL;
    args->text->full = 0;
    if (args->text->bytes != NULL)
    {
        args->text->capacity = CLI_GIT_TEXT;
        args->text->used = 1ULL;
        args->text->bytes[0] = '\0';
    }
}

void cli_git_text_end(const CliGitTextCfg *args)
{
    CliGitText *const text = args->text;
    if (!text->located || (text->bytes == NULL))
    {
        return;
    }
    // the texts moved into a movable cell sized to them; where the cells cannot meet it the list holds none
    text->cell = g_platform_guard->movable_buf_alloc(text->used, g_cli_git_owner);
    if (text->cell != NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = text->cell, .src = text->bytes, .bytes = text->used});
    }
    g_platform_guard->buf_release(text->bytes, g_cli_git_owner);
    text->bytes = NULL;
    text->capacity = 0ULL;
    text->used = (text->cell != NULL) ? text->used : 0ULL;
    text->full = (text->cell != NULL) ? text->full : 1;
}

void cli_git_text_release(const CliGitTextCfg *args)
{
    CliGitText *const text = args->text;
    g_platform_guard->buf_release(text->bytes, g_cli_git_owner);
    (void)g_platform_guard->movable_buf_release(text->cell, g_cli_git_owner);
    text->bytes = NULL;
    text->cell = NULL;
    text->used = 0ULL;
    text->capacity = 0ULL;
    text->full = 0;
}

unsigned int cli_git_text_append(const CliGitTextCfg *args)
{
    const unsigned long long max = args->text->used + args->length + 1ULL;
    if ((max > CLI_GIT_TEXT) || (args->text->bytes == NULL))
    {
        args->text->full = 1;
        return 0u;
    }
    // a place is below CLI_GIT_TEXT, which an unsigned int stores
    const unsigned int at = (unsigned int)args->text->used;
    memor.cpy(&(MemoriaCfg){.dst = args->text->bytes + at, .src = args->from, .bytes = args->length});
    args->text->bytes[at + args->length] = '\0';
    args->text->used += args->length + 1ULL;
    return at;
}

const char *cli_git_text_get(const CliGitTextAtCfg *args)
{
    const CliGitText *const text = args->text_read;
    if (text->bytes != NULL)
    {
        return text->bytes + args->at;
    }
    if ((text->cell == NULL) || (args->dst == NULL) || (args->capacity == 0ULL) || (args->at >= text->used))
    {
        return "";
    }
    // the text's bytes up to its end copied out of the movable cell, cut where `dst` is smaller
    const embed_word measured =
        g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){.cell = text->cell, .offset = args->at});
    const unsigned long long length = (measured < args->capacity) ? measured : (args->capacity - 1ULL);
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = text->cell, .offset = args->at, .dst = args->dst, .bytes = length});
    args->dst[length] = '\0';
    return args->dst;
}

CliGitResult *cli_git_alloc(void)
{
    // the run's cell lives for the one call that takes it and gives it back: a take of the temporary tier
    CliGitWorkState *const work_state = g_platform_guard->temporary_buf_alloc(sizeof(*work_state), g_cli_git_owner);
    if (work_state == NULL)
    {
        // Explicit cast passes out the read-only refusal, which no call writes
        return (CliGitResult *)&s_refused;
    }
    platform_text_begun(&work_state->out, CLI_GIT_OUT, platform_place_g_cli_git_owner, PLATFORM_TIER_TEMPORARY);
    if (work_state->out.cell == NULL)
    {
        g_platform_guard->buf_release(work_state, g_cli_git_owner);
        // Explicit cast passes out the read-only refusal, which no call writes
        return (CliGitResult *)&s_refused;
    }
    work_state->out.cell[0] = '\0';
    work_state->err[0] = '\0';
    work_state->result = (CliGitResult){work_state->out.cell, 0ULL, 1, work_state->err, 0ULL, 0};
    return &work_state->result;
}

typedef struct
{
    CliGitResult *result;
    CliGitWorkState *work_state;
} GitRunCtx;
// the work state that contains `result`, one cli_git_alloc took from the cells
EMBED_INLINE CliGitWorkState *cli_capacity_get(const GitRunCtx *args)
{
    return (CliGitWorkState *)(void *)((char *)args->result - offsetof(CliGitWorkState, result));
}

void cli_git_free(const CliGitResultCtx *args)
{
    if (args->result != &s_refused)
    {
        CliGitWorkState *const work_state = EMBED_CALL(cli_capacity_get, GitRunCtx, .result = args->result);
        platform_text_ended(&work_state->out);
        g_platform_guard->buf_release(work_state, g_cli_git_owner);
    }
}

// what git reports went wrong read until it ends, the bytes past the work state read and let go
static void cli_errors_read(void *context)
{
    CliGitWorkState *const work_state = (CliGitWorkState *)context;
    CliGitResult *const result = &work_state->result;
    for (;;)
    {
        char reserve[4096];
        const unsigned long long capacity_remaining = CLI_GIT_ERR - 1ULL - result->err_size;
        char *const into = (capacity_remaining != 0ULL) ? (result->err + result->err_size) : reserve;
        const unsigned long long got =
            EMBED_CALL(cli_capacity_pipe_handle_internal.spawn_read, CliCapacityPipeHandleCtx,
                       .pipe_handle = work_state->spawned.err, .piece = into,
                       .capacity = (capacity_remaining != 0ULL) ? capacity_remaining : sizeof(reserve));
        if (got == 0ULL)
        {
            break;
        }
        result->err_size += (capacity_remaining != 0ULL) ? got : 0ULL;
    }
    result->err[result->err_size] = '\0';
}

// the run's input written whole and its pipe closed, which git reads as its input's end
static void cli_input_write(void *context)
{
    CliGitWorkState *const work_state = (CliGitWorkState *)context;
    EMBED_CALL(cli_pipe_handle_internal.spawn_write, CliPipeHandleCtx, .pipe_handle = work_state->spawned.in,
               .bytes = work_state->input, .size = work_state->length);
    EMBED_CALL(cli_spawned_internal.spawn_input_close, CliSpawnedCtx, .spawned = &work_state->spawned);
}

int cli_git_result(const CliGitResultCtx *args)
{
    const char *input = args->input;
    unsigned long long length = args->length;
    if (args->result == &s_refused)
    {
        mmgr_line_put(args->err_msg, cli_message("git-run.git-not-enough-memory"));
        return 0;
    }
    // git runs in a tree, and a window with no tree passes none
    if (args->root == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("root.no-folder-open"));
        return 0;
    }
    CliGitWorkState *const work_state = EMBED_CALL(cli_capacity_get, GitRunCtx, .result = args->result);
    // a run after another on the same state starts its output's line over, at its first cell
    platform_text_ended(&work_state->out);
    platform_text_begun(&work_state->out, CLI_GIT_OUT, platform_place_g_cli_git_owner, PLATFORM_TIER_TEMPORARY);
    if (work_state->out.cell == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("git-run.git-not-enough-memory"));
        return 0;
    }
    args->result->out = work_state->out.cell;
    args->result->out_size = 0ULL;
    args->result->out_untruncated = 1;
    args->result->err_size = 0ULL;
    args->result->out[0] = '\0';
    args->result->err[0] = '\0';
    args->result->ok = 0;
    if ((args->count + 4u) > CLI_GIT_WORDS)
    {
        mmgr_line_put(args->err_msg, cli_message("git-run.git-too-many-words"));
        return 0;
    }
    unsigned int words = 0u;
    work_state->words[words] = "git";
    words += 1u;
    words += EMBED_CALL(cli_trust_tree_words.git_words, CliTrustTreeWordsCfg, .tree = args->root,
                        .words = work_state->words + words);
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        work_state->words[words] = args->request[at];
        words += 1u;
    }
    work_state->words[words] = NULL;
    PlatformSetting settings[3];
    unsigned int set = 0u;
    if ((args->how & CLI_GIT_LOCKS_OFF) != 0u)
    {
        settings[set] = (PlatformSetting){"GIT_OPTIONAL_LOCKS", "0"};
        set += 1u;
    }
    if ((args->how & CLI_GIT_PROMPT_OFF) != 0u)
    {
        settings[set] = (PlatformSetting){"GIT_TERMINAL_PROMPT", "0"};
        set += 1u;
    }
    if (args->index != NULL)
    {
        settings[set] = (PlatformSetting){"GIT_INDEX_FILE", args->index};
        set += 1u;
    }
    const int started =
        (input != NULL) ? EMBED_CALL(cli_words_err_msg_internal.spawn_feed, CliWordsErrMsgCtx,
                                     .spawned = &work_state->spawned, .words = work_state->words, .folder = args->root,
                                     .settings = settings, .count = set, .detached = 1, .err_msg = args->err_msg)
                        : EMBED_CALL(cli_words_err_msg_internal.spawn, CliWordsErrMsgCtx,
                                     .spawned = &work_state->spawned, .words = work_state->words, .folder = args->root,
                                     .settings = settings, .count = set, .detached = 1, .err_msg = args->err_msg);
    if (!started)
    {
        return 0;
    }
    work_state->input = input;
    work_state->length = length;
    work_state->reader = (CliThread){cli_errors_read, work_state};
    work_state->writer = (CliThread){cli_input_write, work_state};
    // The reader and the writer run as jobs of their own, or here where no thread starts. The run waits on their
    // tickets before it gives the work state back
    const int read_state = EMBED_CALL(cli_thread_internal.job_start, CliThreadCtx, .thread = &work_state->reader);
    const int write_state =
        (input != NULL) && EMBED_CALL(cli_thread_internal.job_start, CliThreadCtx, .thread = &work_state->writer);
    if ((input != NULL) && !write_state)
    {
        cli_input_write(work_state);
    }
    // what git writes read a piece at a time onto the line, which grows to it up to CLI_GIT_OUT and fills past that
    for (;;)
    {
        char piece[CLI_GIT_READ];
        const unsigned long long got =
            EMBED_CALL(cli_capacity_pipe_handle_internal.spawn_read, CliCapacityPipeHandleCtx,
                       .pipe_handle = work_state->spawned.out, .piece = piece, .capacity = sizeof(piece));
        if (got == 0ULL)
        {
            break;
        }
        (void)mmgr_line_put_n(&work_state->out.line, piece, got);
    }
    args->result->out = work_state->out.cell;
    args->result->out_size = platform_text_size(&work_state->out);
    args->result->out_untruncated = mmgr_line_ok(&work_state->out.line) ? 1 : 0;
    (void)mmgr_line_finish(&work_state->out.line);
    if (read_state)
    {
        EMBED_CALL(cli_thread_internal.job_waited, CliThreadCtx, .thread = &work_state->reader);
    }
    else
    {
        cli_errors_read(work_state);
    }
    if (write_state)
    {
        EMBED_CALL(cli_thread_internal.job_waited, CliThreadCtx, .thread = &work_state->writer);
    }
    args->result->ok =
        EMBED_CALL(cli_spawned_internal.spawn_wait, CliSpawnedCtx, .spawned = &work_state->spawned) == 0LL;
    EMBED_CALL(cli_spawned_internal.spawn_close, CliSpawnedCtx, .spawned = &work_state->spawned);
    return 1;
}

int cli_git_query(const CliGitResultCtx *args)
{
    char why[CLI_NAME_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    return EMBED_CALL(cli_git_result_internal.result, CliGitResultCtx, .root = args->root, .request = args->request,
                      .count = args->count, .how = CLI_GIT_LOCKS_OFF, .index = NULL, .input = NULL, .length = 0ULL,
                      .result = args->result, .err_msg = &err_msg) &&
           args->result->ok && args->result->out_untruncated;
}

void cli_git_trim(const CliGitFromCtx *args)
{
    const char **from = args->from;
    const char **to = args->to;
    *from += EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = *from, .at = 0ULL,
                        .size = (unsigned long long)(*to - *from), .set = CLI_TEXT_WHITE);
    *to = *from + EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg, .text = *from,
                             .at = (unsigned long long)(*to - *from), .set = CLI_TEXT_WHITE);
}

int cli_git_on_run(const CliGitRootCtx *args)
{
    CliGitResult *const result = cli_git_alloc();
    char why[CLI_PATH_MAX_LEN];
    VerbaLinea started = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_git_result_internal.result, CliGitResultCtx, .root = args->root, .request = args->request,
                    .count = args->count, .how = CLI_GIT_PROMPT_OFF, .index = args->index, .input = args->input,
                    .length = args->length, .result = result, .err_msg = &started))
    {
        mmgr_line_put(args->err_msg, cli_message("git-run.git"));
        mmgr_line_put_n(args->err_msg, why, started.at);
        EMBED_CALL(cli_git_result_internal.free, CliGitResultCtx, .result = result);
        return 0;
    }
    // what it wrote and reported joined, in a cell of their size
    const unsigned long long joined_capacity = result->out_size + result->err_size + 1ULL;
    char *const joined_cell = g_platform_guard->temporary_buf_alloc(joined_capacity, g_cli_git_owner);
    VerbaLinea joined = mmgr_line_over(joined_cell, joined_capacity);
    if (joined.out == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("git-run.git-not-enough-memory-2"));
        EMBED_CALL(cli_git_result_internal.free, CliGitResultCtx, .result = result);
        return 0;
    }
    mmgr_line_put_n(&joined, result->out, result->out_size);
    mmgr_line_put_n(&joined, result->err, result->err_size);
    const char *from = joined.out;
    const char *to = joined.out + joined.at;
    EMBED_CALL(cli_git_from_internal.trim, CliGitFromCtx, .from = &from, .to = &to);
    const int ok = result->ok;
    if (ok)
    {
        mmgr_line_put_n(args->out, from, (unsigned long long)(to - from));
    }
    else if (from == to)
    {
        cli_message_put(&(CliMessageCfg){.id = "git-run.git-failed",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"request"},
                                         .values = (const char *const[]){(args->count != 0u) ? args->request[0] : ""},
                                         .count = 1u});
    }
    else
    {
        mmgr_line_put_n(args->err_msg, from, (unsigned long long)(to - from));
    }
    g_platform_guard->buf_release(joined.out, g_cli_git_owner);
    EMBED_CALL(cli_git_result_internal.free, CliGitResultCtx, .result = result);
    return ok;
}

int cli_git_run(const CliGitRootOutCountErrMsgCfg *args)
{
    return EMBED_CALL(cli_git_root_internal.run, CliGitRootCtx, .root = args->root, .request = args->request,
                      .count = args->count, .index = NULL, .input = NULL, .length = 0ULL, .out = args->out,
                      .err_msg = args->err_msg);
}

int cli_git_is_id(const CliGitCtx *args)
{
    if (args->id[0] == '\0')
    {
        return 0;
    }
    if (EMBED_CALL(cli_text_at_size_classes.end_class, CliTextAtSizeClassesCfg, .text = args->id, .at = 0ULL,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = args->id, .cap = CLI_POOL_BYTES}),
                   .classes = CLI_TEXT_DIGITS,
                   .set = "abcdefABCDEF") != cellul.len(&(CatenaFinitaCfg){.src = args->id, .cap = CLI_POOL_BYTES}))
    {
        return 0;
    }
    return 1;
}

int cli_git_adjacent(const CliGitRootErrMsgCtx *args)
{
    char full[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_root_internal.inside, CliRootCtx, .root = args->root, .relative = args->file, .joined = full,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    if (!EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = full, .out = args->folder))
    {
        memor.cpy(
            &(MemoriaCfg){.dst = args->folder,
                          .src = args->root,
                          .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = CLI_POOL_BYTES}) + 1u});
    }
    const unsigned long long root_length = cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = CLI_POOL_BYTES});
    while (!EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = args->folder) &&
           EMBED_CALL(cli_text_size_one.same, CliTextSizeOneCfg, .one = args->folder, .other_pointer = args->root,
                      .size = root_length) &&
           (!cellul.eq(&(CatenaFinitaCfg){.src = args->folder, .other = args->root, .cap = CLI_POOL_BYTES})))
    {
        char above[CLI_PATH_MAX_LEN];
        if (!EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = args->folder, .out = above))
        {
            memor.cpy(
                &(MemoriaCfg){.dst = above,
                              .src = args->root,
                              .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = CLI_POOL_BYTES}) + 1u});
        }
        memor.cpy(&(MemoriaCfg){.dst = args->folder,
                                .src = above,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = above, .cap = CLI_POOL_BYTES}) + 1u});
    }
    char relative[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_path_root_internal.relative, CliPathRootCtx, .root = args->folder, .path = full,
               .relative_out = relative);
    VerbaLinea line = {args->displayed, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, "./");
    mmgr_line_put(&line, relative);
    if (mmgr_line_finish(&line) == 0ULL)
    {
        cli_message_put(&(CliMessageCfg){.id = "git-run.path-too-long",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"file"},
                                         .values = (const char *const[]){args->file},
                                         .count = 1u});
        return 0;
    }
    return 1;
}

const char *cli_git_field(const CliGitAtCtx *args)
{
    const char **at = args->at;
    unsigned long long *length = args->length_pointer;
    if (*at > args->end)
    {
        return NULL;
    }
    const char *const start = *at;
    // the field's stop, else the end of the output
    const char *const found = (const char *)memor.chr(
        &(MemoriaCfg){.src = start, .bytes = (size_t)(args->end - start), .val = (embed_u8)args->stop});
    const char *const place = (found != NULL) ? found : args->end;
    *length = (unsigned long long)(place - start);
    *at = place + 1;
    return start;
}

int cli_git_seconds(const CliGitLengthTextCtx *args)
{
    long long *value = args->value;
    long long sign = 1LL;
    unsigned long long at = 0ULL;
    if ((args->length > 0ULL) && ((args->text[0] == '-') || (args->text[0] == '+')))
    {
        sign = (args->text[0] == '-') ? -1LL : 1LL;
        at = 1ULL;
    }
    if (at == args->length)
    {
        return 0;
    }
    long long number = 0LL;
    for (; at < args->length; at += 1ULL)
    {
        // Explicit cast reads the byte as its code point
        if (!(ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)args->text[at]})))
        {
            return 0;
        }
        number = (number * 10LL) + (long long)(args->text[at] - '0');
    }
    *value = sign * number;
    return 1;
}
