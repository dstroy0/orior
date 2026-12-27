// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// lsp_files.c: the files that a language server has open, each by its URI, with its version and its last text. That
// text lies in a file of orior's own in the system's temporary folder, on the disk and not in memory
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/messages/messages.h"
#include "lsp_internal.h"

// the max files that all servers have open at once, the places of the table of them, and the longest URI of one
#define CLI_LSP_FILES 2048u
#define CLI_LSP_URI 2048u

// A file that a server has open: whether its place is in use, and the server. Its URI in a movable cell of its bytes
// with their end, the count of bytes, and its version
typedef struct
{
    int reserved;
    unsigned int server;
    const CarcerMovableEntry *uri;
    unsigned long long uri_length;
    unsigned long long version;
} CliLspFile;

// the open files, by place, as records in a movable cell at their max, read and written a record at a time. A place
// keeps its number while its file is open, and the number names the file that holds its text
static const CarcerMovableEntry *s_files;
static unsigned int s_files_capacity;

// The jobs that read and write the files open, one at a time, on a claim and job ring of their own. No send to a
// server runs in one
static JobRing s_files_jobs = JOB_RING_INIT(s_files_jobs);

// `run` with `context` run as one job of the files ring
static void files_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_files_jobs, run, context);
}

// the place of the record `at` in the files' cell
#define LSP_FILE_AT(at_) ((unsigned long long)(at_) * EMBED_SIZEOF(CliLspFile))

typedef struct
{
    unsigned int place;
    char *path;
    const Lsp *lsp;
    const char *uri;
    unsigned int at;
    const char *text;
    const CarcerMovableEntry *cell;
    unsigned long long cell_at;
    unsigned long long length;
    unsigned long long version;
    VerbaLinea *err_msg;
} LspFilesCtx;
// the bytes of a text in a movable cell that one write to its file takes
#define LSP_FILES_WINDOW 4096u
// the file that holds the text of the open file at `place`, in `path`, with room for PATH_MAX_LEN. The call makes
// its folder
EMBED_INLINE void files_saved_path(const LspFilesCtx *args)
{
    char temporary[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    char name[64];
    VerbaLinea name_line = {name, EMBED_SIZEOF(name), 0ULL};
    mmgr_line_put(&name_line, "orior-lsp-");
    mmgr_line_decimal(&name_line, process_own(), 1u);
    mmgr_line_finish(&name_line);
    EMBED_CALL(folder_internal.temp_folder, FolderCtx, .folder_out = temporary);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = temporary, .relative = name, .joined = folder);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder);
    name_line.at = 0ULL;
    mmgr_line_decimal(&name_line, args->place, 1u);
    mmgr_line_put(&name_line, ".txt");
    mmgr_line_finish(&name_line);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = name, .joined = args->path);
}

// the place of the open file of `uri` the server has, in a job of the files ring: CLI_LSP_FILES where it
// has none
EMBED_INLINE unsigned int files_position(const LspFilesCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->uri, .cap = CLI_LSP_URI});
    for (unsigned int at = 0u; at < s_files_capacity; at += 1u)
    {
        CliLspFile file;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_files, .offset = LSP_FILE_AT(at), .dst = &file, .bytes = EMBED_SIZEOF(file)});
        if (file.reserved && (file.server == args->lsp->number) && (file.uri_length == length) &&
            (g_platform_guard->movable_buf_compare(
                 &(CarcerMovableCfg){.cell = file.uri, .offset = 0ULL, .src = args->uri, .bytes = length}) == 0))
        {
            return at;
        }
    }
    return CLI_LSP_FILES;
}

// the table taken at its max, every place free, in a job of the files ring. 1, or 0 where the table is there already or
// the pool refuses the cell. The pool does not zero a movable cell. Thus the call positions the empty records in the
// temporary tier and writes them whole
static int files_init(void)
{
    const unsigned long long bytes = LSP_FILE_AT(CLI_LSP_FILES);
    if (s_files_capacity != 0u)
    {
        return 0;
    }
    unsigned char *const empty = g_platform_guard->temporary_buf_alloc(bytes, g_lsp_files_owner);
    const CarcerMovableEntry *const cell =
        (empty != EMBED_NULL) ? g_platform_guard->movable_buf_alloc(bytes, g_lsp_files_owner) : EMBED_NULL;
    if (cell == EMBED_NULL)
    {
        g_platform_guard->buf_release(empty, g_lsp_files_owner);
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = empty, .val = 0, .bytes = (embed_word)bytes});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = empty, .bytes = bytes});
    g_platform_guard->buf_release(empty, g_lsp_files_owner);
    s_files = cell;
    s_files_capacity = CLI_LSP_FILES;
    return 1;
}

// the place at `at` let go, in a job of the files ring. The call removes the file that stored its text, and gives its
// URI's cell back
EMBED_INLINE void files_let_go(const LspFilesCtx *args)
{
    char saved_path[PATH_MAX_LEN];
    EMBED_CALL(files_saved_path, LspFilesCtx, .place = args->at, .path = saved_path);
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = saved_path);
    CliLspFile file;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_files, .offset = LSP_FILE_AT(args->at), .dst = &file, .bytes = EMBED_SIZEOF(file)});
    if (file.uri != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(file.uri, g_lsp_files_owner);
    }
    file = (CliLspFile){0, 0u, EMBED_NULL, 0ULL, 0ULL};
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = s_files, .offset = LSP_FILE_AT(args->at), .src = &file, .bytes = EMBED_SIZEOF(file)});
}

// the place of the open file of `uri` on the server, and a new place for it where it has none, with version 1.
// CLI_LSP_FILES where no place is free, the URI is too long or the pool refuses its cell
EMBED_INLINE unsigned int files_position_alloc(const LspFilesCtx *args)
{
    unsigned int place = files_position(args);
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->uri, .cap = POOL_BYTES});
    if ((place < CLI_LSP_FILES) || (length >= CLI_LSP_URI))
    {
        return place;
    }
    unsigned int vacant = 0u;
    while (vacant < s_files_capacity)
    {
        CliLspFile file;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_files, .offset = LSP_FILE_AT(vacant), .dst = &file, .bytes = EMBED_SIZEOF(file)});
        if (!file.reserved)
        {
            break;
        }
        vacant += 1u;
    }
    const CarcerMovableEntry *const text_cell =
        ((vacant < s_files_capacity) || files_init())
            ? g_platform_guard->movable_buf_alloc(length + 1ULL, g_lsp_files_owner)
            : EMBED_NULL;
    if (text_cell == EMBED_NULL)
    {
        return CLI_LSP_FILES;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = text_cell, .offset = 0ULL, .src = args->uri, .bytes = length + 1ULL});
    const CliLspFile file = {1, args->lsp->number, text_cell, length, 1ULL};
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_files, .offset = LSP_FILE_AT(vacant), .src = &file, .bytes = EMBED_SIZEOF(file)});
    return vacant;
}

// the text of an open file stored: 1, or 0 with why given
EMBED_INLINE int files_text_save(const LspFilesCtx *args)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(files_saved_path, LspFilesCtx, .place = args->place, .path = path);
    int written = 1;
    if (args->cell == EMBED_NULL)
    {
        written = EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                             .bytes = args->text, .size = args->length);
    }
    else
    {
        // a text in a movable cell goes to the file a window at a time, read out of the cell as it goes
        written = EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = path, .bytes = "", .size = 0ULL,
                             .fresh = 1);
        for (unsigned long long at = 0ULL; written && (at < args->length);)
        {
            char window[LSP_FILES_WINDOW];
            const unsigned long long left = args->length - at;
            const unsigned long long bytes = (left < EMBED_SIZEOF(window)) ? left : EMBED_SIZEOF(window);
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->cell,
                                                                         .offset = (embed_word)(args->cell_at + at),
                                                                         .dst = window,
                                                                         .bytes = (embed_word)bytes});
            written = EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = path, .bytes = window,
                                 .size = bytes, .fresh = 0);
            at += bytes;
        }
    }
    if (!written)
    {
        command_line_message_put(&(MessageCfg){.id = "deploy-tar.cannot-write",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){path},
                                               .count = 1u});
        return 0;
    }
    return 1;
}

// One store of a file's text before a send: the send's record, the file's URI and the place found. Then whether the
// text went to the disk, and whether the store changes a file open and the version it gives
typedef struct
{
    const LspErrMsgTextCfg *text;
    const char *uri;
    int change;
    unsigned int place;
    int saved;
    unsigned long long version;
} LspFilesStored;

// the file's place taken, its version set, 1 as it opens and one past the last as it changes, and its text saved. The
// call runs as a job of the files ring
static void files_stored_job(void *context)
{
    // Explicit cast reads the context as the store
    LspFilesStored *const stored = (LspFilesStored *)context;
    const LspErrMsgTextCfg *const args = stored->text;
    stored->place = EMBED_CALL(files_position_alloc, LspFilesCtx, .lsp = args->lsp, .uri = stored->uri);
    if (stored->place < CLI_LSP_FILES)
    {
        CliLspFile versioned;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_files,
                                                                     .offset = LSP_FILE_AT(stored->place),
                                                                     .dst = &versioned,
                                                                     .bytes = EMBED_SIZEOF(versioned)});
        stored->version = stored->change ? (versioned.version + 1ULL) : 1ULL;
        versioned.version = stored->version;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = s_files,
                                                                      .offset = LSP_FILE_AT(stored->place),
                                                                      .src = &versioned,
                                                                      .bytes = EMBED_SIZEOF(versioned)});
    }
    stored->saved =
        (stored->place < CLI_LSP_FILES) &&
        EMBED_CALL(files_text_save, LspFilesCtx, .place = stored->place, .text = args->text, .cell = args->cell,
                   .cell_at = args->at, .length = args->length, .err_msg = args->err_msg);
}

// One read of a file's stored text: the server and the file's URI, and whether the server has it open. Then its text
// in a cell of the files' owner, with its size
typedef struct
{
    Lsp *lsp;
    const char *uri;
    unsigned int place;
    int found;
    const unsigned char *bytes;
    unsigned long long size;
} LspFilesRead;

// the stored text of the file read, found by its URI or, where `uri` is EMBED_NULL, by its place, as a job of the files
// ring
static void files_read_job(void *context)
{
    // Explicit cast reads the context as the read
    LspFilesRead *const read = (LspFilesRead *)context;
    const unsigned int place = (read->uri != EMBED_NULL)
                                   ? EMBED_CALL(files_position, LspFilesCtx, .lsp = read->lsp, .uri = read->uri)
                                   : read->place;
    read->found = (place < CLI_LSP_FILES);
    if (!read->found)
    {
        return;
    }
    char saved_path[PATH_MAX_LEN];
    EMBED_CALL(files_saved_path, LspFilesCtx, .place = place, .path = saved_path);
    read->bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = saved_path,
                             .size_pointer = &read->size, .owner = g_lsp_files_owner);
}

// the file of the URI let go of the server where it has it open, as a job of the files ring
static void files_closed_job(void *context)
{
    // Explicit cast reads the context as the read, whose URI names the file
    const LspFilesRead *const read = (const LspFilesRead *)context;
    const unsigned int place = EMBED_CALL(files_position, LspFilesCtx, .lsp = read->lsp, .uri = read->uri);
    if (place < CLI_LSP_FILES)
    {
        EMBED_CALL(files_let_go, LspFilesCtx, .at = place);
    }
}

int lsp_open(const LspErrMsgTextCfg *args)
{
    char uri[CLI_LSP_URI];
    EMBED_CALL(lsp_capacity_path.uri_get, LspCapacityPathCfg, .path = args->path, .uri_out = uri,
               .capacity = EMBED_SIZEOF(uri));
    LspFilesStored stored = {args, uri, 0, CLI_LSP_FILES, 0, 0ULL};
    files_run(files_stored_job, &stored);
    const unsigned int place = stored.place;
    const int saved = stored.saved;
    if (place == CLI_LSP_FILES)
    {
        mmgr_line_put(args->err_msg, command_line_message("lsp-files.no-more-files-can"));
        return 0;
    }
    if (!saved)
    {
        return 0;
    }
    const LspPart parts[7] = {LSP_RAW("{\"textDocument\":{\"uri\":\""),
                              {uri, cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = POOL_BYTES}), 1, EMBED_NULL, 0ULL},
                              LSP_RAW("\",\"languageId\":\""),
                              {args->language_id,
                               cellul.len(&(CatenaFinitaCfg){.src = args->language_id, .cap = POOL_BYTES}), 1,
                               EMBED_NULL, 0ULL},
                              LSP_RAW("\",\"version\":1,\"text\":\""),
                              {args->text, args->length, 1, args->cell, args->at},
                              LSP_RAW("\"}}")};
    const LspPart head = LSP_RAW("{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/didOpen\",\"params\":");
    const LspPart tail = LSP_RAW("}");
    LspPart message[9];
    message[0] = head;
    memor.cpy(&(MemoriaCfg){.dst = message + 1, .src = parts, .bytes = EMBED_SIZEOF(parts)});
    message[8] = tail;
    return EMBED_CALL(lsp_writer_lock.send_parts, LspWriterLockCfg, .writer = &args->lsp->input, .parts = message,
                      .count = 9u, .err_msg = args->err_msg);
}

int lsp_change(const LspErrMsgTextCfg *args)
{
    char uri[CLI_LSP_URI];
    EMBED_CALL(lsp_capacity_path.uri_get, LspCapacityPathCfg, .path = args->path, .uri_out = uri,
               .capacity = EMBED_SIZEOF(uri));
    LspFilesStored stored = {args, uri, 1, CLI_LSP_FILES, 0, 0ULL};
    files_run(files_stored_job, &stored);
    const unsigned int place = stored.place;
    const unsigned long long version = stored.version;
    const int saved = stored.saved;
    if (place == CLI_LSP_FILES)
    {
        mmgr_line_put(args->err_msg, command_line_message("lsp-files.no-more-files-can"));
        return 0;
    }
    if (!saved)
    {
        return 0;
    }
    char number[24];
    VerbaLinea number_line = {number, EMBED_SIZEOF(number), 0ULL};
    mmgr_line_decimal(&number_line, version, 1u);
    const LspPart message[7] = {
        LSP_RAW("{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/didChange\",\"params\":{\"textDocument\":{\"uri\":\""),
        {uri, cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = POOL_BYTES}), 1, EMBED_NULL, 0ULL},
        LSP_RAW("\",\"version\":"),
        {number, number_line.at, 0, EMBED_NULL, 0ULL},
        LSP_RAW("},\"contentChanges\":[{\"text\":\""),
        {args->text, args->length, 1, args->cell, args->at},
        LSP_RAW("\"}]}}")};
    return EMBED_CALL(lsp_writer_lock.send_parts, LspWriterLockCfg, .writer = &args->lsp->input, .parts = message,
                      .count = 7u, .err_msg = args->err_msg);
}

static int cli_lsp_text_size_run(const LspSizePathCfg *args)
{
    unsigned long long *size = args->size;
    char uri[CLI_LSP_URI];
    EMBED_CALL(lsp_capacity_path.uri_get, LspCapacityPathCfg, .path = args->path, .uri_out = uri,
               .capacity = EMBED_SIZEOF(uri));
    const unsigned int place = EMBED_CALL(files_position, LspFilesCtx, .lsp = args->lsp, .uri = uri);
    char saved_path[PATH_MAX_LEN];
    if (place < CLI_LSP_FILES)
    {
        EMBED_CALL(files_saved_path, LspFilesCtx, .place = place, .path = saved_path);
    }
    *size = 0ULL;
    return (place < CLI_LSP_FILES) &&
           EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = saved_path, .size_pointer = size);
}

// One call of lsp_text_size as a job of the files: its arguments, and its result as the job ends
typedef struct
{
    const LspSizePathCfg *args;
    int result;
} CliFilesJobLspTextSize;

// the job of lsp_text_size, run by the thread that holds the claim of the files
static void cli_lsp_text_size_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliFilesJobLspTextSize *const call = (CliFilesJobLspTextSize *)context;
    call->result = cli_lsp_text_size_run(call->args);
}

int lsp_text_size(const LspSizePathCfg *args)
{
    CliFilesJobLspTextSize call = {args, 0};
    files_run(cli_lsp_text_size_job, &call);
    return call.result;
}

static int cli_lsp_text_run(const LspPathOutCfg *args)
{
    char uri[CLI_LSP_URI];
    EMBED_CALL(lsp_capacity_path.uri_get, LspCapacityPathCfg, .path = args->path, .uri_out = uri,
               .capacity = EMBED_SIZEOF(uri));
    const unsigned int place = EMBED_CALL(files_position, LspFilesCtx, .lsp = args->lsp, .uri = uri);
    int read = 0;
    if (place < CLI_LSP_FILES)
    {
        char saved_path[PATH_MAX_LEN];
        EMBED_CALL(files_saved_path, LspFilesCtx, .place = place, .path = saved_path);
        unsigned long long size = 0ULL;
        const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = saved_path,
                                                      .size_pointer = &size, .owner = g_lsp_files_owner);
        mmgr_line_put_n(args->out, (bytes != EMBED_NULL) ? (const char *)bytes : "", size);
        g_platform_guard->buf_release((void *)(embed_word)bytes, g_lsp_files_owner);
        read = 1;
    }
    return read;
}

// One call of lsp_text as a job of the files: its arguments, and its result as the job ends
typedef struct
{
    const LspPathOutCfg *args;
    int result;
} CliFilesJobLspText;

// the job of lsp_text, run by the thread that holds the claim of the files
static void cli_lsp_text_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliFilesJobLspText *const call = (CliFilesJobLspText *)context;
    call->result = cli_lsp_text_run(call->args);
}

int lsp_text(const LspPathOutCfg *args)
{
    CliFilesJobLspText call = {args, 0};
    files_run(cli_lsp_text_job, &call);
    return call.result;
}

int lsp_read_again(const LspErrMsgTextCfg *args)
{
    char uri[CLI_LSP_URI];
    EMBED_CALL(lsp_capacity_path.uri_get, LspCapacityPathCfg, .path = args->path, .uri_out = uri,
               .capacity = EMBED_SIZEOF(uri));
    LspFilesRead read = {args->lsp, uri, CLI_LSP_FILES, 0, EMBED_NULL, 0ULL};
    files_run(files_read_job, &read);
    if (!read.found)
    {
        return 1;
    }
    const unsigned char *const bytes = read.bytes;
    const unsigned long long size = read.size;
    const int changed =
        EMBED_CALL(lsp_err_msg_text.change, LspErrMsgTextCfg, .lsp = args->lsp, .path = args->path,
                   .text = (bytes != EMBED_NULL) ? (const char *)bytes : "", .length = size, .err_msg = args->err_msg);
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_lsp_files_owner);
    return changed;
}

int lsp_close(const LspErrMsgTextCfg *args)
{
    char uri[CLI_LSP_URI];
    EMBED_CALL(lsp_capacity_path.uri_get, LspCapacityPathCfg, .path = args->path, .uri_out = uri,
               .capacity = EMBED_SIZEOF(uri));
    LspFilesRead closed = {args->lsp, uri, CLI_LSP_FILES, 0, EMBED_NULL, 0ULL};
    files_run(files_closed_job, &closed);
    const LspPart message[3] = {
        LSP_RAW("{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/didClose\",\"params\":{\"textDocument\":{\"uri\":\""),
        {uri, cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = POOL_BYTES}), 1},
        LSP_RAW("\"}}}")};
    return EMBED_CALL(lsp_writer_lock.send_parts, LspWriterLockCfg, .writer = &args->lsp->input, .parts = message,
                      .count = 3u, .err_msg = args->err_msg);
}

static unsigned long long cli_lsp_version_run(const LspPathOutCfg *args)
{
    char uri[CLI_LSP_URI];
    EMBED_CALL(lsp_capacity_path.uri_get, LspCapacityPathCfg, .path = args->path, .uri_out = uri,
               .capacity = EMBED_SIZEOF(uri));
    const unsigned int place = EMBED_CALL(files_position, LspFilesCtx, .lsp = args->lsp, .uri = uri);
    CliLspFile file = {0};
    if (place < CLI_LSP_FILES)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_files, .offset = LSP_FILE_AT(place), .dst = &file, .bytes = EMBED_SIZEOF(file)});
    }
    return file.version;
}

// One call of lsp_version as a job of the files: its arguments, and its result as the job ends
typedef struct
{
    const LspPathOutCfg *args;
    unsigned long long result;
} CliFilesJobLspVersion;

// the job of lsp_version, run by the thread that holds the claim of the files
static void cli_lsp_version_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliFilesJobLspVersion *const call = (CliFilesJobLspVersion *)context;
    call->result = cli_lsp_version_run(call->args);
}

unsigned long long lsp_version(const LspPathOutCfg *args)
{
    CliFilesJobLspVersion call = {args, 0};
    files_run(cli_lsp_version_job, &call);
    return call.result;
}

static int cli_lsp_has_run(const LspPathOutCfg *args)
{
    char uri[CLI_LSP_URI];
    EMBED_CALL(lsp_capacity_path.uri_get, LspCapacityPathCfg, .path = args->path, .uri_out = uri,
               .capacity = EMBED_SIZEOF(uri));
    const int has = (EMBED_CALL(files_position, LspFilesCtx, .lsp = args->lsp, .uri = uri) < CLI_LSP_FILES);
    return has;
}

// One call of lsp_has as a job of the files: its arguments, and its result as the job ends
typedef struct
{
    const LspPathOutCfg *args;
    int result;
} CliFilesJobLspHas;

// the job of lsp_has, run by the thread that holds the claim of the files
static void cli_lsp_has_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliFilesJobLspHas *const call = (CliFilesJobLspHas *)context;
    call->result = cli_lsp_has_run(call->args);
}

int lsp_has(const LspPathOutCfg *args)
{
    CliFilesJobLspHas call = {args, 0};
    files_run(cli_lsp_has_job, &call);
    return call.result;
}

static char *cli_lsp_open_uris_alloc_run(const LspSizeCfg *args)
{
    unsigned long long *size = args->size;
    // each file the server has open holds a URI of at max CLI_LSP_URI bytes
    unsigned long long open = 0ULL;
    for (unsigned int at = 0u; at < s_files_capacity; at += 1u)
    {
        CliLspFile file;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_files, .offset = LSP_FILE_AT(at), .dst = &file, .bytes = EMBED_SIZEOF(file)});
        open += (file.reserved && (file.server == args->lsp->number)) ? 1ULL : 0ULL;
    }
    char *const uris =
        (open > 0ULL) ? g_platform_guard->temporary_buf_alloc(open * CLI_LSP_URI, args->owner) : EMBED_NULL;
    unsigned long long used = 0ULL;
    for (unsigned int at = 0u; (uris != EMBED_NULL) && (at < s_files_capacity); at += 1u)
    {
        CliLspFile file;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_files, .offset = LSP_FILE_AT(at), .dst = &file, .bytes = EMBED_SIZEOF(file)});
        if (file.reserved && (file.server == args->lsp->number))
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = file.uri, .offset = 0ULL, .dst = uris + used, .bytes = file.uri_length + 1ULL});
            used += file.uri_length + 1ULL;
        }
    }
    *size = used;
    return uris;
}

// One call of lsp_open_uris_alloc as a job of the files: its arguments, and its result as the job ends
typedef struct
{
    const LspSizeCfg *args;
    char *result;
} CliFilesJobLspOpenUrisAlloc;

// the job of lsp_open_uris_alloc, run by the thread that holds the claim of the files
static void cli_lsp_open_uris_alloc_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliFilesJobLspOpenUrisAlloc *const call = (CliFilesJobLspOpenUrisAlloc *)context;
    call->result = cli_lsp_open_uris_alloc_run(call->args);
}

char *lsp_open_uris_alloc(const LspSizeCfg *args)
{
    CliFilesJobLspOpenUrisAlloc call = {args, EMBED_NULL};
    files_run(cli_lsp_open_uris_alloc_job, &call);
    return call.result;
}

// The open files of one server copied out: the server, their places and URIs in cells of their count and their
// bytes, and their count
typedef struct
{
    const LspContextCfg *each;
    unsigned int *positions;
    char *uris;
    unsigned int count;
} LspFilesGathered;

// the server's open files copied into cells of their count and their URIs' bytes, as a job of the files ring
static void files_gathered_job(void *context)
{
    // Explicit cast reads the context as the copy
    LspFilesGathered *const gathered = (LspFilesGathered *)context;
    const LspContextCfg *const args = gathered->each;
    unsigned int count = 0u;
    unsigned long long bytes = 0ULL;
    for (unsigned int at = 0u; at < s_files_capacity; at += 1u)
    {
        CliLspFile file;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_files, .offset = LSP_FILE_AT(at), .dst = &file, .bytes = EMBED_SIZEOF(file)});
        if (file.reserved && (file.server == args->lsp->number))
        {
            count += 1u;
            bytes += file.uri_length + 1ULL;
        }
    }
    unsigned int *const positions = g_platform_guard->temporary_buf_alloc(
        ((unsigned long long)count + 1ULL) * EMBED_SIZEOF(unsigned int), g_lsp_files_owner);
    char *const uris = g_platform_guard->temporary_buf_alloc(bytes + 1ULL, g_lsp_files_owner);
    count = ((positions != EMBED_NULL) && (uris != EMBED_NULL)) ? count : 0u;
    unsigned int copied = 0u;
    unsigned long long used = 0ULL;
    {
        unsigned int at = 0u;
        while ((copied < count) && (at < s_files_capacity))
        {
            CliLspFile file;
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = s_files, .offset = LSP_FILE_AT(at), .dst = &file, .bytes = EMBED_SIZEOF(file)});
            if (file.reserved && (file.server == args->lsp->number))
            {
                positions[copied] = at;
                (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                    .cell = file.uri, .offset = 0ULL, .dst = uris + used, .bytes = file.uri_length + 1ULL});
                used += file.uri_length + 1ULL;
                copied += 1u;
            }
            at += 1u;
        }
    }
    gathered->positions = positions;
    gathered->uris = uris;
    gathered->count = count;
}

void lsp_open_each(const LspContextCfg *args)
{
    // a job copies the server's files as they are into cells of their count and their URIs' bytes. The call passes each
    // on after the job, so that `each` may open it in another server
    LspFilesGathered gathered = {args, EMBED_NULL, EMBED_NULL, 0u};
    files_run(files_gathered_job, &gathered);
    unsigned int *const positions = gathered.positions;
    char *const uris = gathered.uris;
    const unsigned int count = gathered.count;
    const char *uri = uris;
    for (unsigned int one = 0u; one < count; one += 1u)
    {
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = CLI_LSP_URI});
        const char *const this_uri = uri;
        uri += length + 1ULL;
        char path[PATH_MAX_LEN];
        if (!EMBED_CALL(lsp_length_uri.path_get, LspLengthUriCfg, .uri = this_uri, .length = length, .path_out = path))
        {
            continue;
        }
        LspFilesRead read = {args->lsp, EMBED_NULL, positions[one], 0, EMBED_NULL, 0ULL};
        files_run(files_read_job, &read);
        const unsigned char *const inner_bytes = read.bytes;
        const unsigned long long size = read.size;
        EMBED_CALL(args->each, EachPathTextLengthCfg, .context = args->context, .path = path,
                   .text = (inner_bytes != EMBED_NULL) ? (const char *)inner_bytes : "",
                   .length = (inner_bytes != EMBED_NULL) ? size : 0ULL);
        g_platform_guard->buf_release((void *)(embed_word)inner_bytes, g_lsp_files_owner);
    }
    g_platform_guard->buf_release(uris, g_lsp_files_owner);
    g_platform_guard->buf_release(positions, g_lsp_files_owner);
}

static void cli_lsp_files_let_go_run(const CliLspTypeCtx *args)
{
    for (unsigned int at = 0u; at < s_files_capacity; at += 1u)
    {
        CliLspFile file;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_files, .offset = LSP_FILE_AT(at), .dst = &file, .bytes = EMBED_SIZEOF(file)});
        if (file.reserved && (file.server == args->lsp_read->number))
        {
            EMBED_CALL(files_let_go, LspFilesCtx, .at = at);
        }
    }
}

// One call of cli_lsp_files_let_go as a job of the files: its arguments, and its result as the job ends
typedef struct
{
    const CliLspTypeCtx *args;
} CliFilesJobLspFilesLetGo;

// the job of cli_lsp_files_let_go, run by the thread that holds the claim of the files
static void cli_lsp_files_let_go_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliFilesJobLspFilesLetGo *const call = (const CliFilesJobLspFilesLetGo *)context;
    cli_lsp_files_let_go_run(call->args);
}

void cli_lsp_files_let_go(const CliLspTypeCtx *args)
{
    CliFilesJobLspFilesLetGo call = {args};
    files_run(cli_lsp_files_let_go_job, &call);
}
