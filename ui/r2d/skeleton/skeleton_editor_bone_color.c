// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_bone_color.c: Icon and Color of the selected bones, the colors of the picked `slot`, and the panes
// that change them. The picker of a color has a square of the saturation and the value, and a bar of the hue. The color
// of a `slot` has a bar of the alpha too. A field under them has the hex digits. A drag in the picker is one step of
// undo.
//
// The picker keeps its own hue, saturation and value. A gray has no hue, and thus the bar keeps its hue there. A color
// of the bone that the three numbers do not give puts new numbers
#include "skeleton_editor_internal.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "memoria_operor/memoria_operor.h"

// the digits of a color, and the bytes of its word with the alpha and its end
#define COLOR_DIGITS 6u
#define COLOR_DIGITS_ALPHA 8u
#define COLOR_BYTES 16u

// The open pane, one of R2D_SKELETON_BONE_PANE_*. Then come the hue, the saturation and the value of the picker, each
// from 0 to 1, and its alpha as a byte. Then come the part that a press holds, REDDO2D_NONE for none, and whether the
// drag wrote the text
typedef struct
{
    unsigned int pane;
    float hue;
    float saturation;
    float value;
    unsigned int alpha;
    unsigned int held;
    int written;
} BoneColor;

static BoneColor s_color = {.held = REDDO2D_NONE};
// the digits of the color on show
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

// 1 where the open pane is a picker
static int color_picking(void)
{
    return (s_color.pane == R2D_SKELETON_BONE_PANE_COLOR) || (s_color.pane == R2D_SKELETON_BONE_PANE_SLOT) ||
           (s_color.pane == R2D_SKELETON_BONE_PANE_DARK);
}

// The digits of the color 0xRRGGBB and the alpha `alpha` into `text`, R2D_SKELETON_FIELD_BYTES bytes. A picker with no
// alpha gives six digits
static void color_digits(unsigned int color, unsigned int alpha, char *text)
{
    const int alphas = s_color.pane == R2D_SKELETON_BONE_PANE_SLOT;
    VerbaLinea line = mmgr_line_over(text, R2D_SKELETON_FIELD_BYTES);
    mmgr_line_hex(&line, alphas ? ((color << 8u) | alpha) : color, skeleton_editor_bone_color_digits());
    (void)mmgr_line_finish(&line);
}

// The color 0xRRGGBB and the alpha `alpha` given to the owner of the open picker. A bone and a dark color take no alpha
static int color_put(unsigned int color, unsigned int alpha, unsigned int drag)
{
    if (s_color.pane != R2D_SKELETON_BONE_PANE_COLOR)
    {
        const int dark = s_color.pane == R2D_SKELETON_BONE_PANE_DARK;
        return skeleton_editor_slot_colored(dark ? color : ((color << 8u) | alpha), dark, drag);
    }
    char digits[R2D_SKELETON_FIELD_BYTES];
    color_digits(color, alpha, digits);
    char word[COLOR_BYTES];
    VerbaLinea line = mmgr_line_over(word, sizeof(word));
    (void)mmgr_line_put_n(&line, digits, COLOR_DIGITS);
    mmgr_line_put(&line, "ff");
    (void)mmgr_line_finish(&line);
    const int plain = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word, .other = "989898ff", .cap = sizeof(word));
    // the gray of Spine is the default, and has no key
    return skeleton_editor_bone_key_put("color", plain ? NULL : word, drag);
}

void skeleton_editor_picker_shown(const R2dSkeletonBoneShown *bone, const R2dSkeletonSlotShown *slot,
                                  R2dSkeletonPickerShown *shown_out)
{
    *shown_out = (R2dSkeletonPickerShown){.pane = R2D_SKELETON_BONE_PANE_NONE, .held = REDDO2D_NONE};
    // a pane goes with its button
    const int offers[R2D_SKELETON_BONE_PANE_BLEND + 1u] = {
        [R2D_SKELETON_BONE_PANE_ICON] = bone->offered,
        [R2D_SKELETON_BONE_PANE_COLOR] = bone->offered,
        [R2D_SKELETON_BONE_PANE_SLOT] = slot->offered,
        [R2D_SKELETON_BONE_PANE_DARK] = slot->offered && slot->tinted,
        [R2D_SKELETON_BONE_PANE_BLEND] = slot->offered && !slot->locked};
    s_color.pane = offers[s_color.pane] ? s_color.pane : R2D_SKELETON_BONE_PANE_NONE;
    shown_out->pane = s_color.pane;
    if (!color_picking())
    {
        return;
    }
    const unsigned int light = (s_color.pane == R2D_SKELETON_BONE_PANE_SLOT) ? slot->color : bone->color;
    const unsigned int color = (s_color.pane == R2D_SKELETON_BONE_PANE_DARK) ? slot->dark : (light >> 8u);
    color_followed(color);
    s_color.alpha = (s_color.pane == R2D_SKELETON_BONE_PANE_SLOT) ? (light & 0xffu) : 0xffu;
    color_digits(color, s_color.alpha, s_color_text);
    shown_out->alphas = s_color.pane == R2D_SKELETON_BONE_PANE_SLOT;
    shown_out->text = s_color_text;
    shown_out->hue = s_color.hue;
    shown_out->saturation = s_color.saturation;
    shown_out->value = s_color.value;
    // a byte fits a float
    shown_out->alpha = (float)s_color.alpha / 255.0f;
    shown_out->held = s_color.held;
}

const char *skeleton_editor_bone_color_text(void)
{
    return color_picking() ? s_color_text : NULL;
}

unsigned int skeleton_editor_bone_color_digits(void)
{
    return (s_color.pane == R2D_SKELETON_BONE_PANE_SLOT) ? COLOR_DIGITS_ALPHA : COLOR_DIGITS;
}

int skeleton_editor_bone_color_typed(const char *text, unsigned long long length)
{
    const unsigned long long digits =
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = length, .other = R2D_SKELETON_COLOR_DIGITS);
    const int alphas = (length == COLOR_DIGITS_ALPHA) && (length == skeleton_editor_bone_color_digits());
    double number = 0.0;
    // the length is a few digits, far inside an unsigned int
    const StatementWord word = {.text = text, .length = (unsigned int)length};
    if (!color_picking() || (digits != length) || !((length == COLOR_DIGITS) || alphas) ||
        (statement_color(word, word.length, &number) != REDDO2D_READ))
    {
        return 0;
    }
    // eight hex digits fit an unsigned int. Six digits keep the alpha
    const unsigned int color = (unsigned int)number;
    return color_put(alphas ? (color >> 8u) : color, alphas ? (color & 0xffu) : s_color.alpha, VIEW_DRAG_NONE);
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
    const unsigned int alpha = s_color.alpha;
    if (s_color.held == R2D_SKELETON_BONE_COLOR_ALPHA)
    {
        // a share from 0 to 1 gives a byte. The top of the bar is a whole alpha
        s_color.alpha = (unsigned int)arith_round_f32((1.0f - down) * 255.0f);
    }
    else if (s_color.held == R2D_SKELETON_BONE_COLOR_HUE)
    {
        s_color.hue = down;
    }
    else
    {
        s_color.saturation = across;
        s_color.value = 1.0f - down;
    }
    const unsigned int color = color_now();
    if ((color == before) && (s_color.alpha == alpha))
    {
        return 0;
    }
    const int changed = color_put(color, s_color.alpha, s_color.written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    s_color.written = s_color.written || changed;
    return changed;
}

void skeleton_editor_bone_color_released(void)
{
    s_color.held = REDDO2D_NONE;
}
