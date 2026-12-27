// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// db_lite.c: a SQLite database open in a process of the tree's Python. The shim is in a file of orior's own temporary
// folder, and runs from it. Also a request written a line at a time, and its answer read back a line. The call reads
// its rows a few lines at a time, and sends an interrupt from another thread. Each process's place is a cell taken as
// it opens and given back as it closes. Its place here is empty while none is open in it
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/develop/servers/lsp.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../tests/test_runs.h"
#include "db_internal.h"

// the shim of SQLite, a program of Python. It reads one request a line and answers one a line, in JSON. A thread of
// its own takes an interrupt to the statement that runs
static const char s_shim[] =
    "import json, queue, sqlite3, sys, threading, urllib.parse\n"
    "\n"
    "conn = None\n"
    "cursor = None\n"
    "jobs = queue.Queue()\n"
    "\n"
    "def emit(value):\n"
    "    sys.stdout.write(json.dumps(value) + \"\\n\")\n"
    "    sys.stdout.flush()\n"
    "\n"
    "def read():\n"
    "    for line in sys.stdin:\n"
    "        request = json.loads(line)\n"
    "        if \"interrupt\" in request:\n"
    "            if conn is not None:\n"
    "                conn.interrupt()\n"
    "            continue\n"
    "        jobs.put(request)\n"
    "    jobs.put(None)\n"
    "\n"
    "def displayed(value):\n"
    "    if value is None:\n"
    "        return None\n"
    "    if isinstance(value, bytes):\n"
    "        return \"0x\" + value[:256].hex().upper() + (\"\xE2\x80\xA6 (%d bytes)\" % len(value) if len(value) > 256 "
    "else \"\")\n"
    "    return str(value)\n"
    "\n"
    "threading.Thread(target=read, daemon=True).start()\n"
    "while True:\n"
    "    request = jobs.get()\n"
    "    if request is None:\n"
    "        break\n"
    "    try:\n"
    "        if \"open\" in request:\n"
    "            uri = \"file:\" + urllib.parse.quote(request[\"open\"]) + (\"?mode=ro\" if request.get(\"readonly\") "
    "else "
    "\"?mode=rwc\")\n"
    "            conn = sqlite3.connect(uri, uri=True, isolation_level=None, check_same_thread=False)\n"
    "            emit({\"version\": sqlite3.sqlite_version, \"tx\": False})\n"
    "        elif \"start\" in request:\n"
    "            cursor = conn.execute(request[\"start\"])\n"
    "            if cursor.description is None:\n"
    "                count = cursor.rowcount\n"
    "                cursor = None\n"
    "                emit({\"done\": \"%d row%s affected\" % (count, \"\" if count == 1 else \"s\") if count >= 0 else "
    "\"\", \"tx\": conn.in_transaction})\n"
    "            else:\n"
    "                emit({\"columns\": [one[0] for one in cursor.description], \"tx\": conn.in_transaction})\n"
    "        elif \"rows\" in request:\n"
    "            rows = cursor.fetchmany(request[\"rows\"]) if cursor is not None else []\n"
    "            types = [None] * (len(rows[0]) if rows else 0)\n"
    "            for row in rows:\n"
    "                for at, value in enumerate(row):\n"
    "                    if types[at] is None and value is not None:\n"
    "                        types[at] = type(value).__name__\n"
    "            done = cursor is None or len(rows) < request[\"rows\"]\n"
    "            if done:\n"
    "                cursor = None\n"
    "            emit({\"rows\": [[displayed(value) for value in row] for row in rows], \"types\": types, \"done\": "
    "done, "
    "\"tx\": conn.in_transaction})\n"
    "    except sqlite3.Error as error:\n"
    "        cursor = None\n"
    "        emit({\"error\": str(error), \"code\": type(error).__name__, \"tx\": conn.in_transaction if conn is not "
    "None "
    "else False})\n";

// The records of the databases, one for each database open at once, and the stamp of each place's grant. A record
// holds its child process. Thus the records stay fixed outside the pool, where they punch no hole in the persistent
// tier. The holder of a place alone reads and writes its record and its stamp
static CliDbLite s_places[CLI_DB_LITES];
static embed_word s_stamps[CLI_DB_LITES];

// The places as a ticket ring of embedded_types, one place for each record, behind its turnstiles. Then the next ticket
EMBED_STATIC_ASSERT((CLI_DB_LITES & (CLI_DB_LITES - 1u)) == 0u, "CLI_DB_LITES must be a power of two");
static EmbedTicketRingSlot s_place_slots[CLI_DB_LITES];
static EmbedTicketRing s_place_ring = {.mask = CLI_DB_LITES - 1u, .slots = s_place_slots};
static EmbedTurnstiles s_place_turnstiles;
static embed_atomic_u32 s_place_ticket;

typedef struct
{
    CliDbLite *lite;
    const char *line;
    unsigned long long size;
    CliDbFailure *failure;
    const CliDbLite *lite_read;
    const char *name;
    unsigned long long *start;
    unsigned long long *length;
    const char *request;
    char *path;
    const char *text;
    unsigned long long at;
    unsigned long long length_value;
    void (*each)(const EachItemSizeCfg *args);
    void *context;
} DbLiteCtx;
// the line written to the process's input: 1, or 0 with the failure given
EMBED_INLINE int lite_write(const DbLiteCtx *args)
{
    unsigned long long size = args->size;
    CliDbFailure *failure = args->failure;
    const int written = EMBED_CALL(pipe_handle_internal.spawn_write, PipeHandleCtx, .pipe_handle = args->lite->child.in,
                                   .bytes = args->line, .size = size) &&
                        EMBED_CALL(pipe_handle_internal.spawn_write, PipeHandleCtx, .pipe_handle = args->lite->child.in,
                                   .bytes = "\n", .size = 1ULL);
    if (!written)
    {
        EMBED_CALL(cli_db_wire.db_failure_set, CliDbWireCfg, .failure = failure, .broken = 1,
                   .message = command_line_message("db-lite.connection-broke-sqlite-s"));
    }
    return written;
}

// the next line the process prints read into its capacity, without its newline: 1, or 0 with the failure given
EMBED_INLINE int lite_line(const DbLiteCtx *args)
{
    CliDbFailure *failure = args->failure;
    args->lite->size = 0ULL;
    int fits = 1;
    for (;;)
    {
        if (args->lite->start == args->lite->end)
        {
            const unsigned long long got = EMBED_CALL(
                capacity_pipe_handle_internal.spawn_read, CapacityPipeHandleCtx, .pipe_handle = args->lite->child.out,
                .piece = (char *)args->lite->in, .capacity = EMBED_SIZEOF(args->lite->in));
            if (got == 0ULL)
            {
                EMBED_CALL(cli_db_wire.db_failure_set, CliDbWireCfg, .failure = failure, .broken = 1,
                           .message = command_line_message("db-lite.connection-broke-sqlite-s-2"));
                return 0;
            }
            args->lite->start = 0ULL;
            args->lite->end = got;
        }
        const unsigned char *const newline =
            memor.chr(&(MemoriaCfg){.src = args->lite->in + args->lite->start,
                                    .val = '\n',
                                    .bytes = (embed_word)(args->lite->end - args->lite->start)});
        const unsigned long long end =
            (newline != EMBED_NULL) ? (unsigned long long)(newline - args->lite->in) : args->lite->end;
        const unsigned long long piece = end - args->lite->start;
        fits = fits && (args->lite->size + piece < EMBED_SIZEOF(args->lite->line));
        if (fits)
        {
            memor.cpy(&(MemoriaCfg){.dst = args->lite->line + args->lite->size,
                                    .src = args->lite->in + args->lite->start,
                                    .bytes = (embed_word)piece});
            args->lite->size += piece;
        }
        args->lite->start = (newline != EMBED_NULL) ? end + 1u : end;
        if (newline != EMBED_NULL)
        {
            break;
        }
    }
    if (!fits)
    {
        EMBED_CALL(cli_db_wire.db_failure_set, CliDbWireCfg, .failure = failure,
                   .message = command_line_message("db-lite.sqlite-s-process-printed"));
    }
    return fits;
}

// a member of the line the process printed: its start and length, 0 where it has none
EMBED_INLINE int lite_member(const DbLiteCtx *args)
{
    const char *name = args->name;
    unsigned long long *start = args->start;
    unsigned long long *length = args->length;
    return EMBED_CALL(lsp_body.member, LspBodyCfg, .body = args->lite_read->line, .size_value = args->lite_read->size,
                      .name = name, .start = start, .length_pointer = length);
}

// `request` sent and its answer read into the line: whether a transaction is open recorded, and an error given as the
// failure. 1, or 0 with the failure given
EMBED_INLINE int lite_query(const DbLiteCtx *args)
{
    unsigned long long size = args->size;
    CliDbFailure *failure = args->failure;
    if (!EMBED_CALL(lite_write, DbLiteCtx, .lite = args->lite, .line = args->request, .size = size,
                    .failure = failure) ||
        !EMBED_CALL(lite_line, DbLiteCtx, .lite = args->lite, .failure = failure))
    {
        return 0;
    }
    unsigned long long start = 0ULL;
    unsigned long long length = 0ULL;
    if (!EMBED_CALL(json_tree_text.json_compact, JsonTreeTextCfg, .text = args->lite->line, .size = args->lite->size,
                    .out = &(VerbaLinea){EMBED_NULL, 0ULL, 0ULL}))
    {
        EMBED_CALL(cli_db_wire.db_failure_set, CliDbWireCfg, .failure = failure,
                   .message = command_line_message("db-lite.sqlite-s-process-printed-2"));
        return 0;
    }
    args->lite->in_transaction =
        EMBED_CALL(lite_member, DbLiteCtx, .lite_read = args->lite, .name = "tx", .start = &start, .length = &length) &&
        (length == 4u) &&
        (memor.cmp(&(MemoriaCfg){.src = args->lite->line + start, .other = "true", .bytes = 4u}) == 0);
    if (EMBED_CALL(lite_member, DbLiteCtx, .lite_read = args->lite, .name = "error", .start = &start,
                   .length = &length))
    {
        args->lite->read_state = 0;
        memor.set(&(MemoriaCfg){.dst = failure, .val = 0, .bytes = EMBED_SIZEOF(*failure)});
        (void)EMBED_CALL(lsp_capacity.string, LspCapacityCfg, .text = args->lite->line + start, .length = length,
                         .out_capacity = failure->message, .capacity = EMBED_SIZEOF(failure->message));
        if (EMBED_CALL(lite_member, DbLiteCtx, .lite_read = args->lite, .name = "code", .start = &start,
                       .length = &length))
        {
            (void)EMBED_CALL(lsp_capacity.string, LspCapacityCfg, .text = args->lite->line + start, .length = length,
                             .out_capacity = failure->code, .capacity = EMBED_SIZEOF(failure->code));
        }
        return 0;
    }
    return 1;
}

// whether the process wrote the shim's file, read and written with the write in a job of the shim ring
static int s_shim_written;
static JobRing s_shim_jobs = JOB_RING_INIT(s_shim_jobs);

// `run` with `context` run as one job of the shim ring
static void shim_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_shim_jobs, run, context);
}

EMBED_INLINE int lite_shim_run(const DbLiteCtx *args)
{
    char *path = args->path;
    char temporary[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    EMBED_CALL(folder_internal.temp_folder, FolderCtx, .folder_out = temporary);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = temporary, .relative = "orior-sqlite", .joined = folder);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = "orior_sqlite.py", .joined = path);
    if (!s_shim_written)
    {
        s_shim_written =
            EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder) &&
            EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = s_shim,
                       .size = cellul.len(&(CatenaFinitaCfg){.src = s_shim, .cap = POOL_BYTES}));
    }
    const int written = s_shim_written;
    return written;
}

// One call of lite_shim as a job of the shim: its arguments, and its result as the job ends
typedef struct
{
    const DbLiteCtx *args;
    int result;
} CliShimJobLiteShim;

// the job of lite_shim, run by the thread that holds the claim of the shim
static void lite_shim_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliShimJobLiteShim *const call = (CliShimJobLiteShim *)context;
    call->result = lite_shim_run(call->args);
}

// the shim written to orior's temporary folder, once, its path into `path`: 1, or 0 where it could not be
EMBED_INLINE int lite_shim(const DbLiteCtx *args)
{
    CliShimJobLiteShim call = {args, 0};
    shim_run(lite_shim_job, &call);
    return call.result;
}

CliDbLite *cli_db_lite_open(const CliDbFailureFileCtx *args)
{
    char python[PATH_MAX_LEN];
    char shim[PATH_MAX_LEN];
    if (!EMBED_CALL(cli_test_runs.test_python, CliTestRunsCfg, .python = python))
    {
        EMBED_CALL(cli_db_wire.db_failure_set, CliDbWireCfg, .failure = args->failure,
                   .message = command_line_message("db-lite.no-python-found-read"));
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->failure->hint,
                                             .src = command_line_message("db-lite.find-python-hint"),
                                             .cap = EMBED_SIZEOF(args->failure->hint)});
        return EMBED_NULL;
    }
    if (!EMBED_CALL(lite_shim, DbLiteCtx, .path = shim))
    {
        EMBED_CALL(cli_db_wire.db_failure_set, CliDbWireCfg, .failure = args->failure,
                   .message = command_line_message("db-lite.orior-s-sqlite-shim"));
        return EMBED_NULL;
    }
    CliDbLite *lite = EMBED_NULL;
    embed_word stamp = 0u;
    const unsigned int place = ticket_place_taken(&s_place_ring, &s_place_turnstiles, &s_place_ticket,
                                                  (unsigned char *)s_places, EMBED_SIZEOF(s_places[0]), &stamp);
    if (place < CLI_DB_LITES)
    {
        lite = &s_places[place];
        memor.set(&(MemoriaCfg){.dst = lite, .val = 0, .bytes = EMBED_SIZEOF(*lite)});
        s_stamps[place] = stamp;
    }
    if (lite == EMBED_NULL)
    {
        EMBED_CALL(cli_db_wire.db_failure_set, CliDbWireCfg, .failure = args->failure,
                   .message = command_line_message("db-lite.impero-many-sqlite-databases"));
        return EMBED_NULL;
    }
    lite->start = 0ULL;
    lite->end = 0ULL;
    lite->in_transaction = 0;
    lite->read_state = 0;
    lite->count = 0ULL;
    EMBED_CALL(toolchains_count_path.run_path, ToolchainsCountPathCfg, .path = lite->path_text,
               .size = EMBED_SIZEOF(lite->path_text));
    const PlatformSetting settings[2] = {{"PATH", lite->path_text}, {"PYTHONIOENCODING", "utf-8"}};
    const char *const words[5] = {python, "-I", "-u", shim, EMBED_NULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(words_err_msg_internal.spawn_feed, WordsErrMsgCtx, .spawned = &lite->child, .words = words,
                    .folder = EMBED_NULL, .settings = settings, .count = 2u, .detached = 1, .err_msg = &err_msg))
    {
        char message[ERR_MSG_MAX_LEN + 16u];
        VerbaLinea line = {message, EMBED_SIZEOF(message), 0ULL};
        mmgr_line_put(&line, "Python: ");
        mmgr_line_put_n(&line, err_msg.out, err_msg.at);
        mmgr_line_finish(&line);
        EMBED_CALL(cli_db_wire.db_failure_set, CliDbWireCfg, .failure = args->failure, .message = message);
        ticket_place_given(&s_place_ring, &s_place_turnstiles, s_stamps[place]);
        return EMBED_NULL;
    }
    char request[PATH_MAX_LEN * 2u];
    VerbaLinea query = {request, EMBED_SIZEOF(request), 0ULL};
    mmgr_line_put(&query, "{\"open\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &query,
               .text_bytes = (const unsigned char *)args->file,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->file, .cap = POOL_BYTES}));
    mmgr_line_put(&query, args->read_only ? ",\"readonly\":true}" : ",\"readonly\":false}");
    unsigned long long start = 0ULL;
    unsigned long long length = 0ULL;
    if (!EMBED_CALL(lite_query, DbLiteCtx, .lite = lite, .request = query.out, .size = query.at,
                    .failure = args->failure))
    {
        EMBED_CALL(cli_db_err_msg_internal.lite_close, CliDbErrMsgCtx, .lite = lite);
        return EMBED_NULL;
    }
    lite->version[0] = '\0';
    if (EMBED_CALL(lite_member, DbLiteCtx, .lite_read = lite, .name = "version", .start = &start, .length = &length))
    {
        (void)EMBED_CALL(lsp_capacity.string, LspCapacityCfg, .text = lite->line + start, .length = length,
                         .out_capacity = lite->version, .capacity = EMBED_SIZEOF(lite->version));
    }
    return lite;
}

void cli_db_lite_close(const CliDbErrMsgCtx *args)
{
    EMBED_CALL(spawned_internal.spawn_input_close, SpawnedCtx, .spawned = &args->lite->child);
    EMBED_CALL(cols_internal.spawn_kill, ColsCtx, .spawned_read = &args->lite->child);
    (void)EMBED_CALL(spawned_internal.spawn_wait, SpawnedCtx, .spawned = &args->lite->child);
    EMBED_CALL(spawned_internal.spawn_close, SpawnedCtx, .spawned = &args->lite->child);
    // the record lies in the table of the places, at or past its start
    ticket_place_given(&s_place_ring, &s_place_turnstiles, s_stamps[args->lite - s_places]);
}

int cli_db_lite_interrupt(const CliDbErrMsgCtx *args)
{
    static const char s_interrupt[] = "{\"interrupt\":true}\n";
    const int written = EMBED_CALL(pipe_handle_internal.spawn_write, PipeHandleCtx, .pipe_handle = args->lite->child.in,
                                   .bytes = s_interrupt, .size = EMBED_SIZEOF(s_interrupt) - 1u);
    if (!written)
    {
        mmgr_line_put(args->err_msg, command_line_message("db-lite.sqlite-process-does-not"));
    }
    return written;
}

// where the JSON value at `at` of `size` bytes of `text` ends: past it, or `size` where it runs on
EMBED_INLINE unsigned long long lite_value_end(const DbLiteCtx *args)
{
    unsigned long long at = args->at;
    unsigned int depth = 0u;
    int quoted = 0;
    for (; at < args->size; at += 1ULL)
    {
        const char one = args->text[at];
        if (quoted)
        {
            at += (one == '\\') ? 1ULL : 0ULL;
            quoted = (one != '"');
            if (!quoted && (depth == 0u))
            {
                return at + 1ULL;
            }
            continue;
        }
        if (one == '"')
        {
            quoted = 1;
        }
        else if ((one == '[') || (one == '{'))
        {
            depth += 1u;
        }
        else if ((one == ']') || (one == '}'))
        {
            // a closing bracket past a value at the top ends it before the bracket, and one that closes the value's
            // own after the bracket
            if (depth == 0u)
            {
                return at;
            }
            depth -= 1u;
            if (depth == 0u)
            {
                return at + 1ULL;
            }
        }
        else if ((depth == 0u) &&
                 ((one == ',') ||
                  (cellul.chr(&(CatenaFinitaCfg){.src = " \t\r\n", .cap = POOL_BYTES, .byte = one}) != EMBED_NULL)))
        {
            return at;
        }
    }
    return args->size;
}

// the items of the JSON array of `length` bytes at `text`, each passed to `each` by its start and length
EMBED_INLINE void lite_items(const DbLiteCtx *args)
{
    const char *text = args->text;
    unsigned long long at = 0ULL;
    at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = at,
                    .size = args->length_value, .set = "[");
    for (at += 1ULL; at < args->length_value;)
    {
        while ((at < args->length_value) &&
               (cellul.chr(&(CatenaFinitaCfg){.src = " \t\r\n,", .cap = POOL_BYTES, .byte = text[at]}) != EMBED_NULL))
        {
            at += 1ULL;
        }
        if ((at >= args->length_value) || (text[at] == ']'))
        {
            return;
        }
        const unsigned long long end =
            EMBED_CALL(lite_value_end, DbLiteCtx, .text = text, .size = args->length_value, .at = at);
        EMBED_CALL(args->each, EachItemSizeCfg, .context = args->context, .item = text + at, .size = end - at);
        at = (end > at) ? end : at + 1ULL;
    }
}

// a column's name stored in the head
static void lite_column(const EachItemSizeCfg *args)
{
    CliDbLite *const lite = (CliDbLite *)args->context;
    if (lite->head.column_count < CLI_DB_COLUMNS)
    {
        CliDbColumn *const column = &lite->head.columns[lite->head.column_count];
        column->name[0] = '\0';
        (void)EMBED_CALL(lsp_capacity.string, LspCapacityCfg, .text = args->item, .length = args->size,
                         .out_capacity = column->name, .capacity = EMBED_SIZEOF(column->name));
        column->type[0] = '\0';
        column->numeric = 0;
        lite->head.column_count += 1u;
    }
}

int cli_db_lite_start(const CliDbFailureStatementCtx *args)
{
    char tag[CLI_DB_TAG];
    for (int done = !args->lite->read_state; !done;)
    {
        if (!EMBED_CALL(cli_db_failure_internal.lite_rows, CliDbFailureCtx, .lite = args->lite, .count = 4096ULL,
                        .each_row = EMBED_NULL, .context = EMBED_NULL, .done = &done, .tag = tag,
                        .failure = args->failure))
        {
            return 0;
        }
    }
    // the request is a cell of the statement's quoted size, six bytes at max for each of its bytes. It is no more than
    // a line that SQLite's process reads
    const unsigned long long quoted = (6ULL * args->size) + 16ULL;
    const unsigned long long capacity = (quoted < CLI_DB_LITE_LINE) ? quoted : CLI_DB_LITE_LINE;
    char *const request = g_platform_guard->temporary_buf_alloc(capacity, g_db_owner);
    VerbaLinea query = mmgr_line_over(request, capacity);
    mmgr_line_put(&query, "{\"start\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &query,
               .text_bytes = (const unsigned char *)args->statement, .length = args->size);
    mmgr_line_ch(&query, '}');
    const int fits = mmgr_line_ok(&query);
    const int answered = fits && EMBED_CALL(lite_query, DbLiteCtx, .lite = args->lite, .request = query.out,
                                            .size = query.at, .failure = args->failure);
    g_platform_guard->buf_release(request, g_db_owner);
    if (!fits)
    {
        EMBED_CALL(cli_db_wire.db_failure_set, CliDbWireCfg, .failure = args->failure,
                   .message = command_line_message((request != EMBED_NULL) ? "db-lite.statement-too-long"
                                                                           : "db-lite.no-memory-for-statement"));
    }
    if (!answered)
    {
        return 0;
    }
    unsigned long long start = 0ULL;
    unsigned long long length = 0ULL;
    args->lite->head.column_count = 0u;
    if (EMBED_CALL(lite_member, DbLiteCtx, .lite_read = args->lite, .name = "done", .start = &start,
                   .length = &length) &&
        (args->lite->line[start] == '"'))
    {
        args->lite->head.rows = 0;
        args->lite->head.tag[0] = '\0';
        (void)EMBED_CALL(lsp_capacity.string, LspCapacityCfg, .text = args->lite->line + start, .length = length,
                         .out_capacity = args->lite->head.tag, .capacity = EMBED_SIZEOF(args->lite->head.tag));
        return 1;
    }
    args->lite->read_state = 1;
    args->lite->count = 0ULL;
    args->lite->head.rows = 1;
    if (EMBED_CALL(lite_member, DbLiteCtx, .lite_read = args->lite, .name = "columns", .start = &start,
                   .length = &length))
    {
        EMBED_CALL(lite_items, DbLiteCtx, .text = args->lite->line + start, .length_value = length, .each = lite_column,
                   .context = args->lite);
    }
    return 1;
}

// The reading of one line's rows: the process, and the text that the call decodes its values into so far. Also how many
// values a row has so far, where its rows go, and whether the caller wants them still
typedef struct
{
    CliDbLite *lite;
    unsigned long long used;
    unsigned int values;
    CliDbRowFn each_row;
    void *context;
    int going;
    unsigned long long rows;
} CliDbLiteRead;

// a value of a row decoded into the line's text
static void lite_value(const EachItemSizeCfg *args)
{
    CliDbLiteRead *const read = (CliDbLiteRead *)args->context;
    CliDbLite *const lite = read->lite;
    if (read->values == CLI_DB_COLUMNS)
    {
        return;
    }
    CliDbValue *const value = &lite->row[read->values];
    read->values += 1u;
    if ((args->size == 4u) && (memor.cmp(&(MemoriaCfg){.src = args->item, .other = "null", .bytes = 4u}) == 0))
    {
        *value = (CliDbValue){EMBED_NULL, 0ULL, 1};
        return;
    }
    char *const text = lite->text + read->used;
    if (!EMBED_CALL(lsp_capacity.string, LspCapacityCfg, .text = args->item, .length = args->size, .out_capacity = text,
                    .capacity = EMBED_SIZEOF(lite->text) - read->used))
    {
        *value = (CliDbValue){"", 0ULL, 0};
        return;
    }
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES});
    *value = (CliDbValue){text, length, 0};
    read->used += length + 1ULL;
}

// a row of the line read and passed on
static void lite_row(const EachItemSizeCfg *args)
{
    void *context = args->context;
    CliDbLiteRead *const read = (CliDbLiteRead *)context;
    read->values = 0u;
    read->used = 0ULL;
    EMBED_CALL(lite_items, DbLiteCtx, .text = args->item, .length_value = args->size, .each = lite_value,
               .context = read);
    read->rows += 1ULL;
    if (read->going && (read->each_row != EMBED_NULL))
    {
        read->going = EMBED_CALL(read->each_row, CliDbRowCfg, .context = read->context, .values = read->lite->row,
                                 .count = read->values);
    }
}

int cli_db_lite_rows(const CliDbFailureCtx *args)
{
    unsigned long long count = args->count;
    int *done = args->done;
    *done = 0;
    args->tag[0] = '\0';
    if (!args->lite->read_state)
    {
        *done = 1;
        return 1;
    }
    CliDbLiteRead read = {args->lite, 0ULL, 0u, args->each_row, args->context, 1, 0ULL};
    while (read.going && (read.rows < count))
    {
        const unsigned long long left = count - read.rows;
        char request[64];
        VerbaLinea query = {request, EMBED_SIZEOF(request), 0ULL};
        mmgr_line_put(&query, "{\"rows\":");
        mmgr_line_decimal(&query, (left < CLI_DB_LITE_ROWS) ? left : CLI_DB_LITE_ROWS, 1u);
        mmgr_line_ch(&query, '}');
        if (!EMBED_CALL(lite_query, DbLiteCtx, .lite = args->lite, .request = query.out, .size = query.at,
                        .failure = args->failure))
        {
            return 0;
        }
        unsigned long long start = 0ULL;
        unsigned long long length = 0ULL;
        const unsigned long long before = read.rows;
        if (EMBED_CALL(lite_member, DbLiteCtx, .lite_read = args->lite, .name = "rows", .start = &start,
                       .length = &length))
        {
            EMBED_CALL(lite_items, DbLiteCtx, .text = args->lite->line + start, .length_value = length,
                       .each = lite_row, .context = &read);
        }
        args->lite->count += read.rows - before;
        const int ended =
            !EMBED_CALL(lite_member, DbLiteCtx, .lite_read = args->lite, .name = "done", .start = &start,
                        .length = &length) ||
            ((length == 4u) &&
             (memor.cmp(&(MemoriaCfg){.src = args->lite->line + start, .other = "true", .bytes = 4u}) == 0));
        if (ended)
        {
            args->lite->read_state = 0;
            VerbaLinea out = {args->tag, CLI_DB_TAG, 0ULL};
            command_line_message_put(
                &(MessageCfg){.id = (args->lite->count == 1ULL) ? "db-lite.row-read" : "db-lite.rows-read",
                              .out = &out,
                              .number_names = (const char *const[]){"count"},
                              .numbers = (const unsigned long long[]){(unsigned long long)(args->lite->count)},
                              .number_count = 1u});
            mmgr_line_finish(&out);
            *done = 1;
            return 1;
        }
    }
    return 1;
}
