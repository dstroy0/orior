// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// work.c: the host of the views over the editor. Each draw and input in the editor rectangle of the frame reaches the
// open table. The input of the map goes with it, and thus nothing under the view moves. The view's own answer closes
// the view, and Escape closes it where the view passes Escape
#include "work.h"
#include "cellularum_laboro/cellularum_laboro.h"

typedef struct
{
    const WorkCfg *work;
    unsigned int answer;
} WorkCtx;

// the hooks' arguments: the call's own, the rectangle the frame's editor
EMBED_INLINE WorkCfg work_positioned(const WorkCtx *args)
{
    WorkCfg positioned = *args->work;
    positioned.rect = args->work->frame->editor;
    positioned.table = (args->work->work != EMBED_NULL) ? args->work->work->open : args->work->work_read->open;
    return positioned;
}

// whether the pixel at x, y is on the frame's editor or its map
EMBED_INLINE int work_over(const WorkCtx *args)
{
    const WorkCfg *const work = args->work;
    return EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = work->frame->editor, .x = work->x,
                      .y = work->y) ||
           EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = work->frame->map, .x = work->x,
                      .y = work->y);
}

// a hook's `answer` followed: the view closed where it asks it, and whether the view took the input
EMBED_INLINE int work_answered(const WorkCtx *args)
{
    if (args->answer == WORK_CLOSES)
    {
        work_close(args->work);
    }
    return args->answer != WORK_PASSED;
}

void window_work_init(const WorkCfg *args)
{
    args->work->open = EMBED_NULL;
    args->work->scroll = 0u;
}

void work_open(const WorkCfg *args)
{
    // another view open goes; the same view opened again is on what its table opened anew
    if (args->work->open != args->table)
    {
        work_close(args);
    }
    args->work->open = args->table;
    args->work->scroll = 0u;
    if ((args->table != EMBED_NULL) && (args->table->wheel != EMBED_NULL))
    {
        WorkCfg turned = EMBED_CALL(work_positioned, WorkCtx, .work = args);
        turned.rows = 0;
        (void)args->table->wheel(&turned);
    }
}

void work_close(const WorkCfg *args)
{
    const WorkTable *const open = args->work->open;
    args->work->open = EMBED_NULL;
    args->work->scroll = 0u;
    if ((open != EMBED_NULL) && (open->close != EMBED_NULL))
    {
        WorkCfg closing = *args;
        closing.table = open;
        open->close(&closing);
    }
}

int work_is_open(const WorkCfg *args)
{
    return args->work_read->open != EMBED_NULL;
}

void work_draw(const WorkCfg *args)
{
    if ((args->work_read->open == EMBED_NULL) || (args->work_read->open->draw == EMBED_NULL))
    {
        return;
    }
    const WorkCfg positioned = EMBED_CALL(work_positioned, WorkCtx, .work = args);
    args->work_read->open->draw(&positioned);
}

unsigned int work_hit(const WorkCfg *args)
{
    if ((args->work_read->open == EMBED_NULL) || !EMBED_CALL(work_over, WorkCtx, .work = args))
    {
        return WORK_OUTSIDE;
    }
    unsigned int index = WORK_NOTHING;
    WorkCfg positioned = EMBED_CALL(work_positioned, WorkCtx, .work = args);
    positioned.index_out = &index;
    const int found = (args->work_read->open->hit != EMBED_NULL) && args->work_read->open->hit(&positioned);
    return found ? index : WORK_NOTHING;
}

int work_press(const WorkCfg *args)
{
    const WorkTable *const open = args->work->open;
    if (open == EMBED_NULL)
    {
        return 0;
    }
    if ((args->index == WORK_NOTHING) || (args->index == WORK_OUTSIDE) || (open->press == EMBED_NULL))
    {
        return WORK_TAKEN;
    }
    const WorkCfg positioned = EMBED_CALL(work_positioned, WorkCtx, .work = args);
    const unsigned int answer = open->press(&positioned);
    (void)EMBED_CALL(work_answered, WorkCtx, .work = args, .answer = answer);
    // an answer is one of the five of work.h, far inside an int
    return (int)answer;
}

unsigned int work_moved(const WorkCfg *args)
{
    const WorkTable *const open = args->work->open;
    if ((open == EMBED_NULL) || (open->moved == EMBED_NULL))
    {
        return WORK_PASSED;
    }
    const WorkCfg positioned = EMBED_CALL(work_positioned, WorkCtx, .work = args);
    const unsigned int answer = open->moved(&positioned);
    (void)EMBED_CALL(work_answered, WorkCtx, .work = args, .answer = answer);
    return answer;
}

void work_released(const WorkCfg *args)
{
    const WorkTable *const open = args->work->open;
    if ((open != EMBED_NULL) && (open->released != EMBED_NULL))
    {
        const WorkCfg positioned = EMBED_CALL(work_positioned, WorkCtx, .work = args);
        open->released(&positioned);
    }
}

void work_pointed(const WorkCfg *args)
{
    const WorkTable *const open = args->work->open;
    if ((open != EMBED_NULL) && (open->pointed != EMBED_NULL))
    {
        const WorkCfg positioned = EMBED_CALL(work_positioned, WorkCtx, .work = args);
        open->pointed(&positioned);
    }
}

// a press of a button other than the left one, given to the call `press` of the open view. The answer of that call, or
// WORK_PASSED where it is EMBED_NULL or the press is on no part of the view
static unsigned int work_other_press(const WorkCfg *args, unsigned int (*press)(const WorkCfg *args))
{
    if ((press == EMBED_NULL) || (args->index == WORK_NOTHING) || (args->index == WORK_OUTSIDE))
    {
        return WORK_PASSED;
    }
    const WorkCfg positioned = EMBED_CALL(work_positioned, WorkCtx, .work = args);
    const unsigned int answer = press(&positioned);
    (void)EMBED_CALL(work_answered, WorkCtx, .work = args, .answer = answer);
    return answer;
}

unsigned int work_right_press(const WorkCfg *args)
{
    const WorkTable *const open = args->work->open;
    return work_other_press(args, (open != EMBED_NULL) ? open->right_press : EMBED_NULL);
}

unsigned int work_middle_press(const WorkCfg *args)
{
    const WorkTable *const open = args->work->open;
    return work_other_press(args, (open != EMBED_NULL) ? open->middle_press : EMBED_NULL);
}

int work_wheel(const WorkCfg *args)
{
    const WorkTable *const open = args->work->open;
    if ((open == EMBED_NULL) || !EMBED_CALL(work_over, WorkCtx, .work = args))
    {
        return 0;
    }
    if (open->wheel == EMBED_NULL)
    {
        return 1;
    }
    const WorkCfg positioned = EMBED_CALL(work_positioned, WorkCtx, .work = args);
    return EMBED_CALL(work_answered, WorkCtx, .work = args, .answer = open->wheel(&positioned));
}

int work_key(const WorkCfg *args)
{
    const WorkTable *const open = args->work->open;
    if (open == EMBED_NULL)
    {
        return 0;
    }
    // the view sees the key first, and Escape closes the view only where the view passes it
    const WorkCfg positioned = EMBED_CALL(work_positioned, WorkCtx, .work = args);
    const unsigned int answer = (open->key != EMBED_NULL) ? open->key(&positioned) : WORK_PASSED;
    if (EMBED_CALL(work_answered, WorkCtx, .work = args, .answer = answer))
    {
        // an answer is one of the five of work.h, far inside an int
        return (int)answer;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Escape", .cap = 16ULL}))
    {
        work_close(args);
        return (int)WORK_TAKEN;
    }
    return 0;
}

int work_text(const WorkCfg *args)
{
    const WorkTable *const open = args->work->open;
    if (open == EMBED_NULL)
    {
        return 0;
    }
    if (open->text == EMBED_NULL)
    {
        return (int)WORK_TAKEN;
    }
    const WorkCfg positioned = EMBED_CALL(work_positioned, WorkCtx, .work = args);
    const unsigned int answer = open->text(&positioned);
    (void)EMBED_CALL(work_answered, WorkCtx, .work = args, .answer = answer);
    // an answer is one of the five of work.h, far inside an int
    return (int)answer;
}

int work_menu(const WorkCfg *args)
{
    const WorkTable *const open = args->work_read->open;
    if ((open == EMBED_NULL) || (open->menu == EMBED_NULL))
    {
        return 0;
    }
    const WorkCfg positioned = EMBED_CALL(work_positioned, WorkCtx, .work = args);
    return open->menu(&positioned);
}
