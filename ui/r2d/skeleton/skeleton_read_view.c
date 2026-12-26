// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_read_view.c: what the view, its settings and its fields show
#include "skeleton_read.h"

unsigned int skeleton_read_option_kind(const SkeletonReadCfg *args)
{
    return EMBED_CALL(r2d_skeleton_frame_outline.imaged, R2dSkeletonFrameOutlineCfg, .type = args->type)
               ? R2D_SKELETON_OPTION_IMAGES
               : R2D_SKELETON_OPTION_OTHERS;
}

unsigned int skeleton_read_skeleton_tab_at(const SkeletonReadCfg *args)
{
    unsigned int found = R2D_SKELETON_EDITOR_TABS;
    for (unsigned int at = 0u; at < (*args->state->tab_count); at += 1u)
    {
        found = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->state->tabs[at], .other = args->key,
                           .cap = NAME_MAX_LEN)
                    ? at
                    : found;
    }
    return found;
}

const R2dSkeletonGraphPoint *skeleton_read_store_points(const SkeletonReadCfg *args)
{
    return args->state->graph_store->curves.points;
}

int skeleton_read_store_held(const SkeletonReadCfg *args)
{
    return args->state->graph_store->held;
}

unsigned int skeleton_read_choosing(const SkeletonReadCfg *args)
{
    return (args->state->editor->mode == R2D_SKELETON_EDITOR_SETUP) ? args->state->choose->mode
                                                                    : R2D_SKELETON_CHOOSE_NONE;
}

unsigned int skeleton_read_compensating(const SkeletonReadCfg *args)
{
    return args->state->tools->compensate & (REDDO2D_COMPENSATE_IMAGES | REDDO2D_COMPENSATE_BONES);
}

// The pieces of the run of `args` written into the view from the last to the first, so that the line of each stays
// true. They are one step of undo. The answer is that of a write
static int read_pieces_put(const SkeletonReadCfg *args)
{
    const PlatformArray *const pieces = &args->run->pieces;
    // a run that goes on from a step before it stays in that step
    const unsigned int begins = (args->run->drag == VIEW_DRAG_NONE) ? VIEW_DRAG_BEGUN : args->run->drag;
    int taken = 1;
    for (unsigned long long left = pieces->count; taken && (left > 0ULL); left -= 1ULL)
    {
        Reddo2dEditTreePiece piece;
        taken = platform_array_read(pieces, left - 1ULL, &piece);
        const unsigned long long first = (unsigned long long)piece.line - 1ULL;
        const ViewInput put = {.type = VIEW_REPLACE,
                               .text = args->run->cell + piece.from,
                               .length = piece.bytes,
                               .from = {first, 0ULL},
                               .to = {first + piece.out, 0ULL},
                               .drag = (left == pieces->count) ? begins : VIEW_DRAG_MOVED};
        taken = taken && skeleton_text_replaced(args->key, &put);
    }
    return taken;
}

unsigned int skeleton_read_run_put(const SkeletonReadCfg *args)
{
    int taken = 0;
    if (args->run->line != 0u)
    {
        const ViewInput put = {.type = VIEW_REPLACE,
                               .text = args->run->cell,
                               .length = args->run->bytes,
                               .from = args->run->ends[0],
                               .to = args->run->ends[1],
                               .drag = args->run->drag};
        taken = (args->run->pieces.count > 1ULL) ? read_pieces_put(args) : skeleton_text_replaced(args->key, &put);
    }
    EMBED_CALL(r2d_skeleton_run.ended, R2dSkeletonRunCfg, .run = args->run);
    if (args->run->cell != NULL)
    {
        g_platform_guard->buf_release(args->run->cell, g_skeleton_owner);
        args->run->cell = NULL;
    }
    return taken ? args->run->line : 0u;
}

unsigned int skeleton_read_field_number(const SkeletonReadCfg *args)
{
    const unsigned int ends[R2D_SKELETON_FIELDS] = {args->state->play->at, args->state->play->loop_ends[0],
                                                    args->state->play->loop_ends[1]};
    return ends[(args->field < R2D_SKELETON_FIELDS) ? args->field : 0u];
}

R2dSkeletonFieldCfg skeleton_read_field_read(const SkeletonReadCfg *args)
{
    return (R2dSkeletonFieldCfg){.field = args->field, .paths = skeleton_read_files_offered(args)};
}

const char *skeleton_read_field_export_text(const SkeletonReadCfg *args)
{
    const char *const text = EMBED_CALL(r2d_skeleton_exporter.text, R2dSkeletonExporterCfg, .at = args->at);
    const int fits = (text != NULL) && (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = REDDO2D_ART_PATH) <
                                        R2D_SKELETON_FIELD_LONG);
    return fits ? text : NULL;
}

void skeleton_read_field_export_put(const SkeletonReadCfg *args)
{
    EMBED_CALL(r2d_skeleton_exporter.typed, R2dSkeletonExporterCfg,
               .at = args->state->field->field - R2D_SKELETON_FIELD_EXPORT, .text = args->state->field->field_text,
               .length = args->state->field->field_length);
}

unsigned long long skeleton_read_cursor_line(const SkeletonReadCfg *args)
{
    if ((*args->state->cursor_held))
    {
        return (*args->state->cursor_line);
    }
    Position cursor = {0ULL, 0ULL};
    return EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = args->state->editor->key, .cursor = &cursor)
               ? (cursor.line + 1ULL)
               : 0ULL;
}

unsigned int skeleton_read_options(const SkeletonReadCfg *args)
{
    return OPTIONS_FIRST ^ (*args->state->options_turned);
}

int skeleton_read_option_on(const SkeletonReadCfg *args)
{
    return ((skeleton_read_options(args) >> ((args->kind * R2D_SKELETON_OPTION_COLUMNS) + args->column)) & 1u) != 0u;
}

int skeleton_read_parenting(const SkeletonReadCfg *args)
{
    return args->state->picked->parenting &&
           (skeleton_read_parent_shown(args) || skeleton_read_attachment_parents(args));
}

unsigned int skeleton_read_missing(const SkeletonReadCfg *args)
{
    return skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_MISSING})
               ? REDDO2D_MISSING_SHOWN
               : REDDO2D_MISSING_BLACK;
}

unsigned int skeleton_read_culled(const SkeletonReadCfg *args)
{
    return skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_BACKFACE}) ? 1u
                                                                                                                   : 0u;
}

int skeleton_read_setting_on(const SkeletonReadCfg *args)
{
    return (((args->state->dopesheet->sheet_turned ^ R2D_SKELETON_SETTINGS_FIRST) >> args->at) & 1u) != 0u;
}

int skeleton_read_skinned(const SkeletonReadCfg *args)
{
    return args->state->editor->skin != REDDO2D_NONE;
}

float skeleton_read_slider_number(const SkeletonReadCfg *args)
{
    const float radius = (args->pane == R2D_SKELETON_PANE_WEIGHTS)
                             ? skeleton_read_weights_radius(args)
                             : skeleton_read_soft_radius(&(SkeletonReadCfg){
                                   .state = args->state, .share = args->state->soft->sliders[R2D_SKELETON_SOFT_SIZE]});
    switch (args->pane)
    {
    case R2D_SKELETON_PANE_PREVIEW:
        return args->state->preview->sliders[args->state->preview->track][args->at];
    case R2D_SKELETON_PANE_WEIGHTS:
        return skeleton_read_weights_counts(&(SkeletonReadCfg){.state = args->state, .at = args->at})
                   ? args->state->weights->sliders[args->at]
                   : ((args->at == R2D_SKELETON_WEIGHTS_SIZE) ? radius
                                                              : (100.0f * args->state->weights->sliders[args->at]));
    case R2D_SKELETON_PANE_MESH_TOOLS:
        return (args->at == R2D_SKELETON_SOFT_SIZE) ? radius : (100.0f * args->state->soft->sliders[args->at]);
    case R2D_SKELETON_PANE_PLAYBACK:
        // the number of a slider of Playback is a few hundred at most
        return (float)skeleton_read_playback_shown(args).sliders[args->at];
    case R2D_SKELETON_PANE_EXPORT:
        // the frames of an export are 2^20 at most, and a float holds each whole
        return (float)skeleton_read_exporter_shown(args).preview.at;
    case R2D_SKELETON_PANE_AUDIO:
        // the volume is 100 at most
        return (float)skeleton_read_audio_shown(args).volume;
    default:
        return args->state->ghosts->settings.sliders[args->at];
    }
}
