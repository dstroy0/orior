// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_constraint.c: the properties of a constraint in the Inspector, under its name, as Spine lays them out.
// The editor gives the rows (skeleton_editor.c). A name selects its bone or its `slot`, and a check turns on
// or off. A number opens its field, and a choice has a word for each of its modes. A row with a timeline has its key
// button at the right end, and Global stands before it.
//
// A row that stands beside the one before it shares its line. The wheel moves the lines where the Inspector has no room
// for each of them
#include "skeletonview_internal.h"

// the property of a row comes first among its parts, and its label, which takes no press, comes last
#define CONSTRAINT_MAIN 0u
#define CONSTRAINT_LABEL 7u
_Static_assert(((R2D_SKELETONVIEW_CONSTRAINT_CHOICE + R2D_SKELETON_CONSTRAINT_CHOICES) == CONSTRAINT_LABEL) &&
                   ((CONSTRAINT_LABEL + 1u) == R2D_SKELETONVIEW_CONSTRAINT_PARTS),
               "skeletonview_constraint.c: the words of a choice stand between Global and the label");
// the lines that stay free of the rows: the name of the constraint, and one line of words under them
#define CONSTRAINT_FREE 2

static const char s_constraint_global[] = "Global";
// the first line on show, as the wheel moved it
static int s_constraint_top;

// 1 where the row `row` has its label before its property
static int constraint_labelled(const R2dSkeletonConstraintRow *row)
{
    return (row->type == R2D_SKELETON_CONSTRAINT_NAME) || (row->type == R2D_SKELETON_CONSTRAINT_NUMBER) ||
           (row->type == R2D_SKELETON_CONSTRAINT_KEY) || (row->type == R2D_SKELETON_CONSTRAINT_MAP);
}

// the count of the lines of the rows of `shown`
static int constraint_lines(const R2dSkeletonEditorShown *shown)
{
    int lines = 0;
    for (unsigned int at = 0u; at < shown->constraint.rows; at += 1u)
    {
        lines += (shown->constraint.row[at].beside == 0) ? 1 : 0;
    }
    return lines;
}

int skeletonview_constraint_height(const SkeletonviewCtx *args)
{
    const int bar =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = R2D_SKELETONVIEW_BAR);
    const int lines = constraint_lines(args->shown);
    const int room = (args->laid->inspector.height / bar) - CONSTRAINT_FREE;
    const int shows = (lines < room) ? lines : room;
    return (shows > 0) ? (shows * bar) : 0;
}

// The width of the widest label at the left of a line. The lines of the grid of a transform, for a `mapped` of 1, have
// a column of their own. Their short labels leave more room to their numbers
static int constraint_column(const SkeletonviewCtx *args, int mapped)
{
    int most = 0;
    for (unsigned int at = 0u; at < args->shown->constraint.rows; at += 1u)
    {
        const R2dSkeletonConstraintRow *const row = &args->shown->constraint.row[at];
        const int alike = (row->type == R2D_SKELETON_CONSTRAINT_MAP) == mapped;
        const int first = alike && (row->beside == 0) && constraint_labelled(row);
        const int own =
            first ? EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = args->work, .text = row->label) : 0;
        most = (own > most) ? own : most;
    }
    return most;
}

// The words of the row `args->at` laid from the place `args->start` on its line, `args->rect`. A choice has a word for
// each mode after its label, and each other row has its label as its word. The answer is the place past them
static int constraint_words_laid(const SkeletonviewCtx *args)
{
    const R2dSkeletonConstraintRow *const row = &args->shown->constraint.row[args->at];
    Rect *const parts = &args->laid_out->constraint[args->at * R2D_SKELETONVIEW_CONSTRAINT_PARTS];
    const int gap =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = R2D_SKELETONVIEW_GAP);
    const int chooses = row->type == R2D_SKELETON_CONSTRAINT_WORDS;
    const unsigned int count = chooses ? R2D_SKELETON_CONSTRAINT_CHOICES : 1u;
    int across = args->start;
    if (chooses && (row->label[0] != '\0'))
    {
        const int width = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = args->work, .text = row->label);
        parts[CONSTRAINT_LABEL] = (Rect){across, args->rect.y, width, args->rect.height};
        across += width + gap;
    }
    for (unsigned int word = 0u; word < count; word += 1u)
    {
        const char *const text = chooses ? row->words[word] : row->label;
        if (text != EMBED_NULL)
        {
            const int width = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = args->work, .text = text);
            parts[chooses ? (R2D_SKELETONVIEW_CONSTRAINT_CHOICE + word) : CONSTRAINT_MAIN] =
                (Rect){across, args->rect.y, width, args->rect.height};
            across += width + gap;
        }
    }
    return across;
}

// The label and the property of the row `args->at` laid from the place `args->start` on its line, `args->rect`, with
// its buttons at the right end. A number shares its line with the number beside it. The answer is the place past them
static int constraint_property_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonConstraintShown *const shown = &args->shown->constraint;
    const R2dSkeletonConstraintRow *const row = &shown->row[args->at];
    Rect *const parts = &args->laid_out->constraint[args->at * R2D_SKELETONVIEW_CONSTRAINT_PARTS];
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const Rect line = args->rect;
    const int label = (row->beside == 0)
                          ? (constraint_column(args, row->type == R2D_SKELETON_CONSTRAINT_MAP) + gap)
                          : EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = row->label);
    parts[CONSTRAINT_LABEL] = (Rect){args->start, line.y, label, line.height};
    if (row->type == R2D_SKELETON_CONSTRAINT_MAP)
    {
        EMBED_CALL(skeletonview_grid_laid, SkeletonviewCtx, .work = work, .laid_out = args->laid_out, .at = args->at,
                   .start = args->start + label, .rect = line);
        return line.x + line.width;
    }
    int right = line.x + line.width;
    if ((row->state != R2D_SKELETON_EDITOR_KEY_OFF) || (row->edits != 0u))
    {
        parts[R2D_SKELETONVIEW_CONSTRAINT_KEYING] = (Rect){right - line.height, line.y, line.height, line.height};
        right -= line.height + gap;
    }
    if (row->global != 0u)
    {
        const int width =
            EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_constraint_global);
        parts[R2D_SKELETONVIEW_CONSTRAINT_GLOBAL] = (Rect){right - width, line.y, width, line.height};
        right -= width + gap;
    }
    if (row->edits == 2u)
    {
        parts[R2D_SKELETONVIEW_CONSTRAINT_CLEAR] = (Rect){right - line.height, line.y, line.height, line.height};
        right -= line.height + gap;
    }
    const int left = args->start + label;
    int width = right - left;
    if (row->type == R2D_SKELETON_CONSTRAINT_NAME)
    {
        const int own = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = row->text);
        // a constraint with no such bone has an empty name, and no press
        width = (row->text[0] == '\0') ? 0 : ((own < width) ? own : width);
    }
    const unsigned int after = args->at + 1u;
    if ((row->type == R2D_SKELETON_CONSTRAINT_NUMBER) && (after < shown->rows) && (shown->row[after].beside != 0))
    {
        const int next =
            EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = shown->row[after].label);
        width = (width - next - gap) / 2;
    }
    if (row->type == R2D_SKELETON_CONSTRAINT_KEY)
    {
        // the label of Reset is its button
        const int own = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = row->label);
        parts[CONSTRAINT_MAIN] = (Rect){args->start, line.y, own, line.height};
        return left;
    }
    parts[CONSTRAINT_MAIN] = (width > 0) ? (Rect){left, line.y, width, line.height} : (Rect){0, 0, 0, 0};
    return left + ((width > 0) ? (width + gap) : 0);
}

void skeletonview_constraint_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    for (unsigned int at = 0u; at < (R2D_SKELETON_CONSTRAINT_ROWS * R2D_SKELETONVIEW_CONSTRAINT_PARTS); at += 1u)
    {
        laid->constraint[at] = (Rect){0, 0, 0, 0};
    }
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int shows =
        skeletonview_constraint_height(&(SkeletonviewCtx){.work = work, .shown = args->shown, .laid = laid}) / bar;
    // the last line stays at the foot of the rows
    const int most = constraint_lines(args->shown) - shows;
    s_constraint_top = (s_constraint_top > most) ? most : s_constraint_top;
    int line = -1 - s_constraint_top;
    int across = 0;
    for (unsigned int at = 0u; at < args->shown->constraint.rows; at += 1u)
    {
        const R2dSkeletonConstraintRow *const row = &args->shown->constraint.row[at];
        line += (row->beside == 0) ? 1 : 0;
        if ((line < 0) || (line >= shows))
        {
            continue;
        }
        const Rect rect = {laid->inspector.x + pad, laid->inspector.y + bar + (line * bar) + gap,
                           laid->inspector.width - (2 * pad), bar - (2 * gap)};
        const SkeletonviewCtx own = {.work = work,
                                     .shown = args->shown,
                                     .laid_out = laid,
                                     .at = at,
                                     .start = (row->beside == 0) ? rect.x : across,
                                     .rect = rect};
        across = constraint_labelled(row) ? constraint_property_laid(&own) : constraint_words_laid(&own);
    }
}

int skeletonview_constraint_hit(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    for (unsigned int at = 0u; at < (R2D_SKELETON_CONSTRAINT_ROWS * R2D_SKELETONVIEW_CONSTRAINT_PARTS); at += 1u)
    {
        if (((at % R2D_SKELETONVIEW_CONSTRAINT_PARTS) != CONSTRAINT_LABEL) &&
            EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->laid->constraint[at], .x = work->x,
                       .y = work->y))
        {
            *work->index_out = R2D_SKELETONVIEW_CONSTRAINT + at;
            return 1;
        }
    }
    return 0;
}

unsigned int skeletonview_constraint_press(const SkeletonviewCtx *args)
{
    const unsigned int index = args->work->index;
    const R2dSkeletonConstraintShown *const shown = &args->shown->constraint;
    const unsigned int place = index - R2D_SKELETONVIEW_CONSTRAINT;
    if ((index < R2D_SKELETONVIEW_CONSTRAINT) || (place >= (shown->rows * R2D_SKELETONVIEW_CONSTRAINT_PARTS)))
    {
        return WORK_PASSED;
    }
    const unsigned int at = place / R2D_SKELETONVIEW_CONSTRAINT_PARTS;
    const unsigned int part = place % R2D_SKELETONVIEW_CONSTRAINT_PARTS;
    if (shown->row[at].type == R2D_SKELETON_CONSTRAINT_MAP)
    {
        const SkeletonviewCtx own = {.work = args->work, .shown = args->shown, .at = at};
        return skeletonview_grid_press(&own, part);
    }
    if ((shown->row[at].edits != 0u) &&
        ((part == R2D_SKELETONVIEW_CONSTRAINT_PENCIL) || (part == R2D_SKELETONVIEW_CONSTRAINT_CLEAR)))
    {
        return (EMBED_CALL(r2d_skeleton_choose.turned, R2dSkeletonEditorCfg, .key = args->shown->key, .at = at,
                           .on = part == R2D_SKELETONVIEW_CONSTRAINT_CLEAR) != 0u)
                   ? WORK_EDITED
                   : WORK_TAKEN;
    }
    if (part == R2D_SKELETONVIEW_CONSTRAINT_KEYING)
    {
        return EMBED_CALL(r2d_skeleton_constraint.keyed, R2dSkeletonEditorCfg, .at = at) ? WORK_EDITED : WORK_TAKEN;
    }
    if (part == R2D_SKELETONVIEW_CONSTRAINT_GLOBAL)
    {
        return EMBED_CALL(r2d_skeleton_constraint.globaled, R2dSkeletonEditorCfg, .at = at) ? WORK_EDITED : WORK_TAKEN;
    }
    const unsigned int type = shown->row[at].type;
    if (type == R2D_SKELETON_CONSTRAINT_NUMBER)
    {
        EMBED_CALL(r2d_skeleton_field.opened, R2dSkeletonEditorCfg, .at = R2D_SKELETON_FIELD_CONSTRAINT + at);
        return WORK_TAKEN;
    }
    if (type == R2D_SKELETON_CONSTRAINT_NAME)
    {
        const unsigned long long line = EMBED_CALL(r2d_skeleton_constraint.named, R2dSkeletonEditorCfg, .at = at);
        if (line == 0ULL)
        {
            return WORK_TAKEN;
        }
        EMBED_CALL(skeletonview_line_picked, SkeletonviewCtx, .shown = args->shown, .line = line);
        EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = args->shown->key, .line = line);
        return WORK_CURSOR;
    }
    const unsigned int word =
        (part >= R2D_SKELETONVIEW_CONSTRAINT_CHOICE) ? (part - R2D_SKELETONVIEW_CONSTRAINT_CHOICE) : 0u;
    return EMBED_CALL(r2d_skeleton_constraint.pressed, R2dSkeletonEditorCfg, .at = at, .to = word) ? WORK_EDITED
                                                                                                   : WORK_TAKEN;
}

int skeletonview_constraint_wheel(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    if ((args->shown->constraint.rows == 0u) || !EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                                                            .rect = args->laid->inspector, .x = work->x, .y = work->y))
    {
        return 0;
    }
    const int top = s_constraint_top + work->rows;
    // the next layout holds the top at the last line
    s_constraint_top = (top > 0) ? top : 0;
    return 1;
}

// the word `args->text` in `args->rect`, lit where it is on. A row that takes no change has it in the third text color
static void constraint_word_draw(const SkeletonviewCtx *args)
{
    if (args->shown->constraint.row[args->at].locked)
    {
        skeletonview_word_locked_draw(args);
        return;
    }
    skeletonview_word_draw(args);
}

// The property of the number `args->at` in `args->rect`: its box, with the text of the field while it is open. A number
// that takes no change has no box
static void constraint_number_draw(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    const R2dSkeletonConstraintRow *const row = &shown->constraint.row[args->at];
    if (row->locked)
    {
        EMBED_CALL(skeletonview_word_locked_draw, SkeletonviewCtx, .work = args->work, .rect = args->rect,
                   .text = row->text);
        return;
    }
    const int open = shown->field_open && (shown->field == (R2D_SKELETON_FIELD_CONSTRAINT + args->at));
    const char *const text = open ? shown->field_text : row->text;
    const unsigned long long length =
        open ? (unsigned long long)shown->field_length
             : EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = R2D_SKELETON_FIELD_LONG);
    // an open field is 1 or 0
    EMBED_CALL(skeletonview_box_draw, SkeletonviewCtx, .work = args->work, .shown = shown, .rect = args->rect,
               .text = text, .length = length, .lit = (unsigned long long)open);
}

void skeletonview_constraint_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const SkeletonviewLaid *const laid = args->laid;
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    for (unsigned int at = 0u; at < args->shown->constraint.rows; at += 1u)
    {
        const R2dSkeletonConstraintRow *const row = &args->shown->constraint.row[at];
        const Rect *const parts = &laid->constraint[at * R2D_SKELETONVIEW_CONSTRAINT_PARTS];
        const Rect label = parts[CONSTRAINT_LABEL];
        const int chooses = row->type == R2D_SKELETON_CONSTRAINT_WORDS;
        const Rect first =
            constraint_labelled(row) ? label : parts[chooses ? R2D_SKELETONVIEW_CONSTRAINT_CHOICE : CONSTRAINT_MAIN];
        if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = first))
        {
            continue;
        }
        if (row->beside == 0)
        {
            EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
                       .rect = (Rect){laid->inspector.x, first.y - gap, laid->inspector.width, 1},
                       .color = palette->line);
        }
        for (unsigned int word = 0u; chooses && (word < R2D_SKELETON_CONSTRAINT_CHOICES); word += 1u)
        {
            if (row->words[word] != EMBED_NULL)
            {
                // the word of the mode on show is lit
                EMBED_CALL(constraint_word_draw, SkeletonviewCtx, .work = work, .shown = args->shown, .at = at,
                           .rect = parts[R2D_SKELETONVIEW_CONSTRAINT_CHOICE + word], .text = row->words[word],
                           .lit = (unsigned long long)(row->lit == word));
            }
        }
        if (chooses)
        {
            // a choice with no label has an empty place for it, and nothing draws there
            EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = label, .text = row->label);
            continue;
        }
        if (!constraint_labelled(row))
        {
            EMBED_CALL(constraint_word_draw, SkeletonviewCtx, .work = work, .shown = args->shown, .at = at,
                       .rect = parts[CONSTRAINT_MAIN], .text = row->label, .lit = row->lit);
            continue;
        }
        if (row->type == R2D_SKELETON_CONSTRAINT_MAP)
        {
            EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = label, .text = row->label);
            EMBED_CALL(skeletonview_grid_draw, SkeletonviewCtx, .work = work, .shown = args->shown, .laid = laid,
                       .at = at);
            continue;
        }
        const int numbers = row->type == R2D_SKELETON_CONSTRAINT_NUMBER;
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = label, .text = row->label,
                   .lit = numbers ? (unsigned long long)row->lit : 0ULL);
        if (numbers)
        {
            EMBED_CALL(constraint_number_draw, SkeletonviewCtx, .work = work, .shown = args->shown, .at = at,
                       .rect = parts[CONSTRAINT_MAIN]);
        }
        else if ((parts[CONSTRAINT_MAIN].width > 0) && (row->type != R2D_SKELETON_CONSTRAINT_KEY))
        {
            const Rect name = parts[CONSTRAINT_MAIN];
            const int pad =
                EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
            EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = name, .x = name.x + pad,
                       .text = row->text,
                       .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = row->text, .cap = REDDO2D_CHAIN_BYTES),
                       .color = (row->missing != 0u) ? palette->dot_stopping : palette->text);
        }
        if (row->edits != 0u)
        {
            EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work,
                       .rect = parts[R2D_SKELETONVIEW_CONSTRAINT_PENCIL], .text = "pencil", .lit = row->lit);
            // a name with no button to clear it has an empty place there, and nothing draws in it
            EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work,
                       .rect = parts[R2D_SKELETONVIEW_CONSTRAINT_CLEAR], .text = "close");
        }
        if (row->global != 0u)
        {
            // Global is a value of the setup pose alone
            void (*const word)(const SkeletonviewCtx *) = (args->shown->mode == R2D_SKELETON_EDITOR_SETUP)
                                                              ? skeletonview_word_draw
                                                              : skeletonview_word_locked_draw;
            EMBED_CALL(word, SkeletonviewCtx, .work = work, .rect = parts[R2D_SKELETONVIEW_CONSTRAINT_GLOBAL],
                       .text = s_constraint_global, .lit = (unsigned long long)(row->global == 2u));
        }
        if (row->state != R2D_SKELETON_EDITOR_KEY_OFF)
        {
            EMBED_CALL(skeletonview_key_draw, SkeletonviewCtx, .work = work,
                       .rect = parts[R2D_SKELETONVIEW_CONSTRAINT_KEYING], .at = row->state);
        }
    }
    EMBED_CALL(skeletonview_grid_wires_draw, SkeletonviewCtx, .work = work, .shown = args->shown, .laid = laid);
}
