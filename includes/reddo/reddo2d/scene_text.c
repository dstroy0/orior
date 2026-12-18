// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scene_text.c: the glyphs of the texts of a game, baked once into the atlas of the compositor. A glyph of a `.pen`
// font is a frame of its program, whole (font_bake.c). Its size is the size of the font times the scale of the window.
// Thus a text draws at the pixels of the window, and a change of the scale bakes the texts again.
//
// A glyph goes into the atlas at the first place across a pixel, as a text draws at whole pixels. The atlas finds a
// glyph that a word baked before, so that each glyph bakes once. Each word that a rule draws becomes a run of glyphs,
// each with its pen from the top left of the text
#include "../../arith/arith.h"
#include "../../utf8/utf8.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "scene.h"

// the pen of a glyph in percent of the width of its strokes, the width that the font gives
#define TEXT_PEN 100u

// the characters of the figures of a value, in the order of their places in the scene
static const unsigned int s_figures[REDDO2D_TEXT_FIGURES] = {'0', '1', '2', '3', '4', '5',
                                                             '6', '7', '8', '9', '-', '.'};

// A bake of the texts. It holds the scene, the font and its size, and the compositor. Then it holds the room of the
// draw of a frame with its bytes, and the cover of the frame after the room. Last is the baseline in pixels
typedef struct
{
    Reddo2dScene *scene;
    const FontProgram *program;
    unsigned int size;
    GuiCompositor *compositor;
    unsigned char *room;
    unsigned long long room_bytes;
    unsigned char *cover;
    embed_i32 baseline;
} TextBake;

// The entry in the atlas of the glyph of `code` into `entry`, baked where the atlas does not hold it. The answer is
// REDDO2D_READ, REDDO2D_NAME_UNKNOWN for a character that the font does not hold, or REDDO2D_TABLE_FULL
static unsigned int text_glyph(const TextBake *bake, unsigned int code, embed_u32 *entry)
{
    *entry = EMBED_CALL(gui_compositor_atlas.find, GuiCompositorGlyphFindCfg, .compositor_read = bake->compositor,
                        .face = REDDO2D_TEXT_FACE, .size = bake->size, .glyph = code, .phase = 0u);
    if (*entry != GUI_COMPOSITOR_NO_GLYPH)
    {
        return REDDO2D_READ;
    }
    FontSheetGlyph record;
    const unsigned int answer =
        EMBED_CALL(font_bake_table.frame, FontBakeCfg, .program = bake->program, .pixels = bake->size, .tag = "",
                   .pen = TEXT_PEN, .code = code, .stroke = FONT_PROGRAM_STROKES, .share = 0u, .glyph_out = &record,
                   .cover_out = bake->cover, .room = bake->room, .room_bytes = bake->room_bytes);
    if (answer != FONT_READ)
    {
        // the read of the game holds the size and the pen inside their bounds, and the room is the size that a frame
        // asks. Thus the one other refusal of a frame is a character with no glyph
        return REDDO2D_NAME_UNKNOWN;
    }
    // a glyph is 2 columns of a cell at most, far inside 32767 pixels
    const embed_i32 width = (embed_i32)(record.width * FONT_PROGRAM_COLUMN(bake->size));
    *entry = EMBED_CALL(gui_compositor_atlas.bake, GuiCompositorGlyphBakeCfg, .compositor = bake->compositor,
                        .face = REDDO2D_TEXT_FACE, .size = bake->size, .glyph = code, .phase = 0u,
                        .coverage = bake->cover, .width = (embed_u32)width, .height = bake->size, .left = 0,
                        .top = bake->baseline, .advance = REDDO2D_FIXED(width));
    return (*entry != GUI_COMPOSITOR_NO_GLYPH) ? REDDO2D_READ : REDDO2D_TABLE_FULL;
}

// The run of the word of the rule `rule` into the glyphs of the scene, one glyph for each character. The answer is
// REDDO2D_READ, or a refusal
static unsigned int text_word_baked(const TextBake *bake, const Reddo2dRule *rules, unsigned int rule)
{
    Reddo2dScene *const scene = bake->scene;
    const char *const word = rules[rule].action.name;
    const unsigned long long length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = word, .cap = REDDO2D_CHAIN_BYTES);
    scene->text_first[rule] = scene->text_glyphs_count;
    embed_i32 pen = 0;
    unsigned int answer = REDDO2D_READ;
    unsigned long long at = 0ULL;
    // each step reads one character and bakes its glyph
    while ((answer == REDDO2D_READ) && (at < length))
    {
        unsigned long long bytes = 0ULL;
        const unsigned int code =
            EMBED_CALL(utf8_at.character, Utf8AtCfg, .text = word, .at = at, .size = length, .length = &bytes);
        at += bytes;
        embed_u32 entry = GUI_COMPOSITOR_NO_GLYPH;
        answer = (scene->text_glyphs_count < REDDO2D_TEXT_GLYPHS) ? text_glyph(bake, code, &entry) : REDDO2D_TABLE_FULL;
        if (answer == REDDO2D_READ)
        {
            scene->text_glyphs[scene->text_glyphs_count] =
                (GuiCompositorGlyph){pen, REDDO2D_FIXED(bake->baseline), entry};
            scene->text_glyphs_count += 1u;
            pen += bake->compositor->entry[entry].advance;
        }
    }
    scene->text_count[rule] = scene->text_glyphs_count - scene->text_first[rule];
    return answer;
}

// The figures of a value baked, with the entry and the advance of each. The answer is REDDO2D_READ, or a refusal
static unsigned int text_figures_baked(const TextBake *bake)
{
    Reddo2dScene *const scene = bake->scene;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int figure = 0u; (answer == REDDO2D_READ) && (figure < REDDO2D_TEXT_FIGURES); figure += 1u)
    {
        answer = text_glyph(bake, s_figures[figure], &scene->figure_entry[figure]);
        scene->figure_advance[figure] =
            (answer == REDDO2D_READ) ? bake->compositor->entry[scene->figure_entry[figure]].advance : 0;
    }
    return answer;
}

// The first rule of the draw of the GUI of the game into the scene, and the rule after its last. The rules of the game
// come after the rules of each object in their event, as REDDO2D_NONE is the greatest object
static void text_gui_found(Reddo2dScene *scene, const Reddo2dGame *game)
{
    scene->gui_first = game->count.rules;
    scene->gui_end = game->count.rules;
    for (unsigned int rule = game->count.rules; rule > 0u; rule -= 1u)
    {
        const Reddo2dRule *const held = &game->rules[rule - 1u];
        if ((held->event != REDDO2D_EVENT_DRAW_GUI) || (held->object != REDDO2D_NONE))
        {
            return;
        }
        scene->gui_first = rule - 1u;
    }
}

unsigned int reddo2d_scene_texts(const Reddo2dSceneCfg *args)
{
    Reddo2dScene *const scene = args->scene;
    const Reddo2dGame *const game = args->game_read;
    scene->text_glyphs_count = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = scene->text_count, .val = 0, .bytes = sizeof(scene->text_count));
    text_gui_found(scene, game);
    scene->text_scale = (args->scale != 0u) ? args->scale : 1u;
    if (args->program == NULL)
    {
        return REDDO2D_READ;
    }
    const FontProgram *const program = args->program;
    // the size of a font is FONT_PROGRAM_PIXELS_MAX at most, and the size at the scale keeps to it too
    const unsigned int scaled = args->size * scene->text_scale;
    const unsigned int size = (scaled < FONT_PROGRAM_PIXELS_MAX) ? scaled : FONT_PROGRAM_PIXELS_MAX;
    const unsigned long long room_bytes =
        EMBED_CALL(font_bake_table.frame_bytes, FontBakeCfg, .program = program, .pixels = size);
    // the cover of a frame of two columns follows the room
    const unsigned long long cover_bytes = (unsigned long long)size * 2ULL * FONT_PROGRAM_COLUMN(size);
    unsigned char *const room =
        (unsigned char *)g_platform_guard->temporary_buf_alloc(room_bytes + cover_bytes, args->owner);
    if (room == NULL)
    {
        *args->line_out = game->font_line;
        return REDDO2D_NO_CELL;
    }
    // the baseline is from 0 to the em, and the size at most FONT_PROGRAM_PIXELS_MAX, which floats hold whole
    const TextBake bake = {scene,
                           program,
                           size,
                           args->compositor,
                           room,
                           room_bytes,
                           room + room_bytes,
                           (embed_i32)arith_round_f32((float)program->baseline * (float)size / (float)program->em)};
    scene->text_baseline = REDDO2D_FIXED(bake.baseline);
    unsigned int answer = REDDO2D_READ;
    unsigned int figures = REDDO2D_NONE;
    unsigned int rule = 0u;
    while ((answer == REDDO2D_READ) && (rule < game->count.rules))
    {
        const Reddo2dAction *const action = &game->rules[rule].action;
        const int text = action->verb == REDDO2D_VERB_DRAW_TEXT;
        figures = (text && (action->variable != REDDO2D_NONE) && (figures == REDDO2D_NONE)) ? rule : figures;
        answer = (text && (action->variable == REDDO2D_NONE)) ? text_word_baked(&bake, game->rules, rule) : answer;
        rule += (answer == REDDO2D_READ) ? 1u : 0u;
    }
    if ((answer == REDDO2D_READ) && (figures != REDDO2D_NONE))
    {
        answer = text_figures_baked(&bake);
        rule = figures;
    }
    if (answer != REDDO2D_READ)
    {
        *args->line_out = game->rules[rule].line;
    }
    g_platform_guard->buf_release(room, args->owner);
    return answer;
}
