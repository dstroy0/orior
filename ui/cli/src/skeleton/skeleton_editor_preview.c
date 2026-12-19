// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_preview.c: the floating Preview of the skeleton editor, as the Preview view of Spine plays a
// skeleton. The pane plays the text of the view on the tracks of an animation state (state.h). A pose bake of the text
// draws each pose of the state, and the pane shows that frame. An edit of the text begins the pose bake again, and each
// track keeps its animations by their names.
//
// A press on an animation sets it on the active track, as setAnimation of Spine does. A second press empties the
// track, as setEmptyAnimation does. Speed and Alpha change the track at once. Mix, Repeat, Hold Previous and Additive
// apply to the next animation set on the track. Track 0 shows no Alpha, Hold Previous or Additive
#include "skeleton_editor_internal.h"

#include "../../../../includes/arith/arith.h"
#include "../../../../includes/command_line/command_line_base_calls.h"
#include "../../../../includes/editor/document.h"
#include "memoria_operor/memoria_operor.h"

// the milliseconds between two steps of the play, about the rate of a display
#define PREVIEW_STEP_MS 16ULL

// The Preview: whether it is open, and its place, as the Preferences keep theirs. Then the active track, and for each
// track its sliders and its switches. Then the slider of the drag plus 1, 0 for none, and the first row of the list.
// Then come the state, its pose bake, its setup pose and its physics. Last come the key and the puts of the read text,
// and the time of the last step
typedef struct
{
    int open;
    int placed;
    float place[2];
    int held;
    float grip[2];
    unsigned int track;
    float sliders[REDDO2D_TRACKS][CLI_SKELETON_PREVIEW_SLIDERS];
    unsigned int switches[REDDO2D_TRACKS];
    unsigned int slider;
    unsigned int first;
    Reddo2dState state;
    Reddo2dSheet sheet;
    Reddo2dPose setup;
    Reddo2dPhysics physics;
    CliSheetFrame frame;
    int ready;
    char key[NAME_MAX_LEN];
    unsigned long long puts;
    unsigned long long last_ms;
    unsigned long long due_ms;
    char names[REDDO2D_TRACKS][REDDO2D_TRACK_ENTRIES][REDDO2D_CHAIN_BYTES];
} SkeletonPreview;

static SkeletonPreview s_preview;

// the sliders and the switches of each track at their start: Speed 1, Mix 0.2 seconds, Alpha 1, and Repeat on
static void preview_tracks_cleared(void)
{
    SkeletonPreview *const preview = &s_preview;
    EMBED_CALL(reddo2d_state.cleared, Reddo2dStateCfg, .state = &preview->state);
    for (unsigned int at = 0u; at < REDDO2D_TRACKS; at += 1u)
    {
        preview->sliders[at][CLI_SKELETON_PREVIEW_SPEED] = 1.0f;
        preview->sliders[at][CLI_SKELETON_PREVIEW_MIX] = 0.2f;
        preview->sliders[at][CLI_SKELETON_PREVIEW_ALPHA] = 1.0f;
        preview->switches[at] = 1u << CLI_SKELETON_PREVIEW_REPEAT;
    }
    preview->track = 0u;
    preview->first = 0u;
}

// the pose bake of the Preview ended, its cells given back
static void preview_sheet_ended(void)
{
    EMBED_CALL(reddo2d_sheet.pose_ended, Reddo2dSheetCfg, .sheet = &s_preview.sheet, .owner = g_skeleton_owner);
    s_preview.ready = 0;
}

void cli_skeleton_preview_turned(const CliSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonPreview *const preview = &s_preview;
    const int opens = !preview->open;
    if (opens && (preview->sheet.pose_bake.cell == NULL))
    {
        preview_tracks_cleared();
    }
    if (!opens)
    {
        preview_sheet_ended();
    }
    preview->open = opens;
    preview->held = 0;
    preview->slider = 0u;
    preview->last_ms = 0ULL;
}

void cli_skeleton_preview_held(const CliSkeletonEditorCfg *args)
{
    s_preview.held = s_preview.open;
    s_preview.grip[0] = args->x;
    s_preview.grip[1] = args->y;
}

int cli_skeleton_preview_placed(const CliSkeletonEditorCfg *args)
{
    if (!s_preview.held)
    {
        return 0;
    }
    s_preview.place[0] = args->x;
    s_preview.place[1] = args->y;
    s_preview.placed = 1;
    return 1;
}

void cli_skeleton_preview_tracked(const CliSkeletonEditorCfg *args)
{
    s_preview.track = (args->at < REDDO2D_TRACKS) ? args->at : s_preview.track;
}

// the animation that the track `track` plays last, REDDO2D_NONE where it is empty or mixes out
static unsigned int preview_animation(unsigned int track)
{
    const Reddo2dStateTrack *const held = &s_preview.state.tracks[track];
    return (held->count != 0u) ? held->entries[held->count - 1u].play.animation : REDDO2D_NONE;
}

int cli_skeleton_preview_animated(const CliSkeletonEditorCfg *args)
{
    SkeletonPreview *const preview = &s_preview;
    const unsigned int track = preview->track;
    if (!preview->ready)
    {
        return 0;
    }
    const double mix = (double)preview->sliders[track][CLI_SKELETON_PREVIEW_MIX];
    if (preview_animation(track) == args->at)
    {
        return EMBED_CALL(reddo2d_state.emptied, Reddo2dStateCfg, .state = &preview->state, .track = track,
                          .mix_duration = mix);
    }
    const unsigned int switches = preview->switches[track];
    // Hold Previous and Additive are not for track 0
    const unsigned int upper = (unsigned int)(track != 0u);
    return EMBED_CALL(reddo2d_state.set, Reddo2dStateCfg, .state = &preview->state,
                      .skeleton_read = &preview->sheet.skeleton, .track = track, .animation = args->at,
                      .loop = (switches >> CLI_SKELETON_PREVIEW_REPEAT) & 1u,
                      .hold_previous = upper & ((switches >> CLI_SKELETON_PREVIEW_HOLD) & 1u),
                      .additive = upper & ((switches >> CLI_SKELETON_PREVIEW_ADDITIVE) & 1u), .mix_duration = mix);
}

int cli_skeleton_preview_cleared(const CliSkeletonEditorCfg *args)
{
    SkeletonPreview *const preview = &s_preview;
    if (args->at >= REDDO2D_TRACKS)
    {
        return 0;
    }
    return EMBED_CALL(reddo2d_state.emptied, Reddo2dStateCfg, .state = &preview->state, .track = args->at,
                      .mix_duration = (double)preview->sliders[args->at][CLI_SKELETON_PREVIEW_MIX]);
}

int cli_skeleton_preview_valued(const CliSkeletonEditorCfg *args)
{
    SkeletonPreview *const preview = &s_preview;
    static const float s_most[CLI_SKELETON_PREVIEW_SLIDERS] = {CLI_SKELETON_PREVIEW_SPEED_MOST,
                                                               CLI_SKELETON_PREVIEW_MIX_MOST, 1.0f};
    if (args->at >= CLI_SKELETON_PREVIEW_SLIDERS)
    {
        return 0;
    }
    const unsigned int track = preview->track;
    const float value = arith_clamp_f32(args->place, 0.0f, s_most[args->at]);
    preview->sliders[track][args->at] = value;
    preview->state.tracks[track].speed = preview->sliders[track][CLI_SKELETON_PREVIEW_SPEED];
    preview->state.tracks[track].alpha = preview->sliders[track][CLI_SKELETON_PREVIEW_ALPHA];
    preview->slider = args->at + 1u;
    return 1;
}

void cli_skeleton_preview_switched(const CliSkeletonEditorCfg *args)
{
    SkeletonPreview *const preview = &s_preview;
    // a switch past the table changes nothing
    const unsigned int bit = (args->at < CLI_SKELETON_PREVIEW_SWITCHES) ? (1u << args->at) : 0u;
    preview->switches[preview->track] ^= bit;
}

void cli_skeleton_preview_scrolled(const CliSkeletonEditorCfg *args)
{
    SkeletonPreview *const preview = &s_preview;
    const unsigned int count = preview->ready ? preview->sheet.skeleton.count.animations : 0u;
    // a turn of the wheel is a few rows, far inside an int
    const long long first = (long long)preview->first + (long long)args->rows;
    const long long last = (count > 0u) ? (long long)(count - 1u) : 0LL;
    // the first row lies from 0 to the last animation
    preview->first = (unsigned int)((first < 0LL) ? 0LL : ((first > last) ? last : first));
}

// The name of the animation of each entry of the state kept, before the read that ends the skeleton
static void preview_names_kept(void)
{
    SkeletonPreview *const preview = &s_preview;
    for (unsigned int track = 0u; track < REDDO2D_TRACKS; track += 1u)
    {
        const Reddo2dStateTrack *const held = &preview->state.tracks[track];
        for (unsigned int entry = 0u; entry < held->count; entry += 1u)
        {
            const unsigned int animation = held->entries[entry].play.animation;
            const char *const name = (preview->ready && (animation != REDDO2D_NONE))
                                         ? preview->sheet.skeleton.animations[animation].name
                                         : "";
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = preview->names[track][entry], .src = name,
                       .cap = REDDO2D_CHAIN_BYTES);
        }
    }
}

// Each entry of the state put on the animation of its kept name in the new skeleton. An entry with no animation of
// that name plays an empty animation
static void preview_names_found(void)
{
    SkeletonPreview *const preview = &s_preview;
    const Reddo2dSkeleton *const skeleton = &preview->sheet.skeleton;
    for (unsigned int track = 0u; track < REDDO2D_TRACKS; track += 1u)
    {
        Reddo2dStateTrack *const held = &preview->state.tracks[track];
        for (unsigned int entry = 0u; entry < held->count; entry += 1u)
        {
            const char *const name = preview->names[track][entry];
            const unsigned int place = (name[0] != '\0') ? EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg,
                                                                      .skeleton_read = skeleton, .name = name)
                                                         : REDDO2D_NONE;
            const int animation =
                (place != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(place) == REDDO2D_SKELETON_ANIMATION);
            held->entries[entry].play.animation = animation ? REDDO2D_SKELETON_INDEX(place) : REDDO2D_NONE;
        }
    }
}

// The pose bake of the text of the view begun, as the pose bake of the changes begins. A text past the bound of the
// servers begins nothing, and a refusal leaves the pose bake closed
static void preview_sheet_begun(const EachTextLengthCfg *args)
{
    SkeletonPreview *const preview = &s_preview;
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = g_skeleton_editor.path, .out = folder))
    {
        folder[0] = '.';
        folder[1] = '\0';
    }
    unsigned int line = 0u;
    unsigned int step = 0u;
    if (args->length < CLI_SHEETS_TEXT)
    {
        // the length is under CLI_SHEETS_TEXT, as checked, and fits an unsigned int
        preview->ready = EMBED_CALL(reddo2d_sheet.pose_begun, Reddo2dSheetCfg, .text = args->text,
                                    .length = (unsigned int)args->length, .folder = folder, .sheet = &preview->sheet,
                                    .owner = g_skeleton_owner, .line_out = &line, .step_out = &step) == REDDO2D_READ;
    }
}

// The text of the view read again where its puts changed. The animations of the tracks go over to the new read by
// their names, and the setup pose and the physics start again
static void preview_read(void)
{
    SkeletonPreview *const preview = &s_preview;
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const int same =
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = preview->key, .other = editor->key, .cap = NAME_MAX_LEN);
    if ((preview->sheet.pose_bake.cell != NULL) && same && (preview->puts == editor->head.puts))
    {
        return;
    }
    preview_names_kept();
    preview_sheet_ended();
    preview->puts = editor->head.puts;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = preview->key, .src = editor->key, .cap = NAME_MAX_LEN);
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key, .each = preview_sheet_begun,
                     .context = NULL);
    if (!preview->ready)
    {
        return;
    }
    const Reddo2dSkeleton *const skeleton = &preview->sheet.skeleton;
    preview_names_found();
    // the place of the box of a skeleton is far inside the range of a float
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = skeleton, .pose = &preview->setup,
               .skin = REDDO2D_NONE, .x = (float)-skeleton->x, .y = (float)-skeleton->y);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &preview->physics, .val = 0u, .bytes = sizeof(Reddo2dPhysics));
    preview->first = 0u;
}

int skeleton_editor_previewed(unsigned long long now_ms)
{
    SkeletonPreview *const preview = &s_preview;
    if (!preview->open || (now_ms < preview->due_ms))
    {
        return 0;
    }
    preview_read();
    if (!preview->ready)
    {
        return 0;
    }
    // the time between two steps of a display is far inside a double
    const double delta = (preview->last_ms != 0ULL) ? ((double)(now_ms - preview->last_ms) / 1000.0) : 0.0;
    preview->last_ms = now_ms;
    preview->due_ms = now_ms + PREVIEW_STEP_MS;
    Reddo2dPose *const pose = g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_skeleton_owner);
    if (pose == NULL)
    {
        return 0;
    }
    EMBED_CALL(reddo2d_state.stepped, Reddo2dStateCfg, .state = &preview->state, .delta = delta);
    EMBED_CALL(reddo2d_state.applied, Reddo2dStateCfg, .state = &preview->state, .pose_read = &preview->setup,
               .pose = pose, .physics = &preview->physics);
    unsigned int line = 0u;
    (void)EMBED_CALL(reddo2d_sheet.posed, Reddo2dSheetCfg, .sheet = &preview->sheet, .pose_read = pose,
                     .line_out = &line);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    const Reddo2dPoseBake *const pose_bake = &preview->sheet.pose_bake;
    // a frame is inside a page, and each of its sides is far inside an int
    preview->frame =
        (CliSheetFrame){.page = SKELETON_EDITOR_PREVIEW_PAGE,
                        .x = pose_bake->box[0],
                        .y = pose_bake->box[1],
                        .width = pose_bake->box[2],
                        .height = pose_bake->box[3],
                        .offset_x = (embed_i32)pose_bake->box[0],
                        .offset_y = (embed_i32)(pose_bake->frame.height - pose_bake->box[1] - pose_bake->box[3])};
    return 1;
}

unsigned long long skeleton_editor_preview_deadline(void)
{
    return s_preview.open ? s_preview.due_ms : 0ULL;
}

void skeleton_editor_preview_closed(void)
{
    preview_sheet_ended();
    s_preview.open = 0;
    s_preview.held = 0;
    s_preview.slider = 0u;
    s_preview.key[0] = '\0';
}

void skeleton_editor_preview_released(void)
{
    s_preview.held = 0;
    s_preview.slider = 0u;
}

int skeleton_editor_preview_row(const CliPreviewImageCfg *args)
{
    const Raster *const frame = &s_preview.sheet.pose_bake.frame;
    const int inside = s_preview.ready && (args->y < frame->height) && (args->x <= frame->width) &&
                       (args->width <= (frame->width - args->x));
    if (inside)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->out,
                   .src = frame->pixels + ((size_t)args->y * frame->width) + args->x,
                   .bytes = (size_t)args->width * sizeof(Color));
    }
    return inside;
}

void skeleton_editor_preview_shown(CliSkeletonPreviewShown *shown)
{
    const SkeletonPreview *const preview = &s_preview;
    const Reddo2dSkeleton *const skeleton = &preview->sheet.skeleton;
    *shown = (CliSkeletonPreviewShown){
        .open = preview->open,
        .placed = preview->placed,
        .place = {preview->place[0], preview->place[1]},
        .held = preview->held,
        .grip = {preview->grip[0], preview->grip[1]},
        .track = preview->track,
        .slider = preview->slider,
        .first = preview->first,
        .ready = preview->ready,
        .list = preview->ready ? skeleton->animations : NULL,
        .list_count = preview->ready ? skeleton->count.animations : 0u,
        .frame = preview->frame,
        // the size of the box of a skeleton is far inside the range of a float
        .size = {preview->ready ? (float)skeleton->width : 0.0f, preview->ready ? (float)skeleton->height : 0.0f}};
    for (unsigned int at = 0u; at < REDDO2D_TRACKS; at += 1u)
    {
        shown->animations[at] = preview_animation(at);
        shown->switches[at] = preview->switches[at];
        for (unsigned int slider = 0u; slider < CLI_SKELETON_PREVIEW_SLIDERS; slider += 1u)
        {
            shown->sliders[at][slider] = preview->sliders[at][slider];
        }
    }
}
