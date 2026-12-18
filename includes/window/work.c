// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// work.c: the host of the views over the editor. Each draw and input in the editor rectangle of the frame reaches the
// open table. The input of the map goes with it, and thus nothing under the view moves. The view's own answer closes
// the view, and Escape closes it where the view passes Escape
#include "work.h"
#include "cellularum_laboro/cellularum_laboro.h"

typedef struct
{
    const GuiWorkCfg *work;
    unsigned int answer;
} WorkCtx;

// the hooks' arguments: the call's own, the rectangle the frame's editor
EMBED_INLINE GuiWorkCfg work_positioned(const WorkCtx *args)
{
    GuiWorkCfg positioned = *args->work;
    positioned.rect = args->work->frame->editor;
    positioned.table = (args->work->work != NULL) ? args->work->work->open : args->work->work_read->open;
    return positioned;
}

// whether the pixel at x, y is on the frame's editor or its map
EMBED_INLINE int work_over(const WorkCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    return EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = work->frame->editor, .x = work->x,
                      .y = work->y) ||
           EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = work->frame->map, .x = work->x,
                      .y = work->y);
}

// a hook's `answer` followed: the view closed where it asks it, and whether the view took the input
EMBED_INLINE int work_answered(const WorkCtx *args)
{
    if (args->answer == GUI_WORK_CLOSES)
    {
        gui_work_close(args->work);
    }
    return args->answer != GUI_WORK_PASSED;
}

void gui_work_init(const GuiWorkCfg *args)
{
    args->work->open = NULL;
    args->work->scroll = 0u;
}

void gui_work_open(const GuiWorkCfg *args)
{
    // another view open goes; the same view opened again is on what its table opened anew
    if (args->work->open != args->table)
    {
        gui_work_close(args);
    }
    args->work->open = args->table;
    args->work->scroll = 0u;
    if ((args->table != NULL) && (args->table->wheel != NULL))
    {
        GuiWorkCfg turned = EMBED_CALL(work_positioned, WorkCtx, .work = args);
        turned.rows = 0;
        (void)args->table->wheel(&turned);
    }
}

void gui_work_close(const GuiWorkCfg *args)
{
    const GuiWorkTable *const open = args->work->open;
    args->work->open = NULL;
    args->work->scroll = 0u;
    if ((open != NULL) && (open->close != NULL))
    {
        GuiWorkCfg closing = *args;
        closing.table = open;
        open->close(&closing);
    }
}

int gui_work_is_open(const GuiWorkCfg *args)
{
    return args->work_read->open != NULL;
}

void gui_work_draw(const GuiWorkCfg *args)
{
    if ((args->work_read->open == NULL) || (args->work_read->open->draw == NULL))
    {
        return;
    }
    const GuiWorkCfg positioned = EMBED_CALL(work_positioned, WorkCtx, .work = args);
    args->work_read->open->draw(&positioned);
}

unsigned int gui_work_hit(const GuiWorkCfg *args)
{
    if ((args->work_read->open == NULL) || !EMBED_CALL(work_over, WorkCtx, .work = args))
    {
        return GUI_WORK_OUTSIDE;
    }
    unsigned int index = GUI_WORK_NOTHING;
    GuiWorkCfg positioned = EMBED_CALL(work_positioned, WorkCtx, .work = args);
    positioned.index_out = &index;
    const int found = (args->work_read->open->hit != NULL) && args->work_read->open->hit(&positioned);
    return found ? index : GUI_WORK_NOTHING;
}

int gui_work_press(const GuiWorkCfg *args)
{
    const GuiWorkTable *const open = args->work->open;
    if (open == NULL)
    {
        return 0;
    }
    if ((args->index == GUI_WORK_NOTHING) || (args->index == GUI_WORK_OUTSIDE) || (open->press == NULL))
    {
        return GUI_WORK_TAKEN;
    }
    const GuiWorkCfg positioned = EMBED_CALL(work_positioned, WorkCtx, .work = args);
    const unsigned int answer = open->press(&positioned);
    (void)EMBED_CALL(work_answered, WorkCtx, .work = args, .answer = answer);
    // an answer is one of the five of work.h, far inside an int
    return (int)answer;
}

unsigned int gui_work_moved(const GuiWorkCfg *args)
{
    const GuiWorkTable *const open = args->work->open;
    if ((open == NULL) || (open->moved == NULL))
    {
        return GUI_WORK_PASSED;
    }
    const GuiWorkCfg positioned = EMBED_CALL(work_positioned, WorkCtx, .work = args);
    const unsigned int answer = open->moved(&positioned);
    (void)EMBED_CALL(work_answered, WorkCtx, .work = args, .answer = answer);
    return answer;
}

void gui_work_released(const GuiWorkCfg *args)
{
    const GuiWorkTable *const open = args->work->open;
    if ((open != NULL) && (open->released != NULL))
    {
        const GuiWorkCfg positioned = EMBED_CALL(work_positioned, WorkCtx, .work = args);
        open->released(&positioned);
    }
}

unsigned int gui_work_right_press(const GuiWorkCfg *args)
{
    const GuiWorkTable *const open = args->work->open;
    if ((open == NULL) || (open->right_press == NULL) || (args->index == GUI_WORK_NOTHING) ||
        (args->index == GUI_WORK_OUTSIDE))
    {
        return GUI_WORK_PASSED;
    }
    const GuiWorkCfg positioned = EMBED_CALL(work_positioned, WorkCtx, .work = args);
    const unsigned int answer = open->right_press(&positioned);
    (void)EMBED_CALL(work_answered, WorkCtx, .work = args, .answer = answer);
    return answer;
}

int gui_work_wheel(const GuiWorkCfg *args)
{
    const GuiWorkTable *const open = args->work->open;
    if ((open == NULL) || !EMBED_CALL(work_over, WorkCtx, .work = args))
    {
        return 0;
    }
    if (open->wheel == NULL)
    {
        return 1;
    }
    const GuiWorkCfg positioned = EMBED_CALL(work_positioned, WorkCtx, .work = args);
    return EMBED_CALL(work_answered, WorkCtx, .work = args, .answer = open->wheel(&positioned));
}

int gui_work_key(const GuiWorkCfg *args)
{
    const GuiWorkTable *const open = args->work->open;
    if (open == NULL)
    {
        return 0;
    }
    // the view sees the key first, and Escape closes the view only where the view passes it
    const GuiWorkCfg positioned = EMBED_CALL(work_positioned, WorkCtx, .work = args);
    const unsigned int answer = (open->key != NULL) ? open->key(&positioned) : GUI_WORK_PASSED;
    if (EMBED_CALL(work_answered, WorkCtx, .work = args, .answer = answer))
    {
        // an answer is one of the five of work.h, far inside an int
        return (int)answer;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Escape", .cap = 16ULL}))
    {
        gui_work_close(args);
        return (int)GUI_WORK_TAKEN;
    }
    return 0;
}

int gui_work_text(const GuiWorkCfg *args)
{
    const GuiWorkTable *const open = args->work->open;
    if (open == NULL)
    {
        return 0;
    }
    if (open->text == NULL)
    {
        return (int)GUI_WORK_TAKEN;
    }
    const GuiWorkCfg positioned = EMBED_CALL(work_positioned, WorkCtx, .work = args);
    const unsigned int answer = open->text(&positioned);
    (void)EMBED_CALL(work_answered, WorkCtx, .work = args, .answer = answer);
    // an answer is one of the five of work.h, far inside an int
    return (int)answer;
}

int gui_work_menu(const GuiWorkCfg *args)
{
    const GuiWorkTable *const open = args->work_read->open;
    if ((open == NULL) || (open->menu == NULL))
    {
        return 0;
    }
    const GuiWorkCfg positioned = EMBED_CALL(work_positioned, WorkCtx, .work = args);
    return open->menu(&positioned);
}
