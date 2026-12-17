// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// toolchains_chosen.c: the folders that the reader gave orior, by tool, in toolchains.json in the folder of orior. Also
// the result of the search of each tool, in toolchains_found.json there. The code searches for a tool again only where
// the files of its search change
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/job_ring/job_ring.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "toolchains_internal.h"
#include "../command_line/cli_internal_calls.h"

// The kept result of the search of a tool: its id, the way the search found it as `state` of CliFound records, and its
// program. The program is empty where the search found no program. Each result is in a movable cell of its own, sized
// to its texts. The cell holds the place of the state, the bytes of the id and of the program, then the id and the
// program with their 0
typedef struct
{
    char id[CLI_NAME_MAX_LEN];
    const char *state;
    char program[CLI_PATH_MAX_LEN];
} CliToolFound;
typedef struct
{
    unsigned int state;
    unsigned int id_bytes;
    unsigned int program_bytes;
} ToolFoundHead;

// the tools cached at max
#define CLI_FOUND_MAX 1024u

// The kept searches. One hash holds the inputs of the searches: the folders of the PATH, the built manifest and the two
// files of the reader. Then the tools, `count` of them, and the token of the cell of each. Then whether the code read
// the file. Then the checks of each tool, which lock the cache, and the last check to let go writes the cache once.
// Last, whether the cache changed after the last write
typedef struct
{
    unsigned long long against;
    const CarcerMovableEntry *tool[CLI_FOUND_MAX];
    unsigned int count;
    int read;
    unsigned int refs;
    int changed;
} CliToolsFound;

static CliToolsFound s_found;

// The jobs that read and write the cache, the chosen tools' cell and the manifest's hash. They run one at a time, on a
// claim and job ring of their own
static CliJobRing s_toolchains_jobs = CLI_JOB_RING_INIT(s_toolchains_jobs);

// `run` with `context` run as one job of the toolchains ring
static void toolchains_run(void (*run)(void *context), void *context)
{
    cli_job_ring_run(&s_toolchains_jobs, run, context);
}

// the states that the cache keeps with a search: the states that the inputs of the search give, and not a variable or
// the tree
static const char *const s_found_states[4] = {"chosen", "path", "found", "missing"};

// every tool's cell given back, the cache empty
static void found_emptied(void)
{
    for (unsigned int at = 0u; at < s_found.count; at += 1u)
    {
        (void)g_platform_guard->movable_buf_release(s_found.tool[at], g_cli_toolchains_found_owner);
        s_found.tool[at] = NULL;
    }
    s_found.count = 0u;
}

typedef struct
{
    CliJson *json;
    char *path;
    unsigned long long hash;
    const void *bytes;
    unsigned long long size;
    const char (*path_callback)[CLI_PATH_MAX_LEN];
    unsigned int count;
    const char *id;
    const char *state;
    const char *program;
    const char *text;
    unsigned long long against;
    unsigned long long needed;
    unsigned int place;
    CliToolFound *tool;
} ToolchainsChosenCtx;

// the tool cached at `place` read off its cell into `tool`
static void found_read(const ToolchainsChosenCtx *args)
{
    ToolFoundHead head = {0u, 0u, 0u};
    memor.set(&(MemoriaCfg){.dst = args->tool, .val = 0, .bytes = sizeof(*args->tool)});
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_found.tool[args->place], .offset = 0ULL, .dst = &head, .bytes = sizeof(head)});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_found.tool[args->place], .offset = sizeof(head), .dst = args->tool->id, .bytes = head.id_bytes});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_found.tool[args->place],
                                                                 .offset = sizeof(head) + head.id_bytes,
                                                                 .dst = args->tool->program,
                                                                 .bytes = head.program_bytes});
    args->tool->state = s_found_states[head.state & 3u];
}
// The folders that the reader gave, by tool, in a tree sized to them with space for one more folder. The result is the
// object of the folders. buf_release gives back the tree
EMBED_INLINE unsigned int cli_chosen_read(const ToolchainsChosenCtx *args)
{
    CliJson *json = args->json;
    char *path = args->path;
    const int named =
        EMBED_CALL(cli_toolchains_internal.file, CliToolchainsCtx, .name = "toolchains.json", .path = path);
    return EMBED_CALL(cli_toolchains_json_internal.file_read, CliToolchainsJsonCtx, .json = json,
                      .path_read = named ? path : "", .nodes_more = 1u,
                      .text_more = CLI_PATH_MAX_LEN + CLI_NAME_MAX_LEN);
}

static int cli_toolchains_on_choose_run(const CliToolchainsIdFolderCfg *args)
{
    CliJson json;
    char path[CLI_PATH_MAX_LEN];
    const unsigned int chosen = EMBED_CALL(cli_chosen_read, ToolchainsChosenCtx, .json = &json, .path = path);
    const char *const supplied =
        EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                      .object = chosen, .name = args->id),
                   .length_pointer = NULL);
    // the reader's own file gives the folder, and a folder past the room of a path names none
    const unsigned long long length = (supplied != NULL)
                                          ? cellul.len(&(CatenaFinitaCfg){.src = supplied, .cap = CLI_PATH_MAX_LEN})
                                          : CLI_PATH_MAX_LEN;
    const int fits = length < CLI_PATH_MAX_LEN;
    if (fits)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->folder, .src = supplied, .bytes = length + 1u});
    }
    g_platform_guard->buf_release((&json)->node, mmgr_owner_of_buf(platform_pool_series(), (&json)->node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = ((&json)),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return fits;
}

// One call of cli_toolchains_on_choose as a job of the toolchains: its arguments, and its result as the job ends
typedef struct
{
    const CliToolchainsIdFolderCfg *args;
    int result;
} CliToolchainsJobToolchainsOnChoose;

// the job of cli_toolchains_on_choose, run by the thread that holds the claim of the toolchains
static void cli_toolchains_on_choose_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliToolchainsJobToolchainsOnChoose *const call = (CliToolchainsJobToolchainsOnChoose *)context;
    call->result = cli_toolchains_on_choose_run(call->args);
}

int cli_toolchains_on_choose(const CliToolchainsIdFolderCfg *args)
{
    CliToolchainsJobToolchainsOnChoose call = {args, 0};
    toolchains_run(cli_toolchains_on_choose_job, &call);
    return call.result;
}

// The toolchains that the reader chose, each a record of its id and its folder. They are in a movable cell of the
// process, which grows where the records pass its size
#define CLI_CHOSEN_RECORD (CLI_NAME_MAX_LEN + CLI_PATH_MAX_LEN)
static const CarcerMovableEntry *s_chosen_cell;
static unsigned long long s_chosen_bytes;

// the process's cell grown to `needed` bytes where it is less: the cell after, NULL where the cells cannot meet it
EMBED_INLINE const CarcerMovableEntry *cli_chosen_cell_grown(const ToolchainsChosenCtx *args)
{
    if (args->needed <= s_chosen_bytes)
    {
        return s_chosen_cell;
    }
    if (s_chosen_cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_chosen_cell, g_cli_toolchains_found_owner);
    }
    s_chosen_cell = g_platform_guard->movable_buf_alloc(args->needed, g_cli_toolchains_found_owner);
    s_chosen_bytes = (s_chosen_cell != NULL) ? args->needed : 0ULL;
    return s_chosen_cell;
}

// The chosen tools copied out: each a record of its id then its folder, in a cell of the temporary tier, and how many
typedef struct
{
    char *records;
    unsigned int count;
} ChosenRecords;

// the reader's chosen tools read, written as records into the process's cell, and copied out, as a job of the
// toolchains ring
static void chosen_records_job(void *context)
{
    // Explicit cast reads the context as the copy
    ChosenRecords *const chosen_records = (ChosenRecords *)context;
    CliJson json;
    char path[CLI_PATH_MAX_LEN];
    const unsigned int chosen = EMBED_CALL(cli_chosen_read, ToolchainsChosenCtx, .json = &json, .path = path);
    // a read the cells refused has no tree, and tells nothing
    if (chosen == CLI_JSON_NONE)
    {
        g_platform_guard->buf_release((&json)->node, mmgr_owner_of_buf(platform_pool_series(), (&json)->node));
        EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = ((&json)),
                   .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
        return;
    }
    EMBED_CALL(cli_json_tree_object_name.json_sort, CliJsonTreeObjectNameCfg, .json = &json, .object = chosen);
    // the items chosen_records->counted first, the process's cell grown to a record for each, then each written as its
    // id and folder
    unsigned int items = 0u;
    for (unsigned int item = json.node[chosen].first; item != CLI_JSON_NONE; item = json.node[item].next)
    {
        items += 1u;
    }
    const CarcerMovableEntry *const cell =
        EMBED_CALL(cli_chosen_cell_grown, ToolchainsChosenCtx, .needed = (unsigned long long)items * CLI_CHOSEN_RECORD);
    for (unsigned int item = json.node[chosen].first; (item != CLI_JSON_NONE) && (cell != NULL);
         item = json.node[item].next)
    {
        const char *const folder = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                              .json_read = &json, .node = item, .length_pointer = NULL);
        // a record holds a path's room for its folder, and a folder past it goes unlisted, as a cut one would name
        // another
        if ((folder != NULL) &&
            (cellul.len(&(CatenaFinitaCfg){.src = folder, .cap = CLI_PATH_MAX_LEN}) < CLI_PATH_MAX_LEN))
        {
            char id[CLI_NAME_MAX_LEN];
            (void)cellul.copy(
                &(CatenaFinitaCfg){.dst = id, .src = json.text + json.node[item].key, .cap = CLI_NAME_MAX_LEN});
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = cell,
                .offset = (embed_word)chosen_records->count * CLI_CHOSEN_RECORD,
                .src = id,
                .bytes = cellul.len(&(CatenaFinitaCfg){.src = id, .cap = CLI_NAME_MAX_LEN}) + 1ULL});
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = cell,
                .offset = ((embed_word)chosen_records->count * CLI_CHOSEN_RECORD) + CLI_NAME_MAX_LEN,
                .src = folder,
                .bytes = cellul.len(&(CatenaFinitaCfg){.src = folder, .cap = CLI_PATH_MAX_LEN}) + 1ULL});
            chosen_records->count += 1u;
        }
    }
    g_platform_guard->buf_release((&json)->node, mmgr_owner_of_buf(platform_pool_series(), (&json)->node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = ((&json)),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    chosen_records->records =
        (chosen_records->count > 0u)
            ? g_platform_guard->temporary_buf_alloc((unsigned long long)chosen_records->count * CLI_CHOSEN_RECORD,
                                                    g_cli_toolchains_owner)
            : NULL;
    if (chosen_records->records != NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = cell,
                                .offset = 0ULL,
                                .dst = chosen_records->records,
                                .bytes = (embed_word)chosen_records->count * CLI_CHOSEN_RECORD});
    }
}

void cli_toolchains_chosen_each(const CliToolchainsContextCfg *args)
{
    // the records copied out in a job, and each passed on after it
    ChosenRecords chosen_records = {NULL, 0u};
    toolchains_run(chosen_records_job, &chosen_records);
    for (unsigned int at = 0u; (chosen_records.records != NULL) && (at < chosen_records.count); at += 1u)
    {
        const char *const record = chosen_records.records + ((unsigned long long)at * CLI_CHOSEN_RECORD);
        EMBED_CALL(args->each_callback, CliEachIdFolderCfg, .context = args->context, .id = record,
                   .folder = record + CLI_NAME_MAX_LEN);
    }
    g_platform_guard->buf_release(chosen_records.records, g_cli_toolchains_owner);
}

int cli_toolchains_choose(const CliToolchainsIdCfg *args)
{
    CliJson manifest_json;
    char dir[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_toolchains_text_internal.trim, CliToolchainsTextCtx, .text = args->folder_read, .out = dir,
               .capacity = sizeof(dir));
    const unsigned int manifest = EMBED_CALL(cli_toolchains_json_nodes_more.manifest, CliToolchainsJsonNodesMoreCfg,
                                             .json_out = &manifest_json, .nodes_more = 0u, .text_more = 0ULL);
    const unsigned int tool =
        EMBED_CALL(cli_toolchains_json_manifest.tool, CliToolchainsJsonManifestCfg, .json_out = &manifest_json,
                   .manifest = manifest, .id = args->id, .err_msg = args->err_msg);
    if (tool == CLI_JSON_NONE)
    {
        g_platform_guard->buf_release(manifest_json.node,
                                      mmgr_owner_of_buf(platform_pool_series(), manifest_json.node));
        EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&manifest_json),
                   .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
        return 0;
    }
    if (!EMBED_CALL(cli_toolchains_json_dir.tool_program_in, CliToolchainsJsonDirCfg, .json = &manifest_json,
                    .tool = tool, .dir = dir, .path = args->program))
    {
        cli_message_put(&(CliMessageCfg){.id = "toolchains.folder-has-no-program",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"folder"},
                                         .values = (const char *const[]){dir},
                                         .count = 1u});
        const unsigned int programs = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                 .json_read = &manifest_json, .object = tool, .name = "programs");
        for (unsigned int item = manifest_json.node[programs].first; item != CLI_JSON_NONE;
             item = manifest_json.node[item].next)
        {
            mmgr_line_put(args->err_msg, (item != manifest_json.node[programs].first) ? ", " : "");
            const char *const name = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                                .json_read = &manifest_json, .node = item, .length_pointer = NULL);
            mmgr_line_put(args->err_msg, (name != NULL) ? name : "");
        }
        g_platform_guard->buf_release(manifest_json.node,
                                      mmgr_owner_of_buf(platform_pool_series(), manifest_json.node));
        EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&manifest_json),
                   .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
        return 0;
    }
    g_platform_guard->buf_release(manifest_json.node, mmgr_owner_of_buf(platform_pool_series(), manifest_json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&manifest_json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    CliJson json;
    char path[CLI_PATH_MAX_LEN];
    const unsigned int chosen = EMBED_CALL(cli_chosen_read, ToolchainsChosenCtx, .json = &json, .path = path);
    EMBED_CALL(cli_json_tree_object_name.json_set, CliJsonTreeObjectNameCfg, .json = &json, .object = chosen,
               .name = args->id,
               .value = EMBED_CALL(cli_json_tree_text_length_type.json_string_init, CliJsonTreeTextLengthTypeCfg,
                                   .json = &json, .text = dir,
                                   .length = cellul.len(&(CatenaFinitaCfg){.src = dir, .cap = CLI_POOL_BYTES})));
    const int saved = (path[0] != '\0') &&
                      EMBED_CALL(cli_toolchains_path_internal.file_save, CliToolchainsPathCtx, .json_read = &json,
                                 .node = chosen, .path_read = path, .sorted = 1, .err_msg = args->err_msg);
    g_platform_guard->buf_release((&json)->node, mmgr_owner_of_buf(platform_pool_series(), (&json)->node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = ((&json)),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    if ((path[0] == '\0') && !saved)
    {
        mmgr_line_put(args->err_msg, cli_message("toolchains-added.impero-cannot-find-settings"));
    }
    return saved;
}

int cli_toolchains_forget(const CliToolchainsIdErrMsgCfg *args)
{
    CliJson json;
    char path[CLI_PATH_MAX_LEN];
    const unsigned int chosen = EMBED_CALL(cli_chosen_read, ToolchainsChosenCtx, .json = &json, .path = path);
    int saved = 1;
    if (EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json, .object = chosen,
                   .name = args->id) != CLI_JSON_NONE)
    {
        EMBED_CALL(cli_json_tree_object_name.json_remove, CliJsonTreeObjectNameCfg, .json = &json, .object = chosen,
                   .name = args->id);
        saved = EMBED_CALL(cli_toolchains_path_internal.file_save, CliToolchainsPathCtx, .json_read = &json,
                           .node = chosen, .path_read = path, .sorted = 1, .err_msg = args->err_msg);
    }
    g_platform_guard->buf_release((&json)->node, mmgr_owner_of_buf(platform_pool_series(), (&json)->node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = ((&json)),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return saved;
}

int cli_toolchains_chosen_program(const CliToolchainsIdPathCfg *args)
{
    CliJson manifest_json;
    char folder[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_toolchains_id_folder.choose, CliToolchainsIdFolderCfg, .id = args->id, .folder = folder))
    {
        return 0;
    }
    char err_buf[CLI_PATH_MAX_LEN];
    VerbaLinea err_msg = {err_buf, sizeof(err_buf), 0ULL};
    const unsigned int tool =
        EMBED_CALL(cli_toolchains_json_manifest.tool, CliToolchainsJsonManifestCfg, .json_out = &manifest_json,
                   .manifest = EMBED_CALL(cli_toolchains_json_nodes_more.manifest, CliToolchainsJsonNodesMoreCfg,
                                          .json_out = &manifest_json, .nodes_more = 0u, .text_more = 0ULL),
                   .id = args->id, .err_msg = &err_msg);
    const int found =
        (tool != CLI_JSON_NONE) && EMBED_CALL(cli_toolchains_json_dir.tool_program_in, CliToolchainsJsonDirCfg,
                                              .json = &manifest_json, .tool = tool, .dir = folder, .path = args->path);
    g_platform_guard->buf_release(manifest_json.node, mmgr_owner_of_buf(platform_pool_series(), manifest_json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&manifest_json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return found;
}

// the hash `hash` carried on over `size` bytes at `bytes`, FNV-1a's
EMBED_INLINE unsigned long long found_hash(const ToolchainsChosenCtx *args)
{
    unsigned long long hash = args->hash;
    const unsigned char *const at = args->bytes;
    for (unsigned long long one = 0ULL; one < args->size; one += 1ULL)
    {
        hash = (hash ^ at[one]) * 1099511628211ULL;
    }
    return hash;
}

// The inputs of the search as one hash: the built manifest and the `count` folders of the PATH. Also the size and the
// time of the last change of the toolchains and the folders of the reader
EMBED_INLINE unsigned long long found_against(const ToolchainsChosenCtx *args)
{
    const char (*path)[CLI_PATH_MAX_LEN] = args->path_callback;
    static unsigned long long s_manifest;
    // the program holds the manifest. Thus the code hashes it one time
    s_manifest = (s_manifest != 0ULL) ? s_manifest
                                      : EMBED_CALL(found_hash, ToolchainsChosenCtx, .hash = 14695981039346656037ULL,
                                                   .bytes = g_cli_toolchains_json, .size = g_cli_toolchains_json_size);
    unsigned long long hash = s_manifest;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        hash = EMBED_CALL(found_hash, ToolchainsChosenCtx, .hash = hash, .bytes = path[at],
                          .size = cellul.len(&(CatenaFinitaCfg){.src = path[at], .cap = CLI_POOL_BYTES}) + 1u);
    }
    static const char *const s_files[2] = {"user_toolchains.json", "toolchains.json"};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        char file[CLI_PATH_MAX_LEN];
        unsigned long long stamp[2] = {0ULL, 0ULL};
        if (EMBED_CALL(cli_toolchains_internal.file, CliToolchainsCtx, .name = s_files[at], .path = file))
        {
            (void)EMBED_CALL(cli_path_size_internal.file_stamp, CliPathSizeCtx, .path = file, .size_pointer = &stamp[0],
                             .changed = &stamp[1]);
        }
        // each number's bytes taken low to high
        for (unsigned int number = 0u; number < 2u; number += 1u)
        {
            for (unsigned int shift = 0u; shift < 64u; shift += 8u)
            {
                hash = (hash ^ ((stamp[number] >> shift) & 0xffULL)) * 1099511628211ULL;
            }
        }
    }
    return hash;
}

// the place of the tool cached of `id`, or the cache's count where none is, in a job of the toolchains ring
EMBED_INLINE unsigned int found_position(const ToolchainsChosenCtx *args)
{
    unsigned int place = 0u;
    for (;;)
    {
        if (place >= s_found.count)
        {
            break;
        }
        CliToolFound tool;
        EMBED_CALL(found_read, ToolchainsChosenCtx, .place = place, .tool = &tool);
        if (cellul.eq(&(CatenaFinitaCfg){.src = tool.id, .other = args->id, .cap = CLI_NAME_MAX_LEN}))
        {
            break;
        }
        place += 1u;
    }
    return place;
}

// tool `id` cached as found `state`, with `program`, in its place or after the others, in a cell sized to its texts.
// The cell it replaces goes back. 1, or 0 where the id is too long or the state is none of the four. Also 0 where
// the cache is at its max or the cells cannot meet it. The call runs in a job of the toolchains ring
EMBED_INLINE int found_append(const ToolchainsChosenCtx *args)
{
    const unsigned long long id_length = cellul.len(&(CatenaFinitaCfg){.src = args->id, .cap = CLI_NAME_MAX_LEN});
    const unsigned long long program_length =
        cellul.len(&(CatenaFinitaCfg){.src = args->program, .cap = CLI_PATH_MAX_LEN});
    const unsigned int place = found_position(args);
    unsigned int state = 0u;
    while ((state < 4u) &&
           !cellul.eq(&(CatenaFinitaCfg){.src = args->state, .other = s_found_states[state], .cap = CLI_NAME_MAX_LEN}))
    {
        state += 1u;
    }
    if ((id_length >= CLI_NAME_MAX_LEN) || (program_length >= CLI_PATH_MAX_LEN) || (state == 4u) ||
        (place >= CLI_FOUND_MAX))
    {
        return 0;
    }
    // the texts' bytes with their ends are far inside what an unsigned int counts
    const ToolFoundHead head = {state, (unsigned int)id_length + 1u, (unsigned int)program_length + 1u};
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(
        sizeof(head) + head.id_bytes + head.program_bytes, g_cli_toolchains_found_owner);
    if (cell == NULL)
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = &head, .bytes = sizeof(head)});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = sizeof(head), .src = args->id, .bytes = head.id_bytes});
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = cell, .offset = sizeof(head) + head.id_bytes, .src = args->program, .bytes = head.program_bytes});
    if (place < s_found.count)
    {
        (void)g_platform_guard->movable_buf_release(s_found.tool[place], g_cli_toolchains_found_owner);
    }
    s_found.tool[place] = cell;
    s_found.count += (place == s_found.count) ? 1u : 0u;
    s_found.changed = 1;
    return 1;
}

// the state of a kept search that reads as `text`, or NULL where no state reads as `text`
EMBED_INLINE const char *found_state(const ToolchainsChosenCtx *args)
{
    for (unsigned int at = 0u; (args->text != NULL) && (at < 4u); at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->text, .other = s_found_states[at], .cap = CLI_NAME_MAX_LEN}))
        {
            return s_found_states[at];
        }
    }
    return NULL;
}

// The cache, read from toolchains_found.json one time in a job of the toolchains ring. The code empties the cache
// where the inputs of the search changed after the code made the cache
static void found_current(const ToolchainsChosenCtx *args)
{
    unsigned long long against = args->against;
    if (!s_found.read)
    {
        s_found.read = 1;
        CliJson json;
        char path[CLI_PATH_MAX_LEN];
        const int named =
            EMBED_CALL(cli_toolchains_internal.file, CliToolchainsCtx, .name = "toolchains_found.json", .path = path);
        const unsigned int root_node =
            EMBED_CALL(cli_toolchains_json_internal.file_read, CliToolchainsJsonCtx, .json = &json,
                       .path_read = named ? path : "", .nodes_more = 0u, .text_more = 0ULL);
        const char *const hex =
            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &json,
                       .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                          .object = root_node, .name = "against"),
                       .length_pointer = NULL);
        for (const char *at = hex; (at != NULL) && (*at != '\0'); at += 1)
        {
            // a hex digit read as its value, which an unsigned long long represents
            const unsigned long long digit =
                (*at >= 'a') ? (unsigned long long)(*at - 'a' + 10) : (unsigned long long)(*at - '0');
            s_found.against = (s_found.against << 4u) | (digit & 0xFULL);
        }
        const unsigned int tools = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                              .json_read = &json, .object = root_node, .name = "tools");
        for (unsigned int item = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &json,
                                            .node = tools, .type = CFG_JSON_OBJECT)
                                     ? json.node[tools].first
                                     : CLI_JSON_NONE;
             item != CLI_JSON_NONE; item = json.node[item].next)
        {
            const char *const state = EMBED_CALL(
                found_state, ToolchainsChosenCtx,
                .text = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &json,
                                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                      .json_read = &json, .object = item, .name = "state"),
                                   .length_pointer = NULL));
            const char *const program =
                EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &json,
                           .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                              .json_read = &json, .object = item, .name = "program"),
                           .length_pointer = NULL);
            if (state != NULL)
            {
                (void)EMBED_CALL(found_append, ToolchainsChosenCtx, .id = json.text + json.node[item].key,
                                 .state = state, .program = (program != NULL) ? program : "");
            }
        }
        g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
        EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&json),
                   .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
        s_found.changed = 0;
    }
    if (s_found.against != against)
    {
        s_found.against = against;
        found_emptied();
        s_found.changed = 1;
    }
}

// the cache written to toolchains_found.json where it changed since it was, its folder made, in a job of the toolchains
// ring
static void found_write(void)
{
    char path[CLI_PATH_MAX_LEN];
    char folder[CLI_PATH_MAX_LEN];
    if (!s_found.changed ||
        !EMBED_CALL(cli_toolchains_internal.file, CliToolchainsCtx, .name = "toolchains_found.json", .path = path))
    {
        return;
    }
    if (EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = folder))
    {
        EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder);
    }
    char hex[17];
    for (unsigned int at = 0u; at < 16u; at += 1u)
    {
        hex[at] = "0123456789abcdef"[(s_found.against >> ((15u - at) * 4u)) & 0xFULL];
    }
    hex[16] = '\0';
    CliFileWriting file;
    char piece[4096];
    if (!EMBED_CALL(cli_path_file_internal.file_begin, CliPathFileCtx, .file = &file, .path = path))
    {
        return;
    }
    VerbaLinea out = {piece, sizeof(piece), 0ULL, cli_file_write_chunk, &file, 0ULL};
    mmgr_line_put(&out, "{\n  \"against\": \"");
    mmgr_line_put(&out, hex);
    mmgr_line_put(&out, "\",\n  \"tools\": {");
    for (unsigned int at = 0u; at < s_found.count; at += 1u)
    {
        CliToolFound tool;
        EMBED_CALL(found_read, ToolchainsChosenCtx, .place = at, .tool = &tool);
        mmgr_line_put(&out, (at != 0u) ? ",\n    " : "\n    ");
        EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &out,
                   .text_bytes = (const unsigned char *)tool.id,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = tool.id, .cap = CLI_NAME_MAX_LEN}));
        mmgr_line_put(&out, ": {\"state\": \"");
        mmgr_line_put(&out, tool.state);
        mmgr_line_put(&out, "\", \"program\": ");
        EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &out,
                   .text_bytes = (const unsigned char *)tool.program,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = tool.program, .cap = CLI_PATH_MAX_LEN}));
        mmgr_line_ch(&out, '}');
    }
    mmgr_line_put(&out, "\n  }\n}\n");
    const int written = mmgr_line_flush(&out);
    s_found.changed = !EMBED_CALL(cli_file_internal.file_end, CliFileCtx, .file = &file, .whole = written);
}

static int cli_toolchains_found_cache_run(const CliToolchainsIdCtx *args)
{
    const char *id = args->id;
    const char (*path)[CLI_PATH_MAX_LEN] = args->path_callback;
    unsigned int count = args->count;
    const unsigned long long against =
        EMBED_CALL(found_against, ToolchainsChosenCtx, .path_callback = path, .count = count);
    EMBED_CALL(found_current, ToolchainsChosenCtx, .against = against);
    const unsigned int place = EMBED_CALL(found_position, ToolchainsChosenCtx, .id = id);
    CliToolFound tool;
    memor.set(&(MemoriaCfg){.dst = &tool, .val = 0, .bytes = sizeof(tool)});
    if (place < s_found.count)
    {
        EMBED_CALL(found_read, ToolchainsChosenCtx, .place = place, .tool = &tool);
    }
    // where a kept program is not in its folder now, the code searches for the program again
    const int cached = (place < s_found.count) &&
                       ((tool.program[0] == '\0') ||
                        EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = tool.program));
    if (cached)
    {
        args->found->state = tool.state;
        args->found->has_program = tool.program[0] != '\0';
        memor.cpy(&(MemoriaCfg){.dst = args->found->program, .src = tool.program, .bytes = CLI_PATH_MAX_LEN});
        memor.cpy(&(MemoriaCfg){.dst = args->found->folder, .src = tool.program, .bytes = CLI_PATH_MAX_LEN});
        char *cut = args->found->folder;
        const unsigned long long cut_end = EMBED_CALL(
            cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = args->found->folder,
            .at = cellul.len(&(CatenaFinitaCfg){.src = args->found->folder, .cap = CLI_POOL_BYTES}), .set = "/\\");
        cut = (cut_end != 0ULL) ? (args->found->folder + (cut_end - 1ULL)) : cut;
        *cut = '\0';
    }
    return cached;
}

// One call of cli_toolchains_found_cache as a job of the toolchains: its arguments, and its result as the job ends
typedef struct
{
    const CliToolchainsIdCtx *args;
    int result;
} CliToolchainsJobToolchainsFoundCache;

// the job of cli_toolchains_found_cache, run by the thread that holds the claim of the toolchains
static void cli_toolchains_found_cache_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliToolchainsJobToolchainsFoundCache *const call = (CliToolchainsJobToolchainsFoundCache *)context;
    call->result = cli_toolchains_found_cache_run(call->args);
}

int cli_toolchains_found_cache(const CliToolchainsIdCtx *args)
{
    CliToolchainsJobToolchainsFoundCache call = {args, 0};
    toolchains_run(cli_toolchains_found_cache_job, &call);
    return call.result;
}

static void cli_toolchains_found_append_run(const CliToolchainsIdPathCtx *args)
{
    const char *id = args->id;
    const char (*path)[CLI_PATH_MAX_LEN] = args->path_callback;
    unsigned int count = args->count;
    const char *const state = EMBED_CALL(found_state, ToolchainsChosenCtx, .text = args->found_read->state);
    if (state == NULL)
    {
        return;
    }
    const unsigned long long against =
        EMBED_CALL(found_against, ToolchainsChosenCtx, .path_callback = path, .count = count);
    EMBED_CALL(found_current, ToolchainsChosenCtx, .against = against);
    (void)EMBED_CALL(found_append, ToolchainsChosenCtx, .id = id, .state = state,
                     .program = args->found_read->has_program ? args->found_read->program : "");
    if (s_found.refs == 0u)
    {
        found_write();
    }
}

// One call of cli_toolchains_found_append as a job of the toolchains: its arguments, and its result as the job ends
typedef struct
{
    const CliToolchainsIdPathCtx *args;
} CliToolchainsJobToolchainsFoundAppend;

// the job of cli_toolchains_found_append, run by the thread that holds the claim of the toolchains
static void cli_toolchains_found_append_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliToolchainsJobToolchainsFoundAppend *const call = (const CliToolchainsJobToolchainsFoundAppend *)context;
    cli_toolchains_found_append_run(call->args);
}

void cli_toolchains_found_append(const CliToolchainsIdPathCtx *args)
{
    CliToolchainsJobToolchainsFoundAppend call = {args};
    toolchains_run(cli_toolchains_found_append_job, &call);
}

static void cli_toolchains_found_ref_run(void)
{
    s_found.refs += 1u;
}

// One call of cli_toolchains_found_ref as a job of the toolchains: its arguments, and its result as the job ends
typedef struct
{
    int ran;
} CliToolchainsJobToolchainsFoundRef;

// the job of cli_toolchains_found_ref, run by the thread that holds the claim of the toolchains
static void cli_toolchains_found_ref_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliToolchainsJobToolchainsFoundRef *const call = (CliToolchainsJobToolchainsFoundRef *)context;
    call->ran = 1;
    cli_toolchains_found_ref_run();
}

void cli_toolchains_found_ref(void)
{
    CliToolchainsJobToolchainsFoundRef call = {0};
    toolchains_run(cli_toolchains_found_ref_job, &call);
}

static void cli_toolchains_found_let_run(void)
{
    s_found.refs -= 1u;
    if (s_found.refs == 0u)
    {
        found_write();
    }
}

// One call of cli_toolchains_found_let as a job of the toolchains: its arguments, and its result as the job ends
typedef struct
{
    int ran;
} CliToolchainsJobToolchainsFoundLet;

// the job of cli_toolchains_found_let, run by the thread that holds the claim of the toolchains
static void cli_toolchains_found_let_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliToolchainsJobToolchainsFoundLet *const call = (CliToolchainsJobToolchainsFoundLet *)context;
    call->ran = 1;
    cli_toolchains_found_let_run();
}

void cli_toolchains_found_let(void)
{
    CliToolchainsJobToolchainsFoundLet call = {0};
    toolchains_run(cli_toolchains_found_let_job, &call);
}
