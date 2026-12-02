// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// profile.c: a profile run. The code starts the program under the shim, here or by `ssh` on another machine, and gives
// the shim on its input. It reports each line that the program writes as output or as the counts so far, and it reports
// the program's end
#include "profile.h"
#include "../command_line/callback_cfg.h"
#include "../command_line/job_ring.h"
#include "../servers/lsp.h"
#include "../text/json_tree.h"
#include "../text/text.h"
#include "../toolchains/toolchains.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"

// A profile: where it reports, its process, and whether a wait on it is still due. Also the count of its readers that
// still read, which each reader lowers once, and the code that the shim reported the program ended with
typedef struct
{
    CliJsonSink sink;
    PlatformProgram spawned;
    int running;
    embed_atomic_u32 going;
    int has_code;
    long long code;
    CliThread output_thread;
    CliThread error_thread;
} CliProfile;
typedef struct
{
    CliProfile *profile;
    const char *line;
    unsigned long long size;
} CliProfileLineSizeCfg;
// the profiles open at once, the one that runs and the one before it that ends. Also the longest line read whole, and
// the bytes that a line's cell takes at first
#define CLI_PROFILES 2u
#define CLI_PROFILE_LINE (1u << 20u)
#define CLI_PROFILE_LINE_FIRST 4096ULL

// The start of the lines the shim writes its counts on
#define CLI_PROFILE_MARK "\x1eorior-profile "

// The profiles in their places, and whether a profile holds each place. Only a job of the places' ring reads and
// writes the marks
static CliProfile s_profiles[CLI_PROFILES];
static unsigned char s_taken[CLI_PROFILES];
static CliProfile *s_running;
static CliWake s_wake = CLI_WAKE_INIT;

// the jobs of the places, on a claim and job ring of their own
static CliJobRing s_place_jobs = CLI_JOB_RING_INIT(s_place_jobs);

// One take or one give of a place as a job: the place, CLI_PROFILES where the take finds none free
typedef struct
{
    unsigned int at;
} ProfilePlaceJob;

// the first free place marked as taken, and its index put in the job
static void profile_place_taken_job(void *context)
{
    ProfilePlaceJob *const job = context;
    const unsigned char *const free_place =
        memor.chr(&(MemoriaCfg){.src = s_taken, .val = 0, .bytes = sizeof(s_taken)});
    // the free mark lies in the table of the marks, at or past its start
    job->at = (free_place != NULL) ? (unsigned int)(free_place - s_taken) : CLI_PROFILES;
    if (job->at < CLI_PROFILES)
    {
        s_taken[job->at] = 1u;
    }
}

// the place of the job marked as free
static void profile_place_given_job(void *context)
{
    const ProfilePlaceJob *const job = context;
    s_taken[job->at] = 0u;
}

// the place of the profile `profile` given back
static void profile_place_given(CliProfile *profile)
{
    // the profile lies in the table of the places, at or past its start
    ProfilePlaceJob place = {(unsigned int)(profile - s_profiles)};
    cli_job_ring_run(&s_place_jobs, profile_place_given_job, &place);
}

typedef struct
{
    CliProfile *profile;
    const char *line;
    unsigned long long size;
    int error;
    unsigned long long pipe;
    void (*each_line)(const CliProfileLineSizeCfg *args);
    CliJsonSink sink;
    VerbaLinea *out;
    const char *text;
} ProfileCtx;

void cli_profile_stop(void)
{
    CliProfile *const profile = s_running;
    if ((profile != NULL) && profile->running)
    {
        EMBED_CALL(cli_cols_internal.spawn_kill, CliColsCtx, .spawned_read = &profile->spawned);
        (void)EMBED_CALL(cli_spawned_internal.spawn_wait, CliSpawnedCtx, .spawned = &profile->spawned);
        profile->running = 0;
    }
    s_running = NULL;
}

// a line that the program wrote, reported as output, or to its errors where `error`. It goes in a cell of the max that
// its quoting takes, each byte at max `\u` and four digits
EMBED_INLINE void profile_output_emit(const ProfileCtx *args)
{
    const unsigned long long capacity = (args->size * 6ULL) + 64ULL;
    char *const json_buf = g_platform_guard->temporary_buf_alloc(capacity, g_cli_profile_owner);
    if (json_buf == NULL)
    {
        return;
    }
    VerbaLinea out = {json_buf, capacity, 0ULL};
    mmgr_line_put(&out, "{\"type\":\"output\",\"text\":");
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &out,
               .text_bytes = (const unsigned char *)args->line, .length = args->size);
    mmgr_line_put(&out, args->error ? ",\"error\":true}" : ",\"error\":false}");
    if (mmgr_line_ok(&out))
    {
        EMBED_CALL(args->profile->sink.emit, CliEachJsonSizeCfg, .context = args->profile->sink.context,
                   .json = out.out, .size = out.at);
    }
    g_platform_guard->persistent_buf_release(json_buf, g_cli_profile_owner);
}

// a line of the program's output received. Where it starts with the mark, it is the counts so far. Where the counts
// report the end, the code records the code that the program ended with. The code reports any other line as output
static void profile_line(const CliProfileLineSizeCfg *args)
{
    CliProfile *profile = args->profile;
    const char *line = args->line;
    unsigned long long size = args->size;
    const unsigned long long mark = sizeof(CLI_PROFILE_MARK) - 1ULL;
    if ((size < mark) || (memor.cmp(&(MemoriaCfg){.src = line, .other = CLI_PROFILE_MARK, .bytes = mark}) != 0))
    {
        EMBED_CALL(profile_output_emit, ProfileCtx, .profile = profile, .line = line, .size = size, .error = 0);
        return;
    }
    const char *const json = line + mark;
    const unsigned long long length = size - mark;
    // the compacted counts are no longer than their written form
    const unsigned long long capacity = length + 64ULL;
    char *const json_buf = g_platform_guard->temporary_buf_alloc(capacity, g_cli_profile_owner);
    if (json_buf == NULL)
    {
        return;
    }
    VerbaLinea out = {json_buf, capacity, 0ULL};
    mmgr_line_put(&out, "{\"type\":\"counts\",\"counts\":");
    if (!EMBED_CALL(cli_json_tree_size.utf8_valid, CliJsonTreeSizeCfg, .bytes = json, .size = length) ||
        !EMBED_CALL(cli_json_tree_text.json_compact, CliJsonTreeTextCfg, .text = json, .size = length, .out = &out))
    {
        mmgr_line_put(&out, "null");
    }
    mmgr_line_ch(&out, '}');
    unsigned long long at = 0ULL;
    unsigned long long done_size = 0ULL;
    if (EMBED_CALL(cli_lsp_body.member, CliLspBodyCfg, .body = json, .size_value = length, .name = "done", .start = &at,
                   .length_pointer = &done_size) &&
        (done_size == 4ULL) && (memor.cmp(&(MemoriaCfg){.src = json + at, .other = "true", .bytes = 4u}) == 0) &&
        EMBED_CALL(cli_lsp_body.member, CliLspBodyCfg, .body = json, .size_value = length, .name = "code", .start = &at,
                   .length_pointer = &done_size))
    {
        long long code = 0LL;
        int whole = (done_size > 0ULL);
        const int negative = whole && (json[at] == '-');
        unsigned long long character = at + (negative ? 1ULL : 0ULL);
        while (whole && (character < at + done_size))
        {
            // Explicit cast reads the byte as its code point
            whole = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)json[character]}) &&
                    (code < 922337203685477580LL);
            code = (code * 10LL) + (long long)(json[character] - '0');
            character += 1ULL;
        }
        profile->has_code = whole;
        profile->code = negative ? -code : code;
    }
    if (mmgr_line_ok(&out))
    {
        EMBED_CALL(profile->sink.emit, CliEachJsonSizeCfg, .context = profile->sink.context, .json = out.out,
                   .size = out.at);
    }
    g_platform_guard->persistent_buf_release(json_buf, g_cli_profile_owner);
}

// The lines of a pipe, read until it ends, each in one cell of CLI_PROFILE_LINE. The code passes each on with its "\r"
// before "\n" taken off, and passes a longer line on in pieces of that length. 1 where the pipe ended, 0 where the
// pool closed first.
//
// No caller waits for the reader, and the read blocks while the program runs. Thus the reader reads each piece onto its
// own stack with no pass of the pool. It takes a pass for the work on the cells after each read, and holds none while
// it blocks. Where the pool closed, the process ends, and the reader touches no cell again
static int profile_lines(const ProfileCtx *args)
{
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return 0;
    }
    char *const line = g_platform_guard->temporary_buf_alloc(CLI_PROFILE_LINE, g_cli_profile_owner);
    platform_pool_pass_left(&pass);
    const unsigned long long capacity = (line != NULL) ? CLI_PROFILE_LINE : 0ULL;
    unsigned long long used = 0ULL;
    char piece[4096];
    for (;;)
    {
        const unsigned long long count =
            EMBED_CALL(cli_capacity_pipe_handle_internal.spawn_read, CliCapacityPipeHandleCtx,
                       .pipe_handle = args->pipe, .piece = piece, .capacity = sizeof(piece));
        if (count == 0ULL)
        {
            break;
        }
        if (!platform_pool_pass_entered(&pass))
        {
            return 0;
        }
        unsigned long long at = 0ULL;
        while ((capacity != 0ULL) && (at < count))
        {
            const unsigned long long stop =
                EMBED_CALL(cli_text_at.line_at, CliTextAtCfg, .text = piece, .at = at, .size = count).stop;
            const unsigned long long left = capacity - used;
            const unsigned long long fits = ((stop - at) < left) ? (stop - at) : left;
            memor.cpy(&(MemoriaCfg){.dst = line + used, .src = piece + at, .bytes = (embed_word)fits});
            used += fits;
            at += fits;
            if (at < stop)
            {
                // the code passes a line past the capacity on as far as it reaches, and the rest as a line after it
                EMBED_CALL(args->each_line, CliProfileLineSizeCfg, .profile = args->profile, .line = line,
                           .size = used);
                used = 0ULL;
            }
            else if (stop < count)
            {
                EMBED_CALL(args->each_line, CliProfileLineSizeCfg, .profile = args->profile, .line = line,
                           .size = ((used > 0ULL) && (line[used - 1ULL] == '\r')) ? used - 1ULL : used);
                used = 0ULL;
                at = stop + 1ULL;
            }
        }
        platform_pool_pass_left(&pass);
    }
    if (!platform_pool_pass_entered(&pass))
    {
        return 0;
    }
    if (used > 0ULL)
    {
        EMBED_CALL(args->each_line, CliProfileLineSizeCfg, .profile = args->profile, .line = line, .size = used);
    }
    g_platform_guard->persistent_buf_release(line, g_cli_profile_owner);
    platform_pool_pass_left(&pass);
    return 1;
}

// a line the program wrote to its errors reported as output
static void profile_error_line(const CliProfileLineSizeCfg *args)
{
    CliProfile *profile = args->profile;
    const char *line = args->line;
    unsigned long long size = args->size;
    EMBED_CALL(profile_output_emit, ProfileCtx, .profile = profile, .line = line, .size = size, .error = 1);
}

// A reader's end, reported to the profile. One fetch-sub lowers the count, and so the reader that takes it to 0 alone
// gives the place back. The wake of the waiters on it goes after either end
EMBED_INLINE void profile_reader_end(const ProfileCtx *args)
{
    if (EMBED_CALL(embed_atomic_u32_table.fetch_sub, EmbedAtomicU32FetchSubCfg, .word = &args->profile->going,
                   .value = 1u) == 1u)
    {
        EMBED_CALL(cli_spawned_internal.spawn_close, CliSpawnedCtx, .spawned = &args->profile->spawned);
        profile_place_given(args->profile);
    }
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_wake);
}

// what the program writes to its errors read until it ends. Where the pool closed first, the process ends
static void profile_errors_read(void *context)
{
    CliProfile *const profile = (CliProfile *)context;
    if (EMBED_CALL(profile_lines, ProfileCtx, .profile = profile, .pipe = profile->spawned.err,
                   .each_line = profile_error_line))
    {
        EMBED_CALL(profile_reader_end, ProfileCtx, .profile = profile);
    }
}

// what the program writes, read until it ends. Then the code waits for its errors, and waits on its process where
// nothing stopped it. Then it reports its end: the code it ended with, and that it ended, ended with another code, or
// stopped
static void profile_output_read(void *context)
{
    CliProfile *const profile = (CliProfile *)context;
    if (!EMBED_CALL(profile_lines, ProfileCtx, .profile = profile, .pipe = profile->spawned.out,
                    .each_line = profile_line))
    {
        return;
    }
    unsigned int wake_seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_wake);
    while (EMBED_ATOMIC_LOAD(&profile->going) > 1u)
    {
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_wake, .seen = wake_seen);
        wake_seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_wake);
    }
    long long status = 0LL;
    int has_status = 0;
    if (profile->running)
    {
        status = EMBED_CALL(cli_spawned_internal.spawn_wait, CliSpawnedCtx, .spawned = &profile->spawned);
        has_status = (status >= 0LL);
        profile->running = 0;
    }
    const int has_code = profile->has_code || has_status;
    const long long code = profile->has_code ? profile->code : status;
    char done[256];
    VerbaLinea out = {done, sizeof(done), 0ULL};
    mmgr_line_put(&out, "{\"type\":\"done\",\"code\":");
    if (has_code)
    {
        mmgr_line_decimal_signed(&out, code);
    }
    else
    {
        mmgr_line_put(&out, "null");
    }
    mmgr_line_put(&out, ",\"message\":\"");
    if (!has_code)
    {
        mmgr_line_put(&out, "The run stopped.");
    }
    else if (code == 0LL)
    {
        mmgr_line_put(&out, "The run ended.");
    }
    else
    {
        mmgr_line_put(&out, "The run ended with exit code ");
        mmgr_line_decimal_signed(&out, code);
        mmgr_line_ch(&out, '.');
    }
    mmgr_line_put(&out, "\"}");
    // the sink reports through the cells of its owner, and so the report takes a pass of the pool
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return;
    }
    EMBED_CALL(profile->sink.emit, CliEachJsonSizeCfg, .context = profile->sink.context, .json = out.out,
               .size = out.at);
    platform_pool_pass_left(&pass);
    EMBED_CALL(profile_reader_end, ProfileCtx, .profile = profile);
}

// a profile's place taken once one is free, made empty
EMBED_INLINE CliProfile *profile_alloc(const ProfileCtx *args)
{
    CliJsonSink sink = args->sink;
    CliProfile *profile = NULL;
    while (profile == NULL)
    {
        const unsigned int wake_seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_wake);
        ProfilePlaceJob place = {CLI_PROFILES};
        cli_job_ring_run(&s_place_jobs, profile_place_taken_job, &place);
        profile = (place.at < CLI_PROFILES) ? &s_profiles[place.at] : NULL;
        if (profile == NULL)
        {
            EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_wake, .seen = wake_seen);
        }
    }
    profile->sink = sink;
    profile->running = 0;
    EMBED_ATOMIC_STORE(&profile->going, 0u);
    profile->has_code = 0;
    profile->code = 0LL;
    memor.set(&(MemoriaCfg){.dst = &profile->spawned, .val = 0, .bytes = sizeof(profile->spawned)});
    return profile;
}

// a profile's place given back where its process did not start
EMBED_INLINE void profile_let_go(const ProfileCtx *args)
{
    profile_place_given(args->profile);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_wake);
}

// a text written as one word of a shell, in single quotes, each quote of it closed, escaped and opened again
EMBED_INLINE void profile_quote(const ProfileCtx *args)
{
    VerbaLinea *out = args->out;
    const char *text = args->text;
    mmgr_line_ch(out, '\'');
    EMBED_CALL(cli_text_set_table.append_replace, CliTextSetCfg, .out = out, .text = text, .set = "'", .with = "'\\''");
    mmgr_line_ch(out, '\'');
}

int cli_profile_start(const CliProfileCfg *args)
{
    cli_profile_stop();
    const char *trimmed = (args->remote != NULL) ? args->remote : "";
    trimmed += EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = trimmed, .at = 0ULL,
                          .size = cellul.len(&(CatenaFinitaCfg){.src = trimmed, .cap = CLI_POOL_BYTES}), .set = " \t");
    const int far = (*trimmed != '\0');
    const char *const colon =
        far ? cellul.chr(&(CatenaFinitaCfg){.src = args->remote, .cap = CLI_POOL_BYTES, .byte = ':'}) : NULL;
    if (far && (colon == NULL))
    {
        mmgr_line_put(args->err_msg, args->remote);
        mmgr_line_put(args->err_msg, " has no folder: use user@host:folder");
        return 0;
    }
    char python[CLI_PATH_MAX_LEN];
    if (!far && !EMBED_CALL(cli_test_runs.test_python, CliTestRunsCfg, .python = python))
    {
        mmgr_line_put(args->err_msg, "cannot find Python: set its folder in File > Toolchains");
        return 0;
    }
    CliProfile *const profile = EMBED_CALL(profile_alloc, ProfileCtx, .sink = args->sink);
    // the words that start the program, and the PATH that a program here runs with, as long as the system lets an
    // environment's value be. They are cells of this call, given back once the program starts
    CliWords *const words = g_platform_guard->temporary_buf_alloc(sizeof(*words), g_cli_profile_owner);
    char *const path =
        ((words != NULL) && !far) ? g_platform_guard->temporary_buf_alloc(CLI_PATH_TEXT, g_cli_profile_owner) : NULL;
    if ((words == NULL) || (!far && (path == NULL)))
    {
        g_platform_guard->persistent_buf_release(path, g_cli_profile_owner);
        g_platform_guard->persistent_buf_release(words, g_cli_profile_owner);
        EMBED_CALL(profile_let_go, ProfileCtx, .profile = profile);
        mmgr_line_put(args->err_msg, "not enough memory to run the profiler");
        return 0;
    }
    words->count = 0u;
    words->used = 0u;
    words->full = 0;
    char host[CLI_PATH_MAX_LEN];
    char shell[CLI_PATH_MAX_LEN * 3u];
    char full[CLI_PATH_MAX_LEN];
    unsigned int settings_count = 1u;
    PlatformSetting settings[2] = {{"PYTHONUNBUFFERED", "1"}, {"PATH", path}};
    if (far)
    {
        VerbaLinea host_line = {host, sizeof(host), 0ULL};
        mmgr_line_put_n(&host_line, args->remote, (unsigned long long)(colon - args->remote));
        mmgr_line_finish(&host_line);
        VerbaLinea shell_line = {shell, sizeof(shell), 0ULL};
        mmgr_line_put(&shell_line, "cd ");
        EMBED_CALL(profile_quote, ProfileCtx, .out = &shell_line, .text = colon + 1);
        mmgr_line_put(&shell_line, " && exec python3 - - ");
        EMBED_CALL(profile_quote, ProfileCtx, .out = &shell_line, .text = args->file);
        mmgr_line_finish(&shell_line);
        const char *const texts[5] = {"ssh", "-o", "BatchMode=yes", host, shell};
        for (unsigned int at = 0u; at < 5u; at += 1u)
        {
            EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                       .word_text = texts[at]);
        }
    }
    else
    {
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = args->root, .relative = args->file, .joined = full);
        EMBED_CALL(cli_toolchains_count_path.run_path, CliToolchainsCountPathCfg, .path = path, .size = CLI_PATH_TEXT);
        settings_count = 2u;
        const char *const texts[4] = {python, "-", args->root, full};
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                       .word_text = texts[at]);
        }
    }
    const int started =
        EMBED_CALL(cli_words_err_msg_internal.spawn_feed, CliWordsErrMsgCtx, .spawned = &profile->spawned,
                   .words = words->word_text, .folder = far ? NULL : args->root, .settings = settings,
                   .count = settings_count, .detached = 1, .err_msg = args->err_msg);
    g_platform_guard->persistent_buf_release(path, g_cli_profile_owner);
    g_platform_guard->persistent_buf_release(words, g_cli_profile_owner);
    if (!started)
    {
        EMBED_CALL(profile_let_go, ProfileCtx, .profile = profile);
        return 0;
    }
    const int supplied =
        EMBED_CALL(cli_pipe_handle_internal.spawn_write, CliPipeHandleCtx, .pipe_handle = profile->spawned.in,
                   .bytes = g_cli_profile_shim,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = g_cli_profile_shim, .cap = CLI_POOL_BYTES}));
    EMBED_CALL(cli_spawned_internal.spawn_input_close, CliSpawnedCtx, .spawned = &profile->spawned);
    profile->running = 1;
    EMBED_ATOMIC_STORE(&profile->going, 2u);
    s_running = profile;
    if (!supplied)
    {
        mmgr_line_put(args->err_msg, "cannot give the shim to Python");
        cli_profile_stop();
    }
    profile->error_thread = (CliThread){profile_errors_read, profile};
    profile->output_thread = (CliThread){profile_output_read, profile};
    if (!EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &profile->error_thread))
    {
        profile_errors_read(profile);
    }
    if (!EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &profile->output_thread))
    {
        profile_output_read(profile);
    }
    return supplied;
}
