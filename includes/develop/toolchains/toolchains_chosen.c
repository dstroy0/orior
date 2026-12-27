// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// toolchains_chosen.c: the folders that the reader gave orior, by tool, in toolchains.json in the folder of orior. Also
// the result of the search of each tool, in toolchains_found.json there. The code searches for a tool again only where
// the files of its search change
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/job_ring/job_ring.h"
#include "../../program/command_line/command_line_base_calls.h"
#include "../../text/messages/messages.h"
#include "../../text/text.h"
#include "toolchains_internal.h"

// The kept result of the search of a tool: its id, the way the search found it as `state` of Found records, and its
// program. The program is empty where the search found no program. Each result is in a movable cell of its own, sized
// to its texts. The cell holds the place of the state, the bytes of the id and of the program, then the id and the
// program with their 0
typedef struct
{
    char id[NAME_MAX_LEN];
    const char *state;
    char program[PATH_MAX_LEN];
} ToolFound;
typedef struct
{
    unsigned int state;
    unsigned int id_bytes;
    unsigned int program_bytes;
} ToolFoundHead;

// the tools cached at max
#define FOUND_MAX 1024u

// The kept searches. One hash holds the inputs of the searches: the folders of the PATH, the built manifest and the two
// files of the reader. Then the tools, `count` of them, and the token of the cell of each. Then whether the code read
// the file. Then the checks of each tool, which lock the cache, and the last check to let go writes the cache once.
// Last, whether the cache changed after the last write
typedef struct
{
    unsigned long long against;
    const CarcerMovableEntry *tool[FOUND_MAX];
    unsigned int count;
    int read;
    unsigned int refs;
    int changed;
} ToolsFound;

static ToolsFound s_found;

// The jobs that read and write the cache, the chosen tools' cell and the manifest's hash. They run one at a time, on a
// claim and job ring of their own
static JobRing s_toolchains_jobs = JOB_RING_INIT(s_toolchains_jobs);

// `run` with `context` run as one job of the toolchains ring
static void toolchains_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_toolchains_jobs, run, context);
}

// the states that the cache keeps with a search: the states that the inputs of the search give, and not a variable or
// the tree
static const char *const s_found_states[4] = {"chosen", "path", "found", "missing"};

// every tool's cell given back, the cache empty
static void found_emptied(void)
{
    for (unsigned int at = 0u; at < s_found.count; at += 1u)
    {
        (void)g_platform_guard->movable_buf_release(s_found.tool[at], g_toolchains_found_owner);
        s_found.tool[at] = EMBED_NULL;
    }
    s_found.count = 0u;
}

typedef struct
{
    Json *json;
    char *path;
    unsigned long long hash;
    const void *bytes;
    unsigned long long size;
    const char (*path_callback)[PATH_MAX_LEN];
    unsigned int count;
    const char *id;
    const char *state;
    const char *program;
    const char *text;
    unsigned long long against;
    unsigned long long needed;
    unsigned int place;
    ToolFound *tool;
} ToolchainsChosenCtx;

// the tool cached at `place` read off its cell into `tool`
static void found_read(const ToolchainsChosenCtx *args)
{
    ToolFoundHead head = {0u, 0u, 0u};
    memor.set(&(MemoriaCfg){.dst = args->tool, .val = 0, .bytes = EMBED_SIZEOF(*args->tool)});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_found.tool[args->place], .offset = 0ULL, .dst = &head, .bytes = EMBED_SIZEOF(head)});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_found.tool[args->place],
                                                                 .offset = EMBED_SIZEOF(head),
                                                                 .dst = args->tool->id,
                                                                 .bytes = head.id_bytes});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_found.tool[args->place],
                                                                 .offset = EMBED_SIZEOF(head) + head.id_bytes,
                                                                 .dst = args->tool->program,
                                                                 .bytes = head.program_bytes});
    args->tool->state = s_found_states[head.state & 3u];
}
// The folders that the reader gave, by tool, in a tree sized to them with space for one more folder. The result is the
// object of the folders. buf_release gives back the tree
EMBED_INLINE unsigned int chosen_read(const ToolchainsChosenCtx *args)
{
    Json *json = args->json;
    char *path = args->path;
    const int named =
        EMBED_CALL(toolchains_internal.file, ToolchainsToolchainsCtx, .name = "toolchains.json", .path = path);
    return EMBED_CALL(toolchains_json_internal.file_read, ToolchainsJsonCtx, .json = json,
                      .path_read = named ? path : "", .nodes_more = 1u, .text_more = PATH_MAX_LEN + NAME_MAX_LEN);
}

static int toolchains_on_choose_run(const ToolchainsIdFolderCfg *args)
{
    Json json;
    char path[PATH_MAX_LEN];
    const unsigned int chosen = EMBED_CALL(chosen_read, ToolchainsChosenCtx, .json = &json, .path = path);
    const char *const supplied =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                      .object = chosen, .name = args->id),
                   .length_pointer = EMBED_NULL);
    // the reader's own file gives the folder, and a folder past the room of a path names none
    const unsigned long long length =
        (supplied != EMBED_NULL) ? cellul.len(&(CatenaFinitaCfg){.src = supplied, .cap = PATH_MAX_LEN}) : PATH_MAX_LEN;
    const int fits = length < PATH_MAX_LEN;
    if (fits)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->folder, .src = supplied, .bytes = length + 1u});
    }
    g_platform_guard->buf_release((&json)->node, mmgr_owner_of_buf(platform_pool_series(), (&json)->node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = ((&json)),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return fits;
}

// One call of toolchains_on_choose as a job of the toolchains: its arguments, and its result as the job ends
typedef struct
{
    const ToolchainsIdFolderCfg *args;
    int result;
} ToolchainsJobToolchainsOnChoose;

// the job of toolchains_on_choose, run by the thread that holds the claim of the toolchains
static void toolchains_on_choose_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ToolchainsJobToolchainsOnChoose *const call = (ToolchainsJobToolchainsOnChoose *)context;
    call->result = toolchains_on_choose_run(call->args);
}

int toolchains_on_choose(const ToolchainsIdFolderCfg *args)
{
    ToolchainsJobToolchainsOnChoose call = {args, 0};
    toolchains_run(toolchains_on_choose_job, &call);
    return call.result;
}

// The toolchains that the reader chose, each a record of its id and its folder. They are in a movable cell of the
// process, which grows where the records pass its size
#define CHOSEN_RECORD (NAME_MAX_LEN + PATH_MAX_LEN)
static const CarcerMovableEntry *s_chosen_cell;
static unsigned long long s_chosen_bytes;

// the process's cell grown to `needed` bytes where it is less: the cell after, EMBED_NULL where the cells cannot meet
// it
EMBED_INLINE const CarcerMovableEntry *chosen_cell_grown(const ToolchainsChosenCtx *args)
{
    if (args->needed <= s_chosen_bytes)
    {
        return s_chosen_cell;
    }
    if (s_chosen_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_chosen_cell, g_toolchains_found_owner);
    }
    s_chosen_cell = g_platform_guard->movable_buf_alloc(args->needed, g_toolchains_found_owner);
    s_chosen_bytes = (s_chosen_cell != EMBED_NULL) ? args->needed : 0ULL;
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
    Json json;
    char path[PATH_MAX_LEN];
    const unsigned int chosen = EMBED_CALL(chosen_read, ToolchainsChosenCtx, .json = &json, .path = path);
    // a read the cells refused has no tree, and tells nothing
    if (chosen == JSON_NONE)
    {
        g_platform_guard->buf_release((&json)->node, mmgr_owner_of_buf(platform_pool_series(), (&json)->node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = ((&json)),
                   .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
        return;
    }
    EMBED_CALL(json_tree_object_name.json_sort, JsonTreeObjectNameCfg, .json = &json, .object = chosen);
    // the items chosen_records->counted first, the process's cell grown to a record for each, then each written as its
    // id and folder
    unsigned int items = 0u;
    for (unsigned int item = json.node[chosen].first; item != JSON_NONE; item = json.node[item].next)
    {
        items += 1u;
    }
    const CarcerMovableEntry *const cell =
        EMBED_CALL(chosen_cell_grown, ToolchainsChosenCtx, .needed = (unsigned long long)items * CHOSEN_RECORD);
    for (unsigned int item = json.node[chosen].first; (item != JSON_NONE) && (cell != EMBED_NULL);
         item = json.node[item].next)
    {
        const char *const folder = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                              .json_read = &json, .node = item, .length_pointer = EMBED_NULL);
        // a record holds a path's room for its folder, and a folder past it goes unlisted, as a cut one would name
        // another
        if ((folder != EMBED_NULL) &&
            (cellul.len(&(CatenaFinitaCfg){.src = folder, .cap = PATH_MAX_LEN}) < PATH_MAX_LEN))
        {
            char id[NAME_MAX_LEN];
            (void)cellul.copy(
                &(CatenaFinitaCfg){.dst = id, .src = json.text + json.node[item].key, .cap = NAME_MAX_LEN});
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = cell,
                                    .offset = (embed_word)chosen_records->count * CHOSEN_RECORD,
                                    .src = id,
                                    .bytes = cellul.len(&(CatenaFinitaCfg){.src = id, .cap = NAME_MAX_LEN}) + 1ULL});
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = cell,
                .offset = ((embed_word)chosen_records->count * CHOSEN_RECORD) + NAME_MAX_LEN,
                .src = folder,
                .bytes = cellul.len(&(CatenaFinitaCfg){.src = folder, .cap = PATH_MAX_LEN}) + 1ULL});
            chosen_records->count += 1u;
        }
    }
    g_platform_guard->buf_release((&json)->node, mmgr_owner_of_buf(platform_pool_series(), (&json)->node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = ((&json)),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    chosen_records->records = (chosen_records->count > 0u)
                                  ? g_platform_guard->temporary_buf_alloc(
                                        (unsigned long long)chosen_records->count * CHOSEN_RECORD, g_toolchains_owner)
                                  : EMBED_NULL;
    if (chosen_records->records != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = cell,
                                .offset = 0ULL,
                                .dst = chosen_records->records,
                                .bytes = (embed_word)chosen_records->count * CHOSEN_RECORD});
    }
}

void toolchains_toolchains_chosen_each(const ToolchainsContextCfg *args)
{
    // the records copied out in a job, and each passed on after it
    ChosenRecords chosen_records = {EMBED_NULL, 0u};
    toolchains_run(chosen_records_job, &chosen_records);
    for (unsigned int at = 0u; (chosen_records.records != EMBED_NULL) && (at < chosen_records.count); at += 1u)
    {
        const char *const record = chosen_records.records + ((unsigned long long)at * CHOSEN_RECORD);
        EMBED_CALL(args->each_callback, EachIdFolderCfg, .context = args->context, .id = record,
                   .folder = record + NAME_MAX_LEN);
    }
    g_platform_guard->buf_release(chosen_records.records, g_toolchains_owner);
}

int toolchains_choose(const ToolchainsIdCfg *args)
{
    Json manifest_json;
    char dir[PATH_MAX_LEN];
    EMBED_CALL(toolchains_text_internal.trim, ToolchainsTextCtx, .text = args->folder_read, .out = dir,
               .capacity = EMBED_SIZEOF(dir));
    const unsigned int manifest = EMBED_CALL(toolchains_json_nodes_more.manifest, ToolchainsJsonNodesMoreCfg,
                                             .json_out = &manifest_json, .nodes_more = 0u, .text_more = 0ULL);
    const unsigned int tool =
        EMBED_CALL(toolchains_json_manifest.tool, ToolchainsJsonManifestCfg, .json_out = &manifest_json,
                   .manifest = manifest, .id = args->id, .err_msg = args->err_msg);
    if (tool == JSON_NONE)
    {
        g_platform_guard->buf_release(manifest_json.node,
                                      mmgr_owner_of_buf(platform_pool_series(), manifest_json.node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&manifest_json),
                   .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
        return 0;
    }
    if (!EMBED_CALL(toolchains_json_dir.tool_program_in, ToolchainsJsonDirCfg, .json = &manifest_json, .tool = tool,
                    .dir = dir, .path = args->program))
    {
        command_line_message_put(&(MessageCfg){.id = "toolchains.folder-has-no-program",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"folder"},
                                               .values = (const char *const[]){dir},
                                               .count = 1u});
        const unsigned int programs = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                 .json_read = &manifest_json, .object = tool, .name = "programs");
        for (unsigned int item = manifest_json.node[programs].first; item != JSON_NONE;
             item = manifest_json.node[item].next)
        {
            mmgr_line_put(args->err_msg, (item != manifest_json.node[programs].first) ? ", " : "");
            const char *const name =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &manifest_json,
                           .node = item, .length_pointer = EMBED_NULL);
            mmgr_line_put(args->err_msg, (name != EMBED_NULL) ? name : "");
        }
        g_platform_guard->buf_release(manifest_json.node,
                                      mmgr_owner_of_buf(platform_pool_series(), manifest_json.node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&manifest_json),
                   .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
        return 0;
    }
    g_platform_guard->buf_release(manifest_json.node, mmgr_owner_of_buf(platform_pool_series(), manifest_json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&manifest_json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    Json json;
    char path[PATH_MAX_LEN];
    const unsigned int chosen = EMBED_CALL(chosen_read, ToolchainsChosenCtx, .json = &json, .path = path);
    EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = &json, .object = chosen, .name = args->id,
               .value =
                   EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg, .json = &json,
                              .text = dir, .length = cellul.len(&(CatenaFinitaCfg){.src = dir, .cap = POOL_BYTES})));
    const int saved = (path[0] != '\0') &&
                      EMBED_CALL(toolchains_path_internal.file_save, ToolchainsToolchainsPathCtx, .json_read = &json,
                                 .node = chosen, .path_read = path, .sorted = 1, .err_msg = args->err_msg);
    g_platform_guard->buf_release((&json)->node, mmgr_owner_of_buf(platform_pool_series(), (&json)->node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = ((&json)),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    if ((path[0] == '\0') && !saved)
    {
        mmgr_line_put(args->err_msg, command_line_message("toolchains-added.cannot-find-settings"));
    }
    return saved;
}

int toolchains_forget(const ToolchainsIdErrMsgCfg *args)
{
    Json json;
    char path[PATH_MAX_LEN];
    const unsigned int chosen = EMBED_CALL(chosen_read, ToolchainsChosenCtx, .json = &json, .path = path);
    int saved = 1;
    if (EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json, .object = chosen,
                   .name = args->id) != JSON_NONE)
    {
        EMBED_CALL(json_tree_object_name.json_remove, JsonTreeObjectNameCfg, .json = &json, .object = chosen,
                   .name = args->id);
        saved = EMBED_CALL(toolchains_path_internal.file_save, ToolchainsToolchainsPathCtx, .json_read = &json,
                           .node = chosen, .path_read = path, .sorted = 1, .err_msg = args->err_msg);
    }
    g_platform_guard->buf_release((&json)->node, mmgr_owner_of_buf(platform_pool_series(), (&json)->node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = ((&json)),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return saved;
}

int toolchains_chosen_program(const ToolchainsIdPathCfg *args)
{
    Json manifest_json;
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(toolchains_id_folder.choose, ToolchainsIdFolderCfg, .id = args->id, .folder = folder))
    {
        return 0;
    }
    char err_buf[PATH_MAX_LEN];
    VerbaLinea err_msg = {err_buf, EMBED_SIZEOF(err_buf), 0ULL};
    const unsigned int tool =
        EMBED_CALL(toolchains_json_manifest.tool, ToolchainsJsonManifestCfg, .json_out = &manifest_json,
                   .manifest = EMBED_CALL(toolchains_json_nodes_more.manifest, ToolchainsJsonNodesMoreCfg,
                                          .json_out = &manifest_json, .nodes_more = 0u, .text_more = 0ULL),
                   .id = args->id, .err_msg = &err_msg);
    const int found =
        (tool != JSON_NONE) && EMBED_CALL(toolchains_json_dir.tool_program_in, ToolchainsJsonDirCfg,
                                          .json = &manifest_json, .tool = tool, .dir = folder, .path = args->path);
    g_platform_guard->buf_release(manifest_json.node, mmgr_owner_of_buf(platform_pool_series(), manifest_json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&manifest_json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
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
    const char (*path)[PATH_MAX_LEN] = args->path_callback;
    static unsigned long long s_manifest;
    // the program holds the manifest. Thus the code hashes it one time
    s_manifest = (s_manifest != 0ULL)
                     ? s_manifest
                     : EMBED_CALL(found_hash, ToolchainsChosenCtx, .hash = 14695981039346656037ULL,
                                  .bytes = bundled_toolchains_json(), .size = bundled_toolchains_json_size());
    unsigned long long hash = s_manifest;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        hash = EMBED_CALL(found_hash, ToolchainsChosenCtx, .hash = hash, .bytes = path[at],
                          .size = cellul.len(&(CatenaFinitaCfg){.src = path[at], .cap = POOL_BYTES}) + 1u);
    }
    static const char *const s_files[2] = {"user_toolchains.json", "toolchains.json"};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        char file[PATH_MAX_LEN];
        unsigned long long stamp[2] = {0ULL, 0ULL};
        if (EMBED_CALL(toolchains_internal.file, ToolchainsToolchainsCtx, .name = s_files[at], .path = file))
        {
            (void)EMBED_CALL(path_size_internal.file_stamp, PathSizeCtx, .path = file, .size_pointer = &stamp[0],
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
        ToolFound tool;
        EMBED_CALL(found_read, ToolchainsChosenCtx, .place = place, .tool = &tool);
        if (cellul.eq(&(CatenaFinitaCfg){.src = tool.id, .other = args->id, .cap = NAME_MAX_LEN}))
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
    const unsigned long long id_length = cellul.len(&(CatenaFinitaCfg){.src = args->id, .cap = NAME_MAX_LEN});
    const unsigned long long program_length = cellul.len(&(CatenaFinitaCfg){.src = args->program, .cap = PATH_MAX_LEN});
    const unsigned int place = found_position(args);
    unsigned int state = 0u;
    while ((state < 4u) &&
           !cellul.eq(&(CatenaFinitaCfg){.src = args->state, .other = s_found_states[state], .cap = NAME_MAX_LEN}))
    {
        state += 1u;
    }
    if ((id_length >= NAME_MAX_LEN) || (program_length >= PATH_MAX_LEN) || (state == 4u) || (place >= FOUND_MAX))
    {
        return 0;
    }
    // the texts' bytes with their ends are far inside what an unsigned int counts
    const ToolFoundHead head = {state, (unsigned int)id_length + 1u, (unsigned int)program_length + 1u};
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(
        EMBED_SIZEOF(head) + head.id_bytes + head.program_bytes, g_toolchains_found_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = &head, .bytes = EMBED_SIZEOF(head)});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = EMBED_SIZEOF(head), .src = args->id, .bytes = head.id_bytes});
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = cell, .offset = EMBED_SIZEOF(head) + head.id_bytes, .src = args->program, .bytes = head.program_bytes});
    if (place < s_found.count)
    {
        (void)g_platform_guard->movable_buf_release(s_found.tool[place], g_toolchains_found_owner);
    }
    s_found.tool[place] = cell;
    s_found.count += (place == s_found.count) ? 1u : 0u;
    s_found.changed = 1;
    return 1;
}

// the state of a kept search that reads as `text`, or EMBED_NULL where no state reads as `text`
EMBED_INLINE const char *found_state(const ToolchainsChosenCtx *args)
{
    for (unsigned int at = 0u; (args->text != EMBED_NULL) && (at < 4u); at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->text, .other = s_found_states[at], .cap = NAME_MAX_LEN}))
        {
            return s_found_states[at];
        }
    }
    return EMBED_NULL;
}

// The cache, read from toolchains_found.json one time in a job of the toolchains ring. The code empties the cache
// where the inputs of the search changed after the code made the cache
static void found_current(const ToolchainsChosenCtx *args)
{
    unsigned long long against = args->against;
    if (!s_found.read)
    {
        s_found.read = 1;
        Json json;
        char path[PATH_MAX_LEN];
        const int named = EMBED_CALL(toolchains_internal.file, ToolchainsToolchainsCtx, .name = "toolchains_found.json",
                                     .path = path);
        const unsigned int root_node = EMBED_CALL(toolchains_json_internal.file_read, ToolchainsJsonCtx, .json = &json,
                                                  .path_read = named ? path : "", .nodes_more = 0u, .text_more = 0ULL);
        const char *const hex =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                          .object = root_node, .name = "against"),
                       .length_pointer = EMBED_NULL);
        for (const char *at = hex; (at != EMBED_NULL) && (*at != '\0'); at += 1)
        {
            // a hex digit read as its value, which an unsigned long long represents
            const unsigned long long digit =
                (*at >= 'a') ? (unsigned long long)(*at - 'a' + 10) : (unsigned long long)(*at - '0');
            s_found.against = (s_found.against << 4u) | (digit & 0xFULL);
        }
        const unsigned int tools = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                              .object = root_node, .name = "tools");
        for (unsigned int item = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json,
                                            .node = tools, .type = CFG_JSON_OBJECT)
                                     ? json.node[tools].first
                                     : JSON_NONE;
             item != JSON_NONE; item = json.node[item].next)
        {
            const char *const state = EMBED_CALL(
                found_state, ToolchainsChosenCtx,
                .text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                      .json_read = &json, .object = item, .name = "state"),
                                   .length_pointer = EMBED_NULL));
            const char *const program =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                           .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                              .object = item, .name = "program"),
                           .length_pointer = EMBED_NULL);
            if (state != EMBED_NULL)
            {
                (void)EMBED_CALL(found_append, ToolchainsChosenCtx, .id = json.text + json.node[item].key,
                                 .state = state, .program = (program != EMBED_NULL) ? program : "");
            }
        }
        g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
                   .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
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
    char path[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    if (!s_found.changed ||
        !EMBED_CALL(toolchains_internal.file, ToolchainsToolchainsCtx, .name = "toolchains_found.json", .path = path))
    {
        return;
    }
    if (EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder);
    }
    char hex[17];
    for (unsigned int at = 0u; at < 16u; at += 1u)
    {
        hex[at] = "0123456789abcdef"[(s_found.against >> ((15u - at) * 4u)) & 0xFULL];
    }
    hex[16] = '\0';
    FileWriting file;
    char piece[4096];
    if (!EMBED_CALL(path_file_internal.file_begin, PathFileCtx, .file = &file, .path = path))
    {
        return;
    }
    VerbaLinea out = {piece, EMBED_SIZEOF(piece), 0ULL, file_write_chunk, &file, 0ULL};
    mmgr_line_put(&out, "{\n  \"against\": \"");
    mmgr_line_put(&out, hex);
    mmgr_line_put(&out, "\",\n  \"tools\": {");
    for (unsigned int at = 0u; at < s_found.count; at += 1u)
    {
        ToolFound tool;
        EMBED_CALL(found_read, ToolchainsChosenCtx, .place = at, .tool = &tool);
        mmgr_line_put(&out, (at != 0u) ? ",\n    " : "\n    ");
        EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &out,
                   .text_bytes = (const unsigned char *)tool.id,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = tool.id, .cap = NAME_MAX_LEN}));
        mmgr_line_put(&out, ": {\"state\": \"");
        mmgr_line_put(&out, tool.state);
        mmgr_line_put(&out, "\", \"program\": ");
        EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &out,
                   .text_bytes = (const unsigned char *)tool.program,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = tool.program, .cap = PATH_MAX_LEN}));
        mmgr_line_ch(&out, '}');
    }
    mmgr_line_put(&out, "\n  }\n}\n");
    const int written = mmgr_line_flush(&out);
    s_found.changed = !EMBED_CALL(file_internal.file_end, FileCtx, .file = &file, .whole = written);
}

static int toolchains_found_cache_run(const ToolchainsIdCtx *args)
{
    const char *id = args->id;
    const char (*path)[PATH_MAX_LEN] = args->path_callback;
    unsigned int count = args->count;
    const unsigned long long against =
        EMBED_CALL(found_against, ToolchainsChosenCtx, .path_callback = path, .count = count);
    EMBED_CALL(found_current, ToolchainsChosenCtx, .against = against);
    const unsigned int place = EMBED_CALL(found_position, ToolchainsChosenCtx, .id = id);
    ToolFound tool;
    memor.set(&(MemoriaCfg){.dst = &tool, .val = 0, .bytes = EMBED_SIZEOF(tool)});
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
        memor.cpy(&(MemoriaCfg){.dst = args->found->program, .src = tool.program, .bytes = PATH_MAX_LEN});
        memor.cpy(&(MemoriaCfg){.dst = args->found->folder, .src = tool.program, .bytes = PATH_MAX_LEN});
        char *cut = args->found->folder;
        const unsigned long long cut_end = EMBED_CALL(
            text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->found->folder,
            .at = cellul.len(&(CatenaFinitaCfg){.src = args->found->folder, .cap = POOL_BYTES}), .set = "/\\");
        cut = (cut_end != 0ULL) ? (args->found->folder + (cut_end - 1ULL)) : cut;
        *cut = '\0';
    }
    return cached;
}

// One call of toolchains_found_cache as a job of the toolchains: its arguments, and its result as the job ends
typedef struct
{
    const ToolchainsIdCtx *args;
    int result;
} ToolchainsJobToolchainsFoundCache;

// the job of toolchains_found_cache, run by the thread that holds the claim of the toolchains
static void toolchains_found_cache_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ToolchainsJobToolchainsFoundCache *const call = (ToolchainsJobToolchainsFoundCache *)context;
    call->result = toolchains_found_cache_run(call->args);
}

int toolchains_found_cache(const ToolchainsIdCtx *args)
{
    ToolchainsJobToolchainsFoundCache call = {args, 0};
    toolchains_run(toolchains_found_cache_job, &call);
    return call.result;
}

static void toolchains_found_append_run(const ToolchainsIdPathCtx *args)
{
    const char *id = args->id;
    const char (*path)[PATH_MAX_LEN] = args->path_callback;
    unsigned int count = args->count;
    const char *const state = EMBED_CALL(found_state, ToolchainsChosenCtx, .text = args->found_read->state);
    if (state == EMBED_NULL)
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

// One call of toolchains_found_append as a job of the toolchains: its arguments, and its result as the job ends
typedef struct
{
    const ToolchainsIdPathCtx *args;
} ToolchainsJobToolchainsFoundAppend;

// the job of toolchains_found_append, run by the thread that holds the claim of the toolchains
static void toolchains_found_append_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const ToolchainsJobToolchainsFoundAppend *const call = (const ToolchainsJobToolchainsFoundAppend *)context;
    toolchains_found_append_run(call->args);
}

void toolchains_found_append(const ToolchainsIdPathCtx *args)
{
    ToolchainsJobToolchainsFoundAppend call = {args};
    toolchains_run(toolchains_found_append_job, &call);
}

static void toolchains_found_ref_run(void)
{
    s_found.refs += 1u;
}

// One call of toolchains_found_ref as a job of the toolchains: its arguments, and its result as the job ends
typedef struct
{
    int ran;
} ToolchainsJobToolchainsFoundRef;

// the job of toolchains_found_ref, run by the thread that holds the claim of the toolchains
static void toolchains_found_ref_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ToolchainsJobToolchainsFoundRef *const call = (ToolchainsJobToolchainsFoundRef *)context;
    call->ran = 1;
    toolchains_found_ref_run();
}

void toolchains_found_ref(void)
{
    ToolchainsJobToolchainsFoundRef call = {0};
    toolchains_run(toolchains_found_ref_job, &call);
}

static void toolchains_found_let_run(void)
{
    s_found.refs -= 1u;
    if (s_found.refs == 0u)
    {
        found_write();
    }
}

// One call of toolchains_found_let as a job of the toolchains: its arguments, and its result as the job ends
typedef struct
{
    int ran;
} ToolchainsJobToolchainsFoundLet;

// the job of toolchains_found_let, run by the thread that holds the claim of the toolchains
static void toolchains_found_let_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ToolchainsJobToolchainsFoundLet *const call = (ToolchainsJobToolchainsFoundLet *)context;
    call->ran = 1;
    toolchains_found_let_run();
}

void toolchains_found_let(void)
{
    ToolchainsJobToolchainsFoundLet call = {0};
    toolchains_run(toolchains_found_let_job, &call);
}
