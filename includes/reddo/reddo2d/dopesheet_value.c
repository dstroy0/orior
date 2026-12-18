// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_value.c: a new value of one curve of a key of a take, as a drag in the Graph of Spine sets one.
// The statement of the key keeps its words and its unit, and one word of its brackets takes the new value. A turn in
// radians keeps radians. A channel of a color takes its two hex digits. A mix that the key leaves out takes the value
// of its constraint, up to the mix of the curve.
//
// The key gets the lines round its statement again after the bytes of the take, as a key of dopesheet_key.c does. Its
// curve of its own stays, and the write moves its handles with the new value (dopesheet_curve.c)
#include "cellularum_laboro/cellularum_laboro.h"
#include "dopesheet_internal.h"

// the degrees of one radian
#define DOPESHEET_DEGREES (180.0 / 3.14159265358979323846)

// the units that the brackets of a key can begin with, as the chain reads them (chain.c)
static const char *const s_dopesheet_units[6] = {"deg", "rad", "px", "s", "ms", "percent"};
// the digits of a channel of a color
static const char s_dopesheet_hex[16] = {'0', '1', '2', '3', '4', '5', '6', '7',
                                         '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'};

// the channels of the light color of the timeline `timeline`, and 0 for a timeline of numbers
static unsigned int dopesheet_light(unsigned int timeline)
{
    const int four = (timeline == REDDO2D_TIMELINE_RGBA) || (timeline == REDDO2D_TIMELINE_RGBA2);
    const int three = (timeline == REDDO2D_TIMELINE_RGB) || (timeline == REDDO2D_TIMELINE_RGB2);
    return four ? 4u : (three ? 3u : 0u);
}

// The color `word` onto `out` with its channel `channel` at `number`, from 0 to 1. A number past an end takes that end
static void dopesheet_channel_put(VerbaLinea *out, StatementWord word, unsigned int channel, double number)
{
    const double kept = (number < 0.0) ? 0.0 : ((number > 1.0) ? 1.0 : number);
    // a channel from 0 to 1 is a byte from 0 to 255
    const unsigned int byte = (unsigned int)((kept * 255.0) + 0.5);
    const unsigned int place = channel * 2u;
    (void)mmgr_line_put_n(out, word.text, place);
    mmgr_line_ch(out, s_dopesheet_hex[byte >> 4u]);
    mmgr_line_ch(out, s_dopesheet_hex[byte & 15u]);
    (void)mmgr_line_put_n(out, word.text + place + 2u, word.length - place - 2u);
}

// the place of the unit that the word `word` names, from 1, and 0 where it names none
static unsigned int dopesheet_unit(StatementWord word)
{
    unsigned int unit = 0u;
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        unit = statement_word_is(word, s_dopesheet_units[at]) ? (at + 1u) : unit;
    }
    return unit;
}

// The words of the brackets of a key, and where its new value goes. `skip` is 1 after a unit. `argument` is the word
// of the value, and `channel` its channel in a color
typedef struct
{
    StatementWord words[REDDO2D_WORDS];
    unsigned int count;
    unsigned int skip;
    int radians;
    unsigned int argument;
    unsigned int channel;
} DopesheetBrackets;

// The brackets from `open` to `close` read into `brackets` for the curve `value` of `entry`. 1, or 0 where a color has
// no word of its channels
static int dopesheet_brackets_read(const char *open, const char *close, const Reddo2dDopesheetEntry *entry,
                                   unsigned int value, DopesheetBrackets *brackets)
{
    // the close comes after the open, inside the statement
    const unsigned int inside = (unsigned int)(close - open) - 1u;
    if (statement_words_split(open + 1, inside, brackets->words, &brackets->count) != REDDO2D_READ)
    {
        return 0;
    }
    const unsigned int unit = (brackets->count != 0u) ? dopesheet_unit(brackets->words[0]) : 0u;
    brackets->skip = (unit != 0u) ? 1u : 0u;
    // the units of the table stand in the order of their codes, from 1
    brackets->radians = unit == REDDO2D_UNIT_RAD;
    const unsigned int light = dopesheet_light(entry->timeline);
    const int dark = value >= light;
    brackets->argument = brackets->skip + ((light == 0u) ? value : (dark ? 1u : 0u));
    brackets->channel = (light == 0u) ? 0u : (dark ? (value - light) : value);
    const unsigned int digits = (dark ? 3u : light) * 2u;
    return (light == 0u) ||
           ((brackets->argument < brackets->count) && (brackets->words[brackets->argument].length == digits));
}

int reddo2d_dopesheet_valued(const Reddo2dDopesheetCfg *args)
{
    if ((args->entry >= args->entries_count) || (args->length > args->text_room))
    {
        return 0;
    }
    Reddo2dDopesheetEntry *const entry = &args->entries[args->entry];
    const unsigned int value = args->value;
    if ((value >= entry->curves) || (entry->timeline == REDDO2D_TIMELINE_DEFORM))
    {
        return 0;
    }
    const unsigned int end = entry->from + entry->bytes;
    unsigned int at = entry->from;
    for (unsigned int lead = 0u; lead < entry->lead; lead += 1u)
    {
        at = statement_line(args->text_out, end, at).next;
    }
    const StatementLine statement = statement_line(args->text_out, end, at);
    const char *const open =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = statement.text, .cap = statement.length, .byte = '(');
    const char *const close =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = statement.text, .cap = statement.length, .byte = ')');
    DopesheetBrackets brackets;
    if ((open == NULL) || (close == NULL) || (close <= open) ||
        !dopesheet_brackets_read(open, close, entry, value, &brackets))
    {
        return 0;
    }
    // an alpha goes from 0 to 1, and a turn in radians keeps its unit
    const int alpha = entry->timeline == REDDO2D_TIMELINE_ALPHA;
    const double number =
        alpha ? ((args->number < 0.0) ? 0.0 : ((args->number > 1.0) ? 1.0 : args->number)) : args->number;
    const double written = brackets.radians ? (number / DOPESHEET_DEGREES) : number;
    VerbaLinea out = mmgr_line_over(args->text_out + args->length, args->text_room - args->length);
    // the open lies inside the key, after its first byte
    (void)mmgr_line_put_n(&out, args->text_out + entry->from,
                          (unsigned int)(open - (args->text_out + entry->from)) + 1u);
    const unsigned int words = (brackets.argument < brackets.count) ? brackets.count : (brackets.argument + 1u);
    for (unsigned int word = 0u; word < words; word += 1u)
    {
        if (word != 0u)
        {
            mmgr_line_ch(&out, ' ');
        }
        const int color = dopesheet_light(entry->timeline) != 0u;
        if ((word == brackets.argument) && color)
        {
            dopesheet_channel_put(&out, brackets.words[word], brackets.channel, number);
        }
        else if (word == brackets.argument)
        {
            dopesheet_number_put(&out, written);
        }
        else if (word < brackets.count)
        {
            (void)mmgr_line_put_n(&out, brackets.words[word].text, brackets.words[word].length);
        }
        else
        {
            // a mix that the key leaves out takes the value of its constraint, which the take holds
            dopesheet_number_put(&out, (double)entry->values[word - brackets.skip]);
        }
    }
    // the close lies inside the key, before its end
    (void)mmgr_line_put_n(&out, close, end - (unsigned int)(close - args->text_out));
    if (!mmgr_line_ok(&out))
    {
        return 0;
    }
    entry->from = args->length;
    // the key and its new value are far below the room of the take
    entry->bytes = (unsigned int)out.at;
    // a value of a curve lies far inside the range of a float
    entry->values[value] = (float)number;
    *args->length_out = args->length + (unsigned int)out.at;
    return 1;
}
