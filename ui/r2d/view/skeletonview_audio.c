// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_audio.c: the floating Audio pane of the skeleton view (skeletonview_panes.c), as the Audio view of
// Spine. It has the controls, the zoom and the ruler of the Timeline pane. A list shows each audio event key of the
// active animation in a color of its own. The plot under the ruler shows the wave of its sound from the key on.
//
// A press on a key of the list shows its frame and dims the other waves. A second press on it lights them again. The
// slider sets the volume of all sounds, and the button beside it mutes them. A press on the plot scrubs, as one on the
// ruler does. The select box under the slider shows the output, and its press puts the outputs of the system into the
// list
#include "skeletonview_internal.h"

#include "../../../includes/base/arith/arith.h"

// the width of the pane at the scale 1
#define AUDIO_VIEW_WIDTH 640
// the turn of the hue from one key to the next, the golden ratio, and the hue of the first key
#define AUDIO_VIEW_TURN 0.618034f
#define AUDIO_VIEW_HUE 0.3f
#define AUDIO_VIEW_SATURATION 0.8f

// the color of the key `key`, far from that of the key before it
static Color audio_color(unsigned int key)
{
    // a key is one of R2D_SKELETON_AUDIO_KEYS, and a float holds its place
    const float turned = AUDIO_VIEW_HUE + ((float)key * AUDIO_VIEW_TURN);
    const R2dSkeletonColorPick pick = {
        .hue = turned - arith_floor_f32(turned), .saturation = AUDIO_VIEW_SATURATION, .value = 1.0f, .alpha = 255u};
    return 0xff000000u | EMBED_CALL(r2d_skeleton_color.rgb, R2dSkeletonColorCfg, .pick = pick);
}

// the color `color` with the share `share` of 256 of its strength, the rest from `ground`
static Color audio_dimmed(Color color, Color ground, unsigned int share)
{
    // each sum of two bytes by 256 parts stays inside its 16 bits
    const unsigned int rest = 256u - share;
    const unsigned int even = (((color & 0xff00ffu) * share) + ((ground & 0xff00ffu) * rest)) >> 8u;
    const unsigned int odd = (((color >> 8u) & 0xffu) * share) + (((ground >> 8u) & 0xffu) * rest);
    return 0xff000000u | (even & 0xff00ffu) | (odd & 0xff00u);
}

void skeletonview_audio_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    Rect *const parts = args->laid_out->panes[R2D_SKELETON_PANE_AUDIO];
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int width = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = AUDIO_VIEW_WIDTH);
    const int high = bar - (2 * gap);
    // the rows of the list are a few, far inside an int
    const int listed = (int)R2D_SKELETON_AUDIO_ROWS * high;
    const Rect content = EMBED_CALL(skeletonview_pane_framed, SkeletonviewCtx, .work = work, .shown = args->shown,
                                    .laid_out = args->laid_out, .at = R2D_SKELETON_PANE_AUDIO,
                                    .rect = {0, 0, width, (4 * high) + listed + (4 * gap)});
    EMBED_CALL(skeletonview_ruled_laid, SkeletonviewCtx, .work = work, .laid_out = args->laid_out,
               .at = R2D_SKELETON_PANE_AUDIO, .rect = content);
    const Rect keys = parts[R2D_SKELETONVIEW_TIMELINE_KEYS];
    const int across = keys.x + keys.width - content.x;
    int row = content.y + high + gap;
    for (unsigned int at = 0u; at < R2D_SKELETON_AUDIO_ROWS; at += 1u)
    {
        parts[R2D_SKELETONVIEW_AUDIO_ROW + at] = (Rect){content.x, row, across, high};
        row += high;
    }
    row += gap;
    parts[R2D_SKELETONVIEW_AUDIO_VOLUME] = (Rect){content.x, row, across - high - gap, high};
    parts[R2D_SKELETONVIEW_AUDIO_MUTE] = (Rect){keys.x, row, high, high};
    parts[R2D_SKELETONVIEW_AUDIO_OUTPUT] = (Rect){content.x, row + high + gap, across, high};
}

// the volume at the place of the pointer on the slider
static void audio_slid(const SkeletonviewCtx *args)
{
    const Rect rect = args->laid->panes[R2D_SKELETON_PANE_AUDIO][R2D_SKELETONVIEW_AUDIO_VOLUME];
    // a share of 100 is 100 at most
    const float volume = skeletonview_slider_share(rect, args->work->x) * (float)R2D_SKELETON_AUDIO_VOLUME_MOST;
    EMBED_CALL(r2d_skeleton_audio.slid, R2dSkeletonAudioCfg, .volume = (unsigned int)arith_round_f32(volume));
}

unsigned int skeletonview_audio_press(const SkeletonviewCtx *args)
{
    const R2dSkeletonAudioShown *const audio = &args->shown->audio;
    const unsigned int part = args->at;
    if (part == R2D_SKELETONVIEW_AUDIO_MUTE)
    {
        EMBED_CALL(r2d_skeleton_audio.loudness, R2dSkeletonAudioCfg, .volume = audio->volume,
                   .muted = (audio->muted != 0u) ? 0u : 1u);
    }
    else if (part == R2D_SKELETONVIEW_AUDIO_VOLUME)
    {
        audio_slid(args);
    }
    else if (part == R2D_SKELETONVIEW_AUDIO_OUTPUT)
    {
        EMBED_CALL(r2d_skeleton_audio.choosing, R2dSkeletonAudioCfg, .event = 0u);
    }
    else if ((part >= R2D_SKELETONVIEW_AUDIO_ROW) && audio->choosing)
    {
        EMBED_CALL(r2d_skeleton_audio.chosen, R2dSkeletonAudioCfg,
                   .row = audio->output_first + (part - R2D_SKELETONVIEW_AUDIO_ROW));
    }
    else if (part >= R2D_SKELETONVIEW_AUDIO_ROW)
    {
        const unsigned int key = EMBED_CALL(r2d_skeleton_audio.picked, R2dSkeletonAudioCfg,
                                            .row = audio->first + (part - R2D_SKELETONVIEW_AUDIO_ROW));
        if (key != REDDO2D_NONE)
        {
            const unsigned int place = audio->keys[key].place;
            (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = place / REDDO2D_DOPESHEET_PARTS,
                             .part = place % REDDO2D_DOPESHEET_PARTS);
        }
    }
    else
    {
        return EMBED_CALL(skeletonview_ruled_press, SkeletonviewCtx, .work = args->work, .shown = args->shown,
                          .laid = args->laid, .at = part, .lit = R2D_SKELETON_PANE_AUDIO);
    }
    return WORK_TAKEN;
}

unsigned int skeletonview_audio_right_press(const SkeletonviewCtx *args)
{
    return EMBED_CALL(skeletonview_ruled_right_press, SkeletonviewCtx, .work = args->work, .shown = args->shown,
                      .laid = args->laid, .at = R2D_SKELETON_PANE_AUDIO);
}

int skeletonview_audio_wheel(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Rect row = args->laid->panes[R2D_SKELETON_PANE_AUDIO][R2D_SKELETONVIEW_AUDIO_ROW];
    // the rows of the list are a few, far inside an int
    const Rect list = {row.x, row.y, row.width, row.height * (int)R2D_SKELETON_AUDIO_ROWS};
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = list, .x = work->x, .y = work->y))
    {
        EMBED_CALL(r2d_skeleton_audio.scrolled, R2dSkeletonAudioCfg, .rows = work->rows);
        return 1;
    }
    return EMBED_CALL(skeletonview_ruled_wheel, SkeletonviewCtx, .work = work, .shown = args->shown, .laid = args->laid,
                      .at = R2D_SKELETON_PANE_AUDIO);
}

int skeletonview_audio_dragged(const SkeletonviewCtx *args)
{
    if (args->shown->audio.held)
    {
        audio_slid(args);
        return 1;
    }
    return EMBED_CALL(skeletonview_ruled_dragged, SkeletonviewCtx, .work = args->work, .shown = args->shown,
                      .laid = args->laid, .at = R2D_SKELETON_PANE_AUDIO);
}

// The list: a square in the color of each key, and the name of its event. The chosen key stands on the ground of the
// selection
static void audio_list_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonAudioShown *const audio = &args->shown->audio;
    const Rect *const parts = args->laid->panes[R2D_SKELETON_PANE_AUDIO];
    for (unsigned int at = 0u; (at < R2D_SKELETON_AUDIO_ROWS) && ((audio->first + at) < audio->row_count); at += 1u)
    {
        const unsigned int key = audio->rows[audio->first + at];
        const Rect row = parts[R2D_SKELETONVIEW_AUDIO_ROW + at];
        const int side = row.height / 2;
        const int inset = (row.height - side) / 2;
        const Rect name = {row.x + row.height, row.y, row.width - row.height, row.height};
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
                   .rect = (Rect){row.x + inset, row.y + inset, side, side}, .color = audio_color(key));
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = name, .text = audio->keys[key].name,
                   .lit = (key == audio->chosen) ? 1ULL : 0ULL);
    }
}

// The outputs of the system in the list, on the ground of an open field. The chosen one stands on the ground of the
// selection. Then the select box with the name of the chosen one
static void audio_outputs_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonAudioShown *const audio = &args->shown->audio;
    const Rect *const parts = args->laid->panes[R2D_SKELETON_PANE_AUDIO];
    // the first one is the default, and it shows for an output that the system has no more
    const char *named = audio->outputs[0].name;
    for (unsigned int at = 0u; at < audio->output_count; at += 1u)
    {
        const AudioOutput *const output = &audio->outputs[at];
        const int own = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = output->id, .other = audio->output,
                                   .cap = AUDIO_OUTPUT_BYTES);
        named = own ? output->name : named;
        const unsigned int row = at - audio->output_first;
        if (!audio->choosing || (at < audio->output_first) || (row >= R2D_SKELETON_AUDIO_ROWS))
        {
            continue;
        }
        const Rect rect = parts[R2D_SKELETONVIEW_AUDIO_ROW + row];
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = rect, .color = work->palette->well);
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = rect, .text = output->name,
                   .lit = own ? 1ULL : 0ULL);
    }
    EMBED_CALL(skeletonview_box_draw, SkeletonviewCtx, .work = work, .rect = parts[R2D_SKELETONVIEW_AUDIO_OUTPUT],
               .text = named, .length = EMBED_CALL(skeletonview_word_length, SkeletonviewCtx, .text = named));
}

// The wave of the key `at` in the plot `rect` of the ruler `laid`. The foot of the plot is silence, and a full sample
// at the volume of the key goes to its top
static void audio_wave_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonAudioShown *const audio = &args->shown->audio;
    const R2dSkeletonAudioKey *const key = &audio->keys[args->at];
    const Rect plot = args->rect;
    // a place in parts of a frame is a few hundred thousand at most, inside the places of a float
    const float place = (float)key->place / (float)REDDO2D_DOPESHEET_PARTS;
    const int start = EMBED_CALL(skeletonview_sheet_place_x, SkeletonviewCtx, .laid = args->laid, .place = place);
    const double across = (double)AUDIO_RATE / (audio->fps * (double)args->laid->step);
    const double frames = (double)audio->sounds[key->sound].count;
    const float loud = (float)key->gain / (float)AUDIO_GAIN_ONE;
    const Color ground = work->palette->well;
    const int dims = (audio->chosen != REDDO2D_NONE) && (audio->chosen != args->at);
    const Color line = audio_dimmed(audio_color(args->at), ground, dims ? 72u : 256u);
    const Color body = audio_dimmed(line, ground, 112u);
    const int foot = plot.y + plot.height;
    int before = 0;
    for (int x = (start > plot.x) ? start : plot.x; x < (plot.x + plot.width); x += 1)
    {
        const double from = (double)(x - start) * across;
        if (from >= frames)
        {
            break;
        }
        // the frames of a sound are AUDIO_FRAMES_MOST at most, and an unsigned int holds each place
        const unsigned int first = (unsigned int)from;
        const unsigned int last = (unsigned int)(((from + across) < frames) ? (from + across) : frames);
        const float peak =
            EMBED_CALL(r2d_skeleton_audio.peak, R2dSkeletonAudioCfg, .sound = key->sound, .from = first, .to = last);
        // the height of the plot is a few hundred pixels
        const int high = (int)(arith_min_f32(arith_abs_f32(peak * loud), 1.0f) * (float)(plot.height - 1));
        const int low = (high < before) ? high : before;
        const int top = (high > before) ? high : before;
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = (Rect){x, foot - high, 1, high},
                   .color = body);
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
                   .rect = (Rect){x, foot - top - 1, 1, top - low + 1}, .color = line);
        before = high;
    }
}

// the lines of the numbered frames down the plot `rect`
static void audio_grid_draw(const SkeletonviewCtx *args)
{
    const Rect plot = args->rect;
    const unsigned int step = skeletonview_sheet_step(args);
    // the first column on show is not negative and is a few thousand at most, inside an unsigned int
    const unsigned int first = (unsigned int)arith_floor_f32(args->laid->from);
    for (unsigned int frame = first - (first % step); frame <= R2D_SKELETON_FRAMES_MOST; frame += step)
    {
        const int x = EMBED_CALL(skeletonview_sheet_frame_x, SkeletonviewCtx, .laid = args->laid, .at = frame);
        if (x >= (plot.x + plot.width))
        {
            break;
        }
        const Rect line = {x, plot.y, (x >= plot.x) ? 1 : 0, plot.height};
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = args->work, .rect = line,
                   .color = args->work->palette->line);
    }
}

void skeletonview_audio_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonEditorShown *const shown = args->shown;
    const R2dSkeletonAudioShown *const audio = &shown->audio;
    const Rect *const parts = args->laid->panes[R2D_SKELETON_PANE_AUDIO];
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const Rect whole = parts[R2D_SKELETONVIEW_TIMELINE_RULER];
    const int head = (2 * parts[R2D_SKELETONVIEW_TIMELINE_KEYS].height) + gap;
    EMBED_CALL(skeletonview_ruled_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = args->laid,
               .at = R2D_SKELETON_PANE_AUDIO, .pixels = head);
    char number[R2D_SKELETON_FIELD_BYTES];
    VerbaLinea line = mmgr_line_over(number, EMBED_SIZEOF(number));
    mmgr_line_decimal(&line, audio->volume, 1u);
    // the volume is 100 at most
    const SkeletonviewSlider slider = {.rect = parts[R2D_SKELETONVIEW_AUDIO_VOLUME],
                                       .text = number,
                                       .length = line.at,
                                       .share = (float)audio->volume / (float)R2D_SKELETON_AUDIO_VOLUME_MOST,
                                       .held = audio->held,
                                       .shown = shown,
                                       .word = 0u,
                                       .field = R2D_SKELETON_SLIDER(R2D_SKELETON_PANE_AUDIO, 0u)};
    skeletonview_slider_draw(work, &slider);
    EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work, .rect = parts[R2D_SKELETONVIEW_AUDIO_MUTE],
               .text = "mute", .lit = (audio->muted != 0u) ? 1ULL : 0ULL);
    audio_outputs_draw(args);
    if ((shown->mode != R2D_SKELETON_EDITOR_ANIMATE) || (shown->frames == 0u))
    {
        return;
    }
    if (!audio->choosing)
    {
        audio_list_draw(args);
    }
    const Rect plot = {whole.x, whole.y + head, whole.width, whole.height - head};
    if ((plot.width <= 0) || (audio->fps <= 0.0))
    {
        return;
    }
    SkeletonviewLaid port = {0};
    EMBED_CALL(skeletonview_ruled_port, SkeletonviewCtx, .shown = shown, .laid = args->laid, .laid_out = &port,
               .at = R2D_SKELETON_PANE_AUDIO);
    EMBED_CALL(audio_grid_draw, SkeletonviewCtx, .work = work, .laid = &port, .rect = plot);
    for (unsigned int row = 0u; row < audio->row_count; row += 1u)
    {
        EMBED_CALL(audio_wave_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = &port, .rect = plot,
                   .at = audio->rows[row]);
    }
    const int now = EMBED_CALL(skeletonview_sheet_place_x, SkeletonviewCtx, .laid = &port, .place = shown->moment);
    const int seen = (now >= plot.x) && (now < (plot.x + plot.width));
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = (Rect){now, plot.y, seen ? 1 : 0, plot.height},
               .color = work->palette->signal);
}
