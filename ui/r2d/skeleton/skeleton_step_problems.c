// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_step_problems.c: the list of the problems of the skeleton (warning.h) and the fixes of the Problems view of
// Spine 4.3. A fix is an edit that the editor has already: Add to Skin, a word of a statement, or Prune. No fix adds a
// record or takes one out, and thus the place of each problem stays while Fix All walks the list
#include "skeleton_step.h"

// the bones of a two-bone `ik`, and the two names of the key of their inherit in the grammar
#define PROBLEM_IK_BONES 2u
#define PROBLEM_INHERIT_KEYS 2u
static const char *const s_problem_inherit[PROBLEM_INHERIT_KEYS] = {"inherit", "transform"};

// A word of a statement that a fix writes: the change with its run, and the place of the constraint. Then comes the
// bone of the constraint whose statement takes it, REDDO2D_NONE for the statement of the constraint
typedef struct
{
    R2dSkeletonChangeWord change;
    unsigned int constraint;
    unsigned int link;
} ProblemWord;

// The attachment that Prune works on: its place, and the read of its vertices. `line` takes the line of the statement
// of a mesh, 0 for another attachment
typedef struct
{
    unsigned int attachment;
    unsigned int line;
    R2dSkeletonVertexRead vertices;
} ProblemPrune;

void skeleton_step_problems_read(const SkeletonStepCfg *args, const Reddo2dSkeleton *skeleton,
                                 const Reddo2dWarnings *warnings, const R2dSkeletonMediaShown *media)
{
    SkeletonProblems *const problems = args->owns->problems;
    Reddo2dProblem *const list =
        g_platform_guard->temporary_buf_alloc(REDDO2D_PROBLEMS * EMBED_SIZEOF(Reddo2dProblem), g_skeleton_owner);
    problems->rows = 0u;
    problems->past = 0u;
    if (list == EMBED_NULL)
    {
        return;
    }
    const unsigned int count =
        EMBED_CALL(reddo2d_warning.listed, Reddo2dWarningCfg, .skeleton_read = skeleton, .warnings_read = warnings,
                   .limit = 1u, .images_read = media->images_missing, .sounds_read = media->sounds_missing,
                   .images_limited = media->files[REDDO2D_MEDIA_IMAGES]->more,
                   .audio_limited = media->files[REDDO2D_MEDIA_AUDIO]->more, .psds_missing = media->psds_missing,
                   .problems_out = list, .room = REDDO2D_PROBLEMS);
    problems->rows = (count < REDDO2D_PROBLEMS) ? count : REDDO2D_PROBLEMS;
    problems->past = count - problems->rows;
    for (unsigned int at = 0u; at < problems->rows; at += 1u)
    {
        const Reddo2dProblem problem = list[at];
        R2dSkeletonProblemRow *const row = &problems->row[at];
        const char *name = (problem.place == REDDO2D_TREE_IMAGES) ? "Images" : "Audio";
        *row = (R2dSkeletonProblemRow){.problem = problem, .constraint = REDDO2D_NONE, .skin = REDDO2D_NONE};
        name = (problem.kind == REDDO2D_PROBLEM_PSD) ? media->psds[problem.psd].path : name;
        if (problem.row == REDDO2D_TREE_CONSTRAINT)
        {
            name = skeleton->constraints[problem.place].name;
            row->constraint = skeleton->constraints[problem.place].kind;
            row->line = skeleton->constraints[problem.place].line;
        }
        else if (problem.row == REDDO2D_TREE_ATTACHMENT)
        {
            const unsigned int skin = skeleton->attachments[problem.place].skin;
            name = skeleton->attachments[problem.place].name;
            row->line = skeleton->attachments[problem.place].line;
            row->skin = (skin == args->state->tree->skin_plain) ? REDDO2D_NONE : skin;
        }
        else if (problem.row == REDDO2D_TREE_EVENT)
        {
            name = skeleton->events[problem.place].name;
            row->line = skeleton->events[problem.place].line;
        }
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = row->name, .src = name, .cap = REDDO2D_CHAIN_BYTES);
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = row->bone,
                   .src = (problem.bone != REDDO2D_NONE) ? skeleton->bones[problem.bone].name : "",
                   .cap = REDDO2D_CHAIN_BYTES);
    }
    g_platform_guard->buf_release(list, g_skeleton_owner);
}

// the word of a fix onto its run, at the line that the statement has now
static void problem_word_made(const Reddo2dSkeleton *skeleton, void *context)
{
    ProblemWord *const word = (ProblemWord *)context;
    if (word->constraint >= skeleton->count.constraints)
    {
        return;
    }
    const Reddo2dConstraint *const constraint = &skeleton->constraints[word->constraint];
    const int bone = word->link < constraint->links;
    word->change.line =
        bone ? skeleton->bones[REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link + word->link])].line
             : constraint->line;
    r2d_skeleton_change.word(skeleton, &word->change);
}

// the key `key_word` of a statement of the constraint of `problem` with the word `word`. 1 where the text changed
static int problem_worded(const SkeletonStepCfg *args, const Reddo2dProblem *problem, unsigned int link,
                          const char *key_word, const char *word, unsigned int drag)
{
    ProblemWord read = {.change = {.run = {.drag = drag},
                                   .slot = REDDO2D_NONE,
                                   .attachment = REDDO2D_NONE,
                                   .key_word = key_word,
                                   .word = word},
                        .constraint = problem->place,
                        .link = link};
    return skeleton_step_run_stayed(&(SkeletonStepCfg){.state = args->state,
                                                       .owns = args->owns,
                                                       .key = args->key,
                                                       .use = problem_word_made,
                                                       .context = &read,
                                                       .run = &read.change.run,
                                                       .lined = 1});
}

// Prune on the vertices `set` of an attachment in the pose `pose`, down to Influence limit. No other setting of the
// Weights view takes part
static int problem_pruned(const SkeletonStepCfg *args, const Reddo2dPose *pose, const Reddo2dEditVertices *set,
                          const Reddo2dEditMesh *mesh, Reddo2dEditVertices *set_out, Reddo2dEditMesh *mesh_out)
{
    return EMBED_CALL(r2d_skeleton_weight_act.changed, R2dSkeletonWeightActCfg,
                      .work_read = &(R2dSkeletonWeightsWork){.action = R2D_SKELETON_WEIGHTS_PRUNE}, .pose_read = pose,
                      .vertices_read = set, .mesh_read = mesh, .vertices_out = set_out, .mesh_out = mesh_out,
                      // the slider of the limit is from 1 to 7
                      .most = (unsigned int)args->state->weights->sliders[R2D_SKELETON_WEIGHTS_LIMIT],
                      .made_out = args->owns->weights_made, .room_out = args->owns->weights_other,
                      .owner = g_skeleton_owner);
}

// Prune on the mesh of `edits`. `call` is a SkeletonStepCfg
static int problem_mesh_pruned(const void *call, const Reddo2dEditCfg *edits)
{
    // Explicit cast reads the parameter as the records that the fix gave
    const SkeletonStepCfg *const args = (const SkeletonStepCfg *)call;
    return problem_pruned(args, edits->pose_read, &edits->mesh_read->set, edits->mesh_read, EMBED_NULL,
                          edits->mesh_out);
}

// the line of the statement of a mesh into the ProblemPrune at `context`
static void problem_line_read(const Reddo2dSkeleton *skeleton, void *context)
{
    ProblemPrune *const prune = (ProblemPrune *)context;
    const int mesh = (prune->attachment < skeleton->count.attachments) &&
                     (skeleton->attachments[prune->attachment].type == REDDO2D_ATTACHMENT_MESH);
    prune->line = mesh ? skeleton->attachments[prune->attachment].line : 0u;
}

// Prune on the vertices of an attachment that is no mesh. `call` is a SkeletonStepCfg, and its `at` is the place of
// the attachment
static void problem_vertices_pruned(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    // Explicit cast reads the parameter as the records that the fix gave
    const SkeletonStepCfg *const args = (const SkeletonStepCfg *)call;
    Reddo2dPose *const pose = (args->at < skeleton->count.attachments)
                                  ? skeleton_work_pose_made(&(SkeletonWorkCfg){
                                        .state = args->state, .owns = args->owns, .skeleton = skeleton})
                                  : EMBED_NULL;
    if (pose == EMBED_NULL)
    {
        return;
    }
    const unsigned int slot = skeleton->attachments[args->at].slot;
    // the pose can show another attachment of the slot
    pose->slots[slot].attachment = args->at;
    if (EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = pose, .slot = slot,
                   .vertices_out = args->owns->weights_set) &&
        problem_pruned(args, pose, args->owns->weights_set, EMBED_NULL, args->owns->weights_set_made, EMBED_NULL))
    {
        // each vertex keeps its place
        for (unsigned int vertex = 0u; vertex < args->owns->weights_set->vertices; vertex += 1u)
        {
            args->owns->paths_sources[vertex] = vertex;
        }
        const Reddo2dEditCfg change = {.skeleton_read = skeleton,
                                       .pose_read = pose,
                                       .attachment = args->at,
                                       .vertices_from_read = args->owns->weights_set,
                                       .vertices_read = args->owns->weights_set_made,
                                       .sources_read = args->owns->paths_sources};
        EMBED_CALL(r2d_skeleton_vertex_text.carried, R2dSkeletonVertexTextCfg,
                   .read_out = (R2dSkeletonVertexRead *)context, .values_read = &change);
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

// Prune on the attachment of `problem`. 1 where the text changed
static int problem_influences_pruned(const SkeletonStepCfg *args, const Reddo2dProblem *problem, unsigned int drag)
{
    ProblemPrune prune = {.attachment = problem->place};
    skeleton_text_used(&(SkeletonTextCfg){.key = args->key, .use = problem_line_read, .context = &prune});
    SkeletonStepCfg own = *args;
    own.at = problem->place;
    if (prune.line != 0u)
    {
        const Reddo2dEditCfg none = {.owner = g_skeleton_owner};
        return skeleton_act_mesh_line_changed(&(SkeletonActCfg){.state = args->state,
                                                                .owns = args->owns,
                                                                .key = args->key,
                                                                .line = prune.line,
                                                                .changed_out = problem_mesh_pruned,
                                                                .call = &own,
                                                                .args_read = &none,
                                                                .drag = drag}) != 0u;
    }
    prune.vertices = (R2dSkeletonVertexRead){.called = problem_vertices_pruned, .call = &own};
    skeleton_act_vertices_each(
        &(SkeletonActCfg){.state = args->state, .key = args->key, .read_vertex_read = &prune.vertices});
    prune.vertices.run.drag = drag;
    return skeleton_read_run_put(
               &(SkeletonReadCfg){.state = args->state, .key = args->key, .run = &prune.vertices.run}) != 0u;
}

// the bone, or the constraint, of `problem` added to the skin of its fix. 1 where the text changed
static int problem_linked(const SkeletonStepCfg *args, const Reddo2dProblem *problem, unsigned int drag)
{
    const int bone = problem->bone != REDDO2D_NONE;
    return skeleton_act_link_nodes_written(
        &(SkeletonActCfg){.state = args->state,
                          .key = args->key,
                          .one = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SKIN, problem->skin),
                          .other = REDDO2D_SKELETON_PLACE(bone ? REDDO2D_SKELETON_BONE : REDDO2D_SKELETON_CONSTRAINT,
                                                          bone ? problem->bone : problem->place),
                          .first = drag});
}

// the fix of `problem` as the step of undo `drag`. 1 where the text changed
static int problem_fixed(const SkeletonStepCfg *args, const Reddo2dProblem *problem, unsigned int drag)
{
    if (problem->fixes == 0u)
    {
        return 0;
    }
    switch (problem->kind)
    {
    case REDDO2D_PROBLEM_IK_INHERIT: {
        int written = 0;
        for (unsigned int at = 0u; at < (PROBLEM_IK_BONES * PROBLEM_INHERIT_KEYS); at += 1u)
        {
            // with no key, the inherit of a bone is normal
            written |=
                problem_worded(args, problem, at / PROBLEM_INHERIT_KEYS, s_problem_inherit[at % PROBLEM_INHERIT_KEYS],
                               EMBED_NULL, written ? R2D_TEXT_JOINED : drag);
        }
        return written;
    }
    case REDDO2D_PROBLEM_CHAIN_SCALE:
        return problem_worded(args, problem, REDDO2D_NONE, "rotateMode", "chain", drag);
    case REDDO2D_PROBLEM_INFLUENCES:
        return problem_influences_pruned(args, problem, drag);
    default:
        return problem_linked(args, problem, drag);
    }
}

// The place of the cursor before a fix, 1 where the text has one, and the count of the lines
typedef struct
{
    Position cursor;
    int held;
    unsigned long long lines;
} ProblemsBegun;

// the cursor of the view of `args` before a fix
static ProblemsBegun problems_begun(const SkeletonStepCfg *args)
{
    ProblemsBegun begun = {.held = 0};
    R2dTextMarks marks = {0};
    begun.held = EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = args->args->key, .cursor = &begun.cursor) &&
                 r2d_text_marks(args->args->key, &marks);
    begun.lines = marks.lines;
    return begun;
}

// The end of a press that wrote a fix. The cursor goes back to its statement, and thus the selection stays. The tree
// then reads the text
static void problems_settled(const SkeletonStepCfg *args, const ProblemsBegun *begun)
{
    const Position cursor = begun->cursor;
    R2dTextMarks marks = {0};
    // with another count of lines, a statement can stand at another line
    if (begun->held && r2d_text_marks(args->args->key, &marks) && (marks.lines == begun->lines))
    {
        (void)EMBED_CALL(r2d_text.placed, R2dTextCfg, .key = args->args->key, .from = {cursor.line, 0ULL});
    }
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, EMBED_NULL);
}

int skeleton_step_problem_fixed_called(const SkeletonStepCfg *args)
{
    const ProblemsBegun begun = problems_begun(args);
    const unsigned int at = args->args->at;
    if (!skeleton_read_problem_on(&(SkeletonReadCfg){.state = args->state, .at = at}))
    {
        return 0;
    }
    const Reddo2dProblem problem = args->state->problems->row[at].problem;
    const int written = problem_fixed(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .key = args->args->key}, &problem, R2D_TEXT_BEGUN);
    if (written)
    {
        problems_settled(args, &begun);
    }
    return written;
}

int skeleton_step_problems_mended_called(const SkeletonStepCfg *args)
{
    const ProblemsBegun begun = problems_begun(args);
    // each fix reads the tree again, and the read makes a new list
    Reddo2dProblem *const list =
        g_platform_guard->temporary_buf_alloc(REDDO2D_PROBLEMS * EMBED_SIZEOF(Reddo2dProblem), g_skeleton_owner);
    if (list == EMBED_NULL)
    {
        return 0;
    }
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < args->state->problems->rows; at += 1u)
    {
        list[count] = args->state->problems->row[at].problem;
        count += skeleton_read_problem_on(&(SkeletonReadCfg){.state = args->state, .at = at}) ? 1u : 0u;
    }
    const SkeletonStepCfg own = {.state = args->state, .owns = args->owns, .key = args->args->key};
    int written = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        written |= problem_fixed(&own, &list[at], written ? R2D_TEXT_JOINED : R2D_TEXT_BEGUN);
    }
    g_platform_guard->buf_release(list, g_skeleton_owner);
    if (written)
    {
        problems_settled(args, &begun);
    }
    return written;
}
