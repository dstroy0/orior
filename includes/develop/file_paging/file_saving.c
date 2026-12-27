// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// file_saving.c: the save of a paged text, and the copy of its file before the first edit. Each has a worker of its
// own, and a table of the work that goes on
#include "file_saving.h"

#include "../../base/job_ring/job_workers.h"
#include "../../base/pool/pool.h"
#include "../../text/text.h"
#include "file_paging_internal.h"

// The file of a text copied beside it: the text, its file and the copy. Then the mark of the file as the text read it,
// and whether the copy is whole. Last, whether the worker ended its work, and the ticket of its job
typedef struct
{
    FileSaving *one;
    char from[PLATFORM_PATH_BYTES];
    char to[PLATFORM_PATH_BYTES];
    unsigned long long mark;
    int kept;
    embed_atomic_u32 ran;
    embed_u32 ticket;
} SavingKeep;

// A save that goes on: its text, and the serial of the text's edits as the save began. Then the copy of the text that
// the worker writes, and the file that it writes beside the text's. Then that file open with its index, and the answers
// of the write and the open. Then whether the worker ended its work, and the ticket of its job.
//
// Last, the call that the worker makes after the write, with its context and the file that the save is to replace
typedef struct
{
    FileSaving *one;
    unsigned long long edits;
    FilePaged copy;
    char adjacent[PLATFORM_PATH_BYTES];
    FilePaged next;
    FilePageAnswer written;
    FilePageAnswer opened;
    embed_atomic_u32 ran;
    embed_u32 ticket;
    void (*told)(const FileSavingWrittenCfg *args);
    void *context;
    char file[PLATFORM_PATH_BYTES];
} SavingWork;

// The copies that go on, one for each text, and the saves that go on. A text waits for no work of another text, until
// each place of the table has one
#define SAVING_GOING_SHIFT 3u
#define SAVING_GOING (1u << SAVING_GOING_SHIFT)
static SavingKeep s_keeps[SAVING_GOING];
static SavingWork s_works[SAVING_GOING];

// what a byte of the size of a file adds to its mark, an odd number that spreads the sizes over the times
#define SAVING_SIZE_SPREAD 0x9e3779b97f4a7c15ULL

int file_saving_mark(const char *path, unsigned long long *mark)
{
    unsigned long long time_us = 0ULL;
    unsigned long long size = 0ULL;
    if (!platform_file_modified(path, &time_us) || !platform_file_size(path, &size))
    {
        return 0;
    }
    *mark = time_us + (size * SAVING_SIZE_SPREAD);
    return 1;
}

int file_saving_adjacent(const FileSavingPathCfg *args)
{
    const unsigned long long folder =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->path,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}), .set = "/\\");
    VerbaLinea line = mmgr_line_over(args->adjacent, args->capacity);
    mmgr_line_put_n(&line, args->path, folder);
    mmgr_line_ch(&line, '.');
    mmgr_line_put(&line, args->path + folder);
    mmgr_line_put(&line, args->ending);
    return mmgr_line_finish(&line) != 0ULL;
}

// the path of the file of `one` beside it, with the end `ending`, into the PLATFORM_PATH_BYTES bytes at `adjacent`
static int saving_beside(const FileSaving *one, const char *ending, char *adjacent)
{
    return EMBED_CALL(file_saving_adjacent, FileSavingPathCfg, .path = one->file, .ending = ending,
                      .adjacent = adjacent, .capacity = PLATFORM_PATH_BYTES);
}

// `path` put as the file that `paged` reads
static void saving_read_from(FilePaged *paged, const char *path)
{
    VerbaLinea line = mmgr_line_over(paged->path, EMBED_SIZEOF(paged->path));
    mmgr_line_put(&line, path);
    (void)mmgr_line_finish(&line);
}

int file_saving_opened(const FileSavingOpenCfg *args)
{
    FileSaving *const one = args->saving;
    char beside[PLATFORM_PATH_BYTES];
    memor.set(&(MemoriaCfg){.dst = one, .val = 0, .bytes = EMBED_SIZEOF(*one)});
    one->paged = args->paged;
    one->ending_before = args->ending_before;
    one->ending_next = args->ending_next;
    one->shared = args->shared;
    (void)file_saving_mark(args->path, &one->mark);
    VerbaLinea file = mmgr_line_over(one->file, EMBED_SIZEOF(one->file));
    mmgr_line_put(&file, args->path);
    return (mmgr_line_finish(&file) != 0ULL) && saving_beside(one, one->ending_before, beside) &&
           saving_beside(one, one->ending_next, beside);
}

// ---- the copy of the file before the first edit ----

// The copy made on the worker. A file that changed since the text read it, or in the course of the copy, gives none
static int keep_ran(void *job)
{
    // Explicit cast reads the job as the copy that the push gave
    SavingKeep *const keep = (SavingKeep *)job;
    unsigned long long mark = 0ULL;
    keep->kept = EMBED_CALL(query_from_internal.file_copy, QueryFromCtx, .from = keep->from, .to = keep->to) &&
                 file_saving_mark(keep->from, &mark) && (mark == keep->mark);
    EMBED_ATOMIC_STORE(&keep->ran, 1u);
    return 1;
}

static EmbedTicketRingSlot s_keep_jobs[SAVING_GOING];
static JobWorkers s_keep_worker = JOB_WORKERS_INIT(keep_ran, s_keep_jobs, SAVING_GOING_SHIFT);

// the copy of the text `one`, or a free place for EMBED_NULL. EMBED_NULL where none is there
static SavingKeep *keep_of(const FileSaving *one)
{
    SavingKeep *found = EMBED_NULL;
    for (unsigned int at = 0u; (found == EMBED_NULL) && (at < SAVING_GOING); at += 1u)
    {
        found = (s_keeps[at].one == one) ? &s_keeps[at] : EMBED_NULL;
    }
    return found;
}

// the copy of the file of the text ended, where one goes on, after the wait for it
static void keep_ended(const FileSaving *text)
{
    SavingKeep *const keep = keep_of(text);
    if (keep == EMBED_NULL)
    {
        return;
    }
    FileSaving *const one = keep->one;
    job_workers_waited(&s_keep_worker, keep->ticket);
    keep->one = EMBED_NULL;
    if (!keep->kept || one->before)
    {
        (void)platform_file_removed(keep->to);
        return;
    }
    saving_read_from(one->paged, keep->to);
    one->before = 1;
}

// the save of the text `one`, or a free place for EMBED_NULL. EMBED_NULL where none is there
static SavingWork *work_of(const FileSaving *one)
{
    SavingWork *found = EMBED_NULL;
    for (unsigned int at = 0u; (found == EMBED_NULL) && (at < SAVING_GOING); at += 1u)
    {
        found = (s_works[at].one == one) ? &s_works[at] : EMBED_NULL;
    }
    return found;
}

FilePageAnswer file_saving_edit(const FileSavingCfg *args)
{
    FileSaving *const one = args->saving;
    SavingKeep *keep = keep_of(one);
    if ((keep != EMBED_NULL) && (EMBED_ATOMIC_LOAD(&keep->ran) != 0u))
    {
        keep_ended(one);
    }
    // a save that goes on keeps the file itself
    if (!one->shared || one->before || one->kept || (work_of(one) != EMBED_NULL))
    {
        return FILE_PAGE_DONE;
    }
    unsigned long long mark = 0ULL;
    if (file_saving_mark(one->file, &mark) && (mark != one->mark))
    {
        return FILE_PAGE_CHANGED;
    }
    // the reader of the index reads the path of the file, and thus no copy begins before its end
    if (!EMBED_ATOMIC_LOAD(&one->paged->index.done) || EMBED_ATOMIC_LOAD(&one->paged->index.read_state) ||
        (job_workers_started(&s_keep_worker, 1u) == 0u))
    {
        return FILE_PAGE_DONE;
    }
    if (keep_of(EMBED_NULL) == EMBED_NULL)
    {
        keep_ended(s_keeps[0].one);
    }
    keep = keep_of(EMBED_NULL);
    memor.cpy(&(MemoriaCfg){.dst = keep->from, .src = one->file, .bytes = EMBED_SIZEOF(keep->from)});
    // the open of the record made sure that the path fits
    (void)saving_beside(one, one->ending_before, keep->to);
    keep->mark = one->mark;
    keep->kept = 0;
    EMBED_ATOMIC_STORE(&keep->ran, 0u);
    keep->one = one;
    one->kept = 1;
    keep->ticket = job_workers_push(&s_keep_worker, keep);
    return FILE_PAGE_DONE;
}

// ---- the save ----

// The work of a save: the copy written beside the file, and that file opened and indexed. It takes no claim. Where the
// pool closed first, the process ends. The answer is then 0, and the worker ends
static int work_ran(void *job)
{
    // Explicit cast reads the job as the save that the push gave
    SavingWork *const work = (SavingWork *)job;
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return 0;
    }
    work->written = EMBED_CALL(file_paging_write, FilePagingOpenCfg, .paged = &work->copy, .path = work->adjacent);
    if ((work->written == FILE_PAGE_DONE) && (work->told != EMBED_NULL))
    {
        work->told(&(FileSavingWrittenCfg){.file = work->file, .adjacent = work->adjacent, .context = work->context});
    }
    if (work->written == FILE_PAGE_DONE)
    {
        work->opened = EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &work->next, .path = work->adjacent,
                                  .shadow = work->copy.shadow, .owner = work->copy.owner);
    }
    platform_pool_pass_left(&pass);
    if ((work->written == FILE_PAGE_DONE) && (work->opened == FILE_PAGE_DONE))
    {
        EMBED_CALL(file_paging_index_read, FilePagingCfg, .paged = &work->next);
    }
    EMBED_ATOMIC_STORE(&work->ran, 1u);
    return 1;
}

// the worker of the saves, which writes one file at a time, and the places of its ring
static EmbedTicketRingSlot s_work_jobs[SAVING_GOING];
static JobWorkers s_work_worker = JOB_WORKERS_INIT(work_ran, s_work_jobs, SAVING_GOING_SHIFT);

// The new file put in the place of the text's file. With no edit since the save began, the text takes the new file and
// its index, and the file before it goes. With an edit, the text goes on in the file before, which first takes a name
// beside. No edit moves from one to the other.
//
// A refusal of the system leaves the text's file in its place, and the new file goes
static FilePageAnswer work_placed(SavingWork *work)
{
    FileSaving *const one = work->one;
    const int edited = one->paged->edits != work->edits;
    char before[PLATFORM_PATH_BYTES];
    (void)saving_beside(one, one->ending_before, before);
    // a text that an earlier save left in the file before stays there
    const int moves = edited && !one->before;
    one->step = FILE_SAVING_STEP_BESIDE;
    if (moves && !EMBED_CALL(query_from_internal.file_rename, QueryFromCtx, .from = one->file, .to = before))
    {
        one->error = system_error();
        (void)platform_file_removed(work->adjacent);
        return FILE_PAGE_UNWRITTEN;
    }
    one->step = FILE_SAVING_STEP_PLACE;
    if (!EMBED_CALL(query_from_internal.file_rename, QueryFromCtx, .from = work->adjacent, .to = one->file))
    {
        one->error = system_error();
        (void)platform_file_removed(work->adjacent);
        if (moves)
        {
            (void)EMBED_CALL(query_from_internal.file_rename, QueryFromCtx, .from = before, .to = one->file);
        }
        return FILE_PAGE_UNWRITTEN;
    }
    if (edited)
    {
        saving_read_from(one->paged, before);
        one->before = 1;
        return FILE_PAGE_DONE;
    }
    EMBED_CALL(file_paging_close, FilePagingCfg, .paged = one->paged);
    one->kept = 0;
    (void)file_saving_mark(one->file, &one->mark);
    if (one->before)
    {
        (void)platform_file_removed(before);
        one->before = 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = one->paged, .src = &work->next, .bytes = EMBED_SIZEOF(*one->paged)});
    saving_read_from(one->paged, one->file);
    memor.set(&(MemoriaCfg){.dst = &work->next, .val = 0, .bytes = EMBED_SIZEOF(work->next)});
    return FILE_PAGE_DONE;
}

// the end of the save of the text, where one goes on, after the wait for its work
static void work_ended(const FileSaving *text)
{
    SavingWork *const work = work_of(text);
    if (work == EMBED_NULL)
    {
        return;
    }
    FileSaving *const one = work->one;
    job_workers_waited(&s_work_worker, work->ticket);
    one->step = FILE_SAVING_STEP_WRITE;
    one->error = 0u;
    one->answer = (work->written != FILE_PAGE_DONE) ? work->written : work->opened;
    if ((one->answer == FILE_PAGE_DONE) && !EMBED_ATOMIC_LOAD(&work->next.index.done))
    {
        one->answer = FILE_PAGE_UNREAD;
    }
    if (one->answer == FILE_PAGE_DONE)
    {
        one->answer = work_placed(work);
    }
    else
    {
        (void)platform_file_removed(work->adjacent);
    }
    if (work->next.piece != EMBED_NULL)
    {
        EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &work->next);
    }
    EMBED_CALL(file_paging_copy_free, FilePagingCopyCfg, .copy = &work->copy);
    one->state = (one->answer == FILE_PAGE_DONE) ? FILE_SAVING_DONE : FILE_SAVING_REFUSED;
    work->one = EMBED_NULL;
}

void file_saving_ended(const FileSavingCfg *args)
{
    work_ended(args->saving);
    keep_ended(args->saving);
}

FilePageAnswer file_saving_begin(const FileSavingCfg *args)
{
    FileSaving *const one = args->saving;
    EMBED_CALL(file_saving_ended, FileSavingCfg, .saving = one);
    if (work_of(EMBED_NULL) == EMBED_NULL)
    {
        work_ended(s_works[0].one);
    }
    SavingWork *const work = work_of(EMBED_NULL);
    const FilePageAnswer copied =
        EMBED_CALL(file_paging_copy, FilePagingCopyCfg, .paged_read = one->paged, .copy = &work->copy);
    if (copied != FILE_PAGE_DONE)
    {
        return copied;
    }
    if (job_workers_started(&s_work_worker, 1u) == 0u)
    {
        EMBED_CALL(file_paging_copy_free, FilePagingCopyCfg, .copy = &work->copy);
        return FILE_PAGE_NO_ROOM;
    }
    memor.set(&(MemoriaCfg){.dst = &work->next, .val = 0, .bytes = EMBED_SIZEOF(work->next)});
    // the open of the record made sure that the path fits
    (void)saving_beside(one, one->ending_next, work->adjacent);
    memor.cpy(&(MemoriaCfg){.dst = work->file, .src = one->file, .bytes = EMBED_SIZEOF(work->file)});
    work->opened = FILE_PAGE_DONE;
    EMBED_ATOMIC_STORE(&work->ran, 0u);
    work->edits = one->paged->edits;
    work->told = args->written;
    work->context = args->context;
    work->one = one;
    one->state = FILE_SAVING_GOES_ON;
    work->ticket = job_workers_push(&s_work_worker, work);
    return FILE_PAGE_DONE;
}

FileSavingState file_saving_state(const FileSavingCfg *args)
{
    FileSaving *const one = args->saving;
    const SavingWork *const work = work_of(one);
    if ((work != EMBED_NULL) && (EMBED_ATOMIC_LOAD(&work->ran) != 0u))
    {
        work_ended(one);
    }
    const FileSavingState state = one->state;
    one->state = (state == FILE_SAVING_GOES_ON) ? state : FILE_SAVING_NONE;
    return state;
}

FilePageAnswer file_saving_run(const FileSavingCfg *args)
{
    const FilePageAnswer begun = file_saving_begin(args);
    if (begun != FILE_PAGE_DONE)
    {
        return begun;
    }
    work_ended(args->saving);
    args->saving->state = FILE_SAVING_NONE;
    return args->saving->answer;
}

void file_saving_close(const FileSavingCfg *args)
{
    FileSaving *const one = args->saving;
    file_saving_ended(args);
    EMBED_CALL(file_paging_close, FilePagingCfg, .paged = one->paged);
    if (one->before)
    {
        (void)platform_file_removed(one->paged->path);
        one->before = 0;
    }
}
