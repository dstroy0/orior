// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_tint.c: Tint Black of Spine turned on or off for a `slot` in the text of a skeleton. The `slot` statement
// takes the key `dark`, or loses it. Each color key of the `slot` in each animation goes with it. `rgba` goes to
// `rgba2` and `rgb` to `rgb2`, or back. A `slot` thus has its color on one timeline in an animation.
//
// A new dark color is black, and it stays black across a step. A bezier of a key thus takes a level curve for each
// channel of the dark color, at the times of its first curve
#include "dopesheet_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "skeleton_internal.h"
#include "statement.h"

// the numbers of a bezier for each curve, and the channels of a dark color
#define TINT_NUMBERS 4u
#define TINT_CHANNELS 3u
// the dark color of a `slot` whose Tint Black goes on
#define TINT_BLACK "000000"
_Static_assert((REDDO2D_TIMELINE_RGBA2 - REDDO2D_TIMELINE_RGBA) == (REDDO2D_TIMELINE_RGB2 - REDDO2D_TIMELINE_RGB),
               "dopesheet_tint.c: the timelines with a dark color stand as far from those with none");

// The words of a key of the timeline `timeline` after the name of its `slot`, and the count of its light curves
static const char *tint_verb(unsigned int timeline)
{
    const int whole = (timeline == REDDO2D_TIMELINE_RGBA) || (timeline == REDDO2D_TIMELINE_RGBA2);
    const int dark = (timeline == REDDO2D_TIMELINE_RGBA2) || (timeline == REDDO2D_TIMELINE_RGB2);
    return whole ? (dark ? ".rgba2" : ".rgba") : (dark ? ".rgb2" : ".rgb");
}

// The place from `from` on of the next key of the `slot` of `args` on the timeline `timeline`, the count of the keys
// for none. The keys of one timeline of a `slot` go by their time, and so by their line
static unsigned int tint_key_next(const Reddo2dDopesheetCfg *args, unsigned int timeline, unsigned int from)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const unsigned int target = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SLOT, args->slot);
    unsigned int at = from;
    while ((at < skeleton->count.keys) &&
           ((skeleton->keys[at].target != target) || (skeleton->keys[at].timeline != timeline)))
    {
        at += 1u;
    }
    return at;
}

// The `length` bytes at `rest` after the brackets of a key, put onto `out` with its curve for the turn. `lights` is the
// count of its light curves
static void tint_curve_put(const char *rest, unsigned int length, unsigned int lights, int tint, VerbaLinea *out)
{
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    const int read = statement_words_split(rest, length, words, &count) == REDDO2D_READ;
    const int bezier = read && (count > 1u) && statement_word_is(words[1], "bezier");
    const unsigned int first = 2u;
    const unsigned int light = first + (lights * TINT_NUMBERS);
    const unsigned int dark = light + (tint ? 0u : (TINT_CHANNELS * TINT_NUMBERS));
    if (!bezier || (count < dark))
    {
        (void)mmgr_line_put_n(out, rest, length);
        return;
    }
    // the end of a word lies inside the rest
    const char *const lit = words[light - 1u].text + words[light - 1u].length;
    const char *const past = words[dark - 1u].text + words[dark - 1u].length;
    (void)mmgr_line_put_n(out, rest, (embed_word)(lit - rest));
    for (unsigned int channel = 0u; tint && (channel < TINT_CHANNELS); channel += 1u)
    {
        // cx1, cy1, cx2 and cy2 of a level curve at 0
        for (unsigned int part = 0u; part < 2u; part += 1u)
        {
            const StatementWord time = words[first + (2u * part)];
            mmgr_line_ch(out, ' ');
            (void)mmgr_line_put_n(out, time.text, time.length);
            mmgr_line_put(out, " 0");
        }
    }
    (void)mmgr_line_put_n(out, past, (embed_word)((rest + length) - past));
}

// The color key `key` of the line `line` put onto `out` for the turn, with no line end. 1, or 0 for a line with no
// brackets
static int tint_key_put(const Reddo2dKey *key, StatementLine line, int tint, VerbaLinea *out)
{
    const char *const verb = tint_verb(key->timeline);
    const unsigned long long verb_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = verb, .cap = REDDO2D_CHAIN_BYTES);
    const char *const open = skeleton_key_bracket(line);
    // the brackets of a color hold no name
    const char *const close = (open != EMBED_NULL)
                                  ? EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = open,
                                               .cap = (embed_word)((line.text + line.length) - open), .byte = ')')
                                  : EMBED_NULL;
    if ((open == EMBED_NULL) || (close == EMBED_NULL) || (close < open) ||
        ((unsigned long long)(open - line.text) <= verb_length))
    {
        return 0;
    }
    const unsigned int whole = REDDO2D_TIMELINE_RGBA2 - REDDO2D_TIMELINE_RGBA;
    const unsigned int turned = tint ? (key->timeline + whole) : (key->timeline - whole);
    const int alpha = (turned == REDDO2D_TIMELINE_RGBA) || (turned == REDDO2D_TIMELINE_RGBA2);
    StatementWord values[REDDO2D_WORDS];
    unsigned int count = 0u;
    // the brackets lie inside the line, far inside an unsigned int
    const unsigned int inside = (unsigned int)(close - open) - 1u;
    if ((statement_words_split(open + 1, inside, values, &count) != REDDO2D_READ) || (count == 0u))
    {
        return 0;
    }
    (void)mmgr_line_put_n(out, line.text, (embed_word)(open - line.text) - (embed_word)verb_length);
    mmgr_line_put(out, tint_verb(turned));
    mmgr_line_ch(out, '(');
    (void)mmgr_line_put_n(out, values[0].text, values[0].length);
    mmgr_line_put(out, tint ? " " TINT_BLACK ")" : ")");
    const unsigned int rest = (unsigned int)(close - line.text) + 1u;
    tint_curve_put(close + 1, line.length - rest, alpha ? 4u : 3u, tint, out);
    return 1;
}

int reddo2d_dopesheet_tinted(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if (args->slot >= skeleton->count.slots)
    {
        return 0;
    }
    const unsigned int slot_line = skeleton->slots[args->slot].line;
    unsigned int first = slot_line;
    unsigned int last = slot_line;
    // the timelines that the turn changes, with the place of the next key of each
    const unsigned int timelines[2] = {(args->tint != 0u) ? REDDO2D_TIMELINE_RGBA : REDDO2D_TIMELINE_RGBA2,
                                       (args->tint != 0u) ? REDDO2D_TIMELINE_RGB : REDDO2D_TIMELINE_RGB2};
    unsigned int keys[2] = {0u, 0u};
    for (unsigned int each = 0u; each < 2u; each += 1u)
    {
        for (unsigned int at = tint_key_next(args, timelines[each], 0u); at < skeleton->count.keys;
             at = tint_key_next(args, timelines[each], at + 1u))
        {
            const unsigned int line = skeleton->keys[at].line;
            first = (line < first) ? line : first;
            last = (line > last) ? line : last;
        }
        keys[each] = tint_key_next(args, timelines[each], 0u);
    }
    unsigned int at = 0u;
    int put = 1;
    for (unsigned int number = 1u; put && (at < args->length) && (number <= last); number += 1u)
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        // each line has one statement, and thus one key at most
        const Reddo2dKey *key = EMBED_NULL;
        for (unsigned int each = 0u; each < 2u; each += 1u)
        {
            if ((keys[each] < skeleton->count.keys) && (skeleton->keys[keys[each]].line == number))
            {
                key = &skeleton->keys[keys[each]];
                keys[each] = tint_key_next(args, timelines[each], keys[each] + 1u);
            }
        }
        const int keyed = key != EMBED_NULL;
        if ((number == slot_line) || keyed)
        {
            // the blanks before a statement stay
            (void)mmgr_line_put_n(args->out, args->text + at, (embed_word)(line.text - (args->text + at)));
        }
        if (number == slot_line)
        {
            put = EMBED_CALL(reddo2d_edit.keyed, Reddo2dEditCfg, .text = line.text, .length = line.length,
                             .key_word = "dark", .value_word = (args->tint != 0u) ? TINT_BLACK : EMBED_NULL,
                             .out = args->out);
            mmgr_line_ch(args->out, '\n');
        }
        else if (keyed)
        {
            put = tint_key_put(key, line, args->tint != 0u, args->out);
            mmgr_line_ch(args->out, '\n');
        }
        else if (number >= first)
        {
            (void)mmgr_line_put_n(args->out, args->text + at, line.next - at);
        }
        at = line.next;
    }
    args->lines_out[0] = first;
    args->lines_out[1] = last + 1u;
    return put && (mmgr_line_ok(args->out) != EMBED_FALSE);
}
