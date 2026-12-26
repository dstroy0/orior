// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_event_field.c: the properties of an event
#include "skeleton_event_field.h"

#include "../../../includes/base/arith/arith.h"
#include "../../../includes/reddo/reddo2d/dopesheet.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "skeleton_number.h"

#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

// the greatest integer of an event
#define EVENT_WHOLE 2147483647.0

// the number of each field, REDDO2D_EVENT_VALUES for a text
static const unsigned int s_event_amounts[R2D_SKELETON_EVENT_FIELDS] = {
    [R2D_SKELETON_EVENT_INTEGER] = REDDO2D_EVENT_INT,   [R2D_SKELETON_EVENT_FLOAT] = REDDO2D_EVENT_FLOAT,
    [R2D_SKELETON_EVENT_STRING] = REDDO2D_EVENT_VALUES, [R2D_SKELETON_EVENT_AUDIO] = REDDO2D_EVENT_VALUES,
    [R2D_SKELETON_EVENT_VOLUME] = REDDO2D_EVENT_VOLUME, [R2D_SKELETON_EVENT_BALANCE] = REDDO2D_EVENT_BALANCE};
// the key of each field in the statement of an event
static const char *const s_event_words[R2D_SKELETON_EVENT_FIELDS] = {
    [R2D_SKELETON_EVENT_INTEGER] = "int",   [R2D_SKELETON_EVENT_FLOAT] = "float",
    [R2D_SKELETON_EVENT_STRING] = "string", [R2D_SKELETON_EVENT_AUDIO] = "audio",
    [R2D_SKELETON_EVENT_VOLUME] = "volume", [R2D_SKELETON_EVENT_BALANCE] = "balance"};
// the least value, the greatest value, the default and a step of each number
static const double s_event_bounds[REDDO2D_EVENT_VALUES][4] = {
    [REDDO2D_EVENT_INT] = {-EVENT_WHOLE, EVENT_WHOLE, 0.0, 1.0},
    [REDDO2D_EVENT_FLOAT] = {-1.0e9, 1.0e9, 0.0, 1.0},
    [REDDO2D_EVENT_VOLUME] = {0.0, 1.0, 1.0, 0.1},
    [REDDO2D_EVENT_BALANCE] = {-1.0, 1.0, 0.0, 0.1}};

// The `text[1]` bytes at the place `text[0]` of the strings `strings` into `out` of R2D_SKELETON_FIELD_LONG bytes. 1,
// or 0 for a text with no room
static int event_text_taken(const char *strings, const unsigned int *text, char *out)
{
    const int fits = text[1] < R2D_SKELETON_FIELD_LONG;
    const size_t bytes = fits ? (size_t)text[1] : 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = strings + text[0], .bytes = bytes);
    out[bytes] = '\0';
    return fits;
}

void r2d_skeleton_event_field_read(const R2dSkeletonEventFieldCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    R2dSkeletonEventRead *const read = args->read_out;
    if (read->event >= skeleton->count.events)
    {
        return;
    }
    const Reddo2dEvent *const event = &skeleton->events[read->event];
    const unsigned int *string = &event->text[2u * REDDO2D_EVENT_STRING];
    const double *amounts = event->value;
    const int animates = args->animation != REDDO2D_NONE;
    const unsigned int first = animates ? skeleton->animations[args->animation].first_key : 0u;
    const unsigned int keys = animates ? skeleton->animations[args->animation].keys : 0u;
    for (unsigned int at = first; at < (first + keys); at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[at];
        const int own = (key->timeline == REDDO2D_TIMELINE_EVENT) &&
                        (key->target == REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_EVENT, read->event)) &&
                        (EMBED_CALL(reddo2d_dopesheet_rate.placed, Reddo2dDopesheetCfg, .seconds = key->time,
                                    .fps = skeleton->fps) == args->place);
        amounts = own ? key->value : amounts;
        // a key that gives no string takes that of the event
        string = (own && (key->text[0] != 0u)) ? key->text : string;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = read->values.amounts, .src = amounts,
               .bytes = sizeof(read->values.amounts));
    read->values.whole = event_text_taken(skeleton->strings, string, read->values.string);
    const int audio = event_text_taken(skeleton->strings, &event->text[2u * REDDO2D_EVENT_AUDIO], read->audio);
    read->values.whole = read->values.whole && audio;
    read->line = event->line;
    read->found = 1;
}

unsigned int r2d_skeleton_event_field_amount(const R2dSkeletonEventFieldCfg *args)
{
    return s_event_amounts[args->field];
}

double r2d_skeleton_event_field_kept(const R2dSkeletonEventFieldCfg *args)
{
    const double *const bounds = s_event_bounds[s_event_amounts[args->field]];
    const double least = (args->number < bounds[0]) ? bounds[0] : args->number;
    return (least > bounds[1]) ? bounds[1] : least;
}

int r2d_skeleton_event_field_typed(const R2dSkeletonEventFieldCfg *args)
{
    const int whole = s_event_amounts[args->field] == REDDO2D_EVENT_INT;
    double number = 0.0;
    if (whole && EMBED_CALL(r2d_skeleton_number.whole, R2dSkeletonNumberCfg, .text = args->text, .length = args->length,
                            .whole_out = &number))
    {
        // a plus before the digits adds them, as in each number field
        number += (args->text[0] == '+') ? args->number : 0.0;
    }
    else
    {
        char act = '=';
        float operand = 0.0f;
        if (!EMBED_CALL(r2d_skeleton_number.read, R2dSkeletonNumberCfg, .text = args->text, .length = args->length,
                        .act_out = &act, .number_out = &operand))
        {
            return 0;
        }
        // a value of a field is far inside the range of a float
        number = (double)EMBED_CALL(r2d_skeleton_number.acted, R2dSkeletonNumberCfg, .act = act,
                                    .number = (float)args->number, .operand = operand);
        // an integer of a field is at most 2147483647, and a double holds it
        number = whole ? (double)arith_round_whole(number) : number;
    }
    *args->number_out = number;
    return number != args->number;
}

double r2d_skeleton_event_field_stepped(const R2dSkeletonEventFieldCfg *args)
{
    const unsigned int amount = s_event_amounts[args->field];
    // a fine step of an integer is a whole one too
    const double whole = (args->steps > 0.0f) ? 1.0 : -1.0;
    return args->number + ((amount == REDDO2D_EVENT_INT) ? whole : ((double)args->steps * s_event_bounds[amount][3]));
}

const char *r2d_skeleton_event_field_word(const R2dSkeletonEventFieldCfg *args)
{
    const unsigned int amount = s_event_amounts[args->field];
    const int numbered = amount < REDDO2D_EVENT_VALUES;
    const int none = numbered ? (args->number == s_event_bounds[amount][2]) : (args->length == 0ULL);
    VerbaLinea line = mmgr_line_over(args->word_out, R2D_SKELETON_EVENT_WORD);
    if (numbered)
    {
        statement_value_put(&line, args->number);
    }
    else
    {
        mmgr_line_ch(&line, '"');
        // a text of a field is under R2D_SKELETON_FIELD_LONG bytes
        (void)mmgr_line_put_n(&line, args->text, (size_t)args->length);
        mmgr_line_ch(&line, '"');
    }
    (void)mmgr_line_finish(&line);
    return none ? NULL : args->word_out;
}

const char *r2d_skeleton_event_field_key(const R2dSkeletonEventFieldCfg *args)
{
    return s_event_words[args->field];
}
