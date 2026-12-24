// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// recording_replay.c: where the replay goes and what it stops at. That is a step forward or back, a stop at a
// breakpoint or a raise, and a frame's last step. Also the reported stop, the paths that it compares, and a frame as a
// stack frame
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/command_line/command_line_base.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/toolchains/toolchains.h"
#include "../tests/test_runs.h"
#include "recording.h"

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"

typedef struct CliRecordingDapCtx CliRecordingDapCtx;
typedef struct CliRecordingAtCtx CliRecordingAtCtx;
typedef struct CliRecordingSerialCtx CliRecordingSerialCtx;
typedef struct CliRecordingDapJsonCtx CliRecordingDapJsonCtx;
typedef struct CliRecordingAtFramesCtx CliRecordingAtFramesCtx;
typedef struct CliRecordingSerialStepCtx CliRecordingSerialStepCtx;
typedef struct CliRecordingJsonCtx CliRecordingJsonCtx;
typedef struct CliRecordingCtx CliRecordingCtx;
typedef struct CliRecordingRelativeCtx CliRecordingRelativeCtx;
typedef struct CliRecordingHowCtx CliRecordingHowCtx;
typedef struct CliRecordingPathCtx CliRecordingPathCtx;
typedef struct CliRecordingDapReasonCtx CliRecordingDapReasonCtx;
typedef struct CliRecordingIndexCtx CliRecordingIndexCtx;

// the threads whose stacks the code follows as it reads a recorded run, and the depth of each. Also the files and lines
// that breakpoints go at, and the max bytes of one name read out of the recorded run. Also no step: a frame's last step
// where it has none, and a step requested that is none
#define CLI_RECORDING_THREADS 256u
#define CLI_RECORDING_DEPTH 4096u
#define CLI_RECORDING_BREAK_FILES 256u
#define CLI_RECORDING_BREAK_LINES 4096u
#define CLI_RECORDING_NAME_BYTES 4096u
#define CLI_RECORDING_NO_STEP 0xffffffffu

// A step of the recorded run: where its line record starts in the run's text, its frame, its line, and the depth of
// its frame
typedef struct
{
    unsigned long long record;
    unsigned int frame;
    unsigned int line;
    unsigned int depth;
} CliRecordedStep;

// A frame that the recorded run saw: its function's name in the names, its file, the frame that called it, and its
// thread. Also where its steps start in the steps by frame, and how many it has
typedef struct
{
    unsigned int name;
    unsigned int file;
    unsigned int parent;
    unsigned int thread;
    unsigned int first;
    unsigned int count;
    unsigned int last;
    int seen;
} CliRecordedFrame;

// An exception raised: the step that raised it, and its type and message in the names
typedef struct
{
    unsigned int step;
    unsigned int type;
    unsigned int message;
} CliRecordedRaise;

// A recorded run, read from the recorder's lines in its file: its steps, its frames by number, and its steps by frame.
// Also its files, threads and raises, the names they take, and the lines that the code read them from. Also the
// program's exit code, and whether the recorder stopped short of the run's end
//
// The steps, frames, steps by frame, files, threads, raises, names and the text are parts of one movable cell, `cell`,
// that the replay owns. Each part is at its place from the cell's start. The code sizes each by a count of the file's
// lines by type before it reads them. It gives the cell back with the recorded run. Each part's `max` is what the count
// found. The text's lines end with zero bytes, and each is one text at the place that its step names
typedef struct
{
    char path[PATH_MAX_LEN];
    const CarcerMovableEntry *cell;
    unsigned long long text_at;
    unsigned long long size;
    unsigned long long steps_at;
    unsigned int step_count;
    unsigned int step_max;
    unsigned long long frames_at;
    unsigned int frame_max;
    unsigned long long by_frame_at;
    unsigned long long files_at;
    unsigned int file_count;
    unsigned int file_max;
    unsigned long long thread_ids_at;
    unsigned long long thread_names_at;
    unsigned int thread_count;
    unsigned int thread_max;
    unsigned long long raised_at;
    unsigned int raised_count;
    unsigned int raised_max;
    unsigned long long names_at;
    unsigned int used;
    unsigned long long names_max;
    int has_code;
    long long code;
    int cut;
} CliRecording;

// A value a frame's name contains as a step was about to run, the name and the value in a capacity of their own
typedef struct
{
    char name[256];
    char value[2048];
    int has;
} CliRecordedValue;

// Where the replay is and what it stops at: the tree, the program, its Python, the recorded run, and the step. Also the
// breakpoints by file, and whether it stops at raises
typedef struct
{
    char root[PATH_MAX_LEN];
    char program[PATH_MAX_LEN];
    char python[PATH_MAX_LEN];
    CliRecording recording;
    unsigned int at;
    char break_files[CLI_RECORDING_BREAK_FILES][PATH_MAX_LEN];
    unsigned int break_lines[CLI_RECORDING_BREAK_FILES][CLI_RECORDING_BREAK_LINES];
    unsigned int break_count[CLI_RECORDING_BREAK_FILES];
    unsigned int break_file_count;
    int on_raised;
} CliReplay;

// the replay made ready where it is not: 1 (recording_replay.c)
static int cli_replay_lock(void);

// the shim a recorded run runs under: its out file, the tree's folder, the program, then the program's words
// (recording_replay.c)
static const char s_cli_recording_shim[] =
    "\n"
    "import json, os, reprlib, runpy, sys, threading, traceback\n"
    "out, root, program, words = sys.argv[1], os.path.normcase(os.path.abspath(sys.argv[2])), sys.argv[3], "
    "sys.argv[4:]\n"
    "MAX = 2000000\n"
    "displayed = reprlib.Repr()\n"
    "displayed.maxstring = displayed.maxother = 160\n"
    "displayed.maxlist = displayed.maxtuple = displayed.maxset = displayed.maxfrozenset = displayed.maxdict = "
    "displayed.maxdeque = "
    "displayed.maxarray = 16\n"
    "displayed.maxlevel = 4\n"
    "known = {}\n"
    "def ours(name):\n"
    "    if name not in known:\n"
    "        full = os.path.normcase(os.path.abspath(name))\n"
    "        known[name] = not name.startswith(\"<\") and os.path.isfile(name) and full.startswith(root + os.sep) and "
    "not any(part in full.split(os.sep) for part in (\"site-packages\", \".venv\", \"venv\", \"__pycache__\"))\n"
    "    return known[name]\n"
    "handle = open(out, \"w\", encoding=\"utf-8\")\n"
    "lock = threading.Lock()\n"
    "files, serials, previous, threads = {}, {}, {}, {}\n"
    "state = {\"serial\": 0, \"count\": 0, \"on\": True}\n"
    "quiet = (type(sys), type(ours), type, type(len))\n"
    "def write(item):\n"
    "    handle.write(json.dumps(item, separators=(\",\", \":\")) + \"\\n\")\n"
    "def file_of(name):\n"
    "    if name not in files:\n"
    "        files[name] = len(files)\n"
    "        write([\"file\", files[name], os.path.relpath(name, root)])\n"
    "    return files[name]\n"
    "def thread_of():\n"
    "    ident = threading.get_ident()\n"
    "    if ident not in threads:\n"
    "        threads[ident] = len(threads) + 1\n"
    "        write([\"thread\", threads[ident], threading.current_thread().name])\n"
    "    return threads[ident]\n"
    "def values(frame):\n"
    "    found = {}\n"
    "    for name, value in list(frame.f_locals.items()):\n"
    "        if name.startswith(\"__\") or isinstance(value, quiet):\n"
    "            continue\n"
    "        try:\n"
    "            found[name] = displayed.repr(value)\n"
    "        except Exception as error:\n"
    "            found[name] = \"<\" + type(error).__name__ + \">\"\n"
    "    return found\n"
    "def started(frame):\n"
    "    caller = frame.f_back\n"
    "    while caller is not None and caller not in serials:\n"
    "        caller = caller.f_back\n"
    "    if frame not in serials:\n"
    "        state[\"serial\"] += 1\n"
    "        serials[frame] = state[\"serial\"]\n"
    "    write([\"call\", serials[frame], serials.get(caller, 0) if caller is not None else 0, "
    "file_of(frame.f_code.co_filename), frame.f_code.co_qualname if hasattr(frame.f_code, \"co_qualname\") else "
    "frame.f_code.co_name, thread_of()])\n"
    "def stepped(frame, line):\n"
    "    if frame not in serials:\n"
    "        started(frame)\n"
    "    serial = serials[frame]\n"
    "    now = values(frame)\n"
    "    before = previous.get(serial, {})\n"
    "    changed = {name: text for name, text in now.items() if before.get(name) != text}\n"
    "    gone = [name for name in before if name not in now]\n"
    "    previous[serial] = now\n"
    "    write([\"line\", serial, line, changed, gone])\n"
    "    state[\"count\"] += 1\n"
    "    if state[\"count\"] >= MAX:\n"
    "        state[\"on\"] = False\n"
    "        write([\"cut\", state[\"count\"]])\n"
    "        stop()\n"
    "def left(frame, value, ended):\n"
    "    serial = serials.get(frame)\n"
    "    if serial is None:\n"
    "        return\n"
    "    try:\n"
    "        text = displayed.repr(value)\n"
    "    except Exception as error:\n"
    "        text = \"<\" + type(error).__name__ + \">\"\n"
    "    write([\"return\", serial, text])\n"
    "    if ended:\n"
    "        serials.pop(frame, None)\n"
    "        previous.pop(serial, None)\n"
    "def raised(frame, error):\n"
    "    serial = serials.get(frame)\n"
    "    if serial is not None:\n"
    "        write([\"raise\", serial, frame.f_lineno, type(error).__name__, str(error)[:400]])\n"
    "if hasattr(sys, \"monitoring\"):\n"
    "    watch = sys.monitoring\n"
    "    tool = watch.DEBUGGER_ID\n"
    "    watch.use_tool_id(tool, \"orior\")\n"
    "    events = watch.events\n"
    "    def frame_of(code):\n"
    "        frame = sys._getframe(2)\n"
    "        while frame is not None and frame.f_code is not code:\n"
    "            frame = frame.f_back\n"
    "        return frame\n"
    "    def on_start(code, offset):\n"
    "        if not ours(code.co_filename):\n"
    "            return watch.DISABLE\n"
    "        with lock:\n"
    "            if state[\"on\"]:\n"
    "                frame = frame_of(code)\n"
    "                if frame is not None:\n"
    "                    started(frame)\n"
    "    def on_line(code, line):\n"
    "        if not ours(code.co_filename):\n"
    "            return watch.DISABLE\n"
    "        with lock:\n"
    "            if state[\"on\"]:\n"
    "                frame = frame_of(code)\n"
    "                if frame is not None:\n"
    "                    stepped(frame, line)\n"
    "    def on_return(code, offset, value):\n"
    "        if not ours(code.co_filename):\n"
    "            return watch.DISABLE\n"
    "        with lock:\n"
    "            if state[\"on\"]:\n"
    "                frame = frame_of(code)\n"
    "                if frame is not None:\n"
    "                    left(frame, value, True)\n"
    "    def on_yield(code, offset, value):\n"
    "        if not ours(code.co_filename):\n"
    "            return watch.DISABLE\n"
    "        with lock:\n"
    "            if state[\"on\"]:\n"
    "                frame = frame_of(code)\n"
    "                if frame is not None:\n"
    "                    left(frame, value, False)\n"
    "    def on_raise(code, offset, error):\n"
    "        if ours(code.co_filename):\n"
    "            with lock:\n"
    "                if state[\"on\"]:\n"
    "                    frame = frame_of(code)\n"
    "                    if frame is not None:\n"
    "                        raised(frame, error)\n"
    "    def on_unwind(code, offset, error):\n"
    "        if ours(code.co_filename):\n"
    "            with lock:\n"
    "                if state[\"on\"]:\n"
    "                    frame = frame_of(code)\n"
    "                    if frame is not None:\n"
    "                        left(frame, error, True)\n"
    "    watch.register_callback(tool, events.PY_START, on_start)\n"
    "    watch.register_callback(tool, events.PY_RESUME, on_start)\n"
    "    watch.register_callback(tool, events.LINE, on_line)\n"
    "    watch.register_callback(tool, events.PY_RETURN, on_return)\n"
    "    watch.register_callback(tool, events.PY_YIELD, on_yield)\n"
    "    watch.register_callback(tool, events.RAISE, on_raise)\n"
    "    watch.register_callback(tool, events.PY_UNWIND, on_unwind)\n"
    "    watch.set_events(tool, events.PY_START | events.PY_RESUME | events.LINE | events.PY_RETURN | events.PY_YIELD "
    "| events.RAISE | events.PY_UNWIND)\n"
    "    def stop():\n"
    "        watch.set_events(tool, 0)\n"
    "else:\n"
    "    def trace(frame, event, arg):\n"
    "        if not ours(frame.f_code.co_filename):\n"
    "            return None\n"
    "        with lock:\n"
    "            if state[\"on\"]:\n"
    "                started(frame)\n"
    "        def lines(frame, event, arg):\n"
    "            with lock:\n"
    "                if not state[\"on\"]:\n"
    "                    return None\n"
    "                if event == \"line\":\n"
    "                    stepped(frame, frame.f_lineno)\n"
    "                elif event == \"return\":\n"
    "                    left(frame, arg, True)\n"
    "                elif event == \"exception\":\n"
    "                    raised(frame, arg[1])\n"
    "            return lines\n"
    "        return lines\n"
    "    sys.settrace(trace)\n"
    "    threading.settrace(trace)\n"
    "    def stop():\n"
    "        sys.settrace(None)\n"
    "        threading.settrace(None)\n"
    "sys.argv = [program] + words\n"
    "sys.path.insert(0, os.path.dirname(os.path.abspath(program)))\n"
    "code = 0\n"
    "try:\n"
    "    runpy.run_path(program, run_name=\"__main__\")\n"
    "except SystemExit as leaving:\n"
    "    code = leaving.code if isinstance(leaving.code, int) else (0 if leaving.code is None else 1)\n"
    "except BaseException:\n"
    "    traceback.print_exc()\n"
    "    code = 1\n"
    "with lock:\n"
    "    state[\"on\"] = False\n"
    "    stop()\n"
    "    write([\"end\", code])\n"
    "    handle.close()\n"
    "sys.stdout.flush()\n"
    "os._exit(code)\n";

// the run that the recorder wrote at `path`, read into the replay's. Its cell keeps its file's lines
// (recording_replay.c)
static void cli_recording_read(const CliRecordingPathCtx *args);
// the recorded run let go (recording_replay.c)
static void cli_recording_let_go(void);
// the name at place `at` of its names, copied into `name_out`, sized `name_capacity`, cut where it is longer. Returns
// `name_out` (recording_replay.c)
static const char *cli_recording_name(const CliRecordingAtFramesCtx *args);
// the recorded run's step at `index`, read out of its cell, zero where it has no cell
// (recording_replay.c)
static CliRecordedStep cli_recording_step(const CliRecordingIndexCtx *args);
// the recorded run's frame at `index`, read the same way (recording_replay.c)
static CliRecordedFrame cli_recording_frame(const CliRecordingIndexCtx *args);
// the recorded run's step by frame at `index`, read the same way (recording_replay.c)
static unsigned int cli_recording_by_frame(const CliRecordingIndexCtx *args);
// the place of the name of the recorded run's file at `index`, read the same way (recording_replay.c)
static unsigned int cli_recording_file(const CliRecordingIndexCtx *args);
// the id of the recorded run's thread at `index`, read the same way (recording_replay.c)
static unsigned long long cli_recording_thread_id(const CliRecordingIndexCtx *args);
// the place of the name of the recorded run's thread at `index`, read the same way (recording_replay.c)
static unsigned int cli_recording_thread_name(const CliRecordingIndexCtx *args);
// the recorded run's raise at `index`, read the same way (recording_replay.c)
static CliRecordedRaise cli_recording_raise(const CliRecordingIndexCtx *args);
// the line record that starts at byte `at` of the recorded run, read into `json`, a tree sized to it in a cell of the
// call's own. The caller gives the cell back with g_platform_guard->buf_release. The record's array goes
// into `record`, JSON_NONE where it is none (recording_replay.c)
static void cli_recording_record(const CliRecordingCtx *args);
// the last step of frame `serial` at or before step `at`, CLI_RECORDING_NO_STEP for none (recording_replay.c)
static unsigned int cli_recording_last_get(const CliRecordingAtCtx *args);
// the values of frame `serial`'s names as step `at` was about to run, by name, `max` of them at max. They are in a cell
// of their count into `reserved`, which g_platform_guard->buf_release gives back. Returns their count
// (recording_replay.c)
static unsigned int cli_recording_values(const CliRecordingAtCtx *args);
// the frames at step `at`, the innermost first, each frame's number and the step of its line then. Returns their count
// (recording_replay.c)
static unsigned int cli_recording_stack(const CliRecordingAtFramesCtx *args);
// each step where `name` of frame `serial` took a new value, with the line that gave it and the value, passed to `each`
// (recording_replay.c)
static void cli_recording_history(const CliRecordingSerialCtx *args);

// the run that the replay records, ended where it goes on (recording_replay.c)
static void cli_recording_run_kill(void);
// the same, and then the call waits until its readers end (recording_replay.c)
static void cli_recording_run_end(void);
// the program run under the shim, with its output sent to the client by `dap` as it comes. The code passes the
// recorded run to `dap` as the run ends. 1, or 0 with why given. An earlier run that the replay records ends first
// (recording_replay.c)
static int cli_recording_run(const CliRecordingDapCtx *args);
// the recorded run that the message `message` of `json` names, read, and what it holds sent. The replay stops at its
// first stop (recording_replay.c)
static void cli_recording_on_record(const CliRecordingDapJsonCtx *args);

// the answer to `command` with the `arguments` node of `json`, each event it sends the client sent by `dap`, written
// into `body` as JSON: 1, or 0 with why given (recording_replay.c)
static int cli_replay_answer(const CliRecordingDapCtx *args);

// the stop at `reason`, reported to the client (recording_replay.c)
static void cli_replay_stopped_send(const CliRecordingDapReasonCtx *args);
// whether a step is at a breakpoint (recording_replay.c)
static int cli_replay_at_breakpoint(const CliRecordingSerialStepCtx *args);
// whether a step is at a raise, where raises stop the replay (recording_replay.c)
static int cli_replay_at_raise(const CliRecordingSerialStepCtx *args);
// a path as the replay compares it, into `key` (recording_replay.c)
static void cli_replay_key(const CliRecordingPathCtx *args);
// the full path of tree path `relative`, into `full` (recording_replay.c)
static void cli_replay_full(const CliRecordingRelativeCtx *args);
// the tree path of frame `serial`'s file, into `path_out`, sized PATH_MAX_LEN, `""` where the recorded run saw
// none. Returns `path_out` (recording_replay.c)
static const char *cli_replay_file_get(const CliRecordingSerialStepCtx *args);
// the thread of a step, 0 where it names none (recording_replay.c)
static unsigned int cli_replay_thread_get(const CliRecordingSerialStepCtx *args);
// the thread that the replay is on (recording_replay.c)
static unsigned int cli_replay_thread(void);
// where `how` goes from the step that the replay is at, into `step`, and why it stops there (recording_replay.c)
static const char *cli_replay_go(const CliRecordingHowCtx *args);
// frame `serial`, written as a stack frame at `step` (recording_replay.c)
static void cli_replay_frame_write(const CliRecordingSerialStepCtx *args);
// whether node `id` of `json` is a whole number from 0 below 2^63, with it into `value` (recording_replay.c)
static int cli_replay_integer(const CliRecordingJsonCtx *args);
// the frame that `id` names, or the innermost where it names none or one that is not there (recording_replay.c)
static unsigned int cli_replay_frame_get(const CliRecordingJsonCtx *args);

struct CliRecordingDapCtx
{
    Dap *dap;
    VerbaLinea *err_msg;
    const Json *json;
    const char *command;
    unsigned int arguments;
    VerbaLinea *body;
};

struct CliRecordingAtCtx
{
    unsigned int at;
    unsigned int serial;
    CliRecordedValue **reserved;
    unsigned int max;
    const CellOwner *owner;
};

struct CliRecordingSerialCtx
{
    unsigned int serial;
    const char *name;
    void (*each)(const EachStepLineValueCfg *args);
    void *context;
};

struct CliRecordingDapJsonCtx
{
    Dap *dap;
    const Json *json;
    unsigned int message;
};

struct CliRecordingAtFramesCtx
{
    unsigned int at;
    unsigned int (*frames)[2];
    unsigned int capacity;
    char *name_out;
    unsigned long long name_capacity;
};

struct CliRecordingSerialStepCtx
{
    unsigned int serial;
    unsigned int step;
    VerbaLinea *out;
    char *path_out;
};

struct CliRecordingIndexCtx
{
    unsigned int index;
};

struct CliRecordingJsonCtx
{
    const Json *json;
    unsigned int id;
    unsigned long long *value;
};

struct CliRecordingCtx
{
    unsigned long long at_u64;
    unsigned int *record;
    Json *json;
};

struct CliRecordingRelativeCtx
{
    const char *relative;
    char *full;
};

struct CliRecordingHowCtx
{
    const char *how;
    unsigned int *step_pointer;
};

struct CliRecordingPathCtx
{
    const char *path;
    char *key;
};

struct CliRecordingDapReasonCtx
{
    Dap *dap;
    const char *reason;
};

typedef struct
{
    void (*read)(const CliRecordingPathCtx *args);
    void (*replay_key)(const CliRecordingPathCtx *args);
} CliRecordingPathNs;
EMBED_TABLE_LAYOUT(CliRecordingPathNs, read, replay_key);
EMBED_TABLE_STORAGE CliRecordingPathNs cli_recording_path_internal EMBED_UNUSED = {
    .read = cli_recording_read,
    .replay_key = cli_replay_key,
};

typedef struct
{
    const char *(*name)(const CliRecordingAtFramesCtx *args);
    unsigned int (*stack)(const CliRecordingAtFramesCtx *args);
} CliRecordingAtFramesNs;
EMBED_TABLE_LAYOUT(CliRecordingAtFramesNs, name, stack);
EMBED_TABLE_STORAGE CliRecordingAtFramesNs cli_recording_at_frames_internal EMBED_UNUSED = {
    .name = cli_recording_name,
    .stack = cli_recording_stack,
};

typedef struct
{
    void (*record)(const CliRecordingCtx *args);
} CliRecordingNsTable;
EMBED_TABLE_LAYOUT(CliRecordingNsTable, record);
EMBED_TABLE_STORAGE CliRecordingNsTable cli_recording_internal EMBED_UNUSED = {
    .record = cli_recording_record,
};

typedef struct
{
    CliRecordedStep (*step)(const CliRecordingIndexCtx *args);
    CliRecordedFrame (*frame)(const CliRecordingIndexCtx *args);
    unsigned int (*by_frame)(const CliRecordingIndexCtx *args);
    unsigned int (*file)(const CliRecordingIndexCtx *args);
    unsigned long long (*thread_id)(const CliRecordingIndexCtx *args);
    unsigned int (*thread_name)(const CliRecordingIndexCtx *args);
    CliRecordedRaise (*raise)(const CliRecordingIndexCtx *args);
} CliRecordingIndexNs;
EMBED_TABLE_LAYOUT(CliRecordingIndexNs, step, frame, by_frame, file, thread_id, thread_name, raise);
EMBED_TABLE_STORAGE CliRecordingIndexNs cli_recording_index_internal EMBED_UNUSED = {
    .step = cli_recording_step,
    .frame = cli_recording_frame,
    .by_frame = cli_recording_by_frame,
    .file = cli_recording_file,
    .thread_id = cli_recording_thread_id,
    .thread_name = cli_recording_thread_name,
    .raise = cli_recording_raise,
};

typedef struct
{
    unsigned int (*last_get)(const CliRecordingAtCtx *args);
    unsigned int (*values)(const CliRecordingAtCtx *args);
} CliRecordingAtNs;
EMBED_TABLE_LAYOUT(CliRecordingAtNs, last_get, values);
EMBED_TABLE_STORAGE CliRecordingAtNs cli_recording_at_internal EMBED_UNUSED = {
    .last_get = cli_recording_last_get,
    .values = cli_recording_values,
};

typedef struct
{
    void (*history)(const CliRecordingSerialCtx *args);
} CliRecordingSerialNs;
EMBED_TABLE_LAYOUT(CliRecordingSerialNs, history);
EMBED_TABLE_STORAGE CliRecordingSerialNs cli_recording_serial_internal EMBED_UNUSED = {
    .history = cli_recording_history,
};

typedef struct
{
    int (*run)(const CliRecordingDapCtx *args);
    int (*replay_answer)(const CliRecordingDapCtx *args);
} CliRecordingDapNs;
EMBED_TABLE_LAYOUT(CliRecordingDapNs, run, replay_answer);
EMBED_TABLE_STORAGE CliRecordingDapNs cli_recording_dap_internal EMBED_UNUSED = {
    .run = cli_recording_run,
    .replay_answer = cli_replay_answer,
};

typedef struct
{
    void (*record)(const CliRecordingDapJsonCtx *args);
} CliRecordingDapJsonNs;
EMBED_TABLE_LAYOUT(CliRecordingDapJsonNs, record);
EMBED_TABLE_STORAGE CliRecordingDapJsonNs cli_recording_dap_json_internal EMBED_UNUSED = {
    .record = cli_recording_on_record,
};

typedef struct
{
    void (*replay_stopped_send)(const CliRecordingDapReasonCtx *args);
} CliRecordingDapReasonNs;
EMBED_TABLE_LAYOUT(CliRecordingDapReasonNs, replay_stopped_send);
EMBED_TABLE_STORAGE CliRecordingDapReasonNs cli_recording_dap_reason_internal EMBED_UNUSED = {
    .replay_stopped_send = cli_replay_stopped_send,
};

typedef struct
{
    int (*replay_at_breakpoint)(const CliRecordingSerialStepCtx *args);
    int (*replay_at_raise)(const CliRecordingSerialStepCtx *args);
    const char *(*replay_file_get)(const CliRecordingSerialStepCtx *args);
    unsigned int (*replay_thread_get)(const CliRecordingSerialStepCtx *args);
    void (*replay_frame_write)(const CliRecordingSerialStepCtx *args);
} CliRecordingSerialStepNs;
EMBED_TABLE_LAYOUT(CliRecordingSerialStepNs, replay_at_breakpoint, replay_at_raise, replay_file_get, replay_thread_get,
                   replay_frame_write);
EMBED_TABLE_STORAGE CliRecordingSerialStepNs cli_recording_serial_step_internal EMBED_UNUSED = {
    .replay_at_breakpoint = cli_replay_at_breakpoint,
    .replay_at_raise = cli_replay_at_raise,
    .replay_file_get = cli_replay_file_get,
    .replay_thread_get = cli_replay_thread_get,
    .replay_frame_write = cli_replay_frame_write,
};

typedef struct
{
    void (*replay_full)(const CliRecordingRelativeCtx *args);
} CliRecordingRelativeNs;
EMBED_TABLE_LAYOUT(CliRecordingRelativeNs, replay_full);
EMBED_TABLE_STORAGE CliRecordingRelativeNs cli_recording_relative_internal EMBED_UNUSED = {
    .replay_full = cli_replay_full,
};

typedef struct
{
    const char *(*replay_go)(const CliRecordingHowCtx *args);
} CliRecordingHowNs;
EMBED_TABLE_LAYOUT(CliRecordingHowNs, replay_go);
EMBED_TABLE_STORAGE CliRecordingHowNs cli_recording_how_internal EMBED_UNUSED = {
    .replay_go = cli_replay_go,
};

typedef struct
{
    int (*replay_integer)(const CliRecordingJsonCtx *args);
    unsigned int (*replay_frame_get)(const CliRecordingJsonCtx *args);
} CliRecordingJsonNs;
EMBED_TABLE_LAYOUT(CliRecordingJsonNs, replay_integer, replay_frame_get);
EMBED_TABLE_STORAGE CliRecordingJsonNs cli_recording_json_internal EMBED_UNUSED = {
    .replay_integer = cli_replay_integer,
    .replay_frame_get = cli_replay_frame_get,
};

// the replay, one for the process, fixed outside the pool from the first replay begun or recorded run read
// (recording_replay.c)
static CliReplay *s_cli_replay;

// a path of the tree as the replay compares it: whole, with one type of slash, and without case on Windows, into `key`
static void cli_replay_key(const CliRecordingPathCtx *args)
{
    VerbaLinea out = {args->key, PATH_MAX_LEN, 0ULL};
    (void)EMBED_CALL(command_line_text_from.append_swap, TextFromCfg, .out = &out, .text = args->path, .from = '\\',
                     .to = '/');
    if (system_facts()->case_folded)
    {
        EMBED_CALL(text_size_from.lower, TextSizeFromCfg, .text_out = args->key, .size = out.at);
    }
    mmgr_line_finish(&out);
}

// the full path of the file at tree path `relative`, joined a part at a time, into `full`
static void cli_replay_full(const CliRecordingRelativeCtx *args)
{
    char joined[PATH_MAX_LEN];
    memor.cpy(
        &(MemoriaCfg){.dst = args->full,
                      .src = s_cli_replay->root,
                      .bytes = cellul.len(&(CatenaFinitaCfg){.src = s_cli_replay->root, .cap = POOL_BYTES}) + 1u});
    for (const char *part = args->relative; *part != '\0';)
    {
        const char *const slash = cellul.chr(&(CatenaFinitaCfg){.src = part, .cap = POOL_BYTES, .byte = '/'});
        const embed_word length = (slash != NULL) ? (embed_word)(slash - part)
                                                  : cellul.len(&(CatenaFinitaCfg){.src = part, .cap = POOL_BYTES});
        if (length > 0u)
        {
            char one[PATH_MAX_LEN];
            VerbaLinea line = {one, sizeof(one), 0ULL};
            mmgr_line_put_n(&line, part, length);
            mmgr_line_finish(&line);
            EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->full, .relative = one, .joined = joined);
            memor.cpy(&(MemoriaCfg){.dst = args->full, .src = joined, .bytes = PATH_MAX_LEN});
        }
        part += length + ((slash != NULL) ? 1u : 0u);
    }
}

// the tree path of the file that a frame's lines are in, into `path_out`, "" where the run's record names none
static const char *cli_replay_file_get(const CliRecordingSerialStepCtx *args)
{
    const CliRecording *const recording = &s_cli_replay->recording;
    char *const out = args->path_out;
    out[0] = '\0';
    if (args->serial >= recording->frame_max)
    {
        return out;
    }
    const CliRecordedFrame frame =
        EMBED_CALL(cli_recording_index_internal.frame, CliRecordingIndexCtx, .index = args->serial);
    if (frame.seen && (frame.file < recording->file_count))
    {
        (void)EMBED_CALL(cli_recording_at_frames_internal.name, CliRecordingAtFramesCtx,
                         .at = EMBED_CALL(cli_recording_index_internal.file, CliRecordingIndexCtx, .index = frame.file),
                         .name_out = out, .name_capacity = PATH_MAX_LEN);
    }
    return out;
}

// the thread that a step's frame ran on, 0 where the run's record names none
static unsigned int cli_replay_thread_get(const CliRecordingSerialStepCtx *args)
{
    const CliRecording *const recording = &s_cli_replay->recording;
    const unsigned int serial =
        EMBED_CALL(cli_recording_index_internal.step, CliRecordingIndexCtx, .index = args->step).frame;
    const CliRecordedFrame frame = (serial < recording->frame_max) ? EMBED_CALL(cli_recording_index_internal.frame,
                                                                                CliRecordingIndexCtx, .index = serial)
                                                                   : (CliRecordedFrame){0u, 0u, 0u, 0u, 0u, 0u, 0u, 0};
    return frame.seen ? frame.thread : 0u;
}

// the thread the replay is on
static unsigned int cli_replay_thread(void)
{
    return (s_cli_replay->recording.step_count == 0u) ? 1u
                                                      : EMBED_CALL(cli_recording_serial_step_internal.replay_thread_get,
                                                                   CliRecordingSerialStepCtx, .step = s_cli_replay->at);
}

static unsigned int cli_recording_last_get(const CliRecordingAtCtx *args)
{
    const CliRecording *const recording = &s_cli_replay->recording;
    if (args->serial >= recording->frame_max)
    {
        return CLI_RECORDING_NO_STEP;
    }
    const CliRecordedFrame frame =
        EMBED_CALL(cli_recording_index_internal.frame, CliRecordingIndexCtx, .index = args->serial);
    if (frame.count == 0u)
    {
        return CLI_RECORDING_NO_STEP;
    }
    unsigned int low = 0u;
    unsigned int high = frame.count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (EMBED_CALL(cli_recording_index_internal.by_frame, CliRecordingIndexCtx, .index = frame.first + middle) <=
            args->at)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return (low == 0u) ? CLI_RECORDING_NO_STEP
                       : EMBED_CALL(cli_recording_index_internal.by_frame, CliRecordingIndexCtx,
                                    .index = frame.first + low - 1u);
}

static int cli_replay_at_breakpoint(const CliRecordingSerialStepCtx *args)
{
    char full[PATH_MAX_LEN];
    char key[PATH_MAX_LEN];
    char file[PATH_MAX_LEN];
    const CliRecordedStep step =
        EMBED_CALL(cli_recording_index_internal.step, CliRecordingIndexCtx, .index = args->step);
    EMBED_CALL(cli_recording_relative_internal.replay_full, CliRecordingRelativeCtx,
               .relative = EMBED_CALL(cli_recording_serial_step_internal.replay_file_get, CliRecordingSerialStepCtx,
                                      .serial = step.frame, .path_out = file),
               .full = full);
    EMBED_CALL(cli_recording_path_internal.replay_key, CliRecordingPathCtx, .path = full, .key = key);
    for (unsigned int break_file = 0u; break_file < s_cli_replay->break_file_count; break_file += 1u)
    {
        if (!cellul.eq(
                &(CatenaFinitaCfg){.src = s_cli_replay->break_files[break_file], .other = key, .cap = POOL_BYTES}))
        {
            continue;
        }
        for (unsigned int at = 0u; at < s_cli_replay->break_count[break_file]; at += 1u)
        {
            if (s_cli_replay->break_lines[break_file][at] == step.line)
            {
                return 1;
            }
        }
    }
    return 0;
}

static int cli_replay_at_raise(const CliRecordingSerialStepCtx *args)
{
    for (unsigned int at = 0u; s_cli_replay->on_raised && (at < s_cli_replay->recording.raised_count); at += 1u)
    {
        if (EMBED_CALL(cli_recording_index_internal.raise, CliRecordingIndexCtx, .index = at).step == args->step)
        {
            return 1;
        }
    }
    return 0;
}

typedef struct
{
    unsigned int step;
} RecordingReplayCtx;
// whether a step stops a continue: at a breakpoint, or at a raise where raises stop the replay; and why
EMBED_INLINE int replay_stops(const RecordingReplayCtx *args)
{
    unsigned int step = args->step;
    return EMBED_CALL(cli_recording_serial_step_internal.replay_at_breakpoint, CliRecordingSerialStepCtx,
                      .step = step) ||
           EMBED_CALL(cli_recording_serial_step_internal.replay_at_raise, CliRecordingSerialStepCtx, .step = step);
}

EMBED_INLINE const char *replay_reason(const RecordingReplayCtx *args)
{
    unsigned int step = args->step;
    return (EMBED_CALL(cli_recording_serial_step_internal.replay_at_raise, CliRecordingSerialStepCtx, .step = step) &&
            !EMBED_CALL(cli_recording_serial_step_internal.replay_at_breakpoint, CliRecordingSerialStepCtx,
                        .step = step))
               ? "exception"
               : "breakpoint";
}

// where `how` goes from where the replay is into `step`, and the reason it stops there
static const char *cli_replay_go(const CliRecordingHowCtx *args)
{
    unsigned int *step = args->step_pointer;
    const unsigned int last = s_cli_replay->recording.step_count - 1u;
    const unsigned int here = s_cli_replay->at;
    const unsigned int thread =
        EMBED_CALL(cli_recording_serial_step_internal.replay_thread_get, CliRecordingSerialStepCtx, .step = here);
    const unsigned int depth = EMBED_CALL(cli_recording_index_internal.step, CliRecordingIndexCtx, .index = here).depth;
    const int forward = (cellul.eq(&(CatenaFinitaCfg){.src = args->how, .other = "continue", .cap = POOL_BYTES})) ||
                        (cellul.eq(&(CatenaFinitaCfg){.src = args->how, .other = "next", .cap = POOL_BYTES})) ||
                        (cellul.eq(&(CatenaFinitaCfg){.src = args->how, .other = "stepIn", .cap = POOL_BYTES})) ||
                        (cellul.eq(&(CatenaFinitaCfg){.src = args->how, .other = "stepOut", .cap = POOL_BYTES}));
    const int backward =
        (cellul.eq(&(CatenaFinitaCfg){.src = args->how, .other = "reverseContinue", .cap = POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = args->how, .other = "stepBack", .cap = POOL_BYTES}));
    if (!forward && !backward)
    {
        *step = here;
        return "pause";
    }
    const int continues =
        (cellul.eq(&(CatenaFinitaCfg){.src = args->how, .other = "continue", .cap = POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = args->how, .other = "reverseContinue", .cap = POOL_BYTES}));
    for (unsigned int one = forward ? here + 1u : here; forward ? (one <= last) : (one > 0u);
         one = forward ? one + 1u : one - 1u)
    {
        const unsigned int at = forward ? one : one - 1u;
        const int same = (EMBED_CALL(cli_recording_serial_step_internal.replay_thread_get, CliRecordingSerialStepCtx,
                                     .step = at) == thread);
        const unsigned int at_depth =
            EMBED_CALL(cli_recording_index_internal.step, CliRecordingIndexCtx, .index = at).depth;
        int hit;
        if (continues)
        {
            hit = EMBED_CALL(replay_stops, RecordingReplayCtx, .step = at);
        }
        else if (cellul.eq(&(CatenaFinitaCfg){.src = args->how, .other = "next", .cap = POOL_BYTES}))
        {
            hit = same && (at_depth <= depth);
        }
        else if (cellul.eq(&(CatenaFinitaCfg){.src = args->how, .other = "stepIn", .cap = POOL_BYTES}))
        {
            hit = same;
        }
        else if (cellul.eq(&(CatenaFinitaCfg){.src = args->how, .other = "stepOut", .cap = POOL_BYTES}))
        {
            hit = same && (at_depth < depth);
        }
        else
        {
            hit = same && (at_depth <= depth);
        }
        if (hit)
        {
            *step = at;
            return continues ? EMBED_CALL(replay_reason, RecordingReplayCtx, .step = at) : "step";
        }
    }
    *step = forward ? last : 0u;
    return forward ? "end" : "start";
}

static void cli_replay_stopped_send(const CliRecordingDapReasonCtx *args)
{
    Dap *dap = args->dap;
    char out_buf[1024];
    VerbaLinea out = {out_buf, sizeof(out_buf), 0ULL};
    const int bound = (cellul.eq(&(CatenaFinitaCfg){.src = args->reason, .other = "end", .cap = POOL_BYTES})) ||
                      (cellul.eq(&(CatenaFinitaCfg){.src = args->reason, .other = "start", .cap = POOL_BYTES}));
    mmgr_line_put(&out, "{\"type\":\"event\",\"event\":\"stopped\",\"body\":{\"reason\":\"");
    mmgr_line_put(&out, bound ? "step" : args->reason);
    mmgr_line_put(&out, "\",\"description\":\"");
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->reason, .other = "end", .cap = POOL_BYTES}))
    {
        mmgr_line_put(&out, command_line_message("recording-replay.end-recording"));
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->reason, .other = "start", .cap = POOL_BYTES}))
    {
        mmgr_line_put(&out, command_line_message("recording-replay.start-recording"));
    }
    else
    {
        mmgr_line_put(&out, "step ");
        mmgr_line_decimal(&out, (unsigned long long)s_cli_replay->at + 1ULL, 1u);
        mmgr_line_put(&out, " of ");
        mmgr_line_decimal(&out, s_cli_replay->recording.step_count, 1u);
    }
    mmgr_line_put(&out, "\",\"threadId\":");
    mmgr_line_decimal(&out, cli_replay_thread(), 1u);
    mmgr_line_put(&out, ",\"allThreadsStopped\":true}}");
    (void)EMBED_CALL(dap_message.send, DapMessageCfg, .dap = dap, .message = out.out, .size = out.at);
}

// a frame written as a stack frame, its line the step's, its source its file
static void cli_replay_frame_write(const CliRecordingSerialStepCtx *args)
{
    const CliRecording *const recording = &s_cli_replay->recording;
    const CliRecordedFrame frame =
        EMBED_CALL(cli_recording_index_internal.frame, CliRecordingIndexCtx, .index = args->serial);
    char full[PATH_MAX_LEN];
    char file[PATH_MAX_LEN];
    char name[CLI_RECORDING_NAME_BYTES];
    file[0] = '\0';
    name[0] = '\0';
    // a frame that the run's record did not see reads as one of file 0, as an emptied frame does
    if (frame.file < recording->file_count)
    {
        (void)EMBED_CALL(cli_recording_at_frames_internal.name, CliRecordingAtFramesCtx,
                         .at = EMBED_CALL(cli_recording_index_internal.file, CliRecordingIndexCtx, .index = frame.file),
                         .name_out = file, .name_capacity = sizeof(file));
    }
    EMBED_CALL(cli_recording_relative_internal.replay_full, CliRecordingRelativeCtx, .relative = file, .full = full);
    if (frame.seen)
    {
        (void)EMBED_CALL(cli_recording_at_frames_internal.name, CliRecordingAtFramesCtx, .at = frame.name,
                         .name_out = name, .name_capacity = sizeof(name));
    }
    mmgr_line_put(args->out, "{\"id\":");
    mmgr_line_decimal(args->out, args->serial, 1u);
    mmgr_line_put(args->out, ",\"name\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->out,
               .text_bytes = (const unsigned char *)name,
               .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}));
    mmgr_line_put(args->out, ",\"line\":");
    mmgr_line_decimal(
        args->out, EMBED_CALL(cli_recording_index_internal.step, CliRecordingIndexCtx, .index = args->step).line, 1u);
    mmgr_line_put(args->out, ",\"column\":1,\"source\":{\"name\":");
    embed_word end = cellul.len(&(CatenaFinitaCfg){.src = full, .cap = POOL_BYTES});
    embed_word start = end;
    start = (embed_word)EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = full, .at = start,
                                   .set = "/\\");
    if (start == end)
    {
        mmgr_line_put(args->out, "null");
    }
    else
    {
        EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->out,
                   .text_bytes = (const unsigned char *)full + start, .length = end - start);
    }
    mmgr_line_put(args->out, ",\"path\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->out,
               .text_bytes = (const unsigned char *)full,
               .length = cellul.len(&(CatenaFinitaCfg){.src = full, .cap = POOL_BYTES}));
    mmgr_line_put(args->out, "}}");
}

// the frames located at a step, each its number and the step of its line then
static unsigned int s_stack[512][2];

// whether node `id` of `json` is a whole number at least 0 and below 2^63, and it into `value`
static int cli_replay_integer(const CliRecordingJsonCtx *args)
{
    unsigned long long *value = args->value;
    const char *const text = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json,
                                        .node = args->id, .type = CFG_JSON_NUMBER)
                                 ? args->json->text + args->json->node[args->id].text
                                 : NULL;
    const unsigned long long length = (text != NULL) ? args->json->node[args->id].length : 0ULL;
    int whole = (length > 0ULL) && (length <= 19ULL);
    *value = 0ULL;
    unsigned long long at = 0ULL;
    while (whole && (at < length))
    {
        // Explicit cast reads the byte as its code point
        whole = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)text[at]});
        *value = (*value * 10ULL) + (unsigned long long)(text[at] - '0');
        at += 1ULL;
    }
    return whole && (*value <= 9223372036854775807ULL);
}

// the frame `id` names, a node of the request's arguments, or the innermost where it names none or one not located
static unsigned int cli_replay_frame_get(const CliRecordingJsonCtx *args)
{
    const unsigned int count = EMBED_CALL(cli_recording_at_frames_internal.stack, CliRecordingAtFramesCtx,
                                          .at = s_cli_replay->at, .frames = s_stack, .capacity = 512u);
    unsigned long long value = 0ULL;
    const int whole = EMBED_CALL(cli_recording_json_internal.replay_integer, CliRecordingJsonCtx, .json = args->json,
                                 .id = args->id, .value = &value);
    for (unsigned int at = 0u; whole && (at < count); at += 1u)
    {
        if (s_stack[at][0] == value)
        {
            return (unsigned int)value;
        }
    }
    return (count > 0u) ? s_stack[0][0] : 0u;
}

// A recorded run, read from the recorder's lines. The code lays its steps, frames, files, threads and
// raises in one movable cell that the replay owns, with the lines they came from. Also what the replay reads of it by
// index. That is a step, a frame, a step by frame, a file, a thread, a raise, a name and a line record

// The counts that a recorded run's lines give by their types, read off the text before the code reads the lines whole.
// That is the steps, and the frames by the largest number that a call or a line names. Also the files by the largest
// number that a file record names, the threads and the raises
typedef struct
{
    unsigned int steps;
    unsigned int frames;
    unsigned int files;
    unsigned int threads;
    unsigned int raises;
} ReadCounts;

// the max bytes of one line of the recorded run that the code reads
#define CLI_RECORDING_LINE_TEXT (1ULL << 20u)

// The tables of a recorded run during its read, in a cell of the read's own, with the text of the lines in another.
// That is each table's start, and where each stands from the cell's start, which the run's cell keeps. The code writes
// the tables and the text into the run's movable cell when the read ends
typedef struct
{
    unsigned char *cell;
    unsigned long long bytes;
    CliRecordedStep *steps;
    unsigned int *by_frame;
    CliRecordedFrame *frames;
    unsigned int *files;
    unsigned long long *thread_ids;
    unsigned int *thread_names;
    CliRecordedRaise *raised;
    char *names;
    char *text;
    unsigned long long size;
} ReadWork;

// each thread's stack of frames during the read of a recorded run, in a cell of its own of `s_capacities` frames. Also
// its depth, and whether it has one. The code gives each cell back once it read the run
static unsigned int *s_stacks[CLI_RECORDING_THREADS];
static unsigned int s_capacities[CLI_RECORDING_THREADS];
static unsigned int s_depths[CLI_RECORDING_THREADS];
static int s_has_stack[CLI_RECORDING_THREADS];

typedef struct
{
    const char *text;
    unsigned long long size;
    unsigned long long at;
    ReadCounts *counts;
    unsigned char **at_u8s;
    unsigned long long *part_at;
    unsigned long long bytes;
    CliRecording *recording;
    Json *json;
    unsigned int record;
    unsigned int at_u32;
    int slashed;
    const char *word_text;
    unsigned int thread;
    unsigned int serial;
    int *found;
    void *dst;
    unsigned long long offset;
    ReadWork *work;
} RecordingReadCtx;

// the `bytes` of the recorded run's cell at `offset`, read into `dst`, which stays zero where the run has no cell
EMBED_INLINE void part_read(const RecordingReadCtx *args)
{
    memor.set(&(MemoriaCfg){.dst = args->dst, .val = 0, .bytes = (embed_word)args->bytes});
    if (s_cli_replay->recording.cell != NULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_cli_replay->recording.cell, .offset = args->offset, .dst = args->dst, .bytes = args->bytes});
    }
}

static CliRecordedStep cli_recording_step(const CliRecordingIndexCtx *args)
{
    CliRecordedStep step;
    EMBED_CALL(part_read, RecordingReadCtx, .dst = &step, .bytes = sizeof(step),
               .offset = s_cli_replay->recording.steps_at + ((unsigned long long)args->index * sizeof(step)));
    return step;
}

static CliRecordedFrame cli_recording_frame(const CliRecordingIndexCtx *args)
{
    CliRecordedFrame frame;
    EMBED_CALL(part_read, RecordingReadCtx, .dst = &frame, .bytes = sizeof(frame),
               .offset = s_cli_replay->recording.frames_at + ((unsigned long long)args->index * sizeof(frame)));
    return frame;
}

static unsigned int cli_recording_by_frame(const CliRecordingIndexCtx *args)
{
    unsigned int step;
    EMBED_CALL(part_read, RecordingReadCtx, .dst = &step, .bytes = sizeof(step),
               .offset = s_cli_replay->recording.by_frame_at + ((unsigned long long)args->index * sizeof(step)));
    return step;
}

static unsigned int cli_recording_file(const CliRecordingIndexCtx *args)
{
    unsigned int name;
    EMBED_CALL(part_read, RecordingReadCtx, .dst = &name, .bytes = sizeof(name),
               .offset = s_cli_replay->recording.files_at + ((unsigned long long)args->index * sizeof(name)));
    return name;
}

static unsigned long long cli_recording_thread_id(const CliRecordingIndexCtx *args)
{
    unsigned long long id;
    EMBED_CALL(part_read, RecordingReadCtx, .dst = &id, .bytes = sizeof(id),
               .offset = s_cli_replay->recording.thread_ids_at + ((unsigned long long)args->index * sizeof(id)));
    return id;
}

static unsigned int cli_recording_thread_name(const CliRecordingIndexCtx *args)
{
    unsigned int name;
    EMBED_CALL(part_read, RecordingReadCtx, .dst = &name, .bytes = sizeof(name),
               .offset = s_cli_replay->recording.thread_names_at + ((unsigned long long)args->index * sizeof(name)));
    return name;
}

static CliRecordedRaise cli_recording_raise(const CliRecordingIndexCtx *args)
{
    CliRecordedRaise raised;
    EMBED_CALL(part_read, RecordingReadCtx, .dst = &raised, .bytes = sizeof(raised),
               .offset = s_cli_replay->recording.raised_at + ((unsigned long long)args->index * sizeof(raised)));
    return raised;
}

static const char *cli_recording_name(const CliRecordingAtFramesCtx *args)
{
    const CliRecording *const recording = &s_cli_replay->recording;
    char *const out = args->name_out;
    out[0] = '\0';
    if ((recording->cell == NULL) || (args->at >= recording->used) || (args->name_capacity == 0ULL))
    {
        return out;
    }
    const unsigned long long length = g_platform_guard->movable_buf_measure(
        &(CarcerMovableCfg){.cell = recording->cell, .offset = recording->names_at + args->at});
    const unsigned long long bytes = (length < args->name_capacity - 1ULL) ? length : args->name_capacity - 1ULL;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = recording->cell, .offset = recording->names_at + args->at, .dst = out, .bytes = bytes});
    out[bytes] = '\0';
    return out;
}

// the whole number written at `at` of `size` bytes of `text`, read up to its first character that is no digit. Returns
// the number, or all ones where the text holds none or it passes an unsigned int
EMBED_INLINE unsigned int read_digits(const RecordingReadCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned long long at = args->at;
    unsigned long long value = 0ULL;
    unsigned long long digits = 0ULL;
    unsigned long long end = at;
    value = EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = text, .at = at, .size = size, .end = &end);
    digits = end - at;
    return ((digits == 0ULL) || (value > 0xffffffffULL)) ? 0xffffffffu : (unsigned int)value;
}

// the counts of `size` bytes of `text`: each line's type is the word its array opens with, and the number after it
// where the type takes one
EMBED_INLINE void read_on_count(const RecordingReadCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    ReadCounts *counts = args->counts;
    static const char *const s_types[5] = {"[\"line\",", "[\"call\",", "[\"file\",", "[\"thread\",", "[\"raise\","};
    *counts = (ReadCounts){0u, 0u, 0u, 0u, 0u};
    for (unsigned long long at = 0ULL; at < size;)
    {
        const unsigned long long end =
            EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = text, .at = at, .size = size).stop;
        for (unsigned int type = 0u; type < 5u; type += 1u)
        {
            const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = s_types[type], .cap = POOL_BYTES});
            if ((end - at < length) ||
                (memor.cmp(&(MemoriaCfg){.src = text + at, .other = s_types[type], .bytes = (embed_word)length}) != 0))
            {
                continue;
            }
            const unsigned int number =
                EMBED_CALL(read_digits, RecordingReadCtx, .text = text, .size = end, .at = at + length);
            const unsigned int named = (number == 0xffffffffu) ? 0u : (number + 1u);
            counts->steps += (type == 0u) ? 1u : 0u;
            counts->frames = ((type <= 1u) && (named > counts->frames)) ? named : counts->frames;
            counts->files = ((type == 2u) && (named > counts->files)) ? named : counts->files;
            counts->threads += (type == 3u) ? 1u : 0u;
            counts->raises += (type == 4u) ? 1u : 0u;
            break;
        }
        at = end + 1ULL;
    }
}

// the next part of the work cell, `bytes` long, taken from `*at`, with its start on a word's boundary. Its place from
// the cell's start goes into `*part_at`. Returns its start
EMBED_INLINE void *read_part(const RecordingReadCtx *args)
{
    unsigned char **at = args->at_u8s;
    void *const part = *at;
    *args->part_at = (unsigned long long)(*at - args->work->cell);
    *at += (args->bytes + 7ULL) & ~7ULL;
    return part;
}

// the work cell taken for the counts of its `size` bytes of `text`, with its parts set into it. The frames and files
// are zero, and the names are one empty name. The code keeps each part's place on the recorded run. Returns 1, or 0
// with no tables in the read
EMBED_INLINE int read_work_alloc(const RecordingReadCtx *args)
{
    CliRecording *const recording = args->recording;
    ReadCounts counts;
    EMBED_CALL(read_on_count, RecordingReadCtx, .text = args->text, .size = args->size, .counts = &counts);
    const unsigned long long bytes =
        ((unsigned long long)counts.steps * (sizeof(CliRecordedStep) + sizeof(unsigned int))) +
        ((unsigned long long)counts.frames * sizeof(CliRecordedFrame)) +
        ((unsigned long long)counts.files * sizeof(unsigned int)) +
        ((unsigned long long)counts.threads * (sizeof(unsigned long long) + sizeof(unsigned int))) +
        ((unsigned long long)counts.raises * sizeof(CliRecordedRaise)) + args->size + 1ULL + (8ULL * 8ULL);
    // the tables last the read alone, which writes them into the recording's cell as it ends
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(bytes, g_debug_owner);
    if (cell == NULL)
    {
        return 0;
    }
    unsigned char *at = cell;
    args->work->cell = cell;
    args->work->bytes = bytes;
    args->work->steps =
        EMBED_CALL(read_part, RecordingReadCtx, .work = args->work, .at_u8s = &at, .part_at = &recording->steps_at,
                   .bytes = (unsigned long long)counts.steps * sizeof(CliRecordedStep));
    recording->step_max = counts.steps;
    args->work->by_frame =
        EMBED_CALL(read_part, RecordingReadCtx, .work = args->work, .at_u8s = &at, .part_at = &recording->by_frame_at,
                   .bytes = (unsigned long long)counts.steps * sizeof(unsigned int));
    args->work->frames =
        EMBED_CALL(read_part, RecordingReadCtx, .work = args->work, .at_u8s = &at, .part_at = &recording->frames_at,
                   .bytes = (unsigned long long)counts.frames * sizeof(CliRecordedFrame));
    recording->frame_max = counts.frames;
    args->work->files =
        EMBED_CALL(read_part, RecordingReadCtx, .work = args->work, .at_u8s = &at, .part_at = &recording->files_at,
                   .bytes = (unsigned long long)counts.files * sizeof(unsigned int));
    recording->file_max = counts.files;
    args->work->thread_ids =
        EMBED_CALL(read_part, RecordingReadCtx, .work = args->work, .at_u8s = &at, .part_at = &recording->thread_ids_at,
                   .bytes = (unsigned long long)counts.threads * sizeof(unsigned long long));
    args->work->thread_names = EMBED_CALL(read_part, RecordingReadCtx, .work = args->work, .at_u8s = &at,
                                          .part_at = &recording->thread_names_at,
                                          .bytes = (unsigned long long)counts.threads * sizeof(unsigned int));
    recording->thread_max = counts.threads;
    args->work->raised =
        EMBED_CALL(read_part, RecordingReadCtx, .work = args->work, .at_u8s = &at, .part_at = &recording->raised_at,
                   .bytes = (unsigned long long)counts.raises * sizeof(CliRecordedRaise));
    recording->raised_max = counts.raises;
    args->work->names = EMBED_CALL(read_part, RecordingReadCtx, .work = args->work, .at_u8s = &at,
                                   .part_at = &recording->names_at, .bytes = args->size + 1ULL);
    recording->names_max = args->size + 1ULL;
    memor.set(&(MemoriaCfg){
        .dst = args->work->frames, .val = 0, .bytes = (embed_word)counts.frames * sizeof(CliRecordedFrame)});
    memor.set(
        &(MemoriaCfg){.dst = args->work->files, .val = 0, .bytes = (embed_word)counts.files * sizeof(unsigned int)});
    args->work->names[0] = '\0';
    recording->used = 1u;
    return 1;
}

// the `size` bytes of `text`, one line of the recorded run, read into `json`, a tree sized to it. Returns its array, or
// JSON_NONE where the line is none or passes the max that a line holds
EMBED_INLINE unsigned int record_read(const RecordingReadCtx *args)
{
    Json *const json = args->json;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea unread = {why, sizeof(why), 0ULL};
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = json, .node_json_node_pointer = NULL,
               .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    const unsigned int root = (args->size <= CLI_RECORDING_LINE_TEXT)
                                  ? EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg,
                                               .json = json, .text = args->text, .size = args->size, .nodes_more = 0u,
                                               .text_more = 0ULL, .err_msg = &unread, .owner = g_debug_owner)
                                  : JSON_NONE;
    return EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = root,
                      .type = CFG_JSON_ARRAY)
               ? root
               : JSON_NONE;
}

static void cli_recording_record(const CliRecordingCtx *args)
{
    Json *const json = args->json;
    const CliRecording *const recording = &s_cli_replay->recording;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = json, .node_json_node_pointer = NULL,
               .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    *args->record = JSON_NONE;
    if ((recording->cell == NULL) || (args->at_u64 >= recording->size))
    {
        return;
    }
    // the line ends with a zero in the recorded run's cell. The code copies it into a cell of this call for the tree's
    // read
    const unsigned long long length = g_platform_guard->movable_buf_measure(
        &(CarcerMovableCfg){.cell = recording->cell, .offset = recording->text_at + args->at_u64});
    char *const line = (length <= CLI_RECORDING_LINE_TEXT)
                           ? g_platform_guard->temporary_buf_alloc(length + 1ULL, g_debug_owner)
                           : NULL;
    if (line == NULL)
    {
        return;
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = recording->cell, .offset = recording->text_at + args->at_u64, .dst = line, .bytes = length});
    line[length] = '\0';
    *args->record = EMBED_CALL(record_read, RecordingReadCtx, .json = json, .text = line, .size = length);
    g_platform_guard->buf_release(line, g_debug_owner);
}

// the whole number at place `at` of a record, 0 where it contains none
EMBED_INLINE unsigned long long read_number(const RecordingReadCtx *args)
{
    const Json *const json = args->json;
    const unsigned int node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                         .array = args->record, .index = args->at_u32);
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = node,
                    .type = CFG_JSON_NUMBER))
    {
        return 0ULL;
    }
    const char *const text = json->text + json->node[node].text;
    unsigned long long value = 0ULL;
    for (unsigned long long character = 0ULL; character < json->node[node].length; character += 1ULL)
    {
        const unsigned long long digit = (unsigned long long)(text[character] - '0');
        // Explicit cast reads the byte as its code point
        if (!(ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)text[character]})) ||
            (value > (~0ULL - digit) / 10ULL))
        {
            return 0ULL;
        }
        value = (value * 10ULL) + digit;
    }
    return value;
}

// the text at place `at` of a record put in the names: its place there, the names' first, empty, where it contains none
EMBED_INLINE unsigned int read_by_name(const RecordingReadCtx *args)
{
    CliRecording *const recording = &s_cli_replay->recording;
    unsigned long long length = 0ULL;
    const char *const text =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                   .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = args->json,
                                      .array = args->record, .index = args->at_u32),
                   .length_pointer = &length);
    if ((text == NULL) || (recording->used + length + 1ULL > recording->names_max))
    {
        return 0u;
    }
    const unsigned int place = recording->used;
    for (unsigned long long character = 0ULL; character < length; character += 1ULL)
    {
        args->work->names[place + character] = (args->slashed && (text[character] == '\\')) ? '/' : text[character];
    }
    args->work->names[place + length] = '\0';
    recording->used += (unsigned int)length + 1u;
    return place;
}

// whether the text at place `at` of a record is `word`
EMBED_INLINE int read_type(const RecordingReadCtx *args)
{
    const char *const text =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                   .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = args->json,
                                      .array = args->record, .index = 0u),
                   .length_pointer = NULL);
    return (text != NULL) && (cellul.eq(&(CatenaFinitaCfg){.src = text, .other = args->word_text, .cap = POOL_BYTES}));
}

// a call read: the frame stored by its number, its thread's stack grown by it where it is not its top
EMBED_INLINE void read_call(const RecordingReadCtx *args)
{
    const CliRecording *const recording = &s_cli_replay->recording;
    const unsigned long long serial =
        EMBED_CALL(read_number, RecordingReadCtx, .json = args->json, .record = args->record, .at_u32 = 1u);
    if (serial >= recording->frame_max)
    {
        return;
    }
    CliRecordedFrame *const frame = &args->work->frames[serial];
    const unsigned int count = frame->seen ? frame->count : 0u;
    const unsigned int last = frame->seen ? frame->last : CLI_RECORDING_NO_STEP;
    *frame = (CliRecordedFrame){EMBED_CALL(read_by_name, RecordingReadCtx, .work = args->work, .json = args->json,
                                           .record = args->record, .at_u32 = 4u, .slashed = 0),
                                (unsigned int)EMBED_CALL(read_number, RecordingReadCtx, .json = args->json,
                                                         .record = args->record, .at_u32 = 3u),
                                (unsigned int)EMBED_CALL(read_number, RecordingReadCtx, .json = args->json,
                                                         .record = args->record, .at_u32 = 2u),
                                (unsigned int)EMBED_CALL(read_number, RecordingReadCtx, .json = args->json,
                                                         .record = args->record, .at_u32 = 5u),
                                0u,
                                count,
                                last,
                                1};
    const unsigned int thread = frame->thread;
    if (thread >= CLI_RECORDING_THREADS)
    {
        return;
    }
    if (!s_has_stack[thread])
    {
        // the stack lasts the read alone, which gives it back as it ends
        s_stacks[thread] = g_platform_guard->temporary_buf_alloc(
            (unsigned long long)CLI_RECORDING_DEPTH * sizeof(unsigned int), g_debug_owner);
        s_capacities[thread] = (s_stacks[thread] != NULL) ? CLI_RECORDING_DEPTH : 0u;
        s_has_stack[thread] = 1;
    }
    if ((s_stacks[thread] != NULL) && (s_depths[thread] < s_capacities[thread]) &&
        ((s_depths[thread] == 0u) || (s_stacks[thread][s_depths[thread] - 1u] != serial)))
    {
        s_stacks[thread][s_depths[thread]] = (unsigned int)serial;
        s_depths[thread] += 1u;
    }
}

// the place of `serial` in a thread's stack from its top, one past it; the stack's depth where it is not there
EMBED_INLINE unsigned int read_position(const RecordingReadCtx *args)
{
    int *found = args->found;
    for (unsigned int at = s_depths[args->thread]; at > 0u; at -= 1u)
    {
        if (s_stacks[args->thread][at - 1u] == args->serial)
        {
            *found = 1;
            return at;
        }
    }
    *found = 0;
    return s_depths[args->thread];
}

// a line read: a step of its frame, as deep as the frame is in its thread's stack
EMBED_INLINE void read_line(const RecordingReadCtx *args)
{
    CliRecording *const recording = &s_cli_replay->recording;
    const unsigned long long serial =
        EMBED_CALL(read_number, RecordingReadCtx, .json = args->json, .record = args->record, .at_u32 = 1u);
    if ((serial >= recording->frame_max) || (recording->step_count == recording->step_max))
    {
        recording->cut = recording->cut || (recording->step_count == recording->step_max);
        return;
    }
    CliRecordedFrame *const frame = &args->work->frames[serial];
    const unsigned int thread = frame->seen ? frame->thread : 0u;
    int found = 0;
    const unsigned int depth = ((thread < CLI_RECORDING_THREADS) && s_has_stack[thread])
                                   ? EMBED_CALL(read_position, RecordingReadCtx, .thread = thread,
                                                .serial = (unsigned int)serial, .found = &found)
                                   : 1u;
    if (!frame->seen)
    {
        *frame = (CliRecordedFrame){0u, 0u, 0u, 0u, 0u, 0u, CLI_RECORDING_NO_STEP, 1};
    }
    frame->count += 1u;
    frame->last = recording->step_count;
    args->work->steps[recording->step_count] =
        (CliRecordedStep){args->at, (unsigned int)serial,
                          (unsigned int)EMBED_CALL(read_number, RecordingReadCtx, .json = args->json,
                                                   .record = args->record, .at_u32 = 2u),
                          depth};
    recording->step_count += 1u;
}

// a return read: its frame and every frame above it taken off its thread's stack
EMBED_INLINE void read_return(const RecordingReadCtx *args)
{
    const CliRecording *const recording = &s_cli_replay->recording;
    const unsigned long long serial =
        EMBED_CALL(read_number, RecordingReadCtx, .json = args->json, .record = args->record, .at_u32 = 1u);
    const unsigned int thread =
        ((serial < recording->frame_max) && args->work->frames[serial].seen) ? args->work->frames[serial].thread : 0u;
    int found = 0;
    if ((thread < CLI_RECORDING_THREADS) && s_has_stack[thread])
    {
        const unsigned int place = EMBED_CALL(read_position, RecordingReadCtx, .thread = thread,
                                              .serial = (unsigned int)serial, .found = &found);
        s_depths[thread] = found ? place - 1u : s_depths[thread];
    }
}

// a raise read: an exception that passes up through frames rises again in each, and the first is where it began
EMBED_INLINE void read_raise(const RecordingReadCtx *args)
{
    CliRecording *const recording = &s_cli_replay->recording;
    const unsigned long long serial =
        EMBED_CALL(read_number, RecordingReadCtx, .json = args->json, .record = args->record, .at_u32 = 1u);
    const CliRecordedFrame *const frame = (serial < recording->frame_max) ? &args->work->frames[serial] : NULL;
    unsigned int step;
    if ((frame != NULL) && frame->seen && (frame->last != CLI_RECORDING_NO_STEP))
    {
        step = frame->last;
    }
    else if (recording->step_count > 0u)
    {
        step = recording->step_count - 1u;
    }
    else
    {
        step = 0u;
    }
    const unsigned int type = EMBED_CALL(read_by_name, RecordingReadCtx, .work = args->work, .json = args->json,
                                         .record = args->record, .at_u32 = 3u, .slashed = 0);
    const unsigned int message = EMBED_CALL(read_by_name, RecordingReadCtx, .work = args->work, .json = args->json,
                                            .record = args->record, .at_u32 = 4u, .slashed = 0);
    if (recording->raised_count > 0u)
    {
        const CliRecordedRaise *const last = &args->work->raised[recording->raised_count - 1u];
        const unsigned int here = (step < recording->step_count) ? args->work->steps[step].depth : 0u;
        if ((cellul.eq(&(CatenaFinitaCfg){
                .src = args->work->names + last->type, .other = args->work->names + type, .cap = POOL_BYTES})) &&
            (cellul.eq(&(CatenaFinitaCfg){
                .src = args->work->names + last->message, .other = args->work->names + message, .cap = POOL_BYTES})) &&
            (last->step < recording->step_count) && (args->work->steps[last->step].depth > here))
        {
            return;
        }
    }
    if (recording->raised_count < recording->raised_max)
    {
        args->work->raised[recording->raised_count] = (CliRecordedRaise){step, type, message};
        recording->raised_count += 1u;
    }
}

// the read's stacks given back
static void read_stacks_released(void)
{
    for (unsigned int thread = 0u; thread < CLI_RECORDING_THREADS; thread += 1u)
    {
        g_platform_guard->buf_release(s_stacks[thread], g_debug_owner);
        s_stacks[thread] = NULL;
        s_capacities[thread] = 0u;
        s_depths[thread] = 0u;
        s_has_stack[thread] = 0;
    }
}

// the read's cells given back
static void read_work_released(const RecordingReadCtx *args)
{
    g_platform_guard->buf_release(args->work->cell, g_debug_owner);
    g_platform_guard->buf_release(args->work->text, g_debug_owner);
    memor.set(&(MemoriaCfg){.dst = args->work, .val = 0, .bytes = sizeof(*args->work)});
}

static void cli_recording_let_go(void)
{
    if (s_cli_replay == NULL)
    {
        return;
    }
    CliRecording *const recording = &s_cli_replay->recording;
    if (recording->path[0] != '\0')
    {
        (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = recording->path);
    }
    if (recording->cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(recording->cell, g_debug_owner);
    }
    memor.set(&(MemoriaCfg){.dst = recording, .val = 0, .bytes = sizeof(*recording)});
    recording->used = 1u;
}

// a record of the recorded run, read by its type
EMBED_INLINE void read_store(const RecordingReadCtx *args)
{
    CliRecording *const recording = &s_cli_replay->recording;
    Json *const json = args->json;
    if (EMBED_CALL(read_type, RecordingReadCtx, .json = json, .record = args->record, .word_text = "file"))
    {
        const unsigned long long file =
            EMBED_CALL(read_number, RecordingReadCtx, .json = json, .record = args->record, .at_u32 = 1u);
        for (; (recording->file_count <= file) && (recording->file_count < recording->file_max);
             recording->file_count += 1u)
        {
            args->work->files[recording->file_count] = 0u;
        }
        if (file < recording->file_max)
        {
            args->work->files[file] = EMBED_CALL(read_by_name, RecordingReadCtx, .work = args->work, .json = json,
                                                 .record = args->record, .at_u32 = 2u, .slashed = 1);
        }
    }
    else if (EMBED_CALL(read_type, RecordingReadCtx, .json = json, .record = args->record, .word_text = "thread") &&
             (recording->thread_count < recording->thread_max))
    {
        args->work->thread_ids[recording->thread_count] =
            EMBED_CALL(read_number, RecordingReadCtx, .json = json, .record = args->record, .at_u32 = 1u);
        args->work->thread_names[recording->thread_count] =
            EMBED_CALL(read_by_name, RecordingReadCtx, .work = args->work, .json = json, .record = args->record,
                       .at_u32 = 2u, .slashed = 0);
        recording->thread_count += 1u;
    }
    else if (EMBED_CALL(read_type, RecordingReadCtx, .json = json, .record = args->record, .word_text = "call"))
    {
        read_call(args);
    }
    else if (EMBED_CALL(read_type, RecordingReadCtx, .json = json, .record = args->record, .word_text = "line"))
    {
        read_line(args);
    }
    else if (EMBED_CALL(read_type, RecordingReadCtx, .json = json, .record = args->record, .word_text = "return"))
    {
        read_return(args);
    }
    else if (EMBED_CALL(read_type, RecordingReadCtx, .json = json, .record = args->record, .word_text = "raise"))
    {
        read_raise(args);
    }
    else if (EMBED_CALL(read_type, RecordingReadCtx, .json = json, .record = args->record, .word_text = "cut"))
    {
        recording->cut = 1;
    }
    else if (EMBED_CALL(read_type, RecordingReadCtx, .json = json, .record = args->record, .word_text = "end"))
    {
        const unsigned int code = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                             .array = args->record, .index = 1u);
        long long value = 0LL;
        int whole = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = code,
                               .type = CFG_JSON_NUMBER);
        const char *const text = whole ? json->text + json->node[code].text : "";
        const unsigned long long length = whole ? json->node[code].length : 0ULL;
        const int negative = (length > 0ULL) && (text[0] == '-');
        unsigned long long character = negative ? 1ULL : 0ULL;
        while (whole && (character < length))
        {
            // Explicit cast reads the byte as its code point
            whole = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)text[character]}) &&
                    (value < 922337203685477580LL);
            value = (value * 10LL) + (long long)(text[character] - '0');
            character += 1ULL;
        }
        recording->has_code = whole && (length > (negative ? 1ULL : 0ULL));
        recording->code = negative ? -value : value;
    }
}

// the tables and the text, written into one movable cell of the recorded run's, with the text after the tables. Returns
// 1, or 0 where the code cannot take the cell
EMBED_INLINE int read_stored(const RecordingReadCtx *args)
{
    CliRecording *const recording = args->recording;
    const CarcerMovableEntry *const cell =
        g_platform_guard->movable_buf_alloc(args->work->bytes + args->work->size + 1ULL, g_debug_owner);
    if (cell == NULL)
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = args->work->cell, .bytes = args->work->bytes});
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = cell, .offset = args->work->bytes, .src = args->work->text, .bytes = args->work->size + 1ULL});
    recording->cell = cell;
    recording->text_at = args->work->bytes;
    recording->size = args->work->size;
    return 1;
}

static void cli_recording_read(const CliRecordingPathCtx *args)
{
    if (!cli_replay_lock())
    {
        return;
    }
    CliRecording *const recording = &s_cli_replay->recording;
    cli_recording_let_go();
    read_stacks_released();
    memor.cpy(&(MemoriaCfg){.dst = recording->path,
                            .src = args->path,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}) + 1u});
    // the recorded run's file read into a cell of this call. Its lines end with zero bytes in place of their ends. Thus
    // each is one text in the run's cell
    unsigned long long size = 0ULL;
    char *text = EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = args->path, .size_pointer = &size)
                     ? g_platform_guard->temporary_buf_alloc(size + FILE_SLACK, g_debug_owner)
                     : NULL;
    if ((text != NULL) && !EMBED_CALL(path_from_internal.file_read_at, PathFromCtx, .path = args->path, .from = 0ULL,
                                      .bytes_bytes = (unsigned char *)text, .count_u64 = size, .got = &size))
    {
        g_platform_guard->buf_release(text, g_debug_owner);
        text = NULL;
    }
    if (text == NULL)
    {
        return;
    }
    // the tables of the read, in a record of this call
    ReadWork work;
    memor.set(&(MemoriaCfg){.dst = &work, .val = 0, .bytes = sizeof(work)});
    memor.set(&(MemoriaCfg){.dst = text + size, .val = 0, .bytes = FILE_SLACK});
    work.text = text;
    work.size = size;
    if (!EMBED_CALL(read_work_alloc, RecordingReadCtx, .work = &work, .recording = recording, .text = text,
                    .size = size))
    {
        EMBED_CALL(read_work_released, RecordingReadCtx, .work = &work);
        return;
    }
    unsigned long long at = 0ULL;
    while (at < size)
    {
        const TextLine line = EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = text, .at = at, .size = size);
        Json json;
        const unsigned int record =
            EMBED_CALL(record_read, RecordingReadCtx, .json = &json, .text = text + at, .size = line.stop - at);
        if (record != JSON_NONE)
        {
            EMBED_CALL(read_store, RecordingReadCtx, .work = &work, .json = &json, .record = record, .at = at);
        }
        g_platform_guard->buf_release(json.node, g_debug_owner);
        memor.set(&(MemoriaCfg){.dst = text + line.stop, .val = 0, .bytes = (embed_word)(line.next - line.stop)});
        at = line.next;
    }
    read_stacks_released();
    // each frame's steps in turn, in the order they ran
    unsigned int first = 0u;
    for (unsigned int serial = 0u; serial < recording->frame_max; serial += 1u)
    {
        work.frames[serial].first = first;
        work.frames[serial].last = first;
        first += work.frames[serial].count;
    }
    for (unsigned int step = 0u; step < recording->step_count; step += 1u)
    {
        CliRecordedFrame *const frame = &work.frames[work.steps[step].frame];
        work.by_frame[frame->last] = step;
        frame->last += 1u;
    }
    if (!EMBED_CALL(read_stored, RecordingReadCtx, .work = &work, .recording = recording))
    {
        cli_recording_let_go();
    }
    EMBED_CALL(read_work_released, RecordingReadCtx, .work = &work);
}

// What the replay requests of the read record of a run. That is a frame's names' values at a step,
// the frames at a step, and a name's history through the run. Each comes from the line records that the steps name

typedef struct
{
    unsigned int step;
    void (*each)(const EachNameValueCfg *args);
    void *context;
} RecordingValuesCtx;

// the changes that a step's line record names, each passed to `each` with its value, NULL for a name gone with none.
// First the names whose values changed, then the names gone
EMBED_INLINE void read_changes(const RecordingValuesCtx *args)
{
    unsigned int record = JSON_NONE;
    // the step's line record in a tree of this call, given back as the call passes the changes on
    Json tree;
    EMBED_CALL(cli_recording_internal.record, CliRecordingCtx,
               .at_u64 =
                   EMBED_CALL(cli_recording_index_internal.step, CliRecordingIndexCtx, .index = args->step).record,
               .record = &record, .json = &tree);
    const Json *const json = &tree;
    const unsigned int changed = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                            .array = record, .index = 3u);
    for (unsigned int member = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                          .node = changed, .type = CFG_JSON_OBJECT)
                                   ? json->node[changed].first
                                   : JSON_NONE;
         member != JSON_NONE; member = json->node[member].next)
    {
        EMBED_CALL(args->each, EachNameValueCfg, .context = args->context, .name = json->text + json->node[member].key,
                   .value = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                       .node = member, .length_pointer = NULL));
    }
    const unsigned int deleted = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                            .array = record, .index = 4u);
    for (unsigned int index = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                             .array = deleted, .index = index) != JSON_NONE;
         index += 1u)
    {
        const char *const name = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                            .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                               .json_read = json, .array = deleted, .index = index),
                                            .length_pointer = NULL);
        if (name != NULL)
        {
            EMBED_CALL(args->each, EachNameValueCfg, .context = args->context, .name = name, .value = NULL);
        }
    }
    g_platform_guard->buf_release(tree.node, g_debug_owner);
}

// The values stored as the call reads the steps of a frame: a cell of `capacity` of them for `owner`, and how many
// there are
typedef struct
{
    CliRecordedValue *values;
    unsigned int capacity;
    unsigned int count;
    const CellOwner *owner;
} CliRecordedValues;

// a change applied to the values stored: the name's value taken out, and its new one put after the rest where it has
// one
static void read_value_append(const EachNameValueCfg *args)
{
    CliRecordedValues *const recorded = (CliRecordedValues *)args->context;
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < recorded->count; at += 1u)
    {
        if (!cellul.eq(&(CatenaFinitaCfg){.src = recorded->values[at].name, .other = args->name, .cap = POOL_BYTES}))
        {
            recorded->values[count] = recorded->values[at];
            count += 1u;
        }
    }
    recorded->count = count;
    // A name cut short would name another variable. The read keeps no value for a change whose name passes its room. A
    // value is for display alone, and one past its room shows cut to it
    const int named = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = sizeof(recorded->values[0].name)}) <
                      sizeof(recorded->values[0].name);
    if ((args->value != NULL) && named && (recorded->count < recorded->capacity))
    {
        CliRecordedValue *const put = &recorded->values[recorded->count];
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = put->name, .src = args->name, .cap = sizeof(put->name)});
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = put->value, .src = args->value, .cap = sizeof(put->value)});
        put->has = 1;
        recorded->count += 1u;
    }
}

static unsigned int cli_recording_values(const CliRecordingAtCtx *args)
{
    CliRecordedValue **reserved = args->reserved;
    const CliRecording *const recording = &s_cli_replay->recording;
    *reserved = NULL;
    if (args->serial >= recording->frame_max)
    {
        return 0u;
    }
    CliRecordedValue *const cell =
        g_platform_guard->temporary_buf_alloc((unsigned long long)args->max * sizeof(CliRecordedValue), args->owner);
    CliRecordedValues recorded = {cell, (cell != NULL) ? args->max : 0u, 0u, args->owner};
    const CliRecordedFrame frame =
        EMBED_CALL(cli_recording_index_internal.frame, CliRecordingIndexCtx, .index = args->serial);
    for (unsigned int index = 0u; index < frame.count; index += 1u)
    {
        const unsigned int step =
            EMBED_CALL(cli_recording_index_internal.by_frame, CliRecordingIndexCtx, .index = frame.first + index);
        if (step > args->at)
        {
            break;
        }
        EMBED_CALL(read_changes, RecordingValuesCtx, .step = step, .each = read_value_append, .context = &recorded);
    }
    // by name, as a stable sort leaves them
    CliRecordedValue *const values = recorded.values;
    *reserved = values;
    for (unsigned int one = 1u; one < recorded.count; one += 1u)
    {
        const CliRecordedValue moved = values[one];
        unsigned int place = one;
        while ((place > 0u) && (EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = values[place - 1u].name,
                                           .other_pointer = moved.name) > 0))
        {
            values[place] = values[place - 1u];
            place -= 1u;
        }
        values[place] = moved;
    }
    return recorded.count;
}

static unsigned int cli_recording_stack(const CliRecordingAtFramesCtx *args)
{
    unsigned int at = args->at;
    const CliRecording *const recording = &s_cli_replay->recording;
    unsigned int count = 0u;
    unsigned int serial = EMBED_CALL(cli_recording_index_internal.step, CliRecordingIndexCtx, .index = at).frame;
    while ((serial != 0u) && (count < 512u) && (count < args->capacity))
    {
        const unsigned int step =
            EMBED_CALL(cli_recording_at_internal.last_get, CliRecordingAtCtx, .serial = serial, .at = at);
        if (step == CLI_RECORDING_NO_STEP)
        {
            break;
        }
        args->frames[count][0] = serial;
        args->frames[count][1] = step;
        count += 1u;
        const CliRecordedFrame frame =
            (serial < recording->frame_max)
                ? EMBED_CALL(cli_recording_index_internal.frame, CliRecordingIndexCtx, .index = serial)
                : (CliRecordedFrame){0u, 0u, 0u, 0u, 0u, 0u, 0u, 0};
        serial = frame.seen ? frame.parent : 0u;
    }
    return count;
}

// The search of one name's history: the name, whether the step at hand changed it and the value it took
typedef struct
{
    const char *name;
    int found;
    char value[2048];
    int has;
} CliRecordedNeedle;

static void read_on_find(const EachNameValueCfg *args)
{
    CliRecordedNeedle *const needle = (CliRecordedNeedle *)args->context;
    if (!needle->found && (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = needle->name, .cap = POOL_BYTES})))
    {
        needle->found = 1;
        needle->has = (args->value != NULL);
        (void)cellul.copy(&(CatenaFinitaCfg){
            .dst = needle->value, .src = (args->value != NULL) ? args->value : "", .cap = sizeof(needle->value)});
    }
}

static void cli_recording_history(const CliRecordingSerialCtx *args)
{
    void (*each)(const EachStepLineValueCfg *) = args->each;
    void *context = args->context;
    const CliRecording *const recording = &s_cli_replay->recording;
    if (args->serial >= recording->frame_max)
    {
        return;
    }
    const CliRecordedFrame frame =
        EMBED_CALL(cli_recording_index_internal.frame, CliRecordingIndexCtx, .index = args->serial);
    for (unsigned int index = 0u; index < frame.count; index += 1u)
    {
        CliRecordedNeedle needle = {args->name, 0, "", 0};
        EMBED_CALL(read_changes, RecordingValuesCtx,
                   .step = EMBED_CALL(cli_recording_index_internal.by_frame, CliRecordingIndexCtx,
                                      .index = frame.first + index),
                   .each = read_on_find, .context = &needle);
        if (!needle.found)
        {
            continue;
        }
        // the frame's line before a line gave the value first seen there. Where the line is the frame's first, the call
        // gave it, for an argument
        const unsigned int by = EMBED_CALL(cli_recording_index_internal.by_frame, CliRecordingIndexCtx,
                                           .index = frame.first + ((index > 0u) ? index - 1u : index));
        EMBED_CALL(each, EachStepLineValueCfg, .context = context, .step = by,
                   .line = EMBED_CALL(cli_recording_index_internal.step, CliRecordingIndexCtx, .index = by).line,
                   .value = needle.has ? needle.value : NULL);
    }
}

// The adapter that records a Python program's run and steps through it, served a request at a
// time. It serves the capabilities, the launch, and the breakpoints. It starts the run as the configuration ends, and
// takes the record as the run ends. It ends the run where the client lets the adapter go.
//
// One replay is open at a time. A new adapter lets go of the replay before it, and ends the run that the replay
// recorded.

// the bytes of a command's name and of why a request failed, and the max bytes of an answer's body
#define CLI_RECORDING_COMMAND 256u
#define CLI_RECORDING_ERR_MSG_MAX_LEN 4096u
#define CLI_RECORDING_BODY (8ULL << 20u)

// the served request, read into a tree with its size, and given back as the call answers it. Also the sent replies
static Json s_json;
static unsigned long long s_seq;

typedef struct
{
    VerbaLinea *out;
    unsigned int node;
    Dap *dap;
    unsigned int message;
    const char *command;
    int success;
    const VerbaLinea *body;
    const VerbaLinea *err_msg;
    unsigned int arguments;
    VerbaLinea *body_out;
} RecordingRequestCtx;
// a node of the request written as it came, null where it is none
EMBED_INLINE void request_raw(const RecordingRequestCtx *args)
{
    VerbaLinea *out = args->out;
    unsigned int node = args->node;
    if (node == JSON_NONE)
    {
        mmgr_line_put(out, "null");
    }
    else
    {
        EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = &s_json, .node = node, .out = out,
                   .indent = 0u, .sorted = 0);
    }
}

// the reply to request `message` sent, written into a cell of the max that it holds. It is the body that the line
// `body` holds where the request succeeded, and why it failed where it did not
EMBED_INLINE void request_answer(const RecordingRequestCtx *args)
{
    Dap *dap = args->dap;
    unsigned int message = args->message;
    s_seq += 1ULL;
    const int body_untruncated = mmgr_line_ok(args->body);
    const unsigned long long command_size = cellul.len(&(CatenaFinitaCfg){.src = args->command, .cap = POOL_BYTES});
    // the members around the body, the body or null, and the command and the reason with every byte escaped
    const unsigned long long capacity =
        (body_untruncated ? args->body->at : 4ULL) + ((command_size + args->err_msg->at) * 6ULL) + 512ULL;
    char *const sent = g_platform_guard->temporary_buf_alloc(capacity, g_debug_owner);
    VerbaLinea reply = mmgr_line_over(sent, capacity);
    mmgr_line_put(&reply, "{\"seq\":");
    mmgr_line_decimal(&reply, s_seq, 1u);
    mmgr_line_put(&reply, ",\"type\":\"response\",\"request_seq\":");
    EMBED_CALL(request_raw, RecordingRequestCtx, .out = &reply,
               .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &s_json,
                                  .object = message, .name = "seq"));
    mmgr_line_put(&reply, ",\"command\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &reply,
               .text_bytes = (const unsigned char *)args->command, .length = command_size);
    mmgr_line_put(&reply, args->success ? ",\"success\":true,\"body\":" : ",\"success\":false,\"message\":");
    if (args->success && body_untruncated)
    {
        (void)mmgr_line_put_n(&reply, args->body->out, args->body->at);
    }
    else if (args->success)
    {
        mmgr_line_put(&reply, "null");
    }
    else
    {
        EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &reply,
                   .text_bytes = (const unsigned char *)args->err_msg->out, .length = args->err_msg->at);
    }
    mmgr_line_ch(&reply, '}');
    if (mmgr_line_ok(&reply))
    {
        (void)EMBED_CALL(dap_message.send, DapMessageCfg, .dap = dap, .message = reply.out, .size = reply.at);
    }
    g_platform_guard->buf_release(sent, g_debug_owner);
}

// the breakpoints of one file set, each line once. It keeps the place among the files that its path's key had, or takes
// a new one. The call reports each as placed and verified at the line that the client asked for
EMBED_INLINE void request_breakpoints(const RecordingRequestCtx *args)
{
    const unsigned int source = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &s_json,
                                           .object = args->arguments, .name = "source");
    const char *const path = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &s_json,
                                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = &s_json, .object = source, .name = "path"),
                                        .length_pointer = NULL);
    char key[PATH_MAX_LEN];
    EMBED_CALL(cli_recording_path_internal.replay_key, CliRecordingPathCtx, .path = (path != NULL) ? path : "",
               .key = key);
    unsigned int file = 0u;
    while ((file < s_cli_replay->break_file_count) &&
           (!cellul.eq(&(CatenaFinitaCfg){.src = s_cli_replay->break_files[file], .other = key, .cap = POOL_BYTES})))
    {
        file += 1u;
    }
    const int fits = (file < CLI_RECORDING_BREAK_FILES);
    if (fits && (file == s_cli_replay->break_file_count))
    {
        memor.cpy(&(MemoriaCfg){.dst = s_cli_replay->break_files[file],
                                .src = key,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = POOL_BYTES}) + 1u});
        s_cli_replay->break_file_count += 1u;
    }
    if (fits)
    {
        s_cli_replay->break_count[file] = 0u;
    }
    const unsigned int breakpoints = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &s_json,
                                                .object = args->arguments, .name = "breakpoints");
    mmgr_line_put(args->body_out, "{\"breakpoints\":[");
    for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &s_json,
                                          .array = breakpoints, .index = at) != JSON_NONE;
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                            .json_read = &s_json, .array = breakpoints, .index = at);
        const unsigned int line_node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &s_json,
                                                  .object = one, .name = "line");
        unsigned long long line = 0ULL;
        const int whole = EMBED_CALL(cli_recording_json_internal.replay_integer, CliRecordingJsonCtx, .json = &s_json,
                                     .id = line_node, .value = &line);
        // a line past 32 bits keeps its low 32, the width of the line numbers in the record
        const unsigned int narrow = (unsigned int)(line & 0xffffffffULL);
        unsigned int count = 0u;
        while (fits && whole && (count < s_cli_replay->break_count[file]) &&
               (s_cli_replay->break_lines[file][count] != narrow))
        {
            count += 1u;
        }
        if (fits && whole && (count == s_cli_replay->break_count[file]) && (count < CLI_RECORDING_BREAK_LINES))
        {
            s_cli_replay->break_lines[file][count] = narrow;
            s_cli_replay->break_count[file] += 1u;
        }
        mmgr_line_put(args->body_out, (at > 0u) ? ",{\"id\":" : "{\"id\":");
        mmgr_line_decimal(args->body_out, (unsigned long long)at + 1ULL, 1u);
        mmgr_line_put(args->body_out, ",\"verified\":true,\"line\":");
        EMBED_CALL(request_raw, RecordingRequestCtx, .out = args->body_out, .node = line_node);
        mmgr_line_ch(args->body_out, '}');
    }
    mmgr_line_put(args->body_out, "]}");
}

// whether the exception filters requested take in the raised one
EMBED_INLINE int request_on_raise(const RecordingRequestCtx *args)
{
    const unsigned int filters = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &s_json,
                                            .object = args->arguments, .name = "filters");
    for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &s_json,
                                          .array = filters, .index = at) != JSON_NONE;
         at += 1u)
    {
        const char *const filter =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &s_json,
                       .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &s_json,
                                          .array = filters, .index = at),
                       .length_pointer = NULL);
        if ((filter != NULL) && (cellul.eq(&(CatenaFinitaCfg){.src = filter, .other = "raised", .cap = POOL_BYTES})))
        {
            return 1;
        }
    }
    return 0;
}

// the replay stays fixed outside the pool, one for the process, where it punches no hole in the persistent tier
static CliReplay s_replay;

static int cli_replay_lock(void)
{
    if (s_cli_replay == NULL)
    {
        s_cli_replay = &s_replay;
        memor.set(&(MemoriaCfg){.dst = s_cli_replay, .val = 0, .bytes = sizeof(CliReplay)});
        cli_recording_let_go();
    }
    return 1;
}

void *cli_recording_begin(const CliRecordingCfg *args)
{
    cli_recording_run_end();
    cli_recording_let_go();
    if (!cli_replay_lock())
    {
        return NULL;
    }
    memor.cpy(&(MemoriaCfg){.dst = s_cli_replay->root,
                            .src = args->root,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = POOL_BYTES}) + 1u});
    s_cli_replay->program[0] = '\0';
    s_cli_replay->python[0] = '\0';
    s_cli_replay->at = 0u;
    s_cli_replay->break_file_count = 0u;
    s_cli_replay->on_raised = 0;
    s_seq = 0ULL;
    return s_cli_replay;
}

// the served request, read into a tree of its size. 1, or 0 where the client lets the adapter go
static int request_served(const DapServeCfg *args)
{
    Dap *dap = args->dap;
    unsigned long long size = args->size;
    char why[CLI_RECORDING_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    // the request read into a tree of its size, given back as cli_recording_serve ends
    const unsigned int message = EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg,
                                            .json = &s_json, .text = args->request, .size = size, .nodes_more = 0u,
                                            .text_more = 0ULL, .err_msg = &err_msg, .owner = g_debug_owner);
    if (message == JSON_NONE)
    {
        return 1;
    }
    const char *const type = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &s_json,
                                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = &s_json, .object = message, .name = "type"),
                                        .length_pointer = NULL);
    if ((type != NULL) && (cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "orior", .cap = POOL_BYTES})))
    {
        EMBED_CALL(cli_recording_dap_json_internal.record, CliRecordingDapJsonCtx, .dap = dap, .json = &s_json,
                   .message = message);
        return 1;
    }
    char command[CLI_RECORDING_COMMAND];
    const char *const named = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &s_json,
                                         .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                            .json_read = &s_json, .object = message, .name = "command"),
                                         .length_pointer = NULL);
    // a command that fills its room names none that the replay answers
    const int command_long =
        (named != NULL) && (cellul.len(&(CatenaFinitaCfg){.src = named, .cap = sizeof(command)}) == sizeof(command));
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = command, .src = (named != NULL) ? named : "", .cap = sizeof(command)});
    const unsigned int arguments = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &s_json,
                                              .object = message, .name = "arguments");
    // the answer's body on a line grown to it, with its end once the reply goes
    PlatformText body_grown;
    platform_text_begun(&body_grown, CLI_RECORDING_BODY, platform_place_g_debug_owner, PLATFORM_TIER_TEMPORARY);
    VerbaLinea *const body_line = &body_grown.line;
    int success = 1;
    if (command_long)
    {
        mmgr_line_put(&err_msg, command_line_message("recording.command-too-long"));
        success = 0;
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = command, .other = "initialize", .cap = POOL_BYTES}))
    {
        mmgr_line_put(body_line, "{\"supportsConfigurationDoneRequest\":true,\"supportsStepBack\":true,"
                                 "\"supportsExceptionInfoRequest\":true,\"supportsEvaluateForHovers\":true,"
                                 "\"exceptionBreakpointFilters\":[{\"filter\":\"raised\",\"label\":\"Raised "
                                 "Exceptions\",\"default\":false}]}");
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = command, .other = "launch", .cap = POOL_BYTES}))
    {
        const char *const program =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &s_json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &s_json,
                                          .object = arguments, .name = "program"),
                       .length_pointer = NULL);
        const char *const python =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &s_json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &s_json,
                                          .object = arguments, .name = "python"),
                       .length_pointer = NULL);
        // a path cut short would replay another program, or run it with another Python
        const int fits =
            ((program == NULL) ||
             (cellul.len(&(CatenaFinitaCfg){.src = program, .cap = sizeof(s_cli_replay->program)}) <
              sizeof(s_cli_replay->program))) &&
            ((python == NULL) || (cellul.len(&(CatenaFinitaCfg){.src = python, .cap = sizeof(s_cli_replay->python)}) <
                                  sizeof(s_cli_replay->python)));
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_cli_replay->program,
                                             .src = ((program != NULL) && fits) ? program : "",
                                             .cap = sizeof(s_cli_replay->program)});
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_cli_replay->python,
                                             .src = ((python != NULL) && fits) ? python : "",
                                             .cap = sizeof(s_cli_replay->python)});
        if (!fits)
        {
            mmgr_line_put(&err_msg, command_line_message("recording.launch-path-too-long"));
        }
        mmgr_line_put(body_line, "null");
        EMBED_CALL(request_answer, RecordingRequestCtx, .dap = dap, .message = message, .command = command,
                   .success = fits, .body = body_line, .err_msg = &err_msg);
        platform_text_ended(&body_grown);
        if (!fits)
        {
            return 1;
        }
        const char initialized[] = "{\"type\":\"event\",\"event\":\"initialized\"}";
        (void)EMBED_CALL(dap_message.send, DapMessageCfg, .dap = dap, .message = initialized,
                         .size = sizeof(initialized) - 1u);
        return 1;
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = command, .other = "setBreakpoints", .cap = POOL_BYTES}))
    {
        EMBED_CALL(request_breakpoints, RecordingRequestCtx, .arguments = arguments, .body_out = body_line);
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = command, .other = "setExceptionBreakpoints", .cap = POOL_BYTES}))
    {
        s_cli_replay->on_raised = EMBED_CALL(request_on_raise, RecordingRequestCtx, .arguments = arguments);
        mmgr_line_put(body_line, "null");
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = command, .other = "configurationDone", .cap = POOL_BYTES}))
    {
        success = EMBED_CALL(cli_recording_dap_internal.run, CliRecordingDapCtx, .dap = dap, .err_msg = &err_msg);
        mmgr_line_put(body_line, "null");
        EMBED_CALL(request_answer, RecordingRequestCtx, .dap = dap, .message = message, .command = command,
                   .success = success, .body = body_line, .err_msg = &err_msg);
        platform_text_ended(&body_grown);
        if (!success)
        {
            const char terminated[] = "{\"type\":\"event\",\"event\":\"terminated\",\"body\":{}}";
            (void)EMBED_CALL(dap_message.send, DapMessageCfg, .dap = dap, .message = terminated,
                             .size = sizeof(terminated) - 1u);
        }
        return 1;
    }
    else if ((cellul.eq(&(CatenaFinitaCfg){.src = command, .other = "disconnect", .cap = POOL_BYTES})) ||
             (cellul.eq(&(CatenaFinitaCfg){.src = command, .other = "terminate", .cap = POOL_BYTES})))
    {
        cli_recording_run_kill();
        mmgr_line_put(body_line, "null");
        EMBED_CALL(request_answer, RecordingRequestCtx, .dap = dap, .message = message, .command = command,
                   .success = 1, .body = body_line, .err_msg = &err_msg);
        platform_text_ended(&body_grown);
        return !cellul.eq(&(CatenaFinitaCfg){.src = command, .other = "disconnect", .cap = POOL_BYTES});
    }
    else
    {
        success =
            EMBED_CALL(cli_recording_dap_internal.replay_answer, CliRecordingDapCtx, .dap = dap, .command = command,
                       .json = &s_json, .arguments = arguments, .body = body_line, .err_msg = &err_msg);
    }
    EMBED_CALL(request_answer, RecordingRequestCtx, .dap = dap, .message = message, .command = command,
               .success = success, .body = body_line, .err_msg = &err_msg);
    platform_text_ended(&body_grown);
    return 1;
}

int cli_recording_serve(const DapServeCfg *args)
{
    const int served = request_served(args);
    g_platform_guard->buf_release(s_json.node, g_debug_owner);
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&s_json), .node_json_node_pointer = NULL,
               .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return served;
}

// What the replay answers. That is the threads, the stack, a frame's names and their values, a name
// looked up, and the exception raised at a step. Also a move and the stop it ends at. Last, orior's own two: a name's
// history through the run, and a step gone to

// the max values of a frame's names reported at once
#define CLI_REPLAY_VALUES 1024u

static unsigned int s_existing[512][2];

typedef struct
{
    const Json *json;
    unsigned int arguments;
    const char *name;
    unsigned long long *length;
    VerbaLinea *body;
    VerbaLinea *err_msg;
    Dap *dap;
    const char *command;
} RecordingAnswerCtx;
// a string member of the arguments, its text and length, "" where it is none
EMBED_INLINE const char *answer_text(const RecordingAnswerCtx *args)
{
    const Json *json = args->json;
    const char *name = args->name;
    unsigned long long *length = args->length;
    const unsigned int node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                         .object = args->arguments, .name = name);
    const char *const text = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                        .node = node, .type = CFG_JSON_STRING)
                                 ? EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                              .json_read = json, .node = node, .length_pointer = length)
                                 : NULL;
    if (text == NULL)
    {
        *length = 0ULL;
        return "";
    }
    return text;
}

EMBED_INLINE void answer_threads(const RecordingAnswerCtx *args)
{
    const CliRecording *const recording = &s_cli_replay->recording;
    mmgr_line_put(args->body, "{\"threads\":[");
    if (recording->thread_count == 0u)
    {
        mmgr_line_put(args->body, "{\"id\":1,\"name\":\"MainThread\"}");
    }
    for (unsigned int at = 0u; at < recording->thread_count; at += 1u)
    {
        char name[CLI_RECORDING_NAME_BYTES];
        (void)EMBED_CALL(cli_recording_at_frames_internal.name, CliRecordingAtFramesCtx,
                         .at = EMBED_CALL(cli_recording_index_internal.thread_name, CliRecordingIndexCtx, .index = at),
                         .name_out = name, .name_capacity = sizeof(name));
        mmgr_line_put(args->body, (at > 0u) ? ",{\"id\":" : "{\"id\":");
        mmgr_line_decimal(args->body,
                          EMBED_CALL(cli_recording_index_internal.thread_id, CliRecordingIndexCtx, .index = at), 1u);
        mmgr_line_put(args->body, ",\"name\":");
        EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->body,
                   .text_bytes = (const unsigned char *)name,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}));
        mmgr_line_ch(args->body, '}');
    }
    mmgr_line_put(args->body, "]}");
}

// the stack of a thread, located at its own last step where the replay is on another's
EMBED_INLINE void answer_stack(const RecordingAnswerCtx *args)
{
    const Json *json = args->json;
    unsigned long long thread = 0ULL;
    if (!EMBED_CALL(cli_recording_json_internal.replay_integer, CliRecordingJsonCtx, .json = json,
                    .id = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                     .object = args->arguments, .name = "threadId"),
                    .value = &thread))
    {
        thread = cli_replay_thread();
    }
    unsigned int at = s_cli_replay->at;
    for (unsigned int one = s_cli_replay->at + 1u; one > 0u; one -= 1u)
    {
        if (EMBED_CALL(cli_recording_serial_step_internal.replay_thread_get, CliRecordingSerialStepCtx,
                       .step = one - 1u) == thread)
        {
            at = one - 1u;
            break;
        }
    }
    const unsigned int count = EMBED_CALL(cli_recording_at_frames_internal.stack, CliRecordingAtFramesCtx, .at = at,
                                          .frames = s_existing, .capacity = 512u);
    mmgr_line_put(args->body, "{\"stackFrames\":[");
    for (unsigned int frame = 0u; frame < count; frame += 1u)
    {
        if (frame > 0u)
        {
            mmgr_line_ch(args->body, ',');
        }
        EMBED_CALL(cli_recording_serial_step_internal.replay_frame_write, CliRecordingSerialStepCtx, .out = args->body,
                   .serial = s_existing[frame][0], .step = s_existing[frame][1]);
    }
    mmgr_line_put(args->body, "],\"totalFrames\":");
    mmgr_line_decimal(args->body, count, 1u);
    mmgr_line_ch(args->body, '}');
}

EMBED_INLINE void answer_variables(const RecordingAnswerCtx *args)
{
    const Json *json = args->json;
    unsigned long long serial = 0ULL;
    if (!EMBED_CALL(cli_recording_json_internal.replay_integer, CliRecordingJsonCtx, .json = json,
                    .id = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                     .object = args->arguments, .name = "variablesReference"),
                    .value = &serial) ||
        (serial >= s_cli_replay->recording.frame_max))
    {
        serial = 0ULL;
    }
    CliRecordedValue *values = NULL;
    const unsigned int count =
        EMBED_CALL(cli_recording_at_internal.values, CliRecordingAtCtx, .serial = (unsigned int)serial,
                   .at = s_cli_replay->at, .reserved = &values, .max = CLI_REPLAY_VALUES, .owner = g_debug_owner);
    mmgr_line_put(args->body, "{\"variables\":[");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(args->body, (at > 0u) ? ",{\"name\":" : "{\"name\":");
        EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->body,
                   .text_bytes = (const unsigned char *)values[at].name,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = values[at].name, .cap = POOL_BYTES}));
        mmgr_line_put(args->body, ",\"value\":");
        EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->body,
                   .text_bytes = (const unsigned char *)values[at].value,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = values[at].value, .cap = POOL_BYTES}));
        mmgr_line_put(args->body, ",\"type\":\"\",\"variablesReference\":0}");
    }
    mmgr_line_put(args->body, "]}");
    g_platform_guard->buf_release(values, g_debug_owner);
}

// a name looked up in the frame, then in each module's frame located, one whose caller is none
EMBED_INLINE int answer_evaluate(const RecordingAnswerCtx *args)
{
    const Json *json = args->json;
    unsigned long long length = 0ULL;
    const char *name = EMBED_CALL(answer_text, RecordingAnswerCtx, .json = json, .arguments = args->arguments,
                                  .name = "expression", .length = &length);
    const unsigned long long lead = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = name,
                                               .at = 0ULL, .size = length, .set = " \t\n\r");
    name += lead;
    length -= lead;
    length =
        EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = name, .at = length, .set = " \t\n\r");
    const unsigned int serial =
        EMBED_CALL(cli_recording_json_internal.replay_frame_get, CliRecordingJsonCtx, .json = json,
                   .id = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                    .object = args->arguments, .name = "frameId"));
    const unsigned int count = EMBED_CALL(cli_recording_at_frames_internal.stack, CliRecordingAtFramesCtx,
                                          .at = s_cli_replay->at, .frames = s_existing, .capacity = 512u);
    for (unsigned int frame = 0u; frame <= count; frame += 1u)
    {
        const unsigned int one = (frame == 0u) ? serial : s_existing[frame - 1u][0];
        const CliRecordedFrame located =
            EMBED_CALL(cli_recording_index_internal.frame, CliRecordingIndexCtx, .index = one);
        // The stack holds only frames with a step at or before the replay's, and a frame's first step marks it seen.
        // Thus the read marked each frame of the stack seen
        if ((frame > 0u) && !(located.seen && (located.parent == 0u))) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/6
        {
            continue;
        }
        CliRecordedValue *values = NULL;
        const unsigned int value_count =
            EMBED_CALL(cli_recording_at_internal.values, CliRecordingAtCtx, .serial = one, .at = s_cli_replay->at,
                       .reserved = &values, .max = CLI_REPLAY_VALUES, .owner = g_debug_owner);
        for (unsigned int at = 0u; at < value_count; at += 1u)
        {
            if ((cellul.len(&(CatenaFinitaCfg){.src = values[at].name, .cap = POOL_BYTES}) == length) &&
                (memor.cmp(&(MemoriaCfg){.src = values[at].name, .other = name, .bytes = length}) == 0))
            {
                mmgr_line_put(args->body, "{\"result\":");
                EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->body,
                           .text_bytes = (const unsigned char *)values[at].value,
                           .length = cellul.len(&(CatenaFinitaCfg){.src = values[at].value, .cap = POOL_BYTES}));
                mmgr_line_put(args->body, ",\"type\":\"\",\"variablesReference\":0}");
                g_platform_guard->buf_release(values, g_debug_owner);
                return 1;
            }
        }
        g_platform_guard->buf_release(values, g_debug_owner);
    }
    char variable[NAME_MAX_LEN];
    VerbaLinea variable_line = {variable, sizeof(variable), 0ULL};
    (void)mmgr_line_put_n(&variable_line, name, length);
    (void)mmgr_line_finish(&variable_line);
    command_line_message_put(&(MessageCfg){.id = "recording.variable-not-recorded",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"name"},
                                           .values = (const char *const[]){variable},
                                           .count = 1u});
    return 0;
}

EMBED_INLINE int answer_exception(const RecordingAnswerCtx *args)
{
    const CliRecording *const recording = &s_cli_replay->recording;
    for (unsigned int at = 0u; at < recording->raised_count; at += 1u)
    {
        const CliRecordedRaise raised =
            EMBED_CALL(cli_recording_index_internal.raise, CliRecordingIndexCtx, .index = at);
        if (raised.step == s_cli_replay->at)
        {
            char type[CLI_RECORDING_NAME_BYTES];
            char message[CLI_RECORDING_NAME_BYTES];
            (void)EMBED_CALL(cli_recording_at_frames_internal.name, CliRecordingAtFramesCtx, .at = raised.type,
                             .name_out = type, .name_capacity = sizeof(type));
            (void)EMBED_CALL(cli_recording_at_frames_internal.name, CliRecordingAtFramesCtx, .at = raised.message,
                             .name_out = message, .name_capacity = sizeof(message));
            mmgr_line_put(args->body, "{\"exceptionId\":");
            EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->body,
                       .text_bytes = (const unsigned char *)type,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = type, .cap = POOL_BYTES}));
            mmgr_line_put(args->body, ",\"description\":");
            EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->body,
                       .text_bytes = (const unsigned char *)message,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = message, .cap = POOL_BYTES}));
            mmgr_line_put(args->body, ",\"breakMode\":\"always\"}");
            return 1;
        }
    }
    mmgr_line_put(args->err_msg, command_line_message("recording-answer.no-exception-raised-step"));
    return 0;
}

// a move made: the client notified the run went on, then where it stopped
EMBED_INLINE void answer_move(const RecordingAnswerCtx *args)
{
    Dap *dap = args->dap;
    unsigned int step = s_cli_replay->at;
    const char *const reason = EMBED_CALL(cli_recording_how_internal.replay_go, CliRecordingHowCtx,
                                          .how = args->command, .step_pointer = &step);
    s_cli_replay->at = step;
    char out_buf[256];
    VerbaLinea out = {out_buf, sizeof(out_buf), 0ULL};
    mmgr_line_put(&out, "{\"type\":\"event\",\"event\":\"continued\",\"body\":{\"threadId\":");
    mmgr_line_decimal(&out, cli_replay_thread(), 1u);
    mmgr_line_put(&out, ",\"allThreadsContinued\":true}}");
    (void)EMBED_CALL(dap_message.send, DapMessageCfg, .dap = dap, .message = out.out, .size = out.at);
    EMBED_CALL(cli_recording_dap_reason_internal.replay_stopped_send, CliRecordingDapReasonCtx, .dap = dap,
               .reason = reason);
    mmgr_line_put(args->body, "{\"allThreadsContinued\":true}");
}

// The history of a name as the call writes it: where it goes, the path of the frame's file, and whether it wrote one
// yet
typedef struct
{
    VerbaLinea *body;
    const char *path;
    int written;
} CliReplayHistory;

static void answer_change(const EachStepLineValueCfg *args)
{
    CliReplayHistory *const history = (CliReplayHistory *)args->context;
    mmgr_line_put(history->body, history->written ? ",{\"step\":" : "{\"step\":");
    history->written = 1;
    mmgr_line_decimal(history->body, args->step, 1u);
    mmgr_line_put(history->body, ",\"line\":");
    mmgr_line_decimal(history->body, args->line, 1u);
    mmgr_line_put(history->body, ",\"path\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = history->body,
               .text_bytes = (const unsigned char *)history->path,
               .length = cellul.len(&(CatenaFinitaCfg){.src = history->path, .cap = POOL_BYTES}));
    mmgr_line_put(history->body, ",\"value\":");
    if (args->value != NULL)
    {
        EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = history->body,
                   .text_bytes = (const unsigned char *)args->value,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = args->value, .cap = POOL_BYTES}));
    }
    else
    {
        mmgr_line_put(history->body, "null");
    }
    mmgr_line_put(history->body, (args->step < s_cli_replay->at) ? ",\"before\":true}" : ",\"before\":false}");
}

EMBED_INLINE void answer_history(const RecordingAnswerCtx *args)
{
    const Json *json = args->json;
    char name[PATH_MAX_LEN];
    unsigned long long length = 0ULL;
    const char *const text = EMBED_CALL(answer_text, RecordingAnswerCtx, .json = json, .arguments = args->arguments,
                                        .name = "name", .length = &length);
    VerbaLinea needle = {name, sizeof(name), 0ULL};
    mmgr_line_put_n(&needle, text, length);
    mmgr_line_finish(&needle);
    const unsigned int serial =
        EMBED_CALL(cli_recording_json_internal.replay_frame_get, CliRecordingJsonCtx, .json = json,
                   .id = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                    .object = args->arguments, .name = "frameId"));
    char path[PATH_MAX_LEN];
    char file[PATH_MAX_LEN];
    EMBED_CALL(cli_recording_relative_internal.replay_full, CliRecordingRelativeCtx,
               .relative = EMBED_CALL(cli_recording_serial_step_internal.replay_file_get, CliRecordingSerialStepCtx,
                                      .serial = serial, .path_out = file),
               .full = path);
    CliReplayHistory history = {args->body, path, 0};
    mmgr_line_put(args->body, "{\"changes\":[");
    EMBED_CALL(cli_recording_serial_internal.history, CliRecordingSerialCtx, .serial = serial, .name = name,
               .each = answer_change, .context = &history);
    mmgr_line_put(args->body, "],\"at\":");
    mmgr_line_decimal(args->body, s_cli_replay->at, 1u);
    mmgr_line_ch(args->body, '}');
}

static int cli_replay_answer(const CliRecordingDapCtx *args)
{
    const int ready = (s_cli_replay->recording.step_count > 0u);
    const int moves =
        (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "continue", .cap = POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "next", .cap = POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "stepIn", .cap = POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "stepOut", .cap = POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "stepBack", .cap = POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "reverseContinue", .cap = POOL_BYTES}));
    unsigned long long step = 0ULL;
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "threads", .cap = POOL_BYTES}))
    {
        EMBED_CALL(answer_threads, RecordingAnswerCtx, .body = args->body);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "pause", .cap = POOL_BYTES}))
    {
        mmgr_line_put(args->body, "null");
        return 1;
    }
    if (!ready)
    {
        mmgr_line_put(args->err_msg, command_line_message("recording-answer.run-still-being-recorded"));
        return 0;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "stackTrace", .cap = POOL_BYTES}))
    {
        EMBED_CALL(answer_stack, RecordingAnswerCtx, .json = args->json, .arguments = args->arguments,
                   .body = args->body);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "scopes", .cap = POOL_BYTES}))
    {
        mmgr_line_put(args->body,
                      "{\"scopes\":[{\"name\":\"Locals\",\"presentationHint\":\"locals\",\"variablesReference\":");
        mmgr_line_decimal(
            args->body,
            EMBED_CALL(cli_recording_json_internal.replay_frame_get, CliRecordingJsonCtx, .json = args->json,
                       .id = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                        .object = args->arguments, .name = "frameId")),
            1u);
        mmgr_line_put(args->body, ",\"expensive\":false}]}");
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "variables", .cap = POOL_BYTES}))
    {
        EMBED_CALL(answer_variables, RecordingAnswerCtx, .json = args->json, .arguments = args->arguments,
                   .body = args->body);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "evaluate", .cap = POOL_BYTES}))
    {
        return EMBED_CALL(answer_evaluate, RecordingAnswerCtx, .json = args->json, .arguments = args->arguments,
                          .body = args->body, .err_msg = args->err_msg);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "exceptionInfo", .cap = POOL_BYTES}))
    {
        return EMBED_CALL(answer_exception, RecordingAnswerCtx, .body = args->body, .err_msg = args->err_msg);
    }
    if (moves)
    {
        EMBED_CALL(answer_move, RecordingAnswerCtx, .dap = args->dap, .command = args->command, .body = args->body);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "orior/history", .cap = POOL_BYTES}))
    {
        EMBED_CALL(answer_history, RecordingAnswerCtx, .json = args->json, .arguments = args->arguments,
                   .body = args->body);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "orior/goto", .cap = POOL_BYTES}))
    {
        if (!EMBED_CALL(cli_recording_json_internal.replay_integer, CliRecordingJsonCtx, .json = args->json,
                        .id = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                         .object = args->arguments, .name = "step"),
                        .value = &step) ||
            (step >= s_cli_replay->recording.step_count))
        {
            mmgr_line_put(args->err_msg, command_line_message("recording-answer.no-such-step"));
            return 0;
        }
        s_cli_replay->at = (unsigned int)step;
        EMBED_CALL(cli_recording_dap_reason_internal.replay_stopped_send, CliRecordingDapReasonCtx, .dap = args->dap,
                   .reason = "goto");
        mmgr_line_put(args->body, "null");
        return 1;
    }
    command_line_message_put(&(MessageCfg){.id = "recording-answer.recorded-run-does-not",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"command"},
                                           .values = (const char *const[]){args->command},
                                           .count = 1u});
    return 0;
}

// The run that a replay steps through. The shim runs the program and reports its output as it
// comes. When the run ends, the file reads the recording, reports what it holds, and ends the run

// the bytes of one line of the run's output reported
#define CLI_RECORDING_OUTPUT_LINE 65536u
// One reader of the output or the errors of the run: the pipe, and the category of its lines in the report. Then the
// line so far, and the event that reports it
typedef struct
{
    unsigned long long pipe;
    const char *category;
    char line[CLI_RECORDING_OUTPUT_LINE];
    char out_buf[(CLI_RECORDING_OUTPUT_LINE * 6u) + 256u];
    Thread thread;
} CliRecordingReader;

// The run under the recorder: its process, and whether it continues while the adapter has not ended it. Then whether
// its readers continue, and the adapter that they report to. Then its out file, the readers, its words and PATH. Last,
// the count of recorded runs, which gives the name of each out file
static PlatformProgram s_running;
static int s_has_running;
static embed_atomic_u32 s_going;
static embed_atomic_u32 s_readers;
static Dap *s_dap;
static char s_out[PATH_MAX_LEN];
static CliRecordingReader s_output;
static CliRecordingReader s_errors;
static Words s_words;
static char s_path[PATH_MAX_LEN * 8u];
static unsigned long long s_recordings;
static Wake s_wake = WAKE_INIT;

// the run ended where it goes on; and the same, then waited for until its readers end
static void cli_recording_run_kill(void)
{
    if (s_has_running)
    {
        EMBED_CALL(cols_internal.spawn_kill, ColsCtx, .spawned_read = &s_running);
        s_has_running = 0;
    }
}

static void cli_recording_run_end(void)
{
    cli_recording_run_kill();
    unsigned int wake_seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_wake);
    while (EMBED_ATOMIC_LOAD(&s_going) != 0u)
    {
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_wake, .seen = wake_seen);
        wake_seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_wake);
    }
}

typedef struct
{
    CliRecordingReader *reader;
    unsigned long long size;
} RecordingServeCtx;
// a line of the run's output or errors sent to the client as an output event, the newline that ends it retained
EMBED_INLINE void serve_line_emit(const RecordingServeCtx *args)
{
    unsigned long long size = args->size;
    VerbaLinea out = {args->reader->out_buf, sizeof(args->reader->out_buf), 0ULL};
    mmgr_line_put(&out, "{\"type\":\"event\",\"event\":\"output\",\"body\":{\"category\":\"");
    mmgr_line_put(&out, args->reader->category);
    mmgr_line_put(&out, "\",\"output\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &out,
               .text_bytes = (const unsigned char *)args->reader->line, .length = size);
    mmgr_line_put(&out, "}}");
    (void)EMBED_CALL(dap_message.send, DapMessageCfg, .dap = s_dap, .message = out.out, .size = out.at);
}

// What the run writes to one pipe read until it ends, a line at a time, a line longer than the capacity sent in pieces.
// 1 where the pipe ended, 0 where the pool refused a pass first. The read blocks onto the reader's own stack with no
// pass of the pool, and the send of each piece's lines takes a pass
EMBED_INLINE int serve_lines(const RecordingServeCtx *args)
{
    char piece[4096];
    unsigned long long used = 0ULL;
    PlatformPoolPass pass;
    for (unsigned long long count =
             EMBED_CALL(capacity_pipe_handle_internal.spawn_read, CapacityPipeHandleCtx,
                        .pipe_handle = args->reader->pipe, .piece = piece, .capacity = sizeof(piece));
         count > 0ULL; count = EMBED_CALL(capacity_pipe_handle_internal.spawn_read, CapacityPipeHandleCtx,
                                          .pipe_handle = args->reader->pipe, .piece = piece, .capacity = sizeof(piece)))
    {
        if (!platform_pool_pass_entered(&pass))
        {
            return 0;
        }
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            args->reader->line[used] = piece[at];
            used += 1ULL;
            if ((piece[at] == '\n') || (used == CLI_RECORDING_OUTPUT_LINE))
            {
                EMBED_CALL(serve_line_emit, RecordingServeCtx, .reader = args->reader, .size = used);
                used = 0ULL;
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
        EMBED_CALL(serve_line_emit, RecordingServeCtx, .reader = args->reader, .size = used);
    }
    platform_pool_pass_left(&pass);
    return 1;
}

// A reader's end. The last reader waits on the run and lets its process go. Then it passes the adapter the recording
// with the code that the run ended with, none where a stop or a signal ended it.
//
// One fetch-sub lowers the count of readers. Thus the reader that takes it to 0 alone is the last. Where the pool
// refused a pass, the process ends. The last reader then ends the run's static state alone, and a wait on the run ends
static void serve_read(void *context)
{
    CliRecordingReader *const reader = (CliRecordingReader *)context;
    const int open = EMBED_CALL(serve_lines, RecordingServeCtx, .reader = reader);
    const int last = (EMBED_CALL(embed_atomic_u32_table.fetch_sub, EmbedAtomicU32FetchSubCfg, .word = &s_readers,
                                 .value = 1u) == 1u);
    if (!last)
    {
        return;
    }
    PlatformPoolPass pass;
    if (!open || !platform_pool_pass_entered(&pass))
    {
        EMBED_ATOMIC_STORE(&s_going, 0u);
        EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_wake);
        return;
    }
    const long long status = EMBED_CALL(spawned_internal.spawn_wait, SpawnedCtx, .spawned = &s_running);
    const int has_code = s_has_running && (status >= 0LL);
    s_has_running = 0;
    EMBED_CALL(spawned_internal.spawn_close, SpawnedCtx, .spawned = &s_running);
    char recorded[PATH_MAX_LEN * 2u];
    VerbaLinea out = {recorded, sizeof(recorded), 0ULL};
    mmgr_line_put(&out, "{\"type\":\"orior\",\"event\":\"recorded\",\"out\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &out,
               .text_bytes = (const unsigned char *)s_out,
               .length = cellul.len(&(CatenaFinitaCfg){.src = s_out, .cap = POOL_BYTES}));
    mmgr_line_put(&out, ",\"code\":");
    if (has_code)
    {
        mmgr_line_decimal_signed(&out, status);
    }
    else
    {
        mmgr_line_put(&out, "null");
    }
    mmgr_line_ch(&out, '}');
    // The call lets the run go before it gives the recording to the adapter. A record that waits on this end, on the
    // thread of the adapter, then does not wait while the adapter takes the message
    Dap *const dap = s_dap;
    EMBED_ATOMIC_STORE(&s_going, 0u);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_wake);
    (void)EMBED_CALL(dap_message.itself, DapMessageCfg, .dap = dap, .message = out.out, .size = out.at);
    EMBED_CALL(debug_dap.unref, DapCfg, .dap = dap);
    platform_pool_pass_left(&pass);
}

// the program run under the recorder, the shim given it as its input, its output sent as it comes: 1, or 0 with why
// given. The call first ends a run that the replay recorded before
static int cli_recording_run(const CliRecordingDapCtx *args)
{
    Dap *dap = args->dap;
    char python[PATH_MAX_LEN];
    if (s_cli_replay->python[0] != '\0')
    {
        memor.cpy(&(MemoriaCfg){
            .dst = python,
            .src = s_cli_replay->python,
            .bytes = cellul.len(&(CatenaFinitaCfg){.src = s_cli_replay->python, .cap = POOL_BYTES}) + 1u});
    }
    else if (!EMBED_CALL(cli_test_runs.test_python, CliTestRunsCfg, .python = python))
    {
        mmgr_line_put(args->err_msg, command_line_message("profile.cannot-find-python-set"));
        return 0;
    }
    cli_recording_run_end();
    char temporary[PATH_MAX_LEN];
    char name[96];
    VerbaLinea name_line = {name, sizeof(name), 0ULL};
    mmgr_line_put(&name_line, "orior-recording-");
    mmgr_line_decimal(&name_line, process_own(), 1u);
    mmgr_line_ch(&name_line, '-');
    mmgr_line_decimal(&name_line, s_recordings, 1u);
    mmgr_line_put(&name_line, ".jsonl");
    mmgr_line_finish(&name_line);
    s_recordings += 1ULL;
    EMBED_CALL(folder_internal.temp_folder, FolderCtx, .folder_out = temporary);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = temporary, .relative = name, .joined = s_out);
    EMBED_CALL(toolchains_count_path.run_path, ToolchainsCountPathCfg, .path = s_path, .size = sizeof(s_path));
    const PlatformSetting settings[2] = {{"PATH", s_path}, {"PYTHONUNBUFFERED", "1"}};
    s_words.count = 0u;
    s_words.used = 0u;
    s_words.full = 0;
    const char *const words[5] = {python, "-", s_out, s_cli_replay->root, s_cli_replay->program};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = &s_words,
                   .word_text = words[at]);
    }
    memor.set(&(MemoriaCfg){.dst = &s_running, .val = 0, .bytes = sizeof(s_running)});
    if (!EMBED_CALL(words_err_msg_internal.spawn_feed, WordsErrMsgCtx, .spawned = &s_running,
                    .words = s_words.word_text, .folder = s_cli_replay->root, .settings = settings, .count = 2u,
                    .detached = 1, .err_msg = args->err_msg))
    {
        mmgr_line_put(args->err_msg, ": ");
        mmgr_line_put(args->err_msg, python);
        return 0;
    }
    const int supplied = EMBED_CALL(
        pipe_handle_internal.spawn_write, PipeHandleCtx, .pipe_handle = s_running.in, .bytes = s_cli_recording_shim,
        .size = cellul.len(&(CatenaFinitaCfg){.src = s_cli_recording_shim, .cap = POOL_BYTES}));
    EMBED_CALL(spawned_internal.spawn_input_close, SpawnedCtx, .spawned = &s_running);
    if (!supplied)
    {
        EMBED_CALL(cols_internal.spawn_kill, ColsCtx, .spawned_read = &s_running);
        (void)EMBED_CALL(spawned_internal.spawn_wait, SpawnedCtx, .spawned = &s_running);
        EMBED_CALL(spawned_internal.spawn_close, SpawnedCtx, .spawned = &s_running);
        command_line_message_put(&(MessageCfg){.id = "recording-serve.cannot-give-shim",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"python"},
                                               .values = (const char *const[]){python},
                                               .count = 1u});
        return 0;
    }
    EMBED_CALL(debug_dap.ref, DapCfg, .dap = dap);
    s_dap = dap;
    s_has_running = 1;
    EMBED_ATOMIC_STORE(&s_going, 1u);
    EMBED_ATOMIC_STORE(&s_readers, 2u);
    s_output.pipe = s_running.out;
    s_output.category = "stdout";
    s_output.thread = (Thread){serve_read, &s_output};
    s_errors.pipe = s_running.err;
    s_errors.category = "stderr";
    s_errors.thread = (Thread){serve_read, &s_errors};
    if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_errors.thread))
    {
        serve_read(&s_errors);
    }
    if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_output.thread))
    {
        serve_read(&s_output);
    }
    return 1;
}

// The call reads the recording from the recorder and sends what it holds. The replay stops at the first breakpoint
// that it reaches, or at the first raise where raises stop it. Otherwise it stops at its first step
static void cli_recording_on_record(const CliRecordingDapJsonCtx *args)
{
    Dap *dap = args->dap;
    unsigned int message = args->message;
    const CliRecording *const recording = &s_cli_replay->recording;
    char out[PATH_MAX_LEN];
    unsigned long long length = 0ULL;
    const char *const path =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                      .object = message, .name = "out"),
                   .length_pointer = &length);
    VerbaLinea out_line = {out, sizeof(out), 0ULL};
    mmgr_line_put_n(&out_line, (path != NULL) ? path : "", length);
    mmgr_line_finish(&out_line);
    EMBED_CALL(cli_recording_path_internal.read, CliRecordingPathCtx, .path = out);
    const unsigned int code_node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                              .object = message, .name = "code");
    const char *const written = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json,
                                           .node = code_node, .type = CFG_JSON_NUMBER)
                                    ? args->json->text + args->json->node[code_node].text
                                    : NULL;
    const unsigned long long digits = (written != NULL) ? args->json->node[code_node].length : 0ULL;
    const int negative = (digits > 0ULL) && (written[0] == '-');
    int has_code = recording->has_code || ((digits > (negative ? 1ULL : 0ULL)) && (digits <= 19ULL));
    long long code = 0LL;
    for (unsigned long long at = negative ? 1ULL : 0ULL; !recording->has_code && has_code && (at < digits); at += 1ULL)
    {
        // Explicit cast reads the byte as its code point
        has_code = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)written[at]});
        code = (code * 10LL) + (long long)(written[at] - '0');
    }
    if (recording->has_code)
    {
        code = recording->code;
    }
    else if (negative)
    {
        code = -code;
    }
    char line_buf[512];
    VerbaLinea line = {line_buf, sizeof(line_buf), 0ULL};
    char number[32];
    VerbaLinea number_line = {number, sizeof(number), 0ULL};
    mmgr_line_decimal_signed(&number_line, code);
    (void)mmgr_line_finish(&number_line);
    const char *const whole = has_code ? "recording-serve.recorded-exit-code" : "recording-serve.recorded-exit-unknown";
    const char *const said = (recording->step_count == 0u) ? "recording-serve.nothing-recorded"
                             : recording->cut              ? "recording-serve.recorded-first"
                                                           : whole;
    command_line_message_put(&(MessageCfg){.id = said,
                                           .out = &line,
                                           .names = (const char *const[]){"code"},
                                           .values = (const char *const[]){number},
                                           .count = 1u,
                                           .number_names = (const char *const[]){"count"},
                                           .numbers = (const unsigned long long[]){recording->step_count},
                                           .number_count = 1u});
    mmgr_line_ch(&line, '\n');
    char event_buf[1024];
    VerbaLinea event = {event_buf, sizeof(event_buf), 0ULL};
    mmgr_line_put(&event, "{\"type\":\"event\",\"event\":\"output\",\"body\":{\"category\":\"console\",\"output\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &event,
               .text_bytes = (const unsigned char *)line.out, .length = line.at);
    mmgr_line_put(&event, "}}");
    (void)EMBED_CALL(dap_message.send, DapMessageCfg, .dap = dap, .message = event.out, .size = event.at);
    if (recording->step_count == 0u)
    {
        const char terminated[] = "{\"type\":\"event\",\"event\":\"terminated\",\"body\":{}}";
        (void)EMBED_CALL(dap_message.send, DapMessageCfg, .dap = dap, .message = terminated,
                         .size = sizeof(terminated) - 1u);
        return;
    }
    unsigned int first = recording->step_count;
    for (unsigned int step = 0u; (step < recording->step_count) && (first == recording->step_count); step += 1u)
    {
        first =
            (EMBED_CALL(cli_recording_serial_step_internal.replay_at_breakpoint, CliRecordingSerialStepCtx,
                        .step = step) ||
             EMBED_CALL(cli_recording_serial_step_internal.replay_at_raise, CliRecordingSerialStepCtx, .step = step))
                ? step
                : first;
    }
    s_cli_replay->at = (first < recording->step_count) ? first : 0u;
    const char *reason;
    if (first == recording->step_count)
    {
        reason = "start";
    }
    else if (EMBED_CALL(cli_recording_serial_step_internal.replay_at_raise, CliRecordingSerialStepCtx, .step = first) &&
             !EMBED_CALL(cli_recording_serial_step_internal.replay_at_breakpoint, CliRecordingSerialStepCtx,
                         .step = first))
    {
        reason = "exception";
    }
    else
    {
        reason = "breakpoint";
    }
    EMBED_CALL(cli_recording_dap_reason_internal.replay_stopped_send, CliRecordingDapReasonCtx, .dap = dap,
               .reason = reason);
}

// The shim a recorded run runs under: its out file, the tree's folder, the program, then the
// program's words
