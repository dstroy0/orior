// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// git_act.c: a commit, a pull, a push or a roll back on a worker (git_act.h). The words of the act go into one movable
// cell, and the worker reads them into a cell of its own run
#include "git_act.h"
#include "git_work.h"

#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/text/messages/messages.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the bytes of what git writes in one act
#define ACT_OUT 4096ULL

// The act. `cell` has `bytes` of words: the message, then the path of each whole file, each with its end. Then for each
// part come its path with its end, the length of its text, and the text with its end. `here` is 1 where the act ran in
// the call that began it. While the work goes on, the worker alone writes `done` and `why`
static struct
{
    CliGitWork work;
    int here;
    unsigned int which;
    char root[PATH_MAX_LEN];
    const CarcerMovableEntry *cell;
    unsigned long long bytes;
    unsigned int whole;
    unsigned int partial;
    int done;
    char why[CLI_CHANGES_REFUSAL_MAX];
    unsigned long long why_length;
} s_act;

// `bytes` at `from` put into the words at `*at`, which moves past them
static void act_put(unsigned long long *at, const void *from, unsigned long long bytes)
{
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_act.cell, .offset = *at, .src = from, .bytes = bytes});
    *at += bytes;
}

// the bytes of `text` with its end
static unsigned long long act_text_bytes(const char *text)
{
    return cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES}) + 1ULL;
}

// `size` bytes of `text` put after the refusals before it, on a line of its own
static void act_refused(const char *text, unsigned long long size)
{
    VerbaLinea line = {s_act.why, EMBED_SIZEOF(s_act.why), s_act.why_length};
    if (s_act.why_length != 0ULL)
    {
        mmgr_line_ch(&line, '\n');
    }
    mmgr_line_put_n(&line, text, size);
    if (mmgr_line_finish(&line) != 0ULL)
    {
        s_act.why_length = line.at;
        return;
    }
    // a refusal that does not fit goes, and the ones before it stay
    s_act.why[s_act.why_length] = '\0';
}

// The words of the act as git takes them: the message, the whole files and the parts, which point into `words`. The
// two arrays are in the same cell
typedef struct
{
    const char **paths;
    CliGitPart *parts;
    char *words;
    VerbaLinea out;
    VerbaLinea err_msg;
} ActWords;

// each path and each part found in the words
static void act_words_found(const ActWords *read)
{
    const char *at = read->words;
    at += act_text_bytes(at);
    for (unsigned int each = 0u; each < s_act.whole; each += 1u)
    {
        read->paths[each] = at;
        at += act_text_bytes(at);
    }
    for (unsigned int each = 0u; each < s_act.partial; each += 1u)
    {
        CliGitPart *const part = &read->parts[each];
        part->path = at;
        at += act_text_bytes(at);
        memor.cpy(&(MemoriaCfg){.dst = &part->length, .src = at, .bytes = EMBED_SIZEOF(part->length)});
        at += EMBED_SIZEOF(part->length);
        part->text = at;
        at += part->length + 1ULL;
    }
}

// Each whole file rolled back to the last commit. The answer is 1 where git refuses some of them too, and `why` then
// has a line for each
static int act_rolled(ActWords *read)
{
    for (unsigned int each = 0u; each < s_act.whole; each += 1u)
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        const int rolled = EMBED_CALL(cli_git_root_err_msg_path.rollback, CliGitRootErrMsgPathCfg, .root = s_act.root,
                                      .path = read->paths[each], .err_msg = &err_msg);
        if (!rolled && mmgr_line_ok(&err_msg) && (err_msg.at != 0ULL))
        {
            act_refused(why, err_msg.at);
        }
    }
    return 1;
}

// the act that git does with the words `read`. 1, or 0 with the reason in the error line
static int act_run(ActWords *read)
{
    const int push = s_act.which == CLI_CHANGES_COMMIT_PUSH;
    switch (s_act.which)
    {
    case CLI_CHANGES_PULL:
        return EMBED_CALL(cli_git_root_out_count_err_msg.pull, CliGitRootOutCountErrMsgCfg, .root = s_act.root,
                          .out = &read->out, .err_msg = &read->err_msg);
    case CLI_CHANGES_PUSH:
        return EMBED_CALL(cli_git_root_out_count_err_msg.push, CliGitRootOutCountErrMsgCfg, .root = s_act.root,
                          .out = &read->out, .err_msg = &read->err_msg);
    case CLI_CHANGES_ROLLBACK:
        return act_rolled(read);
    default:
        return (s_act.partial != 0u)
                   ? EMBED_CALL(cli_git_root.commit_parts, CliGitRootCfg, .root = s_act.root, .out = &read->out,
                                .message = read->words, .err_msg = &read->err_msg, .whole = read->paths,
                                .full_files_count = s_act.whole, .parts = read->parts, .part_count = s_act.partial,
                                .push = push)
                   : EMBED_CALL(cli_git_root_out_count.commit, CliGitRootOutCountCfg, .root = s_act.root,
                                .out = &read->out, .count = s_act.whole, .message = read->words, .paths = read->paths,
                                .err_msg = &read->err_msg, .push = push);
    }
}

// the work of the act, on a worker or in the call that began it
static void act_worked(void *context)
{
    (void)context;
    const unsigned long long paths_bytes = (unsigned long long)s_act.whole * EMBED_SIZEOF(const char *);
    const unsigned long long parts_bytes = (unsigned long long)s_act.partial * EMBED_SIZEOF(CliGitPart);
    char *const cell = g_platform_guard->temporary_buf_alloc(
        parts_bytes + paths_bytes + s_act.bytes + ACT_OUT + ERR_MSG_MAX_LEN, g_git_owner);
    if (cell == EMBED_NULL)
    {
        const char *const why = command_line_message("git-run.git-not-enough-memory");
        act_refused(why, act_text_bytes(why) - 1ULL);
        return;
    }
    // the parts come first, as their records have the largest alignment
    ActWords read = {.parts = (CliGitPart *)(void *)cell,
                     .paths = (const char **)(void *)(cell + parts_bytes),
                     .words = cell + parts_bytes + paths_bytes};
    read.out = (VerbaLinea){read.words + s_act.bytes, ACT_OUT, 0ULL};
    read.err_msg = (VerbaLinea){read.words + s_act.bytes + ACT_OUT, ERR_MSG_MAX_LEN, 0ULL};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_act.cell, .offset = 0ULL, .dst = read.words, .bytes = s_act.bytes});
    act_words_found(&read);
    s_act.done = act_run(&read);
    if (!s_act.done && mmgr_line_ok(&read.err_msg))
    {
        act_refused(read.err_msg.out, read.err_msg.at);
    }
    g_platform_guard->buf_release(cell, g_git_owner);
}

int cli_git_act_begin(const CliGitActCfg *args)
{
    if (cli_git_act_going())
    {
        return 0;
    }
    const char *const message = (args->message != EMBED_NULL) ? args->message : "";
    unsigned long long bytes = act_text_bytes(message);
    for (unsigned int each = 0u; each < args->whole; each += 1u)
    {
        bytes += act_text_bytes(args->paths[each]);
    }
    for (unsigned int each = 0u; each < args->part_count; each += 1u)
    {
        bytes += act_text_bytes(args->parts[each].path) + EMBED_SIZEOF(args->parts[each].length) +
                 args->parts[each].length + 1ULL;
    }
    (void)g_platform_guard->movable_buf_release(s_act.cell, g_git_owner);
    s_act.cell = g_platform_guard->movable_buf_alloc((embed_word)bytes, g_git_owner);
    s_act.whole = 0u;
    if (s_act.cell == EMBED_NULL)
    {
        return 0;
    }
    unsigned long long at = 0ULL;
    act_put(&at, message, act_text_bytes(message));
    for (unsigned int each = 0u; each < args->whole; each += 1u)
    {
        act_put(&at, args->paths[each], act_text_bytes(args->paths[each]));
    }
    for (unsigned int each = 0u; each < args->part_count; each += 1u)
    {
        const CliGitPart *const part = &args->parts[each];
        act_put(&at, part->path, act_text_bytes(part->path));
        act_put(&at, &part->length, EMBED_SIZEOF(part->length));
        act_put(&at, part->text, part->length);
        act_put(&at, "", 1ULL);
    }
    s_act.bytes = bytes;
    s_act.which = args->which;
    s_act.whole = args->whole;
    s_act.partial = args->part_count;
    s_act.done = 0;
    s_act.why[0] = '\0';
    s_act.why_length = 0ULL;
    VerbaLinea root = {s_act.root, EMBED_SIZEOF(s_act.root), 0ULL};
    mmgr_line_put(&root, args->root);
    (void)mmgr_line_finish(&root);
    s_act.work.run = act_worked;
    s_act.work.context = &s_act;
    s_act.work.woken = args->woken;
    if (!cli_git_work_begin(&s_act.work))
    {
        act_worked(&s_act);
        s_act.here = 1;
    }
    return 1;
}

int cli_git_act_going(void)
{
    return s_act.work.going || s_act.here;
}

int cli_git_act_ended(void)
{
    const int here = s_act.here;
    s_act.here = 0;
    return here || cli_git_work_ended(&s_act.work);
}

unsigned int cli_git_act_which(void)
{
    return s_act.which;
}

int cli_git_act_done(void)
{
    return s_act.done;
}

const char *cli_git_act_why(unsigned long long *length)
{
    *length = s_act.why_length;
    return s_act.why;
}

int cli_git_act_message_is(const char *message)
{
    const unsigned long long bytes = act_text_bytes(message);
    return (s_act.cell != EMBED_NULL) && (bytes <= s_act.bytes) &&
           (g_platform_guard->movable_buf_compare(
                &(CarcerMovableCfg){.cell = s_act.cell, .offset = 0ULL, .src = message, .bytes = bytes}) == 0);
}

int cli_git_act_file(unsigned int at, char *path_out)
{
    if ((s_act.cell == EMBED_NULL) || (at >= s_act.whole))
    {
        return 0;
    }
    // the message is the text before the first file
    unsigned long long offset = 0ULL;
    for (unsigned int each = 0u; each <= at; each += 1u)
    {
        offset += g_platform_guard->movable_buf_measure(
                      &(CarcerMovableCfg){.cell = s_act.cell, .offset = offset, .bytes = s_act.bytes - offset}) +
                  1ULL;
    }
    const unsigned long long rest = s_act.bytes - offset;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_act.cell, .offset = offset, .dst = path_out, .bytes = (rest < PATH_MAX_LEN) ? rest : PATH_MAX_LEN});
    return 1;
}
