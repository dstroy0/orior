// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_bone_color.c: Icon and Color of the selected bones, and the panes that change them. The picker of a
// color has a square of the saturation and the value, and a bar of the hue. A field under them has six hex digits. A
// drag in the picker is one step of undo.
//
// The picker keeps its own hue, saturation and value. A gray has no hue, and thus the bar keeps its hue there. A color
// of the bone that the three numbers do not give puts new numbers
#include "skeleton_editor_internal.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/editor/view.h"
#include "memoria_operor/memoria_operor.h"

// the digits of a color, and the bytes of its word with the alpha and its end
#define COLOR_DIGITS 6u
#define COLOR_BYTES 16u

// The open pane, one of R2D_SKELETON_BONE_PANE_*. Then come the hue, the saturation and the value of the picker, each
// from 0 to 1. Then come the part that a press holds, REDDO2D_NONE for none, and whether the drag wrote the text
typedef struct
{
    unsigned int pane;
    float hue;
    float saturation;
    float value;
    unsigned int held;
    int written;
} BoneColor;

static BoneColor s_color = {.held = REDDO2D_NONE};
// the six digits of the color on show
static char s_color_text[R2D_SKELETON_FIELD_BYTES];

unsigned int r2d_skeleton_bone_color_made(const R2dSkeletonEditorCfg *args)
{
    // the hue `place` turns through six parts, and each channel is a ramp of it with its own start
    static const float s_starts[3] = {5.0f, 3.0f, 1.0f};
    unsigned int color = 0u;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        const float turned = s_starts[at] + (args->place * 6.0f);
        const float part = turned - (arith_floor_f32(turned / 6.0f) * 6.0f);
        const float ramp = arith_max_f32(arith_min_f32(arith_min_f32(part, 4.0f - part), 1.0f), 0.0f);
        const float share = args->y - (args->y * args->x * ramp);
        // a share from 0 to 1 gives a byte
        color = (color << 8u) | (unsigned int)arith_round_f32(share * 255.0f);
    }
    return color;
}

// the color 0xRRGGBB of the numbers of the picker
static unsigned int color_now(void)
{
    return EMBED_CALL(r2d_skeleton_bone_color_made, R2dSkeletonEditorCfg, .place = s_color.hue, .x = s_color.saturation,
                      .y = s_color.value);
}

// the numbers of the picker from the color 0xRRGGBB. A gray keeps the hue
static void color_followed(unsigned int color)
{
    if (color_now() == color)
    {
        return;
    }
    // a byte fits a float
    const float red = (float)((color >> 16u) & 0xffu) / 255.0f;
    const float green = (float)((color >> 8u) & 0xffu) / 255.0f;
    const float blue = (float)(color & 0xffu) / 255.0f;
    const float most = arith_max_f32(arith_max_f32(red, green), blue);
    const float range = most - arith_min_f32(arith_min_f32(red, green), blue);
    s_color.value = most;
    s_color.saturation = (most > 0.0f) ? (range / most) : 0.0f;
    if (range > 0.0f)
    {
        const float late = (most == green) ? (2.0f + ((blue - red) / range)) : (4.0f + ((red - green) / range));
        const float part = (most == red) ? ((green - blue) / range) : late;
        s_color.hue = ((part < 0.0f) ? (part + 6.0f) : part) / 6.0f;
    }
}

// the six digits `digits` as the color of each selected bone, with a whole alpha
static int color_put(const char *digits, unsigned int drag)
{
    char word[COLOR_BYTES];
    VerbaLinea line = mmgr_line_over(word, sizeof(word));
    (void)mmgr_line_put_n(&line, digits, COLOR_DIGITS);
    mmgr_line_put(&line, "ff");
    (void)mmgr_line_finish(&line);
    const int plain = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word, .other = "989898ff", .cap = sizeof(word));
    // the gray of Spine is the default, and has no key
    return skeleton_editor_bone_key_put("color", plain ? NULL : word, drag);
}

// the digits of the color 0xRRGGBB into `text`, R2D_SKELETON_FIELD_BYTES bytes
static void color_digits(unsigned int color, char *text)
{
    VerbaLinea line = mmgr_line_over(text, R2D_SKELETON_FIELD_BYTES);
    mmgr_line_hex(&line, color, COLOR_DIGITS);
    (void)mmgr_line_finish(&line);
}

void skeleton_editor_bone_color_shown(R2dSkeletonBoneShown *shown_out)
{
    if (!shown_out->offered)
    {
        s_color.pane = R2D_SKELETON_BONE_PANE_NONE;
        return;
    }
    const unsigned int color = shown_out->color >> 8u;
    color_followed(color);
    color_digits(color, s_color_text);
    shown_out->pane = s_color.pane;
    shown_out->color_text = s_color_text;
    shown_out->hue = s_color.hue;
    shown_out->saturation = s_color.saturation;
    shown_out->value = s_color.value;
    shown_out->held = s_color.held;
}

const char *skeleton_editor_bone_color_text(void)
{
    R2dSkeletonBoneShown shown;
    skeleton_editor_bone_keys_shown(&shown);
    return shown.offered ? s_color_text : NULL;
}

int skeleton_editor_bone_color_typed(const char *text, unsigned long long length)
{
    const unsigned long long digits =
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = length, .other = R2D_SKELETON_COLOR_DIGITS);
    return (length == COLOR_DIGITS) && (digits == length) && color_put(text, VIEW_DRAG_NONE);
}

void r2d_skeleton_bone_color_opened(const R2dSkeletonEditorCfg *args)
{
    // a second press on the button of the open pane closes it
    s_color.pane = (args->at == s_color.pane) ? R2D_SKELETON_BONE_PANE_NONE : args->at;
}

int r2d_skeleton_bone_color_iconed(const R2dSkeletonEditorCfg *args)
{
    s_color.pane = R2D_SKELETON_BONE_PANE_NONE;
    return skeleton_editor_bone_key_put("icon", (args->name[0] != '\0') ? args->name : NULL, VIEW_DRAG_NONE);
}

void r2d_skeleton_bone_color_pressed(const R2dSkeletonEditorCfg *args)
{
    s_color.held = args->at;
    s_color.written = 0;
}

int r2d_skeleton_bone_color_held(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    return s_color.held != REDDO2D_NONE;
}

int r2d_skeleton_bone_color_dragged(const R2dSkeletonEditorCfg *args)
{
    const float across = arith_max_f32(arith_min_f32(args->x, 1.0f), 0.0f);
    const float down = arith_max_f32(arith_min_f32(args->y, 1.0f), 0.0f);
    const unsigned int before = color_now();
    if (s_color.held == R2D_SKELETON_BONE_COLOR_HUE)
    {
        s_color.hue = down;
    }
    else
    {
        s_color.saturation = across;
        s_color.value = 1.0f - down;
    }
    const unsigned int color = color_now();
    if (color == before)
    {
        return 0;
    }
    char digits[R2D_SKELETON_FIELD_BYTES];
    color_digits(color, digits);
    const int changed = color_put(digits, s_color.written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    s_color.written = s_color.written || changed;
    return changed;
}

void skeleton_editor_bone_color_released(void)
{
    s_color.held = REDDO2D_NONE;
}
