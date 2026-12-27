// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_color.c: a color key of a `slot` put among the keys of a take, as its key button in Spine does. The
// timeline of the key says which channels it holds. `rgba` holds the color with its alpha, and `rgba2` holds the dark
// color too. `rgb` and `rgb2` leave the alpha out, and `alpha` holds the alpha alone.
//
// A channel of a color takes two hex digits, as the text of a skeleton has it. An alpha alone is a number from 0 to 1
#include "dopesheet_internal.h"

// the timelines of a color, from `rgba` on
#define COLOR_TIMELINES 5u
_Static_assert((REDDO2D_TIMELINE_RGB == (REDDO2D_TIMELINE_RGBA + 1u)) &&
                   (REDDO2D_TIMELINE_ALPHA == (REDDO2D_TIMELINE_RGBA + 2u)) &&
                   (REDDO2D_TIMELINE_RGBA2 == (REDDO2D_TIMELINE_RGBA + 3u)) &&
                   (REDDO2D_TIMELINE_RGB2 == (REDDO2D_TIMELINE_RGBA + 4u)),
               "dopesheet_color.c: the timelines of a color stand in one run");

// the words of a key of each timeline after the name of its `slot`
static const char *const s_color_verbs[COLOR_TIMELINES] = {".rgba(", ".rgb(", ".alpha(", ".rgba2(", ".rgb2("};
// The curves of a key of each timeline. Then the channel of each curve among red, green, blue, alpha, and the red, the
// green and the blue of the dark color. Then the count of the curves of the light color
static const unsigned int s_color_curves[COLOR_TIMELINES] = {4u, 3u, 1u, 7u, 6u};
static const unsigned int s_color_channels[COLOR_TIMELINES][REDDO2D_CURVES] = {
    {0u, 1u, 2u, 3u}, {0u, 1u, 2u}, {3u}, {0u, 1u, 2u, 3u, 4u, 5u, 6u}, {0u, 1u, 2u, 4u, 5u, 6u}};
static const unsigned int s_color_lights[COLOR_TIMELINES] = {4u, 3u, 0u, 4u, 3u};

static unsigned int dopesheet_color_curves(unsigned int timeline)
{
    return s_color_curves[timeline - REDDO2D_TIMELINE_RGBA];
}

// the channel `channel` from 0 to 1 as the byte that its two digits give
static unsigned int color_byte(float channel)
{
    const float kept = (channel < 0.0f) ? 0.0f : ((channel > 1.0f) ? 1.0f : channel);
    // a channel from 0 to 1 is a byte from 0 to 255
    return (unsigned int)((kept * 255.0f) + 0.5f);
}

int dopesheet_color_statement(const Reddo2dDopesheetCfg *args, unsigned int timeline, float *values, VerbaLinea *out)
{
    const unsigned int own = timeline - REDDO2D_TIMELINE_RGBA;
    statement_name_put(out, args->skeleton_read->slots[args->slot].name);
    mmgr_line_put(out, s_color_verbs[own]);
    if (timeline == REDDO2D_TIMELINE_ALPHA)
    {
        values[0] = (values[0] < 0.0f) ? 0.0f : ((values[0] > 1.0f) ? 1.0f : values[0]);
        dopesheet_number_put(out, (double)values[0]);
    }
    for (unsigned int curve = 0u; (timeline != REDDO2D_TIMELINE_ALPHA) && (curve < s_color_curves[own]); curve += 1u)
    {
        if (curve == s_color_lights[own])
        {
            // the dark color is a word of its own
            mmgr_line_ch(out, ' ');
        }
        const unsigned int byte = color_byte(values[curve]);
        mmgr_line_hex(out, byte, 2u);
        // the digits round a channel, and the value of the key is that of its digits
        values[curve] = (float)byte / 255.0f;
    }
    mmgr_line_put(out, ")\n");
    return mmgr_line_ok(out) ? 1 : 0;
}

unsigned int dopesheet_color_group(const Reddo2dDopesheetCfg *args, unsigned int timeline)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAnimation *const animation = &skeleton->animations[args->animation];
    const unsigned int target = (REDDO2D_SKELETON_SLOT << 24u) | args->slot;
    // the groups of the colors come after those of the axes of the bones (dopesheet_key.c)
    unsigned int group = REDDO2D_KEY_GROUPS + (3u * REDDO2D_BONES * REDDO2D_TOOLS) + (2u * REDDO2D_SLOTS) +
                         REDDO2D_BONES + (args->slot * COLOR_TIMELINES) + (timeline - REDDO2D_TIMELINE_RGBA);
    for (unsigned int key = animation->keys; key > 0u; key -= 1u)
    {
        const unsigned int place = animation->first_key + key - 1u;
        const Reddo2dKey *const held = &skeleton->keys[place];
        group = ((held->target == target) && (held->timeline == timeline)) ? place : group;
    }
    return group;
}

// Whether the key `key` gives way to the color key of the put on its `slot`. An alpha takes the place of an alpha, and
// a color with no alpha that of such a color. A color with its alpha takes the place of each of them
static int dopesheet_color_hit(const Reddo2dDopesheetCfg *args, const Reddo2dKey *key)
{
    const unsigned int target = (REDDO2D_SKELETON_SLOT << 24u) | args->slot;
    const int color = (key->timeline >= REDDO2D_TIMELINE_RGBA) && (key->timeline <= REDDO2D_TIMELINE_RGB2);
    const int whole = (args->timeline == REDDO2D_TIMELINE_RGBA) || (args->timeline == REDDO2D_TIMELINE_RGBA2);
    const int alpha = args->timeline == REDDO2D_TIMELINE_ALPHA;
    const int held_whole = (key->timeline == REDDO2D_TIMELINE_RGBA) || (key->timeline == REDDO2D_TIMELINE_RGBA2);
    const int held_alpha = key->timeline == REDDO2D_TIMELINE_ALPHA;
    return (key->target == target) && color && (whole || (!held_whole && (alpha == held_alpha)));
}

// the values of the color key of the put, from its channels
static void color_values(const Reddo2dDopesheetCfg *args, float *values)
{
    const unsigned int own = args->timeline - REDDO2D_TIMELINE_RGBA;
    for (unsigned int curve = 0u; curve < s_color_curves[own]; curve += 1u)
    {
        values[curve] = args->numbers_read[s_color_channels[own][curve]];
    }
}

// the statement of the color key of the put, as one line
static int dopesheet_color_put(const Reddo2dDopesheetCfg *args, VerbaLinea *out, unsigned int *lines)
{
    float values[REDDO2D_CURVES] = {0.0f};
    color_values(args, values);
    *lines = 1u;
    return dopesheet_color_statement(args, args->timeline, values, out);
}

int reddo2d_dopesheet_colored(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if ((args->slot >= skeleton->count.slots) || (args->timeline < REDDO2D_TIMELINE_RGBA) ||
        (args->timeline > REDDO2D_TIMELINE_RGB2) || (skeleton->fps <= 0.0))
    {
        return 0;
    }
    Reddo2dDopesheetEntry *const entry =
        dopesheet_key_placed(args, dopesheet_color_hit, dopesheet_color_put, args->timeline);
    if (entry == EMBED_NULL)
    {
        return 0;
    }
    entry->group = dopesheet_color_group(args, args->timeline);
    entry->curves = dopesheet_color_curves(args->timeline);
    color_values(args, entry->values);
    for (unsigned int curve = 0u; curve < entry->curves; curve += 1u)
    {
        const int alone = args->timeline == REDDO2D_TIMELINE_ALPHA;
        // the value of the key is that of its digits, as the read of the text gives it
        entry->values[curve] = alone ? entry->values[curve] : ((float)color_byte(entry->values[curve]) / 255.0f);
    }
    return 1;
}
