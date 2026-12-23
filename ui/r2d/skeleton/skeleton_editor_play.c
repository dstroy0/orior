// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_play.c: the mode of the skeleton editor, its active animation, and the play of that animation. The
// frame on show counts from the first frame of the animation. A play moves it on at the end of the time of each frame,
// as the bake gives that time. A play that reaches an end goes round where the loop is on, and stops where it is off
#include "skeleton_editor_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"

// The span of the animation `at` of the sheet read into the editor. It has no frames where the store holds none
static void play_span_read(unsigned int at)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if ((at == REDDO2D_NONE) || !EMBED_CALL(r2d_sheets.span, CliServersSheetsCfg, .path = editor->path,
                                            .puts = editor->head.puts, .at = at, .span_out = &editor->span))
    {
        editor->span = (R2dSheetSpan){0};
    }
}

// the time of the frame on show in milliseconds, 1 at least
static unsigned long long play_duration(void)
{
    const unsigned int duration = g_skeleton_editor.frame.duration;
    return (duration != 0u) ? (unsigned long long)duration : 1ULL;
}

// The frame on show moved one frame the way `way`, 1 forward and -1 backward. At an end it goes round to the other end
// where the loop is on. Else it stays, and the play ends. With `ranges`, a play with the loop on stays inside the loop
// range where it has both its ends. A frame outside the range goes round into it
static void play_stepped(int way, int ranges)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int low = 0u;
    unsigned int high = 0u;
    const int ranged = skeleton_editor_loop_range(&low, &high) && ranges && editor->loop;
    low = ranged ? low : 0u;
    high = ranged ? high : (editor->span.frames - 1u);
    const int forward = way > 0;
    const unsigned int end = forward ? high : low;
    const unsigned int round = forward ? low : high;
    const int at_end = forward ? (editor->at >= end) : (editor->at <= end);
    const int outside = ranged && ((editor->at < low) || (editor->at > high));
    const unsigned int next = forward ? (editor->at + 1u) : (editor->at - 1u);
    editor->playing = (at_end && !editor->loop) ? 0 : editor->playing;
    editor->at = (at_end || outside) ? (editor->loop ? round : end) : next;
    skeleton_editor_sheet_current_kept();
    skeleton_editor_frame_read();
}

void skeleton_editor_span_found(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    // a text that the bake refuses keeps the active animation for the next text that bakes
    if ((editor->span.frames == 0u) || (editor->head.refusal_length != 0u))
    {
        return;
    }
    char name[REDDO2D_CHAIN_BYTES];
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = name, .src = editor->span.name, .cap = REDDO2D_CHAIN_BYTES);
    unsigned int found = REDDO2D_NONE;
    unsigned int ordinal = 0u;
    for (unsigned int at = 0u; at < editor->rows; at += 1u)
    {
        const int animation = editor->tree[at].kind == REDDO2D_TREE_ANIMATION;
        const int named = animation && (found == REDDO2D_NONE) &&
                          EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = editor->tree[at].name, .other = name,
                                     .cap = REDDO2D_CHAIN_BYTES);
        found = named ? ordinal : found;
        // a row is an animation or not, and so it adds 1 or 0
        ordinal += (unsigned int)animation;
    }
    play_span_read(found);
    const int kept = (editor->span.frames != 0u) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = editor->span.name,
                                                               .other = name, .cap = REDDO2D_CHAIN_BYTES);
    editor->span = kept ? editor->span : (R2dSheetSpan){0};
    editor->playing = kept ? editor->playing : 0;
    editor->loop_ends[0] = kept ? editor->loop_ends[0] : REDDO2D_NONE;
    editor->loop_ends[1] = kept ? editor->loop_ends[1] : REDDO2D_NONE;
    editor->at = (kept && (editor->at < editor->span.frames)) ? editor->at : 0u;
}

int skeleton_editor_advanced(unsigned long long now_ms)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if ((editor->playing == 0) || (editor->span.frames == 0u) || (now_ms < editor->due_ms))
    {
        return 0;
    }
    play_stepped(editor->playing, 1);
    skeleton_editor_event_passed(now_ms);
    // a play that falls behind by more than a frame starts its count again from now
    const unsigned long long next = editor->due_ms + play_duration();
    editor->due_ms = (next > now_ms) ? next : (now_ms + play_duration());
    return 1;
}

unsigned long long r2d_skeleton_editor_deadline_ms(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const int plays =
        (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (editor->playing != 0) && (editor->span.frames != 0u);
    const unsigned long long played = plays ? editor->due_ms : 0ULL;
    const unsigned long long previewed = skeleton_editor_preview_deadline();
    // the soonest of the times, where each is not 0
    const unsigned long long times[2] = {previewed, skeleton_editor_event_deadline()};
    unsigned long long soonest = played;
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        const int sooner = (times[at] != 0ULL) && ((soonest == 0ULL) || (times[at] < soonest));
        soonest = sooner ? times[at] : soonest;
    }
    return soonest;
}

void r2d_skeleton_editor_moded(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const int animate = args->mode == R2D_SKELETON_EDITOR_ANIMATE;
    editor->mode = animate ? R2D_SKELETON_EDITOR_ANIMATE : R2D_SKELETON_EDITOR_SETUP;
    editor->playing = animate ? editor->playing : 0;
    // animate mode makes no bone, and the tool before Create takes over
    editor->tool = (animate && (editor->tool == R2D_SKELETON_TOOL_CREATE)) ? editor->tool_last : editor->tool;
    if (animate && (editor->span.frames == 0u))
    {
        play_span_read((editor->head.spans != 0u) ? 0u : REDDO2D_NONE);
        editor->at = 0u;
        skeleton_editor_sheet_read();
    }
    skeleton_editor_frame_read();
}

int r2d_skeleton_editor_animated(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if ((args->at >= editor->rows) || (editor->tree[args->at].kind != REDDO2D_TREE_ANIMATION))
    {
        return 0;
    }
    unsigned int ordinal = 0u;
    for (unsigned int at = 0u; at < args->at; at += 1u)
    {
        // a row is an animation or not, and so it adds 1 or 0
        ordinal += (unsigned int)(editor->tree[at].kind == REDDO2D_TREE_ANIMATION);
    }
    play_span_read(ordinal);
    editor->loop_ends[0] = REDDO2D_NONE;
    editor->loop_ends[1] = REDDO2D_NONE;
    skeleton_editor_changes_cleared();
    skeleton_editor_sheet_read();
    editor->mode = R2D_SKELETON_EDITOR_ANIMATE;
    editor->at = 0u;
    editor->playing = 0;
    skeleton_editor_frame_read();
    return editor->span.frames != 0u;
}

// The play started the way `way` at the time `now_ms`, or ended where it plays that way. A play with no loop that
// starts at its end starts again from its other end
static void play_started(int way, unsigned long long now_ms)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (editor->playing == way)
    {
        editor->playing = 0;
        return;
    }
    const unsigned int last = editor->span.frames - 1u;
    const unsigned int end = (way > 0) ? last : 0u;
    const unsigned int start = (way > 0) ? 0u : last;
    editor->at = ((editor->at == end) && !editor->loop) ? start : editor->at;
    editor->playing = way;
    skeleton_editor_frame_read();
    skeleton_editor_event_passed(now_ms);
    editor->due_ms = now_ms + play_duration();
}

int r2d_skeleton_editor_played(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if ((editor->mode != R2D_SKELETON_EDITOR_ANIMATE) || (editor->span.frames == 0u) ||
        (args->control >= R2D_SKELETON_EDITOR_CONTROLS))
    {
        return 0;
    }
    const unsigned int control = args->control;
    const int stops = (control != R2D_SKELETON_EDITOR_REVERSE) && (control != R2D_SKELETON_EDITOR_PLAY) &&
                      (control != R2D_SKELETON_EDITOR_LOOP);
    editor->playing = stops ? 0 : editor->playing;
    if ((control == R2D_SKELETON_EDITOR_PREVIOUS) || (control == R2D_SKELETON_EDITOR_NEXT))
    {
        play_stepped((control == R2D_SKELETON_EDITOR_NEXT) ? 1 : -1, 0);
        return 1;
    }
    if ((control == R2D_SKELETON_EDITOR_REVERSE) || (control == R2D_SKELETON_EDITOR_PLAY))
    {
        play_started((control == R2D_SKELETON_EDITOR_PLAY) ? 1 : -1, args->now_ms);
        return 1;
    }
    editor->loop = (control == R2D_SKELETON_EDITOR_LOOP) ? !editor->loop : editor->loop;
    editor->at = (control == R2D_SKELETON_EDITOR_FIRST) ? 0u : editor->at;
    editor->at = (control == R2D_SKELETON_EDITOR_LAST) ? (editor->span.frames - 1u) : editor->at;
    skeleton_editor_frame_read();
    return 1;
}
