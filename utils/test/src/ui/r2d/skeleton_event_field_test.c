// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_event_field_test.c: the check of the properties of an event, with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/reddo/reddo2d/dopesheet.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_event_field.h"
#include "../../../../../ui/r2d/skeleton/skeleton_run.h"
#include "../cli/cli_check.h"

#include "cellularum_laboro/cellularum_laboro.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

static const char s_text[] = "skeleton o\nfps 10\nbone root\nevent bell int 4 float 0.5 string \"big bell\"\n"
                             "animation ring\ntime 0\nevent bell int 7\ntime 0.5\nevent bell int 9 string \"small\"\n"
                             "end\n";

// the place of the read in parts of a frame, and its animation
typedef struct
{
    unsigned int animation;
    unsigned int frame;
    R2dSkeletonEventRead read;
} EventAsked;

static void asked(const Reddo2dSkeleton *skeleton, void *context)
{
    EventAsked *const ask = (EventAsked *)context;
    EMBED_CALL(r2d_skeleton_event_field.read, R2dSkeletonEventFieldCfg, .skeleton_read = skeleton,
               .animation = ask->animation, .place = ask->frame * REDDO2D_DOPESHEET_PARTS, .read_out = &ask->read);
}

// 1 where the event `event` at the frame `frame` of the animation has the integer `whole` and the string `string`
static int reads(unsigned int event, unsigned int animation, unsigned int frame, double whole, const char *string)
{
    EventAsked ask = {.animation = animation, .frame = frame, .read = {.event = event}};
    const int read =
        EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = s_text, .length = EMBED_SIZEOF(s_text) - 1u,
                   .use = asked, .context = &ask, .owner = g_view_owner);
    return read && ask.read.found && ask.read.values.whole && (ask.read.line == 4u) &&
           (ask.read.values.amounts[REDDO2D_EVENT_INT] == whole) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = ask.read.values.string, .other = string,
                      .cap = R2D_SKELETON_FIELD_LONG);
}

// 1 where the text `text` gives the field `field` the number `number`, from the number `had`
static int types(unsigned int field, const char *text, double had, double number)
{
    double made = -1.0;
    return EMBED_CALL(r2d_skeleton_event_field.typed, R2dSkeletonEventFieldCfg, .field = field, .number = had,
                      .text = text,
                      .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = R2D_SKELETON_FIELD_LONG),
                      .number_out = &made) &&
           (made == number);
}

// 1 where the field `field` with the number `number` or the text `text` has the value `said` in a statement, EMBED_NULL
// for none
static int states(unsigned int field, double number, const char *text, const char *said)
{
    char word[R2D_SKELETON_EVENT_WORD];
    const embed_word length = (text != EMBED_NULL)
                                  ? EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = R2D_SKELETON_FIELD_LONG)
                                  : 0u;
    const char *const made = EMBED_CALL(r2d_skeleton_event_field.word, R2dSkeletonEventFieldCfg, .field = field,
                                        .number = number, .text = text, .length = length, .word_out = word);
    return ((said == EMBED_NULL) || (made == EMBED_NULL))
               ? (said == made)
               : (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = made, .other = said, .cap = EMBED_SIZEOF(word)) !=
                  EMBED_FALSE);
}

static double kept(unsigned int field, double number)
{
    return EMBED_CALL(r2d_skeleton_event_field.kept, R2dSkeletonEventFieldCfg, .field = field, .number = number);
}

static double stepped(unsigned int field, double number, float steps)
{
    return EMBED_CALL(r2d_skeleton_event_field.stepped, R2dSkeletonEventFieldCfg, .field = field, .number = number,
                      .steps = steps);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    cli_check(reads(0u, REDDO2D_NONE, 0u, 4.0, "big bell"), "with no animation, an event has its own values");
    cli_check(reads(0u, 0u, 0u, 7.0, "big bell"), "a key gives its values, and one with no string that of the event");
    cli_check(reads(0u, 0u, 5u, 9.0, "small"), "a key gives its string");
    cli_check(reads(0u, 0u, 2u, 4.0, "big bell"), "a frame with no key has the values of the event");
    cli_check(!reads(1u, 0u, 0u, 0.0, ""), "a lost event has no read");
    cli_check((EMBED_CALL(r2d_skeleton_event_field.amount, R2dSkeletonEventFieldCfg,
                          .field = R2D_SKELETON_EVENT_VOLUME) == REDDO2D_EVENT_VOLUME) &&
                  (EMBED_CALL(r2d_skeleton_event_field.amount, R2dSkeletonEventFieldCfg,
                              .field = R2D_SKELETON_EVENT_AUDIO) == REDDO2D_EVENT_VALUES),
              "a field has its number, and a text has none");
    cli_check(types(R2D_SKELETON_EVENT_INTEGER, "16777217", 0.0, 16777217.0),
              "an integer keeps each digit that is typed");
    cli_check(types(R2D_SKELETON_EVENT_INTEGER, "+3", 4.0, 7.0) && types(R2D_SKELETON_EVENT_INTEGER, "-3", 4.0, -3.0) &&
                  types(R2D_SKELETON_EVENT_FLOAT, "0.25", 0.0, 0.25),
              "a plus before a number adds it, and a minus gives a negative one");
    cli_check(!types(R2D_SKELETON_EVENT_INTEGER, "4", 4.0, 4.0) && !types(R2D_SKELETON_EVENT_FLOAT, "bell", 0.0, 0.0),
              "the same number and a word change nothing");
    cli_check((kept(R2D_SKELETON_EVENT_VOLUME, 3.0) == 1.0) && (kept(R2D_SKELETON_EVENT_BALANCE, -3.0) == -1.0) &&
                  (kept(R2D_SKELETON_EVENT_INTEGER, 12.0) == 12.0),
              "a number stays inside the range of its field");
    cli_check((stepped(R2D_SKELETON_EVENT_INTEGER, 4.0, -0.1f) == 3.0) &&
                  (stepped(R2D_SKELETON_EVENT_FLOAT, 1.0, 2.0f) == 3.0),
              "a step of an integer is a whole one");
    cli_check(states(R2D_SKELETON_EVENT_INTEGER, 5.0, EMBED_NULL, "5") &&
                  states(R2D_SKELETON_EVENT_STRING, 0.0, "ding", "\"ding\""),
              "a value goes into the statement, a text in quotes");
    cli_check(states(R2D_SKELETON_EVENT_VOLUME, 1.0, EMBED_NULL, EMBED_NULL) &&
                  states(R2D_SKELETON_EVENT_STRING, 0.0, "", EMBED_NULL),
              "a value at its default has no key in the statement");
    return cli_on_check();
}
