// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_sheets.c: the store of the sheets that the servers bake. It is a static table of R2D_SHEETS places, one for
// each file, as the problems keep theirs (servers_problems.c). A place holds the key of its file and the count of the
// check that put it. It holds the mark of its bake and its head. It holds the movable cells of its pages, its frames
// and its animations.
//
// Only a job of the ring of the sheets reads and writes the places. A put takes the place of its file, else an empty
// place, else the place with the oldest read. A check of the tree takes no place of an open file. The put gives back
// the cells of the sheet that it replaces. The count of every put is atomic, so that the preview loads it with no job
#include "servers_sheets_internal.h"

#include "../../../includes/base/job_ring/job_ring.h"
#include "../../../includes/base/pool/pool.h"
#include "../../../includes/text/text.h"
#include "cellularum_laboro/cellularum_laboro.h"

// A place of the store: whether a sheet is in it, the key of its file, and the count of the check that put it. Then
// the time of its last read or put on the clock of the store, and the sheet
typedef struct
{
    int used;
    char key[PATH_MAX_LEN];
    unsigned long long run;
    unsigned long long read_at;
    R2dSheetMade made;
} SheetsPlace;

// The store: its places, and its clock, which a read or a put moves. Only a job of the ring reads and writes them.
// Outside the ring lies the count of every put
typedef struct
{
    SheetsPlace places[R2D_SHEETS];
    unsigned long long clock;
    embed_atomic_u64 count;
} ServersSheets;

static ServersSheets s_sheets;

// the job ring of the store
static JobRing s_sheets_jobs = JOB_RING_INIT(s_sheets_jobs);

// One call of the store as a job: its key, its arguments and the sheet of a put, and the answer as the job ends
typedef struct
{
    const char *key;
    const CliServersSheetsCfg *args;
    R2dSheetMade *made;
    R2dSheetMark *mark_out;
    unsigned long long run;
    int answer;
} SheetsJob;

// the movable cell `cell` given back, none where it is EMBED_NULL
static void sheets_cell_released(const CarcerMovableEntry *cell)
{
    if (cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(cell, g_servers_owner);
    }
}

void r2d_sheets_released(R2dSheetMade *made)
{
    for (unsigned int page = 0u; page < REDDO2D_PAGES; page += 1u)
    {
        sheets_cell_released(made->pages[page]);
        made->pages[page] = EMBED_NULL;
    }
    sheets_cell_released(made->frames);
    sheets_cell_released(made->spans);
    sheets_cell_released(made->bones);
    sheets_cell_released(made->outlines);
    sheets_cell_released(made->images);
    made->frames = EMBED_NULL;
    made->spans = EMBED_NULL;
    made->bones = EMBED_NULL;
    made->outlines = EMBED_NULL;
    made->images = EMBED_NULL;
}

// the place of the file of `key`, else EMBED_NULL. The table holds R2D_SHEETS places, and each read walks it whole
static SheetsPlace *sheets_found(const char *key)
{
    for (unsigned int at = 0u; at < R2D_SHEETS; at += 1u)
    {
        SheetsPlace *const place = &s_sheets.places[at];
        if (place->used && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = place->key, .other = key, .cap = PATH_MAX_LEN))
        {
            return place;
        }
    }
    return EMBED_NULL;
}

// The place for a new file of the check `run`: an empty place, else the place with the oldest read, its sheet given
// back. A check of the tree takes only a place of a check of the tree. Thus it gives back no sheet of an open file.
// EMBED_NULL where no place is free to it
static SheetsPlace *sheets_freed(unsigned long long run)
{
    SheetsPlace *oldest = EMBED_NULL;
    for (unsigned int at = 0u; at < R2D_SHEETS; at += 1u)
    {
        SheetsPlace *const place = &s_sheets.places[at];
        if (!place->used)
        {
            return place;
        }
        const int free_to_run = (run != 0ULL) || (place->run == 0ULL);
        oldest = (free_to_run && ((oldest == EMBED_NULL) || (place->read_at < oldest->read_at))) ? place : oldest;
    }
    if (oldest != EMBED_NULL)
    {
        r2d_sheets_released(&oldest->made);
        oldest->used = 0;
    }
    return oldest;
}

// the job of a mark: the mark of the place of the key copied out
static void sheets_marked_job(void *context)
{
    SheetsJob *const job = (SheetsJob *)context;
    const SheetsPlace *const place = sheets_found(job->key);
    job->answer = (place != EMBED_NULL) ? 1 : 0;
    if (place != EMBED_NULL)
    {
        *job->mark_out = place->made.mark;
    }
}

int r2d_sheets_marked(const char *key, R2dSheetMark *mark_out)
{
    SheetsJob job = {.key = key, .mark_out = mark_out};
    job_ring_run(&s_sheets_jobs, sheets_marked_job, &job);
    return job.answer;
}

// The job of a put. A check of a lower count than the place's puts nothing. Thus a check of the tree, of count 0,
// replaces no sheet of a check of an open file. Each put moves the count of every put, and the head takes that count
static void sheets_put_job(void *context)
{
    SheetsJob *const job = (SheetsJob *)context;
    SheetsPlace *place = sheets_found(job->key);
    if ((place != EMBED_NULL) && (job->run < place->run))
    {
        job->answer = 0;
        return;
    }
    if (place == EMBED_NULL)
    {
        place = sheets_freed(job->run);
        if (place == EMBED_NULL)
        {
            job->answer = 0;
            return;
        }
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = place->key, .src = job->key, .cap = PATH_MAX_LEN);
    }
    else
    {
        r2d_sheets_released(&place->made);
    }
    const unsigned long long count =
        EMBED_CALL(embed_atomic_u64_table.load, EmbedAtomicU64LoadCfg, .word = &s_sheets.count) + 1ULL;
    s_sheets.clock += 1ULL;
    place->used = 1;
    place->run = job->run;
    place->read_at = s_sheets.clock;
    place->made = *job->made;
    place->made.head.puts = count;
    EMBED_CALL(embed_atomic_u64_table.store, EmbedAtomicU64StoreCfg, .word = &s_sheets.count, .value = count);
    job->answer = 1;
}

int r2d_sheets_put(const char *key, unsigned long long run, R2dSheetMade *made)
{
    SheetsJob job = {.key = key, .made = made, .run = run};
    job_ring_run(&s_sheets_jobs, sheets_put_job, &job);
    if (!job.answer)
    {
        r2d_sheets_released(made);
    }
    return job.answer;
}

unsigned long long r2d_sheets_count(void)
{
    return EMBED_CALL(embed_atomic_u64_table.load, EmbedAtomicU64LoadCfg, .word = &s_sheets.count);
}

// The place of a read whose puts are the puts of the head that its reader holds, its clock moved. EMBED_NULL where the
// store keeps no such sheet
static SheetsPlace *sheets_read(const SheetsJob *job)
{
    SheetsPlace *const place = sheets_found(job->key);
    if ((place == EMBED_NULL) || (place->made.head.puts != job->args->puts))
    {
        return EMBED_NULL;
    }
    s_sheets.clock += 1ULL;
    place->read_at = s_sheets.clock;
    return place;
}

// the job of a head: the head of the place copied out, with no check of its puts
static void sheets_head_job(void *context)
{
    SheetsJob *const job = (SheetsJob *)context;
    SheetsPlace *const place = sheets_found(job->key);
    job->answer = (place != EMBED_NULL) ? 1 : 0;
    if (place != EMBED_NULL)
    {
        s_sheets.clock += 1ULL;
        place->read_at = s_sheets.clock;
        *job->args->head_out = place->made.head;
    }
}

// the job of an animation: its record read from the cell of the animations
static void sheets_span_job(void *context)
{
    SheetsJob *const job = (SheetsJob *)context;
    const SheetsPlace *const place = sheets_read(job);
    job->answer =
        (place != EMBED_NULL) && (job->args->at < place->made.head.spans) &&
        g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = place->made.spans,
                                                               .offset = job->args->at * EMBED_SIZEOF(R2dSheetSpan),
                                                               .dst = job->args->span_out,
                                                               .bytes = EMBED_SIZEOF(R2dSheetSpan)});
}

// the job of a frame: its record read from the cell of the frames
static void sheets_frame_job(void *context)
{
    SheetsJob *const job = (SheetsJob *)context;
    const SheetsPlace *const place = sheets_read(job);
    job->answer =
        (place != EMBED_NULL) && (job->args->at < place->made.head.frames) &&
        g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = place->made.frames,
                                                               .offset = job->args->at * EMBED_SIZEOF(R2dSheetFrame),
                                                               .dst = job->args->frame_out,
                                                               .bytes = EMBED_SIZEOF(R2dSheetFrame)});
}

// the job of a row: its pixels read from the cell of its page, inside the page
static void sheets_row_job(void *context)
{
    SheetsJob *const job = (SheetsJob *)context;
    const CliServersSheetsCfg *const args = job->args;
    const SheetsPlace *const place = sheets_read(job);
    const R2dSheetHead *const head = (place != EMBED_NULL) ? &place->made.head : EMBED_NULL;
    const unsigned int page = args->page;
    if ((head == EMBED_NULL) || (page >= head->pages) || (place->made.pages[page] == EMBED_NULL) ||
        (args->y >= head->page_height[page]) || (args->x > head->page_width[page]) ||
        (args->width > head->page_width[page] - args->x))
    {
        job->answer = 0;
        return;
    }
    job->answer = g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = place->made.pages[page],
        .offset = (((embed_word)args->y * head->page_width[page]) + args->x) * EMBED_SIZEOF(embed_u32),
        .dst = args->row_out,
        .bytes = (embed_word)args->width * EMBED_SIZEOF(embed_u32)});
}

// the job of the bones of a frame: the run of its bones read from the cell of the bones
static void sheets_bones_job(void *context)
{
    SheetsJob *const job = (SheetsJob *)context;
    const SheetsPlace *const place = sheets_read(job);
    const embed_word bytes =
        (place != EMBED_NULL) ? (embed_word)place->made.head.bones * EMBED_SIZEOF(Reddo2dBakeBone) : 0u;
    job->answer =
        (place != EMBED_NULL) && (place->made.bones != EMBED_NULL) && (job->args->at < place->made.head.frames) &&
        g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = place->made.bones, .offset = job->args->at * bytes, .dst = job->args->bones_out, .bytes = bytes});
}

// The job of the outlines of a frame: the records of the frame, then their vertices, read from the cell of the
// outlines. A caller with less room than the vertices of a frame reads none
static void sheets_outlines_job(void *context)
{
    SheetsJob *const job = (SheetsJob *)context;
    const SheetsPlace *const place = sheets_read(job);
    const CliServersSheetsCfg *const args = job->args;
    const R2dSheetHead *const head = (place != EMBED_NULL) ? &place->made.head : EMBED_NULL;
    const embed_word records =
        (head != EMBED_NULL) ? (embed_word)head->outlines * EMBED_SIZEOF(Reddo2dBakeOutline) : 0u;
    const embed_word places = (head != EMBED_NULL) ? (embed_word)head->outline_room * 2u * EMBED_SIZEOF(float) : 0u;
    const int found = (place != EMBED_NULL) && (place->made.outlines != EMBED_NULL) && (args->at < head->frames) &&
                      (head->outlines <= args->count) && (head->outline_room <= args->room);
    const embed_word offset = (embed_word)args->at * (records + places);
    job->answer =
        found &&
        g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = place->made.outlines, .offset = offset, .dst = args->outlines_out, .bytes = records}) &&
        g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = place->made.outlines, .offset = offset + records, .dst = args->places_out, .bytes = places});
}

// The job of an image: the first record of its name with a size, read from the cell of the images. The name finds the
// image in the last sheet of the file, whatever its puts are
static void sheets_image_job(void *context)
{
    SheetsJob *const job = (SheetsJob *)context;
    const SheetsPlace *const place = sheets_found(job->key);
    const unsigned int count =
        ((place != EMBED_NULL) && (place->made.images != EMBED_NULL)) ? place->made.head.images : 0u;
    Reddo2dBakeImage *const image = job->args->image_out;
    for (unsigned int at = 0u; (job->answer == 0) && (at < count); at += 1u)
    {
        job->answer = g_platform_guard->movable_buf_read(
                          &(CarcerMovableCfg){.cell = place->made.images,
                                              .offset = (embed_word)at * EMBED_SIZEOF(Reddo2dBakeImage),
                                              .dst = image,
                                              .bytes = EMBED_SIZEOF(Reddo2dBakeImage)}) &&
                      (image->width != 0u) && (image->height != 0u) &&
                      EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = image->name, .other = job->args->name,
                                 .cap = REDDO2D_CHAIN_BYTES);
    }
}

// the job of the images: each record of the cell of the images, where the caller has the room
static void sheets_images_job(void *context)
{
    SheetsJob *const job = (SheetsJob *)context;
    const SheetsPlace *const place = sheets_found(job->key);
    const unsigned int count =
        ((place != EMBED_NULL) && (place->made.images != EMBED_NULL)) ? place->made.head.images : 0u;
    job->answer = (count != 0u) && (count <= job->args->count) &&
                  g_platform_guard->movable_buf_read(
                      &(CarcerMovableCfg){.cell = place->made.images,
                                          .offset = 0u,
                                          .dst = job->args->images_out,
                                          .bytes = (embed_word)count * EMBED_SIZEOF(Reddo2dBakeImage)});
}

void r2d_sheets_key(const char *path, char *key_out)
{
    VerbaLinea line = mmgr_line_over(key_out, PATH_MAX_LEN);
    (void)EMBED_CALL(command_line_text_from.append_swap, TextFromCfg, .out = &line, .text = path, .from = '\\',
                     .to = '/');
    const unsigned long long size = mmgr_line_finish(&line);
    if (system_facts()->case_folded)
    {
        EMBED_CALL(text_size_from.lower, TextSizeFromCfg, .text_out = key_out, .size = size);
    }
}

// The job `run` of the store for the file of the path of `args`. Its answer
static int sheets_ran(const CliServersSheetsCfg *args, void (*run)(void *context))
{
    char key[PATH_MAX_LEN];
    r2d_sheets_key(args->path, key);
    SheetsJob job = {.key = key, .args = args};
    job_ring_run(&s_sheets_jobs, run, &job);
    return job.answer;
}

int r2d_sheets_head(const CliServersSheetsCfg *args)
{
    return sheets_ran(args, sheets_head_job);
}

int r2d_sheets_span(const CliServersSheetsCfg *args)
{
    return sheets_ran(args, sheets_span_job);
}

int r2d_sheets_frame(const CliServersSheetsCfg *args)
{
    return sheets_ran(args, sheets_frame_job);
}

int r2d_sheets_row(const CliServersSheetsCfg *args)
{
    return sheets_ran(args, sheets_row_job);
}

int r2d_sheets_bones(const CliServersSheetsCfg *args)
{
    return sheets_ran(args, sheets_bones_job);
}

int r2d_sheets_outlines(const CliServersSheetsCfg *args)
{
    return sheets_ran(args, sheets_outlines_job);
}

int r2d_sheets_image(const CliServersSheetsCfg *args)
{
    return sheets_ran(args, sheets_image_job);
}

int r2d_sheets_images(const CliServersSheetsCfg *args)
{
    return sheets_ran(args, sheets_images_job);
}

// the job of the end: each place given back
static void sheets_end_job(void *context)
{
    (void)context;
    for (unsigned int at = 0u; at < R2D_SHEETS; at += 1u)
    {
        r2d_sheets_released(&s_sheets.places[at].made);
        s_sheets.places[at].used = 0;
    }
}

void r2d_sheets_ended(void)
{
    job_ring_run(&s_sheets_jobs, sheets_end_job, EMBED_NULL);
}
