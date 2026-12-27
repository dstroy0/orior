// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_references.c: the references to the name at a place, and its rename, each the tree's answer (symbols.c).
// The references come in the order of their files, lines and columns, and each file's text is the editor's where it
// holds one. The references found go into one table in one movable cell. That is a record a file and a record a
// reference, then the paths and the lines' texts. A rename edits each file's view, from the file's last reference to
// its first. Thus each earlier place stays where the tree read it.
//
// A worker of the servers' jobs searches the tree into a table of its own, and the thread of the window goes on. The
// table then lands, and the window's thread puts it in the place of the one before
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/develop/servers/servers.h"
#include "../../../../includes/develop/servers/servers_internal.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "references.h"

// the max bytes the paths, the texts and the records each grow to as the tree answers
#define CLI_REFERENCES_CAPACITY (8ULL << 20u)

// the bytes of a count with its word, in the report
#define REFERENCES_COUNT_TEXT 64u

// One file of the table: where its path starts among the table's bytes, the path's bytes, and the place of its name in
// the path. Also its first reference among the references, how many it has, and whether its rows show closed
typedef struct
{
    unsigned long long path;
    unsigned long long path_length;
    unsigned long long name;
    unsigned int first;
    unsigned int count;
    int closed;
} ReferencesFile;

// One reference of the table: where its line's text starts among the table's bytes, and the text's bytes. Also its
// file, its line from 0, and its span in UTF-16 units
typedef struct
{
    unsigned long long text;
    unsigned long long length;
    unsigned int file;
    unsigned int line;
    unsigned int from;
    unsigned int to;
} Reference;

// The table: its cell, EMBED_NULL for none, how many files and references it holds, and where its bytes start in the
// cell. Also how many rows it lists, the name of the search with its bytes, and the report with its bytes. Last,
// whether its rows are the callers of a function in place of the references of a name
typedef struct
{
    const CarcerMovableEntry *cell;
    unsigned int files;
    unsigned int references;
    unsigned long long bytes_at;
    unsigned int rows;
    char name[NAME_MAX_LEN];
    unsigned long long name_length;
    char report[ERR_MSG_MAX_LEN];
    unsigned long long report_length;
    int callers;
} References;

static References s_references;

// A search as its worker reads it: its ask, the place, and whether it is for the callers of a function
typedef struct
{
    unsigned long long ask;
    unsigned int line;
    unsigned int col;
    int callers;
    char path[PATH_MAX_LEN];
    char root[PATH_MAX_LEN];
} ReferencesSearch;

// The end of a search: its ask, 0 for none, the tree that it read and its table. Also what it found, with why
typedef struct
{
    unsigned long long ask;
    char root[PATH_MAX_LEN];
    References table;
    int found;
    char why[ERR_MSG_MAX_LEN];
    unsigned long long why_length;
} ReferencesLanded;

static ReferencesLanded s_landed;
// the last ask, and the ask that no caller took the end of yet, 0 for none
static unsigned long long s_asks;
static unsigned long long s_ask;

// The jobs of the references table, on a claim and job ring of their own. Only a job reads and writes them
static JobRing s_references_jobs = JOB_RING_INIT(s_references_jobs);

// The references as the tree passes them: the files' records, the references' records and the bytes, each a line that
// grows. Also the path of the file that the last reference was in, and whether every write fit
typedef struct
{
    PlatformText files;
    PlatformText ones;
    PlatformText bytes;
    char last_path[PATH_MAX_LEN];
    unsigned int count;
    int whole;
    const char *root;
} ReferencesRead;

typedef struct
{
    References *table;
    const char *path;
    unsigned int line;
    unsigned int col;
    ReferencesRead *read;
    const ReferencesFile *file;
    unsigned long long at;
    const char *text;
    unsigned long long length;
    unsigned int file_at;
    unsigned int reference;
    VerbaLinea *err_msg;
    const char *root;
    unsigned int rows;
    unsigned int columns;
    const char *name;
    unsigned long long name_length;
    unsigned int *files_out;
    unsigned int *inside_out;
    char *out;
    unsigned long long capacity;
    int callers;
} ReferencesCtx;

// the place in the cell of the file `at_`'s record and of the reference `at_`'s record
#define REFERENCES_FILE_AT(at_) ((unsigned long long)(at_) * EMBED_SIZEOF(ReferencesFile))
#define REFERENCES_ONE_AT(at_)                                                                                         \
    (REFERENCES_FILE_AT(s_references.files) + ((unsigned long long)(at_) * EMBED_SIZEOF(Reference)))

// The servers write the editor's text of the tree's file at `path` a window at a time into a cell of the code's own.
// A NUL follows the text, and the tree gives the cell back. Returns the cell, or EMBED_NULL where the editor holds no
// text or the pool cannot meet the cell
static char *references_open_text(const OpenTextCfg *args)
{
    unsigned long long size = 0ULL;
    if (!EMBED_CALL(servers_path_size_type.text_measure, ServersPathSizeTypeCfg, .path = args->path,
                    .size_pointer = &size))
    {
        return EMBED_NULL;
    }
    char *const text = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_code_owner);
    VerbaLinea line = {text, size + 1ULL, 0ULL};
    if ((text == EMBED_NULL) || !EMBED_CALL(servers_path_out_err_msg_from_to.text_get, ServersPathOutErrMsgFromToCfg,
                                            .path = args->path, .out = &line))
    {
        g_platform_guard->buf_release(text, g_code_owner);
        return EMBED_NULL;
    }
    *args->size = mmgr_line_finish(&line);
    return text;
}

// one reference the tree passes: a file record where its path is not the last file's, its line's text and its record
static void references_each(const UsageCfg *args)
{
    ReferencesRead *const read = (ReferencesRead *)args->context;
    if (!read->whole)
    {
        return;
    }
    const unsigned long long path_length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = PATH_MAX_LEN});
    const int same = (read->count != 0u) &&
                     cellul.eq(&(CatenaFinitaCfg){
                         .src = read->last_path, .cap = PATH_MAX_LEN, .other = args->path, .other_cap = PATH_MAX_LEN});
    unsigned int files = (unsigned int)(platform_text_size(&read->files) / EMBED_SIZEOF(ReferencesFile));
    if (!same)
    {
        const ReferencesFile file = {platform_text_size(&read->bytes),
                                     path_length,
                                     EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->path,
                                                .at = path_length, .set = "/"),
                                     read->count,
                                     0u,
                                     0};
        (void)mmgr_line_put_n(&read->bytes.line, args->path, path_length);
        mmgr_line_ch(&read->bytes.line, '\0');
        (void)mmgr_line_put_n(&read->files.line, (const char *)&file, EMBED_SIZEOF(file));
        memor.cpy(&(MemoriaCfg){.dst = read->last_path, .src = args->path, .bytes = (embed_word)(path_length + 1ULL)});
        files += 1u;
    }
    // the last file's count raised by one, the record read and written back
    ReferencesFile last;
    memor.cpy(&(MemoriaCfg){
        .dst = &last, .src = read->files.cell + ((files - 1u) * EMBED_SIZEOF(last)), .bytes = EMBED_SIZEOF(last)});
    last.count += 1u;
    memor.cpy(&(MemoriaCfg){
        .dst = read->files.cell + ((files - 1u) * EMBED_SIZEOF(last)), .src = &last, .bytes = EMBED_SIZEOF(last)});
    const Reference one = {
        platform_text_size(&read->bytes), args->length, files - 1u, args->line, args->from, args->to};
    (void)mmgr_line_put_n(&read->bytes.line, args->text, args->length);
    mmgr_line_ch(&read->bytes.line, '\0');
    (void)mmgr_line_put_n(&read->ones.line, (const char *)&one, EMBED_SIZEOF(one));
    read->count += 1u;
    read->whole = mmgr_line_ok(&read->bytes.line) && mmgr_line_ok(&read->files.line) && mmgr_line_ok(&read->ones.line);
}

// The text of the file at `path` of the tree `root`, as the editor holds it, else as the disk keeps it. The cell goes
// into `held_out` or `disk_out`, and the caller gives it back. Its bytes go into `size_out`. The text, or EMBED_NULL
// where neither holds it
static const char *references_text_take(const char *root, const char *path, unsigned long long *size_out,
                                        char **held_out, unsigned char **disk_out)
{
    *held_out = references_open_text(&(OpenTextCfg){.path = path, .size = size_out});
    *disk_out = EMBED_NULL;
    if ((*held_out == EMBED_NULL) && (root != EMBED_NULL))
    {
        char full[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = path, .joined = full);
        *disk_out = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = full, .size_pointer = size_out,
                               .owner = g_code_owner);
    }
    return (*held_out != EMBED_NULL) ? *held_out : (const char *)*disk_out;
}

// The place where the line after `line_ends` line ends starts in `size` bytes of `text`, `size` where the text has
// fewer lines
static unsigned long long references_line_start(const char *text, unsigned long long size, unsigned long long line_ends)
{
    unsigned long long at = 0ULL;
    for (unsigned long long passed = 0ULL; (passed < line_ends) && (at < size); passed += 1ULL)
    {
        const char *const end = cellul.chr(&(CatenaFinitaCfg){.src = text + at, .cap = size - at, .byte = '\n'});
        // a line end that chr finds lies inside the text
        at = (end != EMBED_NULL) ? ((unsigned long long)(end - text) + 1ULL) : size;
    }
    return at;
}

// The line that starts at `at` in `size` bytes of `text` copied into `out`, sized for CLI_REFERENCES_ROW_TEXT, cut to
// the room with a zero after it. Its bytes as copied
static unsigned long long references_line_copy(const char *text, unsigned long long size, unsigned long long at,
                                               char *out)
{
    const char *const end = cellul.chr(&(CatenaFinitaCfg){.src = text + at, .cap = size - at, .byte = '\n'});
    // a line end that chr finds lies inside the text
    unsigned long long length = (end != EMBED_NULL) ? ((unsigned long long)(end - text) - at) : (size - at);
    length = (length < (CLI_REFERENCES_ROW_TEXT - 1ULL)) ? length : (CLI_REFERENCES_ROW_TEXT - 1ULL);
    memor.cpy(&(MemoriaCfg){.dst = out, .src = text + at, .bytes = (embed_word)length});
    out[length] = '\0';
    return length;
}

// The text of the line `line` of the file at `path` of the tree `root`, as the editor holds it, else as the disk keeps
// it. It goes into `out`, sized for CLI_REFERENCES_ROW_TEXT, cut to the room. Its bytes, 0 where neither holds it
static unsigned long long references_line_read(const char *root, const char *path, unsigned int line, char *out)
{
    unsigned long long size = 0ULL;
    char *held = EMBED_NULL;
    unsigned char *disk = EMBED_NULL;
    const char *const text = references_text_take(root, path, &size, &held, &disk);
    unsigned long long length = 0ULL;
    out[0] = '\0';
    if (text != EMBED_NULL)
    {
        length = references_line_copy(text, size, references_line_start(text, size, line), out);
    }
    g_platform_guard->buf_release(held, g_code_owner);
    g_platform_guard->buf_release(disk, g_code_owner);
    return length;
}

// one function that calls the function asked about: a row at its name's line, with the line's text
static void references_caller(const CallReachedCfg *args)
{
    char text[CLI_REFERENCES_ROW_TEXT];
    const ReferencesRead *const read = args->context;
    const unsigned long long length = references_line_read(read->root, args->path, args->line, text);
    references_each(&(UsageCfg){.context = args->context,
                                .path = args->path,
                                .line = args->line,
                                .from = args->from,
                                .to = args->to,
                                .text = text,
                                .length = length});
}

// the rows of `table` counted: a row a file, and a row a reference under a file not closed
EMBED_INLINE void references_layout(const ReferencesCtx *args)
{
    References *const table = args->table;
    unsigned int rows = 0u;
    for (unsigned int at = 0u; at < table->files; at += 1u)
    {
        ReferencesFile file;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = table->cell, .offset = REFERENCES_FILE_AT(at), .dst = &file, .bytes = EMBED_SIZEOF(file)});
        rows += 1u + (file.closed ? 0u : file.count);
    }
    table->rows = rows;
}

// the report of `table` written: the references and files counted with the name, or that the tree found none
EMBED_INLINE void references_report(const ReferencesCtx *args)
{
    References *const table = args->table;
    VerbaLinea line = {table->report, EMBED_SIZEOF(table->report), 0ULL};
    if (table->references == 0u)
    {
        mmgr_line_put(&line, (table->callers) ? command_line_message("references.no-callers")
                                              : command_line_message("references.no-references"));
    }
    else
    {
        // each count with its own singular and plural, then the two in one sentence
        const int one = table->references == 1u;
        const char *const references = one ? "references.reference" : "references.references";
        char found[REFERENCES_COUNT_TEXT];
        char files[REFERENCES_COUNT_TEXT];
        VerbaLinea found_line = {found, EMBED_SIZEOF(found), 0ULL};
        VerbaLinea files_line = {files, EMBED_SIZEOF(files), 0ULL};
        command_line_message_put(
            &(MessageCfg){.id = table->callers ? (one ? "references.caller" : "references.callers") : references,
                          .out = &found_line,
                          .number_names = (const char *const[]){"count"},
                          .numbers = (const unsigned long long[]){table->references},
                          .number_count = 1u});
        command_line_message_put(&(MessageCfg){.id = (table->files == 1u) ? "references.file" : "references.files",
                                               .out = &files_line,
                                               .number_names = (const char *const[]){"count"},
                                               .numbers = (const unsigned long long[]){table->files},
                                               .number_count = 1u});
        (void)mmgr_line_finish(&found_line);
        (void)mmgr_line_finish(&files_line);
        command_line_message_put(
            &(MessageCfg){.id = table->callers ? "references.callers-in-files" : "references.references-in-files",
                          .out = &line,
                          .names = (const char *const[]){"found", "name", "files"},
                          .values = (const char *const[]){found, table->name, files},
                          .sizes = (const unsigned long long[]){MESSAGE_WHOLE, table->name_length, MESSAGE_WHOLE},
                          .count = 3u});
    }
    table->report_length = mmgr_line_finish(&line);
}

// the name searched, into `table`: the bytes of the first reference's span in its line
EMBED_INLINE void references_name_read(const ReferencesCtx *args)
{
    References *const table = args->table;
    table->name_length = 0ULL;
    table->name[0] = '\0';
    if (table->references == 0u)
    {
        return;
    }
    const ReferencesRead *const read = args->read;
    Reference one;
    memor.cpy(&(MemoriaCfg){.dst = &one, .src = read->ones.cell, .bytes = EMBED_SIZEOF(one)});
    const char *const text = read->bytes.cell + one.text;
    const unsigned long long from =
        EMBED_CALL(text_at_size.unit_byte, TextAtSizeCfg, .text = text, .size = one.length, .at = one.from);
    const unsigned long long to =
        EMBED_CALL(text_at_size.unit_byte, TextAtSizeCfg, .text = text, .size = one.length, .at = one.to);
    const unsigned long long length = ((to > from) && (to - from < EMBED_SIZEOF(table->name))) ? to - from : 0ULL;
    memor.cpy(&(MemoriaCfg){.dst = table->name, .src = text + from, .bytes = (embed_word)length});
    table->name[length] = '\0';
    table->name_length = length;
}

// The references of the name at the place, read from the tree into `table`, which holds no cell before. The call gives
// 1, 0 where the tree knows no name there, or -1 with why given
EMBED_INLINE int references_collect(const ReferencesCtx *args)
{
    References *const table = args->table;
    memor.set(&(MemoriaCfg){.dst = table, .val = 0, .bytes = EMBED_SIZEOF(*table)});
    ReferencesRead read;
    memor.set(&(MemoriaCfg){.dst = &read, .val = 0, .bytes = EMBED_SIZEOF(read)});
    platform_text_begun(&read.files, CLI_REFERENCES_CAPACITY, platform_place_g_servers_owner, PLATFORM_TIER_TEMPORARY);
    platform_text_begun(&read.ones, CLI_REFERENCES_CAPACITY, platform_place_g_servers_owner, PLATFORM_TIER_TEMPORARY);
    platform_text_begun(&read.bytes, CLI_REFERENCES_CAPACITY, platform_place_g_servers_owner, PLATFORM_TIER_TEMPORARY);
    read.whole = (read.files.cell != EMBED_NULL) && (read.ones.cell != EMBED_NULL) && (read.bytes.cell != EMBED_NULL);
    read.root = args->root;
    int found = 0;
    if (!read.whole)
    {
        mmgr_line_put(args->err_msg, command_line_message("references.not-enough-memory-references"));
        found = -1;
    }
    else if (args->callers)
    {
        found = EMBED_CALL(symbols_path_context_line.callers, SymbolsPathContextLineCfg, .path = args->path,
                           .line = args->line, .open_text = references_open_text, .each = references_caller,
                           .context = &read, .err_msg = args->err_msg);
    }
    else
    {
        found = EMBED_CALL(symbols_path_context.usages, SymbolsPathContextCfg, .path = args->path, .line = args->line,
                           .col = args->col, .across = 1, .open_text = references_open_text,
                           .each_usage = references_each, .context = &read, .err_msg = args->err_msg);
    }
    table->callers = args->callers;
    if ((found == 1) && !read.whole)
    {
        mmgr_line_put(args->err_msg, command_line_message("references.not-enough-memory-references"));
        found = -1;
    }
    if (found == 1)
    {
        const unsigned long long files_bytes = platform_text_size(&read.files);
        const unsigned long long ones_bytes = platform_text_size(&read.ones);
        const unsigned long long bytes = platform_text_size(&read.bytes);
        table->cell = g_platform_guard->movable_buf_alloc(files_bytes + ones_bytes + bytes, g_servers_owner);
        if (table->cell == EMBED_NULL)
        {
            mmgr_line_put(args->err_msg, command_line_message("references.not-enough-memory-references"));
            found = -1;
        }
        else
        {
            table->files = (unsigned int)(files_bytes / EMBED_SIZEOF(ReferencesFile));
            table->references = read.count;
            table->bytes_at = files_bytes + ones_bytes;
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = table->cell, .offset = 0ULL, .src = read.files.cell, .bytes = (embed_word)files_bytes});
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = table->cell, .offset = files_bytes, .src = read.ones.cell, .bytes = (embed_word)ones_bytes});
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = table->cell, .offset = table->bytes_at, .src = read.bytes.cell, .bytes = (embed_word)bytes});
            EMBED_CALL(references_name_read, ReferencesCtx, .table = table, .read = &read);
            EMBED_CALL(references_layout, ReferencesCtx, .table = table);
        }
    }
    platform_text_ended(&read.files);
    platform_text_ended(&read.ones);
    platform_text_ended(&read.bytes);
    EMBED_CALL(references_report, ReferencesCtx, .table = table);
    return found;
}

// the function that the callers call, its name kept as the name searched of the table at `context`
static void references_called_named(const CallReachedCfg *args)
{
    // Explicit cast reads the context as the table of the search
    References *const table = (References *)args->context;
    const unsigned long long length = (args->length < EMBED_SIZEOF(table->name)) ? args->length : 0ULL;
    memor.cpy(&(MemoriaCfg){.dst = table->name, .src = args->name, .bytes = (embed_word)length});
    table->name[length] = '\0';
    table->name_length = length;
}

// the cell of `table` given back, and nothing in it
static void references_released(References *table)
{
    if (table->cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(table->cell, g_servers_owner);
    }
    memor.set(&(MemoriaCfg){.dst = table, .val = 0, .bytes = EMBED_SIZEOF(*table)});
}

// The end of a search put where the window's thread takes it, as a job of the references. The job drops the end of a
// search whose place a later one took
static void references_landed_job(void *context)
{
    ReferencesLanded *const land = context;
    if (land->ask != s_ask)
    {
        references_released(&land->table);
        return;
    }
    references_released(&s_landed.table);
    memor.cpy(&(MemoriaCfg){.dst = &s_landed, .src = land, .bytes = EMBED_SIZEOF(s_landed)});
}

// A search run to its end on the thread of a worker. It holds the claim of the references only to land the end
static void references_search(const ServersJobCfg *args)
{
    if (args->size < EMBED_SIZEOF(ReferencesSearch))
    {
        return;
    }
    // the call reads the search where the jobs ring hands it, for as long as it runs
    const ReferencesSearch *const search = (const ReferencesSearch *)args->job;
    ReferencesLanded land;
    memor.set(&(MemoriaCfg){.dst = &land, .val = 0, .bytes = EMBED_SIZEOF(land)});
    land.ask = search->ask;
    memor.cpy(&(MemoriaCfg){.dst = land.root, .src = search->root, .bytes = EMBED_SIZEOF(land.root)});
    VerbaLinea why = {land.why, EMBED_SIZEOF(land.why), 0ULL};
    land.found =
        EMBED_CALL(references_collect, ReferencesCtx, .table = &land.table, .path = search->path, .line = search->line,
                   .col = search->col, .root = search->root, .callers = search->callers, .err_msg = &why);
    if ((land.found == 1) && search->callers)
    {
        (void)EMBED_CALL(symbols_path_context_line.function_at, SymbolsPathContextLineCfg, .path = search->path,
                         .line = search->line, .open_text = references_open_text, .each = references_called_named,
                         .context = &land.table, .err_msg = &why);
    }
    land.why_length = mmgr_line_finish(&why);
    job_ring_run(&s_references_jobs, references_landed_job, &land);
}

// the next ask into `context`, as a job of the references. The end of the search before it goes
static void references_asked_job(void *context)
{
    unsigned long long *const ask = context;
    references_released(&s_landed.table);
    s_landed.ask = 0ULL;
    s_asks += 1ULL;
    s_ask = s_asks;
    *ask = s_ask;
}

void cli_references_begin(const CliReferencesPlaceCfg *args)
{
    ReferencesSearch search;
    memor.set(&(MemoriaCfg){.dst = &search, .val = 0, .bytes = EMBED_SIZEOF(search)});
    search.line = args->line;
    search.col = args->col;
    search.callers = args->callers;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = search.path, .src = args->path, .cap = EMBED_SIZEOF(search.path)});
    if (args->root != EMBED_NULL)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = search.root, .src = args->root, .cap = EMBED_SIZEOF(search.root)});
    }
    job_ring_run(&s_references_jobs, references_asked_job, &search.ask);
    if (!EMBED_CALL(servers_run_internal.later, ServersRunCtx, .run = references_search, .job = &search,
                    .size = EMBED_SIZEOF(search)))
    {
        // the pool has no cell for the job, and this thread searches
        EMBED_CALL(references_search, ServersJobCfg, .job = (const char *)&search, .size = EMBED_SIZEOF(search));
    }
}

// One cli_references_ended as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliReferencesPlaceCfg *args;
    int out;
} CliReferencesEndedJob;

static void cli_references_ended_job(void *context)
{
    CliReferencesEndedJob *const job = context;
    const CliReferencesPlaceCfg *const args = job->args;
    if ((s_landed.ask == 0ULL) || (s_landed.ask != s_ask))
    {
        return;
    }
    s_landed.ask = 0ULL;
    s_ask = 0ULL;
    if (!cellul.eq(&(CatenaFinitaCfg){
            .src = s_landed.root, .other = (args->root != EMBED_NULL) ? args->root : "", .cap = PATH_MAX_LEN}))
    {
        // the window opened another tree since
        references_released(&s_landed.table);
        return;
    }
    references_released(&s_references);
    memor.cpy(&(MemoriaCfg){.dst = &s_references, .src = &s_landed.table, .bytes = EMBED_SIZEOF(s_references)});
    memor.set(&(MemoriaCfg){.dst = &s_landed.table, .val = 0, .bytes = EMBED_SIZEOF(s_landed.table)});
    mmgr_line_put_n(args->err_msg, s_landed.why, s_landed.why_length);
    *args->found_out = s_landed.found;
    job->out = 1;
}

int cli_references_ended(const CliReferencesPlaceCfg *args)
{
    CliReferencesEndedJob job = {args, 0};
    job_ring_run(&s_references_jobs, cli_references_ended_job, &job);
    return job.out;
}

static void cli_references_reading_job(void *context)
{
    int *const reading = context;
    *reading = s_ask != 0ULL;
}

int cli_references_reading(void)
{
    int reading = 0;
    job_ring_run(&s_references_jobs, cli_references_reading_job, &reading);
    return reading;
}

// the lines around the place, the text read once and each line copied from where the line before it ended
static int cli_references_preview_run(const CliReferencesPlaceCfg *args)
{
    CliReferencesPreview *const preview = args->preview_out;
    preview->count = 0u;
    unsigned long long size = 0ULL;
    char *held = EMBED_NULL;
    unsigned char *disk = EMBED_NULL;
    const char *const text = references_text_take(args->root, args->path, &size, &held, &disk);
    if (text == EMBED_NULL)
    {
        return 0;
    }
    const unsigned long long half = CLI_REFERENCES_PREVIEW_LINES / 2u;
    preview->first = (args->line > half) ? (args->line - half) : 0ULL;
    unsigned long long at = references_line_start(text, size, preview->first);
    while ((preview->count < CLI_REFERENCES_PREVIEW_LINES) && (at < size))
    {
        preview->length[preview->count] = references_line_copy(text, size, at, preview->text[preview->count]);
        preview->count += 1u;
        at = references_line_start(text + at, size - at, 1ULL) + at;
    }
    g_platform_guard->buf_release(held, g_code_owner);
    g_platform_guard->buf_release(disk, g_code_owner);
    return 1;
}

// One cli_references_preview as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliReferencesPlaceCfg *args;
    int out;
} CliReferencesPreviewJob;

static void cli_references_preview_job(void *context)
{
    CliReferencesPreviewJob *const job = context;
    job->out = cli_references_preview_run(job->args);
}

int cli_references_preview(const CliReferencesPlaceCfg *args)
{
    CliReferencesPreviewJob job = {args, 0};
    job_ring_run(&s_references_jobs, cli_references_preview_job, &job);
    return job.out;
}

// whether `name` is a name: a letter or an underline first, letters, digits and underlines after
EMBED_INLINE int references_is_name(const ReferencesCtx *args)
{
    if (args->name_length == 0ULL)
    {
        return 0;
    }
    for (unsigned long long at = 0ULL; at < args->name_length; at += 1ULL)
    {
        const char byte = args->name[at];
        // Explicit cast reads the byte as its code point
        const int letter = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_ALPHA, .byte = (embed_u8)byte}) || (byte == '_');
        // Explicit cast reads the byte as its code point
        const int digit = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)byte});
        if (!letter && !(digit && (at != 0ULL)))
        {
            return 0;
        }
    }
    return 1;
}

// the view open on the tree's file at `path`: its place, or the views' count where none is
EMBED_INLINE unsigned int references_view_of(const ReferencesCtx *args)
{
    const unsigned int count = editor_view_count();
    char path[PATH_MAX_LEN];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (view_path_at(&(ViewAtCfg){.at = at, .path_out = path}) &&
            cellul.eq(
                &(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN, .other = args->path, .other_cap = PATH_MAX_LEN}))
        {
            return at;
        }
    }
    return count;
}

// the references of the file `file_at` written over with the name, from the last to the first, in the file's view. A
// file that no view holds opens as one first. The call gives how many it wrote, or -1 with why given
EMBED_INLINE int references_file_rename(const ReferencesCtx *args)
{
    ReferencesFile file;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_references.cell,
                                                                 .offset = REFERENCES_FILE_AT(args->file_at),
                                                                 .dst = &file,
                                                                 .bytes = EMBED_SIZEOF(file)});
    char path[PATH_MAX_LEN];
    // the bytes at `file.path`, cut to the room, and a zero after them
    const unsigned long long path_copied =
        (file.path_length < EMBED_SIZEOF(path) - 1ULL) ? file.path_length : EMBED_SIZEOF(path) - 1ULL;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_references.cell,
                                                                 .offset = s_references.bytes_at + file.path,
                                                                 .dst = path,
                                                                 .bytes = (embed_word)path_copied});
    path[path_copied] = '\0';
    unsigned int at = EMBED_CALL(references_view_of, ReferencesCtx, .path = path);
    const int opened_here = at == editor_view_count();
    if (opened_here)
    {
        const int opened = view_file_open(args->root, path, args->rows, args->columns, EMBED_NULL, args->err_msg);
        if (opened < 0)
        {
            return -1;
        }
        at = (unsigned int)opened;
    }
    char key[NAME_MAX_LEN];
    if (!editor_view_key(&(ViewAtCfg){.at = at, .key_out = key}))
    {
        command_line_message_put(&(MessageCfg){.id = "references.view-gone",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){path},
                                               .count = 1u});
        return -1;
    }
    int written = 0;
    for (unsigned int back = file.count; (written >= 0) && (back > 0u); back -= 1u)
    {
        Reference one;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_references.cell,
                                .offset = REFERENCES_ONE_AT((file.first + back - 1u)),
                                .dst = &one,
                                .bytes = EMBED_SIZEOF(one)});
        const ViewInput replace = {.type = VIEW_REPLACE,
                                   .text = args->name,
                                   .length = args->name_length,
                                   .from = {one.line, one.from},
                                   .to = {one.line, one.to}};
        written =
            EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &replace, .err_msg = args->err_msg)
                ? written + 1
                : -1;
    }
    // the code writes a file that no tab had open and closes its view again, as VS Code saves the files that a refactor
    // changes
    if (opened_here)
    {
        char full[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = path, .joined = full);
        if ((written >= 0) &&
            !EMBED_CALL(view_save_table.save, ViewSaveCfg, .key = key, .full = full, .err_msg = args->err_msg))
        {
            written = -1;
        }
        view_file_close(&(ViewAtCfg){.at = at});
    }
    return written;
}

static int cli_references_rename_run(const CliReferencesPlaceCfg *args)
{
    const unsigned long long name_length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = NAME_MAX_LEN});
    if (!EMBED_CALL(references_is_name, ReferencesCtx, .name = args->name, .name_length = name_length))
    {
        mmgr_line_put(args->err_msg, command_line_message("references.new-name-not-valid"));
        return 0;
    }
    references_released(&s_references);
    const int found = EMBED_CALL(references_collect, ReferencesCtx, .table = &s_references, .path = args->path,
                                 .line = args->line, .col = args->col, .err_msg = args->err_msg);
    if (found != 1)
    {
        return found;
    }
    const int displayed = editor_view_displayed();
    int written = 0;
    for (unsigned int at = 0u; (written >= 0) && (at < s_references.files); at += 1u)
    {
        const int file_written = EMBED_CALL(references_file_rename, ReferencesCtx, .file_at = at, .root = args->root,
                                            .rows = args->rows, .columns = args->columns, .name = args->name,
                                            .name_length = name_length, .err_msg = args->err_msg);
        written = (file_written < 0) ? -1 : written + file_written;
    }
    *args->files_out = s_references.files;
    // the view on display before shows again, the files opened for the rename behind it
    if ((displayed >= 0) && (editor_view_displayed() != displayed))
    {
        view_show(&(ViewAtCfg){.at = (unsigned int)displayed});
    }
    cli_references_end();
    return written;
}

// One cli_references_rename as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliReferencesPlaceCfg *args;
    int out;
} CliReferencesRenameJob;

static void cli_references_rename_job(void *context)
{
    CliReferencesRenameJob *const job = context;
    job->out = cli_references_rename_run(job->args);
}

int cli_references_rename(const CliReferencesPlaceCfg *args)
{
    CliReferencesRenameJob job = {args, 0};
    job_ring_run(&s_references_jobs, cli_references_rename_job, &job);
    return job.out;
}

// the rows of the table, which a job reads into `context`
static void cli_references_rows_job(void *context)
{
    unsigned int *const rows = context;
    *rows = (s_references.cell != EMBED_NULL) ? s_references.rows : 0u;
}

unsigned int cli_references_rows(void)
{
    unsigned int rows = 0u;
    job_ring_run(&s_references_jobs, cli_references_rows_job, &rows);
    return rows;
}

// the file whose rows the row `at` is in and the row's place from the file's own: 1 with them, or 0 past the rows
EMBED_INLINE int references_row_find(const ReferencesCtx *args)
{
    unsigned int row = 0u;
    for (unsigned int file_at = 0u; file_at < s_references.files; file_at += 1u)
    {
        ReferencesFile file;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_references.cell,
                                                                     .offset = REFERENCES_FILE_AT(file_at),
                                                                     .dst = &file,
                                                                     .bytes = EMBED_SIZEOF(file)});
        const unsigned int rows = 1u + (file.closed ? 0u : file.count);
        if (args->at < (unsigned long long)row + rows)
        {
            *args->files_out = file_at;
            *args->inside_out = (unsigned int)(args->at - row);
            return 1;
        }
        row += rows;
    }
    return 0;
}

static int cli_references_row_run(const CliReferencesAtRowCfg *args)
{
    unsigned int file_at = 0u;
    unsigned int inside = 0u;
    if ((s_references.cell == EMBED_NULL) ||
        !EMBED_CALL(references_row_find, ReferencesCtx, .at = args->at, .files_out = &file_at, .inside_out = &inside))
    {
        return 0;
    }
    ReferencesFile file;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_references.cell, .offset = REFERENCES_FILE_AT(file_at), .dst = &file, .bytes = EMBED_SIZEOF(file)});
    memor.set(&(MemoriaCfg){.dst = args->row, .val = 0, .bytes = EMBED_SIZEOF(*args->row)});
    // the bytes args->at `file.path`, cut to the room, and a zero after them
    const unsigned long long path_copied = (file.path_length < EMBED_SIZEOF(args->row->path_copied) - 1ULL)
                                               ? file.path_length
                                               : EMBED_SIZEOF(args->row->path_copied) - 1ULL;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_references.cell,
                                                                 .offset = s_references.bytes_at + file.path,
                                                                 .dst = args->row->path_copied,
                                                                 .bytes = (embed_word)path_copied});
    args->row->path_copied[path_copied] = '\0';
    args->row->path = args->row->path_copied;
    if (inside == 0u)
    {
        args->row->type = CLI_REFERENCES_ROW_FILE;
        args->row->name = args->row->path_copied + file.name;
        args->row->name_length = file.path_length - file.name;
        args->row->folder_length = file.name;
        args->row->count = file.count;
        args->row->open = !file.closed;
        return 1;
    }
    Reference one;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_references.cell,
                            .offset = REFERENCES_ONE_AT((file.first + inside - 1u)),
                            .dst = &one,
                            .bytes = EMBED_SIZEOF(one)});
    args->row->type = CLI_REFERENCES_ROW_PLACE;
    args->row->line = one.line;
    args->row->col = one.from;
    args->row->to = one.to;
    // the bytes args->at `one.text`, cut to the room, and a zero after them
    const unsigned long long text_copied = (one.length < EMBED_SIZEOF(args->row->text_copied) - 1ULL)
                                               ? one.length
                                               : EMBED_SIZEOF(args->row->text_copied) - 1ULL;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_references.cell,
                                                                 .offset = s_references.bytes_at + one.text,
                                                                 .dst = args->row->text_copied,
                                                                 .bytes = (embed_word)text_copied});
    args->row->text_copied[text_copied] = '\0';
    args->row->text_length = text_copied;
    args->row->text = args->row->text_copied;
    args->row->match_at = EMBED_CALL(text_at_size.unit_byte, TextAtSizeCfg, .text = args->row->text,
                                     .size = args->row->text_length, .at = one.from);
    const unsigned long long match_end = EMBED_CALL(text_at_size.unit_byte, TextAtSizeCfg, .text = args->row->text,
                                                    .size = args->row->text_length, .at = one.to);
    args->row->match_length = (match_end > args->row->match_at) ? match_end - args->row->match_at : 0ULL;
    return 1;
}

// One cli_references_row as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliReferencesAtRowCfg *args;
    int out;
} CliReferencesRowJob;

static void cli_references_row_job(void *context)
{
    CliReferencesRowJob *const job = context;
    job->out = cli_references_row_run(job->args);
}

int cli_references_row(const CliReferencesAtRowCfg *args)
{
    CliReferencesRowJob job = {args, 0};
    job_ring_run(&s_references_jobs, cli_references_row_job, &job);
    return job.out;
}

static int cli_references_press_run(const CliReferencesAtRowCfg *args)
{
    if (!cli_references_row(&(CliReferencesAtRowCfg){.at = args->at, .row = args->row}))
    {
        return 0;
    }
    if (args->row->type == CLI_REFERENCES_ROW_PLACE)
    {
        return 1;
    }
    unsigned int file_at = 0u;
    unsigned int inside = 0u;
    (void)EMBED_CALL(references_row_find, ReferencesCtx, .at = args->at, .files_out = &file_at, .inside_out = &inside);
    ReferencesFile file;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_references.cell, .offset = REFERENCES_FILE_AT(file_at), .dst = &file, .bytes = EMBED_SIZEOF(file)});
    file.closed = !file.closed;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = s_references.cell, .offset = REFERENCES_FILE_AT(file_at), .src = &file, .bytes = EMBED_SIZEOF(file)});
    EMBED_CALL(references_layout, ReferencesCtx, .table = &s_references);
    return 0;
}

// One cli_references_press as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliReferencesAtRowCfg *args;
    int out;
} CliReferencesPressJob;

static void cli_references_press_job(void *context)
{
    CliReferencesPressJob *const job = context;
    job->out = cli_references_press_run(job->args);
}

int cli_references_press(const CliReferencesAtRowCfg *args)
{
    CliReferencesPressJob job = {args, 0};
    job_ring_run(&s_references_jobs, cli_references_press_job, &job);
    return job.out;
}

static const char *cli_references_report_run(const CliReferencesLengthCfg *args)
{
    memor.cpy(&(MemoriaCfg){
        .dst = args->text_out, .src = s_references.report, .bytes = (embed_word)s_references.report_length});
    args->text_out[s_references.report_length] = '\0';
    *args->length_out = s_references.report_length;
    if (args->name_out != EMBED_NULL)
    {
        memor.cpy(&(MemoriaCfg){
            .dst = args->name_out, .src = s_references.name, .bytes = (embed_word)s_references.name_length});
        args->name_out[s_references.name_length] = '\0';
    }
    return args->text_out;
}

// One cli_references_report as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliReferencesLengthCfg *args;
    const char *out;
} CliReferencesReportJob;

static void cli_references_report_job(void *context)
{
    CliReferencesReportJob *const job = context;
    job->out = cli_references_report_run(job->args);
}

const char *cli_references_report(const CliReferencesLengthCfg *args)
{
    CliReferencesReportJob job = {args, EMBED_NULL};
    job_ring_run(&s_references_jobs, cli_references_report_job, &job);
    return job.out;
}

// the table released, with the search that goes on, as a job
static void cli_references_end_job(void *context)
{
    (void)context;
    references_released(&s_references);
    references_released(&s_landed.table);
    s_landed.ask = 0ULL;
    s_ask = 0ULL;
}

void cli_references_end(void)
{
    job_ring_run(&s_references_jobs, cli_references_end_job, EMBED_NULL);
}
