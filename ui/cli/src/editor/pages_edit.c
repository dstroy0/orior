// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pages_edit.c: a paged text's edits written over its pieces, and its lines written since the code read the file. Also
// its matches, and the text saved to its file
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "files.h"
#include "pages_internal.h"

// the max bytes of the matches that find writes
#define CLI_PAGE_FOUND (1u << 24u)

typedef struct
{
    const char *line;
    unsigned long long length;
    unsigned long long col;
    const CliEdit *edit;
    CliPaged *one;
    FilePageLines *lines_out;
    const FilePageLines *lines;
    unsigned char *storage;
    VerbaLinea *err_msg;
} PagesEditCtx;

// the byte a col counted in UTF-16 units falls at in `length` bytes of `line`, past its end for a col past it
EMBED_INLINE unsigned long long cli_byte_at(const PagesEditCtx *args)
{
    unsigned long long length = args->length;
    unsigned long long units = 0ULL;
    for (unsigned long long at = 0ULL; at < length;)
    {
        if (units >= args->col)
        {
            return at;
        }
        unsigned int character = 0u;
        at += EMBED_CALL(cli_json_tree_length.lossy_character, CliJsonTreeLengthCfg,
                         .text_bytes = (const unsigned char *)args->line, .length = length, .at = at,
                         .character = &character);
        units += (character > 0xffffu) ? 2ULL : 1ULL;
    }
    return length;
}

// one edit written over the text: 1, or 0 with why given. The code reads the lines that it reaches into `lines`. It
// keeps the head of the first and the tail of the last about its text, in a cell of their size. Then it puts those
// lines in their place (file_paging_put)
EMBED_INLINE int cli_edit_write(const PagesEditCtx *args)
{
    CliPaged *one = args->one;
    FilePageLines *lines = args->lines_out;
    VerbaLinea *err_msg = args->err_msg;
    const unsigned long long reach = args->edit->to.line + 1ULL;
    if (!EMBED_CALL(cli_pages_lines_err_msg_internal.page_lines_get, CliPagesLinesErrMsgCtx, .one = one,
                    .from = args->edit->from.line, .to_value = reach, .lines = lines, .err_msg = err_msg))
    {
        return 0;
    }
    if (lines->full)
    {
        mmgr_line_put(err_msg, cli_message("pages-edit.lines-edit-reaches-more"));
        return 0;
    }
    if ((lines->count == 0ULL) || (lines->count != (reach - args->edit->from.line)))
    {
        return EMBED_CALL(cli_pages_answer_internal.page_answered, CliPagesAnswerCtx, .answer = FILE_PAGE_PAST_TEXT,
                          .one = one, .line = args->edit->to.line, .err_msg = err_msg);
    }
    const char *const first = lines->text + lines->start[0];
    const unsigned long long first_length = lines->length[0];
    const char *const last = lines->text + lines->start[lines->count - 1ULL];
    const unsigned long long last_length = lines->length[lines->count - 1ULL];
    const unsigned long long head =
        EMBED_CALL(cli_byte_at, PagesEditCtx, .line = first, .length = first_length, .col = args->edit->from.col);
    const unsigned long long tail =
        EMBED_CALL(cli_byte_at, PagesEditCtx, .line = last, .length = last_length, .col = args->edit->to.col);
    // the head, the edit's text, the tail, the newline that ends the last line, and the byte a line reserves back for
    // its terminator
    const unsigned long long size = head + args->edit->length + (last_length - tail) + 2ULL;
    if (size > FILE_PAGE_PUT)
    {
        return EMBED_CALL(cli_pages_answer_internal.page_answered, CliPagesAnswerCtx, .answer = FILE_PAGE_PUT_LARGER,
                          .one = one, .err_msg = err_msg);
    }
    char *const text = g_platform_guard->temporary_buf_alloc(size, g_cli_editor_owner);
    if (text == NULL)
    {
        mmgr_line_put(err_msg, cli_message("pages-edit.not-enough-memory-edit"));
        return 0;
    }
    VerbaLinea written = {text, size, 0ULL};
    mmgr_line_put_n(&written, first, head);
    mmgr_line_put_n(&written, args->edit->text, args->edit->length);
    mmgr_line_put_n(&written, last + tail, last_length - tail);
    mmgr_line_ch(&written, '\n');
    if (!mmgr_line_ok(&written))
    {
        g_platform_guard->buf_release(text, g_cli_editor_owner);
        mmgr_line_put(err_msg, cli_message("pages-edit.not-enough-memory-edit"));
        return 0;
    }
    const FilePageAnswer put = EMBED_CALL(file_paging_put, FilePagingPutCfg, .paged = &one->paged,
                                          .from = args->edit->from.line, .to = reach, .text = text, .size = written.at);
    g_platform_guard->buf_release(text, g_cli_editor_owner);
    return EMBED_CALL(cli_pages_answer_internal.page_answered, CliPagesAnswerCtx, .answer = put, .one = one,
                      .err_msg = err_msg);
}

static int cli_pages_edit_run(const CliPagesOutErrMsgCfg *args)
{
    CliPaged *const one =
        EMBED_CALL(cli_pages_err_msg_internal.paged_get, CliPagesErrMsgCtx, .key = args->key, .err_msg = args->err_msg);
    FilePageLines lines = {.owner = g_cli_editor_owner};
    int written = one != NULL;
    const int done = written;
    for (unsigned int change = 0u; written && (change < args->count_u32); change += 1u)
    {
        unsigned int at = args->edits[change];
        while (written && (at > 0u))
        {
            written = EMBED_CALL(cli_edit_write, PagesEditCtx, .one = one, .edit = &args->changes[change][at - 1u],
                                 .lines_out = &lines, .err_msg = args->err_msg);
            at -= 1u;
        }
    }
    if (written)
    {
        EMBED_CALL(cli_pages_one_internal.page_shape_write, CliPagesOneCtx, .one = one, .out = args->out);
    }
    if (done)
    {
        EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &lines);
    }
    return written;
}

// One call of cli_pages_edit as a job of the pages: its arguments, and its result as the job ends
typedef struct
{
    const CliPagesOutErrMsgCfg *args;
    int result;
} CliPagesJobPagesEdit;

// the job of cli_pages_edit, run by the thread that holds the claim of the pages
static void cli_pages_edit_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliPagesJobPagesEdit *const call = (CliPagesJobPagesEdit *)context;
    call->result = cli_pages_edit_run(call->args);
}

int cli_pages_edit(const CliPagesOutErrMsgCfg *args)
{
    CliPagesJobPagesEdit call = {args, 0};
    cli_pages_run(cli_pages_edit_job, &call);
    return call.result;
}

static int cli_pages_change_run(const CliPagesPathCfg *args)
{
    CliPaged *const one =
        EMBED_CALL(cli_pages_err_msg_internal.paged_get, CliPagesErrMsgCtx, .key = args->key, .err_msg = args->err_msg);
    if (one != NULL)
    {
        const unsigned long long indexed = EMBED_CALL(file_paging_indexed, FilePagingCfg, .paged = &one->paged);
        unsigned long long at = 0ULL;
        unsigned int runs = 0u;
        mmgr_line_ch(args->out, '[');
        for (unsigned int index = 0u; index < one->paged.pieces; index += 1u)
        {
            FilePagePiece piece = {0};
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = one->paged.piece,
                                                                         .offset = (embed_word)index * sizeof(piece),
                                                                         .dst = &piece,
                                                                         .bytes = sizeof(piece)});
            const unsigned long long count =
                EMBED_CALL(file_paging_piece_lines, FilePagingPieceCfg, .piece = &piece, .indexed = indexed);
            if (piece.written)
            {
                mmgr_line_put(args->out, (runs != 0u) ? ",[" : "[");
                mmgr_line_decimal(args->out, at, 0u);
                mmgr_line_ch(args->out, ',');
                mmgr_line_decimal(args->out, at + count, 0u);
                mmgr_line_ch(args->out, ']');
                runs += 1u;
            }
            at += count;
        }
        mmgr_line_ch(args->out, ']');
    }
    return one != NULL;
}

// One call of cli_pages_change as a job of the pages: its arguments, and its result as the job ends
typedef struct
{
    const CliPagesPathCfg *args;
    int result;
} CliPagesJobPagesChange;

// the job of cli_pages_change, run by the thread that holds the claim of the pages
static void cli_pages_change_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliPagesJobPagesChange *const call = (CliPagesJobPagesChange *)context;
    call->result = cli_pages_change_run(call->args);
}

int cli_pages_change(const CliPagesPathCfg *args)
{
    CliPagesJobPagesChange call = {args, 0};
    cli_pages_run(cli_pages_change_job, &call);
    return call.result;
}

// the bytes of a block's units, a unit for each byte of the lines read at max, rounded up to a whole word. The starts
// and lengths after the units begin on that word
EMBED_INLINE unsigned long long cli_block_unit_bytes(const PagesEditCtx *args)
{
    return ((args->lines->used * sizeof(unsigned short)) + 7ULL) & ~7ULL;
}

// the bytes that a block of UTF-16 lines for find takes over the lines read. That is a unit for each byte at max. A
// character of one to three bytes is one unit, and one of four bytes is two. Also each line's start and length
EMBED_INLINE unsigned long long cli_block_bytes(const PagesEditCtx *args)
{
    const unsigned long long count = (args->lines->count < FILE_PAGE_BLOCK) ? args->lines->count : FILE_PAGE_BLOCK;
    return EMBED_CALL(cli_block_unit_bytes, PagesEditCtx, .lines = args->lines) +
           (2ULL * count * sizeof(unsigned long long));
}

// the lines read made a block of UTF-16 lines for find, in `storage` of cli_block_bytes
EMBED_INLINE CliLines cli_block_get(const PagesEditCtx *args)
{
    const FilePageLines *lines = args->lines;
    const unsigned long long count = (lines->count < FILE_PAGE_BLOCK) ? lines->count : FILE_PAGE_BLOCK;
    unsigned long long *const start =
        (unsigned long long *)(void *)(args->storage + EMBED_CALL(cli_block_unit_bytes, PagesEditCtx, .lines = lines));
    CliLines block = {
        (unsigned short *)args->storage, lines->used, 0ULL, start, start + count, (unsigned int)count, 0u, 0};
    for (unsigned long long line = 0ULL; line < count; line += 1ULL)
    {
        const char *const text = lines->text + lines->start[line];
        const unsigned long long size = lines->length[line];
        block.start[block.lines] = block.used;
        for (unsigned long long at = 0ULL; at < size;)
        {
            unsigned int character = 0u;
            at += EMBED_CALL(cli_json_tree_length.lossy_character, CliJsonTreeLengthCfg,
                             .text_bytes = (const unsigned char *)text, .length = size, .at = at,
                             .character = &character);
            const unsigned long long need = (character > 0xffffu) ? 2ULL : 1ULL;
            if ((block.used + need) > block.units_max)
            {
                block.full = 1;
                break;
            }
            // each unit of a character is below 2^16
            block.unit[block.used] =
                (unsigned short)((character > 0xffffu) ? (0xd800u + ((character - 0x10000u) >> 10u)) : character);
            if (need == 2ULL)
            {
                block.unit[block.used + 1ULL] = (unsigned short)(0xdc00u + ((character - 0x10000u) & 0x3ffu));
            }
            block.used += need;
        }
        block.length[block.lines] = block.used - block.start[block.lines];
        block.lines += 1u;
    }
    return block;
}

// The matches found so far: where the code writes them, the first line of the block, and how many
typedef struct
{
    VerbaLinea *out;
    unsigned long long from;
    unsigned long long found;
} CliPageFound;

static void cli_page_match(const CliFound3Cfg *args)
{
    CliPageFound *const found = (CliPageFound *)args->context;
    mmgr_line_put(found->out, (found->found != 0ULL) ? ",[" : "[");
    mmgr_line_decimal(found->out, found->from + args->line, 0u);
    mmgr_line_ch(found->out, ',');
    mmgr_line_decimal(found->out, args->from, 0u);
    mmgr_line_ch(found->out, ',');
    mmgr_line_decimal(found->out, args->to, 0u);
    mmgr_line_ch(found->out, ']');
    found->found += 1ULL;
}

static int cli_pages_find_run(const CliPagesOutErrMsgNeedleCfg *args)
{
    const CliDocNeedle *needle = args->needle;
    unsigned long long max = args->max;
    VerbaLinea *err_msg = args->err_msg;
    CliPaged *const one =
        EMBED_CALL(cli_pages_err_msg_internal.paged_get, CliPagesErrMsgCtx, .key = args->key, .err_msg = err_msg);
    char *const found_text =
        (one != NULL) ? g_platform_guard->temporary_buf_alloc(CLI_PAGE_FOUND, g_cli_editor_owner) : NULL;
    if ((one != NULL) && (found_text == NULL))
    {
        mmgr_line_put(err_msg, cli_message("pages-edit.not-enough-memory-find"));
    }
    FilePageLines lines = {.owner = g_cli_editor_owner};
    int read = found_text != NULL;
    const int done = read;
    int whole = 0;
    const unsigned long long total =
        read ? EMBED_CALL(file_paging_total, FilePagingCfg, .paged = &one->paged, .done = &whole) : 0ULL;
    VerbaLinea written = {found_text, CLI_PAGE_FOUND, 0ULL};
    CliPageFound found = {&written, 0ULL, 0ULL};
    unsigned long long block_max = FILE_PAGE_BLOCK;
    for (unsigned long long from = 0ULL; read && (from < total) && (found.found < max);)
    {
        unsigned long long to = from;
        read = EMBED_CALL(cli_pages_lines_internal.page_block_read, CliPagesLinesCtx, .one = one, .from = from,
                          .total = total, .block_max = &block_max, .to = &to, .lines = &lines, .err_msg = err_msg);
        // the code reads a block of more than CLI_PAGE_FIND_TEXT bytes again as half as many lines
        if (read && (lines.used > CLI_PAGE_FIND_TEXT) && (block_max > 1ULL))
        {
            block_max /= 2ULL;
            continue;
        }
        // the block's units and lines, a cell sized to the lines read, given back as the code searches the block. The
        // code reads a block whose units the cells cannot meet again as half as many lines
        unsigned char *const storage =
            read ? g_platform_guard->temporary_buf_alloc(EMBED_CALL(cli_block_bytes, PagesEditCtx, .lines = &lines),
                                                         g_cli_editor_owner)
                 : NULL;
        if (read && (storage == NULL))
        {
            if (block_max > 1ULL)
            {
                block_max /= 2ULL;
                continue;
            }
            mmgr_line_put(err_msg, cli_message("pages-edit.not-enough-memory-find-2"));
            read = 0;
        }
        if (read)
        {
            const CliLines block = EMBED_CALL(cli_block_get, PagesEditCtx, .lines = &lines, .storage = storage);
            found.from = from;
            read = EMBED_CALL(cli_document_lines.find_each, CliDocumentLinesCfg, .lines = &block, .needle = needle,
                              .max = max - found.found, .each = cli_page_match, .context = &found, .err_msg = err_msg);
        }
        g_platform_guard->buf_release(storage, g_cli_editor_owner);
        from = to;
    }
    if (read)
    {
        mmgr_line_ch(args->out, '[');
        mmgr_line_put_n(args->out, found_text, written.at);
        mmgr_line_ch(args->out, ']');
    }
    if (done)
    {
        EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &lines);
    }
    g_platform_guard->buf_release(found_text, g_cli_editor_owner);
    return read;
}

// One call of cli_pages_find as a job of the pages: its arguments, and its result as the job ends
typedef struct
{
    const CliPagesOutErrMsgNeedleCfg *args;
    int result;
} CliPagesJobPagesFind;

// the job of cli_pages_find, run by the thread that holds the claim of the pages
static void cli_pages_find_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliPagesJobPagesFind *const call = (CliPagesJobPagesFind *)context;
    call->result = cli_pages_find_run(call->args);
}

int cli_pages_find(const CliPagesOutErrMsgNeedleCfg *args)
{
    CliPagesJobPagesFind call = {args, 0};
    cli_pages_run(cli_pages_find_job, &call);
    return call.result;
}

static int cli_pages_save_run(const CliPagesPathCfg *args)
{
    VerbaLinea *err_msg = args->err_msg;
    CliPaged *const one =
        EMBED_CALL(cli_pages_err_msg_internal.paged_get, CliPagesErrMsgCtx, .key = args->key, .err_msg = err_msg);
    if (one == NULL)
    {
        return 0;
    }
    if (!EMBED_ATOMIC_LOAD(&one->paged.index.done))
    {
        mmgr_line_put(err_msg, cli_message("pages-edit.file-still-being-read"));
        return 0;
    }
    // the text goes to the file as the tree writes every file: beside it, then moved over it once whole
    char adjacent[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_files_path_err_msg.saving_adjacent, CliFilesPathErrMsgCfg, .path = one->paged.path,
                    .file = one->paged.path, .adjacent = adjacent, .err_msg = err_msg))
    {
        return 0;
    }
    const FilePageAnswer write =
        EMBED_CALL(file_paging_write, FilePagingOpenCfg, .paged = &one->paged, .path = adjacent);
    if (!EMBED_CALL(cli_pages_answer_internal.page_answered, CliPagesAnswerCtx, .answer = write, .one = one,
                    .path = adjacent, .err_msg = err_msg))
    {
        return 0;
    }
    if (!EMBED_CALL(cli_files_path.save, CliFilesPathCfg, .adjacent_read = adjacent, .path = one->paged.path,
                    .file = one->paged.path, .err_msg = err_msg))
    {
        return 0;
    }
    char path[CLI_PATH_MAX_LEN];
    memor.cpy(&(MemoriaCfg){
        .dst = path,
        .src = one->paged.path,
        .bytes = cellul.len(&(CatenaFinitaCfg){.src = one->paged.path, .cap = sizeof(one->paged.path)}) + 1u});
    const int opened = EMBED_CALL(cli_pages_err_msg_internal.page_open_read_state, CliPagesErrMsgCtx, .key = args->key,
                                  .path = path, .behind = 0, .out = args->out, .err_msg = err_msg);
    return opened;
}

// One call of cli_pages_save as a job of the pages: its arguments, and its result as the job ends
typedef struct
{
    const CliPagesPathCfg *args;
    int result;
} CliPagesJobPagesSave;

// the job of cli_pages_save, run by the thread that holds the claim of the pages
static void cli_pages_save_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliPagesJobPagesSave *const call = (CliPagesJobPagesSave *)context;
    call->result = cli_pages_save_run(call->args);
}

int cli_pages_save(const CliPagesPathCfg *args)
{
    CliPagesJobPagesSave call = {args, 0};
    cli_pages_run(cli_pages_save_job, &call);
    return call.result;
}
