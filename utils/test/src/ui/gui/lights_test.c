// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// lights_test.c: the window's lights' check. The key light hangs over the wordmark's eye at the top menu's head, above
// the glass at full strength. The fill light is beyond the largest monitor's bottom right corner, and weaker. A window
// of another size has the same lights
#include "../../../../../includes/window/lights.h"
#include "../cli/cli_check.h"

#define LIGHTS_TEST_WIDTH 1440u
#define LIGHTS_TEST_HEIGHT 920u
#define LIGHTS_TEST_NARROW 900u
#define LIGHTS_TEST_SHORT 600u

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)cli_pool_made(CLI_POOL_BYTES);
    EMBED_CALL(gui_lights_table.display, GuiLightsCfg, .width = CLI_CHECK_MONITOR_WIDTH,
               .height = CLI_CHECK_MONITOR_HEIGHT);
    GuiLight lights[GUI_LIGHTS_MAX];
    GuiFrame frame = {0};
    EMBED_CALL(gui_frame_scale.layout, GuiFrameScaleCfg, .frame = &frame, .width = LIGHTS_TEST_WIDTH,
               .height = LIGHTS_TEST_HEIGHT, .scale = 100);
    const unsigned int light_count =
        EMBED_CALL(gui_lights_table.lights, GuiLightsCfg, .lights = lights, .frame = &frame);
    cli_check(light_count == 2u, "the window has a key light and a fill light");
    cli_check((lights[0].x > 0.0) && (lights[0].x < (double)frame.side_menu.width) && (lights[0].y > 0.0) &&
                  (lights[0].y < (double)frame.top_menu.height),
              "the key light hangs over the wordmark's eye at the top menu's head");
    cli_check((lights[0].z > 0.0) && (lights[0].strength == 1.0), "above the glass at full strength");
    cli_check((lights[1].x > (double)CLI_CHECK_MONITOR_WIDTH) && (lights[1].y > (double)CLI_CHECK_MONITOR_HEIGHT),
              "the fill light is beyond the largest monitor's bottom right");
    cli_check((lights[1].z > 0.0) && (lights[1].strength < lights[0].strength), "above the glass, weaker");
    GuiLight sized[GUI_LIGHTS_MAX];
    GuiFrame other = {0};
    EMBED_CALL(gui_frame_scale.layout, GuiFrameScaleCfg, .frame = &other, .width = LIGHTS_TEST_NARROW,
               .height = LIGHTS_TEST_SHORT, .scale = 100);
    const unsigned int sized_count =
        EMBED_CALL(gui_lights_table.lights, GuiLightsCfg, .lights = sized, .frame = &other);
    int same = sized_count == light_count;
    for (unsigned int at = 0u; same && (at < light_count); at += 1u)
    {
        same = (sized[at].x == lights[at].x) && (sized[at].y == lights[at].y) && (sized[at].z == lights[at].z) &&
               (sized[at].strength == lights[at].strength);
    }
    cli_check(same, "a window of another size has the same lights");
    return cli_on_check();
}
