// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// deploy_internal.h: what the sources of the deployment share. That is the deployments that deploy.json names, the
// places that one sends to, and the files that it sends and leaves out. Also what each place has against what goes
#ifndef DEPLOY_INTERNAL_H
#define DEPLOY_INTERNAL_H
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../comms/link.h"
#include "deploy.h"
#include "embed_dispatch_layout.h"

typedef struct CliDeployErrMsgCtx CliDeployErrMsgCtx;
typedef struct CliDeploySizeCtx CliDeploySizeCtx;
typedef struct CliDeployErrMsgIndexCtx CliDeployErrMsgIndexCtx;
typedef struct CliDeployRootCtx CliDeployRootCtx;
typedef struct CliDeployErrMsgPathCtx CliDeployErrMsgPathCtx;
typedef struct CliDeployOldCtx CliDeployOldCtx;
typedef struct CliDeployTextCtx CliDeployTextCtx;
typedef struct CliDeployCountCtx CliDeployCountCtx;
typedef struct CliDeploySizePatternCtx CliDeploySizePatternCtx;
typedef struct CliDeployPatternsCtx CliDeployPatternsCtx;
typedef struct CliDeployOutCtx CliDeployOutCtx;
typedef struct CliDeployPoolCtx CliDeployPoolCtx;
typedef struct CliDeployOutIndexCtx CliDeployOutIndexCtx;
typedef struct CliDeployInTreeCtx CliDeployInTreeCtx;
typedef struct CliDeployLeftCtx CliDeployLeftCtx;
typedef struct CliDeployIndexCtx CliDeployIndexCtx;
typedef struct CliDeployIndexPathCtx CliDeployIndexPathCtx;
typedef struct CliDeployOutSecondsCtx CliDeployOutSecondsCtx;
typedef struct CliDeployCtx CliDeployCtx;

// the bytes a pool holds, fixed, outside the cellblock
#define CLI_DEPLOY_POOL_BYTES (8u << 20u)

// the max bytes of a shell line that a deployment runs and of the listing of a machine's releases. Also the max bytes
// of the hashes of the files that a place has
#define CLI_DEPLOY_LINE (1ULL << 20u)
#define CLI_DEPLOY_HASHES (32ULL << 20u)

// A deployment: its name, the folder whose files go, the patterns of the files that stay, and the places. Also how many
// releases each place keeps, and whether its files go into each place's folder itself
typedef struct
{
    const char *name;
    const char *from;
    const char **exclude;
    unsigned int excludes;
    const char **to;
    unsigned int tos;
    unsigned long long retain;
    int in_position;
} CliDeployment;

// A place a deployment sends to: a machine impero reaches, or a folder on this one, by its path
typedef struct
{
    int here;
    CliLinkAddress address;
    char path[PATH_MAX_LEN];
} CliDeployPosition;

// A file that a deployment sends: its path under the folder sent, and its mode. Also the SHA-256 of its bytes, empty
// where the code could not read them
typedef struct
{
    const char *path;
    unsigned int mode;
    char hash[65];
} CliDeploySent;

// A path and a text beside it. That is a file that the deployment leaves out and the pattern that leaves it out, or a
// file at a place and its hash
typedef struct
{
    const char *path;
    const char *text;
} CliDeployPair;

// A pair stored in a pool before the pairs stored already
typedef struct CliDeployPairNodeStruct
{
    struct CliDeployPairNodeStruct *before;
    CliDeployPair pair;
} CliDeployPairNode;

// A pool: its bytes, fixed, with the pool, outside the cellblock. Thus they punch no hole in the persistent tier. Also
// those used, and whether a place did not fit
typedef struct
{
    char bytes[CLI_DEPLOY_POOL_BYTES];
    unsigned long long used;
    int refused;
} CliDeployPool;

// A run of a deployment: the deployment, its places, and the patterns that every file goes against. Also the files that
// it sends, by their paths, and those that it leaves out. For each place, also the files changed there since the last
// send, with their hashes there. Also the files there that the tree no longer has. Each list is in the run's pool at
// its count. Also the pool, which the code gives back when the next run begins and when this one ends
typedef struct
{
    Json json;
    CliDeployPool pool;
} CliDeployTree;

typedef struct
{
    CliDeployment deployment;
    CliDeployPosition *place;
    unsigned int positions;
    const char **pattern;
    unsigned int patterns;
    CliDeploySent *sent;
    unsigned int sents;
    CliDeployPair *out;
    unsigned int outs;
    CliDeployPair **changed_list;
    unsigned int *changed;
    CliDeployPair **removed_list;
    unsigned int *deleted;
    CliDeployPool pool;
    const char *root;
    CliDeployPrintFn print;
    void *context;
    CliDeployTree tree;
    struct CliDeploySending *sending;
    const char *release;
    unsigned long long time;
    int replace;
    int remove;
    char walk_top[PATH_MAX_LEN];
    char walk_from[PATH_MAX_LEN];
    CliDeployPool walk_pool;
    struct CliDeployFolderStruct *walk_folders;
    struct CliDeploySentNodeStruct *walk_sents;
    CliDeployPairNode *walk_outs;
    const char **walk_folder_patterns;
    unsigned int walk_folder_pattern_count;
    int walk_overflowed;
    CliDeployPair *gather_modes;
    unsigned int gather_mode_count;
} CliDeployRun;

// The work of one place's send, a cell of the temporary tier that the send takes and gives back. That is the files
// the place has and their hashes, and those last sent there and theirs, each by path and sorted, with their counts.
// Then the pool that holds them, and the pairs as the walk finds them. Then the listing and the record read, the
// folder walked, and whether a path did not fit. Last, the place's releases, oldest first, and their listing
typedef struct CliDeployWork
{
    CliDeployPair *there;
    unsigned int there_count;
    CliDeployPair *last;
    unsigned int last_count;
    CliDeployPool pool;
    CliDeployPairNode *pairs;
    PlatformText listing;
    Json record;
    const char *walk_top;
    int walk_full;
    const char **releases;
    unsigned int release_count;
    PlatformText releases_listing;
} CliDeployWork;

// the work of a place taken, empty, or EMBED_NULL where the cells cannot meet it. Then the work given back
// (deploy_there.c)
CliDeployWork *cli_deploy_work_taken(void);
void cli_deploy_work_released(CliDeployWork *work);

// a line printed through the run's teller (deploy_run.c)
void cli_deploy_print(const CliDeployCtx *args);
// the lines of `new_text` that differ from `old`, each printed through the run's teller. A `-` marks a line taken out
// and a `+` a line put in. That is around the run of lines that the two do not share at their heads and tails
// (deploy_standing.c)
void cli_deploy_difference(const CliDeployOldCtx *args);

// the `size` bytes placed in `pool` at a multiple of 8. Returns where they stand, or EMBED_NULL with the pool marked
// refused where the code could not take a page (deploy_read.c)
void *cli_deploy_on_position(const CliDeployPoolCtx *args);
// the `size` bytes of `text` stored there with a 0 after. Returns an empty text where the code could not store them
// (deploy_read.c)
const char *cli_deploy_text_store(const CliDeployPoolCtx *args);
// two texts in the order of their bytes: below 0 where `left` comes first, 0 where they are the same, above 0 where
// `right` does (deploy_read.c)
int cli_deploy_order(const CliDeployLeftCtx *args);
// the deployments that deploy.json at the tree's top folder names, read into `tree`, `*count` of them from
// `*deployments`. Returns 1, or 0 with why given, and none where it is not there (deploy_read.c)
int cli_deploy_read(const CliDeployRootCtx *args);
// a place read from `text`, a folder on this machine where it is a path, against the tree at `root`: 1, or 0 with why
// given (deploy_read.c)
int cli_deploy_position(const CliDeployTextCtx *args);
// the place's name (deploy_read.c)
void cli_deploy_position_name(const CliDeploySizeCtx *args);
// the place's folder (deploy_read.c)
const char *cli_deploy_position_folder(const CliDeploySizeCtx *args);
// a shell line run at a place, with `size` bytes of `input` given to it, and what it wrote into `out`. The code tells a
// machine that asks for a password how a key reaches it (deploy_read.c)
int cli_deploy_remote_run(const CliDeploySizeCtx *args);

// whether `name` fits the glob `pattern`, with `*` for any run of characters and `?` for any one (deploy_gather.c)
int cli_deploy_fits(const CliDeploySizePatternCtx *args);
// the pattern of `patterns`, `count` of them, that leaves out the file at `path` under the folder sent, EMBED_NULL
// where none does (deploy_gather.c)
const char *cli_deploy_left_out_by(const CliDeployPatternsCtx *args);
// the name of the release made `seconds` after 1970 began, in UTC, which sorts in the order that the releases came
// (deploy_gather.c)
void cli_deploy_release_name(const CliDeployOutSecondsCtx *args);
// the modes that git's index gives the run's tree's files, read into `pool` (deploy_gather.c)
void cli_deploy_modes_read(const CliDeployPoolCtx *args);
// the mode of the file at `in_tree` in the tree, at `full` here, while that pool has them. That is `0755` where it runs
// and `0644` where not, as the index gives it, else as it is here (deploy_gather.c)
unsigned int cli_deploy_mode(const CliDeployInTreeCtx *args);
// the files that the run's deployment sends and those that it leaves out, each hashed and sorted by path: 1, or 0 with
// why given (deploy_walk.c)
int cli_deploy_gather(const CliDeployTextCtx *args);
// the full path of the file that the run sends at `index`, into `out` (deploy_walk.c)
void cli_deploy_full(const CliDeployOutIndexCtx *args);
// the tar stream of the files that the run sends, but not the paths of `preserved`, `preserved_count` of them. Each has
// its mode and the time `time`, and a PAX header comes before a path longer than a ustar header holds. The code writes
// it to the file at `path`. 1, or 0 with why given (deploy_tar.c)
int cli_deploy_tar(const CliDeployErrMsgPathCtx *args);

// what a place has and what the code last sent there, in the work `work`, given back (deploy_there.c)
void cli_deploy_there_free(CliDeployWork *work);

// the text beside `path` among `count` pairs sorted by path, EMBED_NULL where it is not among them (deploy_there.c)
const char *cli_deploy_find(const CliDeployCountCtx *args);
// the hash that the run sends `path` with, EMBED_NULL where it does not send it (deploy_there.c)
const char *cli_deploy_ours(const CliDeployCountCtx *args);
// the file of the record of the hashes that the run's deployment last sent to the place at `index`, into `path`, sized
// for PATH_MAX_LEN. Returns 1, or 0 where the code does not know orior's own folder (deploy_there.c)
int cli_deploy_record_path(const CliDeployIndexPathCtx *args);
// that record read into the work's `last`, none where it is not there or reads as no object of texts (deploy_there.c)
void cli_deploy_last_read(const CliDeployErrMsgIndexCtx *args);
// the hashes of the files under `folder` of the place at `index`, read into the work's `there`: 1, or 0 with why given
// (deploy_there.c)
int cli_deploy_hashes(const CliDeployErrMsgIndexCtx *args);

// what the place at `index` has under `folder` against what the code last sent there and what goes now. The code
// records it in the run, and prints it as it finds it. 1, or 0 with why given (deploy_standing.c)
int cli_deploy_existing(const CliDeployErrMsgIndexCtx *args);
// the record of the hashes last sent to a place, written after a send. It records the files that it kept there as they
// are there (deploy_standing.c)
void cli_deploy_record(const CliDeployErrMsgIndexCtx *args);

// the files sent to the place at `index`, into a new release `release` where `releases`, else into its folder itself.
// The code carries over those kept there and those gone, from the release that it runs. 1, or 0 with why given
// (deploy_send.c)
int cli_deploy_send_to(const CliDeployErrMsgCtx *args);
// the shell line that turns a machine's `current` in `folder` to `release` (deploy_send.c)
void cli_deploy_switch_line(const CliDeployOutCtx *args);
// a place's releases past the newest `retain`, taken away (deploy_send.c)
void cli_deploy_prune(const CliDeployIndexCtx *args);
// each place's `current` turned back to the release before it: 1, or 0 with why given (deploy_send.c)
int cli_deploy_roll_back(const CliDeployTextCtx *args);
// the code deletes the files at the place at `index` that the tree no longer has, in its folder itself. It prints
// each: 1, or 0 with why given (deploy_send.c)
int cli_deploy_remove(const CliDeployErrMsgIndexCtx *args);

struct CliDeployErrMsgCtx
{
    VerbaLinea *err_msg;
    unsigned int index;
    unsigned long long time;
    int replace;
    int remove;
    int releases;
    const char *release;
    CliDeployRun *run;
    struct CliDeployWork *work;
};

struct CliDeploySizeCtx
{
    unsigned long long size;
    VerbaLinea *err_msg;
    const CliDeployPosition *place;
    VerbaLinea *out;
    const char *line_text;
    const char *input;
    CliDeployRun *run;
    struct CliDeployWork *work;
};

struct CliDeployErrMsgIndexCtx
{
    VerbaLinea *err_msg;
    unsigned int index;
    const char *folder;
    int replace;
    int remove;
    CliDeployRun *run;
    struct CliDeployWork *work;
};

struct CliDeployRootCtx
{
    const char *root;
    CliDeployTree *tree;
    const CliDeployment **deployments;
    unsigned int *count_pointer;
    VerbaLinea *err_msg;
    CliDeployRun *run;
    struct CliDeployWork *work;
};

struct CliDeployErrMsgPathCtx
{
    VerbaLinea *err_msg;
    const char *path;
    const CliDeployPair *preserved;
    unsigned int preserved_count;
    unsigned long long time;
    CliDeployRun *run;
    struct CliDeployWork *work;
};

struct CliDeployOldCtx
{
    const char *old;
    unsigned long long old_size;
    const char *new_text;
    unsigned long long new_size;
    CliDeployRun *run;
    struct CliDeployWork *work;
};

struct CliDeployTextCtx
{
    const char *text;
    const char *root;
    VerbaLinea *err_msg;
    CliDeployPosition *position_out;
    CliDeployRun *run;
    struct CliDeployWork *work;
};

struct CliDeployCountCtx
{
    unsigned int count;
    const char *path;
    const CliDeployPair *pairs;
    CliDeployRun *run;
    struct CliDeployWork *work;
};

struct CliDeploySizePatternCtx
{
    unsigned long long size;
    const char *pattern;
    const char *name;
    CliDeployRun *run;
    struct CliDeployWork *work;
};

struct CliDeployPatternsCtx
{
    const char *const *patterns;
    unsigned int count;
    const char *path;
    CliDeployRun *run;
    struct CliDeployWork *work;
};

struct CliDeployOutCtx
{
    VerbaLinea *out;
    const char *folder;
    const char *release;
    CliDeployRun *run;
    struct CliDeployWork *work;
};

struct CliDeployPoolCtx
{
    CliDeployPool *pool;
    unsigned long long size;
    const char *text;
    CliDeployRun *run;
    struct CliDeployWork *work;
};

struct CliDeployOutIndexCtx
{
    VerbaLinea *out;
    unsigned int index;
    CliDeployRun *run;
    struct CliDeployWork *work;
};

struct CliDeployInTreeCtx
{
    const char *in_tree;
    const char *full;
    CliDeployRun *run;
    struct CliDeployWork *work;
};

struct CliDeployLeftCtx
{
    const char *left;
    const char *right;
    CliDeployRun *run;
    struct CliDeployWork *work;
};

struct CliDeployIndexCtx
{
    unsigned int index;
    unsigned long long retain;
    CliDeployRun *run;
    struct CliDeployWork *work;
};

struct CliDeployIndexPathCtx
{
    unsigned int index;
    char *path_out;
    CliDeployRun *run;
    struct CliDeployWork *work;
};

struct CliDeployOutSecondsCtx
{
    VerbaLinea *out;
    unsigned long long seconds;
    CliDeployRun *run;
    struct CliDeployWork *work;
};

struct CliDeployCtx
{
    const VerbaLinea *line;
    CliDeployRun *run;
    struct CliDeployWork *work;
};

typedef struct
{
    void (*print)(const CliDeployCtx *args);
} CliDeployNsTable;
EMBED_TABLE_LAYOUT(CliDeployNsTable, print);
EMBED_TABLE_STORAGE CliDeployNsTable cli_deploy_internal EMBED_UNUSED = {
    .print = cli_deploy_print,
};

typedef struct
{
    void (*difference)(const CliDeployOldCtx *args);
} CliDeployOldNs;
EMBED_TABLE_LAYOUT(CliDeployOldNs, difference);
EMBED_TABLE_STORAGE CliDeployOldNs cli_deploy_old_internal EMBED_UNUSED = {
    .difference = cli_deploy_difference,
};

typedef struct
{
    void *(*place)(const CliDeployPoolCtx *args);
    const char *(*text_store)(const CliDeployPoolCtx *args);
    void (*modes_read)(const CliDeployPoolCtx *args);
} CliDeployPoolNs;
EMBED_TABLE_LAYOUT(CliDeployPoolNs, place, text_store, modes_read);
EMBED_TABLE_STORAGE CliDeployPoolNs cli_deploy_pool_internal EMBED_UNUSED = {
    .place = cli_deploy_on_position,
    .text_store = cli_deploy_text_store,
    .modes_read = cli_deploy_modes_read,
};

typedef struct
{
    int (*order)(const CliDeployLeftCtx *args);
} CliDeployLeftNs;
EMBED_TABLE_LAYOUT(CliDeployLeftNs, order);
EMBED_TABLE_STORAGE CliDeployLeftNs cli_deploy_left_internal EMBED_UNUSED = {
    .order = cli_deploy_order,
};

typedef struct
{
    int (*read)(const CliDeployRootCtx *args);
} CliDeployRootNsTable;
EMBED_TABLE_LAYOUT(CliDeployRootNsTable, read);
EMBED_TABLE_STORAGE CliDeployRootNsTable cli_deploy_root_internal EMBED_UNUSED = {
    .read = cli_deploy_read,
};

typedef struct
{
    int (*place)(const CliDeployTextCtx *args);
    int (*gather)(const CliDeployTextCtx *args);
    int (*roll_back)(const CliDeployTextCtx *args);
} CliDeployTextNs;
EMBED_TABLE_LAYOUT(CliDeployTextNs, place, gather, roll_back);
EMBED_TABLE_STORAGE CliDeployTextNs cli_deploy_text_internal EMBED_UNUSED = {
    .place = cli_deploy_position,
    .gather = cli_deploy_gather,
    .roll_back = cli_deploy_roll_back,
};

typedef struct
{
    void (*position_name)(const CliDeploySizeCtx *args);
    const char *(*position_folder)(const CliDeploySizeCtx *args);
    int (*remote_run)(const CliDeploySizeCtx *args);
} CliDeploySizeNs;
EMBED_TABLE_LAYOUT(CliDeploySizeNs, position_name, position_folder, remote_run);
EMBED_TABLE_STORAGE CliDeploySizeNs cli_deploy_size_internal EMBED_UNUSED = {
    .position_name = cli_deploy_position_name,
    .position_folder = cli_deploy_position_folder,
    .remote_run = cli_deploy_remote_run,
};

typedef struct
{
    int (*fits)(const CliDeploySizePatternCtx *args);
} CliDeploySizePatternNs;
EMBED_TABLE_LAYOUT(CliDeploySizePatternNs, fits);
EMBED_TABLE_STORAGE CliDeploySizePatternNs cli_deploy_size_pattern_internal EMBED_UNUSED = {
    .fits = cli_deploy_fits,
};

typedef struct
{
    const char *(*left_out_by)(const CliDeployPatternsCtx *args);
} CliDeployPatternsNs;
EMBED_TABLE_LAYOUT(CliDeployPatternsNs, left_out_by);
EMBED_TABLE_STORAGE CliDeployPatternsNs cli_deploy_patterns_internal EMBED_UNUSED = {
    .left_out_by = cli_deploy_left_out_by,
};

typedef struct
{
    void (*release_name)(const CliDeployOutSecondsCtx *args);
} CliDeployOutSecondsNs;
EMBED_TABLE_LAYOUT(CliDeployOutSecondsNs, release_name);
EMBED_TABLE_STORAGE CliDeployOutSecondsNs cli_deploy_out_seconds_internal EMBED_UNUSED = {
    .release_name = cli_deploy_release_name,
};

typedef struct
{
    unsigned int (*mode)(const CliDeployInTreeCtx *args);
} CliDeployInTreeNs;
EMBED_TABLE_LAYOUT(CliDeployInTreeNs, mode);
EMBED_TABLE_STORAGE CliDeployInTreeNs cli_deploy_in_tree_internal EMBED_UNUSED = {
    .mode = cli_deploy_mode,
};

typedef struct
{
    void (*full)(const CliDeployOutIndexCtx *args);
} CliDeployOutIndexNs;
EMBED_TABLE_LAYOUT(CliDeployOutIndexNs, full);
EMBED_TABLE_STORAGE CliDeployOutIndexNs cli_deploy_out_index_internal EMBED_UNUSED = {
    .full = cli_deploy_full,
};

typedef struct
{
    int (*tar)(const CliDeployErrMsgPathCtx *args);
} CliDeployErrMsgPathNs;
EMBED_TABLE_LAYOUT(CliDeployErrMsgPathNs, tar);
EMBED_TABLE_STORAGE CliDeployErrMsgPathNs cli_deploy_err_msg_path_internal EMBED_UNUSED = {
    .tar = cli_deploy_tar,
};

typedef struct
{
    const char *(*find)(const CliDeployCountCtx *args);
    const char *(*ours)(const CliDeployCountCtx *args);
} CliDeployCountNs;
EMBED_TABLE_LAYOUT(CliDeployCountNs, find, ours);
EMBED_TABLE_STORAGE CliDeployCountNs cli_deploy_count_internal EMBED_UNUSED = {
    .find = cli_deploy_find,
    .ours = cli_deploy_ours,
};

typedef struct
{
    int (*record_path)(const CliDeployIndexPathCtx *args);
} CliDeployIndexPathNs;
EMBED_TABLE_LAYOUT(CliDeployIndexPathNs, record_path);
EMBED_TABLE_STORAGE CliDeployIndexPathNs cli_deploy_index_path_internal EMBED_UNUSED = {
    .record_path = cli_deploy_record_path,
};

typedef struct
{
    void (*last_read)(const CliDeployErrMsgIndexCtx *args);
    int (*hashes)(const CliDeployErrMsgIndexCtx *args);
    int (*existing)(const CliDeployErrMsgIndexCtx *args);
    void (*record)(const CliDeployErrMsgIndexCtx *args);
    int (*remove)(const CliDeployErrMsgIndexCtx *args);
} CliDeployErrMsgIndexNs;
EMBED_TABLE_LAYOUT(CliDeployErrMsgIndexNs, last_read, hashes, existing, record, remove);
EMBED_TABLE_STORAGE CliDeployErrMsgIndexNs cli_deploy_err_msg_index_internal EMBED_UNUSED = {
    .last_read = cli_deploy_last_read,
    .hashes = cli_deploy_hashes,
    .existing = cli_deploy_existing,
    .record = cli_deploy_record,
    .remove = cli_deploy_remove,
};

typedef struct
{
    int (*send_to)(const CliDeployErrMsgCtx *args);
} CliDeployErrMsgNs;
EMBED_TABLE_LAYOUT(CliDeployErrMsgNs, send_to);
EMBED_TABLE_STORAGE CliDeployErrMsgNs cli_deploy_err_msg_internal EMBED_UNUSED = {
    .send_to = cli_deploy_send_to,
};

typedef struct
{
    void (*switch_line)(const CliDeployOutCtx *args);
} CliDeployOutNs;
EMBED_TABLE_LAYOUT(CliDeployOutNs, switch_line);
EMBED_TABLE_STORAGE CliDeployOutNs cli_deploy_out_internal EMBED_UNUSED = {
    .switch_line = cli_deploy_switch_line,
};

typedef struct
{
    void (*prune)(const CliDeployIndexCtx *args);
} CliDeployIndexNs;
EMBED_TABLE_LAYOUT(CliDeployIndexNs, prune);
EMBED_TABLE_STORAGE CliDeployIndexNs cli_deploy_index_internal EMBED_UNUSED = {
    .prune = cli_deploy_prune,
};

#endif
