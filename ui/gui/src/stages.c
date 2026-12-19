// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// stages.c: the claim's movement laid out once. As a slide starts, the call lays out every stage's frame, holes, map
// and titles. It sizes them in one pass and writes them in a second into one cell. Then the rest of the slide reads
// them by index
#include "stages.h"

#include "../../../includes/window/block.h"

#include "../../../includes/command_line/command_line_base.h"

// the slats' shares and their reveals as last read, which the numbers run on from
typedef struct
{
    int grown[3];
    int last[3];
} StagesSlats;

typedef struct
{
    const Autohide *autohide_read;
    Autohide *claim;
    const Sides *sides_read;
    const SideMenu *side_menu_read;
    const Docks *docks_read;
    const StagesSlats *panel_bands;
    unsigned int at;
    unsigned int count;
    unsigned long long time_ms;
    unsigned long long end_ms;
    WindowFrame *positioned;
    Base *base;
    const Palette *palette;
    GuiMenubar *menubar;
    Glyphs *glyphs;
    unsigned long long moment;
} StagesCtx;
EMBED_INLINE StagesSlats stages_bands_read(const StagesCtx *args)
{
    const StagesSlats panel_bands = {
        {args->autohide_read->grown_top, args->autohide_read->grown_left, args->autohide_read->grown_bottom},
        {args->autohide_read->last_top, args->autohide_read->last_left, args->autohide_read->last_bottom}};
    return panel_bands;
}

EMBED_INLINE void stages_bands_append(const StagesCtx *args)
{
    args->claim->grown_top = args->panel_bands->grown[0];
    args->claim->grown_left = args->panel_bands->grown[1];
    args->claim->grown_bottom = args->panel_bands->grown[2];
    args->claim->last_top = args->panel_bands->last[0];
    args->claim->last_left = args->panel_bands->last[1];
    args->claim->last_bottom = args->panel_bands->last[2];
}

// the moment the stage `at` of `count` is: `now` and a stage's time on from it, the last when the slides rest
EMBED_INLINE unsigned long long stages_moment(const StagesCtx *args)
{
    return (args->at + 1u == args->count) ? args->end_ms
                                          : args->time_ms + ((unsigned long long)args->at * GUI_STAGE_MS);
}

// `positioned` at the claim's numbers, the side's slide and the panel's arrival at `moment`, and the base and the menu
// bar positioned for it
EMBED_INLINE void stages_one_layout(const StagesCtx *args)
{
    Autohide *claim = args->claim;
    Base *base = args->base;
    const Palette *palette = args->palette;
    GuiMenubar *menubar = args->menubar;
    Glyphs *glyphs = args->glyphs;
    AutohideNumbers numbers;
    EMBED_CALL(autohide_state.numbers, AutohideStateCfg, .claim = claim, .time_ms = args->moment, .numbers = &numbers);
    args->positioned->side_displayed = EMBED_CALL(window_sides.is, SidesCfg, .sides_read = args->sides_read,
                                                  .side_menu_read = args->side_menu_read, .time_ms = args->moment);
    args->positioned->side_away =
        EMBED_CALL(window_sides.away, SidesCfg, .sides_read = args->sides_read, .time_ms = args->moment);
    args->positioned->terminal_away =
        EMBED_CALL(window_docks.away, DocksCfg, .docks_read = args->docks_read, .time_ms = args->moment);
    EMBED_CALL(window_frame.claim, FrameCfg, .frame = args->positioned, .numbers = &numbers);
    (void)EMBED_CALL(base_frame.layout, BaseFrameCfg, .base = base, .frame = args->positioned, .palette = palette,
                     .controls_steady = args->positioned->controls_pane_share >= FIXED_ONE);
    // a window with no menu bar has no titles to lay out
    if (menubar != NULL)
    {
        EMBED_CALL(gui_menubar_bar.titles_layout, GuiMenubarBarCfg, .menubar = menubar, .glyphs = glyphs,
                   .frame = args->positioned);
    }
}

int gui_stages_init(const GuiStagesAutohideCfg *args)
{
    Autohide *claim = args->claim;
    const WindowFrame *frame = args->frame;
    args->stages->stage = NULL;
    args->stages->count = 0u;
    const unsigned long long claim_end_ms =
        EMBED_CALL(autohide.animation_end_ms, AutohideCfg, .autohide_read = claim, .time_ms = args->time_ms);
    const unsigned long long side_end_ms =
        EMBED_CALL(window_sides.slide_end_ms, SidesCfg, .sides_read = args->sides_read, .time_ms = args->time_ms);
    const unsigned long long docks_end_ms =
        EMBED_CALL(window_docks.arrive_end_ms, DocksCfg, .docks_read = args->docks_read, .time_ms = args->time_ms);
    const unsigned long long later_ms = (side_end_ms > claim_end_ms) ? side_end_ms : claim_end_ms;
    const unsigned long long end_ms = (docks_end_ms > later_ms) ? docks_end_ms : later_ms;
    // the stages are the slide's time over a stage's, and one for the end: far fewer than an int counts
    const unsigned int count = (unsigned int)((end_ms - args->time_ms + GUI_STAGE_MS - 1ULL) / GUI_STAGE_MS) + 1u;
    const StagesSlats from = EMBED_CALL(stages_bands_read, StagesCtx, .autohide_read = claim);
    WindowFrame positioned = *frame;
    unsigned long long words = 0ULL;
    unsigned long long runs = 0ULL;
    unsigned long long titles = 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        EMBED_CALL(stages_one_layout, StagesCtx, .positioned = &positioned, .claim = claim,
                   .sides_read = args->sides_read, .side_menu_read = args->side_menu_read,
                   .docks_read = args->docks_read, .base = args->base, .palette = args->palette,
                   .menubar = args->menubar, .glyphs = args->glyphs,
                   .moment = EMBED_CALL(stages_moment, StagesCtx, .at = at, .count = count, .time_ms = args->time_ms,
                                        .end_ms = end_ms));
        words += (2ULL * (unsigned long long)args->base->bands) + 2ULL;
        runs += args->base->run_first[args->base->bands];
        titles += (args->menubar != NULL) ? args->menubar->titles : 0u;
    }
    const unsigned long long stage_bytes = (unsigned long long)count * sizeof(GuiStage);
    const unsigned long long word_bytes = words * sizeof(unsigned int);
    const unsigned long long run_bytes = runs * sizeof(BaseRun);
    const unsigned long long title_bytes = titles * sizeof(GuiTitle);
    // the runs and the titles lie on the stages' alignment, and the call pads the words up to it
    const unsigned long long word_capacity = (word_bytes + 7ULL) & ~7ULL;
    // the stages, the words, the runs and the titles lie in the stages part of the block, positioned anew each time
    unsigned char *const cell = EMBED_CALL(block_part.span, BlockPartCfg, .part = BLOCK_STAGES,
                                           .bytes = stage_bytes + word_capacity + run_bytes + title_bytes);
    EMBED_CALL(stages_bands_append, StagesCtx, .claim = claim, .panel_bands = &from);
    if (cell == NULL)
    {
        return 0;
    }
    GuiStage *const stage = (GuiStage *)cell;
    unsigned int *word_text = (unsigned int *)(cell + stage_bytes);
    BaseRun *run = (BaseRun *)(cell + stage_bytes + word_capacity);
    GuiTitle *title = (GuiTitle *)(cell + stage_bytes + word_capacity + run_bytes);
    positioned = *frame;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        EMBED_CALL(stages_one_layout, StagesCtx, .positioned = &positioned, .claim = claim,
                   .sides_read = args->sides_read, .side_menu_read = args->side_menu_read,
                   .docks_read = args->docks_read, .base = args->base, .palette = args->palette,
                   .menubar = args->menubar, .glyphs = args->glyphs,
                   .moment = EMBED_CALL(stages_moment, StagesCtx, .at = at, .count = count, .time_ms = args->time_ms,
                                        .end_ms = end_ms));
        GuiStage *const one = &stage[at];
        one->frame = positioned;
        one->hole_count =
            EMBED_CALL(frame_holes_table.holes, FrameHolesCfg, .frame_read = &positioned, .holes = one->holes);
        const unsigned int bands = args->base->bands;
        const unsigned int band_runs = args->base->run_first[bands];
        memor.cpy(&(MemoriaCfg){.dst = word_text,
                                .src = args->base->band_from,
                                .bytes = ((unsigned long long)bands + 1ULL) * sizeof(unsigned int)});
        memor.cpy(&(MemoriaCfg){.dst = word_text + bands + 1u,
                                .src = args->base->run_first,
                                .bytes = ((unsigned long long)bands + 1ULL) * sizeof(unsigned int)});
        memor.cpy(&(MemoriaCfg){
            .dst = run, .src = args->base->run, .bytes = (unsigned long long)band_runs * sizeof(BaseRun)});
        one->map = (BaseMap){bands, word_text, word_text + bands + 1u, run};
        one->title = title;
        one->titles = 0u;
        one->folded_from = 0u;
        if (args->menubar != NULL)
        {
            memor.cpy(&(MemoriaCfg){.dst = title,
                                    .src = args->menubar->title,
                                    .bytes = (unsigned long long)args->menubar->titles * sizeof(GuiTitle)});
            one->titles = args->menubar->titles;
            one->folded_from = args->menubar->folded_from;
        }
        word_text += (2u * bands) + 2u;
        run += band_runs;
        title += one->titles;
    }
    args->stages->stage = stage;
    args->stages->count = count;
    args->stages->start_ms = args->time_ms;
    args->stages->end_ms = end_ms;
    args->stages->created_for = claim->sent;
    return 1;
}

const GuiStage *gui_stages_at(const GuiStagesReadCfg *args)
{
    if (args->stages_read->stage == NULL)
    {
        return NULL;
    }
    if (args->time_ms >= args->stages_read->end_ms)
    {
        return &args->stages_read->stage[args->stages_read->count - 1u];
    }
    // a moment before the first stage is the first's, and a stage's index is far fewer than an int counts
    return &args->stages_read->stage[(args->time_ms > args->stages_read->start_ms)
                                         ? (unsigned int)((args->time_ms - args->stages_read->start_ms) / GUI_STAGE_MS)
                                         : 0u];
}

void gui_stage_autohide_alloc(const GuiStagesCfg *args)
{
    const AutohideNumbers *const numbers = &args->stage->frame.claim;
    const StagesSlats panel_bands = {{numbers->grown_top, numbers->grown_left, numbers->grown_bottom},
                                     {numbers->reveal_top, numbers->reveal_left, numbers->reveal_bottom}};
    EMBED_CALL(stages_bands_append, StagesCtx, .claim = args->claim, .panel_bands = &panel_bands);
}
