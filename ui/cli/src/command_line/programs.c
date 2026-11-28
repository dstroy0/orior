// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// programs.c: the processes that a run starts, through the platform's programs. Each call here gives its arguments to
// one platform call (platform.h), and so no call of this file holds a system's code. The folders of the PATH split
// and join at the system's list separator.
//
// In the remote mode each start goes to the far host instead, and so does each call on a program that runs there
// (remote_programs.h)
#include "cli_internal.h"
#include "../remote/remote_programs.h"

// the start that the arguments of a call ask for, with its input piped where `input_piped`, at `priority`
static PlatformStart cli_start_of(const CliWordsErrMsgCtx *args, unsigned int priority, int input_piped)
{
    const PlatformStart start = {.words = args->words,
                                 .folder = args->folder,
                                 .settings = args->settings,
                                 .setting_count = args->count,
                                 .priority = priority,
                                 .detached = args->detached,
                                 .input_piped = input_piped,
                                 .inherited_handle = args->inherited_handle,
                                 .err_msg = args->err_msg,
                                 .confined = args->confined,
                                 .box = args->box};
    return start;
}

// The path `path` cut to its folder, up to its last separator. A bare name has no folder, and it becomes empty
static void cli_folder_cut(char *path)
{
    const char *const slash = cellul.chr_last(&(CatenaFinitaCfg){.src = path, .cap = CLI_PATH_MAX_LEN, .byte = '/'});
    const char *const backslash =
        cellul.chr_last(&(CatenaFinitaCfg){.src = path, .cap = CLI_PATH_MAX_LEN, .byte = '\\'});
    const size_t after_slash = (slash != NULL) ? (size_t)(slash - path) : 0u;
    const size_t after_backslash = (backslash != NULL) ? (size_t)(backslash - path) : 0u;
    path[(after_slash > after_backslash) ? after_slash : after_backslash] = '\0';
}

int cli_box_made(const char *root, const char *program, const char *name, const PlatformBox *more, CliBox *box_out,
                 VerbaLinea *err_msg)
{
    const PlatformBox none = {0};
    const PlatformBox *const added = (more != NULL) ? more : &none;
    if ((added->read_count > CLI_BOX_MORE) || (added->write_count > CLI_BOX_MORE) || (added->run_count > CLI_BOX_MORE))
    {
        mmgr_line_put(err_msg, "the box of a plugin's process names more folders than it holds");
        return 0;
    }
    char home[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = home))
    {
        mmgr_line_put(err_msg, "orior has no folder of its own for the cache of a plugin's process");
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = box_out->tree, .src = root, .cap = CLI_PATH_MAX_LEN});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = box_out->program, .src = program, .cap = CLI_PATH_MAX_LEN});
    cli_folder_cut(box_out->program);
    // The real file of a program with a folder, where its path is a link, as npm's links to a package are. The box
    // reads and runs its folder too
    const int linked = (box_out->program[0] != '\0') &&
                       EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = program,
                                  .full = box_out->real, .capacity = CLI_PATH_MAX_LEN);
    box_out->real[0] = linked ? box_out->real[0] : '\0';
    cli_folder_cut(box_out->real);
    VerbaLinea built = {box_out->built, sizeof(box_out->built), 0ULL};
    mmgr_line_put(&built, root);
    mmgr_line_put(&built, "/build");
    VerbaLinea cache = {box_out->cache, sizeof(box_out->cache), 0ULL};
    mmgr_line_put(&cache, home);
    mmgr_line_put(&cache, "/plugin_cache");
    const int cached = mmgr_line_finish(&cache) != 0ULL;
    if (cached)
    {
        EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = box_out->cache);
    }
    cache.at -= cached ? 1ULL : 0ULL;
    mmgr_line_ch(&cache, '/');
    mmgr_line_put(&cache, name);
    if ((mmgr_line_finish(&built) == 0ULL) || !cached || (mmgr_line_finish(&cache) == 0ULL))
    {
        mmgr_line_put(err_msg, "the box of a plugin's process names a path past its bound");
        return 0;
    }
    // The kernel grants a folder only where it is there, and so the call makes both folders that the box writes
    EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = box_out->built);
    EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = box_out->cache);
    // The box reads the tree, and it reads and runs the program's folder and its real file's folder, where each is
    // there. The folders of `more` come after these
    const char *const folders[2] = {box_out->program, box_out->real};
    unsigned int programs = 0u;
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        box_out->runs[programs] = folders[at];
        programs += (folders[at][0] != '\0') ? 1u : 0u;
    }
    box_out->reads[0] = box_out->tree;
    memor.cpy(&(MemoriaCfg){.dst = &box_out->reads[1], .src = box_out->runs, .bytes = programs * sizeof(box_out->runs[0])});
    box_out->writes[0] = box_out->built;
    box_out->writes[1] = box_out->cache;
    memor.cpy(&(MemoriaCfg){.dst = &box_out->reads[1u + programs],
                            .src = added->reads,
                            .bytes = added->read_count * sizeof(added->reads[0])});
    memor.cpy(&(MemoriaCfg){
        .dst = &box_out->writes[2], .src = added->writes, .bytes = added->write_count * sizeof(added->writes[0])});
    memor.cpy(&(MemoriaCfg){
        .dst = &box_out->runs[programs], .src = added->runs, .bytes = added->run_count * sizeof(added->runs[0])});
    box_out->box = (PlatformBox){.reads = box_out->reads,
                                 .read_count = 1u + programs + added->read_count,
                                 .writes = box_out->writes,
                                 .write_count = 2u + added->write_count,
                                 .runs = box_out->runs,
                                 .run_count = programs + added->run_count};
    return 1;
}

// The start of `start` on this machine, or on the far host where the remote mode has a link: 1, or 0 with why given
static int cli_started(const PlatformStart *start, PlatformProgram *spawned)
{
    if (cli_remote_programs_on())
    {
        return EMBED_CALL(cli_remote_program_started, CliRemoteProgramsCfg, .start = start, .program = spawned,
                          .err_msg = start->err_msg);
    }
    return platform_program_started(start, spawned);
}

int cli_spawn(const CliWordsErrMsgCtx *args)
{
    const PlatformStart start = cli_start_of(args, PLATFORM_PRIORITY_WORK, 0);
    return cli_started(&start, args->spawned);
}

int cli_spawn_as(const CliWordsErrMsgCtx *args)
{
    const PlatformStart start = cli_start_of(args, args->priority, 0);
    return cli_started(&start, args->spawned);
}

int cli_spawn_feed(const CliWordsErrMsgCtx *args)
{
    const PlatformStart start = cli_start_of(args, PLATFORM_PRIORITY_WORK, 1);
    return cli_started(&start, args->spawned);
}

int cli_spawn_piped_as(const CliWordsErrMsgCtx *args)
{
    const PlatformStart start = cli_start_of(args, args->priority, 1);
    return cli_started(&start, args->spawned);
}

int cli_spawn_write(const CliPipeHandleCtx *args)
{
    return platform_program_written(args->pipe_handle, args->bytes, args->size);
}

int cli_spawn_terminal(const CliWordsErrMsgSpawnedCtx *args)
{
    const PlatformStart start = {.words = args->words,
                                 .folder = args->folder,
                                 .settings = args->settings,
                                 .setting_count = args->count,
                                 .err_msg = args->err_msg};
    if (cli_remote_programs_on())
    {
        return EMBED_CALL(cli_remote_program_started, CliRemoteProgramsCfg, .start = &start, .terminal = 1,
                          .cols = args->cols, .rows = args->rows, .program = args->spawned, .err_msg = args->err_msg);
    }
    return platform_program_terminal(&start, args->cols, args->rows, args->spawned);
}

int cli_spawn_terminal_resize(const CliColsCtx *args)
{
    if (cli_remote_program_is(args->spawned_read))
    {
        return EMBED_CALL(cli_remote_program_sized, CliRemoteProgramsCfg, .program_read = args->spawned_read,
                          .cols = args->cols, .rows = args->rows);
    }
    return platform_program_terminal_sized(args->spawned_read, args->cols, args->rows);
}

void cli_spawn_terminal_hung_up(const CliColsCtx *args)
{
    if (cli_remote_program_is(args->spawned_read))
    {
        EMBED_CALL(cli_remote_program_signalled, CliRemoteProgramsCfg, .program_read = args->spawned_read,
                   .signal = CLI_REMOTE_HANG_UP);
        return;
    }
    platform_program_terminal_hung_up(args->spawned_read);
}

void cli_spawn_terminal_close(const CliSpawnedCtx *args)
{
    if (cli_remote_program_is(args->spawned))
    {
        EMBED_CALL(cli_remote_program_closed, CliRemoteProgramsCfg, .program = args->spawned);
        return;
    }
    platform_program_terminal_closed(args->spawned);
}

int cli_spawn_share(const CliWordsErrMsgSettingsCtx *args)
{
    if (cli_remote_programs_on())
    {
        mmgr_line_put(args->err_msg, "a program that shares this console runs on this machine alone");
        return 0;
    }
    const PlatformStart start = {
        .words = args->words, .settings = args->settings, .setting_count = args->count, .err_msg = args->err_msg};
    return platform_program_shared(&start, args->code);
}

void cli_spawn_input_close(const CliSpawnedCtx *args)
{
    if (cli_remote_program_is(args->spawned))
    {
        EMBED_CALL(cli_remote_program_input_closed, CliRemoteProgramsCfg, .program = args->spawned);
        return;
    }
    platform_program_input_closed(args->spawned);
}

unsigned long long cli_spawn_read(const CliCapacityPipeHandleCtx *args)
{
    return platform_program_read(args->pipe_handle, args->piece, args->capacity);
}

unsigned long long cli_spawn_waiting(const CliCapacityPipeHandleCtx *args)
{
    return platform_program_waiting(args->pipe_handle);
}

long long cli_spawn_wait(const CliSpawnedCtx *args)
{
    if (cli_remote_program_is(args->spawned))
    {
        return EMBED_CALL(cli_remote_program_waited, CliRemoteProgramsCfg, .program_read = args->spawned);
    }
    return platform_program_waited(args->spawned);
}

int cli_spawn_poll(const CliSpawnedCtx *args)
{
    if (cli_remote_program_is(args->spawned))
    {
        return EMBED_CALL(cli_remote_program_polled, CliRemoteProgramsCfg, .program_read = args->spawned,
                          .code = args->code);
    }
    return platform_program_polled(args->spawned, args->code);
}

void cli_spawn_group_end(const CliGroupCtx *args)
{
    platform_program_group_ended(args->group);
}

void cli_spawn_close(const CliSpawnedCtx *args)
{
    if (cli_remote_program_is(args->spawned))
    {
        EMBED_CALL(cli_remote_program_closed, CliRemoteProgramsCfg, .program = args->spawned);
        return;
    }
    platform_program_closed(args->spawned);
}

void cli_spawn_tree_end(const CliIdCtx *args)
{
    if ((args->id_u64 & CLI_REMOTE_PROGRAM_MARK) != 0ULL)
    {
        const PlatformProgram remote = {.id = args->id_u64};
        EMBED_CALL(cli_remote_program_signalled, CliRemoteProgramsCfg, .program_read = &remote,
                   .signal = CLI_REMOTE_TREE_STOP);
        return;
    }
    platform_program_tree_ended(args->id_u64);
}

// the signal `signal` sent to the remote program `program`, where it is one: 1, else 0
static int cli_remote_signalled(const PlatformProgram *program, unsigned int signal)
{
    if (!cli_remote_program_is(program))
    {
        return 0;
    }
    EMBED_CALL(cli_remote_program_signalled, CliRemoteProgramsCfg, .program_read = program, .signal = signal);
    return 1;
}

void cli_spawn_kill(const CliColsCtx *args)
{
    if (!cli_remote_signalled(args->spawned_read, CLI_REMOTE_KILL))
    {
        platform_program_killed(args->spawned_read);
    }
}

int cli_spawn_interrupt(const CliColsCtx *args)
{
    return cli_remote_signalled(args->spawned_read, CLI_REMOTE_INTERRUPT) ||
           platform_program_interrupted(args->spawned_read);
}

void cli_spawn_group_kill(const CliColsCtx *args)
{
    if (!cli_remote_signalled(args->spawned_read, CLI_REMOTE_GROUP_KILL))
    {
        platform_program_group_killed(args->spawned_read);
    }
}

// the processes started outside the container, at max a static count of them
#define CLI_OUTSIDE_MAX 1024u
static unsigned int s_outside[CLI_OUTSIDE_MAX];
static unsigned int s_outsides;

int cli_started_outside(const CliWordsIdCtx *args)
{
    // None of the starter's standard handles goes to the process, and so no reader of the starter's output waits on a
    // process that outlives it
    char why[CLI_PATH_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    // a program that outlives this process runs on this machine alone, and the remote mode starts none here
    if (cli_remote_programs_on())
    {
        return 0;
    }
    const PlatformStart start = {
        .words = args->words, .output = PLATFORM_OUTPUT_NONE, .windowless = 1, .outlives = 1, .err_msg = &err_msg};
    PlatformProgram started;
    if (!platform_program_started(&start, &started))
    {
        return 0;
    }
    // a process id that the system gives fits the 32 bits of an unsigned int
    *args->id = (unsigned int)started.id;
    if (s_outsides < CLI_OUTSIDE_MAX)
    {
        s_outside[s_outsides] = *args->id;
        s_outsides += 1u;
    }
    platform_program_closed(&started);
    return 1;
}

unsigned int cli_started_outside_listed(const unsigned int **ids)
{
    *ids = s_outside;
    return s_outsides;
}

unsigned int cli_path_folders(const CliCapacityFoldersCtx *args)
{
    // the PATH read into a cell of this call's own, and so two threads that read it share nothing
    char *const path = g_platform_guard->temporary_buf_alloc(QUERY_ENVIRONMENT_MAX_LEN, g_cli_platform_owner);
    if (path == NULL)
    {
        return 0u;
    }
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "PATH", .value_out = path,
                    .capacity = QUERY_ENVIRONMENT_MAX_LEN))
    {
        g_platform_guard->persistent_buf_release(path, g_cli_platform_owner);
        return 0u;
    }
    const char separators[2] = {g_platform_list_separator, '\0'};
    unsigned int count = 0u;
    const char *from = path;
    for (;;)
    {
        // the bytes of the cell after `from`, which is inside the cell
        const size_t left = QUERY_ENVIRONMENT_MAX_LEN - (size_t)(from - path);
        const size_t length =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = from, .cap = left, .other = separators);
        if ((length != 0u) && (count < args->capacity_u32))
        {
            VerbaLinea line = mmgr_line_over(args->folders[count], CLI_PATH_MAX_LEN);
            mmgr_line_put_n(&line, from, length);
            count += (mmgr_line_finish(&line) != 0u) ? 1u : 0u;
        }
        if (from[length] == '\0')
        {
            break;
        }
        from += length + 1u;
    }
    g_platform_guard->persistent_buf_release(path, g_cli_platform_owner);
    return count;
}

void cli_path_join(const CliPathCountSizeCtx *args)
{
    const char separators[2] = {g_platform_list_separator, '\0'};
    VerbaLinea line = mmgr_line_over(args->path_out, args->size);
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        mmgr_line_put(&line, (at != 0u) ? separators : "");
        mmgr_line_put(&line, args->folders_callback[at]);
    }
    (void)mmgr_line_finish(&line);
}
