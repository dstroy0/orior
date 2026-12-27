// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_profile.c: a profile run. The code starts the program under the shim, here or by `ssh` on another machine, and
// gives the shim on its input. It reports each line that the program writes as output or as the counts so far, and it
// reports the program's end
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/develop/servers/lsp.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "profile.h"

// The shim that a profiled Python program runs under. Its words are the folder that the program runs in, the program,
// then the program's words. With "-" in place of the folder, the program stays in the folder that the shim runs in
static const char s_shim[] =
    "\n"
    "import json, os, runpy, sys, threading, time, traceback\n"
    "MARK = \"\\x1eorior-profile \"\n"
    "EVERY = 0.005\n"
    "SEND = 0.5\n"
    "root = os.path.normcase(os.path.abspath(os.getcwd() if sys.argv[1] == \"-\" else sys.argv[1]))\n"
    "program, words = os.path.abspath(sys.argv[2]), sys.argv[3:]\n"
    "time_stacks, memory_stacks, lock, out = {}, {}, threading.Lock(), sys.stdout\n"
    "state = {\"samples\": 0, \"on\": True}\n"
    "def place(name):\n"
    "    full = os.path.normcase(os.path.abspath(name))\n"
    "    return os.path.relpath(full, root).replace(os.sep, \"/\") if full.startswith(root + os.sep) else "
    "name.replace(os.sep, \"/\")\n"
    "labels = {}\n"
    "def label(code):\n"
    "    if code not in labels:\n"
    "        name = getattr(code, \"co_qualname\", code.co_name)\n"
    "        labels[code] = name + \"\\t\" + place(code.co_filename) + \"\\t\" + str(code.co_firstlineno)\n"
    "    return labels[code]\n"
    "target = os.path.normcase(program)\n"
    "def stack_of(frame):\n"
    "    parts = []\n"
    "    while frame is not None:\n"
    "        parts.append(frame)\n"
    "        frame = frame.f_back\n"
    "    parts.reverse()\n"
    "    for at, one in enumerate(parts):\n"
    "        if os.path.normcase(os.path.abspath(one.f_code.co_filename)) == target:\n"
    "            return \"\\n\".join(label(two.f_code) for two in parts[at:])\n"
    "    return None\n"
    "def reader():\n"
    "    if sys.platform == \"win32\":\n"
    "        import ctypes\n"
    "        from ctypes import wintypes\n"
    "        class Counters(ctypes.Structure):\n"
    "            _fields_ = [(\"cb\", wintypes.DWORD), (\"faults\", wintypes.DWORD)] + [(name, ctypes.c_size_t) for "
    "name "
    "in (\"peak_set\", \"set\", \"peak_paged\", \"paged\", \"peak_unpaged\", \"unpaged\", \"private\", "
    "\"peak_private\")]\n"
    "        counters = Counters()\n"
    "        counters.cb = ctypes.sizeof(Counters)\n"
    "        current = ctypes.windll.kernel32.GetCurrentProcess\n"
    "        current.restype = wintypes.HANDLE\n"
    "        query = ctypes.windll.psapi.GetProcessMemoryInfo\n"
    "        query.argtypes = [wintypes.HANDLE, ctypes.POINTER(Counters), wintypes.DWORD]\n"
    "        process = current()\n"
    "        def read():\n"
    "            query(process, ctypes.byref(counters), counters.cb)\n"
    "            return counters.private\n"
    "        return read\n"
    "    if os.path.exists(\"/proc/self/statm\"):\n"
    "        size = os.sysconf(\"SC_PAGE_SIZE\")\n"
    "        def read():\n"
    "            with open(\"/proc/self/statm\") as handle:\n"
    "                return int(handle.read().split()[1]) * size\n"
    "        return read\n"
    "    import resource\n"
    "    scale = 1 if sys.platform == \"darwin\" else 1024\n"
    "    return lambda: resource.getrusage(resource.RUSAGE_SELF).ru_maxrss * scale\n"
    "read_memory = reader()\n"
    "main = threading.main_thread().ident\n"
    "def sample():\n"
    "    me = threading.get_ident()\n"
    "    last, before = read_memory(), None\n"
    "    while state[\"on\"]:\n"
    "        grown_on = None\n"
    "        for ident, frame in sys._current_frames().items():\n"
    "            if ident == me:\n"
    "                continue\n"
    "            key = stack_of(frame)\n"
    "            if key:\n"
    "                if grown_on is None or ident == main:\n"
    "                    grown_on = key\n"
    "                with lock:\n"
    "                    time_stacks[key] = time_stacks.get(key, 0) + 1\n"
    "                    state[\"samples\"] += 1\n"
    "        now = read_memory()\n"
    "        if now > last and grown_on:\n"
    "            put = grown_on\n"
    "            if before and before != grown_on:\n"
    "                shared = []\n"
    "                for one, two in zip(before.split(\"\\n\"), grown_on.split(\"\\n\")):\n"
    "                    if one != two:\n"
    "                        break\n"
    "                    shared.append(one)\n"
    "                put = \"\\n\".join(shared) or grown_on\n"
    "            with lock:\n"
    "                memory_stacks[put] = memory_stacks.get(put, 0) + now - last\n"
    "        last, before = now, grown_on\n"
    "        time.sleep(EVERY)\n"
    "started = time.perf_counter()\n"
    "def send(done=False, code=None):\n"
    "    with lock:\n"
    "        result = {\"time\": dict(time_stacks), \"memory\": dict(memory_stacks), \"samples\": state[\"samples\"], "
    "\"seconds\": time.perf_counter() - started}\n"
    "    if done:\n"
    "        result[\"done\"] = True\n"
    "        result[\"code\"] = code\n"
    "    out.write(MARK + json.dumps(result) + \"\\n\")\n"
    "    out.flush()\n"
    "def sender():\n"
    "    while state[\"on\"]:\n"
    "        time.sleep(SEND)\n"
    "        if state[\"on\"]:\n"
    "            send()\n"
    "threading.Thread(target=sample, daemon=True).start()\n"
    "threading.Thread(target=sender, daemon=True).start()\n"
    "sys.argv = [program] + words\n"
    "sys.path.insert(0, os.path.dirname(program))\n"
    "code = 0\n"
    "try:\n"
    "    runpy.run_path(program, run_name=\"__main__\")\n"
    "except SystemExit as leaving:\n"
    "    code = leaving.code if isinstance(leaving.code, int) else (0 if leaving.code is None else 1)\n"
    "except BaseException:\n"
    "    traceback.print_exc()\n"
    "    code = 1\n"
    "state[\"on\"] = False\n"
    "sys.stdout.flush()\n"
    "send(True, code)\n"
    "os._exit(code)\n";

// A profile: where it reports, its process, and whether a wait on it is still due. Also the code that the shim reported
// the program ended with. Last, its readers. The reader of its output runs on a thread of its own. The reader of its
// errors is a job of the jobs' ring of threads.c, and the reader of the output waits on it
typedef struct
{
    CliJsonSink sink;
    PlatformProgram spawned;
    int running;
    int has_code;
    long long code;
    Thread output_thread;
    Thread error_thread;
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

// The profiles in their places, and the stamp of each place's grant. The holder of a place alone reads and writes its
// profile and its stamp
static CliProfile s_profiles[CLI_PROFILES];
static embed_word s_stamps[CLI_PROFILES];
static CliProfile *s_running;
static Wake s_wake = WAKE_INIT;

// The places as a ticket ring of embedded_types, one place for each profile, behind its turnstiles. Then the next
// ticket
EMBED_STATIC_ASSERT((CLI_PROFILES & (CLI_PROFILES - 1u)) == 0u, "CLI_PROFILES must be a power of two");
static EmbedTicketRingSlot s_place_slots[CLI_PROFILES];
static EmbedTicketRing s_place_ring = {.mask = CLI_PROFILES - 1u, .slots = s_place_slots};
static EmbedTurnstiles s_place_turnstiles;
static embed_atomic_u32 s_place_ticket;

// the place of the profile `profile` given back
static void profile_place_given(CliProfile *profile)
{
    // the profile lies in the table of the places, at or past its start
    ticket_place_given(&s_place_ring, &s_place_turnstiles, s_stamps[profile - s_profiles]);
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
    if ((profile != EMBED_NULL) && profile->running)
    {
        EMBED_CALL(cols_internal.spawn_kill, ColsCtx, .spawned_read = &profile->spawned);
        (void)EMBED_CALL(spawned_internal.spawn_wait, SpawnedCtx, .spawned = &profile->spawned);
        profile->running = 0;
    }
    s_running = EMBED_NULL;
}

// a line that the program wrote, reported as output, or to its errors where `error`. It goes in a cell of the max that
// its quoting takes, each byte at max `\u` and four digits
EMBED_INLINE void profile_output_emit(const ProfileCtx *args)
{
    const unsigned long long capacity = (args->size * 6ULL) + 64ULL;
    char *const json_buf = g_platform_guard->temporary_buf_alloc(capacity, g_profile_owner);
    if (json_buf == EMBED_NULL)
    {
        return;
    }
    VerbaLinea out = {json_buf, capacity, 0ULL};
    mmgr_line_put(&out, "{\"type\":\"output\",\"text\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &out,
               .text_bytes = (const unsigned char *)args->line, .length = args->size);
    mmgr_line_put(&out, args->error ? ",\"error\":true}" : ",\"error\":false}");
    if (mmgr_line_ok(&out))
    {
        EMBED_CALL(args->profile->sink.emit, EachJsonSizeCfg, .context = args->profile->sink.context, .json = out.out,
                   .size = out.at);
    }
    g_platform_guard->buf_release(json_buf, g_profile_owner);
}

// a line of the program's output received. Where it starts with the mark, it is the counts so far. Where the counts
// report the end, the code records the code that the program ended with. The code reports any other line as output
static void profile_line(const CliProfileLineSizeCfg *args)
{
    CliProfile *profile = args->profile;
    const char *line = args->line;
    unsigned long long size = args->size;
    const unsigned long long mark = EMBED_SIZEOF(CLI_PROFILE_MARK) - 1ULL;
    if ((size < mark) || (memor.cmp(&(MemoriaCfg){.src = line, .other = CLI_PROFILE_MARK, .bytes = mark}) != 0))
    {
        EMBED_CALL(profile_output_emit, ProfileCtx, .profile = profile, .line = line, .size = size, .error = 0);
        return;
    }
    const char *const json = line + mark;
    const unsigned long long length = size - mark;
    // the compacted counts are no longer than their written form
    const unsigned long long capacity = length + 64ULL;
    char *const json_buf = g_platform_guard->temporary_buf_alloc(capacity, g_profile_owner);
    if (json_buf == EMBED_NULL)
    {
        return;
    }
    VerbaLinea out = {json_buf, capacity, 0ULL};
    mmgr_line_put(&out, "{\"type\":\"counts\",\"counts\":");
    if (!EMBED_CALL(json_tree_size.utf8_valid, JsonTreeSizeCfg, .bytes = json, .size = length) ||
        !EMBED_CALL(json_tree_text.json_compact, JsonTreeTextCfg, .text = json, .size = length, .out = &out))
    {
        mmgr_line_put(&out, "null");
    }
    mmgr_line_ch(&out, '}');
    unsigned long long at = 0ULL;
    unsigned long long done_size = 0ULL;
    if (EMBED_CALL(lsp_body.member, LspBodyCfg, .body = json, .size_value = length, .name = "done", .start = &at,
                   .length_pointer = &done_size) &&
        (done_size == 4ULL) && (memor.cmp(&(MemoriaCfg){.src = json + at, .other = "true", .bytes = 4u}) == 0) &&
        EMBED_CALL(lsp_body.member, LspBodyCfg, .body = json, .size_value = length, .name = "code", .start = &at,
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
        EMBED_CALL(profile->sink.emit, EachJsonSizeCfg, .context = profile->sink.context, .json = out.out,
                   .size = out.at);
    }
    g_platform_guard->buf_release(json_buf, g_profile_owner);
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
    char *const line = g_platform_guard->temporary_buf_alloc(CLI_PROFILE_LINE, g_profile_owner);
    platform_pool_pass_left(&pass);
    const unsigned long long capacity = (line != EMBED_NULL) ? CLI_PROFILE_LINE : 0ULL;
    unsigned long long used = 0ULL;
    char piece[4096];
    for (;;)
    {
        const unsigned long long count =
            EMBED_CALL(capacity_pipe_handle_internal.spawn_read, CapacityPipeHandleCtx, .pipe_handle = args->pipe,
                       .piece = piece, .capacity = EMBED_SIZEOF(piece));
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
                EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = piece, .at = at, .size = count).stop;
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
    g_platform_guard->buf_release(line, g_profile_owner);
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

// The end of the profile, after the reader of the output waited on the reader of the errors. The call closes its
// process, gives its place back, and wakes the waiters on a place
EMBED_INLINE void profile_reader_end(const ProfileCtx *args)
{
    EMBED_CALL(spawned_internal.spawn_close, SpawnedCtx, .spawned = &args->profile->spawned);
    profile_place_given(args->profile);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_wake);
}

// what the program writes to its errors read until it ends. Where the pool closed first, the process ends
static void profile_errors_read(void *context)
{
    CliProfile *const profile = (CliProfile *)context;
    (void)EMBED_CALL(profile_lines, ProfileCtx, .profile = profile, .pipe = profile->spawned.err,
                     .each_line = profile_error_line);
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
    EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &profile->error_thread);
    long long status = 0LL;
    int has_status = 0;
    if (profile->running)
    {
        status = EMBED_CALL(spawned_internal.spawn_wait, SpawnedCtx, .spawned = &profile->spawned);
        has_status = (status >= 0LL);
        profile->running = 0;
    }
    const int has_code = profile->has_code || has_status;
    const long long code = profile->has_code ? profile->code : status;
    char done[256];
    VerbaLinea out = {done, EMBED_SIZEOF(done), 0ULL};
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
        mmgr_line_put(&out, command_line_message("profile.run-stopped"));
    }
    else if (code == 0LL)
    {
        mmgr_line_put(&out, command_line_message("profile.run-ended"));
    }
    else
    {
        char number[32];
        VerbaLinea number_line = {number, EMBED_SIZEOF(number), 0ULL};
        mmgr_line_decimal_signed(&number_line, code);
        (void)mmgr_line_finish(&number_line);
        command_line_message_put(&(MessageCfg){.id = "profile.exit-code",
                                               .out = &out,
                                               .names = (const char *const[]){"code"},
                                               .values = (const char *const[]){number},
                                               .count = 1u});
    }
    mmgr_line_put(&out, "\"}");
    // the sink reports through the cells of its owner, and so the report takes a pass of the pool
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return;
    }
    EMBED_CALL(profile->sink.emit, EachJsonSizeCfg, .context = profile->sink.context, .json = out.out, .size = out.at);
    platform_pool_pass_left(&pass);
    EMBED_CALL(profile_reader_end, ProfileCtx, .profile = profile);
}

// a profile's place taken once one is free, made empty
EMBED_INLINE CliProfile *profile_alloc(const ProfileCtx *args)
{
    CliJsonSink sink = args->sink;
    CliProfile *profile = EMBED_NULL;
    while (profile == EMBED_NULL)
    {
        const unsigned int wake_seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_wake);
        embed_word stamp = 0u;
        const unsigned int place = ticket_place_taken(&s_place_ring, &s_place_turnstiles, &s_place_ticket,
                                                      (unsigned char *)s_profiles, EMBED_SIZEOF(s_profiles[0]), &stamp);
        profile = (place < CLI_PROFILES) ? &s_profiles[place] : EMBED_NULL;
        if (profile != EMBED_NULL)
        {
            s_stamps[place] = stamp;
        }
        if (profile == EMBED_NULL)
        {
            EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_wake, .seen = wake_seen);
        }
    }
    profile->sink = sink;
    profile->running = 0;
    profile->has_code = 0;
    profile->code = 0LL;
    memor.set(&(MemoriaCfg){.dst = &profile->spawned, .val = 0, .bytes = EMBED_SIZEOF(profile->spawned)});
    return profile;
}

// a profile's place given back where its process did not start
EMBED_INLINE void profile_let_go(const ProfileCtx *args)
{
    profile_place_given(args->profile);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_wake);
}

// a text written as one word of a shell, in single quotes, each quote of it closed, escaped and opened again
EMBED_INLINE void profile_quote(const ProfileCtx *args)
{
    VerbaLinea *out = args->out;
    const char *text = args->text;
    mmgr_line_ch(out, '\'');
    EMBED_CALL(text_set_table.append_replace, TextSetCfg, .out = out, .text = text, .set = "'", .with = "'\\''");
    mmgr_line_ch(out, '\'');
}

int cli_profile_start(const CliProfileCfg *args)
{
    cli_profile_stop();
    const char *trimmed = (args->remote != EMBED_NULL) ? args->remote : "";
    trimmed += EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = trimmed, .at = 0ULL,
                          .size = cellul.len(&(CatenaFinitaCfg){.src = trimmed, .cap = POOL_BYTES}), .set = " \t");
    const int far = (*trimmed != '\0');
    const char *const colon =
        far ? cellul.chr(&(CatenaFinitaCfg){.src = args->remote, .cap = POOL_BYTES, .byte = ':'}) : EMBED_NULL;
    if (far && (colon == EMBED_NULL))
    {
        command_line_message_put(&(MessageCfg){.id = "profile.no-folder-use-user",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"remote"},
                                               .values = (const char *const[]){args->remote},
                                               .count = 1u});
        return 0;
    }
    char python[PATH_MAX_LEN];
    if (!far && !EMBED_CALL(cli_test_runs.test_python, CliTestRunsCfg, .python = python))
    {
        mmgr_line_put(args->err_msg, command_line_message("profile.cannot-find-python-set"));
        return 0;
    }
    CliProfile *const profile = EMBED_CALL(profile_alloc, ProfileCtx, .sink = args->sink);
    // the words that start the program, and the PATH that a program here runs with, as long as the system lets an
    // environment's value be. They are cells of this call, given back once the program starts
    Words *const words = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*words), g_profile_owner);
    char *const path = ((words != EMBED_NULL) && !far)
                           ? g_platform_guard->temporary_buf_alloc(PATH_TEXT, g_profile_owner)
                           : EMBED_NULL;
    if ((words == EMBED_NULL) || (!far && (path == EMBED_NULL)))
    {
        g_platform_guard->buf_release(path, g_profile_owner);
        g_platform_guard->buf_release(words, g_profile_owner);
        EMBED_CALL(profile_let_go, ProfileCtx, .profile = profile);
        mmgr_line_put(args->err_msg, command_line_message("profile.not-enough-memory-run"));
        return 0;
    }
    words->count = 0u;
    words->used = 0u;
    words->full = 0;
    char host[PATH_MAX_LEN];
    char shell[PATH_MAX_LEN * 3u];
    char full[PATH_MAX_LEN];
    unsigned int settings_count = 1u;
    PlatformSetting settings[2] = {{"PYTHONUNBUFFERED", "1"}, {"PATH", path}};
    if (far)
    {
        VerbaLinea host_line = {host, EMBED_SIZEOF(host), 0ULL};
        mmgr_line_put_n(&host_line, args->remote, (unsigned long long)(colon - args->remote));
        mmgr_line_finish(&host_line);
        VerbaLinea shell_line = {shell, EMBED_SIZEOF(shell), 0ULL};
        mmgr_line_put(&shell_line, "cd ");
        EMBED_CALL(profile_quote, ProfileCtx, .out = &shell_line, .text = colon + 1);
        mmgr_line_put(&shell_line, " && exec python3 - - ");
        EMBED_CALL(profile_quote, ProfileCtx, .out = &shell_line, .text = args->file);
        mmgr_line_finish(&shell_line);
        const char *const texts[5] = {"ssh", "-o", "BatchMode=yes", host, shell};
        for (unsigned int at = 0u; at < 5u; at += 1u)
        {
            EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = words,
                       .word_text = texts[at]);
        }
    }
    else
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = args->file, .joined = full);
        EMBED_CALL(toolchains_count_path.run_path, ToolchainsCountPathCfg, .path = path, .size = PATH_TEXT);
        settings_count = 2u;
        const char *const texts[4] = {python, "-", args->root, full};
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = words,
                       .word_text = texts[at]);
        }
    }
    const int started =
        EMBED_CALL(words_err_msg_internal.spawn_feed, WordsErrMsgCtx, .spawned = &profile->spawned,
                   .words = words->word_text, .folder = far ? EMBED_NULL : args->root, .settings = settings,
                   .count = settings_count, .detached = 1, .err_msg = args->err_msg);
    g_platform_guard->buf_release(path, g_profile_owner);
    g_platform_guard->buf_release(words, g_profile_owner);
    if (!started)
    {
        EMBED_CALL(profile_let_go, ProfileCtx, .profile = profile);
        return 0;
    }
    const int supplied =
        EMBED_CALL(pipe_handle_internal.spawn_write, PipeHandleCtx, .pipe_handle = profile->spawned.in, .bytes = s_shim,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = s_shim, .cap = POOL_BYTES}));
    EMBED_CALL(spawned_internal.spawn_input_close, SpawnedCtx, .spawned = &profile->spawned);
    profile->running = 1;
    s_running = profile;
    if (!supplied)
    {
        mmgr_line_put(args->err_msg, command_line_message("profile.cannot-give-shim-python"));
        cli_profile_stop();
    }
    profile->error_thread = (Thread){profile_errors_read, profile, PLATFORM_PRIORITY_WORK, {0}, 0u};
    profile->output_thread = (Thread){profile_output_read, profile};
    if (!EMBED_CALL(thread_internal.job_start, ThreadCtx, .thread = &profile->error_thread))
    {
        profile_errors_read(profile);
    }
    if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &profile->output_thread))
    {
        profile_output_read(profile);
    }
    return supplied;
}
