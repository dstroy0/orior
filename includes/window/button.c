// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// button.c: a group of buttons as beads. The pixels of the atlas are the caller's, and its colors come from the
// palette. The press of each button is a slide of the claim: the press on the ease-out, and the release on the spring
// of the bead
#include "button.h"

// the rest of the press slide. The wobble of the release below rest then stays above 0
#define BUTTONS_PRESS_REST FIXED_ONE

typedef struct
{
    Buttons *buttons;
    unsigned long long time_ms;
    int press;
    unsigned int curve;
    unsigned int tool;
} ButtonsCtx;

void buttons_init(const ButtonsCfg *args)
{
    Buttons *const buttons = args->buttons;
    EMBED_CALL(bead_bake_table.init, BeadBakeCfg, .atlas = &buttons->atlas);
    buttons->pressed = BEAD_TOOLS_MAX;
    for (unsigned int tool = 0u; tool < BEAD_TOOLS_MAX; tool += 1u)
    {
        buttons->press[tool] =
            (Slide){.from = BUTTONS_PRESS_REST, .to = BUTTONS_PRESS_REST, .curve = CURVE_BEAD};
    }
}

unsigned long long buttons_bytes(const ButtonsBakeCfg *args)
{
    return EMBED_CALL(bead_bake_table.bytes, BeadBakeCfg, .width = args->width, .height = args->height,
                      .pad = args->pad, .reach = args->reach, .tools = args->tools);
}

int buttons_bake(const ButtonsBakeCfg *args)
{
    const Color colors[BEAD_COLORS] = {args->palette->bead_glint, args->palette->bead_caustic,
                                              args->palette->bead_rim, args->palette->bead_shadow};
    return EMBED_CALL(bead_bake_table.bake, BeadBakeCfg, .atlas = &args->buttons->atlas, .pixels = args->pixels,
                      .colors = colors, .width = args->width, .height = args->height, .shape = args->shape,
                      .radius = args->radius, .pad = args->pad, .reach = args->reach, .cells = args->cells,
                      .tools = args->tools, .lights = args->lights, .light_count = args->light_count);
}

// how long a press slide lasts: the press's time toward pressed and the release's back to rest
EMBED_INLINE unsigned long long buttons_press_lasts_ms(const Slide *press)
{
    return (press->to == BUTTONS_PRESS_REST) ? BUTTONS_RELEASE_MS : BUTTONS_PRESS_MS;
}

// The button `tool`'s press slide sent to `press` at `time_ms` on `curve` from where it is. A release while the
// press still runs waits for the press to end. A quick click then shows the whole press and the spring back
EMBED_INLINE void buttons_press_send(const ButtonsCtx *args)
{
    Slide *const press = &args->buttons->press[args->tool];
    if (press->to == args->press)
    {
        return;
    }
    const unsigned long long lasts_ms = buttons_press_lasts_ms(press);
    const unsigned long long end_ms = press->start_ms + lasts_ms;
    const int running = (press->from != press->to) && (args->time_ms < end_ms);
    const int pressing = running && (press->to == BUTTONS_PRESS_REST + FIXED_ONE);
    const int now = EMBED_CALL(autohide_slide.slide_at, AutohideSlideCfg, .slide = press,
                               .time_ms = args->time_ms, .lasts_ms = lasts_ms);
    press->from = pressing ? press->to : now;
    press->to = args->press;
    press->start_ms = pressing ? end_ms : args->time_ms;
    press->velocity = 0;
    press->curve = args->curve;
}

void buttons_press(const ButtonsMoveCfg *args)
{
    if (args->tool >= BEAD_TOOLS_MAX)
    {
        return;
    }
    // a press on a button lets go of the button that stays pressed first
    buttons_release(args);
    args->buttons->pressed = args->tool;
    EMBED_CALL(buttons_press_send, ButtonsCtx, .buttons = args->buttons, .tool = args->tool,
               .press = BUTTONS_PRESS_REST + FIXED_ONE, .curve = CURVE_EASE_OUT, .time_ms = args->time_ms);
}

void buttons_release(const ButtonsMoveCfg *args)
{
    Buttons *const buttons = args->buttons;
    if (buttons->pressed >= BEAD_TOOLS_MAX)
    {
        return;
    }
    // the release springs back on the bead's curve, past rest and back
    EMBED_CALL(buttons_press_send, ButtonsCtx, .buttons = buttons, .tool = buttons->pressed,
               .press = BUTTONS_PRESS_REST, .curve = CURVE_BEAD, .time_ms = args->time_ms);
    buttons->pressed = BEAD_TOOLS_MAX;
}

unsigned long long buttons_end_ms(const ButtonsCfg *args)
{
    const Buttons *const buttons = args->buttons_read;
    unsigned long long latest = 0ULL;
    for (unsigned int tool = 0u; tool < buttons->atlas.tools; tool += 1u)
    {
        const unsigned long long end =
            EMBED_CALL(autohide_slide.slide_end_ms, AutohideSlideCfg, .slide = &buttons->press[tool],
                       .time_ms = args->time_ms, .lasts_ms = buttons_press_lasts_ms(&buttons->press[tool]));
        latest = (end > latest) ? end : latest;
    }
    return latest;
}

void buttons_draw(const ButtonsDrawCfg *args)
{
    Buttons *const buttons = args->buttons;
    if (!buttons->atlas.made || (args->tool >= buttons->atlas.tools))
    {
        return;
    }
    const Slide *const press = &buttons->press[args->tool];
    const int pressed = EMBED_CALL(autohide_slide.slide_at, AutohideSlideCfg, .slide = press,
                                   .time_ms = args->time_ms, .lasts_ms = buttons_press_lasts_ms(press));
    EMBED_CALL(bead_blit_table.blit, BeadBlitCfg, .atlas = &buttons->atlas, .raster = args->raster, .x = args->x,
               .y = args->y, .tool = args->tool,
               .frame =
                   EMBED_CALL(glass_bead.frame, BeadCfg, .press = pressed - BUTTONS_PRESS_REST, .one = FIXED_ONE),
               .opacity = (args->fade >= 255u) ? 0u : 255u - args->fade, .clip = args->clip);
}
