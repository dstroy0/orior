// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// toolchains_path.c: the tree whose own tools come first, and its environment. Also the PATH's folders as impero reads
// them, the PATH that every step runs with, and a folder added to the reader's own PATH
#include "../command_line/callback_cfg.h"
#include "../command_line/job_ring.h"
#include "../command_line/pool.h"
#include "../text/text.h"
#include "toolchains_internal.h"

// how long the login shell gets to report its PATH, in milliseconds
#define CLI_SHELL_PATIENCE 10000ULL

// the byte between the folders of a PATH on this system
#define CLI_SEPARATOR (g_cli_system_facts.list_separator)

// the open tree, its environment, and the PATH that the reader's login shell sets. The code reads it once, on a thread
// of its own, when a caller first requests the PATH's folders, and gives none until then. A program opened from the
// desktop starts with less of a PATH than a terminal gives. A slow shell profile blocks nothing
static char s_tree[CLI_PATH_MAX_LEN];
static int s_has_tree;
static CliTreeEnvironment s_environment;
static int s_has_environment;
static char s_shell_path[CLI_PATH_TEXT];
static int s_shell_queried;
static int s_shell_read;
static int s_shell_asked;
static int s_shell_ended;
static CliThread s_shell_thread;

// The jobs that read and write the login shell's PATH and the steps of its read. The shell's thread and its callers
// share them, and so only a job of this ring reads or writes them
static CliJobRing s_shell_jobs = CLI_JOB_RING_INIT(s_shell_jobs);

void cli_toolchains_set_tree(const CliToolchainsRootCfg *args)
{
    memor.cpy(&(MemoriaCfg){.dst = s_tree,
                            .src = args->root,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = CLI_POOL_BYTES}) + 1u});
    s_has_tree = 1;
}

unsigned int cli_toolchains_tree_tools(const CliToolchainsCountCfg *args)
{
    static const char *const s_folders[CLI_TREE_TOOLS] = {"/node_modules/.bin", "/vendor/bin"};
    char root[CLI_PATH_MAX_LEN];
    const int has = s_has_tree;
    memor.cpy(&(MemoriaCfg){.dst = root,
                            .src = s_tree,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = s_tree, .cap = CLI_POOL_BYTES}) + 1u});
    unsigned int count = 0u;
    for (unsigned int at = 0u; has && (at < CLI_TREE_TOOLS) && (count < args->capacity); at += 1u)
    {
        VerbaLinea line = {args->folders[count], CLI_PATH_MAX_LEN, 0ULL};
        mmgr_line_put(&line, root);
        mmgr_line_put(&line, s_folders[at]);
        count += ((mmgr_line_finish(&line) != 0ULL) &&
                  EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = args->folders[count]))
                     ? 1u
                     : 0u;
    }
    return count;
}

void cli_toolchains_set_environment(const CliToolchainsEnvironmentCfg *args)
{
    s_has_environment = args->environment != NULL;
    if (args->environment != NULL)
    {
        s_environment = *args->environment;
    }
}

int cli_toolchains_environment(const CliToolchainsCfg *args)
{
    CliTreeEnvironment *environment = args->environment_out;
    const int has = s_has_environment;
    if (has)
    {
        *environment = s_environment;
    }
    return has;
}

// The PATH `shell` sets as a login shell, or none where it reports none within the patience: 1, or 0
int cli_toolchains_path_of_shell(const CliToolchainsShellCtx *args)
{
    const char *const words[5] = {args->shell, "-l", "-c", "printf '%s' \"$PATH\"", NULL};
    PlatformProgram spawned;
    char err_buf[CLI_PATH_MAX_LEN];
    VerbaLinea err_msg = {err_buf, sizeof(err_buf), 0ULL};
    if (!EMBED_CALL(cli_words_err_msg_internal.spawn, CliWordsErrMsgCtx, .spawned = &spawned, .words = words,
                    .folder = NULL, .settings = NULL, .count = 0u, .detached = 1, .err_msg = &err_msg))
    {
        return 0;
    }
    const unsigned long long began = cli_clock_milliseconds();
    long long code = 0LL;
    while (!EMBED_CALL(cli_spawned_internal.spawn_poll, CliSpawnedCtx, .spawned = &spawned, .code = &code))
    {
        if ((cli_clock_milliseconds() - began) >= CLI_SHELL_PATIENCE)
        {
            EMBED_CALL(cli_id_internal.spawn_tree_end, CliIdCtx, .id_u64 = spawned.id);
            EMBED_CALL(cli_spawned_internal.spawn_wait, CliSpawnedCtx, .spawned = &spawned);
            EMBED_CALL(cli_spawned_internal.spawn_close, CliSpawnedCtx, .spawned = &spawned);
            return 0;
        }
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 20u);
    }
    unsigned long long read = 0ULL;
    for (;;)
    {
        const unsigned long long got =
            EMBED_CALL(cli_capacity_pipe_handle_internal.spawn_read, CliCapacityPipeHandleCtx,
                       .pipe_handle = spawned.out, .piece = args->path + read, .capacity = args->size - read - 1ULL);
        if (got == 0ULL)
        {
            break;
        }
        read += got;
    }
    EMBED_CALL(cli_spawned_internal.spawn_close, CliSpawnedCtx, .spawned = &spawned);
    read = EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg, .text = args->path, .at = read,
                      .set = CLI_TEXT_WHITE);
    args->path[read] = '\0';
    return read != 0ULL;
}

// what the shell's thread read: the PATH's text, and 1 where the shell reported one
typedef struct
{
    const char *text;
    int read;
} ToolchainsShellRead;

// the job that keeps what the shell's thread read, and ends the read
static void cli_shell_read_stored(void *context)
{
    // Explicit cast reads the context as the record that the shell's thread pushed with the job
    const ToolchainsShellRead *const retained = (const ToolchainsShellRead *)context;
    if (retained->read)
    {
        memor.cpy(&(MemoriaCfg){.dst = s_shell_path,
                                .src = retained->text,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = retained->text, .cap = CLI_POOL_BYTES}) + 1u});
        s_shell_read = 1;
    }
    s_shell_ended = 1;
}

// The shell's thread. No caller waits for it, and so it holds a pass of the pool while it holds its cell. Where the
// pool closed first, the process ends, and the thread takes no cell and ends no read
static void cli_shell_read_state(void *context)
{
    const char *const shell = (const char *)context;
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return;
    }
    char *const text = g_platform_guard->temporary_buf_alloc(CLI_PATH_TEXT, g_cli_toolchains_owner);
    const int read = (text != NULL) && EMBED_CALL(cli_toolchains_shell_internal.path_of_shell, CliToolchainsShellCtx,
                                                  .shell = shell, .path = text, .size = CLI_PATH_TEXT);
    ToolchainsShellRead retained = {text, read};
    cli_job_ring_run(&s_shell_jobs, cli_shell_read_stored, &retained);
    g_platform_guard->persistent_buf_release(text, g_cli_toolchains_owner);
    platform_pool_pass_left(&pass);
}

// the job that answers whether the read ended, or was never asked for, into the int at `context`
static void cli_shell_ended_read(void *context)
{
    // Explicit cast reads the context as the answer of the caller that pushed the job
    int *const ended = (int *)context;
    *ended = !s_shell_asked || s_shell_ended;
}

int cli_toolchains_shell_path_read(void)
{
    int ended = 0;
    cli_job_ring_run(&s_shell_jobs, cli_shell_ended_read, &ended);
    return ended;
}

typedef struct
{
    char *path;
    unsigned long long size;
    const char *text;
    char (*folders)[CLI_PATH_MAX_LEN];
    unsigned int count;
    unsigned int capacity;
    unsigned int list_entries;
    const char (*from)[CLI_PATH_MAX_LEN];
    const CarcerMovableEntry *cell;
    unsigned long long *bytes;
    unsigned long long needed;
} ToolchainsPathCtx;
// a request of the login shell's PATH, and its answer
typedef struct
{
    const ToolchainsPathCtx *args;
    int read;
} ToolchainsShellAsk;

// The job that copies the login shell's PATH into the request's `path` once the shell's thread read it. The first
// request starts that thread
static void cli_shell_asked(void *context)
{
    // Explicit cast reads the context as the request of the caller that pushed the job
    ToolchainsShellAsk *const ask = (ToolchainsShellAsk *)context;
    const ToolchainsPathCtx *const args = ask->args;
    static char s_shell[CLI_PATH_MAX_LEN];
    const int query = !s_shell_queried;
    s_shell_queried = 1;
    const int read = s_shell_read;
    if (read)
    {
        memor.cpy(
            &(MemoriaCfg){.dst = args->path,
                          .src = s_shell_path,
                          .bytes = cellul.len(&(CatenaFinitaCfg){.src = s_shell_path, .cap = CLI_POOL_BYTES}) + 1u});
    }
    if (query && EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "SHELL",
                            .value_out = s_shell, .capacity = sizeof(s_shell)))
    {
        s_shell_thread.run = cli_shell_read_state;
        s_shell_thread.context = s_shell;
        s_shell_asked = 1;
        EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &s_shell_thread);
    }
    ask->read = read;
}

// the login shell's PATH into `path`. 1 once the code read it. The read begins the first time that a caller requests it
EMBED_INLINE int cli_shell_path(const ToolchainsPathCtx *args)
{
    // a login shell sets the PATH only where the reader's shell profiles hold it
    if (!g_cli_system_facts.path_in_profiles)
    {
        return 0;
    }
    ToolchainsShellAsk ask = {args, 0};
    cli_job_ring_run(&s_shell_jobs, cli_shell_asked, &ask);
    return ask.read;
}

// each folder of a PATH's text put after the folders, each once by its key: the count after
EMBED_INLINE unsigned int cli_split(const ToolchainsPathCtx *args)
{
    unsigned int count = args->count;
    const char separators[2] = {CLI_SEPARATOR, '\0'};
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = CLI_POOL_BYTES});
    for (unsigned long long from = 0ULL; from <= size;)
    {
        // each folder, to the next separator or to the PATH's end
        const unsigned long long begin = from;
        const unsigned long long at = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                 .text = args->text, .at = begin, .size = size, .set = separators);
        from = at + 1ULL;
        char folder[CLI_PATH_MAX_LEN];
        VerbaLinea line = {folder, sizeof(folder), 0ULL};
        mmgr_line_put_n(&line, args->text + begin, at - begin);
        if ((at > begin) && (mmgr_line_finish(&line) != 0ULL))
        {
            char key[CLI_PATH_MAX_LEN];
            EMBED_CALL(cli_toolchains_dir_key.key_get, CliToolchainsDirKeyCfg, .dir = folder, .key = key);
            int seen = 0;
            unsigned int each = 0u;
            while (!seen && (each < count))
            {
                char path_buf[CLI_PATH_MAX_LEN];
                EMBED_CALL(cli_toolchains_dir_key.key_get, CliToolchainsDirKeyCfg, .dir = args->folders[each],
                           .key = path_buf);
                seen = cellul.eq(&(CatenaFinitaCfg){.src = path_buf, .other = key, .cap = CLI_POOL_BYTES});
                each += 1u;
            }
            if (!seen && (count < args->capacity))
            {
                memor.cpy(
                    &(MemoriaCfg){.dst = args->folders[count],
                                  .src = folder,
                                  .bytes = cellul.len(&(CatenaFinitaCfg){.src = folder, .cap = CLI_POOL_BYTES}) + 1u});
                count += 1u;
            }
        }
    }
    return count;
}

// the system's and the reader's PATH as the registry stores them now, put after the folders: the count after
EMBED_INLINE unsigned int cli_registry_folders(const ToolchainsPathCtx *args)
{
    unsigned int count = args->count;
    unsigned int capacity = args->capacity;
    // the PATH as the registry stores it and as it reads expanded, a cell of the two
    char *const registry_buf = g_platform_guard->temporary_buf_alloc(2ULL * CLI_PATH_TEXT, g_cli_toolchains_owner);
    if (registry_buf != NULL)
    {
        char *const expanded = registry_buf + CLI_PATH_TEXT;
        if (EMBED_CALL(cli_out_internal.registry_machine_path, CliOutCtx, .out = registry_buf,
                       .capacity = CLI_PATH_TEXT))
        {
            EMBED_CALL(cli_out_internal.registry_expand, CliOutCtx, .text = registry_buf, .out = expanded,
                       .capacity = CLI_PATH_TEXT);
            count = EMBED_CALL(cli_split, ToolchainsPathCtx, .text = expanded, .folders = args->folders, .count = count,
                               .capacity = capacity);
        }
        if (EMBED_CALL(cli_out_capacity_internal.registry_user_value, CliOutCapacityCtx, .name = "Path",
                       .out = registry_buf, .capacity = CLI_PATH_TEXT))
        {
            EMBED_CALL(cli_out_internal.registry_expand, CliOutCtx, .text = registry_buf, .out = expanded,
                       .capacity = CLI_PATH_TEXT);
            count = EMBED_CALL(cli_split, ToolchainsPathCtx, .text = expanded, .folders = args->folders, .count = count,
                               .capacity = capacity);
        }
    }
    g_platform_guard->persistent_buf_release(registry_buf, g_cli_toolchains_owner);
    return count;
}

unsigned int cli_toolchains_path_folders(const CliToolchainsCountCfg *args)
{
    char (*folders)[CLI_PATH_MAX_LEN] = args->folders;
    unsigned int capacity = args->capacity;
    char *const text = g_platform_guard->temporary_buf_alloc(CLI_PATH_TEXT, g_cli_toolchains_owner);
    unsigned int count =
        EMBED_CALL(cli_toolchains_count.tree_tools, CliToolchainsCountCfg, .folders = folders, .capacity = capacity);
    count =
        EMBED_CALL(cli_registry_folders, ToolchainsPathCtx, .folders = folders, .count = count, .capacity = capacity);
    if ((text != NULL) && EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "PATH",
                                     .value_out = text, .capacity = CLI_PATH_TEXT))
    {
        count = EMBED_CALL(cli_split, ToolchainsPathCtx, .text = text, .folders = folders, .count = count,
                           .capacity = capacity);
    }
    if ((text != NULL) && EMBED_CALL(cli_shell_path, ToolchainsPathCtx, .path = text, .size = CLI_PATH_TEXT))
    {
        count = EMBED_CALL(cli_split, ToolchainsPathCtx, .text = text, .folders = folders, .count = count,
                           .capacity = capacity);
    }
    g_platform_guard->persistent_buf_release(text, g_cli_toolchains_owner);
    return count;
}

// the folders a list the separator parts names at max: one for each separator, and one more
EMBED_INLINE unsigned int cli_parts(const ToolchainsPathCtx *args)
{
    const char *text = args->text;
    unsigned int parts = 1u;
    parts += (unsigned int)EMBED_CALL(cli_text_size_byte.count, CliTextSizeByteCfg, .text = text,
                                      .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES}),
                                      .byte = CLI_SEPARATOR);
    return parts;
}

char (*cli_toolchains_path_allocated(unsigned int *count, const CellOwner *owner)) [CLI_PATH_MAX_LEN] {
    // the max folders the tree's tools, the registry's two paths, the PATH and the shell's PATH name, counted from
    // their texts as cli_toolchains_path_folders reads them
    char *const text = g_platform_guard->temporary_buf_alloc(2ULL * CLI_PATH_TEXT, g_cli_toolchains_owner);
    char *const expanded = (text != NULL) ? text + CLI_PATH_TEXT : NULL;
    if (text == NULL)
    {
        *count = 0u;
        return NULL;
    }
    unsigned int max = CLI_TREE_TOOLS;
    if (EMBED_CALL(cli_out_internal.registry_machine_path, CliOutCtx, .out = text, .capacity = CLI_PATH_TEXT))
    {
        EMBED_CALL(cli_out_internal.registry_expand, CliOutCtx, .text = text, .out = expanded,
                   .capacity = CLI_PATH_TEXT);
        max += EMBED_CALL(cli_parts, ToolchainsPathCtx, .text = expanded);
    }
    if (EMBED_CALL(cli_out_capacity_internal.registry_user_value, CliOutCapacityCtx, .name = "Path", .out = text,
                   .capacity = CLI_PATH_TEXT))
    {
        EMBED_CALL(cli_out_internal.registry_expand, CliOutCtx, .text = text, .out = expanded,
                   .capacity = CLI_PATH_TEXT);
        max += EMBED_CALL(cli_parts, ToolchainsPathCtx, .text = expanded);
    }
    max += EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "PATH", .value_out = text,
                      .capacity = CLI_PATH_TEXT)
               ? EMBED_CALL(cli_parts, ToolchainsPathCtx, .text = text)
               : 0u;
    max += EMBED_CALL(cli_shell_path, ToolchainsPathCtx, .path = text, .size = CLI_PATH_TEXT)
               ? EMBED_CALL(cli_parts, ToolchainsPathCtx, .text = text)
               : 0u;
    g_platform_guard->persistent_buf_release(text, g_cli_toolchains_owner);
    char (*const folders)[CLI_PATH_MAX_LEN] =
        g_platform_guard->temporary_buf_alloc((unsigned long long)max * CLI_PATH_MAX_LEN, owner);
    *count = (folders != NULL) ? EMBED_CALL(cli_toolchains_count.path_folders, CliToolchainsCountCfg,
                                            .folders = folders, .capacity = max)
                               : 0u;
    return folders;
}

int cli_toolchains_on_path(const CliToolchainsNamesCfg *args)
{
    unsigned int folders = 0u;
    char (*const path)[CLI_PATH_MAX_LEN] = cli_toolchains_path_allocated(&folders, g_cli_toolchains_owner);
    int found = 0;
    unsigned int at = 0u;
    while (!found && (at < folders))
    {
        found = EMBED_CALL(cli_toolchains_dir.program_in, CliToolchainsDirCfg, .dir = path[at], .names = args->names,
                           .count = args->count, .path = args->program);
        at += 1u;
    }
    g_platform_guard->persistent_buf_release(path, g_cli_toolchains_owner);
    return found;
}

unsigned int cli_toolchains_system_path(const CliToolchainsCountCfg *args)
{
    char (*folders)[CLI_PATH_MAX_LEN] = args->folders;
    unsigned int capacity = args->capacity;
    // the registry holds the PATH where the reader's shell profiles do not, else the PATH this program started with
    if (!g_cli_system_facts.path_in_profiles)
    {
        return EMBED_CALL(cli_registry_folders, ToolchainsPathCtx, .folders = folders, .count = 0u,
                          .capacity = capacity);
    }
    char *const text = g_platform_guard->temporary_buf_alloc(CLI_PATH_TEXT, g_cli_toolchains_owner);
    const unsigned int count =
        ((text != NULL) && EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "PATH",
                                      .value_out = text, .capacity = CLI_PATH_TEXT))
            ? EMBED_CALL(cli_split, ToolchainsPathCtx, .text = text, .folders = folders, .count = 0u,
                         .capacity = capacity)
            : 0u;
    g_platform_guard->persistent_buf_release(text, g_cli_toolchains_owner);
    return count;
}

// The folders the reader gave for toolchains, put after the folders where each is a folder, or only counted where
// `folders` is NULL
typedef struct
{
    char (*folders)[CLI_PATH_MAX_LEN];
    unsigned int count;
    unsigned int capacity;
} CliChosenFolders;

static void cli_chosen_each(const CliEachIdFolderCfg *args)
{
    CliChosenFolders *const chosen = (CliChosenFolders *)args->context;
    if (!EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = args->folder))
    {
        return;
    }
    if (chosen->folders == NULL)
    {
        chosen->count += 1u;
        return;
    }
    if (chosen->count < chosen->capacity)
    {
        memor.cpy(
            &(MemoriaCfg){.dst = chosen->folders[chosen->count],
                          .src = args->folder,
                          .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->folder, .cap = CLI_POOL_BYTES}) + 1u});
        chosen->count += 1u;
    }
}

// `count` folders of `from` put after the folders, `list_entries` of them, which have room for `capacity`. The count
// after
EMBED_INLINE unsigned int cli_folders_append(const ToolchainsPathCtx *args)
{
    unsigned int list_entries = args->list_entries;
    for (unsigned int at = 0u; (at < args->count) && (list_entries < args->capacity); at += 1u)
    {
        memor.cpy(
            &(MemoriaCfg){.dst = args->folders[list_entries],
                          .src = args->from[at],
                          .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->from[at], .cap = CLI_POOL_BYTES}) + 1u});
        list_entries += 1u;
    }
    return list_entries;
}

void cli_toolchains_run_path_with(const CliToolchainsCountPathCfg *args)
{
    unsigned int count = args->count;
    unsigned int path_count = 0u;
    char (*const path_folders)[CLI_PATH_MAX_LEN] = cli_toolchains_path_allocated(&path_count, g_cli_toolchains_owner);
    CliTreeEnvironment environment;
    const unsigned int bins =
        EMBED_CALL(cli_toolchains_table.environment, CliToolchainsCfg, .environment_out = &environment)
            ? environment.bins
            : 0u;
    CliChosenFolders counted = {NULL, 0u, 0u};
    EMBED_CALL(cli_toolchains_context.chosen_each, CliToolchainsContextCfg, .each_callback = cli_chosen_each,
               .context = &counted);
    // the folders ahead, the environment's, the tree's own tools', those the reader chose and the PATH's, in a cell
    // of their count
    const unsigned int max = count + bins + CLI_TREE_TOOLS + counted.count + path_count;
    char (*const folders)[CLI_PATH_MAX_LEN] =
        g_platform_guard->temporary_buf_alloc((unsigned long long)max * CLI_PATH_MAX_LEN, g_cli_toolchains_owner);
    if (folders == NULL)
    {
        g_platform_guard->persistent_buf_release(path_folders, g_cli_toolchains_owner);
        EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "PATH",
                   .value_out = args->path, .capacity = args->size);
        return;
    }
    unsigned int list_entries = EMBED_CALL(cli_folders_append, ToolchainsPathCtx, .folders = folders,
                                           .list_entries = 0u, .capacity = max, .from = args->ahead, .count = count);
    list_entries =
        EMBED_CALL(cli_folders_append, ToolchainsPathCtx, .folders = folders, .list_entries = list_entries,
                   .capacity = max, .from = (const char (*)[CLI_PATH_MAX_LEN])environment.bin, .count = bins);
    list_entries += EMBED_CALL(cli_toolchains_count.tree_tools, CliToolchainsCountCfg,
                               .folders = folders + list_entries, .capacity = max - list_entries);
    CliChosenFolders chosen = {folders, list_entries, max};
    EMBED_CALL(cli_toolchains_context.chosen_each, CliToolchainsContextCfg, .each_callback = cli_chosen_each,
               .context = &chosen);
    list_entries =
        EMBED_CALL(cli_folders_append, ToolchainsPathCtx, .folders = folders, .list_entries = chosen.count,
                   .capacity = max, .from = (const char (*)[CLI_PATH_MAX_LEN])path_folders, .count = path_count);
    g_platform_guard->persistent_buf_release(path_folders, g_cli_toolchains_owner);
    // each folder once by its key, in order
    VerbaLinea line = {args->path, args->size, 0ULL};
    unsigned int folder_count = 0u;
    for (unsigned int at = 0u; at < list_entries; at += 1u)
    {
        char key[CLI_PATH_MAX_LEN];
        EMBED_CALL(cli_toolchains_dir_key.key_get, CliToolchainsDirKeyCfg, .dir = folders[at], .key = key);
        int seen = folders[at][0] == '\0';
        unsigned int before = 0u;
        while (!seen && (before < at))
        {
            char path_buf[CLI_PATH_MAX_LEN];
            EMBED_CALL(cli_toolchains_dir_key.key_get, CliToolchainsDirKeyCfg, .dir = folders[before], .key = path_buf);
            seen = cellul.eq(&(CatenaFinitaCfg){.src = path_buf, .other = key, .cap = CLI_POOL_BYTES});
            before += 1u;
        }
        if (!seen)
        {
            if (folder_count != 0u)
            {
                mmgr_line_ch(&line, CLI_SEPARATOR);
            }
            mmgr_line_put(&line, folders[at]);
            folder_count += 1u;
        }
    }
    g_platform_guard->persistent_buf_release(folders, g_cli_toolchains_owner);
    if (mmgr_line_finish(&line) == 0ULL)
    {
        EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "PATH",
                   .value_out = args->path, .capacity = args->size);
    }
}

void cli_toolchains_run_path(const CliToolchainsCountPathCfg *args)
{
    EMBED_CALL(cli_toolchains_count_path.run_path_with, CliToolchainsCountPathCfg, .ahead = NULL, .count = 0u,
               .path = args->path, .size = args->size);
}

// The folders of the PATH that every step runs with, and of the PATH that a program gets on its own. Each list is in a
// movable cell that the process holds, with its bytes beside it, and grows as the folders outgrow it
static const CarcerMovableEntry *s_run_cell;
static unsigned long long s_run_bytes;
static const CarcerMovableEntry *s_system_cell;
static unsigned long long s_system_bytes;

// the cell `cell` of `bytes` grown to `needed` bytes where it is less: the cell after, NULL where the cells cannot
// meet it
EMBED_INLINE const CarcerMovableEntry *cli_cell_grown(const ToolchainsPathCtx *args)
{
    if (args->needed <= *args->bytes)
    {
        return args->cell;
    }
    if (args->cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(args->cell, g_cli_toolchains_owner);
    }
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(args->needed, g_cli_toolchains_owner);
    *args->bytes = (cell != NULL) ? args->needed : 0ULL;
    return cell;
}

// the folders of the PATH `text` written into the cell, each at its place, terminated, the separators found a word
// at a time: how many
EMBED_INLINE unsigned int cli_cell_split(const ToolchainsPathCtx *args)
{
    const char separators[2] = {CLI_SEPARATOR, '\0'};
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = CLI_PATH_TEXT});
    unsigned int count = 0u;
    unsigned long long from = 0ULL;
    while (from <= length)
    {
        const unsigned long long at = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                 .text = args->text, .at = from, .size = length, .set = separators);
        char folder[CLI_PATH_MAX_LEN];
        VerbaLinea line = {folder, sizeof(folder), 0ULL};
        mmgr_line_put_n(&line, args->text + from, at - from);
        if ((at > from) && (mmgr_line_finish(&line) != 0ULL))
        {
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = args->cell,
                                    .offset = (embed_word)count * CLI_PATH_MAX_LEN,
                                    .src = folder,
                                    .bytes = line.at + 1ULL});
            count += 1u;
        }
        from = at + 1ULL;
    }
    return count;
}

CliToolchainsFolders cli_toolchains_run_folders(void)
{
    CliToolchainsFolders folders = {NULL, 0u};
    // the PATH's text in a cell of the temporary tier for the call, and its folders into the process's cell. That is
    // one slot for each separator and one more
    char *const text = g_platform_guard->temporary_buf_alloc(CLI_PATH_TEXT, g_cli_toolchains_owner);
    if (text == NULL)
    {
        return folders;
    }
    EMBED_CALL(cli_toolchains_count_path.run_path, CliToolchainsCountPathCfg, .path = text, .size = CLI_PATH_TEXT);
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_PATH_TEXT});
    const unsigned long long needed = (1ULL + EMBED_CALL(cli_text_size_byte.count, CliTextSizeByteCfg, .text = text,
                                                         .size = length, .byte = CLI_SEPARATOR)) *
                                      CLI_PATH_MAX_LEN;
    s_run_cell =
        EMBED_CALL(cli_cell_grown, ToolchainsPathCtx, .cell = s_run_cell, .bytes = &s_run_bytes, .needed = needed);
    folders.cell = s_run_cell;
    folders.count =
        (s_run_cell != NULL) ? EMBED_CALL(cli_cell_split, ToolchainsPathCtx, .text = text, .cell = s_run_cell) : 0u;
    g_platform_guard->persistent_buf_release(text, g_cli_toolchains_owner);
    return folders;
}

CliToolchainsFolders cli_toolchains_system_folders(void)
{
    CliToolchainsFolders folders = {NULL, 0u};
    // the system's folders, read at their bound into a cell of the temporary tier for the call. The code then writes
    // them into the process's cell at their count
    char (*const scratch)[CLI_PATH_MAX_LEN] = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)CLI_PATH_FOLDERS * CLI_PATH_MAX_LEN, g_cli_toolchains_owner);
    if (scratch == NULL)
    {
        return folders;
    }
    const unsigned int count = EMBED_CALL(cli_toolchains_count.system_path, CliToolchainsCountCfg, .folders = scratch,
                                          .capacity = CLI_PATH_FOLDERS);
    s_system_cell = EMBED_CALL(cli_cell_grown, ToolchainsPathCtx, .cell = s_system_cell, .bytes = &s_system_bytes,
                               .needed = (unsigned long long)count * CLI_PATH_MAX_LEN);
    for (unsigned int at = 0u; (s_system_cell != NULL) && (at < count); at += 1u)
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = s_system_cell,
            .offset = (embed_word)at * CLI_PATH_MAX_LEN,
            .src = scratch[at],
            .bytes = cellul.len(&(CatenaFinitaCfg){.src = scratch[at], .cap = CLI_PATH_MAX_LEN}) + 1ULL});
    }
    folders.cell = s_system_cell;
    folders.count = (s_system_cell != NULL) ? count : 0u;
    g_platform_guard->persistent_buf_release(scratch, g_cli_toolchains_owner);
    return folders;
}

unsigned int cli_toolchains_folders_for(const CliToolchainsJsonCountCfg *args)
{
    const CliJson *json = args->json;
    const unsigned int patterns =
        EMBED_CALL(cli_toolchains_json_map.for_system, CliToolchainsJsonMapCfg, .json = json, .map = args->by_system);
    for (unsigned int item = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                        .node = patterns, .type = CFG_JSON_ARRAY)
                                 ? json->node[patterns].first
                                 : CLI_JSON_NONE;
         item != CLI_JSON_NONE; item = json->node[item].next)
    {
        const char *const pattern = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                               .json_read = json, .node = item, .length_pointer = NULL);
        if (pattern != NULL)
        {
            (void)EMBED_CALL(cli_toolchains_count.folders_get, CliToolchainsCountCfg, .pattern = pattern,
                             .paths = args->paths);
        }
    }
    return args->paths->count;
}

int cli_toolchains_join(const CliToolchainsFolderCfg *args)
{
    char key[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_toolchains_dir_key.key_get, CliToolchainsDirKeyCfg, .dir = args->folder_read, .key = key);
    const char separators[2] = {CLI_SEPARATOR, '\0'};
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->path_read, .cap = CLI_POOL_BYTES});
    for (unsigned long long from = 0ULL; from <= size;)
    {
        // each folder, to the next separator or to the PATH's end
        const unsigned long long begin = from;
        const unsigned long long at = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                 .text = args->path_read, .at = begin, .size = size, .set = separators);
        from = at + 1ULL;
        char dir[CLI_PATH_MAX_LEN];
        char path_buf[CLI_PATH_MAX_LEN];
        VerbaLinea line = {dir, sizeof(dir), 0ULL};
        mmgr_line_put_n(&line, args->path_read + begin, at - begin);
        if ((at > begin) && (mmgr_line_finish(&line) != 0ULL))
        {
            EMBED_CALL(cli_toolchains_dir_key.key_get, CliToolchainsDirKeyCfg, .dir = dir, .key = path_buf);
            if (cellul.eq(&(CatenaFinitaCfg){.src = path_buf, .other = key, .cap = CLI_POOL_BYTES}))
            {
                return 0;
            }
        }
    }
    // the PATH without the separators at its end
    const unsigned long long length = EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg,
                                                 .text = args->path_read, .at = size, .set = separators);
    VerbaLinea line = {args->out_capacity, args->size, 0ULL};
    mmgr_line_put_n(&line, args->path_read, length);
    if (length != 0ULL)
    {
        mmgr_line_ch(&line, CLI_SEPARATOR);
    }
    mmgr_line_put(&line, args->folder_read);
    return mmgr_line_finish(&line) != 0ULL;
}
