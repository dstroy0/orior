// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scene_gui.c: the texts and the health bars of the draw of the GUI, in the pixels of the window. Before the compose
// of the view, the lay puts each glyph and each bar of one frame at its place. Where they
// differ from the last frame, it gives the box of both frames, and the caller marks that box dirty. The show draws the
// laid bars and texts over the window after the view scales into it, inside the dirty box alone. The bake of the
// glyphs is in scene_text.c
#include "scene.h"

// the farthest place of a text in the window, in pixels, which keeps each place inside 16.16
#define GUI_REACH 16384

// A lay of the texts of one frame. It holds the scene, the world and the compositor. Then it holds the whole scale of
// the view in the window and the top left of the view in the window. Last, it holds the count of the texts that do not
// fit
typedef struct
{
    Reddo2dScene *scene;
    const Reddo2dWorld *world;
    const GuiCompositor *compositor;
    embed_i32 scale;
    embed_i32 left;
    embed_i32 top;
    unsigned int refused;
} GuiLay;

// The place in 16.16 in the window of the place `value` of the view in 16.16, at the scale `scale` from the origin
// `origin` of the view in the window. The place keeps inside GUI_REACH
static embed_i32 gui_placed(embed_i32 value, embed_i32 scale, embed_i32 origin)
{
    // a whole place of the view times a whole scale fits 64 bits, and the reach keeps the result inside 16.16
    const embed_i64 place = ((embed_i64)(value >> REDDO2D_FIXED_SHIFT) * scale) + origin;
    const embed_i64 kept = (place < -GUI_REACH) ? -GUI_REACH : ((place > GUI_REACH) ? GUI_REACH : place);
    return REDDO2D_FIXED((embed_i32)kept);
}

// The figures of the value `value` in 16.16 into `figures`, as places in the figures of the scene, as GameMaker writes
// a number. A whole value has no point, and any other has two figures after its point, rounded. The answer is the count
static unsigned int gui_figures(embed_i32 value, unsigned int *figures)
{
    const unsigned int below = (value < 0) ? 1u : 0u;
    // the size of a value of 32 bits fits 64 bits with its sign turned
    const embed_u64 size = below ? (embed_u64)(-(embed_i64)value) : (embed_u64)value;
    const embed_u64 hundredths = ((size * 100ULL) + 32768ULL) >> 16u;
    figures[0] = 10u;
    unsigned int digits = 1u;
    for (embed_u64 rest = hundredths / 1000ULL; rest != 0ULL; rest /= 10ULL)
    {
        digits += 1u;
    }
    embed_u64 whole = hundredths / 100ULL;
    for (unsigned int at = below + digits; at > below; at -= 1u)
    {
        // a figure is below 10
        figures[at - 1u] = (unsigned int)(whole % 10ULL);
        whole /= 10ULL;
    }
    const unsigned int count = below + digits;
    figures[count] = 11u;
    // each figure of the fraction is below 10
    figures[count + 1u] = (unsigned int)((hundredths / 10ULL) % 10ULL);
    figures[count + 2u] = (unsigned int)(hundredths % 10ULL);
    return count + ((((embed_u32)value & 0xffffu) != 0u) ? 3u : 0u);
}

// The text of the rule `rule` for the row `row`, REDDO2D_NONE for the game, laid at its place in the window. A word
// lays its run, and a variable lays its figures
static void gui_text(GuiLay *lay, unsigned int rule, unsigned int row)
{
    Reddo2dScene *const scene = lay->scene;
    const Reddo2dAction *const action = &lay->world->game->rules[rule].action;
    const embed_i32 x = gui_placed(action->value[0], lay->scale, lay->left);
    const embed_i32 y = gui_placed(action->value[1], lay->scale, lay->top);
    embed_i32 value = 0;
    // a variable whose source names no instance draws nothing
    if ((action->variable != REDDO2D_NONE) &&
        !EMBED_CALL(reddo2d_world.sourced, Reddo2dWorldCfg, .world_read = lay->world, .rule = rule, .row = row,
                    .value_out = &value))
    {
        return;
    }
    unsigned int figures[16];
    const unsigned int count =
        (action->variable == REDDO2D_NONE) ? scene->text_count[rule] : gui_figures(value, figures);
    const unsigned int first = scene->laid_glyphs_count;
    if ((scene->laid_runs == REDDO2D_TEXT_RUNS) || ((first + count) > REDDO2D_TEXT_GLYPHS))
    {
        lay->refused += 1u;
        return;
    }
    GuiCompositorGlyph *const run = &scene->laid_glyphs[first];
    const GuiCompositorGlyph *const glyphs = &scene->text_glyphs[scene->text_first[rule]];
    embed_i32 pen = x;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int word = action->variable == REDDO2D_NONE;
        const embed_u32 entry = word ? glyphs[at].entry : scene->figure_entry[figures[at]];
        run[at] = word ? (GuiCompositorGlyph){glyphs[at].x + x, glyphs[at].y + y, entry}
                       : (GuiCompositorGlyph){pen, y + scene->text_baseline, entry};
        pen += word ? 0 : scene->figure_advance[figures[at]];
    }
    scene->laid_first[scene->laid_runs] = first;
    scene->laid_count[scene->laid_runs] = count;
    scene->laid_runs += 1u;
    scene->laid_glyphs_count += count;
}

// The health bar of the rule `rule` for the row `row`, laid at its corners in the window, as GameMaker draws one. The
// back is black. The fill goes from the first corner toward the second by the amount, from 0 to 100. Its color goes
// from red at 0 to green at 100
static void gui_bar(GuiLay *lay, unsigned int rule, unsigned int row)
{
    Reddo2dScene *const scene = lay->scene;
    const Reddo2dAction *const action = &lay->world->game->rules[rule].action;
    embed_i32 amount = 0;
    if (!EMBED_CALL(reddo2d_world.sourced, Reddo2dWorldCfg, .world_read = lay->world, .rule = rule, .row = row,
                    .value_out = &amount))
    {
        return;
    }
    if (scene->laid_bars_count == REDDO2D_BARS)
    {
        lay->refused += 1u;
        return;
    }
    const embed_i32 kept = (amount < 0) ? 0 : ((amount > REDDO2D_FIXED(100)) ? REDDO2D_FIXED(100) : amount);
    // the amount in hundredths of 256, whole, as the parts of the fill and of its color take it
    const embed_i32 part = (embed_i32)(((embed_i64)kept * 256) / REDDO2D_FIXED(100));
    const embed_i32 x1 = GUI_COMPOSITOR_PIXEL(gui_placed(action->box[0], lay->scale, lay->left));
    const embed_i32 y1 = GUI_COMPOSITOR_PIXEL(gui_placed(action->box[1], lay->scale, lay->top));
    const embed_i32 x2 = GUI_COMPOSITOR_PIXEL(gui_placed(action->box[2], lay->scale, lay->left));
    const embed_i32 y2 = GUI_COMPOSITOR_PIXEL(gui_placed(action->box[3], lay->scale, lay->top));
    const embed_i32 left = (x1 < x2) ? x1 : x2;
    const embed_i32 top = (y1 < y2) ? y1 : y2;
    const embed_i32 width = ((x1 < x2) ? (x2 - x1) : (x1 - x2)) + lay->scale;
    const embed_i32 height = ((y1 < y2) ? (y2 - y1) : (y1 - y2)) + lay->scale;
    const embed_i32 filled = (width * part) / 256;
    Reddo2dSceneBar *const bar = &scene->laid_bars[scene->laid_bars_count];
    bar->back = (GuiCompositorRect){left, top, width, height};
    bar->fill = (GuiCompositorRect){(x1 <= x2) ? left : (left + width - filled), top, filled, height};
    // each part of the color is below 256
    const embed_u32 green = (embed_u32)((part > 255) ? 255 : part);
    bar->color = 0xff000000u | ((255u - green) << 16u) | (green << 8u);
    scene->laid_bars_count += 1u;
}

// the text or the health bar of each rule of the run `first` to `end` whose conditions hold for the row `row`
static void gui_texts(GuiLay *lay, unsigned int first, unsigned int end, unsigned int row)
{
    for (unsigned int rule = first; rule < end; rule += 1u)
    {
        if (!EMBED_CALL(reddo2d_world.held, Reddo2dWorldCfg, .world_read = lay->world, .rule = rule, .row = row))
        {
            continue;
        }
        if (lay->world->game->rules[rule].action.verb == REDDO2D_VERB_DRAW_HEALTHBAR)
        {
            gui_bar(lay, rule, row);
        }
        else
        {
            gui_text(lay, rule, row);
        }
    }
}

// the box that covers both `one` and `other`, where an empty box covers nothing
static GuiCompositorRect gui_joined(GuiCompositorRect one, GuiCompositorRect other)
{
    if ((one.width <= 0) || (one.height <= 0))
    {
        return other;
    }
    if ((other.width <= 0) || (other.height <= 0))
    {
        return one;
    }
    const embed_i32 left = (one.x < other.x) ? one.x : other.x;
    const embed_i32 top = (one.y < other.y) ? one.y : other.y;
    const embed_i32 right =
        ((one.x + one.width) > (other.x + other.width)) ? (one.x + one.width) : (other.x + other.width);
    const embed_i32 bottom =
        ((one.y + one.height) > (other.y + other.height)) ? (one.y + one.height) : (other.y + other.height);
    return (GuiCompositorRect){left, top, right - left, bottom - top};
}

// the part of the box `box` inside `clip`, an empty box where none
static GuiCompositorRect gui_cut(GuiCompositorRect box, GuiCompositorRect clip)
{
    const embed_i32 left = (box.x > clip.x) ? box.x : clip.x;
    const embed_i32 top = (box.y > clip.y) ? box.y : clip.y;
    const embed_i32 right = ((box.x + box.width) < (clip.x + clip.width)) ? (box.x + box.width) : (clip.x + clip.width);
    const embed_i32 bottom =
        ((box.y + box.height) < (clip.y + clip.height)) ? (box.y + box.height) : (clip.y + clip.height);
    return ((right > left) && (bottom > top)) ? (GuiCompositorRect){left, top, right - left, bottom - top}
                                              : (GuiCompositorRect){0, 0, 0, 0};
}

// The box of the laid glyphs and bars of `scene`, cut to `clip`. The digest of their pens, entries, boxes and colors
// goes into `digest`
static GuiCompositorRect gui_box(const Reddo2dScene *scene, const GuiCompositor *compositor, GuiCompositorRect clip,
                                 embed_u32 *digest)
{
    GuiCompositorRect box = {0, 0, 0, 0};
    embed_u32 fold = 2166136261u;
    for (unsigned int at = 0u; at < scene->laid_bars_count; at += 1u)
    {
        const Reddo2dSceneBar *const bar = &scene->laid_bars[at];
        box = gui_joined(box, bar->back);
        // the bits of a place go into the fold as they are
        const embed_u32 words[6] = {(embed_u32)bar->back.x,      (embed_u32)bar->back.y,     (embed_u32)bar->back.width,
                                    (embed_u32)bar->back.height, (embed_u32)bar->fill.width, bar->color};
        for (unsigned int word = 0u; word < 6u; word += 1u)
        {
            fold = (fold ^ words[word]) * 16777619u;
        }
    }
    for (unsigned int at = 0u; at < scene->laid_glyphs_count; at += 1u)
    {
        const GuiCompositorGlyph *const glyph = &scene->laid_glyphs[at];
        if (glyph->entry >= compositor->limits.glyphs_max)
        {
            continue;
        }
        const GuiCompositorGlyphEntry *const entry = &compositor->entry[glyph->entry];
        // a glyph's box is far inside an int
        const GuiCompositorRect covered = {GUI_COMPOSITOR_PIXEL(glyph->x) + entry->left,
                                           GUI_COMPOSITOR_PIXEL(glyph->y) - entry->top, (embed_i32)entry->width,
                                           (embed_i32)entry->height};
        box = gui_joined(box, covered);
        // the bits of a place go into the fold as they are
        const embed_u32 words[3] = {(embed_u32)glyph->x, (embed_u32)glyph->y, glyph->entry};
        for (unsigned int word = 0u; word < 3u; word += 1u)
        {
            fold = (fold ^ words[word]) * 16777619u;
        }
    }
    *digest = fold ^ scene->laid_runs ^ (scene->laid_bars_count << 16u);
    return gui_cut(box, clip);
}

unsigned int reddo2d_scene_laid(const Reddo2dSceneCfg *args)
{
    Reddo2dScene *const scene = args->scene;
    const Reddo2dWorld *const world = args->world_read;
    // a whole scale of a window is far inside an int
    GuiLay lay = {scene, world, args->compositor, (embed_i32)args->scale, args->left, args->top, 0u};
    scene->laid_glyphs_count = 0u;
    scene->laid_runs = 0u;
    scene->laid_bars_count = 0u;
    gui_texts(&lay, scene->gui_first, scene->gui_end, REDDO2D_NONE);
    for (unsigned int at = 0u; at < world->count; at += 1u)
    {
        // the low word of a key is its row
        const unsigned int row = (unsigned int)(scene->order[at] & 0xffffffffu);
        const unsigned int shown = REDDO2D_ALIVE | REDDO2D_VISIBLE;
        if ((world->flags[row] & shown) == shown)
        {
            const Reddo2dRun run = world->runs[world->object[row]][REDDO2D_WORLD_DRAW_GUI];
            gui_texts(&lay, run.first, run.end, row);
        }
    }
    embed_u32 digest = 0u;
    const GuiCompositorRect box = gui_box(scene, args->compositor, args->clip, &digest);
    *args->box_out =
        (digest != scene->laid_digest) ? gui_joined(scene->laid_box, box) : (GuiCompositorRect){0, 0, 0, 0};
    scene->laid_box = box;
    scene->laid_digest = digest;
    return lay.refused;
}

unsigned int reddo2d_scene_shown(const Reddo2dSceneCfg *args)
{
    const Reddo2dScene *const scene = args->scene;
    unsigned int refused = 0u;
    // the bars go under the texts, each back before its fill
    for (unsigned int at = 0u; at < scene->laid_bars_count; at += 1u)
    {
        const Reddo2dSceneBar *const bar = &scene->laid_bars[at];
        const GuiCompositorRect parts[2] = {gui_cut(bar->back, args->clip), gui_cut(bar->fill, args->clip)};
        const GuiColor colors[2] = {0xff000000u, bar->color};
        for (unsigned int part = 0u; part < 2u; part += 1u)
        {
            const GuiCompositorRect *const cut = &parts[part];
            EMBED_CALL(gui_raster_fill, GuiRasterRectColorCfg, .rect = {cut->x, cut->y, cut->width, cut->height},
                       .raster = args->raster, .color = colors[part]);
        }
    }
    for (unsigned int run = 0u; run < scene->laid_runs; run += 1u)
    {
        const int drawn = EMBED_CALL(gui_compositor_atlas.over, GuiCompositorGlyphsCfg, .compositor = args->compositor,
                                     .color = REDDO2D_TEXT_COLOR, .glyphs = &scene->laid_glyphs[scene->laid_first[run]],
                                     .count = scene->laid_count[run], .raster = args->raster, .clip = args->clip);
        refused += drawn ? 0u : 1u;
    }
    return refused;
}
