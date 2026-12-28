// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// settle.c: each file that a run leaves, settled with the tree before the writer writes it in place. First come the
// files that the steps read or may leave, in the order that they first name them. Then come the other files that the
// run filed. No step names them, but the writer places each of them as the run ends.
//
// A file that differs from the tree's shows as leaves.c shows it, and it takes an answer. The call passes a refused
// file back as the tree has it, with the writer's `file` word. Nothing here touches the disk.
#include "base/callback_cfg/callback_cfg.h"
#include "base/system_calls/query_internal.h"
#include "file_defs/qry/qry_read.h"
#include "file_defs/qry/writer/qry_member.h"
#include "text/messages/messages.h"

// the max bytes of a file that the call shows, and the max that a byte of a file shows as. An empty line is 1 byte, and
// its lead and its break 2. A fold of the lines beside it is its own line
#define QUERY_DISPLAYED_MAX (8ULL << 20u)
#define QUERY_DISPLAYED_WIDER 16ULL

// A file that the run filed: its name from the top of the tree, and its 0. The bytes after the 0 are 0 too. Thus a
// compare of two whole names orders them as their texts
typedef struct
{
    char name[QRY_NAME_MAX_LEN + 1u];
} QueryFiled;

typedef struct
{
    const char *what;
    const unsigned char *before;
    unsigned long long before_size;
    const unsigned char *after;
    unsigned long long after_size;
    const QueryRun *run_read;
    unsigned int at;
    QueryContext *context;
    QueryLeave leave;
    QueryLeave *in_force;
    QueryAnswer answer;
    const QueryPrompter *prompter;
    VerbaLinea *err_msg;
    const char *name;
} SettleCtx;

// the path at `at` among those `run_read` read and then those it may leave
EMBED_INLINE const char *query_run_path(const SettleCtx *args)
{
    const unsigned int reads = args->run_read->read.count;
    return (args->at < reads) ? args->run_read->read.path[args->at] : args->run_read->left.path[args->at - reads];
}

// whether the path at `at` among `run_read`'s comes up before it too
EMBED_INLINE int query_named_before(const SettleCtx *args)
{
    const char *const path = query_run_path(args);
    for (unsigned int before = 0u; before < args->at; before += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){
                .src = EMBED_CALL(query_run_path, SettleCtx, .run_read = args->run_read, .at = before),
                .other = path,
                .cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

// the file `what` as the run leaves it, the `after_size` bytes at `after`. The call shows it against the `before_size`
// bytes at `before` that the tree has, EMBED_NULL where it has none, and prints it to `context`. The text on show is in
// a cell of the max that it writes to, up to the max shown. A line that fills it holds what fit, and its 0
EMBED_INLINE void query_leaf_printed(const SettleCtx *args)
{
    const unsigned long long required =
        ((args->before_size + args->after_size) * QUERY_DISPLAYED_WIDER) + QUERY_PATH_MAX_LEN + 256ULL;
    const unsigned long long capacity = (required < QUERY_DISPLAYED_MAX) ? required : QUERY_DISPLAYED_MAX;
    char *const text = g_platform_guard->temporary_buf_alloc(capacity, g_query_owner);
    VerbaLinea displayed = mmgr_line_over(text, capacity);
    EMBED_CALL(query_path_tree_internal.leaf_show, QueryPathTreeCtx, .path = args->what,
               .tree = (args->before != EMBED_NULL) ? args->before : (const unsigned char *)"",
               .tree_size = args->before_size, .stored = args->after, .stored_size = args->after_size,
               .displayed = &displayed);
    if (text != EMBED_NULL)
    {
        EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = args->context, .text = text);
    }
    g_platform_guard->buf_release(text, g_query_owner);
}

// the answer for the file `what`: yes where the run leaves every file, no where it leaves none, else the `prompter`'s
EMBED_INLINE QueryAnswer query_leave_answer(const SettleCtx *args)
{
    if (args->leave == QUERY_LEAVE_ALL)
    {
        return QUERY_ANSWER_YES;
    }
    if (args->leave == QUERY_LEAVE_NONE)
    {
        return QUERY_ANSWER_NO;
    }
    return EMBED_CALL(args->prompter->prompt, EachPathCfg, .context = args->prompter->context, .path = args->what);
}

// the answer that every later file gets after `answer`, with `leave` before it: all after all, none after none
EMBED_INLINE QueryLeave query_leave_after(const SettleCtx *args)
{
    if (args->answer == QUERY_ANSWER_ALL)
    {
        return QUERY_LEAVE_ALL;
    }
    return (args->answer == QUERY_ANSWER_NONE) ? QUERY_LEAVE_NONE : args->leave;
}

// The file `what` let go by the writer of `run_read`, so that the file is the tree's again. A file that the tree does
// not have then gets no place. The call tells `context`. 1, or 0 with why
EMBED_INLINE int query_leaf_refused(const SettleCtx *args)
{
    if (!EMBED_CALL(query_path_bytes_size_internal.writer_let_go, QueryPathBytesSizeCtx,
                    .writer = &args->run_read->writer, .path = args->what, .err_msg = args->err_msg))
    {
        return 0;
    }
    char left_text[QUERY_PATH_MAX_LEN + 64u];
    VerbaLinea left_line = {left_text, EMBED_SIZEOF(left_text), 0ULL};
    mmgr_line_put(&left_line, "  ");
    mmgr_line_put(&left_line, args->what);
    mmgr_line_put(&left_line, " is left as the tree has it");
    if (mmgr_line_finish(&left_line) != 0ULL)
    {
        EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = args->context, .text = left_text);
    }
    return 1;
}

// The file `what` of `run_read` settled with the tree. A file that the run holds as the tree has it stays as it is.
// Else the call shows the file and takes the answer for it. `in_force` holds the answer in force before the file, and
// the call puts there the answer in force after it. 1, or 0 with why in `err_msg`.
//
// A refused file goes back to the tree's file. A file that the tree does not have is never the same as one that the run
// leaves
EMBED_INLINE int query_leaf_settled(const SettleCtx *args)
{
    const unsigned char *stored = EMBED_NULL;
    unsigned long long stored_size = 0ULL;
    if (!EMBED_CALL(query_count_name_internal.writer_current, QueryCountNameCtx, .writer = &args->run_read->writer,
                    .path = args->what, .bytes_u8s = &stored, .size_pointer = &stored_size))
    {
        return 1;
    }
    unsigned long long tree_size = 0ULL;
    const unsigned char *const tree = platform_file_mapped(args->what, &tree_size);
    const int same = (tree != EMBED_NULL) && (tree_size == stored_size) &&
                     ((tree_size == 0ULL) ||
                      (memor.cmp(&(MemoriaCfg){.src = tree, .other = stored, .bytes = (embed_word)stored_size}) == 0));
    int refused = 0;
    if (!same)
    {
        EMBED_CALL(query_leaf_printed, SettleCtx, .what = args->what, .before = tree, .before_size = tree_size,
                   .after = stored, .after_size = stored_size, .context = args->context);
        const QueryAnswer answer = EMBED_CALL(query_leave_answer, SettleCtx, .leave = *args->in_force,
                                              .prompter = args->prompter, .what = args->what);
        *args->in_force = EMBED_CALL(query_leave_after, SettleCtx, .leave = *args->in_force, .answer = answer);
        refused = (answer == QUERY_ANSWER_NO) || (answer == QUERY_ANSWER_NONE);
    }
    const int settled = !refused || EMBED_CALL(query_leaf_refused, SettleCtx, .run_read = args->run_read,
                                               .what = args->what, .context = args->context, .err_msg = args->err_msg);
    platform_file_unmapped(tree, tree_size);
    return settled;
}

// whether a step of `run_read` named the file `name` as one that it read or may leave. The call compares the names
// from the top of the tree, which the writer forms the same way for each
EMBED_INLINE int query_filed_named(const SettleCtx *args)
{
    const unsigned int count = args->run_read->read.count + args->run_read->left.count;
    int named = 0;
    for (unsigned int at = 0u; !named && (at < count); at += 1u)
    {
        char listed[QRY_NAME_MAX_LEN + 1u];
        named = qry_member_file_name(EMBED_CALL(query_run_path, SettleCtx, .run_read = args->run_read, .at = at),
                                     listed, EMBED_SIZEOF(listed)) &&
                cellul.eq(&(CatenaFinitaCfg){.src = listed, .other = args->name, .cap = EMBED_SIZEOF(listed)});
    }
    return named;
}

// the order of two filed names: below 0, 0 or above 0
static int query_filed_order(const void *left, const void *right)
{
    const QueryFiled *const one = (const QueryFiled *)left;
    const QueryFiled *const other = (const QueryFiled *)right;
    const embed_iword order =
        memor.cmp(&(MemoriaCfg){.src = one->name, .other = other->name, .bytes = EMBED_SIZEOF(one->name)});
    return (order < 0) ? -1 : ((order > 0) ? 1 : 0);
}

// Each file that `run_read` filed and no step named, settled with the tree after the named ones. The names come from
// the records of the run (qry_record_file). The call counts them, then copies them into a cell of the temporary tier at
// their count. The cell holds the room that the sort writes after them. One sort orders the names, and each name then
// settles once. 1, or 0 with why in `err_msg`
EMBED_INLINE int query_filed_settled(const SettleCtx *args)
{
    unsigned long long at = 0ULL;
    const QryRecord *record = EMBED_NULL;
    const char *file = EMBED_NULL;
    unsigned int length = 0u;
    unsigned int count = 0u;
    while (qry_member_read(&at, &record))
    {
        count += qry_record_file(record, &file, &length) ? 1u : 0u;
    }
    if (count == 0u)
    {
        return 1;
    }
    const unsigned long long bytes = 2ULL * (unsigned long long)count * EMBED_SIZEOF(QueryFiled);
    QueryFiled *const filed = g_platform_guard->temporary_buf_alloc(bytes, g_query_owner);
    if (filed == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("settle.filed-names-do-not-fit"));
        return 0;
    }
    // a cell of the temporary tier fits half the address space, whose bytes an embed_word counts
    memor.set(&(MemoriaCfg){.dst = filed, .val = 0, .bytes = (embed_word)bytes});
    unsigned int names = 0u;
    at = 0ULL;
    while ((names < count) && qry_member_read(&at, &record))
    {
        if (qry_record_file(record, &file, &length))
        {
            memor.cpy(&(MemoriaCfg){.dst = filed[names].name, .src = file, .bytes = length});
            names += 1u;
        }
    }
    (void)memor.sort(&(MemoriaCfg){.dst = filed,
                                   .bytes = EMBED_SIZEOF(QueryFiled),
                                   .scratch = filed + count,
                                   .count = names,
                                   .order = query_filed_order});
    int settled = 1;
    for (unsigned int each = 0u; settled && (each < names); each += 1u)
    {
        // each name once, and none that a step named
        if (((each != 0u) && (query_filed_order(&filed[each - 1u], &filed[each]) == 0)) ||
            EMBED_CALL(query_filed_named, SettleCtx, .run_read = args->run_read, .name = filed[each].name))
        {
            continue;
        }
        char path[QUERY_PATH_MAX_LEN];
        VerbaLinea path_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&path_line, args->run_read->writer.top);
        mmgr_line_ch(&path_line, '/');
        mmgr_line_put(&path_line, filed[each].name);
        if (mmgr_line_finish(&path_line) == 0ULL)
        {
            command_line_message_put(&(MessageCfg){.id = "settle.filed-path-does-not-fit",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"name"},
                                                   .values = (const char *const[]){filed[each].name},
                                                   .count = 1u});
            settled = 0;
            continue;
        }
        settled = EMBED_CALL(query_leaf_settled, SettleCtx, .run_read = args->run_read, .what = path,
                             .in_force = args->in_force, .prompter = args->prompter, .context = args->context,
                             .err_msg = args->err_msg);
    }
    g_platform_guard->buf_release(filed, g_query_owner);
    return settled;
}

int query_leaves_settle(const QueryContextErrMsgCtx *args)
{
    QueryLeave in_force = args->leave;
    const unsigned int count = args->run_read->read.count + args->run_read->left.count;
    int settled = 1;
    for (unsigned int at = 0u; settled && (at < count); at += 1u)
    {
        // each path once, in the order first named
        if (!EMBED_CALL(query_named_before, SettleCtx, .run_read = args->run_read, .at = at))
        {
            settled = EMBED_CALL(query_leaf_settled, SettleCtx, .run_read = args->run_read,
                                 .what = EMBED_CALL(query_run_path, SettleCtx, .run_read = args->run_read, .at = at),
                                 .in_force = &in_force, .prompter = &args->prompter, .context = args->context,
                                 .err_msg = args->err_msg);
        }
    }
    return settled && EMBED_CALL(query_filed_settled, SettleCtx, .run_read = args->run_read, .in_force = &in_force,
                                 .prompter = &args->prompter, .context = args->context, .err_msg = args->err_msg);
}
