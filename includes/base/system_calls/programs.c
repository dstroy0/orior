// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// programs.c: the processes that a run starts, through the platform's programs. Each call here gives its arguments
// to one platform call (platform.h), and so no call of this file holds a system's code. The folders of the PATH split
// and join at the system's list separator
#include "../../develop/container/container.h"
#include "../../program/command_line/command_line_base.h"
#include "../../text/messages/messages.h"
#include "../job_ring/job_ring.h"

// the start that the arguments of a call ask for, with its input piped where `input_piped`, at `priority`
static PlatformStart start_of(const WordsErrMsgCtx *args, unsigned int priority, int input_piped)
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
static void folder_cut(char *path)
{
    const char *const slash = cellul.chr_last(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN, .byte = '/'});
    const char *const backslash = cellul.chr_last(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN, .byte = '\\'});
    const embed_word after_slash = (slash != EMBED_NULL) ? (embed_word)(slash - path) : 0u;
    const embed_word after_backslash = (backslash != EMBED_NULL) ? (embed_word)(backslash - path) : 0u;
    path[(after_slash > after_backslash) ? after_slash : after_backslash] = '\0';
}

int box_made(const char *root, const char *program, const char *name, const PlatformBox *more, SystemCallsBox *box_out,
             VerbaLinea *err_msg)
{
    const PlatformBox none = {0};
    const PlatformBox *const added = (more != EMBED_NULL) ? more : &none;
    if ((added->read_count > BOX_MORE) || (added->write_count > BOX_MORE) || (added->run_count > BOX_MORE))
    {
        mmgr_line_put(err_msg, command_line_message("programs.plugin-process-sandbox-more"));
        return 0;
    }
    char home[PATH_MAX_LEN];
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = home))
    {
        mmgr_line_put(err_msg, command_line_message("programs.cannot-find-orior-folder"));
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = box_out->tree, .src = root, .cap = PATH_MAX_LEN});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = box_out->program, .src = program, .cap = PATH_MAX_LEN});
    folder_cut(box_out->program);
    // The real file of a program with a folder, where its path is a link, as npm's links to a package are. The box
    // reads and runs its folder too
    const int linked =
        (box_out->program[0] != '\0') && EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx,
                                                    .path = program, .full = box_out->real, .capacity = PATH_MAX_LEN);
    box_out->real[0] = linked ? box_out->real[0] : '\0';
    folder_cut(box_out->real);
    VerbaLinea built = {box_out->built, EMBED_SIZEOF(box_out->built), 0ULL};
    mmgr_line_put(&built, root);
    mmgr_line_put(&built, "/build");
    VerbaLinea cache = {box_out->cache, EMBED_SIZEOF(box_out->cache), 0ULL};
    mmgr_line_put(&cache, home);
    mmgr_line_put(&cache, "/plugin_cache");
    const int cached = mmgr_line_finish(&cache) != 0ULL;
    if (cached)
    {
        EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = box_out->cache);
    }
    // The finish ended the text in place and left `at` where it was. The next part goes over the end
    mmgr_line_ch(&cache, '/');
    mmgr_line_put(&cache, name);
    if ((mmgr_line_finish(&built) == 0ULL) || !cached || (mmgr_line_finish(&cache) == 0ULL))
    {
        mmgr_line_put(err_msg, command_line_message("programs.path-plugin-process-sandbox"));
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
    memor.cpy(&(MemoriaCfg){
        .dst = &box_out->reads[1], .src = box_out->runs, .bytes = programs * EMBED_SIZEOF(box_out->runs[0])});
    box_out->writes[0] = box_out->built;
    box_out->writes[1] = box_out->cache;
    memor.cpy(&(MemoriaCfg){.dst = &box_out->reads[1u + programs],
                            .src = added->reads,
                            .bytes = added->read_count * EMBED_SIZEOF(added->reads[0])});
    memor.cpy(&(MemoriaCfg){.dst = &box_out->writes[2],
                            .src = added->writes,
                            .bytes = added->write_count * EMBED_SIZEOF(added->writes[0])});
    memor.cpy(&(MemoriaCfg){
        .dst = &box_out->runs[programs], .src = added->runs, .bytes = added->run_count * EMBED_SIZEOF(added->runs[0])});
    box_out->box = (PlatformBox){.reads = box_out->reads,
                                 .read_count = 1u + programs + added->read_count,
                                 .writes = box_out->writes,
                                 .write_count = 2u + added->write_count,
                                 .runs = box_out->runs,
                                 .run_count = programs + added->run_count};
    return 1;
}

int command_line_spawn(const WordsErrMsgCtx *args)
{
    const PlatformStart start = start_of(args, PLATFORM_PRIORITY_WORK, 0);
    return platform_program_started(&start, args->spawned);
}

int command_line_spawn_as(const WordsErrMsgCtx *args)
{
    const PlatformStart start = start_of(args, args->priority, 0);
    return platform_program_started(&start, args->spawned);
}

int command_line_spawn_feed(const WordsErrMsgCtx *args)
{
    const PlatformStart start = start_of(args, PLATFORM_PRIORITY_WORK, 1);
    return platform_program_started(&start, args->spawned);
}

int command_line_spawn_piped_as(const WordsErrMsgCtx *args)
{
    const PlatformStart start = start_of(args, args->priority, 1);
    return platform_program_started(&start, args->spawned);
}

int command_line_spawn_write(const PipeHandleCtx *args)
{
    return platform_program_written(args->pipe_handle, args->bytes, args->size);
}

int command_line_spawn_terminal(const WordsErrMsgSpawnedCtx *args)
{
    const PlatformStart start = {.words = args->words,
                                 .folder = args->folder,
                                 .settings = args->settings,
                                 .setting_count = args->count,
                                 .err_msg = args->err_msg};
    return platform_program_terminal(&start, args->cols, args->rows, args->spawned);
}

int system_calls_spawn_terminal_resize(const ColsCtx *args)
{
    return platform_program_terminal_sized(args->spawned_read, args->cols, args->rows);
}

void system_calls_spawn_terminal_hung_up(const ColsCtx *args)
{
    platform_program_terminal_hung_up(args->spawned_read);
}

void command_line_spawn_terminal_close(const SpawnedCtx *args)
{
    platform_program_terminal_closed(args->spawned);
}

int command_line_spawn_share(const WordsErrMsgSettingsCtx *args)
{
    const PlatformStart start = {
        .words = args->words, .settings = args->settings, .setting_count = args->count, .err_msg = args->err_msg};
    return platform_program_shared(&start, args->code);
}

void command_line_spawn_input_close(const SpawnedCtx *args)
{
    platform_program_input_closed(args->spawned);
}

unsigned long long command_line_spawn_read(const CapacityPipeHandleCtx *args)
{
    return platform_program_read(args->pipe_handle, args->piece, args->capacity);
}

unsigned long long command_line_spawn_waiting(const CapacityPipeHandleCtx *args)
{
    return platform_program_waiting(args->pipe_handle);
}

long long command_line_spawn_wait(const SpawnedCtx *args)
{
    return platform_program_waited(args->spawned);
}

int command_line_spawn_poll(const SpawnedCtx *args)
{
    return platform_program_polled(args->spawned, args->code);
}

void command_line_spawn_group_end(const GroupCtx *args)
{
    platform_program_group_ended(args->group);
}

void command_line_spawn_close(const SpawnedCtx *args)
{
    platform_program_closed(args->spawned);
}

void system_calls_spawn_tree_end(const IdCtx *args)
{
    platform_program_tree_ended(args->id_u64);
}

void system_calls_spawn_kill(const ColsCtx *args)
{
    platform_program_killed(args->spawned_read);
}

int system_calls_spawn_interrupt(const ColsCtx *args)
{
    return platform_program_interrupted(args->spawned_read);
}

void system_calls_spawn_group_kill(const ColsCtx *args)
{
    platform_program_group_killed(args->spawned_read);
}

// the processes started outside the container, at max a static count of them
#define OUTSIDE_MAX 1024u
static unsigned int s_outside[OUTSIDE_MAX];
static unsigned int s_outsides;

// The jobs of the processes started outside the container, on a claim and job ring of their own. Only a job reads and
// writes them
static JobRing s_outside_jobs = JOB_RING_INIT(s_outside_jobs);

// the process `id` put last among those started outside, where the list has room
static void programs_outside_put_job(void *context)
{
    const unsigned int *const id = context;
    if (s_outsides < OUTSIDE_MAX)
    {
        s_outside[s_outsides] = *id;
        s_outsides += 1u;
    }
}

int system_calls_started_outside(const WordsIdCtx *args)
{
    // None of the starter's standard handles goes to the process, and so no reader of the starter's output waits on a
    // process that outlives it
    char why[PATH_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, EMBED_SIZEOF(why));
    const PlatformStart start = {.words = args->words,
                                 .settings = args->settings,
                                 .setting_count = args->count,
                                 .output = PLATFORM_OUTPUT_NONE,
                                 .windowless = 1,
                                 .outlives = 1,
                                 .err_msg = &err_msg};
    PlatformProgram started;
    if (!platform_program_started(&start, &started))
    {
        return 0;
    }
    // a process id that the system gives fits the 32 bits of an unsigned int
    *args->id = (unsigned int)started.id;
    job_ring_run(&s_outside_jobs, programs_outside_put_job, args->id);
    platform_program_closed(&started);
    return 1;
}

static int started_outside_under_run(const ContainerRootIdCfg *args)
{
    int outside = 0;
    for (unsigned int each = 0u; !outside && (each < s_outsides); each += 1u)
    {
        outside = EMBED_CALL(container_root_id.under, ContainerRootIdCfg, .root = s_outside[each], .id = args->id,
                             .parents = args->parents, .count = args->count);
    }
    return outside;
}

// One started_outside_under as a job: what the caller asks, and what the job gives back
typedef struct
{
    const ContainerRootIdCfg *args;
    int out;
} StartedOutsideUnderJob;

static void started_outside_under_job(void *context)
{
    StartedOutsideUnderJob *const job = context;
    job->out = started_outside_under_run(job->args);
}

int started_outside_under(const ContainerRootIdCfg *args)
{
    StartedOutsideUnderJob job = {args, 0};
    job_ring_run(&s_outside_jobs, started_outside_under_job, &job);
    return job.out;
}

unsigned int command_line_path_folders(const CapacityFoldersCtx *args)
{
    // the PATH read into a cell of this call's own, and so two threads that read it share nothing
    char *const path = g_platform_guard->temporary_buf_alloc(QUERY_ENVIRONMENT_MAX_LEN, g_platform_owner);
    if (path == EMBED_NULL)
    {
        return 0u;
    }
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "PATH", .value_out = path,
                    .capacity = QUERY_ENVIRONMENT_MAX_LEN))
    {
        g_platform_guard->buf_release(path, g_platform_owner);
        return 0u;
    }
    const char separators[2] = {platform_list_separator(), '\0'};
    unsigned int count = 0u;
    const char *from = path;
    for (;;)
    {
        // the bytes of the cell after `from`, which is inside the cell
        const embed_word left = QUERY_ENVIRONMENT_MAX_LEN - (embed_word)(from - path);
        const embed_word length =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = from, .cap = left, .other = separators);
        if ((length != 0u) && (count < args->capacity_u32))
        {
            VerbaLinea line = mmgr_line_over(args->folders[count], PATH_MAX_LEN);
            mmgr_line_put_n(&line, from, length);
            count += (mmgr_line_finish(&line) != 0u) ? 1u : 0u;
        }
        if (from[length] == '\0')
        {
            break;
        }
        from += length + 1u;
    }
    g_platform_guard->buf_release(path, g_platform_owner);
    return count;
}

void command_line_path_join(const PathCountSizeCtx *args)
{
    const char separators[2] = {platform_list_separator(), '\0'};
    VerbaLinea line = mmgr_line_over(args->path_out, args->size);
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        mmgr_line_put(&line, (at != 0u) ? separators : "");
        mmgr_line_put(&line, args->folders_callback[at]);
    }
    (void)mmgr_line_finish(&line);
}
