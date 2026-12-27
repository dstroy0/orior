// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tessera_run_child.c: the job's folders and records, the daemon channel, the wait and the child
//
// the internal header comes first, since it sets the macros of the system before any header
#include "tessera_run_internal.h"

#include "../../base/error_frame/error_note.h"
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "tessera_text.h"

_Alignas(8) static const char s_run_unwatched[] =
    "  tessera_run: the command runs with no child to watch it: its records could not be made under the "
    "host's tessera state\n";
_Alignas(8) static const char s_run_children[] = "children";
#if (defined(_WIN32))
_Alignas(8) static const char s_run_wsl_unmeasured[] =
    "  tessera_run: only wsl.exe itself is measured: the Linux command needs -e or -- before it, and a Linux "
    "tessera_run ($TESSERA_RUN_WSL, or tessera_run beside this program)\n";
#endif

// the parent's record rewritten from its start: the pid launched, the child's pid once it reported it, and the
// keepalive, one more at each write. A line never shortens, and a write leaves none of the one before
static void run_record_write(RunChannel *channel)
{
    if ((channel == EMBED_NULL) || !channel->open)
    {
        return;
    }
    char line[RUN_RECORD_CAPACITY];
    VerbaLinea record = mmgr_line_over(line, EMBED_SIZEOF(line));
    // a bound channel names its child, and a channel before its bind has no child to name
    mmgr_line_put(&record, channel->bound ? "launched " : "launching ");
    mmgr_line_decimal(&record, channel->launched, 1u);
    if (channel->bound)
    {
        mmgr_line_put(&record, " child ");
        mmgr_line_decimal(&record, channel->child, 1u);
    }
    mmgr_line_put(&record, " keepalive ");
    mmgr_line_decimal(&record, channel->keepalive, 1u);
    mmgr_line_put(&record, "\n");
    (void)mmgr_line_finish(&record);
    // the record goes out whole or not at all
    if ((record.at > 0ULL) && (record.at < EMBED_SIZEOF(line)))
    {
        run_record_put(channel, line, (embed_word)record.at);
    }
    channel->keepalive += 1ULL;
}

void run_record_launched(RunChannel *channel, unsigned long long pid)
{
    if ((channel != EMBED_NULL) && channel->open)
    {
        channel->launched = pid;
        run_record_write(channel);
    }
}

// The records' path: $TESSERA_RUN_RECORDS where it names a folder, else the host's tessera state and then children.
// Then this process's pid and the job's signum. The record of a lost ticket names its own the same way. The call makes
// each folder that is not there
static int run_records_place(RunChannel *channel, const EngineSignum *signum)
{
    unsigned char host[TESSERA_DEVICE_BYTES];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = host, .bytes = EMBED_SIZEOF(host), .val = 0);
    char *const records = channel->records;
    const embed_word capacity = EMBED_SIZEOF(channel->records);
    const int chosen = platform_environment("TESSERA_RUN_RECORDS", records, capacity) != 0ULL;
    // The records are the user's own, under the user's own folder of tessera. The capacity is a buffer size of this
    // file, which an unsigned int counts
    char root[ENGINE_PATH_CAPACITY];
    if (!chosen && (!tessera_path_root(root, EMBED_SIZEOF(root)) ||
                    !tessera_path_state(root, host, records, (unsigned int)capacity)))
    {
        return 0;
    }
    embed_word at = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = records, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    VerbaLinea formed_line_1 = mmgr_line_over(records + at, capacity - at);
    if (!chosen)
    {
        mmgr_line_ch(&formed_line_1, (char)(RUN_SEPARATOR));
        mmgr_line_put(&formed_line_1, s_run_children);
    }
    (void)mmgr_line_finish(&formed_line_1);
    const int folder = chosen ? 1 : (int)formed_line_1.at;
    // the test compares a non-negative length whole against the capacity
    if ((folder <= 0) || ((embed_word)folder >= (capacity - at)) || !platform_folders_made(records, 0755u))
    {
        return 0;
    }
    at = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = records, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    VerbaLinea formed_line_2 = mmgr_line_over(records + at, capacity - at);
    mmgr_line_ch(&formed_line_2, (char)(RUN_SEPARATOR));
    mmgr_line_hex(&formed_line_2, run_self_pid(), 16u);
    mmgr_line_put(&formed_line_2, "-");
    (void)mmgr_line_finish(&formed_line_2);
    const int named = (int)formed_line_2.at;
    // the test compares a non-negative length whole against the capacity
    if ((named <= 0) || ((embed_word)named >= (capacity - at)))
    {
        return 0;
    }
    at = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = records, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    // the signum's digits and their terminator fit whole, or the call writes none of them
    if ((at + (2u * ENGINE_SIGNUM_BYTES) + 1u) > capacity)
    {
        return 0;
    }
    VerbaLinea signum_line = mmgr_line_over(records + at, capacity - at);
    tessera_bytes_hex(&signum_line, signum->bytes, ENGINE_SIGNUM_BYTES);
    (void)mmgr_line_finish(&signum_line);
    return 1;
}

// A child tessera_run goes between this process and the command where --child requests one. It goes there always for
// a WSL command, whose tree only a child inside the VM can measure. The words to start, EMBED_NULL-ended, or EMBED_NULL
// for the command as it is
char **run_channel_open(RunChannel *channel, const RunRequest *request, char *const *words, int count,
                        const EngineSignum *signum, int *started_count)
{
    int inside_at = 0;
#if defined(_WIN32)
    channel->across = run_names_wsl(words[0]);
    if (channel->across)
    {
        inside_at = 1;
        while ((inside_at < count) &&
               (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[inside_at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "-e", .ci = EMBED_FALSE)) &&
               (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[inside_at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--exec", .ci = EMBED_FALSE)) &&
               (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[inside_at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--", .ci = EMBED_FALSE)))
        {
            inside_at += 1;
        }
        inside_at += 1;
        if ((inside_at >= count) || !run_wsl_program(channel->program, EMBED_SIZEOF(channel->program)))
        {
            {
                const char *const error_text = s_run_wsl_unmeasured;
                platform_terminal_write(1, error_text,
                                        (unsigned long long)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = error_text,
                                                                       .cap = PLATFORM_TEXT_TO_TERMINATOR));
            }
            return EMBED_NULL;
        }
    }
#endif
    if (!channel->across && !request->child)
    {
        return EMBED_NULL;
    }
    char path[ENGINE_PATH_CAPACITY];
    const int placed = (channel->across || (run_own_path(channel->program, EMBED_SIZEOF(channel->program)) != 0u)) &&
                       run_records_place(channel, signum) &&
                       run_path_joined(channel->records, ".parent", path, EMBED_SIZEOF(path)) &&
                       run_record_make(channel, path);
#if defined(_WIN32)
    const int named =
        placed &&
        (channel->across
             ? run_mounted_path(channel->records, channel->named_records, EMBED_SIZEOF(channel->named_records))
             : run_path_joined(channel->records, "", channel->named_records, EMBED_SIZEOF(channel->named_records)));
#else
    const int named =
        placed && run_path_joined(channel->records, "", channel->named_records, EMBED_SIZEOF(channel->named_records));
#endif
    // A word count is positive. It converts exactly. The words last past this call until the caller gives them back.
    // No call below the caller holds that life: the persistent tier
    char **const watched =
        named ? (char **)platform_cell_taken(((embed_word)count + RUN_WATCH_WORDS + 1u) * EMBED_SIZEOF(char *),
                                             platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT)
              : EMBED_NULL;
    if (watched == EMBED_NULL)
    {
        if (placed)
        {
            run_record_close(channel);
            (void)platform_file_removed(path);
        }
        {
            const char *const error_text = s_run_unwatched;
            platform_terminal_write(1, error_text,
                                    (unsigned long long)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = error_text,
                                                                   .cap = PLATFORM_TEXT_TO_TERMINATOR));
        }
        return EMBED_NULL;
    }
    // the read takes no record that a child of an earlier process of the same pid left as this child's
    (void)platform_file_removed(run_path_joined(channel->records, ".child", path, EMBED_SIZEOF(path)) ? path : "");
    (void)platform_file_removed(run_path_joined(channel->records, ".log", path, EMBED_SIZEOF(path)) ? path : "");
    // the words before the command's own, a count at least 0. It converts exactly
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = watched, .src = words,
               .bytes = (embed_word)inside_at * EMBED_SIZEOF(char *));
    watched[inside_at] = channel->program;
    watched[inside_at + 1] = "--parent";
    watched[inside_at + 2] = channel->named_records;
    watched[inside_at + 3] = "--";
    // the command's own words, a positive count. It converts exactly
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = watched + inside_at + RUN_WATCH_WORDS, .src = words + inside_at,
               .bytes = (embed_word)(count - inside_at) * EMBED_SIZEOF(char *));
    watched[count + RUN_WATCH_WORDS] = EMBED_NULL;
    channel->open = 1;
    *started_count = count + RUN_WATCH_WORDS;
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  tessera_run: the command runs under a child tessera_run (");
        mmgr_line_put(&engine_note.line, channel->program);
        mmgr_line_put(&engine_note.line, "), their records at ");
        mmgr_line_put(&engine_note.line, channel->records);
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    return watched;
}

// the parent's side at each step: the child's record read, its pid recorded once it reports it lives, and the keepalive
// rewritten
static void run_channel_refresh(RunChannel *channel)
{
    if (!channel->open)
    {
        return;
    }
    char path[ENGINE_PATH_CAPACITY];
    char state[RUN_STATE_CAPACITY];
    unsigned long long numbers[RUN_NUMBERS] = {0ULL, 0ULL, 0ULL, 0ULL};
    const int fields = run_path_joined(channel->records, ".child", path, EMBED_SIZEOF(path))
                           ? run_record_read(path, state, numbers)
                           : -1;
    if (fields >= 2)
    {
        // on one system the child is the process this one launched, its pid the same; across the VM it has its own
        if (!channel->bound && (channel->across || (numbers[0] == channel->launched)))
        {
            channel->bound = 1;
            channel->child = numbers[0];
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  tessera_run: child ");
                mmgr_line_decimal(&engine_note.line, channel->child, 1u);
                mmgr_line_put(&engine_note.line, ", launched as ");
                mmgr_line_decimal(&engine_note.line, channel->launched, 1u);
                mmgr_line_put(&engine_note.line, ", reports it lives; its pid is recorded");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
        }
        // the command's processors between two of the child's records, on its clock, once they span half a sweep. A
        // record read late, or missed mid-write, shifts no time into the next reading
        const int spans = (fields >= 3) && (numbers[2] >= (channel->reported_wall + (RUN_SWEEP_MICROSECONDS / 2ULL)));
        if (channel->bound && (numbers[0] == channel->child) && spans)
        {
            const unsigned long long grew = (numbers[1] > channel->reported) ? (numbers[1] - channel->reported) : 0ULL;
            channel->rate = (grew * TESSERA_HOST_PROCESSOR) / (numbers[2] - channel->reported_wall);
            channel->reported = numbers[1];
            channel->reported_wall = numbers[2];
        }
        if (channel->bound && (numbers[0] == channel->child))
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = channel->state, .src = state,
                       .bytes = EMBED_SIZEOF(channel->state));
        }
    }
    run_record_write(channel);
}

// a child that ended its command itself leaves nothing to relaunch or resume, and the records go. Any other end retains
// them where the child's log records why
void run_channel_close(RunChannel *channel)
{
    if (!channel->open)
    {
        return;
    }
    run_record_close(channel);
    char path[ENGINE_PATH_CAPACITY];
    const int ended = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = channel->state, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                 .other = "ended", .ci = EMBED_FALSE);
    PlatformFile *const logged = (!ended && run_path_joined(channel->records, ".log", path, EMBED_SIZEOF(path)))
                                     ? platform_file_open(path, "rb")
                                     : EMBED_NULL;
    if (logged != EMBED_NULL)
    {
        platform_file_close(logged);
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  tessera_run: the child's records are retained, its log at ");
            mmgr_line_put(&engine_note.line, path);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return;
    }
    (void)platform_file_removed(run_path_joined(channel->records, ".parent", path, EMBED_SIZEOF(path)) ? path : "");
    (void)platform_file_removed(run_path_joined(channel->records, ".child", path, EMBED_SIZEOF(path)) ? path : "");
    (void)platform_file_removed(run_path_joined(channel->records, ".log", path, EMBED_SIZEOF(path)) ? path : "");
}

// reports the command's processors each sweep until it ends. The last reading counts only when it spans half a sweep,
// since a shorter one is mostly the clock's own step. Across the VM this job adds the child's last rate to its own. A
// child not yet greeted gets a read, and stays alive, every RUN_GREETING_MICROSECONDS
void run_wait(const PlatformProgram *child, RunChannel *channel, const TesseraClient *client, TesseraTicket *ticket,
              EngineError *error)
{
    const int across = channel->open && channel->across;
    unsigned long long cpu_before = 0ULL;
    int reporting = run_cpu(child, &cpu_before) || across;
    unsigned long long wall_before = run_now();
    int ended = 0;
    while (!ended)
    {
        const int greeting = channel->open && !channel->bound;
        ended = run_ended(child, greeting ? RUN_GREETING_MICROSECONDS : RUN_SWEEP_MICROSECONDS);
        run_channel_refresh(channel);
        const unsigned long long wall = run_now();
        const unsigned long long spent = wall - wall_before;
        if (!ended && (spent < RUN_SWEEP_MICROSECONDS))
        {
            continue;
        }
        unsigned long long cpu = 0ULL;
        const int read = reporting && run_cpu(child, &cpu);
        const int complete = (spent != 0ULL) && (!ended || ((2ULL * spent) >= RUN_SWEEP_MICROSECONDS));
        if (reporting && (read || across) && complete)
        {
            // the processors used over the reading, in thousandths: the tree's processor time over the wall time
            const unsigned long long own =
                read ? ((((cpu > cpu_before) ? (cpu - cpu_before) : 0ULL) * TESSERA_HOST_PROCESSOR) / spent) : 0ULL;
            const unsigned long long used = own + (across ? channel->rate : 0ULL);
            reporting = tessera_job_report(client, ticket, used, error) == 0L;
        }
        cpu_before = read ? cpu : cpu_before;
        wall_before = wall;
    }
}

// the child's record, rewritten whole. It holds its state, its pid, its command's processor time and the wall time of
// the reading since the child began. It then holds its exit, once it has one
static void run_child_write(const char *records, const char *state, unsigned long long pid, unsigned long long cpu,
                            unsigned long long wall, int ended, int code)
{
    char path[ENGINE_PATH_CAPACITY];
    PlatformFile *const file =
        run_path_joined(records, ".child", path, EMBED_SIZEOF(path)) ? platform_file_open(path, "wb") : EMBED_NULL;
    if (file == EMBED_NULL)
    {
        return;
    }
    if (ended)
    {
        // the line writes an exit code as the unsigned word that a process ends with, which a reader parses as digits
        {
            mmgr_line_put(platform_file_line(file), state);
            mmgr_line_put(platform_file_line(file), " ");
            mmgr_line_decimal(platform_file_line(file), pid, 1u);
            mmgr_line_put(platform_file_line(file), " cpu ");
            mmgr_line_decimal(platform_file_line(file), cpu, 1u);
            mmgr_line_put(platform_file_line(file), " wall ");
            mmgr_line_decimal(platform_file_line(file), wall, 1u);
            mmgr_line_put(platform_file_line(file), " exit ");
            mmgr_line_decimal(platform_file_line(file), (unsigned int)code, 1u);
            mmgr_line_put(platform_file_line(file), "\n");
        }
    }
    else
    {
        mmgr_line_put(platform_file_line(file), state);
        mmgr_line_put(platform_file_line(file), " ");
        mmgr_line_decimal(platform_file_line(file), pid, 1u);
        mmgr_line_put(platform_file_line(file), " cpu ");
        mmgr_line_decimal(platform_file_line(file), cpu, 1u);
        mmgr_line_put(platform_file_line(file), " wall ");
        mmgr_line_decimal(platform_file_line(file), wall, 1u);
        mmgr_line_put(platform_file_line(file), "\n");
    }
    platform_file_close(file);
}

// the command's processor time read now, or the time read before where that is more. A tree that lost processes no
// longer counts theirs, and the time that it used never falls
static unsigned long long run_child_cpu(const PlatformProgram *child, unsigned long long before)
{
    unsigned long long read = 0ULL;
    return (run_cpu(child, &read) && (read > before)) ? read : before;
}

// the child's side. It reports it lives and reads that its parent launched it. It checks its own pid against the one
// the parent recorded, and only then runs the command, its processor time in its record each sweep.
//
// The child looks for a parent whose keepalive stops. That parent may end, or still lock its record and give no answer
// for the unresponsive time. The child then ends the command, logs it and exits. Whoever runs the parent may relaunch
// or resume it
int run_child(const RunRequest *request, char **arguments, int count, unsigned long long affinity, const char *label)
{
    const char *const records = request->parent;
    const unsigned long long self = run_self_pid();
    const unsigned long long silent = run_limit("TESSERA_RUN_SILENT_MS", RUN_SILENT_MICROSECONDS);
    const unsigned long long unresponsive = run_limit("TESSERA_RUN_UNRESPONSIVE_MS", RUN_UNRESPONSIVE_MICROSECONDS);
    char parent[ENGINE_PATH_CAPACITY];
    char entry[RUN_ENTRY_CAPACITY];
    char state[RUN_STATE_CAPACITY];
    unsigned long long parent_fields[RUN_NUMBERS] = {0ULL, 0ULL, 0ULL, 0ULL};
    if (!run_path_joined(records, ".parent", parent, EMBED_SIZEOF(parent)) ||
        (run_record_read(parent, state, parent_fields) < 2))
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(entry, EMBED_SIZEOF(entry));
            mmgr_line_put(&buffer_line, "child ");
            mmgr_line_decimal(&buffer_line, self, 1u);
            mmgr_line_put(&buffer_line, ": no launch record at ");
            mmgr_line_put(&buffer_line, records);
            mmgr_line_put(&buffer_line, ".parent; ");
            mmgr_line_put(&buffer_line, label);
            mmgr_line_put(&buffer_line, " was not run");
            (void)mmgr_line_finish(&buffer_line);
        }
        run_log(records, entry);
        return RUN_FAILED;
    }
    run_child_write(records, "alive", self, 0ULL, 0ULL, 0, 0);
    // the parent reads this record and records this pid within its RUN_GREETING_MICROSECONDS
    const unsigned long long greeted = run_now();
    int bound = 0;
    while (!bound && ((run_now() - greeted) < silent))
    {
        run_pause(RUN_GREETING_MICROSECONDS);
        const int fields = run_record_read(parent, state, parent_fields);
        bound =
            (fields == 3) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = state, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                         .other = "launched", .ci = EMBED_FALSE));
    }
    if (!bound)
    {
        const int alive = run_parent_alive(parent);
        {
            VerbaLinea buffer_line = mmgr_line_over(entry, EMBED_SIZEOF(entry));
            mmgr_line_put(&buffer_line, "child ");
            mmgr_line_decimal(&buffer_line, self, 1u);
            mmgr_line_put(&buffer_line, ": its parent ");
            mmgr_line_put(&buffer_line, alive ? "locks its record" : "is gone");
            mmgr_line_put(&buffer_line, " and did not record this pid; ");
            mmgr_line_put(&buffer_line, label);
            mmgr_line_put(&buffer_line, " was not run");
            (void)mmgr_line_finish(&buffer_line);
        }
        run_log(records, entry);
        run_child_write(records, "orphaned", self, 0ULL, 0ULL, 1, RUN_ORPHANED);
        return RUN_ORPHANED;
    }
    // the parent's record names the child it launched: the command runs only where that is this process
    if (parent_fields[1] != self)
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(entry, EMBED_SIZEOF(entry));
            mmgr_line_put(&buffer_line, "child ");
            mmgr_line_decimal(&buffer_line, self, 1u);
            mmgr_line_put(&buffer_line, ": the parent's record names child ");
            mmgr_line_decimal(&buffer_line, parent_fields[1], 1u);
            mmgr_line_put(&buffer_line, ", launched as ");
            mmgr_line_decimal(&buffer_line, parent_fields[0], 1u);
            mmgr_line_put(&buffer_line, ", not this process; ");
            mmgr_line_put(&buffer_line, label);
            mmgr_line_put(&buffer_line, " was not run");
            (void)mmgr_line_finish(&buffer_line);
        }
        run_log(records, entry);
        return RUN_FAILED;
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(entry, EMBED_SIZEOF(entry));
        mmgr_line_put(&buffer_line, "child ");
        mmgr_line_decimal(&buffer_line, self, 1u);
        mmgr_line_put(&buffer_line, ", launched as ");
        mmgr_line_decimal(&buffer_line, parent_fields[0], 1u);
        mmgr_line_put(&buffer_line, ": its pid confirmed against the parent's record; ");
        mmgr_line_put(&buffer_line, label);
        mmgr_line_put(&buffer_line, " runs on processors 0x");
        mmgr_line_hex(&buffer_line, affinity, 1u);
        mmgr_line_put(&buffer_line, " at below normal priority");
        (void)mmgr_line_finish(&buffer_line);
    }
    run_log(records, entry);
    run_child_write(records, "confirmed", self, 0ULL, 0ULL, 0, 0);
    PlatformProgram child;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &child, .bytes = EMBED_SIZEOF(child), .val = 0);
    if (!run_start(&child, arguments + request->command, count - request->command, affinity, EMBED_NULL))
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(entry, EMBED_SIZEOF(entry));
            mmgr_line_put(&buffer_line, "child ");
            mmgr_line_decimal(&buffer_line, self, 1u);
            mmgr_line_put(&buffer_line, ": ");
            mmgr_line_put(&buffer_line, label);
            mmgr_line_put(&buffer_line, " could not be started");
            (void)mmgr_line_finish(&buffer_line);
        }
        run_log(records, entry);
        run_child_write(records, "ended", self, 0ULL, 0ULL, 1, RUN_NOT_STARTED);
        return RUN_NOT_STARTED;
    }
    unsigned long long keepalive = parent_fields[2];
    const unsigned long long began = run_now();
    unsigned long long seen_at = began;
    unsigned long long cpu = 0ULL;
    int ended = 0;
    int orphaned = 0;
    int alive = 1;
    int looked = 0;
    while (!ended && !orphaned)
    {
        ended = run_ended(&child, RUN_SWEEP_MICROSECONDS);
        cpu = run_child_cpu(&child, cpu);
        run_child_write(records, "confirmed", self, cpu, run_now() - began, 0, 0);
        const int fields = run_record_read(parent, state, parent_fields);
        const unsigned long long now = run_now();
        const int parent_alive = (fields == 3) && (parent_fields[2] != keepalive);
        if (parent_alive && looked)
        {
            {
                VerbaLinea buffer_line = mmgr_line_over(entry, EMBED_SIZEOF(entry));
                mmgr_line_put(&buffer_line, "child ");
                mmgr_line_decimal(&buffer_line, self, 1u);
                mmgr_line_put(&buffer_line, ": the parent's keepalive is received again after ");
                mmgr_line_decimal(&buffer_line, (now - seen_at) / RUN_MILLION, 1u);
                mmgr_line_put(&buffer_line, ".");
                mmgr_line_decimal(&buffer_line, ((now - seen_at) % RUN_MILLION) / RUN_THOUSAND, 3u);
                mmgr_line_put(&buffer_line, " s");
                (void)mmgr_line_finish(&buffer_line);
            }
            run_log(records, entry);
        }
        looked = parent_alive ? 0 : looked;
        seen_at = parent_alive ? now : seen_at;
        keepalive = parent_alive ? parent_fields[2] : keepalive;
        const unsigned long long silence = now - seen_at;
        // a keepalive unchanged past the silent time: the child looks for the parent, by whether it still locks its
        // record
        alive = (silence < silent) || run_parent_alive(parent);
        orphaned = !ended && (!alive || (silence >= unresponsive));
        if (!ended && !orphaned && (silence >= silent) && !looked)
        {
            {
                VerbaLinea buffer_line = mmgr_line_over(entry, EMBED_SIZEOF(entry));
                mmgr_line_put(&buffer_line, "child ");
                mmgr_line_decimal(&buffer_line, self, 1u);
                mmgr_line_put(&buffer_line, ": no keepalive for ");
                mmgr_line_decimal(&buffer_line, silence / RUN_MILLION, 1u);
                mmgr_line_put(&buffer_line, ".");
                mmgr_line_decimal(&buffer_line, (silence % RUN_MILLION) / RUN_THOUSAND, 3u);
                mmgr_line_put(&buffer_line, " s; the parent still locks its record, and is given until ");
                mmgr_line_decimal(&buffer_line, unresponsive / RUN_MILLION, 1u);
                mmgr_line_put(&buffer_line, " s");
                (void)mmgr_line_finish(&buffer_line);
            }
            run_log(records, entry);
            looked = 1;
        }
    }
    if (orphaned)
    {
        const unsigned long long silence = run_now() - seen_at;
        const unsigned long long forced = run_end_command(&child, RUN_GRACE_MICROSECONDS);
        cpu = run_child_cpu(&child, cpu);
        const int code = run_finish(&child);
        run_child_write(records, "orphaned", self, cpu, run_now() - began, 1, code);
        {
            VerbaLinea buffer_line = mmgr_line_over(entry, EMBED_SIZEOF(entry));
            mmgr_line_put(&buffer_line, "child ");
            mmgr_line_decimal(&buffer_line, self, 1u);
            mmgr_line_put(&buffer_line, ": its parent ");
            mmgr_line_put(&buffer_line, alive ? "locks its record but is not responding" : "is gone");
            mmgr_line_put(&buffer_line, ", with no keepalive for ");
            mmgr_line_decimal(&buffer_line, silence / RUN_MILLION, 1u);
            mmgr_line_put(&buffer_line, ".");
            mmgr_line_decimal(&buffer_line, (silence % RUN_MILLION) / RUN_THOUSAND, 3u);
            mmgr_line_put(&buffer_line, " s; ");
            mmgr_line_put(&buffer_line, label);
            mmgr_line_put(&buffer_line, " was requested to end, ");
            mmgr_line_decimal(&buffer_line, forced, 1u);
            mmgr_line_put(&buffer_line, " of its processes ended by force, exit ");
            mmgr_line_decimal_signed(&buffer_line, code);
            mmgr_line_put(&buffer_line, ". The parent may relaunch or resume it");
            (void)mmgr_line_finish(&buffer_line);
        }
        run_log(records, entry);
        return RUN_ORPHANED;
    }
    const int code = run_finish(&child);
    run_child_write(records, "ended", self, cpu, run_now() - began, 1, code);
    {
        VerbaLinea buffer_line = mmgr_line_over(entry, EMBED_SIZEOF(entry));
        mmgr_line_put(&buffer_line, "child ");
        mmgr_line_decimal(&buffer_line, self, 1u);
        mmgr_line_put(&buffer_line, ": ");
        mmgr_line_put(&buffer_line, label);
        mmgr_line_put(&buffer_line, " ended, exit ");
        mmgr_line_decimal_signed(&buffer_line, code);
        mmgr_line_put(&buffer_line, ", after ");
        mmgr_line_decimal(&buffer_line, cpu / RUN_MILLION, 1u);
        mmgr_line_put(&buffer_line, ".");
        mmgr_line_decimal(&buffer_line, (cpu % RUN_MILLION) / RUN_THOUSAND, 3u);
        mmgr_line_put(&buffer_line, " s of processor time");
        (void)mmgr_line_finish(&buffer_line);
    }
    run_log(records, entry);
    return code;
}

// The command started through the platform's programs, below normal and on the processors of `mask`, with the input,
// the output and the errors of this process. It waits until run_record_launched records its pid, and then it runs. Its
// job on Windows and its tree on Linux are what its processor time counts
int run_start(PlatformProgram *child, char *const *words, int count, unsigned long long affinity, RunChannel *channel)
{
    (void)count;
    char why[ENGINE_PATH_CAPACITY];
    VerbaLinea err_msg = mmgr_line_over(why, EMBED_SIZEOF(why));
    // The command's words are a program's, which it runs and writes to none of. The command's whole tree ends with
    // this process, however this process ends, and no process of the job outlives it but the system's daemon
    const PlatformStart start = {.words = (const char *const *)words,
                                 .priority = PLATFORM_PRIORITY_GUEST,
                                 .output = PLATFORM_OUTPUT_OWN,
                                 .input_own = 1,
                                 .suspended = 1,
                                 .found_on_path = 1,
                                 .ends_with_starter = 1,
                                 .processor_mask = affinity,
                                 .err_msg = &err_msg};
    if (!platform_program_started(&start, child))
    {
        return 0;
    }
    unsigned long long measured = 0ULL;
    if (!platform_program_processor_time(child, &measured))
    {
        run_unmeasured_noted();
    }
    // the record takes a watched command's pid before it runs, and its child reads that this process launched it
    run_record_launched(channel, child->id);
    platform_program_resumed(child);
    run_interrupts_passed();
    return 1;
}

// 1 once the command ended, within `microseconds` at most. It stays unreaped, and the last reading of its tree still
// counts its own ticks
int run_ended(const PlatformProgram *child, unsigned long long microseconds)
{
    return platform_program_ended_within(child, microseconds);
}

// the command's end waited for and its exit code read, 128 and the signal's number where a signal ended it, and the
// command let go
int run_finish(PlatformProgram *child)
{
    PlatformEnding ending = {0, 0ULL};
    const int read = platform_program_ending(child, &ending);
    platform_program_closed(child);
    if (!read)
    {
        return RUN_FAILED;
    }
    // an exit code goes on whole, and a shell reads its low byte. A signal's number is small and positive
    return ending.signaled ? (128 + (int)ending.code) : (int)ending.code;
}

int run_cpu(const PlatformProgram *child, unsigned long long *microseconds)
{
    return platform_program_processor_time(child, microseconds);
}

// the command's tree asked to end, and the rest of it after the grace ended by force: the count ended by force
unsigned long long run_end_command(PlatformProgram *child, unsigned long long grace)
{
    return platform_program_tree_stopped(child, grace, (unsigned int)RUN_ORPHANED);
}
