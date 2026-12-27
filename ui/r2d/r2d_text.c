// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_text.c: the texts of the files that r2d has open. The file of a text stays on the disk, and its pages give the
// lines (file_paging.h). An edit puts its lines into the shadow of the file. The steps of undo keep the lines that went
// out and those that came in (undo_steps.h).
//
// The lines of a text are places in its file. Thus the first edit takes a copy of that file, which no other program
// changes (file_saving.h). A text with no edit reads its file again where another program changed it. The thread of the
// window alone calls these
#include "r2d_text.h"

#include "../../includes/base/system_calls/query_internal.h"
#include "../../includes/base/system_calls/system_calls.h"
#include "../../includes/develop/editor/undo_steps.h"
#include "../../includes/develop/file_paging/file_saving.h"
#include "../../includes/platform/platform_pool.h"
#include "../../includes/program/command_line/command_line_base.h"
#include "../../includes/program/command_line/command_line_base_calls.h"
#include "../../includes/text/messages/messages.h"
#include "../../includes/text/text.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

// the texts that are open at once at most: the file of r2d, and the maps that the game editor writes
#define TEXTS_MOST 32u
// the folder of the shadows in the folder of orior
#define TEXT_SHADOWS "/r2d/texts"
// the bytes of the end of a name beside a file: the number of the process and a word
#define TEXT_ENDING 48u
// a column past the end of each line
#define TEXT_LINE_END (~0ULL)

// The record of a step of undo: the step, then the cursor before it and after it
typedef struct
{
    UndoStep step;
    Position before;
    Position after;
} TextStep;
_Static_assert(EMBED_SIZEOF(TextStep) <= (UNDO_RECORD_WORDS * EMBED_SIZEOF(unsigned long long)),
               "r2d_text.c: the record of a step passes the words of undo_steps.h");

// A text: whether it is open, its key, its pages, its save, and its steps of undo. Then its cursor and its serial. Last
// is the mark of the file that another program wrote and that a save refused to write over
typedef struct
{
    int open;
    char key[NAME_MAX_LEN];
    FilePaged paged;
    FileSaving saving;
    UndoSteps steps;
    Position cursor;
    unsigned long long serial;
    unsigned long long warned;
} TextFile;
static TextFile s_texts[TEXTS_MOST];

// The ends of the names of the files beside a file, which have the number of this process. Two windows of r2d with one
// file open thus write no file of each other
static char s_before[TEXT_ENDING];
static char s_next[TEXT_ENDING];

// the last serial that a text has. No two states of a text have the same serial
static unsigned long long s_serial;

// the open text of the key `key`, or a place with no text for EMBED_NULL. EMBED_NULL where there is none
static TextFile *text_found(const char *key)
{
    for (unsigned int at = 0u; at < TEXTS_MOST; at += 1u)
    {
        TextFile *const file = &s_texts[at];
        const int found = (key == EMBED_NULL)
                              ? !file->open
                              : (file->open && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = file->key, .other = key,
                                                          .cap = EMBED_SIZEOF(file->key)));
        if (found)
        {
            return file;
        }
    }
    return EMBED_NULL;
}

static void text_changed(TextFile *file)
{
    s_serial += 1ULL;
    file->serial = s_serial;
}

// the lines of the text, which its index has whole from the open
static unsigned long long text_total(TextFile *file)
{
    int done = 0;
    return EMBED_CALL(file_paging_total, FilePagingCfg, .paged = &file->paged, .done = &done);
}

static void text_reason_put(VerbaLinea *err_msg, const char *message)
{
    if (err_msg != EMBED_NULL)
    {
        mmgr_line_put(err_msg, command_line_message(message));
    }
}

static void text_path_reason_put(VerbaLinea *err_msg, const char *message, const char *name, const char *path)
{
    command_line_message_put(&(MessageCfg){.id = message,
                                           .out = err_msg,
                                           .names = (const char *const[]){name},
                                           .values = (const char *const[]){path},
                                           .count = 1u});
}

// a shadow of the folder of the shadows, whose name starts with the number of its process. It goes where that process
// runs no more
static void text_shadow_left(void *context, const char *name, int is_folder)
{
    const char *const folder = (const char *)context;
    const unsigned long long length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = NAME_MAX_LEN);
    const unsigned long long number = EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = name, .size = length);
    // the number of a process fits an unsigned int on each system
    if (is_folder || EMBED_CALL(pid_internal.process_running, PidCtx, .pid = (unsigned int)number))
    {
        return;
    }
    char path[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    if (mmgr_line_finish(&line) != 0ULL)
    {
        (void)platform_file_removed(path);
    }
}

// The path of the shadow of `file` into `shadow`, PATH_MAX_LEN bytes. The first call makes the
// ends of the names of this process. It also takes out each shadow whose process runs no more. 1, or 0 where the folder
// of orior is not there
static int text_shadow_named(const TextFile *file, char *shadow)
{
    char folder[PATH_MAX_LEN];
    char home[PATH_MAX_LEN];
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = home))
    {
        return 0;
    }
    VerbaLinea line = mmgr_line_over(folder, EMBED_SIZEOF(folder));
    mmgr_line_put(&line, home);
    mmgr_line_put(&line, TEXT_SHADOWS);
    if ((mmgr_line_finish(&line) == 0ULL) || !platform_folders_made(folder, 0700u))
    {
        return 0;
    }
    const unsigned long long process = platform_process_id();
    if (s_before[0] == '\0')
    {
        const char *const words[] = {R2D_TEXT_BESIDE "before", R2D_TEXT_BESIDE "saving"};
        char *const ends[] = {s_before, s_next};
        for (unsigned int at = 0u; at < 2u; at += 1u)
        {
            VerbaLinea end = mmgr_line_over(ends[at], TEXT_ENDING);
            mmgr_line_ch(&end, '.');
            mmgr_line_decimal(&end, process, 1u);
            mmgr_line_put(&end, words[at]);
            (void)mmgr_line_finish(&end);
        }
        (void)platform_folder_listed(folder, text_shadow_left, folder);
    }
    line = mmgr_line_over(shadow, PATH_MAX_LEN);
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_decimal(&line, process, 1u);
    mmgr_line_ch(&line, '-');
    // the place of a text is below TEXTS_MOST
    mmgr_line_decimal(&line, (unsigned long long)(file - s_texts), 1u);
    return mmgr_line_finish(&line) != 0ULL;
}

// The text `file` read from its file at `path`, with no edit and no step of undo. The answer is that of the pages
static FilePageAnswer text_read_in(TextFile *file, const char *path)
{
    char shadow[PATH_MAX_LEN];
    if (!text_shadow_named(file, shadow) ||
        !EMBED_CALL(file_saving_opened, FileSavingOpenCfg, .saving = &file->saving, .paged = &file->paged, .path = path,
                    .ending_before = s_before, .ending_next = s_next, .shared = 1))
    {
        return FILE_PAGE_SHADOW_UNWRITTEN;
    }
    const FilePageAnswer opened = EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &file->paged, .path = path,
                                             .shadow = shadow, .owner = g_r2d_owner);
    if (opened != FILE_PAGE_DONE)
    {
        return opened;
    }
    file->open = 1;
    file->warned = 0ULL;
    EMBED_CALL(undo_steps.begin, UndoStepsCfg, .steps = &file->steps, .size = EMBED_SIZEOF(TextStep),
               .owner = g_r2d_owner);
    text_changed(file);
    int done = 0;
    EMBED_CALL(file_paging_index_read, FilePagingCfg, .paged = &file->paged);
    (void)EMBED_CALL(file_paging_total, FilePagingCfg, .paged = &file->paged, .done = &done);
    return done ? FILE_PAGE_DONE : FILE_PAGE_UNREAD;
}

static void text_let_go(TextFile *file)
{
    EMBED_CALL(undo_steps.end, UndoStepsCfg, .steps = &file->steps);
    EMBED_CALL(file_saving_close, FileSavingCfg, .saving = &file->saving);
    file->open = 0;
}

// The text `file` read again from its file, which another program changed. The cursor stays where the text has its
// place. 1, or 0 where the file does not read, and the text
// then goes
static int text_read_again(TextFile *file)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = path, .src = file->saving.file, .cap = EMBED_SIZEOF(path));
    text_let_go(file);
    if (text_read_in(file, path) != FILE_PAGE_DONE)
    {
        if (file->open)
        {
            text_let_go(file);
        }
        return 0;
    }
    return EMBED_CALL(r2d_text_placed, R2dTextCfg, .key = file->key, .from = file->cursor);
}

// The step before each edit of `file`. The first edit waits for the copy of the file, and the text then reads that
// copy. 1, or 0 where another program changed the file. The text then has the lines of the new file, and takes no edit
static int text_edit_begun(TextFile *file)
{
    if (file->saving.before)
    {
        return 1;
    }
    if (EMBED_CALL(file_saving_edit, FileSavingCfg, .saving = &file->saving) == FILE_PAGE_CHANGED)
    {
        (void)text_read_again(file);
        return 0;
    }
    EMBED_CALL(file_saving_ended, FileSavingCfg, .saving = &file->saving);
    return 1;
}

int r2d_text_opened(const R2dTextCfg *args)
{
    char path[PATH_MAX_LEN];
    char relative[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = args->path, .joined = path);
    EMBED_CALL(path_root_internal.relative, PathRootCtx, .path = path, .root = args->root, .relative_out = relative);
    VerbaLinea key = mmgr_line_over(args->key_out, NAME_MAX_LEN);
    mmgr_line_put(&key, R2D_TEXT_KEY_HEAD);
    mmgr_line_put(&key, relative);
    if (mmgr_line_finish(&key) == 0ULL)
    {
        return 0;
    }
    if (text_found(args->key_out) != EMBED_NULL)
    {
        return 1;
    }
    TextFile *const file = text_found(EMBED_NULL);
    if (file == EMBED_NULL)
    {
        text_reason_put(args->err_msg, "pages.not-enough-memory-paged");
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = file, .val = 0, .bytes = EMBED_SIZEOF(*file));
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = file->key, .src = args->key_out, .cap = EMBED_SIZEOF(file->key));
    const FilePageAnswer read = text_read_in(file, path);
    if (read == FILE_PAGE_DONE)
    {
        return 1;
    }
    if (file->open)
    {
        text_let_go(file);
    }
    if (read == FILE_PAGE_NO_ROOM)
    {
        text_reason_put(args->err_msg, "pages.not-enough-memory-paged");
        return 0;
    }
    text_path_reason_put(args->err_msg, "pages.cannot-read", "path", path);
    return 0;
}

void r2d_text_closed(const R2dTextCfg *args)
{
    TextFile *const file = text_found(args->key);
    if (file != EMBED_NULL)
    {
        text_let_go(file);
    }
}

int r2d_text_refreshed(void)
{
    int read = 0;
    for (unsigned int at = 0u; at < TEXTS_MOST; at += 1u)
    {
        TextFile *const file = &s_texts[at];
        unsigned long long mark = 0ULL;
        // a text with a copy of its file has edits, and it stays as it is until its save
        const int apart = file->open && !file->saving.before && !undo_steps_changed(&file->steps) &&
                          file_saving_mark(file->saving.file, &mark) && (mark != file->saving.mark);
        read = (apart && text_read_again(file)) || read;
    }
    return read;
}

int r2d_text_marks(const char *key, R2dTextMarks *marks)
{
    TextFile *const file = text_found(key);
    *marks = (R2dTextMarks){.lines = (file != EMBED_NULL) ? text_total(file) : 0ULL,
                            .serial = (file != EMBED_NULL) ? file->serial : 0ULL};
    return file != EMBED_NULL;
}

// The lines of `file` from `first` to before `to` onto `out`, with a line end after each one, and after the last one
// where `ended` is 1. The bytes before the last line go into `last_out`. 1, or 0 where a line does not read or `out` is
// full
static int text_lines_put(TextFile *file, unsigned long long first, unsigned long long to, int ended, VerbaLinea *out,
                          unsigned long long *last_out)
{
    FilePageLines lines = {.owner = g_r2d_owner};
    unsigned long long block_max = FILE_PAGE_BLOCK;
    unsigned long long longer = 0ULL;
    unsigned long long bytes = 0ULL;
    int whole = first < to;
    for (unsigned long long from = first; whole && (from < to);)
    {
        unsigned long long next = from;
        whole = EMBED_CALL(file_paging_block_read, FilePagingBlockCfg, .paged = &file->paged, .from = from, .total = to,
                           .block_max = &block_max, .to = &next, .line = &longer, .lines = &lines) == FILE_PAGE_DONE;
        // a read that gives fewer lines than its block is past the text
        whole = whole && (lines.count == (next - from));
        for (unsigned long long at = 0ULL; whole && (at < lines.count); at += 1ULL)
        {
            const int last = (from + at + 1ULL) == to;
            *last_out = bytes;
            mmgr_line_put_n(out, lines.text + lines.start[at], lines.length[at]);
            bytes += lines.length[at] + 1ULL;
            if (!last || ended)
            {
                mmgr_line_ch(out, '\n');
            }
        }
        from = next;
    }
    EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &lines);
    return whole && mmgr_line_ok(out);
}

int r2d_text_read(const R2dTextCfg *args)
{
    TextFile *const file = text_found(args->key);
    unsigned long long last = 0ULL;
    return (file != EMBED_NULL) && text_lines_put(file, args->first, args->last + 1ULL, 0, args->out, &last);
}

// the lines of `file` from `first` to before `to` given to the call of `args`, in a cell for that call alone
static int text_given(const R2dTextCfg *args, TextFile *file, unsigned long long first, unsigned long long to)
{
    // the reach has a line end for each line but the last one of the text, and the end of the text comes after it
    const unsigned long long bytes =
        EMBED_CALL(file_paging_reach, FilePagingReadCfg, .paged = &file->paged, .from = first, .to = to) + 2ULL;
    char *const cell = g_platform_guard->temporary_buf_alloc(bytes, g_r2d_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    VerbaLinea out = mmgr_line_over(cell, bytes);
    unsigned long long last = 0ULL;
    const int whole = text_lines_put(file, first, to, 0, &out, &last);
    if (whole)
    {
        const unsigned long long length = out.at;
        (void)mmgr_line_finish(&out);
        EMBED_CALL(args->each, EachTextLengthCfg, .context = args->context, .text = cell, .length = length);
    }
    g_platform_guard->buf_release(cell, g_r2d_owner);
    return whole;
}

int r2d_text_spanned(const R2dTextCfg *args)
{
    TextFile *const file = text_found(args->key);
    return (file != EMBED_NULL) && text_given(args, file, args->first, args->last + 1ULL);
}

int r2d_text_whole(const R2dTextCfg *args)
{
    TextFile *const file = text_found(args->key);
    return (file != EMBED_NULL) && text_given(args, file, 0ULL, text_total(file));
}

Position r2d_text_end(const R2dTextCfg *args)
{
    unsigned long long breaks = 0ULL;
    unsigned long long last = 0ULL;
    TextLine line = {0ULL, 0ULL, 0ULL};
    int ends = 0;
    // The walk jumps from each line break to the next. The last line stops at the end of the text, with no line break
    while (!ends)
    {
        last = line.next;
        line = EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = args->text, .at = last, .size = args->length);
        ends = line.stop == args->length;
        breaks += ends ? 0ULL : 1ULL;
    }
    // the last line of a write lies inside its text, which fits an embed_word
    const unsigned long long units = EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = args->text + last,
                                                .size = (embed_word)(args->length - last));
    return (Position){args->from.line + breaks, ((breaks == 0ULL) ? args->from.col : 0ULL) + units};
}

// The step of an edit of `file`: the span from `from` to `to` went out with `taken`, and `put` came in. `type` is a
// type of undo_steps.h. The cursor goes to the end of the edit. 1, or 0 where the pool has no room for the step
static int text_step_added(TextFile *file, const UndoStepsCfg *edit)
{
    TextStep step;
    int joined = 0;
    UndoStepsCfg added = *edit;
    added.steps = &file->steps;
    added.record = &step;
    added.joined_out = &joined;
    added.end = EMBED_CALL(r2d_text_end, R2dTextCfg, .text = edit->put, .length = edit->put_length, .from = edit->from);
    if (undo_steps.added(&added) != UNDO_DONE)
    {
        return 0;
    }
    step.before = joined ? step.before : file->cursor;
    file->cursor = added.end;
    step.after = added.end;
    EMBED_CALL(undo_steps.write, UndoStepsCfg, .steps = &file->steps, .at = file->steps.done - 1u,
               .record_read = &step);
    return 1;
}

// The lines that the `count` edits at `edits` take out of `file` onto `taken`, each with a line end. The bytes up to
// the end of the lines of each edit go into `ends`. 1, or 0 where a line does not read
static int text_taken_read(TextFile *file, const FilePageEdit *edits, unsigned long long count, PlatformText *taken,
                           unsigned long long *ends)
{
    FilePageRange *const ranges =
        g_platform_guard->temporary_buf_alloc((embed_word)count * EMBED_SIZEOF(FilePageRange), g_r2d_owner);
    if (ranges == EMBED_NULL)
    {
        return 0;
    }
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        ranges[at] = (FilePageRange){edits[at].from, edits[at].to};
    }
    FilePageLines lines = {.owner = g_r2d_owner};
    unsigned long long bytes = 0ULL;
    unsigned long long now = 0ULL;
    int whole = 1;
    while (whole && (now < count))
    {
        whole = EMBED_CALL(file_paging_ranges_get, FilePagingRangesCfg, .paged = &file->paged, .range = ranges + now,
                           .count = count - now, .lines = &lines) == FILE_PAGE_DONE;
        // a full read with no line has a line longer than a read holds
        whole = whole && (!lines.full || (lines.count != 0ULL));
        unsigned long long at = 0ULL;
        while (whole && (now < count) && ((at < lines.count) || (ranges[now].from == ranges[now].to)))
        {
            if (ranges[now].from == ranges[now].to)
            {
                ends[now] = bytes;
                now += 1ULL;
                continue;
            }
            mmgr_line_put_n(&taken->line, lines.text + lines.start[at], lines.length[at]);
            mmgr_line_ch(&taken->line, '\n');
            bytes += lines.length[at] + 1ULL;
            ranges[now].from += 1ULL;
            at += 1ULL;
        }
        // a read that is not full gives each line of the ranges
        whole = whole && (lines.full || (now == count));
    }
    EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &lines);
    g_platform_guard->buf_release(ranges, g_r2d_owner);
    return whole && mmgr_line_ok(&taken->line);
}

// the type of the step of undo of a write at the place `drag` in its step
static unsigned int text_step_type(unsigned int drag)
{
    static const unsigned int s_types[] = {
        [R2D_TEXT_ALONE] = UNDO_ALONE, [R2D_TEXT_BEGUN] = UNDO_DRAG, [R2D_TEXT_JOINED] = UNDO_DRAGGED};
    return s_types[drag];
}

// The `count` edits at `edits` of whole lines put into `file`, none of which reaches its last line. They are one step
// of undo, from the last one to the first. 1, or 0
static int text_edits_put(TextFile *file, const FilePageEdit *edits, unsigned long long count, unsigned int drag)
{
    unsigned long long *const ends =
        g_platform_guard->temporary_buf_alloc((embed_word)count * EMBED_SIZEOF(unsigned long long), g_r2d_owner);
    if (ends == EMBED_NULL)
    {
        return 0;
    }
    PlatformText taken;
    platform_text_begun(&taken, FILE_PAGE_PUT, platform_owner_place(g_r2d_owner), PLATFORM_TIER_MOVABLE);
    int whole = text_taken_read(file, edits, count, &taken, ends);
    const char *const out = whole ? platform_text_bytes(&taken) : EMBED_NULL;
    whole = (out != EMBED_NULL) && (EMBED_CALL(file_paging_put_each, FilePagingPutEachCfg, .paged = &file->paged,
                                               .edit = edits, .count = count) == FILE_PAGE_DONE);
    if (whole)
    {
        text_changed(file);
    }
    for (unsigned long long left = count; whole && (left > 0ULL); left -= 1ULL)
    {
        const FilePageEdit *const edit = &edits[left - 1ULL];
        const unsigned long long begin = (left > 1ULL) ? ends[left - 2ULL] : 0ULL;
        const unsigned int begins = ((count > 1ULL) && (drag == R2D_TEXT_ALONE)) ? R2D_TEXT_BEGUN : drag;
        whole =
            text_step_added(file, &(UndoStepsCfg){.from = {edit->from, 0ULL},
                                                  .to = {edit->to, 0ULL},
                                                  .put = edit->text,
                                                  .put_length = edit->size,
                                                  .taken = out + begin,
                                                  .taken_length = ends[left - 1ULL] - begin,
                                                  .type = text_step_type((left == count) ? begins : R2D_TEXT_JOINED),
                                                  .now_ms = clock_milliseconds()});
    }
    platform_text_ended(&taken);
    g_platform_guard->buf_release(ends, g_r2d_owner);
    return whole;
}

// 1 where the write of `length` bytes at `text` over the span from `from` to `to` changes whole lines of `file` alone,
// and leaves its last line
static int text_lined(TextFile *file, Position from, Position to, const char *text, unsigned long long length)
{
    return (from.col == 0ULL) && (to.col == 0ULL) && ((length == 0ULL) || (text[length - 1ULL] == '\n')) &&
           (to.line < text_total(file));
}

// The `length` bytes at `text` put over the span from `*from` to `*to` of `file`. A place past the end of a line or of
// the text goes to that end first. The bytes that went out go onto `taken`, which can be EMBED_NULL. 1, or 0
static int text_span_put(TextFile *file, Position *from, Position *to, const char *text, unsigned long long length,
                         PlatformText *taken)
{
    const unsigned long long total = text_total(file);
    *from = (from->line < total) ? *from : (Position){total - 1ULL, TEXT_LINE_END};
    *to = (to->line < total) ? *to : (Position){total - 1ULL, TEXT_LINE_END};
    if (to->line < from->line)
    {
        return 0;
    }
    PlatformText lines;
    platform_text_begun(&lines, FILE_PAGE_PUT, platform_owner_place(g_r2d_owner), PLATFORM_TIER_MOVABLE);
    unsigned long long last = 0ULL;
    const int reads = text_lines_put(file, from->line, to->line + 1ULL, 1, &lines.line, &last);
    const unsigned long long bytes = platform_text_size(&lines);
    const char *const old = reads ? platform_text_bytes(&lines) : EMBED_NULL;
    int whole = old != EMBED_NULL;
    unsigned long long head = 0ULL;
    unsigned long long tail = 0ULL;
    if (whole)
    {
        const TextLine first = EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = old, .at = 0ULL, .size = bytes);
        // each line of the read ends with a line end, and the last one ends with the read
        const unsigned long long rest = bytes - last - 1ULL;
        head = EMBED_CALL(text_at_size.unit_byte, TextAtSizeCfg, .text = old, .at = from->col, .size = first.stop);
        tail =
            last + EMBED_CALL(text_at_size.unit_byte, TextAtSizeCfg, .text = old + last, .at = to->col, .size = rest);
        from->col = EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = old, .size = (embed_word)head);
        to->col =
            EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = old + last, .size = (embed_word)(tail - last));
        whole = head <= tail;
    }
    const unsigned long long size = whole ? (head + length + (bytes - tail)) : 0ULL;
    char *const cell = whole ? g_platform_guard->temporary_buf_alloc((embed_word)size + 1u, g_r2d_owner) : EMBED_NULL;
    if (cell != EMBED_NULL)
    {
        VerbaLinea out = mmgr_line_over(cell, size + 1ULL);
        mmgr_line_put_n(&out, old, head);
        mmgr_line_put_n(&out, text, length);
        mmgr_line_put_n(&out, old + tail, bytes - tail);
        whole = mmgr_line_ok(&out) &&
                (EMBED_CALL(file_paging_put, FilePagingPutCfg, .paged = &file->paged, .from = from->line,
                            .to = to->line + 1ULL, .text = cell, .size = size) == FILE_PAGE_DONE);
        g_platform_guard->buf_release(cell, g_r2d_owner);
    }
    if ((cell != EMBED_NULL) && whole && (taken != EMBED_NULL))
    {
        mmgr_line_put_n(&taken->line, old + head, tail - head);
        whole = mmgr_line_ok(&taken->line);
    }
    platform_text_ended(&lines);
    return (cell != EMBED_NULL) && whole;
}

int r2d_text_lined(const R2dTextCfg *args)
{
    TextFile *const file = text_found(args->key);
    if ((file == EMBED_NULL) || (args->count == 0ULL))
    {
        return file != EMBED_NULL;
    }
    if (!text_edit_begun(file))
    {
        return 0;
    }
    int lined = 1;
    for (unsigned long long at = 0ULL; lined && (at < args->count); at += 1ULL)
    {
        const FilePageEdit *const edit = &args->edits_read[at];
        lined = text_lined(file, (Position){edit->from, 0ULL}, (Position){edit->to, 0ULL}, edit->text, edit->size);
    }
    if (lined)
    {
        return text_edits_put(file, args->edits_read, args->count, args->drag);
    }
    // an edit that reaches the last line goes in alone, and thus each goes in alone, from the last one to the first
    int whole = 1;
    for (unsigned long long left = args->count; whole && (left > 0ULL); left -= 1ULL)
    {
        const FilePageEdit *const edit = &args->edits_read[left - 1ULL];
        const unsigned int begins =
            ((args->count > 1ULL) && (args->drag == R2D_TEXT_ALONE)) ? R2D_TEXT_BEGUN : args->drag;
        whole = EMBED_CALL(r2d_text_replaced, R2dTextCfg, .key = args->key, .text = edit->text, .length = edit->size,
                           .from = {edit->from, 0ULL}, .to = {edit->to, 0ULL},
                           .drag = (left == args->count) ? begins : R2D_TEXT_JOINED);
    }
    return whole;
}

int r2d_text_replaced(const R2dTextCfg *args)
{
    TextFile *const file = text_found(args->key);
    if ((file == EMBED_NULL) || !text_edit_begun(file))
    {
        return 0;
    }
    if ((args->from.line <= args->to.line) && text_lined(file, args->from, args->to, args->text, args->length))
    {
        const FilePageEdit edit = {args->from.line, args->to.line, args->text, args->length};
        return text_edits_put(file, &edit, 1ULL, args->drag);
    }
    Position from = args->from;
    Position to = args->to;
    PlatformText taken;
    platform_text_begun(&taken, FILE_PAGE_PUT, platform_owner_place(g_r2d_owner), PLATFORM_TIER_MOVABLE);
    int whole = text_span_put(file, &from, &to, args->text, args->length, &taken);
    if (whole)
    {
        text_changed(file);
    }
    const char *const out = whole ? platform_text_bytes(&taken) : EMBED_NULL;
    whole = (out != EMBED_NULL) && text_step_added(file, &(UndoStepsCfg){.from = from,
                                                                         .to = to,
                                                                         .put = args->text,
                                                                         .put_length = args->length,
                                                                         .taken = out,
                                                                         .taken_length = platform_text_size(&taken),
                                                                         .type = text_step_type(args->drag),
                                                                         .now_ms = clock_milliseconds()});
    platform_text_ended(&taken);
    return whole;
}

int r2d_text_cursor(const R2dTextCfg *args)
{
    const TextFile *const file = text_found(args->key);
    if (file != EMBED_NULL)
    {
        *args->cursor = file->cursor;
    }
    return file != EMBED_NULL;
}

int r2d_text_placed(const R2dTextCfg *args)
{
    TextFile *const file = text_found(args->key);
    if (file == EMBED_NULL)
    {
        return 0;
    }
    const unsigned long long total = text_total(file);
    Position place = (args->from.line < total) ? args->from : (Position){total - 1ULL, TEXT_LINE_END};
    if (place.col != 0ULL)
    {
        FilePageLines line = {.owner = g_r2d_owner};
        const int reads = (EMBED_CALL(file_paging_lines_get, FilePagingReadCfg, .paged = &file->paged,
                                      .from = place.line, .to = place.line + 1ULL, .lines = &line) == FILE_PAGE_DONE) &&
                          (line.count == 1ULL);
        // a line of a read is below FILE_PAGE_READ_TEXT bytes
        const unsigned long long units =
            reads ? EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = line.text + line.start[0],
                               .size = (embed_word)line.length[0])
                  : 0ULL;
        place.col = (place.col < units) ? place.col : units;
        EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &line);
    }
    file->cursor = place;
    return 1;
}

// a step of undo or of redo: its text, and the call that hears its writes
typedef struct
{
    TextFile *file;
    const R2dTextCfg *args;
} TextWalk;

// one edit of an undo or a redo written into the text of the walk in the context
static int text_step_put(const UndoWriteCfg *write)
{
    // Explicit cast reads the context as the walk that the step gave
    const TextWalk *const walk = (const TextWalk *)write->context;
    TextFile *const file = walk->file;
    Position from = write->from;
    Position to = write->to;
    const int lined = text_lined(file, from, to, write->text, write->length);
    const int whole = lined ? (EMBED_CALL(file_paging_put, FilePagingPutCfg, .paged = &file->paged, .from = from.line,
                                          .to = to.line, .text = write->text, .size = write->length) == FILE_PAGE_DONE)
                            : text_span_put(file, &from, &to, write->text, write->length, EMBED_NULL);
    if (whole && (walk->args->wrote != EMBED_NULL))
    {
        walk->args->wrote(
            &(R2dTextCfg){.key = file->key, .from = from, .to = to, .text = write->text, .length = write->length},
            walk->args->context);
    }
    return whole;
}

int r2d_text_stepped(const R2dTextCfg *args)
{
    TextFile *const file = text_found(args->key);
    if (file == EMBED_NULL)
    {
        return 0;
    }
    if (!text_edit_begun(file))
    {
        text_path_reason_put(args->err_msg, "pages-edit.file-changed", "path", file->saving.file);
        return 0;
    }
    const int undoes =
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = "undo", .cap = EMBED_SIZEOF("undo"));
    TextStep step;
    TextWalk walked = {.file = file, .args = args};
    const UndoStepsCfg walk = {.steps = &file->steps, .record = &step, .write = text_step_put, .context = &walked};
    const unsigned int answer = undoes ? undo_steps.undone(&walk) : undo_steps.redone(&walk);
    if (answer == UNDO_NONE)
    {
        return 1;
    }
    // a step that stopped in its middle changed the text too
    text_changed(file);
    if (answer != UNDO_DONE)
    {
        text_reason_put(args->err_msg, "view-write.not-enough-memory-text");
        return 0;
    }
    file->cursor = undoes ? step.before : step.after;
    return 1;
}

int r2d_text_saved(const R2dTextCfg *args)
{
    TextFile *const file = text_found(args->key);
    if (file == EMBED_NULL)
    {
        return 0;
    }
    unsigned long long mark = 0ULL;
    // the second save after another program wrote the file writes over it
    if (file_saving_mark(file->saving.file, &mark) && (mark != file->saving.mark) && (mark != file->warned))
    {
        file->warned = mark;
        text_path_reason_put(args->err_msg, "window-notice.file-changed-apart", "path", file->saving.file);
        return 0;
    }
    if (EMBED_CALL(file_saving_run, FileSavingCfg, .saving = &file->saving) != FILE_PAGE_DONE)
    {
        text_path_reason_put(args->err_msg, "pages-edit.cannot-write", "shadow", file->saving.file);
        return 0;
    }
    file->warned = 0ULL;
    EMBED_CALL(undo_steps.saved, UndoStepsCfg, .steps = &file->steps);
    return 1;
}

int r2d_text_modified(const R2dTextCfg *args)
{
    const TextFile *const file = text_found(args->key);
    return (file != EMBED_NULL) && undo_steps_changed(&file->steps);
}
