// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_choose.c: New of a constraint, and the pencils of its properties, as Spine has them. All of them
// belong to setup mode. New takes the selected bones and begins the choose target mode. The next press on a bone, in
// the tree or in the viewport, is the target. A path constraint takes a `slot` or a path. A physics constraint has no
// target, and New puts it at once.
//
// A press in empty space makes a new bone there, and that bone is the target. For an ik, a press on a constrained bone
// makes the target at the tip of that bone, so that the bones stay in place. The new bone goes under the root, and it
// undoes with the constraint as one step.
//
// The pencil of the target takes a press in the same way. The pencil of the bones of a transform or of a path takes
// each press. A bone goes to the end of the list, or out of it. Space and Escape end the mode. The pencils of an ik
// take one bone each, and the button next to Child takes the child out
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/platform/platform.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "memoria_operor/memoria_operor.h"

// the bytes of a new constraint or of a new bone past its names
#define CHOOSE_ADDS 256u

// The mode, one of R2D_SKELETON_CHOOSE_*, and the kind of the constraint. Then come the chains of the bones that it
// takes, and their count
typedef struct
{
    unsigned int mode;
    unsigned int kind;
    char names[REDDO2D_BONES][REDDO2D_CHAIN_BYTES];
    unsigned int count;
} SkeletonChoose;

static SkeletonChoose s_choose;

// The read of one press. First come its run, the line of the statement that it is on, 0 for none, and its place, with
// `placed` 1 in the viewport. Then come the kind, the constraint, its bones and its target by their places in the
// tables. Last are whether the press makes a bone, and whether the text takes the change
typedef struct
{
    SkeletonEditorRun run;
    unsigned int line;
    int placed;
    float x;
    float y;
    unsigned int kind;
    unsigned int constraint;
    unsigned int bones[REDDO2D_BONES];
    unsigned int count;
    unsigned int target;
    int grows;
    int taken;
} ChooseRead;

unsigned int skeleton_editor_choosing(void)
{
    return (g_skeleton_editor.mode == R2D_SKELETON_EDITOR_SETUP) ? s_choose.mode : R2D_SKELETON_CHOOSE_NONE;
}

unsigned int skeleton_editor_choose_kind(void)
{
    return s_choose.kind;
}

void skeleton_editor_choose_ended(void)
{
    s_choose.mode = R2D_SKELETON_CHOOSE_NONE;
}

unsigned int skeleton_editor_choose_offered(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    if (!skeleton_editor_new_offered() || (editor->slot_picked != REDDO2D_NONE) ||
        (skeleton_editor_bone_lead() == REDDO2D_NONE))
    {
        return 0u;
    }
    unsigned int count = 0u;
    for (unsigned int bone = 0u; bone < editor->head.bones; bone += 1u)
    {
        count += (unsigned int)skeleton_editor_bone_picked(bone);
    }
    // an ik takes two bones at most, and a physics constraint takes one. The bone on show stands for no selection
    return (1u << REDDO2D_CONSTRAINT_TRANSFORM) | (1u << REDDO2D_CONSTRAINT_PATH) |
           ((count <= 2u) ? (1u << REDDO2D_CONSTRAINT_IK) : 0u) |
           ((count <= 1u) ? (1u << REDDO2D_CONSTRAINT_PHYSICS) : 0u);
}

// the place of the bone `name` in `skeleton`, or REDDO2D_NONE
static unsigned int choose_bone_found(const Reddo2dSkeleton *skeleton, const char *name)
{
    const unsigned int code =
        EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = name);
    const int bone = (code != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(code) == REDDO2D_SKELETON_BONE);
    return bone ? REDDO2D_SKELETON_INDEX(code) : REDDO2D_NONE;
}

// The bone whose statement is at the line `line`, or the `slot` of it where `slots` is 1. An attachment gives its
// `slot`. REDDO2D_NONE for none
static unsigned int choose_line_found(const Reddo2dSkeleton *skeleton, unsigned int line, int slots)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; !slots && (at < skeleton->count.bones); at += 1u)
    {
        found = (skeleton->bones[at].line == line) ? at : found;
    }
    for (unsigned int at = 0u; slots && (at < skeleton->count.slots); at += 1u)
    {
        found = (skeleton->slots[at].line == line) ? at : found;
    }
    for (unsigned int at = 0u; slots && (at < skeleton->count.attachments); at += 1u)
    {
        found = (skeleton->attachments[at].line == line) ? skeleton->attachments[at].slot : found;
    }
    return (line != 0u) ? found : REDDO2D_NONE;
}

// the constraint of the properties into the read, with its bones and its target. 1, or 0 where it is not there
static int choose_constraint_read(const Reddo2dSkeleton *skeleton, ChooseRead *read)
{
    const unsigned int at = g_skeleton_editor.constraint_picked;
    if (at >= skeleton->count.constraints)
    {
        return 0;
    }
    const Reddo2dConstraint *const constraint = &skeleton->constraints[at];
    read->constraint = at;
    read->kind = constraint->kind;
    read->count = constraint->links;
    read->target =
        (constraint->kind == REDDO2D_CONSTRAINT_PHYSICS) ? REDDO2D_NONE : REDDO2D_SKELETON_INDEX(constraint->target);
    for (unsigned int link = 0u; (link < constraint->links) && (link < REDDO2D_BONES); link += 1u)
    {
        read->bones[link] = REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link + link]);
    }
    return constraint->links <= REDDO2D_BONES;
}

// the names of the list as the bones of the read. 1, or 0 where one of them is not there
static int choose_names_read(const Reddo2dSkeleton *skeleton, ChooseRead *read)
{
    read->count = s_choose.count;
    int found = 1;
    for (unsigned int at = 0u; at < s_choose.count; at += 1u)
    {
        read->bones[at] = choose_bone_found(skeleton, s_choose.names[at]);
        found = found && (read->bones[at] != REDDO2D_NONE);
    }
    return found;
}

// the bone `bone` put at the end of the list of the names, or taken out of it
static void choose_name_turned(const Reddo2dSkeleton *skeleton, unsigned int bone)
{
    const char *const name = skeleton->bones[bone].name;
    unsigned int at = 0u;
    while ((at < s_choose.count) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_choose.names[at], .other = name,
                                                .cap = REDDO2D_CHAIN_BYTES))
    {
        at += 1u;
    }
    if (at == s_choose.count)
    {
        if (at < REDDO2D_BONES)
        {
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_choose.names[at], .src = name,
                       .cap = REDDO2D_CHAIN_BYTES);
            s_choose.count += 1u;
        }
        return;
    }
    // the names after it keep their order, and move down by one
    EMBED_CALL(memor.move_down, MemoriaCfg, .dst = s_choose.names[at], .src = s_choose.names[at + 1u],
               .bytes = (size_t)(s_choose.count - at - 1u) * REDDO2D_CHAIN_BYTES);
    s_choose.count -= 1u;
}

// The bone or the `slot` of the press put into the read, by the mode. 1 where the constraint can take it
static int choose_pressed(const Reddo2dSkeleton *skeleton, ChooseRead *read)
{
    const int slots = (read->kind == REDDO2D_CONSTRAINT_PATH) &&
                      ((s_choose.mode == R2D_SKELETON_CHOOSE_NEW) || (s_choose.mode == R2D_SKELETON_CHOOSE_TARGET));
    const unsigned int found = choose_line_found(skeleton, read->line, slots);
    if (s_choose.mode == R2D_SKELETON_CHOOSE_CLEARED)
    {
        read->count = 1u;
        return 1;
    }
    if (found == REDDO2D_NONE)
    {
        return 0;
    }
    if ((s_choose.mode == R2D_SKELETON_CHOOSE_NEW) || (s_choose.mode == R2D_SKELETON_CHOOSE_TARGET))
    {
        read->target = found;
        return 1;
    }
    if (s_choose.mode == R2D_SKELETON_CHOOSE_CHILD)
    {
        read->bones[1] = found;
        read->count = 2u;
        return 1;
    }
    if ((read->kind == REDDO2D_CONSTRAINT_TRANSFORM) || (read->kind == REDDO2D_CONSTRAINT_PATH))
    {
        choose_name_turned(skeleton, found);
        return choose_names_read(skeleton, read);
    }
    // a parent of another chain takes the child out
    const int pair = (read->count == 2u) && (skeleton->bones[read->bones[1]].parent == found);
    read->bones[0] = found;
    read->count = pair ? 2u : 1u;
    return 1;
}

// 1 where the press makes a new target: in empty space, or on a constrained bone of an ik. The place of the read then
// is the place of the new bone
static int choose_grown(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose, ChooseRead *read)
{
    const int targets = (s_choose.mode == R2D_SKELETON_CHOOSE_NEW) || (s_choose.mode == R2D_SKELETON_CHOOSE_TARGET);
    if (!targets || (read->kind == REDDO2D_CONSTRAINT_PATH))
    {
        return 0;
    }
    if (read->line == 0u)
    {
        return read->placed;
    }
    const unsigned int bone = choose_line_found(skeleton, read->line, 0);
    int own = 0;
    for (unsigned int at = 0u; at < read->count; at += 1u)
    {
        own |= read->bones[at] == bone;
    }
    if (!own || (read->kind != REDDO2D_CONSTRAINT_IK))
    {
        return 0;
    }
    const Reddo2dPoseBone *const posed = &pose->bones[bone];
    read->x = posed->world_x + (posed->a * posed->local.length);
    read->y = posed->world_y + (posed->c * posed->local.length);
    return 1;
}

// the run of the new target under the root of the first bone
static void choose_bone_put(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose, ChooseRead *read)
{
    unsigned int root = read->bones[0];
    while (skeleton->bones[root].parent != REDDO2D_NONE)
    {
        root = skeleton->bones[root].parent;
    }
    const size_t room = REDDO2D_CHAIN_BYTES + CHOOSE_ADDS;
    // a constrained root has no bone over it that the target can go under
    read->run.cell = (root != read->bones[0]) ? g_platform_guard->temporary_buf_alloc(room, g_skeleton_owner) : NULL;
    if (read->run.cell == NULL)
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(read->run.cell, room);
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    const int made =
        EMBED_CALL(reddo2d_edit_bone.made, Reddo2dEditCfg, .skeleton_read = skeleton, .pose_read = pose, .bone = root,
                   .x = read->x, .y = read->y, .text = read->run.text,
                   // a text under REDDO2D_FILE_BYTES fits an unsigned int
                   .length = (unsigned int)read->run.length, .out = &out, .places_out = places, .lines_out = &line);
    skeleton_editor_run_made(&read->run, places, out.at, made ? line : 0u);
    read->grows = made;
}

// the start of the line `line` from 1 in the text of the run, and its end without the line break into `end_out`
static const char *choose_line_cut(const ChooseRead *read, unsigned int line, const char **end_out)
{
    const char *const stop = read->run.text + read->run.length;
    const char *from = read->run.text;
    for (unsigned int passed = 1u; (from != NULL) && (passed < line); passed += 1u)
    {
        const char *const next =
            EMBED_CALL(memor.chr, MemoriaCfg, .src = from, .val = '\n', .bytes = (size_t)(stop - from));
        from = (next != NULL) ? (next + 1) : NULL;
    }
    const char *const end =
        (from != NULL) ? EMBED_CALL(memor.chr, MemoriaCfg, .src = from, .val = '\n', .bytes = (size_t)(stop - from))
                       : NULL;
    *end_out = (end != NULL) ? end : stop;
    return from;
}

// the run of the statement of the constraint: a new one, or the one of the properties with its new names
static void choose_statement_put(const Reddo2dSkeleton *skeleton, ChooseRead *read)
{
    const int news = s_choose.mode == R2D_SKELETON_CHOOSE_NEW;
    const unsigned int line = news ? 0u : skeleton->constraints[read->constraint].line;
    const char *end = NULL;
    const char *const from = news ? read->run.text : choose_line_cut(read, line, &end);
    if (from == NULL)
    {
        return;
    }
    const size_t held = news ? 0u : (size_t)(end - from);
    // each name stands in quotes at most, after a blank
    const size_t room = held + (((size_t)read->count + 2u) * (REDDO2D_CHAIN_BYTES + 3u)) + CHOOSE_ADDS;
    read->run.cell = g_platform_guard->temporary_buf_alloc(room, g_skeleton_owner);
    if (read->run.cell == NULL)
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(read->run.cell, room);
    unsigned int before = 0u;
    Reddo2dEditCfg edit = {.skeleton_read = skeleton,
                           .kind = read->kind,
                           .constraint = read->constraint,
                           .bones = read->bones,
                           .count = read->count,
                           .target = read->target,
                           .text = from,
                           // a statement is under REDDO2D_FILE_BYTES, and its length fits an unsigned int
                           .length = (unsigned int)held,
                           .out = &out,
                           .lines_out = &before};
    if (!news)
    {
        const int named = reddo2d_edit_constraint.named(&edit);
        mmgr_line_ch(&out, '\n');
        const unsigned int places[2] = {line, line + 1u};
        read->taken = named && (mmgr_line_ok(&out) != EMBED_FALSE);
        skeleton_editor_run_made(&read->run, places, out.at, read->taken ? line : 0u);
        return;
    }
    // a statement after an open last line begins a line of its own
    unsigned long long breaks = 0ULL;
    unsigned long long units = 0ULL;
    skeleton_editor_text_end(read->run.text, read->run.length, &breaks, &units);
    VerbaLinea sized = mmgr_line_over(read->run.cell, room);
    edit.out = &sized;
    read->taken = reddo2d_edit_constraint.made(&edit);
    const int open = (before == 0u) && (units != 0ULL);
    if (open)
    {
        mmgr_line_ch(&out, '\n');
    }
    edit.out = &out;
    read->taken = read->taken && reddo2d_edit_constraint.made(&edit);
    const unsigned int places[2] = {before, before};
    // the count of the lines of a text under REDDO2D_FILE_BYTES fits an unsigned int
    const unsigned int last = (unsigned int)breaks + 1u + (unsigned int)open;
    skeleton_editor_run_made(&read->run, places, out.at, read->taken ? ((before != 0u) ? before : last) : 0u);
}

// the press of the read on `skeleton`: the run of a new target, or the run of the statement of the constraint
static void choose_skeleton_read(const Reddo2dSkeleton *skeleton, void *context)
{
    ChooseRead *const read = (ChooseRead *)context;
    const int news = s_choose.mode == R2D_SKELETON_CHOOSE_NEW;
    read->kind = s_choose.kind;
    read->target = REDDO2D_NONE;
    if (!(news ? choose_names_read(skeleton, read) : choose_constraint_read(skeleton, read)) || (read->count == 0u))
    {
        return;
    }
    Reddo2dPose *const pose = g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_skeleton_owner);
    if (pose == NULL)
    {
        return;
    }
    skeleton_editor_posed(skeleton, pose);
    const int grown = choose_grown(skeleton, pose, read);
    if (grown)
    {
        choose_bone_put(skeleton, pose, read);
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    const int physics = news && (read->kind == REDDO2D_CONSTRAINT_PHYSICS);
    if (!grown && (physics || choose_pressed(skeleton, read)) && (read->count != 0u))
    {
        choose_statement_put(skeleton, read);
    }
}

static void choose_text_read(const EachTextLengthCfg *args)
{
    ChooseRead *const read = (ChooseRead *)args->context;
    read->run.text = args->text;
    read->run.length = args->length;
    (void)skeleton_editor_read(&(SkeletonEditorRead){
        .text = args->text, .length = args->length, .use = choose_skeleton_read, .context = read});
}

// The press of `read` put into the text of the view `key`. The constraint then is the pick of the tree, with the cursor
// on its statement. The answer is the line of its statement, 0 where the text does not change
static unsigned int choose_put(const char *key, ChooseRead *read)
{
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = choose_text_read, .context = read);
    ChooseRead next = {.line = 0u};
    if (read->grows)
    {
        read->run.drag = VIEW_DRAG_BEGUN;
        next.line = skeleton_editor_run_put(key, &read->run);
        if (next.line == 0u)
        {
            return 0u;
        }
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = choose_text_read,
                         .context = &next);
        next.run.drag = VIEW_DRAG_MOVED;
    }
    const unsigned int line = skeleton_editor_run_put(key, read->grows ? &next.run : &read->run);
    if (line == 0u)
    {
        return 0u;
    }
    // the pencil of the bones of a transform or of a path stays on for the next bone
    const unsigned int kind = read->grows ? next.kind : read->kind;
    const int lists = (s_choose.mode == R2D_SKELETON_CHOOSE_BONES) &&
                      ((kind == REDDO2D_CONSTRAINT_TRANSFORM) || (kind == REDDO2D_CONSTRAINT_PATH));
    skeleton_editor_cursor_placed(key, line);
    skeleton_editor_tree_read();
    const SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int row = 0u;
    while ((row < editor->rows) &&
           ((editor->tree[row].line != line) || (editor->tree[row].kind != REDDO2D_TREE_CONSTRAINT)))
    {
        row += 1u;
    }
    // the pick of a row ends the mode
    EMBED_CALL(r2d_skeleton_editor.tree_picked, R2dSkeletonEditorCfg, .at = row);
    s_choose.mode = lists ? R2D_SKELETON_CHOOSE_BONES : R2D_SKELETON_CHOOSE_NONE;
    return line;
}

// the chains of the selected bones as the list, in the order of the table. The bone on show stands for no selection
static void choose_selection_read(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    const unsigned int lead = skeleton_editor_bone_lead();
    const int held = skeleton_editor_picks_held();
    for (unsigned int bone = 0u; bone < skeleton->count.bones; bone += 1u)
    {
        if (held ? skeleton_editor_bone_picked(bone) : (bone == lead))
        {
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_choose.names[s_choose.count],
                       .src = skeleton->bones[bone].name, .cap = REDDO2D_CHAIN_BYTES);
            s_choose.count += 1u;
        }
    }
}

static void choose_selection_text_read(const EachTextLengthCfg *args)
{
    (void)skeleton_editor_read(&(SkeletonEditorRead){
        .text = args->text, .length = args->length, .use = choose_selection_read, .context = NULL});
}

unsigned int r2d_skeleton_choose_begun(const R2dSkeletonEditorCfg *args)
{
    const int again = (s_choose.mode == R2D_SKELETON_CHOOSE_NEW) && (s_choose.kind == args->at);
    s_choose.mode = R2D_SKELETON_CHOOSE_NONE;
    if (again || (args->at > REDDO2D_CONSTRAINT_PHYSICS) ||
        (((skeleton_editor_choose_offered() >> args->at) & 1u) == 0u))
    {
        return 0u;
    }
    s_choose.kind = args->at;
    s_choose.count = 0u;
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = choose_selection_text_read,
                     .context = NULL);
    if (s_choose.count == 0u)
    {
        return 0u;
    }
    s_choose.mode = R2D_SKELETON_CHOOSE_NEW;
    if (args->at != REDDO2D_CONSTRAINT_PHYSICS)
    {
        return 0u;
    }
    ChooseRead read = {.line = 0u};
    const unsigned int line = choose_put(args->key, &read);
    s_choose.mode = R2D_SKELETON_CHOOSE_NONE;
    return line;
}

unsigned int r2d_skeleton_choose_turned(const R2dSkeletonEditorCfg *args)
{
    const unsigned int mode = skeleton_editor_constraint_choice(args->at);
    const int again = s_choose.mode == mode;
    s_choose.mode = R2D_SKELETON_CHOOSE_NONE;
    if (again || (mode == R2D_SKELETON_CHOOSE_NONE) || (g_skeleton_editor.mode != R2D_SKELETON_EDITOR_SETUP))
    {
        return 0u;
    }
    s_choose.count = 0u;
    s_choose.mode = args->on ? R2D_SKELETON_CHOOSE_CLEARED : mode;
    if (!args->on)
    {
        return 0u;
    }
    ChooseRead read = {.line = 0u};
    const unsigned int line = choose_put(args->key, &read);
    s_choose.mode = R2D_SKELETON_CHOOSE_NONE;
    return line;
}

unsigned int r2d_skeleton_choose_put(const R2dSkeletonEditorCfg *args)
{
    if (skeleton_editor_choosing() == R2D_SKELETON_CHOOSE_NONE)
    {
        return 0u;
    }
    // the count of the lines of a text under REDDO2D_FILE_BYTES fits an unsigned int
    ChooseRead read = {.line = (unsigned int)args->line, .placed = args->on, .x = args->x, .y = args->y};
    return choose_put(args->key, &read);
}

void r2d_skeleton_choose_ended(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    skeleton_editor_choose_ended();
}
