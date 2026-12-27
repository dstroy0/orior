// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// git.h: what git reports about the tree. That is the branch that it is on, the files that differ from the last commit
// and how, and the commits that touched a file. It is also the commits of every branch as a graph, with the files that
// each changed. Also the commit that last changed each line of a file, and the text of a file as one of those commits
// left it. In a tree that git cannot read, each of these comes back empty.
//
// Here too is what the Commit window and the Git menu tell git to do. That is to commit chosen files, push, pull where
// nothing would merge, and put a file back as the last commit left it. It is also to act on branches, put changes
// aside in a stash and bring them back, and apply a commit of another branch. Each gives the own words of git where it
// refuses. The clone of a repository into a folder of its own is here too, for File, Clone Repository and
// `imp file clone`.
//
// The calls are in cli_git.c, git_branches.c, git_changes.c, git_clone.c, git_commit.c, git_commit_output.c and
// git_graph.c. The rest are in git_head.c, git_lines.c, git_lists.c, git_log.c, git_repositories.c, git_run.c and
// git_written.c
#ifndef GIT_H
#define GIT_H
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/machine/state.h"
#include "embed_dispatch_layout.h"

typedef struct CliGitRootCfg CliGitRootCfg;
typedef struct CliGitRootOutCfg CliGitRootOutCfg;
typedef struct CliGitRootOutCountCfg CliGitRootOutCountCfg;
typedef struct CliGitLengthCfg CliGitLengthCfg;
typedef struct CliGitRootOutMessageCfg CliGitRootOutMessageCfg;
typedef struct CliGitRootReposCfg CliGitRootReposCfg;
typedef struct CliGitErrMsgCfg CliGitErrMsgCfg;
typedef struct CliGitRootOutCountErrMsgCfg CliGitRootOutCountErrMsgCfg;
typedef struct CliGitRootFileCfg CliGitRootFileCfg;
typedef struct CliGitErrMsgFolderCfg CliGitErrMsgFolderCfg;
typedef struct CliGitRootFileErrMsgCfg CliGitRootFileErrMsgCfg;
typedef struct CliGitRootQueryCfg CliGitRootQueryCfg;
typedef struct CliGitRootCommitCfg CliGitRootCommitCfg;
typedef struct CliGitRootIdCfg CliGitRootIdCfg;
typedef struct CliGitRootFileStageCfg CliGitRootFileStageCfg;
typedef struct CliGitRootErrMsgCfg CliGitRootErrMsgCfg;
typedef struct CliGitRootAheadCfg CliGitRootAheadCfg;
typedef struct CliGitOutCfg CliGitOutCfg;
typedef struct CliGitRootPathKeyCfg CliGitRootPathKeyCfg;
typedef struct CliGitRootErrMsgPathCfg CliGitRootErrMsgPathCfg;
// the tree `root`, the file at `path`, and the view `key` that stores the file
struct CliGitRootPathKeyCfg
{
    const char *root;
    const char *path;
    const char *key;
};
typedef struct CliGitTextCfg CliGitTextCfg;
typedef struct CliGitOutFoundTouchedListCfg CliGitOutFoundTouchedListCfg;
typedef struct CliGitCfg CliGitCfg;
typedef struct CliGitRootFoundBranchesCfg CliGitRootFoundBranchesCfg;
typedef struct CliGitOutFoundBranchesCfg CliGitOutFoundBranchesCfg;
typedef struct CliGitOutFoundChangedListCfg CliGitOutFoundChangedListCfg;
typedef struct CliGitOutFoundCfg CliGitOutFoundCfg;
typedef struct CliGitOutFoundGraphCfg CliGitOutFoundGraphCfg;
typedef struct CliGitOutFoundLineHistoryCfg CliGitOutFoundLineHistoryCfg;
typedef struct CliGitRootFoundRepositoriesCfg CliGitRootFoundRepositoriesCfg;
typedef struct CliGitOutFoundRepositoriesCfg CliGitOutFoundRepositoriesCfg;
typedef struct CliGitRootFoundStashesCfg CliGitRootFoundStashesCfg;
typedef struct CliGitOutFoundStashesCfg CliGitOutFoundStashesCfg;
typedef struct CliGitTextAtCfg CliGitTextAtCfg;

// the repository that File, Clone Repository offers first
#define CLI_GIT_ORIOR "https://github.com/dstroy0/orior.git"

// the max bytes of the texts of one list that the call reads from git
#define CLI_GIT_TEXT (1u << 22u)

// The texts of a list, each ended by a 0 at its place. The place 0 holds the empty text.
//
// - `bytes` and `capacity`: as the call reads the list, it writes the texts into a work cell of the temporary tier, of
//   `capacity` bytes
// - `full`: 1 where a text did not fit, and the call left it empty
// - `located`: 1 for a list that lives between the frames of the window. Its read ends with the texts moved into
//   `cell`, and the work cell given back.
// - `cell` and `used`: a movable cell of MMgr, sized to `used`
//
// A list that the call reads for one call keeps its texts in the work cell until its release
typedef struct
{
    char *bytes;
    const CarcerMovableEntry *cell;
    unsigned long long used;
    unsigned long long capacity;
    int full;
    int located;
} CliGitText;

// the texts begun empty, for a list that had none before, or one released (git_run.c)
void cli_git_text_begin(const CliGitTextCfg *args);
// `length` bytes of `from`, stored. The return is their place
unsigned int cli_git_text_append(const CliGitTextCfg *args);
// the texts of a located list, moved into a movable cell sized to them as its read ends. For another list the call does
// nothing
void cli_git_text_end(const CliGitTextCfg *args);
// the text at a place. Where the texts are in the work cell, the return points there. Else the call copies the text
// into `dst`, `capacity` bytes with its end. The return is the empty text where the list has none or `dst` is
// EMBED_NULL
const char *cli_git_text_get(const CliGitTextAtCfg *args);
// the cells of the texts released, and the list then holds none
void cli_git_text_release(const CliGitTextCfg *args);

// the max repositories, changed files, branches, stashes and commits that a list holds
#define CLI_GIT_REPOSITORIES 256u

#define CLI_GIT_CHANGED 65536u

#define CLI_GIT_BRANCHES 4096u

#define CLI_GIT_STASHES 1024u

#define CLI_GIT_COMMITS 200u

// A repository of the tree:
//
// - `path`: the path of its folder in the tree, empty for the one that the tree itself is in
// - `name`: its name
// - `branch` and `has_branch`: the branch that it is on, and whether it is on one
typedef struct
{
    unsigned int path;
    unsigned int name;
    unsigned int branch;
    int has_branch;
} CliRepository;

typedef struct
{
    CliRepository item[CLI_GIT_REPOSITORIES];
    unsigned int count;
    CliGitText text;
} CliRepositories;

// A file that differs from the last commit:
//
// - `path`: its path from the top of the tree
// - `name`: the place of its name in that path
// - `state`: one character. M for changed, A for added, D for gone, R for renamed, U for not yet tracked, and C for in
//   conflict.
typedef struct
{
    unsigned int path;
    unsigned int name;
    char state;
} CliChanged;

typedef struct
{
    CliChanged item[CLI_GIT_CHANGED];
    unsigned int count;
    CliGitText text;
} CliChangedList;

// One commit that touched a file: its id, its time in seconds since 1970, and its subject
typedef struct
{
    unsigned int id;
    long long when;
    unsigned int subject;
} CliCommit;

typedef struct
{
    CliCommit item[CLI_GIT_COMMITS];
    unsigned int count;
    CliGitText text;
} CliCommits;

// A branch, local or remote (`remote`):
//
// - `name`: its short name
// - `current`: whether the tree is on it
// - `upstream`: the branch that it follows
// - `when` and `subject`: the time of its last commit, and its subject
typedef struct
{
    unsigned int name;
    int remote;
    int current;
    unsigned int upstream;
    long long when;
    unsigned int subject;
} CliBranch;

typedef struct
{
    CliBranch item[CLI_GIT_BRANCHES];
    unsigned int count;
    CliGitText text;
} CliBranches;

// A stash, changes put aside:
//
// - `name`: its name, with `stash@{0}` the newest
// - `when`: its time in seconds since 1970
// - `subject`: the line of git for it, the branch that it came from, and its message
typedef struct
{
    unsigned int name;
    long long when;
    unsigned int subject;
} CliStash;

typedef struct
{
    CliStash item[CLI_GIT_STASHES];
    unsigned int count;
    CliGitText text;
} CliStashes;

// A file that the next commit takes in part: its path, and the text that the commit takes for it, `length` bytes
typedef struct
{
    const char *path;
    const char *text;
    unsigned long long length;
} CliGitPart;

// The changes as the window reads them (git_changes.c). That is every file under the tree that differs from the last
// commit of the repository that holds it. They are rows, in the order that git lists them. The list stays located until
// the next read. Under a file whose changes are open, there is a row for each change and a row for each line of it.
//
// `type` is one of three: a file, a change or a line. Every row carries the path of the file from the top of the tree
// (`path`), and the place of the file among the files (`file`). The call copies the path out of the texts of the list
// into the row, and `name` points into that copy.
//
// The row of a file:
//
// - `name` and `folder_length`: its name, the last part of that path, and the bytes of the folder before it
// - `state`: its state character, as cli_git_change reads it
// - `taken` and `part`: whether the next commit takes it, and whether it takes it in part, with some lines left out
// - `opens` and `open`: whether its changes can open under it, and whether they are open
//
// The row of a change:
//
// - `hunk`: the place of the change among the changes of the file
// - `from` and `to`: the first line of it in the newer text and the line after its last, counted from 0
// - `taken` and `part`: whether the commit takes some of its lines, and whether it takes some and not all
//
// The row of a line:
//
// - `hunk`: the place of its change
// - `units` and `count`: its first units, copied out of the document store, CLI_CHANGED_ROW_UNITS at max, and how many
// - `gone`: whether the older text takes it out, else the newer puts it in
// - `taken`: whether the commit takes it
#define CLI_CHANGES_ROW_FILE 0u
#define CLI_CHANGES_ROW_HUNK 1u
#define CLI_CHANGES_ROW_LINE 2u
#define CLI_CHANGED_ROW_UNITS 256u
typedef struct
{
    unsigned int type;
    char path[PATH_MAX_LEN];
    unsigned int file;
    const char *name;
    unsigned long long folder_length;
    char state;
    int taken;
    int part;
    int opens;
    int open;
    unsigned int hunk;
    unsigned int from;
    unsigned int to;
    unsigned short units[CLI_CHANGED_ROW_UNITS];
    unsigned long long count;
    int gone;
} CliChangedRow;
typedef struct CliGitChangesCfg CliGitChangesCfg;
// the max bytes of the message of the commit with its end, and of the refusal of git with its end. Then the actions of
// the head:
//
// - CLI_CHANGES_FIELD: the box of the message, which takes the keys
// - CLI_CHANGES_COMMIT and CLI_CHANGES_COMMIT_PUSH: Commit, and Commit and Push
// - CLI_CHANGES_READ: the tree read again
// - CLI_CHANGES_ROLLBACK: the files taken, rolled back
// - CLI_CHANGES_PULL and CLI_CHANGES_PUSH: the branch pulled and pushed
// - CLI_CHANGES_ALL: every file taken or left out
//
// Last, the milliseconds in which the second press of a roll back must come
#define CLI_CHANGES_MESSAGE_MAX 4096u
#define CLI_CHANGES_REFUSAL_MAX 4096u
#define CLI_CHANGES_FIELD 1u
#define CLI_CHANGES_COMMIT 2u
#define CLI_CHANGES_COMMIT_PUSH 3u
#define CLI_CHANGES_READ 4u
#define CLI_CHANGES_ROLLBACK 5u
#define CLI_CHANGES_PULL 6u
#define CLI_CHANGES_PUSH 7u
#define CLI_CHANGES_ALL 8u
#define CLI_CHANGES_ROLLBACK_MS 4000ULL
// What cli_changes_act answers: a refusal, an act that a worker has now, or a roll back armed by its first press
#define CLI_CHANGES_ACT_REFUSED 0
#define CLI_CHANGES_ACT_BEGUN 1
#define CLI_CHANGES_ACT_ARMED 2
// What cli_changes_acted answers: no act ended, git did the act, or git refused it
#define CLI_CHANGES_ACTED_NONE 0
#define CLI_CHANGES_ACTED_DONE 1
#define CLI_CHANGES_ACTED_REFUSED 2
// the changes begun. `woken` wakes the thread of the view as the watch marks the changes stale
void cli_changes_begin(const CliGitChangesCfg *args);
// the changes marked stale, from any thread
void cli_changes_stale(const CliGitChangesCfg *args);
// The changes of the tree at `root` asked for. A worker reads them, and a step of the pane puts them in place
void cli_changes_ask(const CliGitChangesCfg *args);
// 1 from the ask of a caller until the changes are in place
int cli_changes_reading(const CliGitChangesCfg *args);
// The changes that a worker read put in place, and the return is then 1. While the pane is `on`, the step also gives
// the next read to a worker. It does so where a caller asked for it, or the watch marked the changes stale
int cli_changes_step(const CliGitChangesCfg *args);
// the changes of the tree at `root` read again, for every repository of it, with how far the branch is from the remote
// that it follows. The next commit takes each file, unless the reader left it out before. The call reads none where
// `root` is EMBED_NULL
void cli_changes_read(const CliGitChangesCfg *args);
// how many rows the changes have, with the rows that are open under the files
unsigned int cli_changes_rows(const CliGitChangesCfg *args);
// how many files differ from the last commit
unsigned int cli_changes_files(const CliGitChangesCfg *args);
// the row `at`, into `row`. The return is 1, or 0 past the last
int cli_changes_row(const CliGitChangesCfg *args);
// the row `at`, toggled:
//
// - a file: left out of the next commit or taken again, with the choices of its lines cleared
// - a change: every line of it taken where the commit leaves some out, else every line left out
// - a line: left out or taken. A file goes out with its last line, and comes back with a line of it.
void cli_changes_toggle(const CliGitChangesCfg *args);
// the changes of the file of the row `at`, opened under it, or closed where they are open. They are the changes of the
// document store to its text, or of the open view where one is open on it. They are against the file as the last commit
// has it. The return is 1, or 0 where the changes cannot open. That is a file gone, not a text, or too far from that of
// the last commit
int cli_changes_open(const CliGitChangesCfg *args);
// how many files the next commit takes
unsigned int cli_changes_taken(const CliGitChangesCfg *args);
// every file taken where `on`, else every file left out
void cli_changes_take_all(const CliGitChangesCfg *args);
// the menu of the row `at`, built as the own rows of the menus: Open File, which a file gone cannot take, then Copy
// Path. The return is 1, or 0 past the last
int cli_changes_menu(const CliGitChangesCfg *args);
// `size` bytes of `text`, typed at the end of the message
void cli_changes_type(const CliGitChangesCfg *args);
// the key `name`, pressed in the box. Backspace erases the last character. The return is 1 where the box took the key
int cli_changes_key(const CliGitChangesCfg *args);
// the message, copied with its end into `text_out`, sized for CLI_CHANGES_MESSAGE_MAX. The return is its bytes
unsigned long long cli_changes_message(const CliGitChangesCfg *args);
// The act `which` for the tree at `root`, given to a worker. One act goes on at a time. The answer is one of
// CLI_CHANGES_ACT_*, and a refusal has its reason:
//
// - CLI_CHANGES_COMMIT and CLI_CHANGES_COMMIT_PUSH: the files taken, committed with the message. A file with lines left
//   out goes in with the text of the lines taken. The second one also pushes each repository that it committed to
// - CLI_CHANGES_PULL and CLI_CHANGES_PUSH: the branch pulled or pushed
// - CLI_CHANGES_ROLLBACK: the files taken, rolled back to the last commit at `now_ms`. The first press arms it, and a
//   second press within CLI_CHANGES_ROLLBACK_MS rolls
int cli_changes_act(const CliGitChangesCfg *args);
// whether an act goes on
int cli_changes_acting(const CliGitChangesCfg *args);
// The end of an act taken once, with which act it was into `which_out`. Where git did a commit, the call clears its
// message and closes the open changes. It also asks for the changes. The answer is one of CLI_CHANGES_ACTED_*
int cli_changes_acted(const CliGitChangesCfg *args);
// the path of the file `at` that the last act rolled back or took whole, into `text_out`, sized PATH_MAX_LEN. The
// return is 1, or 0 where there is none
int cli_changes_acted_file(const CliGitChangesCfg *args);
// the refusal of git to the last commit, pull, push or roll back, or why there was nothing to commit. The call copies
// it with its end into `text_out` where that is not EMBED_NULL, sized for CLI_CHANGES_REFUSAL_MAX. The return is its
// bytes, 0 where git took the last
unsigned long long cli_changes_refusal(const CliGitChangesCfg *args);
// how many commits the branch has that the remote it follows does not, into `ahead`, and the other way, into `behind`.
// They are as the last read found them. The return is 1, or 0 where it follows no remote
int cli_changes_sync(const CliGitChangesCfg *args);
struct CliGitChangesCfg
{
    const char *root;
    unsigned int at;
    CliChangedRow *row;
    const char *text;
    unsigned long long size;
    const char *name;
    unsigned long long *length_out;
    void (*woken)(void);
    int on;
    unsigned long long now_ms;
    unsigned int *ahead;
    unsigned int *behind;
    char *text_out;
    unsigned int which;
    unsigned int *which_out;
};

typedef struct
{
    void (*begin)(const CliGitChangesCfg *args);
    void (*stale)(const CliGitChangesCfg *args);
    int (*step)(const CliGitChangesCfg *args);
    void (*ask)(const CliGitChangesCfg *args);
    int (*reading)(const CliGitChangesCfg *args);
    void (*read)(const CliGitChangesCfg *args);
    unsigned int (*rows)(const CliGitChangesCfg *args);
    unsigned int (*files)(const CliGitChangesCfg *args);
    int (*row)(const CliGitChangesCfg *args);
    void (*toggle)(const CliGitChangesCfg *args);
    int (*open)(const CliGitChangesCfg *args);
    unsigned int (*taken)(const CliGitChangesCfg *args);
    void (*take_all)(const CliGitChangesCfg *args);
    int (*menu)(const CliGitChangesCfg *args);
    void (*type)(const CliGitChangesCfg *args);
    int (*key)(const CliGitChangesCfg *args);
    unsigned long long (*message)(const CliGitChangesCfg *args);
    int (*act)(const CliGitChangesCfg *args);
    int (*acting)(const CliGitChangesCfg *args);
    int (*acted)(const CliGitChangesCfg *args);
    int (*acted_file)(const CliGitChangesCfg *args);
    unsigned long long (*refusal)(const CliGitChangesCfg *args);
    int (*sync)(const CliGitChangesCfg *args);
} CliChangesNs;
EMBED_TABLE_LAYOUT(CliChangesNs, begin, stale, step, ask, reading, read, rows, files, row, toggle, open, taken,
                   take_all, menu, type, key, message, act, acting, acted, acted_file, refusal, sync);
EMBED_TABLE_STORAGE CliChangesNs cli_changes EMBED_UNUSED = {
    .begin = cli_changes_begin,
    .stale = cli_changes_stale,
    .step = cli_changes_step,
    .ask = cli_changes_ask,
    .reading = cli_changes_reading,
    .read = cli_changes_read,
    .rows = cli_changes_rows,
    .files = cli_changes_files,
    .row = cli_changes_row,
    .toggle = cli_changes_toggle,
    .open = cli_changes_open,
    .taken = cli_changes_taken,
    .take_all = cli_changes_take_all,
    .menu = cli_changes_menu,
    .type = cli_changes_type,
    .key = cli_changes_key,
    .message = cli_changes_message,
    .act = cli_changes_act,
    .acting = cli_changes_acting,
    .acted = cli_changes_acted,
    .acted_file = cli_changes_acted_file,
    .refusal = cli_changes_refusal,
    .sync = cli_changes_sync,
};

// The Git pane as the window reads it (git_log.c). It shows the repository chosen among those of the tree, and the
// branch that it is on. Until the reader chooses another, it is the repository that the tree is in. Then it shows the
// commits of every branch as a graph, or those that the query typed over the graph finds in the whole history. Under a
// commit opened come the files that it changed.
//
// The rows are the row of the branch with the commits counted, and a row for each commit. Under one opened is a row for
// each file that it changed. Where none under the tree changed, a notice row says so.
//
// After a change, the query rests CLI_GIT_LOG_REST_MS before the next read of the graph. The watch marks the graph
// stale from its thread. The authors setting, saved under `git.authors`, makes the pane show and search the author of
// each commit. The rows point into the lists read from git: the repositories, the graph and the files of each opened
// commit. Those stay valid until the next read
#define CLI_GIT_LOG_QUERY_MAX 256u
#define CLI_GIT_LOG_REST_MS 250ULL
#define CLI_GIT_LOG_DAY 11u
// the types of the rows. Then the actions of the head: the field, which takes the keys, and the choice of repository,
// which moves on to the next repository
#define CLI_GIT_LOG_ROW_BRANCH 0u
#define CLI_GIT_LOG_ROW_COMMIT 1u
#define CLI_GIT_LOG_ROW_FILE 2u
#define CLI_GIT_LOG_ROW_NONE 3u
#define CLI_GIT_LOG_FIELD 1u
#define CLI_GIT_LOG_REPO 2u
// A row:
//
// - `type`: its type
// - `text` and `text_length`: its text, and its bytes. The text is the name of the branch, the subject of the commit,
//   the name of the file, or the notice.
// - `second` and `second_length`: a second text, and its bytes. That is the commits counted, the author of the commit
//   where authors show, or the folder of the file.
// - `path` and `state`: the path of a file from the top of the tree, and its state character
// - `id` and `day`: the id of a commit, and its day as YYYY-MM-DD
// - `open` and `merge`: whether its files show, and whether it merges
// - `lane_at` and `color`: the column that its dot is in, and the number of its line
// - `across`: how many columns its strokes cross
// - `stroke` and `strokes`: its strokes, each [from, to, half, line] as the graph places them
// - `refs`: how many branches and tags are at it
//
// The call copies the text, the second text, the id and the day off the cells of the pane into the row. They go into
// its own `text_copied`, `second_copied`, `id_copied` and `day_copied`, which their pointers then name. The path of a
// file is in `text_copied`, with its name after its folder. The strokes go into `stroke_copied`,
// CLI_GIT_LOG_ROW_STROKES at max
#define CLI_GIT_LOG_TEXT (1u << 14u)
#define CLI_GIT_LOG_ID 48u
#define CLI_GIT_LOG_ROW_STROKES 64u
typedef struct
{
    unsigned int type;
    const char *text;
    unsigned long long text_length;
    const char *second;
    unsigned long long second_length;
    const char *path;
    char state;
    const char *id;
    const char *day;
    char text_copied[CLI_GIT_LOG_TEXT];
    char second_copied[NAME_MAX_LEN];
    char id_copied[CLI_GIT_LOG_ID];
    char day_copied[CLI_GIT_LOG_DAY];
    int open;
    int merge;
    unsigned int lane_at;
    unsigned int color;
    unsigned int across;
    const unsigned int (*stroke)[4];
    unsigned int strokes;
    unsigned int refs;
    unsigned int stroke_copied[CLI_GIT_LOG_ROW_STROKES][4];
} CliGitLogRow;
// A name at a commit:
//
// - `name` and `length`: the text of the branch or the tag, and its bytes. It points into `copied`, the name as git
//   writes it, copied out of the texts of the graph.
// - `head`: whether HEAD is at it
// - `tag`: whether it is a tag
typedef struct
{
    const char *name;
    unsigned long long length;
    int head;
    int tag;
    char copied[NAME_MAX_LEN];
} CliGitLogRef;
typedef struct CliGitLogCfg CliGitLogCfg;
// the pane begun. `woken` wakes the thread of the view as the watch marks the graph stale, and `entries` restore the
// authors setting
void cli_git_log_begin(const CliGitLogCfg *args);
// `size` bytes of `text`, typed into the query at `now_ms`
void cli_git_log_type(const CliGitLogCfg *args);
// the key `name`, pressed. Backspace erases the last character of the query, and Enter ends the rest. The return is 1
// for each of them, and 0 for any other key
int cli_git_log_key(const CliGitLogCfg *args);
// the action `which` of the head, taken at `now_ms` for the tree at `root`. The choice of repository moves on to the
// next repository, and the call reads the graph again
void cli_git_log_option(const CliGitLogCfg *args);
// the authors setting turned `on` or off at `now_ms`, and saved. The call reads the graph again
void cli_git_log_authors_set(const CliGitLogCfg *args);
// whether the authors setting is on
int cli_git_log_authors(const CliGitLogCfg *args);
// the query, copied with its end into `text_out`, sized for CLI_GIT_LOG_QUERY_MAX. The return is its bytes
unsigned long long cli_git_log_query(const CliGitLogCfg *args);
// the repository chosen, as `name: branch`, with how many the tree has into `count_out`
const char *cli_git_log_repo(const CliGitLogCfg *args);
// the repositories, the branch and the graph of the tree at `root`, read now, as the pane shows
void cli_git_log_relist(const CliGitLogCfg *args);
// The graph of the tree asked for. A worker reads it, and a step of the pane puts it in place
void cli_git_log_ask(const CliGitLogCfg *args);
// The graph that a worker read put in place, and the return is then 1. While the pane is `on`, the step at `now_ms`
// also gives the next read to a worker. It does so where a caller asked for it, the rest of the query passed, or the
// watch marked the graph stale
int cli_git_log_step(const CliGitLogCfg *args);
// when the rest passes. The return is 0 where no change waits
unsigned long long cli_git_log_deadline_ms(const CliGitLogCfg *args);
// the graph marked stale, from any thread
void cli_git_log_stale(const CliGitLogCfg *args);
// how many rows the pane has
unsigned int cli_git_log_rows(const CliGitLogCfg *args);
// the row `at`, into `row`. The return is 1, or 0 past the last
int cli_git_log_row(const CliGitLogCfg *args);
// the branch or tag `which` at the commit of the row `at`, into `ref`. The return is 1, or 0 past its last
int cli_git_log_ref(const CliGitLogCfg *args);
// the commit of the row `at`, opened or closed. The call reads its files from the tree at `root` as it first opens
void cli_git_log_toggle(const CliGitLogCfg *args);
// the commit whose id is `name`, opened or closed in the same way. The return is 1, or 0 where the graph has none
int cli_git_log_toggle_id(const CliGitLogCfg *args);
// the message of the commit whose id is `name`, read from the tree at `root`, into `out`. The return is 1, or 0 where
// git has none
int cli_git_log_message(const CliGitLogCfg *args);
// the menu of the row `at`, built as the own rows of the menus. For a commit, that is Open Files or Close Files, Copy
// Commit ID and Copy Commit Message. For a file, it is Copy Path. The return is 1, or 0 where the row has none
int cli_git_log_menu(const CliGitLogCfg *args);
struct CliGitLogCfg
{
    void (*woken)(void);
    const StateEntries *entries;
    const char *text;
    unsigned long long size;
    const char *name;
    unsigned int which;
    int on;
    const char *root;
    unsigned long long now_ms;
    unsigned int at;
    CliGitLogRow *row;
    CliGitLogRef *ref;
    unsigned long long *length_out;
    unsigned int *count_out;
    VerbaLinea *out;
    char *text_out;
};

typedef struct
{
    void (*begin)(const CliGitLogCfg *args);
    void (*type)(const CliGitLogCfg *args);
    int (*key)(const CliGitLogCfg *args);
    void (*option)(const CliGitLogCfg *args);
    void (*authors_set)(const CliGitLogCfg *args);
    int (*authors)(const CliGitLogCfg *args);
    unsigned long long (*query)(const CliGitLogCfg *args);
    const char *(*repo)(const CliGitLogCfg *args);
    void (*relist)(const CliGitLogCfg *args);
    void (*ask)(const CliGitLogCfg *args);
    int (*step)(const CliGitLogCfg *args);
    unsigned long long (*deadline_ms)(const CliGitLogCfg *args);
    void (*stale)(const CliGitLogCfg *args);
    unsigned int (*rows)(const CliGitLogCfg *args);
    int (*row)(const CliGitLogCfg *args);
    int (*ref)(const CliGitLogCfg *args);
    void (*toggle)(const CliGitLogCfg *args);
    int (*toggle_id)(const CliGitLogCfg *args);
    int (*message)(const CliGitLogCfg *args);
    int (*menu)(const CliGitLogCfg *args);
} CliGitLogNs;
EMBED_TABLE_LAYOUT(CliGitLogNs, begin, type, key, option, authors_set, authors, query, repo, relist, ask, step,
                   deadline_ms, stale, rows, row, ref, toggle, toggle_id, message, menu);
EMBED_TABLE_STORAGE CliGitLogNs cli_git_log EMBED_UNUSED = {
    .begin = cli_git_log_begin,
    .type = cli_git_log_type,
    .key = cli_git_log_key,
    .option = cli_git_log_option,
    .authors_set = cli_git_log_authors_set,
    .authors = cli_git_log_authors,
    .query = cli_git_log_query,
    .repo = cli_git_log_repo,
    .relist = cli_git_log_relist,
    .ask = cli_git_log_ask,
    .step = cli_git_log_step,
    .deadline_ms = cli_git_log_deadline_ms,
    .stale = cli_git_log_stale,
    .rows = cli_git_log_rows,
    .row = cli_git_log_row,
    .ref = cli_git_log_ref,
    .toggle = cli_git_log_toggle,
    .toggle_id = cli_git_log_toggle_id,
    .message = cli_git_log_message,
    .menu = cli_git_log_menu,
};

// the commit that the tree at `root` is at, into `commit`, sized for NAME_MAX_LEN. With it come its time in seconds
// since 1970, and whether the tree has no change past it. The return is 1, or 0 where the tree is in no repository or
// has no commit
int cli_git_head(const CliGitRootCommitCfg *args);
// the branch that the tree is on, into `name`, sized for NAME_MAX_LEN. Where it is on none, it is the short id of
// the commit that it is at. The return is 1, or 0 where git cannot find it
int cli_git_branch(const CliGitCfg *args);
// the name of the repository at `root`, into `name`, sized for NAME_MAX_LEN. That is the last part of the address
// of its `origin` remote, with no `.git` ending, or the name of the folder where it has no `origin`
void cli_git_name(const CliGitCfg *args);
// the repositories of the tree, by path. First comes the repository that the tree is in, where it is in one. Then come
// the folders under it, four deep at max, that hold a repository of their own, with submodules among them. The call
// does not search hidden folders, or those that a build or a package manager fills
void cli_git_repositories(const CliGitRootFoundRepositoriesCfg *args);
// the text of a file that a merge left in conflict, as one of its stages stores it, into `out`. Stage 1 is the base, 2
// the branch merged into, and 3 the branch merged. The return is 1, or 0 where git has none
int cli_git_stage_text(const CliGitRootFileStageCfg *args);
// every file under the tree that differs from the last commit of the repository that holds it, by its path in the
// tree. Where `named`, that is for the `count` repositories at `repos`, else for every one of the tree
void cli_git_change(const CliGitRootReposCfg *args);
// the files at `paths`, committed with `message`, each as it is, in the repository that holds it. There is a commit to
// each repository that holds some. Where `push`, the call pushes each repository that it committed to. The line of git
// for each commit goes into `out`. The return is 1, or 0 with the reason in `err_msg`
int cli_git_commit(const CliGitRootOutCountCfg *args);
// the files of `whole` as each is, and the files of `parts` with the text that each must carry. The call commits and
// pushes them in the same way, with the same return
int cli_git_commit_parts(const CliGitRootCfg *args);
// git, run at `root` with `args`, `count` of them, and with nothing to answer a prompt. What it wrote goes into `out`.
// The return is 1, or 0 with what it reported as wrong
int cli_git_run(const CliGitRootOutCountErrMsgCfg *args);
// every local and remote branch, the one with the newest commit first, less the HEAD of each remote
void cli_git_branches(const CliGitRootFoundBranchesCfg *args);
// what the branches list asks for a branch:
//
// - `create` makes one from the branch open, and goes on it.
// - `switch` goes on one. A remote one becomes a local branch that follows it.
// - `rename` names it `to`.
// - `delete` takes it out where another branch merged its commits, and `delete-unmerged` where none did.
// - `merge` merges it into the branch open.
// - `rebase` puts the own commits of the branch open on it.
//
// The words of git go into `out`. The return is 1, or 0 with the reason
int cli_git_branch_act(const CliGitRootOutCfg *args);
// every stash, the newest first
void cli_git_stashes(const CliGitRootFoundStashesCfg *args);
// what the stashes list asks:
//
// - `push` puts every change aside, new files with them, under `message` where the reader gives one.
// - `apply` brings stash `name` back, and keeps it.
// - `pop` brings it back, and drops it where it comes back whole.
// - `drop` throws it away.
//
// The words of git go into `out`. The return is 1, or 0 with the reason
int cli_git_stash_act(const CliGitRootOutMessageCfg *args);
// the commits of other branches, local and remote, that the branch the tree is on does not hold, with merges aside, the
// newest first. A commit already applied to it under another id is not one of them
void cli_git_elsewhere(const CliGitRootFileErrMsgCfg *args);
// commit `id`, applied to the branch that the tree is on as a commit of its own. The words of git go into `out`. The
// return is 1, or 0 with the reason. Where the change does not fit, the files stay in conflict for the merge window
int cli_git_cherry_pick(const CliGitRootFileCfg *args);
// a file that a merge left in conflict, marked resolved as it now is, by a stage of it. The return is 1, or 0 with the
// reason
int cli_git_resolve(const CliGitRootErrMsgPathCfg *args);
// the branch, pushed to the remote that it follows, or to origin under its own name where it follows none. The words
// of git go into `out`. The return is 1, or 0 with the reason
int cli_git_push(const CliGitRootOutCountErrMsgCfg *args);
// the commits of the remote branch that it follows, brought in only where its own commits are all among them, with the
// same return
int cli_git_pull(const CliGitRootOutCountErrMsgCfg *args);
// how many commits the branch has that its remote does not, and the other way. The return is 1, or 0 where it follows
// no remote
int cli_git_ahead_behind(const CliGitRootAheadCfg *args);
// the file at `path`, put back as the last commit left it, with its changes in the tree and in the stage taken back.
// The call refuses a file that the last commit does not hold. The return is 1, or 0 with the reason
int cli_git_rollback(const CliGitRootErrMsgPathCfg *args);
// the commits that touched `file`, the newest first, through its renames. The return is 1, or 0 with the reason
int cli_git_commits(const CliGitRootFileErrMsgCfg *args);
// the text of `file` as commit `id` left it, into `out`. The return is 1, or 0 with the reason
int cli_git_text_at(const CliGitRootFileCfg *args);
// the same, as the first parent of `id` left it. The return is 1, or 0 where the commit has no parent or the parent
// does not hold the file
int cli_git_text_before(const CliGitRootFileCfg *args);
// the same, as the last commit left it. The return is 1, or 0 where git does not keep the tree or the last commit does
// not hold the file
int cli_git_head_text(const CliGitRootFileStageCfg *args);
// the file at `path` of the tree at `root` as the last commit has it, read on a worker. The call stores it beside the
// text under `key` in the document store, or none where the last commit does not hold it. The call returns at once
void cli_git_head_later(const CliGitRootPathKeyCfg *args);
// who made commit `id`, into `name`, and its subject, into `subject`. The return is 1, or 0 where git cannot find it
int cli_git_new_by(const CliGitRootIdCfg *args);

// the max commits that the graph draws, which is also the max that a search over them finds. Then the max parents and
// names of a commit stored, and the max strokes of every row
#define CLI_GIT_GRAPH 2000u

#define CLI_GIT_PARENTS 16u

#define CLI_GIT_REFS 32u

#define CLI_GIT_STROKES (1u << 17u)

// One commit of the graph:
//
// - `id`, `parent` and `author`: its id, its parents, and its author
// - `when`: when its author made it, in seconds since 1970
// - `ref`: the branches and tags that are at it
// - `subject`: its subject
// - `lane_at` and `color`: the column that its dot is in, and the number of the line that it is on
// - `first_stroke` and `stroke_count`: its strokes, `stroke_count` from `first_stroke` of those of the graph
// - `across`: how many columns the row crosses, at the dot and at the ends of every stroke
//
// Each stroke is `[from, to, half, color]`. Where `half` is 0, it goes from column `from` at the top of the row to
// column `to` at its middle. Where it is 1, it goes from `from` at the middle to `to` at the bottom.
typedef struct
{
    unsigned int id;
    unsigned int parent[CLI_GIT_PARENTS];
    unsigned int parents;
    unsigned int author;
    long long when;
    unsigned int ref[CLI_GIT_REFS];
    unsigned int refs;
    unsigned int subject;
    unsigned int lane_at;
    unsigned int color;
    unsigned int first_stroke;
    unsigned int stroke_count;
    unsigned int across;
} CliDrawn;

typedef struct
{
    CliDrawn item[CLI_GIT_GRAPH];
    unsigned int count;
    unsigned int stroke[CLI_GIT_STROKES][4];
    unsigned int strokes;
    CliGitText text;
} CliGraph;

// the commits of every branch as a graph, the newest first and none before its children, each on a line of its own
// (git_graph.c). With a `query`, the call takes the commits from the whole history whose subject, id or branches hold
// each of its words, in any case. Where `authors`, their author counts too
void cli_git_graph(const CliGitRootQueryCfg *args);

// the max files that the report of a commit names as changed
#define CLI_GIT_TOUCHED 16384u

// A file that a commit changed from its first parent, or from nothing where it has none:
//
// - `path`: its path under the tree
// - `state`: its state character. M for changed, A for added, D for gone, and R for renamed.
// - `was` and `has_was`: the path that it had before a rename
typedef struct
{
    unsigned int path;
    char state;
    unsigned int was;
    int has_was;
} CliTouched;

typedef struct
{
    CliTouched item[CLI_GIT_TOUCHED];
    unsigned int count;
    CliGitText text;
} CliTouchedList;

// the files under the tree that commit `id` changed: 1, or 0 with why given (git_lists.c)
int cli_git_touch(const CliGitRootErrMsgCfg *args);

// the max lines of a file and the max commits its history contains
#define CLI_GIT_LINES (1u << 20u)

#define CLI_GIT_LINE_COMMITS 65536u

// A commit that last changed some line of a file:
//
// - `id`, `author` and `subject`: its id, its author and its subject
// - `when`: when its author made it, in seconds since 1970
// - `path` and `has_path`: the path of the file under the tree, as the commit left it
// - `parent` and `has_parent`: the commit before it, where there is one
// - `was` and `has_was`: the path that the file had in that commit
typedef struct
{
    unsigned int id;
    unsigned int author;
    long long when;
    unsigned int subject;
    unsigned int path;
    int has_path;
    unsigned int parent;
    int has_parent;
    unsigned int was;
    int has_was;
} CliLineCommit;

// The commit that last changed each line of a file. For each line, `line` stores the place of its commit in `commit`,
// or -1 for a line that no commit holds yet
typedef struct
{
    CliLineCommit commit[CLI_GIT_LINE_COMMITS];
    unsigned int commits;
    int line[CLI_GIT_LINES];
    unsigned int lines;
    CliGitText text;
} CliLineHistory;

// the commit that last changed each line of `file`, as `text` holds it, `length` bytes (git_lines.c). That is the file
// as the editor has it, edits and all. A line that the last commit does not hold has no commit. The return is 1, or 0
// with the reason
int cli_git_line_history(const CliGitLengthCfg *args);

// the folder that a clone goes in where the reader names none: the home of the reader. It goes into `folder`, sized for
// PATH_MAX_LEN. The return is 1, or 0 where there is none (git_clone.c)
int cli_git_clone_parent(const CliGitErrMsgFolderCfg *args);
// the folder that File, Open, Repository clones into: an own folder of orior, apart from that of the reader. It goes
// into `folder` in the same way, with the same return
int cli_git_opened_parent(const CliGitErrMsgFolderCfg *args);
// `folder` made a repository, as git init does. The call leaves a folder that is a repository already as it is. This
// call and the two below each give 1, or 0 with the reason
int cli_git_init(const CliGitOutCfg *args);
// the folder that a clone of `url` makes under `parent`, into `folder`. That is the last part of the address with no
// `.git`, as git itself names it
int cli_git_clone_folder(const CliGitErrMsgFolderCfg *args);
// `url` cloned into `target`, a folder that is not there yet or is empty. The call passes each line of the progress of
// git to `progress_line` as it comes, with whether the line is whole
int cli_git_clone(const CliGitErrMsgCfg *args);

struct CliGitRootCfg
{
    const char *root;
    VerbaLinea *out;
    const char *message;
    VerbaLinea *err_msg;
    const char *const *whole;
    unsigned int full_files_count;
    const CliGitPart *parts;
    unsigned int part_count;
    int push;
};

struct CliGitRootOutCfg
{
    const char *root;
    VerbaLinea *out;
    VerbaLinea *err_msg;
    const char *act;
    const char *name_read;
    const char *to;
};

struct CliGitRootOutCountCfg
{
    const char *root;
    VerbaLinea *out;
    unsigned int count;
    const char *message;
    const char *const *paths;
    VerbaLinea *err_msg;
    int push;
};

struct CliGitLengthCfg
{
    unsigned long long length;
    const char *root;
    const char *file;
    VerbaLinea *err_msg;
    const char *text_text;
    CliLineHistory *found_line_history_pointer;
};

struct CliGitRootOutMessageCfg
{
    const char *root;
    VerbaLinea *out;
    const char *message;
    VerbaLinea *err_msg;
    const char *act;
    const char *name_read;
};

struct CliGitRootReposCfg
{
    const char *root;
    const char *const *repos;
    unsigned int count;
    int named;
    CliChangedList *found_changed_list_pointer;
};

struct CliGitErrMsgCfg
{
    VerbaLinea *err_msg;
    const char *url;
    const char *target;
    void (*progress_line)(const EachLineEndedCfg *args);
    void *context;
};

struct CliGitRootOutCountErrMsgCfg
{
    const char *root;
    VerbaLinea *out;
    unsigned int count;
    VerbaLinea *err_msg;
    const char *const *request;
};

struct CliGitRootFileCfg
{
    const char *root;
    const char *file;
    VerbaLinea *out;
    VerbaLinea *err_msg;
    const char *id;
};

struct CliGitErrMsgFolderCfg
{
    VerbaLinea *err_msg;
    char *folder;
    const char *url;
    const char *parent;
};

struct CliGitRootFileErrMsgCfg
{
    const char *root;
    const char *file;
    VerbaLinea *err_msg;
    CliCommits *found;
};

struct CliGitRootQueryCfg
{
    const char *root;
    const char *query;
    int authors;
    CliGraph *found_graph_pointer;
};

struct CliGitRootCommitCfg
{
    const char *root;
    char *commit;
    long long *when;
    int *clean;
};

struct CliGitRootIdCfg
{
    const char *root;
    const char *id;
    VerbaLinea *name_verba_linea_pointer;
    VerbaLinea *subject;
};

struct CliGitRootFileStageCfg
{
    const char *root;
    const char *file;
    unsigned int stage;
    VerbaLinea *out;
};

struct CliGitRootErrMsgCfg
{
    const char *root;
    VerbaLinea *err_msg;
    const char *id;
    CliTouchedList *found_touched_list_pointer;
};

struct CliGitRootAheadCfg
{
    const char *root;
    unsigned int *ahead;
    unsigned int *behind;
};

struct CliGitOutCfg
{
    VerbaLinea *out;
    VerbaLinea *err_msg;
    const char *folder_read;
};

struct CliGitRootErrMsgPathCfg
{
    const char *root;
    VerbaLinea *err_msg;
    const char *path;
};

struct CliGitTextCfg
{
    CliGitText *text;
    const char *from;
    unsigned long long length;
};

struct CliGitOutFoundTouchedListCfg
{
    VerbaLinea *out;
    const CliTouchedList *found_touched_list_pointer_other;
    const char *repo;
};

struct CliGitCfg
{
    const char *root;
    char *name;
};

struct CliGitRootFoundBranchesCfg
{
    const char *root;
    CliBranches *found_branches_pointer;
};

struct CliGitOutFoundBranchesCfg
{
    VerbaLinea *out;
    const CliBranches *found_branches_pointer_other;
};

struct CliGitOutFoundChangedListCfg
{
    VerbaLinea *out;
    const CliChangedList *found_changed_list_pointer_other;
};

struct CliGitOutFoundCfg
{
    VerbaLinea *out;
    const CliCommits *found_read;
};

struct CliGitOutFoundGraphCfg
{
    VerbaLinea *out;
    const CliGraph *found_graph_pointer_other;
};

struct CliGitOutFoundLineHistoryCfg
{
    VerbaLinea *out;
    const CliLineHistory *found_line_history_pointer_other;
};

struct CliGitRootFoundRepositoriesCfg
{
    const char *root;
    CliRepositories *found_repositories_pointer;
};

struct CliGitOutFoundRepositoriesCfg
{
    VerbaLinea *out;
    const CliRepositories *found_repositories_pointer_other;
};

struct CliGitRootFoundStashesCfg
{
    const char *root;
    CliStashes *found_stashes_pointer;
};

struct CliGitOutFoundStashesCfg
{
    VerbaLinea *out;
    const CliStashes *found_stashes_pointer_other;
};

struct CliGitTextAtCfg
{
    const CliGitText *text_read;
    unsigned int at;
    char *dst;
    unsigned long long capacity;
};

typedef struct
{
    void (*text_begin)(const CliGitTextCfg *args);
    unsigned int (*text_append)(const CliGitTextCfg *args);
    void (*text_end)(const CliGitTextCfg *args);
    void (*text_release)(const CliGitTextCfg *args);
} CliGitTextNs;
EMBED_TABLE_LAYOUT(CliGitTextNs, text_begin, text_append, text_end, text_release);
EMBED_TABLE_STORAGE CliGitTextNs cli_git_text EMBED_UNUSED = {
    .text_begin = cli_git_text_begin,
    .text_append = cli_git_text_append,
    .text_end = cli_git_text_end,
    .text_release = cli_git_text_release,
};

typedef struct
{
    const char *(*text_get)(const CliGitTextAtCfg *args);
} CliGitTextAtNs;
EMBED_TABLE_LAYOUT(CliGitTextAtNs, text_get);
EMBED_TABLE_STORAGE CliGitTextAtNs cli_git_text_at_table EMBED_UNUSED = {
    .text_get = cli_git_text_get,
};

typedef struct
{
    int (*head)(const CliGitRootCommitCfg *args);
} CliGitRootCommitNs;
EMBED_TABLE_LAYOUT(CliGitRootCommitNs, head);
EMBED_TABLE_STORAGE CliGitRootCommitNs cli_git_root_commit EMBED_UNUSED = {
    .head = cli_git_head,
};

typedef struct
{
    int (*branch)(const CliGitCfg *args);
    void (*name)(const CliGitCfg *args);
} CliGitNs;
EMBED_TABLE_LAYOUT(CliGitNs, branch, name);
EMBED_TABLE_STORAGE CliGitNs cli_git_table EMBED_UNUSED = {
    .branch = cli_git_branch,
    .name = cli_git_name,
};

typedef struct
{
    void (*repositories)(const CliGitRootFoundRepositoriesCfg *args);
} CliGitRootFoundRepositoriesNs;
EMBED_TABLE_LAYOUT(CliGitRootFoundRepositoriesNs, repositories);
EMBED_TABLE_STORAGE CliGitRootFoundRepositoriesNs cli_git_root_found_repositories EMBED_UNUSED = {
    .repositories = cli_git_repositories,
};

typedef struct
{
    int (*stage_text)(const CliGitRootFileStageCfg *args);
    int (*head_text)(const CliGitRootFileStageCfg *args);
} CliGitRootFileStageNs;
EMBED_TABLE_LAYOUT(CliGitRootFileStageNs, stage_text, head_text);
EMBED_TABLE_STORAGE CliGitRootFileStageNs cli_git_root_file_stage EMBED_UNUSED = {
    .stage_text = cli_git_stage_text,
    .head_text = cli_git_head_text,
};

typedef struct
{
    void (*change)(const CliGitRootReposCfg *args);
} CliGitRootReposNs;
EMBED_TABLE_LAYOUT(CliGitRootReposNs, change);
EMBED_TABLE_STORAGE CliGitRootReposNs cli_git_root_repos EMBED_UNUSED = {
    .change = cli_git_change,
};

typedef struct
{
    int (*commit)(const CliGitRootOutCountCfg *args);
} CliGitRootOutCountNs;
EMBED_TABLE_LAYOUT(CliGitRootOutCountNs, commit);
EMBED_TABLE_STORAGE CliGitRootOutCountNs cli_git_root_out_count EMBED_UNUSED = {
    .commit = cli_git_commit,
};

typedef struct
{
    int (*commit_parts)(const CliGitRootCfg *args);
} CliGitRootNs;
EMBED_TABLE_LAYOUT(CliGitRootNs, commit_parts);
EMBED_TABLE_STORAGE CliGitRootNs cli_git_root EMBED_UNUSED = {
    .commit_parts = cli_git_commit_parts,
};

typedef struct
{
    int (*run)(const CliGitRootOutCountErrMsgCfg *args);
    int (*push)(const CliGitRootOutCountErrMsgCfg *args);
    int (*pull)(const CliGitRootOutCountErrMsgCfg *args);
} CliGitRootOutCountErrMsgNs;
EMBED_TABLE_LAYOUT(CliGitRootOutCountErrMsgNs, run, push, pull);
EMBED_TABLE_STORAGE CliGitRootOutCountErrMsgNs cli_git_root_out_count_err_msg EMBED_UNUSED = {
    .run = cli_git_run,
    .push = cli_git_push,
    .pull = cli_git_pull,
};

typedef struct
{
    void (*branches)(const CliGitRootFoundBranchesCfg *args);
} CliGitRootFoundBranchesNs;
EMBED_TABLE_LAYOUT(CliGitRootFoundBranchesNs, branches);
EMBED_TABLE_STORAGE CliGitRootFoundBranchesNs cli_git_root_found_branches EMBED_UNUSED = {
    .branches = cli_git_branches,
};

typedef struct
{
    int (*branch_act)(const CliGitRootOutCfg *args);
} CliGitRootOutNs;
EMBED_TABLE_LAYOUT(CliGitRootOutNs, branch_act);
EMBED_TABLE_STORAGE CliGitRootOutNs cli_git_root_out EMBED_UNUSED = {
    .branch_act = cli_git_branch_act,
};

typedef struct
{
    void (*stashes)(const CliGitRootFoundStashesCfg *args);
} CliGitRootFoundStashesNs;
EMBED_TABLE_LAYOUT(CliGitRootFoundStashesNs, stashes);
EMBED_TABLE_STORAGE CliGitRootFoundStashesNs cli_git_root_found_stashes EMBED_UNUSED = {
    .stashes = cli_git_stashes,
};

typedef struct
{
    int (*stash_act)(const CliGitRootOutMessageCfg *args);
} CliGitRootOutMessageNs;
EMBED_TABLE_LAYOUT(CliGitRootOutMessageNs, stash_act);
EMBED_TABLE_STORAGE CliGitRootOutMessageNs cli_git_root_out_message EMBED_UNUSED = {
    .stash_act = cli_git_stash_act,
};

typedef struct
{
    void (*elsewhere)(const CliGitRootFileErrMsgCfg *args);
    int (*commits)(const CliGitRootFileErrMsgCfg *args);
} CliGitRootFileErrMsgNs;
EMBED_TABLE_LAYOUT(CliGitRootFileErrMsgNs, elsewhere, commits);
EMBED_TABLE_STORAGE CliGitRootFileErrMsgNs cli_git_root_file_err_msg EMBED_UNUSED = {
    .elsewhere = cli_git_elsewhere,
    .commits = cli_git_commits,
};

typedef struct
{
    int (*cherry_pick)(const CliGitRootFileCfg *args);
    int (*text_at)(const CliGitRootFileCfg *args);
    int (*text_before)(const CliGitRootFileCfg *args);
} CliGitRootFileNs;
EMBED_TABLE_LAYOUT(CliGitRootFileNs, cherry_pick, text_at, text_before);
EMBED_TABLE_STORAGE CliGitRootFileNs cli_git_root_file EMBED_UNUSED = {
    .cherry_pick = cli_git_cherry_pick,
    .text_at = cli_git_text_at,
    .text_before = cli_git_text_before,
};

typedef struct
{
    int (*resolve)(const CliGitRootErrMsgPathCfg *args);
    int (*rollback)(const CliGitRootErrMsgPathCfg *args);
} CliGitRootErrMsgPathNs;
EMBED_TABLE_LAYOUT(CliGitRootErrMsgPathNs, resolve, rollback);
EMBED_TABLE_STORAGE CliGitRootErrMsgPathNs cli_git_root_err_msg_path EMBED_UNUSED = {
    .resolve = cli_git_resolve,
    .rollback = cli_git_rollback,
};

typedef struct
{
    int (*ahead_behind)(const CliGitRootAheadCfg *args);
} CliGitRootAheadNs;
EMBED_TABLE_LAYOUT(CliGitRootAheadNs, ahead_behind);
EMBED_TABLE_STORAGE CliGitRootAheadNs cli_git_root_ahead EMBED_UNUSED = {
    .ahead_behind = cli_git_ahead_behind,
};

typedef struct
{
    int (*new_by)(const CliGitRootIdCfg *args);
} CliGitRootIdNs;
EMBED_TABLE_LAYOUT(CliGitRootIdNs, new_by);
EMBED_TABLE_STORAGE CliGitRootIdNs cli_git_root_id EMBED_UNUSED = {
    .new_by = cli_git_new_by,
};

typedef struct
{
    void (*graph)(const CliGitRootQueryCfg *args);
} CliGitRootQueryNs;
EMBED_TABLE_LAYOUT(CliGitRootQueryNs, graph);
EMBED_TABLE_STORAGE CliGitRootQueryNs cli_git_root_query EMBED_UNUSED = {
    .graph = cli_git_graph,
};

typedef struct
{
    int (*touch)(const CliGitRootErrMsgCfg *args);
} CliGitRootErrMsgNs;
EMBED_TABLE_LAYOUT(CliGitRootErrMsgNs, touch);
EMBED_TABLE_STORAGE CliGitRootErrMsgNs cli_git_root_err_msg EMBED_UNUSED = {
    .touch = cli_git_touch,
};

typedef struct
{
    int (*line_history)(const CliGitLengthCfg *args);
} CliGitLengthNs;
EMBED_TABLE_LAYOUT(CliGitLengthNs, line_history);
EMBED_TABLE_STORAGE CliGitLengthNs cli_git_length EMBED_UNUSED = {
    .line_history = cli_git_line_history,
};

typedef struct
{
    int (*clone_parent)(const CliGitErrMsgFolderCfg *args);
    int (*opened_parent)(const CliGitErrMsgFolderCfg *args);
    int (*clone_folder)(const CliGitErrMsgFolderCfg *args);
} CliGitErrMsgFolderNs;
EMBED_TABLE_LAYOUT(CliGitErrMsgFolderNs, clone_parent, opened_parent, clone_folder);
EMBED_TABLE_STORAGE CliGitErrMsgFolderNs cli_git_err_msg_folder EMBED_UNUSED = {
    .clone_parent = cli_git_clone_parent,
    .opened_parent = cli_git_opened_parent,
    .clone_folder = cli_git_clone_folder,
};

typedef struct
{
    int (*init)(const CliGitOutCfg *args);
} CliGitOutNs;
EMBED_TABLE_LAYOUT(CliGitOutNs, init);
EMBED_TABLE_STORAGE CliGitOutNs cli_git_out EMBED_UNUSED = {
    .init = cli_git_init,
};

typedef struct
{
    int (*clone)(const CliGitErrMsgCfg *args);
} CliGitErrMsgNs;
EMBED_TABLE_LAYOUT(CliGitErrMsgNs, clone);
EMBED_TABLE_STORAGE CliGitErrMsgNs cli_git_err_msg EMBED_UNUSED = {
    .clone = cli_git_clone,
};

#endif
