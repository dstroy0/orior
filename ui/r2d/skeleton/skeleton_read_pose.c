// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_read_pose.c: what the pose on show, its previews and its layers show
#include "skeleton_read.h"

R2dSkeletonOutlineShown skeleton_read_outline_shown(const SkeletonReadCfg *args)
{
    return (R2dSkeletonOutlineShown){.camera = args->state->outline->camera,
                                     .ghosts = args->state->outline->ghosts,
                                     .shines = args->state->outline->end_ms != 0ULL};
}

unsigned long long skeleton_read_outline_deadline(const SkeletonReadCfg *args)
{
    return args->state->outline->end_ms;
}

R2dSkeletonAudioShown skeleton_read_audio_shown(const SkeletonReadCfg *args)
{
    (void)args;
    R2dSkeletonAudioShown shown;
    EMBED_CALL(r2d_skeleton_audio.view, R2dSkeletonAudioCfg, .shown_out = &shown);
    return shown;
}

void skeleton_read_hidden_posed(const SkeletonReadCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->pose_out->skeleton;
    const int imaged = skeleton_read_option_on(&(SkeletonReadCfg){
        .state = args->state, .kind = R2D_SKELETON_OPTION_IMAGES, .column = R2D_SKELETON_OPTION_SHOW});
    for (unsigned int slot = 0u; slot < skeleton->count.slots; slot += 1u)
    {
        const unsigned int shown = args->pose_out->slots[slot].attachment;
        // the visibility of images takes each region and each mesh out
        const int image =
            !imaged && (shown < skeleton->count.attachments) &&
            (skeleton_read_option_kind(&(SkeletonReadCfg){
                 .state = args->state, .type = skeleton->attachments[shown].type}) == R2D_SKELETON_OPTION_IMAGES);
        const int off = image || (((args->state->hidden->slots[slot / 64u] >> (slot % 64u)) & 1ULL) != 0ULL);
        args->pose_out->slots[slot].attachment = off ? REDDO2D_NONE : args->pose_out->slots[slot].attachment;
    }
}

int skeleton_read_picture_viewed(const SkeletonReadCfg *args)
{
    return args->state->picture->showing && (args->state->picture->node != REDDO2D_NONE);
}

R2dSheetFrame skeleton_read_picture_frame(const SkeletonReadCfg *args)
{
    const int shows = skeleton_read_picture_viewed(args) && args->state->picture->drawn;
    return (R2dSheetFrame){.page = SKELETON_EDITOR_PICTURE_PAGE,
                           .x = args->state->picture->box[0],
                           .y = args->state->picture->box[1],
                           .width = shows ? args->state->picture->box[2] : 0u,
                           .height = shows ? args->state->picture->box[3] : 0u};
}

unsigned long long skeleton_read_picture_deadline(const SkeletonReadCfg *args)
{
    return args->state->picture->rest_ms;
}

void skeleton_read_picture_posed(const SkeletonReadCfg *args)
{
    if (args->state->picture->slot < args->skeleton->count.slots)
    {
        args->pose_out->slots[args->state->picture->slot].attachment = args->state->picture->attachment;
    }
}

unsigned int skeleton_read_picture_row_node(const SkeletonReadCfg *args)
{
    const unsigned int node = skeleton_read_tree_row_node(&(SkeletonReadCfg){.state = args->state, .row = args->row});
    const unsigned int kind = (node != REDDO2D_NONE) ? REDDO2D_SKELETON_KIND(node) : 0u;
    return ((kind == REDDO2D_SKELETON_SLOT) || (kind == REDDO2D_NODE_ATTACHMENT)) ? node : REDDO2D_NONE;
}

unsigned long long skeleton_read_play_duration(const SkeletonReadCfg *args)
{
    return EMBED_CALL(r2d_skeleton_play.duration, R2dSkeletonPlayCfg,
                      .duration_ms = args->state->viewport->frame.duration, .speed = args->state->playback->speed);
}

int skeleton_read_playback_between(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    return (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (args->state->play->playing != 0) &&
           (((args->state->playback->checks >> R2D_SKELETON_PLAYBACK_INTERPOLATED) & 1u) != 0u);
}

int skeleton_read_playback_posing(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const int stepped = ((args->state->playback->checks >> R2D_SKELETON_PLAYBACK_STEPPED) & 1u) != 0u;
    return (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (args->state->play->span.frames != 0u) &&
           (stepped || skeleton_read_playback_between(args) || skeleton_read_position_poses(args));
}

R2dSkeletonPlaybackShown skeleton_read_playback_shown(const SkeletonReadCfg *args)
{
    // an fps of a text is a small number, 0 at least
    const unsigned int own = (unsigned int)arith_round_f32((float)args->state->playback->own);
    return (R2dSkeletonPlaybackShown){.sliders = {(args->state->playback->slider == (R2D_SKELETON_PLAYBACK_FPS + 1u))
                                                      ? args->state->playback->fps
                                                      : own,
                                                  args->state->playback->speed},
                                      .slider = args->state->playback->slider,
                                      .checks = args->state->playback->checks};
}

unsigned long long skeleton_read_physics_failed(const SkeletonReadCfg *args)
{
    return EMBED_CALL(r2d_skeleton_physics.failed, R2dSkeletonPhysicsCfg, .state_read = args->state->physics);
}

unsigned int skeleton_read_pose_timelines(const SkeletonReadCfg *args)
{
    return EMBED_CALL(r2d_skeleton_key_put.timelines, R2dSkeletonKeyPutCfg, .changed = args->changed,
                      .apart =
                          skeleton_read_separate_tools(&(SkeletonReadCfg){.state = args->state, .bone = args->bone}));
}

unsigned int skeleton_read_pose_outlined(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    unsigned int count = 0u;
    const unsigned int room =
        EMBED_CALL(reddo2d_bake.outline_room, Reddo2dBakeCfg, .skeleton_read = args->skeleton, .count_out = &count);
    const int fits = room <= R2D_SKELETON_OUTLINE_VERTICES;
    if (fits)
    {
        // the images of the last bake give the size of a region that leaves out its own
        const unsigned int images = editor->head.images;
        Reddo2dBakeImage *const cell =
            (images != 0u) ? g_platform_guard->temporary_buf_alloc((embed_word)images * EMBED_SIZEOF(Reddo2dBakeImage),
                                                                   g_skeleton_owner)
                           : EMBED_NULL;
        const int held = (cell != EMBED_NULL) && EMBED_CALL(r2d_sheets.images, CliServersSheetsCfg,
                                                            .path = editor->path, .images_out = cell, .count = images);
        EMBED_CALL(reddo2d_bake.outlined, Reddo2dBakeCfg, .skeleton_read = args->skeleton, .pose_read = args->pose,
                   .scale = 1u, .images_read = held ? cell : EMBED_NULL, .images = held ? images : 0u,
                   .outlines_out = args->outlines, .places_out = args->places_out);
        if (cell != EMBED_NULL)
        {
            g_platform_guard->buf_release(cell, g_skeleton_owner);
        }
    }
    return fits ? count : 0u;
}

int skeleton_read_highlight_wanted(const SkeletonReadCfg *args)
{
    return skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_HIGHLIGHT}) &&
           args->state->viewport->framed && (args->state->viewport->outline_count != 0u) &&
           !skeleton_read_mesh_viewed(args) && !skeleton_read_picture_viewed(args);
}

int skeleton_read_sharp_wanted(const SkeletonReadCfg *args)
{
    return !skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_PIXEL_GRID}) &&
           args->state->viewport->framed && (args->state->editor->head.refusal_length == 0u);
}

int skeleton_read_highlight_posing(const SkeletonReadCfg *args)
{
    return args->state->highlight->sheeted && skeleton_read_highlight_wanted(args);
}

unsigned int skeleton_read_highlight_lead(const SkeletonReadCfg *args)
{
    return (args->state->shape->shape != 0u) ? (args->state->shape->shape - 1u) : REDDO2D_NONE;
}

R2dSheetFrame skeleton_read_highlight_shown(const SkeletonReadCfg *args)
{
    return (R2dSheetFrame){.page = SKELETON_EDITOR_HIGHLIGHT_PAGE,
                           .width = args->state->highlight->layer.width,
                           .height = args->state->highlight->layer.height,
                           .offset_x = args->state->highlight->layer.x,
                           .offset_y = args->state->highlight->layer.y};
}

int skeleton_read_ghosts_checked(const SkeletonReadCfg *args)
{
    return EMBED_CALL(r2d_skeleton_ghost.checked, R2dSkeletonGhostCfg, .settings = &args->state->ghosts->settings,
                      .section = args->section, .check = args->check);
}

int skeleton_read_ghosts_wanted(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const unsigned int any = args->state->ghosts->settings.checks[R2D_SKELETON_GHOST_FRAMES] |
                             args->state->ghosts->settings.checks[R2D_SKELETON_GHOST_KEYS] |
                             args->state->ghosts->settings.checks[R2D_SKELETON_GHOST_MOTION];
    return (any != 0u) && (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (args->state->play->span.frames != 0u);
}

int skeleton_read_ghosts_boned(const SkeletonReadCfg *args)
{
    return args->state->ghosts->chosen &&
           EMBED_CALL(r2d_skeleton_bits.any, R2dSkeletonBitsCfg, .bits_read = args->state->ghosts->bones,
                      .words = R2D_SKELETON_PICK_WORDS);
}

int skeleton_read_ghosts_posing(const SkeletonReadCfg *args)
{
    return args->state->ghosts->sheeted && skeleton_read_ghosts_wanted(args);
}

int skeleton_read_ghosts_poses(const SkeletonReadCfg *args)
{
    const int stepped = ((args->state->playback->checks >> R2D_SKELETON_PLAYBACK_STEPPED) & 1u) != 0u;
    const int skins =
        args->state->tree->bones_skinned &&
        !skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_VIEWPORT_SKIN});
    // a ghost shows no physics, and the bake of the servers has it
    return stepped || skins || (args->state->physics->sprung != 0ULL) || skeleton_read_skinned(args) ||
           (args->state->skins->pins.count != 0u) || skeleton_read_slots_hidden(args) ||
           skeleton_read_ghosts_boned(args) || (args->frame != arith_floor_f32(args->frame)) ||
           (args->frame >= (float)args->state->play->span.frames);
}

int skeleton_read_ghosts_outlined(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    // the frame is a whole number inside the animation
    const int held = EMBED_CALL(
        r2d_sheets.outlines, CliServersSheetsCfg, .path = editor->path, .puts = editor->head.puts,
        .at = args->state->play->span.first + (unsigned int)args->frame, .outlines_out = args->shape_out->outlines,
        .places_out = args->shape_out->places, .count = REDDO2D_SLOTS, .room = R2D_SKELETON_OUTLINE_VERTICES);
    args->shape_out->count = held ? editor->head.outlines : 0u;
    return held;
}

R2dSkeletonGhostShape skeleton_read_ghosts_shape_read(const SkeletonReadCfg *args)
{
    return (R2dSkeletonGhostShape){
        .outlines = args->shape->outlines, .count = args->shape->count, .places = args->shape->places};
}

void skeleton_read_ghosts_framed(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    args->ghost_out->posed =
        skeleton_read_ghosts_poses(&(SkeletonReadCfg){.state = args->state, .frame = args->ghost_out->frame});
    // the frame of a ghost with no pose of its own is a whole number inside the animation
    if (args->ghost_out->posed ||
        !EMBED_CALL(r2d_sheets.frame, CliServersSheetsCfg, .path = editor->path, .puts = editor->head.puts,
                    .at = args->state->play->span.first + (unsigned int)args->ghost_out->frame,
                    .frame_out = &args->ghost_out->sheet))
    {
        const unsigned int size = args->ghost_out->posed ? 1u : 0u;
        args->ghost_out->sheet =
            (R2dSheetFrame){.width = size * editor->head.width, .height = size * editor->head.height};
    }
}

R2dSkeletonGhostsShown skeleton_read_ghosts_shown(const SkeletonReadCfg *args)
{
    R2dSkeletonGhostsShown shown = {.folded = args->state->ghosts->folded,
                                    .slider = args->state->ghosts->slider,
                                    .options = args->state->ghosts->settings.options,
                                    .buttons = (args->state->ghosts->chosen ? (1u << R2D_SKELETON_GHOST_BONES) : 0u) |
                                               (args->state->ghosts->locked ? (1u << R2D_SKELETON_GHOST_LOCK) : 0u),
                                    .layer = {.page = SKELETON_EDITOR_GHOST_PAGE,
                                              .width = args->state->ghosts->layer.width,
                                              .height = args->state->ghosts->layer.height,
                                              .offset_x = args->state->ghosts->layer.x,
                                              .offset_y = args->state->ghosts->layer.y},
                                    .lines = args->state->ghosts->lines,
                                    .line_count = args->state->ghosts->line_count};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shown.checks, .src = args->state->ghosts->settings.checks,
               .bytes = EMBED_SIZEOF(shown.checks));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shown.colors, .src = args->state->ghosts->settings.colors,
               .bytes = EMBED_SIZEOF(shown.colors));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shown.looks, .src = args->state->ghosts->settings.looks,
               .bytes = EMBED_SIZEOF(shown.looks));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shown.sliders, .src = args->state->ghosts->settings.sliders,
               .bytes = EMBED_SIZEOF(shown.sliders));
    return shown;
}

unsigned int skeleton_read_ghosts_color(const SkeletonReadCfg *args)
{
    return (args->at < R2D_SKELETON_GHOST_COLORS) ? args->state->ghosts->settings.colors[args->at] : 0u;
}

R2dSkeletonMetricsShown skeleton_read_metrics_shown(const SkeletonReadCfg *args)
{
    return args->state->metrics->shown;
}

R2dSkeletonExporterShown skeleton_read_exporter_shown(const SkeletonReadCfg *args)
{
    (void)args;
    R2dSkeletonExporterShown shown;
    EMBED_CALL(r2d_skeleton_exporter.shown, R2dSkeletonExporterCfg, .shown_out = &shown);
    return shown;
}

unsigned int skeleton_read_pose_lit_bone(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const int animated = (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (args->state->play->span.frames != 0u);
    const unsigned long long line = animated ? skeleton_read_cursor_line(args) : 0ULL;
    unsigned int found = REDDO2D_NONE;
    const unsigned int bones = (line != 0ULL) ? editor->head.bones : 0u;
    for (unsigned int at = 0u; at < bones; at += 1u)
    {
        found = ((unsigned long long)editor->head.bone_lines[at] == line) ? at : found;
    }
    return found;
}

unsigned int skeleton_read_preview_animation(const SkeletonReadCfg *args)
{
    const Reddo2dStateTrack *const held = &args->state->preview->state.tracks[args->track];
    return (held->count != 0u) ? held->entries[held->count - 1u].play.animation : REDDO2D_NONE;
}

unsigned long long skeleton_read_preview_deadline(const SkeletonReadCfg *args)
{
    return args->state->panes->pane[R2D_SKELETON_PANE_PREVIEW].open ? args->state->preview->due_ms : 0ULL;
}

int skeleton_read_problem_on(const SkeletonReadCfg *args)
{
    const SkeletonProblems *const problems = args->state->problems;
    if (args->at >= problems->rows)
    {
        return 0;
    }
    const Reddo2dProblem *const problem = &problems->row[args->at].problem;
    // the slider of the limit is from 1 to 7
    const unsigned int limit = (unsigned int)args->state->weights->sliders[R2D_SKELETON_WEIGHTS_LIMIT];
    return (problem->kind != REDDO2D_PROBLEM_INFLUENCES) || (problem->influences > limit);
}

R2dSkeletonProblemsShown skeleton_read_problems_shown(const SkeletonReadCfg *args)
{
    const SkeletonProblems *const problems = args->state->problems;
    R2dSkeletonProblemsShown shown = {.count = 0u};
    unsigned int on = 0u;
    for (unsigned int at = 0u; at < problems->rows; at += 1u)
    {
        on += skeleton_read_problem_on(&(SkeletonReadCfg){.state = args->state, .at = at}) ? 1u : 0u;
    }
    // the last page is the last place of the first row
    const unsigned int last = (on > R2D_SKELETON_PROBLEM_ROWS) ? (on - R2D_SKELETON_PROBLEM_ROWS) : 0u;
    shown.first = (problems->first < last) ? problems->first : last;
    unsigned int place = 0u;
    for (unsigned int at = 0u; at < problems->rows; at += 1u)
    {
        if (!skeleton_read_problem_on(&(SkeletonReadCfg){.state = args->state, .at = at}))
        {
            continue;
        }
        shown.fixes = shown.fixes || (problems->row[at].problem.fixes != 0u);
        if ((place >= shown.first) && (shown.rows < R2D_SKELETON_PROBLEM_ROWS))
        {
            shown.row[shown.rows] = &problems->row[at];
            shown.place[shown.rows] = at;
            shown.rows += 1u;
        }
        place += 1u;
    }
    shown.count = on + problems->past;
    return shown;
}

unsigned int skeleton_read_problem_row(const SkeletonReadCfg *args)
{
    const SkeletonTree *const tree = args->state->tree;
    const Reddo2dProblem *const problem = &args->state->problems->row[args->at % REDDO2D_PROBLEMS].problem;
    unsigned int found = REDDO2D_NONE;
    for (unsigned int row = 0u; (found == REDDO2D_NONE) && (row < tree->rows); row += 1u)
    {
        found = ((tree->tree[row].kind == problem->row) && (tree->tree_places[row] == problem->place)) ? row : found;
    }
    return found;
}

unsigned int skeleton_read_problem_skin(const SkeletonReadCfg *args)
{
    const SkeletonTree *const tree = args->state->tree;
    const unsigned int skin = args->state->problems->row[args->at % REDDO2D_PROBLEMS].skin;
    unsigned int found = REDDO2D_NONE;
    const int shows = (skin == REDDO2D_NONE) || (skeleton_read_problem_row(args) != REDDO2D_NONE);
    for (unsigned int row = 0u; !shows && (found == REDDO2D_NONE) && (row < tree->rows); row += 1u)
    {
        found = ((tree->tree[row].kind == REDDO2D_TREE_SKIN) && (tree->tree_places[row] == skin)) ? row : found;
    }
    return found;
}
