// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_problems.c: the floating Problems pane of the skeleton view (skeletonview_panes.c), as the Problems view
// of Spine 4.3. A row has the icon of its record, its name and a sentence. A press on a row selects the record. A
// problem with a fix has a Fix button at its right, and the button in the title fixes each of them.
//
// While there is a problem, the viewport has a warning at its top right, and a press on it opens the pane
#include "skeletonview_internal.h"

// the width of the pane at the scale 1, and the bytes of the text of a row
#define PROBLEMS_WIDTH 620
#define PROBLEMS_BYTES 320u
#define PROBLEMS_FIX "hammer"

// the sentence of each kind of problem. That of a weight goes on with the name of its bone
static const char *const s_problem_words[REDDO2D_PROBLEM_KINDS] = {
    [REDDO2D_PROBLEM_TARGET_SKIN] = "A skin has its target bone, and does not have the constraint.",
    [REDDO2D_PROBLEM_BONES_SKIN] = "Skins have each of its bones, and none of them has the constraint.",
    [REDDO2D_PROBLEM_IK_INHERIT] = "IK bones cannot have transform inheritance disabled.",
    [REDDO2D_PROBLEM_CHAIN_SCALE] = "Its bones have different parents, and the first is not the parent of the others.",
    [REDDO2D_PROBLEM_PHYSICS_IDLE] = "Each of X, Y, Rotation, Scale X and Shear X is 0.",
    [REDDO2D_PROBLEM_PHYSICS_LENGTH] = "Rotation, Scale X or Shear X is over 0, and the bone has no length.",
    [REDDO2D_PROBLEM_PHYSICS_RANGE] = "A spring left the range of its numbers.",
    [REDDO2D_PROBLEM_WEIGHT_SKIN] = "Its skin does not have the bone of its weights: ",
    [REDDO2D_PROBLEM_WEIGHT_BONE] = "It is in no skin, and has weights for a skin bone: ",
    [REDDO2D_PROBLEM_INFLUENCES] = "A vertex has more bones than Influence limit.",
    [REDDO2D_PROBLEM_IMAGE] = "The image is not in the folder of Images.",
    [REDDO2D_PROBLEM_SOUND] = "The sound is not in the folder of Audio.",
    [REDDO2D_PROBLEM_IMAGES_LIMITED] = "Limit scanning leaves files of the folder out.",
    [REDDO2D_PROBLEM_AUDIO_LIMITED] = "Limit scanning leaves files of the folder out.",
    [REDDO2D_PROBLEM_PSD] = "The PSD file is not at its path."};

void skeletonview_problems_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonProblemsShown *const problems = &args->shown->problems;
    Rect *const parts = args->laid_out->panes[R2D_SKELETON_PANE_PROBLEMS];
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int high = bar - (2 * gap);
    // the rows are a few, far inside an int. An empty list has a row for its sentence
    const int rows = (problems->rows != 0u) ? (int)problems->rows : 1;
    const Rect inner = EMBED_CALL(
        skeletonview_pane_framed, SkeletonviewCtx, .work = work, .shown = args->shown, .laid_out = args->laid_out,
        .at = R2D_SKELETON_PANE_PROBLEMS,
        .rect = {0, 0, EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = PROBLEMS_WIDTH),
                 rows * high});
    if (problems->fixes)
    {
        // the button of the title stands next to its close mark
        parts[1].width -= high + gap;
        parts[R2D_SKELETONVIEW_PROBLEMS_MEND] = (Rect){parts[2].x - high - gap, parts[2].y, high, high};
    }
    for (unsigned int at = 0u; at < problems->rows; at += 1u)
    {
        const int fixes = problems->row[at]->problem.fixes != 0u;
        const Rect row = {inner.x, inner.y + ((int)at * high), inner.width - high - gap, high};
        parts[R2D_SKELETONVIEW_PROBLEMS_ROW + at] = row;
        parts[R2D_SKELETONVIEW_PROBLEMS_FIX + at] =
            (Rect){row.x + row.width + gap, row.y, fixes ? high : 0, fixes ? high : 0};
    }
}

unsigned int skeletonview_problems_press(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    const unsigned int part = args->at;
    if (part == R2D_SKELETONVIEW_PROBLEMS_MEND)
    {
        return EMBED_CALL(r2d_skeleton_problems.mended, R2dSkeletonEditorCfg, .key = shown->key) ? WORK_EDITED
                                                                                                 : WORK_TAKEN;
    }
    const int fixes = part >= R2D_SKELETONVIEW_PROBLEMS_FIX;
    const unsigned int at = part - (fixes ? R2D_SKELETONVIEW_PROBLEMS_FIX : R2D_SKELETONVIEW_PROBLEMS_ROW);
    if (at >= shown->problems.rows)
    {
        return WORK_TAKEN;
    }
    const unsigned int place = shown->problems.place[at];
    if (fixes)
    {
        return EMBED_CALL(r2d_skeleton_problems.fixed, R2dSkeletonEditorCfg, .key = shown->key, .at = place)
                   ? WORK_EDITED
                   : WORK_TAKEN;
    }
    const unsigned int line = shown->problems.row[at]->line;
    const unsigned int row = EMBED_CALL(r2d_skeleton_problems.found, R2dSkeletonEditorCfg, .at = place);
    if (row == REDDO2D_NONE)
    {
        return WORK_TAKEN;
    }
    EMBED_CALL(r2d_skeleton_editor.tree_picked, R2dSkeletonEditorCfg, .at = row);
    if (line != 0u)
    {
        EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = shown->key, .line = line);
        EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = shown->key, .line = line);
    }
    R2dSkeletonEditorShown after;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = args->work, .shown_out = &after, .laid_out = &laid);
    EMBED_CALL(skeletonview_row_followed, SkeletonviewCtx, .work = args->work, .shown = &after, .laid = &laid);
    return WORK_CURSOR;
}

int skeletonview_problems_wheel(const SkeletonviewCtx *args)
{
    EMBED_CALL(r2d_skeleton_problems.scrolled, R2dSkeletonEditorCfg, .rows = args->work->rows);
    return 1;
}

// the row `row` in `rect`: the icon of its record, its name and its sentence
static void problems_row_draw(const SkeletonviewCtx *args, const R2dSkeletonProblemRow *row)
{
    const WorkCfg *const work = args->work;
    char text[PROBLEMS_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, row->name);
    mmgr_line_put(&line, " - ");
    mmgr_line_put(&line, s_problem_words[row->problem.kind % REDDO2D_PROBLEM_KINDS]);
    mmgr_line_put(&line, row->bone);
    (void)mmgr_line_finish(&line);
    const int x = EMBED_CALL(skeletonview_record_icon_draw, SkeletonviewCtx, .work = work, .rect = args->rect,
                             .x = args->rect.x, .at = row->constraint);
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = args->rect, .x = x, .text = text,
               .length = line.at, .color = work->palette->text);
}

void skeletonview_problems_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonProblemsShown *const problems = &args->shown->problems;
    const Rect *const parts = args->laid->panes[R2D_SKELETON_PANE_PROBLEMS];
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int high = bar - (2 * gap);
    if (problems->rows == 0u)
    {
        static const char s_none[] = "No problems found.";
        const Rect row = {parts[1].x, parts[1].y + parts[1].height + gap, parts[0].width - (2 * gap), high};
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = row, .x = row.x, .text = s_none,
                   .length = EMBED_SIZEOF(s_none) - 1u, .color = work->palette->text_2);
        return;
    }
    // the count of the problems, after the word of the title
    char text[24];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_ch(&line, '(');
    mmgr_line_decimal(&line, problems->count, 1u);
    mmgr_line_ch(&line, ')');
    (void)mmgr_line_finish(&line);
    // the width of a word has a pad at each side
    const int title = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = "Problems");
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = parts[1], .x = parts[1].x + title,
               .text = text, .length = line.at, .color = work->palette->text);
    if (problems->fixes)
    {
        EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work,
                   .rect = parts[R2D_SKELETONVIEW_PROBLEMS_MEND], .text = PROBLEMS_FIX, .lit = 0ULL);
    }
    for (unsigned int at = 0u; at < problems->rows; at += 1u)
    {
        problems_row_draw(&(SkeletonviewCtx){.work = work, .rect = parts[R2D_SKELETONVIEW_PROBLEMS_ROW + at]},
                          problems->row[at]);
        EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work,
                   .rect = parts[R2D_SKELETONVIEW_PROBLEMS_FIX + at], .text = PROBLEMS_FIX, .lit = 0ULL);
    }
}
