// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// deploy_standing.c: what a place has, against what the call last sent there and what goes now. That is the files
// changed there since the call sent them, each shown with its differences where both copies are text. Also the files
// there that the tree no longer has. Last, the record of the hashes last sent to a place, written after a send
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/messages/messages.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "deploy_internal.h"
#include "memoria_operor/memoria_operor.h"

// The lines of a text: the text, and where each line starts and its length
typedef struct
{
    const char *text;
    unsigned long long *start;
    unsigned long long *size;
} CliDeployLines;
// the max bytes of a copy at a place compared, and the max lines of a copy here compared
#define CLI_DEPLOY_COMPARED 65536u
#define CLI_DEPLOY_LINES (1u << 18u)

typedef struct
{
    const CliDeployLines *lines;
    unsigned long long size;
    unsigned int max;
    const CliDeployLines *old;
    unsigned int one;
    const CliDeployLines *new_lines;
    unsigned int other;
    const char *mark;
    const char *text;
    unsigned int index;
    const char *path;
    unsigned long long *size_pointer;
    const char *folder;
    int replace;
    int releases;
    int remove;
    int deleted;
    CliDeployPair *list;
    const char *hash;
    int first;
    VerbaLinea *record;
    CliDeployRun *run;
    struct CliDeployWork *work;
} DeployStandingCtx;
// the lines of `size` bytes of `lines->text`, as Rust's str::lines splits them, into its starts and sizes where they
// are not EMBED_NULL, `max` at max. Their count, or more than `max` where there are more
EMBED_INLINE unsigned int existing_lines(const DeployStandingCtx *args)
{
    const char *const text = args->lines->text;
    unsigned int count = 0u;
    for (unsigned long long at = 0ULL; at < args->size;)
    {
        const char *const newline =
            memor.chr(&(MemoriaCfg){.src = text + at, .bytes = (embed_word)(args->size - at), .val = (embed_u8)'\n'});
        unsigned long long end = (newline != EMBED_NULL) ? (unsigned long long)(newline - text) : args->size;
        if (count == args->max)
        {
            return args->max + 1u;
        }
        const unsigned long long start = at;
        at = (newline != EMBED_NULL) ? (end + 1u) : args->size;
        end -= ((newline != EMBED_NULL) && (end > start) && (text[end - 1u] == '\r')) ? 1u : 0u;
        if (args->lines->start != EMBED_NULL)
        {
            args->lines->start[count] = start;
            args->lines->size[count] = end - start;
        }
        count += 1u;
    }
    return count;
}

// whether line `one` of `old` and line `other` of `new_lines` are the same
EMBED_INLINE int existing_same(const DeployStandingCtx *args)
{
    unsigned int other = args->other;
    return (args->old->size[args->one] == args->new_lines->size[other]) &&
           (memor.cmp(&(MemoriaCfg){.src = args->old->text + args->old->start[args->one],
                                    .other = args->new_lines->text + args->new_lines->start[other],
                                    .bytes = (embed_word)args->old->size[args->one]}) == 0);
}

// a line printed, two spaces, a mark and a space before `size` bytes of `text`
EMBED_INLINE void existing_line_print(const DeployStandingCtx *args)
{
    char line[CLI_DEPLOY_COMPARED + 16u];
    VerbaLinea print_line = {line, EMBED_SIZEOF(line), 0ULL};
    mmgr_line_put(&print_line, "  ");
    mmgr_line_put(&print_line, args->mark);
    mmgr_line_put_n(&print_line, args->text, args->size);
    EMBED_CALL(cli_deploy_internal.print, CliDeployCtx, .work = args->work, .run = args->run, .line = &print_line);
}

void cli_deploy_difference(const CliDeployOldCtx *args)
{
    CliDeployLines olds_lines = {args->old, EMBED_NULL, EMBED_NULL};
    CliDeployLines news_lines = {args->new_text, EMBED_NULL, EMBED_NULL};
    const unsigned int olds = EMBED_CALL(existing_lines, DeployStandingCtx, .work = args->work, .run = args->run,
                                         .lines = &olds_lines, .size = args->old_size, .max = CLI_DEPLOY_COMPARED + 1u);
    const unsigned int news = EMBED_CALL(existing_lines, DeployStandingCtx, .work = args->work, .run = args->run,
                                         .lines = &news_lines, .size = args->new_size, .max = CLI_DEPLOY_LINES);
    if ((olds > CLI_DEPLOY_COMPARED + 1u) || (news > CLI_DEPLOY_LINES))
    {
        return;
    }
    // each line's start and length, the old text's then the new's, in one cell of their count
    unsigned long long *const counted = g_platform_guard->temporary_buf_alloc(
        2ULL * ((unsigned long long)olds + news + 1u) * EMBED_SIZEOF(counted[0]), g_deploy_owner);
    if (counted == EMBED_NULL)
    {
        return;
    }
    olds_lines.start = counted;
    olds_lines.size = counted + olds;
    news_lines.start = counted + (2u * olds);
    news_lines.size = counted + (2u * olds) + news;
    (void)EMBED_CALL(existing_lines, DeployStandingCtx, .work = args->work, .run = args->run, .lines = &olds_lines,
                     .size = args->old_size, .max = olds);
    (void)EMBED_CALL(existing_lines, DeployStandingCtx, .work = args->work, .run = args->run, .lines = &news_lines,
                     .size = args->new_size, .max = news);
    unsigned int head = 0u;
    while ((head < olds) && (head < news) &&
           EMBED_CALL(existing_same, DeployStandingCtx, .work = args->work, .run = args->run, .old = &olds_lines,
                      .one = head, .new_lines = &news_lines, .other = head))
    {
        head += 1u;
    }
    unsigned int tail = 0u;
    while ((head + tail < olds) && (head + tail < news) &&
           EMBED_CALL(existing_same, DeployStandingCtx, .work = args->work, .run = args->run, .old = &olds_lines,
                      .one = olds - tail - 1u, .new_lines = &news_lines, .other = news - tail - 1u))
    {
        tail += 1u;
    }
    char mark[32];
    VerbaLinea mark_line = {mark, EMBED_SIZEOF(mark), 0ULL};
    mmgr_line_put(&mark_line, "@@ line ");
    mmgr_line_decimal(&mark_line, head + 1u, 1u);
    EMBED_CALL(existing_line_print, DeployStandingCtx, .work = args->work, .run = args->run, .mark = "", .text = mark,
               .size = mark_line.at);
    for (unsigned int at = head; at < olds - tail; at += 1u)
    {
        EMBED_CALL(existing_line_print, DeployStandingCtx, .work = args->work, .run = args->run, .mark = "- ",
                   .text = args->old + olds_lines.start[at], .size = olds_lines.size[at]);
    }
    for (unsigned int at = head; at < news - tail; at += 1u)
    {
        EMBED_CALL(existing_line_print, DeployStandingCtx, .work = args->work, .run = args->run, .mark = "+ ",
                   .text = args->new_text + news_lines.start[at], .size = news_lines.size[at]);
    }
    g_platform_guard->buf_release(counted, g_deploy_owner);
}

// the copy of `path` that the place at `index` holds, read as text into a cell. The cell is the max that the call
// compares, and one byte past it. Its size goes into `size`, where it is text of 64 KB at max. The cell, or EMBED_NULL
// where it is not
EMBED_INLINE char *existing_theirs(const DeployStandingCtx *args)
{
    const char *path = args->path;
    unsigned long long *size = args->size_pointer;
    const CliDeployPosition *const place = &args->run->place[args->index];
    const unsigned long long capacity = CLI_DEPLOY_COMPARED + 2ULL;
    char *const theirs = g_platform_guard->temporary_buf_alloc(capacity, g_deploy_owner);
    VerbaLinea text = mmgr_line_over(theirs, capacity);
    int read = 0;
    if (place->here)
    {
        unsigned long long mapped = 0ULL;
        const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                      .size_pointer = &mapped, .owner = g_deploy_owner);
        read = (bytes != EMBED_NULL) && (mapped <= CLI_DEPLOY_COMPARED);
        if (read)
        {
            EMBED_CALL(json_tree_length_out.lossy, JsonTreeLengthOutCfg, .out = &text, .text_bytes = bytes,
                       .length = mapped);
        }
        g_platform_guard->buf_release((void *)(embed_word)bytes, g_deploy_owner);
    }
    else
    {
        char line[PATH_MAX_LEN * 2u];
        VerbaLinea command = {line, EMBED_SIZEOF(line), 0ULL};
        mmgr_line_put(&command, "head -c 65537 ");
        EMBED_CALL(cli_link_text_size.quote, CliLinkTextSizeCfg, .text = path,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}), .out = &command);
        mmgr_line_finish(&command);
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea none = {why, EMBED_SIZEOF(why), 0ULL};
        read = EMBED_CALL(cli_deploy_size_internal.remote_run, CliDeploySizeCtx, .work = args->work, .run = args->run,
                          .place = place, .line_text = line, .input = EMBED_NULL, .size = 0ULL, .out = &text,
                          .err_msg = &none);
    }
    *size = text.at;
    if (!read || !mmgr_line_ok(&text) || (*size > CLI_DEPLOY_COMPARED) ||
        (memor.chr(&(MemoriaCfg){.src = theirs, .bytes = (embed_word)*size, .val = 0u}) != EMBED_NULL))
    {
        g_platform_guard->buf_release(theirs, g_deploy_owner);
        return EMBED_NULL;
    }
    return theirs;
}

// the file changed at the place at `index` printed, and its differences where both copies are text
EMBED_INLINE void existing_change(const DeployStandingCtx *args)
{
    unsigned int index = args->index;
    const char *path = args->path;
    char place[PATH_MAX_LEN * 2u];
    VerbaLinea position_line = {place, EMBED_SIZEOF(place), 0ULL};
    EMBED_CALL(cli_deploy_size_internal.position_name, CliDeploySizeCtx, .work = args->work, .run = args->run,
               .place = &args->run->place[index], .out = &position_line);
    char line[PATH_MAX_LEN * 4u];
    VerbaLinea print_line = {line, EMBED_SIZEOF(line), 0ULL};
    command_line_message_put(
        &(MessageCfg){.id = args->replace ? "deploy-standing.changed-replaced" : "deploy-standing.changed-kept",
                      .out = &print_line,
                      .names = (const char *const[]){"file", "place"},
                      .values = (const char *const[]){path, place},
                      .sizes = (const unsigned long long[]){MESSAGE_WHOLE, position_line.at},
                      .count = 2u});
    EMBED_CALL(cli_deploy_internal.print, CliDeployCtx, .work = args->work, .run = args->run, .line = &print_line);
    char there[PATH_MAX_LEN * 2u];
    VerbaLinea there_line = {there, EMBED_SIZEOF(there), 0ULL};
    mmgr_line_put(&there_line, args->folder);
    mmgr_line_ch(&there_line, '/');
    mmgr_line_put(&there_line, path);
    mmgr_line_finish(&there_line);
    unsigned long long theirs_size = 0ULL;
    char *const theirs = EMBED_CALL(existing_theirs, DeployStandingCtx, .work = args->work, .run = args->run,
                                    .index = index, .path = there, .size_pointer = &theirs_size);
    const CliDeployRun *const run = args->run;
    for (unsigned int sent = 0u; (theirs != EMBED_NULL) && (sent < run->sents); sent += 1u)
    {
        if (!cellul.eq(&(CatenaFinitaCfg){.src = run->sent[sent].path, .other = path, .cap = POOL_BYTES}))
        {
            continue;
        }
        char full[(2u * PATH_MAX_LEN) + 2u];
        VerbaLinea full_line = {full, EMBED_SIZEOF(full), 0ULL};
        EMBED_CALL(cli_deploy_out_index_internal.full, CliDeployOutIndexCtx, .work = args->work, .run = args->run,
                   .index = sent, .out = &full_line);
        mmgr_line_finish(&full_line);
        unsigned long long size = 0ULL;
        const unsigned char *const ours_index = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = full,
                                                           .size_pointer = &size, .owner = g_deploy_owner);
        if ((ours_index != EMBED_NULL) &&
            EMBED_CALL(json_tree_size.utf8_valid, JsonTreeSizeCfg, .bytes = (const char *)ours_index, .size = size))
        {
            EMBED_CALL(cli_deploy_old_internal.difference, CliDeployOldCtx, .work = args->work, .run = args->run,
                       .old = theirs, .old_size = theirs_size, .new_text = (const char *)ours_index, .new_size = size);
        }
        g_platform_guard->buf_release((void *)(embed_word)ours_index, g_deploy_owner);
        break;
    }
    g_platform_guard->buf_release(theirs, g_deploy_owner);
}

// the call prints a file at the place at `index` that the tree no longer has, and what becomes of it
EMBED_INLINE void existing_remove(const DeployStandingCtx *args)
{
    char place[PATH_MAX_LEN * 2u];
    VerbaLinea position_line = {place, EMBED_SIZEOF(place), 0ULL};
    EMBED_CALL(cli_deploy_size_internal.position_name, CliDeploySizeCtx, .work = args->work, .run = args->run,
               .place = &args->run->place[args->index], .out = &position_line);
    char line[PATH_MAX_LEN * 4u];
    VerbaLinea print_line = {line, EMBED_SIZEOF(line), 0ULL};
    const char *const removed = args->releases ? "deploy-standing.gone-left-out" : "deploy-standing.gone-deleted";
    command_line_message_put(&(MessageCfg){.id = !args->remove ? "deploy-standing.gone-kept" : removed,
                                           .out = &print_line,
                                           .names = (const char *const[]){"file", "place"},
                                           .values = (const char *const[]){args->path, place},
                                           .sizes = (const unsigned long long[]){MESSAGE_WHOLE, position_line.at},
                                           .count = 2u});
    EMBED_CALL(cli_deploy_internal.print, CliDeployCtx, .work = args->work, .run = args->run, .line = &print_line);
}

// the files that the place has that changed there since the call last sent them, with their hashes there. Where
// `deleted`, those that the tree no longer has. They go into `list` where it is not EMBED_NULL, with their texts stored
// in the run's pool. Their count
EMBED_INLINE unsigned int existing_list(const DeployStandingCtx *args)
{
    CliDeployRun *const run = args->run;
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < args->work->there_count; at += 1u)
    {
        const CliDeployPair *const there = &args->work->there[at];
        const char *const ours = EMBED_CALL(cli_deploy_count_internal.ours, CliDeployCountCtx, .work = args->work,
                                            .run = args->run, .path = there->path);
        const char *const last =
            args->deleted
                ? EMBED_NULL
                : EMBED_CALL(cli_deploy_count_internal.find, CliDeployCountCtx, .work = args->work, .run = args->run,
                             .pairs = args->work->last, .count = args->work->last_count, .path = there->path);
        const int list_entries =
            args->deleted
                ? ((ours == EMBED_NULL) && (EMBED_CALL(cli_deploy_patterns_internal.left_out_by, CliDeployPatternsCtx,
                                                       .work = args->work, .run = args->run, .patterns = run->pattern,
                                                       .count = run->patterns, .path = there->path) == EMBED_NULL))
                : ((last != EMBED_NULL) &&
                   !cellul.eq(&(CatenaFinitaCfg){.src = last, .other = there->text, .cap = POOL_BYTES}) &&
                   ((ours == EMBED_NULL) ||
                    !cellul.eq(&(CatenaFinitaCfg){.src = ours, .other = there->text, .cap = POOL_BYTES})));
        if (list_entries && (args->list != EMBED_NULL))
        {
            args->list[count].path =
                EMBED_CALL(cli_deploy_pool_internal.text_store, CliDeployPoolCtx, .work = args->work, .run = args->run,
                           .pool = &run->pool, .text = there->path,
                           .size = cellul.len(&(CatenaFinitaCfg){.src = there->path, .cap = POOL_BYTES}));
            args->list[count].text =
                args->deleted
                    ? EMBED_NULL
                    : EMBED_CALL(cli_deploy_pool_internal.text_store, CliDeployPoolCtx, .work = args->work,
                                 .run = args->run, .pool = &run->pool, .text = there->text,
                                 .size = cellul.len(&(CatenaFinitaCfg){.src = there->text, .cap = POOL_BYTES}));
        }
        count += list_entries ? 1u : 0u;
    }
    return count;
}

int cli_deploy_existing(const CliDeployErrMsgIndexCtx *args)
{
    CliDeployRun *const run = args->run;
    if (!cli_deploy_err_msg_index_internal.hashes(args))
    {
        return 0;
    }
    cli_deploy_err_msg_index_internal.last_read(args);
    const unsigned int changed = EMBED_CALL(existing_list, DeployStandingCtx, .work = args->work, .run = args->run,
                                            .deleted = 0, .list = EMBED_NULL);
    const unsigned int deleted = EMBED_CALL(existing_list, DeployStandingCtx, .work = args->work, .run = args->run,
                                            .deleted = 1, .list = EMBED_NULL);
    run->changed_list[args->index] =
        (changed > 0u)
            ? EMBED_CALL(cli_deploy_pool_internal.place, CliDeployPoolCtx, .work = args->work, .run = args->run,
                         .pool = &run->pool, .size = (unsigned long long)changed * EMBED_SIZEOF(CliDeployPair))
            : EMBED_NULL;
    run->removed_list[args->index] =
        (deleted > 0u)
            ? EMBED_CALL(cli_deploy_pool_internal.place, CliDeployPoolCtx, .work = args->work, .run = args->run,
                         .pool = &run->pool, .size = (unsigned long long)deleted * EMBED_SIZEOF(CliDeployPair))
            : EMBED_NULL;
    if (!run->pool.refused)
    {
        run->changed[args->index] = EMBED_CALL(existing_list, DeployStandingCtx, .work = args->work, .run = args->run,
                                               .deleted = 0, .list = run->changed_list[args->index]);
        run->deleted[args->index] = EMBED_CALL(existing_list, DeployStandingCtx, .work = args->work, .run = args->run,
                                               .deleted = 1, .list = run->removed_list[args->index]);
    }
    if (run->pool.refused)
    {
        run->changed[args->index] = 0u;
        run->deleted[args->index] = 0u;
        mmgr_line_put(args->err_msg, command_line_message("deploy-send.more-files-than-impero"));
        return 0;
    }
    const int releases = !run->deployment.in_position && !run->place[args->index].here;
    for (unsigned int at = 0u; at < run->changed[args->index]; at += 1u)
    {
        EMBED_CALL(existing_change, DeployStandingCtx, .work = args->work, .run = args->run, .index = args->index,
                   .folder = args->folder, .path = run->changed_list[args->index][at].path, .replace = args->replace);
    }
    for (unsigned int at = 0u; at < run->deleted[args->index]; at += 1u)
    {
        EMBED_CALL(existing_remove, DeployStandingCtx, .work = args->work, .run = args->run, .index = args->index,
                   .path = run->removed_list[args->index][at].path, .releases = releases, .remove = args->remove);
    }
    return 1;
}

// a path and its hash written as a member of the record, pretty as serde_json writes it
EMBED_INLINE void existing_member(const DeployStandingCtx *args)
{
    mmgr_line_put(args->record, args->first ? "\n  " : ",\n  ");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = args->record, .text = args->path,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}));
    mmgr_line_put(args->record, ": ");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = args->record, .text = args->hash,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->hash, .cap = POOL_BYTES}));
}

void cli_deploy_record(const CliDeployErrMsgIndexCtx *args)
{
    const CliDeployRun *const run = args->run;
    char path[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(cli_deploy_index_path_internal.record_path, CliDeployIndexPathCtx, .work = args->work,
                    .run = args->run, .index = args->index, .path_out = path) ||
        !EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = path, .out = folder))
    {
        return;
    }
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder);
    const CliDeployPair *const preserved = args->replace ? EMBED_NULL : run->changed_list[args->index];
    const unsigned int preserved_count = args->replace ? 0u : run->changed[args->index];
    // the record holds a path and a hash for each file, as a place's hashes do
    PlatformText record_grown;
    platform_text_begun(&record_grown, CLI_DEPLOY_HASHES, platform_place_g_deploy_owner, PLATFORM_TIER_TEMPORARY);
    VerbaLinea *const record_line = &record_grown.line;
    mmgr_line_ch(record_line, '{');
    unsigned int sent = 0u;
    unsigned int other = 0u;
    int first = 1;
    while ((sent < run->sents) || (other < preserved_count))
    {
        int order;
        if (sent == run->sents)
        {
            order = 1;
        }
        else if (other == preserved_count)
        {
            order = -1;
        }
        else
        {
            order = EMBED_CALL(cli_deploy_left_internal.order, CliDeployLeftCtx, .work = args->work, .run = args->run,
                               .left = run->sent[sent].path, .right = preserved[other].path);
        }
        const char *const name = (order <= 0) ? run->sent[sent].path : preserved[other].path;
        const char *const hash = (order < 0) ? run->sent[sent].hash : preserved[other].text;
        EMBED_CALL(existing_member, DeployStandingCtx, .work = args->work, .run = args->run, .path = name, .hash = hash,
                   .first = first, .record = record_line);
        first = 0;
        sent += (order <= 0) ? 1u : 0u;
        other += (order >= 0) ? 1u : 0u;
    }
    mmgr_line_put(record_line, first ? "}" : "\n}");
    if (mmgr_line_ok(record_line))
    {
        (void)EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = path, .bytes = record_grown.cell,
                         .size = platform_text_size(&record_grown), .fresh = 1);
    }
    platform_text_ended(&record_grown);
}
