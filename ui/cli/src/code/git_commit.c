// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// git_commit.c: the commit of chosen files, whole or in part, with one commit in each repository that holds some. It
// also marks a file in conflict after a merge as resolved, and puts back a file as the last commit had it
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "git_internal.h"

// the maximum of files that a commit takes, and the maximum of bytes in its message
#define CLI_GIT_CHOSEN 4096u

#define CLI_GIT_MESSAGE (1u << 16u)

// the bytes of the buffer for the line that git writes about a commit
#define CLI_GIT_OUTPUT_CAPACITY (1ULL << 20u)

// What one commit holds, a record of its call. The lists are in one cell sized to the files chosen and the message.
// They are the files of one repository in part and whole, the words git runs with, and the chosen paths. Then each
// chosen path's repository and whether the commit has it yet, and the paths as git takes them from the folder of
// the repository. Then the message trimmed, in a capacity of `message_capacity` bytes. Last, the repositories read
// for the commit and the path of each
typedef struct
{
    CliGitPart *own_parts;
    const char **words;
    const char **own_full_files;
    const char **paths;
    unsigned int *owner;
    int *done;
    char (*displayed)[PATH_MAX_LEN];
    char *message;
    unsigned long long message_capacity;
    CliRepositories repositories;
    const char *repos[CLI_GIT_REPOSITORIES];
} CliCommitting;

typedef struct GitCommitCtx GitCommitCtx;
struct GitCommitCtx
{
    const char *message;
    unsigned int count;
    VerbaLinea *err_msg;
    const char *const *paths;
    unsigned int first;
    unsigned int at;
    const char *folder;
    VerbaLinea *out;
    const char *const *whole;
    unsigned int full_files_count;
    const CliGitPart *parts;
    unsigned int part_count;
    const char *root;
    unsigned int repo;
    char *folder_out;
    const char *path;
    unsigned long long from;
    int push;
    int (*commit)(const GitCommitCtx *args);
    CliCommitting *committing;
};
// The space of the commit for `count` chosen paths and the trimmed `message`, with CLI_GIT_MESSAGE as the maximum of
// the message. The result is 1, or 0 with why. A 0 comes where the paths pass the maximum of a commit, or where the
// cellblock has no space for the commit
EMBED_INLINE int cli_committing_alloc(const GitCommitCtx *args)
{
    const char *message = args->message;
    if (args->count > CLI_GIT_CHOSEN)
    {
        mmgr_line_put(args->err_msg, command_line_message("git-commit.too-many-files-one"));
        return 0;
    }
    const char *from = message;
    const char *to = message + cellul.len(&(CatenaFinitaCfg){.src = message, .cap = POOL_BYTES});
    EMBED_CALL(cli_git_from_internal.trim, CliGitFromCtx, .from = &from, .to = &to);
    // the trimmed message's length, a difference of two places in it, `to` never before `from`
    const unsigned long long length = (unsigned long long)(to - from);
    const unsigned long long capacity = (length < CLI_GIT_MESSAGE) ? (length + 1ULL) : CLI_GIT_MESSAGE;
    const unsigned long long many = args->count;
    const unsigned long long parts = many * EMBED_SIZEOF(CliGitPart);
    const unsigned long long pointers = ((many + 8ULL) + (many * 2ULL)) * EMBED_SIZEOF(const char *);
    const unsigned long long marks = many * (EMBED_SIZEOF(unsigned int) + EMBED_SIZEOF(int));
    char *const cell =
        g_platform_guard->temporary_buf_alloc(parts + pointers + marks + (many * PATH_MAX_LEN) + capacity, g_git_owner);
    if (cell == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("git-commit.not-enough-memory-commit"));
        return 0;
    }
    // each list starts on the boundary of its type. The cell starts on MMGR_CARCER_ALIGN. The lengths of the parts and
    // the pointers are multiples of a pointer, and the lengths of the marks are multiples of an int
    args->committing->own_parts = (CliGitPart *)(void *)cell;
    args->committing->words = (const char **)(void *)(cell + parts);
    args->committing->own_full_files = args->committing->words + (many + 8ULL);
    args->committing->paths = args->committing->own_full_files + many;
    args->committing->owner = (unsigned int *)(void *)(cell + parts + pointers);
    args->committing->done = (int *)(void *)(args->committing->owner + many);
    args->committing->displayed = (char (*)[PATH_MAX_LEN])(void *)(cell + parts + pointers + marks);
    args->committing->message = cell + parts + pointers + marks + (many * PATH_MAX_LEN);
    args->committing->message_capacity = capacity;
    return 1;
}

// the trimmed `message` in the kept message: 1, or 0 with why where the trim leaves no text
EMBED_INLINE int git_commit_message_kept(const GitCommitCtx *args)
{
    const char *from = args->message;
    const char *to = args->message + cellul.len(&(CatenaFinitaCfg){.src = args->message, .cap = POOL_BYTES});
    EMBED_CALL(cli_git_from_internal.trim, CliGitFromCtx, .from = &from, .to = &to);
    VerbaLinea line = {args->committing->message, args->committing->message_capacity, 0ULL};
    mmgr_line_put_n(&line, from, (unsigned long long)(to - from));
    if ((from == to) || (mmgr_line_finish(&line) == 0ULL))
    {
        mmgr_line_put(args->err_msg, (from == to) ? command_line_message("git-commit.commit-needs-message")
                                                  : command_line_message("git-commit.commit-s-message-too"));
        return 0;
    }
    return 1;
}

// `paths`, `count` of them, each with `./` before it as git takes paths, put after `words` from `at`. The result is
// the count after
EMBED_INLINE unsigned int cli_displayed_words(const GitCommitCtx *args)
{
    unsigned int at = args->at;
    for (unsigned int index = 0u; index < args->count; index += 1u)
    {
        char *const displayed = args->committing->displayed[args->first + index];
        VerbaLinea line = {displayed, PATH_MAX_LEN, 0ULL};
        mmgr_line_put(&line, "./");
        mmgr_line_put(&line, args->paths[index]);
        mmgr_line_finish(&line);
        args->committing->words[at] = displayed;
        at += 1u;
    }
    return at;
}

// The commit of the files at `paths` in the repository at `folder`, with the kept message. Each file goes in with its
// current state: a change, a new file or a removal. The commit keeps each other file as the last commit had it. The
// line of git for the commit goes into `out`. The result is 1, or 0 with why
EMBED_INLINE int cli_commit_in(const GitCommitCtx *args)
{
    unsigned int count = args->count;
    VerbaLinea *out = args->out;
    VerbaLinea *err_msg = args->err_msg;
    if (count == 0u)
    {
        mmgr_line_put(err_msg, command_line_message("git-commit.no-file-chosen-commit"));
        return 0;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        char joined[PATH_MAX_LEN];
        if (!EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = args->folder, .relative = args->paths[at],
                        .joined = joined, .err_msg = err_msg))
        {
            return 0;
        }
    }
    PlatformText run_result;
    platform_text_begun(&run_result, CLI_GIT_OUTPUT_CAPACITY, platform_place_g_git_owner, PLATFORM_TIER_TEMPORARY);
    if (run_result.cell == EMBED_NULL)
    {
        mmgr_line_put(err_msg, command_line_message("git-commit.not-enough-memory-commit"));
        return 0;
    }
    args->committing->words[0] = "add";
    args->committing->words[1] = "-A";
    args->committing->words[2] = "--";
    unsigned int words = EMBED_CALL(cli_displayed_words, GitCommitCtx, .committing = args->committing,
                                    .paths = args->paths, .count = count, .first = 0u, .at = 3u);
    int made =
        EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = args->folder,
                   .request = args->committing->words, .count = words, .out = &run_result.line, .err_msg = err_msg);
    if (made)
    {
        platform_text_reset(&run_result);
        args->committing->words[0] = "commit";
        args->committing->words[1] = "-m";
        args->committing->words[2] = args->committing->message;
        args->committing->words[3] = "--";
        words = EMBED_CALL(cli_displayed_words, GitCommitCtx, .committing = args->committing, .paths = args->paths,
                           .count = count, .first = 0u, .at = 4u);
        made =
            EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = args->folder,
                       .request = args->committing->words, .count = words, .out = &run_result.line, .err_msg = err_msg);
    }
    if (made)
    {
        EMBED_CALL(cli_git_length_out_internal.commit_line, CliGitLengthOutCtx, .output = run_result.cell,
                   .length = platform_text_size(&run_result), .out = out);
    }
    platform_text_ended(&run_result);
    return made;
}

// The commit of the files of `whole` as they are now, and of the files of `parts` with their given texts, with the kept
// message. In the commit, all other files are as the last commit had them, and no other staged change goes in. The code
// makes the commit from an index of its own, read from the last commit. After the commit, the index of git takes the
// text of each committed file. A file in part keeps the rest of its changes unstaged. The line of git for the commit
// goes into `out`, and the result is 1, or 0 with why
EMBED_INLINE int cli_commit_parts_in(const GitCommitCtx *args)
{
    VerbaLinea *out = args->out;
    VerbaLinea *err_msg = args->err_msg;
    if ((args->full_files_count == 0u) && (args->part_count == 0u))
    {
        mmgr_line_put(err_msg, command_line_message("git-commit.no-file-chosen-commit"));
        return 0;
    }
    for (unsigned int at = 0u; at < (args->full_files_count + args->part_count); at += 1u)
    {
        char joined[PATH_MAX_LEN];
        if (!EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = args->folder,
                        .relative = (at < args->full_files_count) ? args->whole[at]
                                                                  : args->parts[at - args->full_files_count].path,
                        .joined = joined, .err_msg = err_msg))
        {
            return 0;
        }
    }
    static const char *const s_where[3] = {"rev-parse", "--git-path", "orior-commit-index"};
    char named[PATH_MAX_LEN];
    VerbaLinea where = {named, EMBED_SIZEOF(named), 0ULL};
    if (!EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = args->folder,
                    .request = s_where, .count = 3u, .out = &where, .err_msg = err_msg) ||
        (mmgr_line_finish(&where) == 0ULL))
    {
        return 0;
    }
    char index[PATH_MAX_LEN];
    const int absolute = EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = named) != 0ULL;
    VerbaLinea joined = {index, EMBED_SIZEOF(index), 0ULL};
    mmgr_line_put(&joined, absolute ? "" : args->folder);
    mmgr_line_put(&joined, absolute ? "" : "/");
    mmgr_line_put(&joined, named);
    mmgr_line_finish(&joined);
    PlatformText run_result;
    platform_text_begun(&run_result, CLI_GIT_OUTPUT_CAPACITY, platform_place_g_git_owner, PLATFORM_TIER_TEMPORARY);
    if (run_result.cell == EMBED_NULL)
    {
        mmgr_line_put(err_msg, command_line_message("git-commit.not-enough-memory-commit"));
        return 0;
    }
    static const char *const s_head[2] = {"read-tree", "HEAD"};
    static const char *const s_empty[2] = {"read-tree", "--empty"};
    char err_buf[PATH_MAX_LEN];
    VerbaLinea ignored = {err_buf, EMBED_SIZEOF(err_buf), 0ULL};
    int made =
        EMBED_CALL(cli_git_root_internal.run, CliGitRootCtx, .root = args->folder, .request = s_head, .count = 2u,
                   .index = index, .input = EMBED_NULL, .length = 0ULL, .out = &run_result.line, .err_msg = &ignored) ||
        EMBED_CALL(cli_git_root_internal.run, CliGitRootCtx, .root = args->folder, .request = s_empty, .count = 2u,
                   .index = index, .input = EMBED_NULL, .length = 0ULL, .out = &run_result.line, .err_msg = err_msg);
    if (made && (args->full_files_count != 0u))
    {
        platform_text_reset(&run_result);
        args->committing->words[0] = "add";
        args->committing->words[1] = "-A";
        args->committing->words[2] = "--";
        const unsigned int words =
            EMBED_CALL(cli_displayed_words, GitCommitCtx, .committing = args->committing, .paths = args->whole,
                       .count = args->full_files_count, .first = 0u, .at = 3u);
        made = EMBED_CALL(cli_git_root_internal.run, CliGitRootCtx, .root = args->folder,
                          .request = args->committing->words, .count = words, .index = index, .input = EMBED_NULL,
                          .length = 0ULL, .out = &run_result.line, .err_msg = err_msg);
    }
    for (unsigned int at = 0u; made && (at < args->part_count); at += 1u)
    {
        static const char *const s_hash[3] = {"hash-object", "-w", "--stdin"};
        char blob[NAME_MAX_LEN];
        VerbaLinea hashed = {blob, EMBED_SIZEOF(blob), 0ULL};
        made = EMBED_CALL(cli_git_root_internal.run, CliGitRootCtx, .root = args->folder, .request = s_hash,
                          .count = 3u, .index = index, .input = args->parts[at].text, .length = args->parts[at].length,
                          .out = &hashed, .err_msg = err_msg) &&
               (mmgr_line_finish(&hashed) != 0ULL);
        char list_entries[PATH_MAX_LEN * 2u];
        VerbaLinea listing = {list_entries, EMBED_SIZEOF(list_entries), 0ULL};
        const char *const ls[4] = {"ls-files", "-s", "--", args->parts[at].path};
        made = made &&
               EMBED_CALL(cli_git_root_internal.run, CliGitRootCtx, .root = args->folder, .request = ls, .count = 4u,
                          .index = index, .input = EMBED_NULL, .length = 0ULL, .out = &listing, .err_msg = err_msg);
        mmgr_line_finish(&listing);
        // the mode the index gives the file, its first word, else a plain file's
        unsigned long long mode_length = 0ULL;
        mode_length = EMBED_CALL(
            text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = list_entries, .at = mode_length,
            .size = mode_length + cellul.len(&(CatenaFinitaCfg){.src = list_entries + mode_length, .cap = POOL_BYTES}),
            .set = " \t\n");
        char info[PATH_MAX_LEN + NAME_MAX_LEN];
        VerbaLinea cacheinfo = {info, EMBED_SIZEOF(info), 0ULL};
        if (mode_length != 0ULL)
        {
            mmgr_line_put_n(&cacheinfo, list_entries, mode_length);
        }
        else
        {
            mmgr_line_put(&cacheinfo, "100644");
        }
        mmgr_line_ch(&cacheinfo, ',');
        mmgr_line_put(&cacheinfo, blob);
        mmgr_line_ch(&cacheinfo, ',');
        mmgr_line_put(&cacheinfo, args->parts[at].path);
        const char *const update[4] = {"update-index", "--add", "--cacheinfo", info};
        made = made && (mmgr_line_finish(&cacheinfo) != 0ULL) &&
               EMBED_CALL(cli_git_root_internal.run, CliGitRootCtx, .root = args->folder, .request = update,
                          .count = 4u, .index = index, .input = EMBED_NULL, .length = 0ULL, .out = &run_result.line,
                          .err_msg = err_msg);
    }
    if (made)
    {
        platform_text_reset(&run_result);
        const char *const commit[3] = {"commit", "-m", args->committing->message};
        made = EMBED_CALL(cli_git_root_internal.run, CliGitRootCtx, .root = args->folder, .request = commit,
                          .count = 3u, .index = index, .input = EMBED_NULL, .length = 0ULL, .out = &run_result.line,
                          .err_msg = err_msg);
    }
    EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = index);
    if (made)
    {
        args->committing->words[0] = "reset";
        args->committing->words[1] = "-q";
        args->committing->words[2] = "--";
        unsigned int words = EMBED_CALL(cli_displayed_words, GitCommitCtx, .committing = args->committing,
                                        .paths = args->whole, .count = args->full_files_count, .first = 0u, .at = 3u);
        for (unsigned int at = 0u; at < args->part_count; at += 1u)
        {
            const char *const path = args->parts[at].path;
            words = EMBED_CALL(cli_displayed_words, GitCommitCtx, .committing = args->committing, .paths = &path,
                               .count = 1u, .first = args->full_files_count + at, .at = words);
        }
        char reset_buf[PATH_MAX_LEN];
        VerbaLinea reset = {reset_buf, EMBED_SIZEOF(reset_buf), 0ULL};
        made = EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = args->folder,
                          .request = args->committing->words, .count = words, .out = &reset, .err_msg = err_msg);
    }
    if (made)
    {
        EMBED_CALL(cli_git_length_out_internal.commit_line, CliGitLengthOutCtx, .output = run_result.cell,
                   .length = platform_text_size(&run_result), .out = out);
    }
    platform_text_ended(&run_result);
    return made;
}

// Each chosen path, put with the repository of the tree that holds it, and the repositories read. The result is 1, or
// 0 with why where no repository holds a path
EMBED_INLINE int cli_own(const GitCommitCtx *args)
{
    const char *root = args->root;
    unsigned int count = args->count;
    // the repositories read for this commit, given back as it ends
    EMBED_CALL(cli_git_root_found_repositories.repositories, CliGitRootFoundRepositoriesCfg, .root = root,
               .found_repositories_pointer = &args->committing->repositories);
    for (unsigned int at = 0u; at < args->committing->repositories.count; at += 1u)
    {
        args->committing->repos[at] = EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg,
                                                 .text_read = &args->committing->repositories.text,
                                                 .at = args->committing->repositories.item[at].path);
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const char *const owner =
            EMBED_CALL(cli_git_count_internal.owner, CliGitCountCtx, .repos = args->committing->repos,
                       .count = args->committing->repositories.count, .path = args->paths[at],
                       .length = cellul.len(&(CatenaFinitaCfg){.src = args->paths[at], .cap = POOL_BYTES}));
        if (owner == EMBED_NULL)
        {
            command_line_message_put(&(MessageCfg){.id = "git-commit.no-repository-contains",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"paths"},
                                                   .values = (const char *const[]){args->paths[at]},
                                                   .count = 1u});
            return 0;
        }
        for (unsigned int repo = 0u; repo < args->committing->repositories.count; repo += 1u)
        {
            args->committing->owner[at] = (args->committing->repos[repo] == owner) ? repo : args->committing->owner[at];
        }
        args->committing->done[at] = 0;
    }
    return 1;
}

// the folder of repository `repo` of the tree into `folder`, sized for PATH_MAX_LEN
EMBED_INLINE void cli_repo_folder(const GitCommitCtx *args)
{
    VerbaLinea line = {args->folder_out, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->root);
    if (args->committing->repos[args->repo][0] != '\0')
    {
        mmgr_line_ch(&line, '/');
        mmgr_line_put(&line, args->committing->repos[args->repo]);
    }
    mmgr_line_finish(&line);
}

// a path of the tree as its repository's folder gives it
EMBED_INLINE const char *cli_short(const GitCommitCtx *args)
{
    const unsigned long long length =
        cellul.len(&(CatenaFinitaCfg){.src = args->committing->repos[args->repo], .cap = POOL_BYTES});
    return (length == 0ULL) ? args->path : (args->path + length + 1ULL);
}

// The commit of the files of the repository `repo` under `root` with the message. `commit` makes the commit and reads
// its files from the context. Its line goes into `out` after the lines from `from`. Where `push` asks, the code pushes
// the repository, and the words of git go after the line of the commit. The result is 1, or 0 with the line removed
// and the failure in `err_msg`
EMBED_INLINE int cli_repo_committed(const GitCommitCtx *args)
{
    char folder[PATH_MAX_LEN];
    EMBED_CALL(cli_repo_folder, GitCommitCtx, .committing = args->committing, .root = args->root, .repo = args->repo,
               .folder_out = folder);
    char error[PATH_MAX_LEN];
    VerbaLinea why = {error, EMBED_SIZEOF(error), 0ULL};
    mmgr_line_put(args->out, (args->out->at != args->from) ? "\n" : "");
    const unsigned long long line_at = args->out->at;
    GitCommitCtx committing = *args;
    committing.folder = folder;
    committing.err_msg = &why;
    int done = EMBED_CALL(git_commit_message_kept, GitCommitCtx, .committing = args->committing,
                          .message = args->message, .err_msg = &why) &&
               args->commit(&committing);
    // where the call asks, the code pushes the repository of the commit. The words of git go after the line of the
    // commit
    if (done && args->push)
    {
        mmgr_line_put(args->out, "\n");
        done = EMBED_CALL(cli_git_root_out_count_err_msg.push, CliGitRootOutCountErrMsgCfg, .root = folder,
                          .out = args->out, .err_msg = &why);
    }
    if (!done)
    {
        args->out->at = (line_at > args->from) ? (line_at - 1ULL) : line_at;
        EMBED_CALL(cli_git_length_internal.failed_after, CliGitLengthCtx, .out_read = args->out, .from_u64 = args->from,
                   .error = error, .length = why.at, .err_msg = args->err_msg);
    }
    return done;
}

int cli_git_commit(const CliGitRootOutCountCfg *args)
{
    CliCommitting committing = {0};
    if (args->count == 0u)
    {
        mmgr_line_put(args->err_msg, command_line_message("git-commit.no-file-chosen-commit"));
        return 0;
    }
    int ok = EMBED_CALL(cli_committing_alloc, GitCommitCtx, .committing = &committing, .message = args->message,
                        .count = args->count, .err_msg = args->err_msg) &&
             EMBED_CALL(cli_own, GitCommitCtx, .committing = &committing, .root = args->root, .paths = args->paths,
                        .count = args->count, .err_msg = args->err_msg);
    const unsigned long long from = args->out->at;
    for (unsigned int first = 0u; ok && (first < args->count); first += 1u)
    {
        if (committing.done[first])
        {
            continue;
        }
        const unsigned int repo = committing.owner[first];
        unsigned int group = 0u;
        for (unsigned int at = first; at < args->count; at += 1u)
        {
            if (!committing.done[at] && (committing.owner[at] == repo))
            {
                committing.own_full_files[group] = EMBED_CALL(cli_short, GitCommitCtx, .committing = &committing,
                                                              .path = args->paths[at], .repo = repo);
                committing.done[at] = 1;
                group += 1u;
            }
        }
        ok =
            EMBED_CALL(cli_repo_committed, GitCommitCtx, .committing = &committing, .root = args->root, .repo = repo,
                       .message = args->message, .out = args->out, .err_msg = args->err_msg, .from = from,
                       .push = args->push, .commit = cli_commit_in, .paths = committing.own_full_files, .count = group);
    }
    EMBED_CALL(cli_git_text.text_release, CliGitTextCfg, .text = &committing.repositories.text);
    g_platform_guard->buf_release(committing.own_parts, g_git_owner);
    return ok;
}

int cli_git_commit_parts(const CliGitRootCfg *args)
{
    CliCommitting committing = {0};
    if ((args->full_files_count == 0u) && (args->part_count == 0u))
    {
        mmgr_line_put(args->err_msg, command_line_message("git-commit.no-file-chosen-commit"));
        return 0;
    }
    const unsigned int count = args->full_files_count + args->part_count;
    int ok = EMBED_CALL(cli_committing_alloc, GitCommitCtx, .committing = &committing, .message = args->message,
                        .count = count, .err_msg = args->err_msg);
    for (unsigned int at = 0u; ok && (at < count); at += 1u)
    {
        committing.paths[at] =
            (at < args->full_files_count) ? args->whole[at] : args->parts[at - args->full_files_count].path;
    }
    ok = ok && EMBED_CALL(cli_own, GitCommitCtx, .committing = &committing, .root = args->root,
                          .paths = committing.paths, .count = count, .err_msg = args->err_msg);
    const unsigned long long from = args->out->at;
    unsigned int first = 0u;
    while (ok && (first < count))
    {
        if (committing.done[first])
        {
            first += 1u;
            continue;
        }
        const unsigned int repo = committing.owner[first];
        unsigned int own_full_files = 0u;
        unsigned int own_parts = 0u;
        for (unsigned int at = first; at < count; at += 1u)
        {
            if (committing.done[at] || (committing.owner[at] != repo))
            {
                continue;
            }
            committing.done[at] = 1;
            // where a path of `whole` is also a path of a part, the commit takes the part
            unsigned int part = args->part_count;
            for (unsigned int each = 0u; (part == args->part_count) && (each < args->part_count); each += 1u)
            {
                part = (cellul.eq(&(CatenaFinitaCfg){
                           .src = args->parts[each].path, .other = committing.paths[at], .cap = POOL_BYTES}))
                           ? each
                           : part;
            }
            if (part < args->part_count)
            {
                committing.own_parts[own_parts] =
                    (CliGitPart){EMBED_CALL(cli_short, GitCommitCtx, .committing = &committing,
                                            .path = committing.paths[at], .repo = repo),
                                 args->parts[part].text, args->parts[part].length};
                own_parts += 1u;
            }
            else
            {
                committing.own_full_files[own_full_files] = EMBED_CALL(
                    cli_short, GitCommitCtx, .committing = &committing, .path = committing.paths[at], .repo = repo);
                own_full_files += 1u;
            }
        }
        ok = EMBED_CALL(cli_repo_committed, GitCommitCtx, .committing = &committing, .root = args->root, .repo = repo,
                        .message = args->message, .out = args->out, .err_msg = args->err_msg, .from = from,
                        .push = args->push, .commit = cli_commit_parts_in, .whole = committing.own_full_files,
                        .full_files_count = own_full_files, .parts = committing.own_parts, .part_count = own_parts);
        first += 1u;
    }
    EMBED_CALL(cli_git_text.text_release, CliGitTextCfg, .text = &committing.repositories.text);
    g_platform_guard->buf_release(committing.own_parts, g_git_owner);
    return ok;
}

int cli_git_resolve(const CliGitRootErrMsgPathCfg *args)
{
    char folder[PATH_MAX_LEN];
    char displayed[PATH_MAX_LEN];
    if (!EMBED_CALL(cli_git_root_err_msg_internal.adjacent, CliGitRootErrMsgCtx, .root = args->root, .file = args->path,
                    .folder = folder, .displayed = displayed, .err_msg = args->err_msg))
    {
        return 0;
    }
    const char *const arguments[3] = {"add", "--", displayed};
    char out_buf[PATH_MAX_LEN];
    VerbaLinea out = {out_buf, EMBED_SIZEOF(out_buf), 0ULL};
    return EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = folder,
                      .request = arguments, .count = 3u, .out = &out, .err_msg = args->err_msg);
}

int cli_git_rollback(const CliGitRootErrMsgPathCfg *args)
{
    char folder[PATH_MAX_LEN];
    char displayed[PATH_MAX_LEN];
    if (!EMBED_CALL(cli_git_root_err_msg_internal.adjacent, CliGitRootErrMsgCtx, .root = args->root, .file = args->path,
                    .folder = folder, .displayed = displayed, .err_msg = args->err_msg))
    {
        return 0;
    }
    char head[PATH_MAX_LEN + 8u];
    VerbaLinea named = {head, EMBED_SIZEOF(head), 0ULL};
    mmgr_line_put(&named, "HEAD:");
    mmgr_line_put(&named, displayed);
    mmgr_line_finish(&named);
    const char *const exists_args[3] = {"cat-file", "-e", head};
    CliGitResult *const result = cli_git_alloc();
    const int exists = EMBED_CALL(cli_git_result_internal.query, CliGitResultCtx, .root = folder,
                                  .request = exists_args, .count = 3u, .result = result);
    EMBED_CALL(cli_git_result_internal.free, CliGitResultCtx, .result = result);
    if (!exists)
    {
        command_line_message_put(&(MessageCfg){.id = "git-commit.not-last-commit-delete",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){args->path},
                                               .count = 1u});
        return 0;
    }
    const char *const arguments[6] = {"restore", "--source=HEAD", "--staged", "--worktree", "--", displayed};
    char out_buf[PATH_MAX_LEN];
    VerbaLinea out = {out_buf, EMBED_SIZEOF(out_buf), 0ULL};
    return EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = folder,
                      .request = arguments, .count = 6u, .out = &out, .err_msg = args->err_msg);
}
