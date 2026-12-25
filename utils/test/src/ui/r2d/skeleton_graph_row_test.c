// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_graph_row_test.c: the check of the names and the dots of the rows of the Graph. A table of rows gives an
// overview, two bones and an event, with no skeleton
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_graph_row.h"
#include "../cli/cli_check.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

#define CHECK_ROWS 9u

// the overview, a bone with Rotate and the two curves of Translate, a bone with the two curves of Scale, and an event
static R2dSkeletonGraphRow s_rows[CHECK_ROWS];

static void row_put(unsigned int at, unsigned int kind, unsigned int timeline, unsigned int part)
{
    s_rows[at] = (R2dSkeletonGraphRow){.kind = kind, .timeline = timeline, .part = part};
}

static unsigned int stepped(unsigned int at, long long steps)
{
    return EMBED_CALL(r2d_skeleton_graph_row.stepped, R2dSkeletonGraphRowCfg, .rows = s_rows, .count = CHECK_ROWS,
                      .at = at, .steps = steps);
}

static unsigned int reached(unsigned int at)
{
    return EMBED_CALL(r2d_skeleton_graph_row.reached, R2dSkeletonGraphRowCfg, .rows = s_rows, .count = CHECK_ROWS,
                      .at = at);
}

static int alone(unsigned int at)
{
    return EMBED_CALL(r2d_skeleton_graph_row.alone, R2dSkeletonGraphRowCfg, .rows = s_rows, .count = CHECK_ROWS,
                      .at = at);
}

// the dots of the rows from `from` up to `to` on, and each other dot off
static void rows_shown(unsigned int from, unsigned int to)
{
    for (unsigned int at = 0u; at < CHECK_ROWS; at += 1u)
    {
        s_rows[at].shown = ((at >= from) && (at < to)) ? 1u : 0u;
    }
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    row_put(0u, REDDO2D_DOPESHEET_OVERVIEW, REDDO2D_NONE, 0u);
    row_put(1u, REDDO2D_DOPESHEET_RECORD, REDDO2D_NONE, 0u);
    row_put(2u, REDDO2D_DOPESHEET_TIMELINE, REDDO2D_TIMELINE_ROTATE, 0u);
    row_put(3u, REDDO2D_DOPESHEET_TIMELINE, REDDO2D_TIMELINE_TRANSLATE, 0u);
    row_put(4u, REDDO2D_DOPESHEET_TIMELINE, REDDO2D_TIMELINE_TRANSLATE, 1u);
    row_put(5u, REDDO2D_DOPESHEET_RECORD, REDDO2D_NONE, 0u);
    row_put(6u, REDDO2D_DOPESHEET_TIMELINE, REDDO2D_TIMELINE_SCALE, 0u);
    row_put(7u, REDDO2D_DOPESHEET_TIMELINE, REDDO2D_TIMELINE_SCALE, 1u);
    row_put(8u, REDDO2D_DOPESHEET_RECORD, REDDO2D_TIMELINE_EVENT, 0u);
    cli_check((stepped(0u, 3LL) == 3u) && (stepped(3u, 1LL) == 5u) && (stepped(6u, 1LL) == 8u),
              "a step goes past the curves with no name");
    cli_check((stepped(5u, -1LL) == 3u) && (stepped(8u, -1LL) == 6u) && (stepped(4u, 0LL) == 3u),
              "a step back and a step of 0 give the row of the name");
    cli_check((stepped(8u, 1LL) == CHECK_ROWS) && (stepped(3u, 90LL) == CHECK_ROWS) && (stepped(3u, -90LL) == 0u) &&
                  (stepped(CHECK_ROWS, -1LL) == 8u),
              "a step past an end stops there");
    cli_check((reached(0u) == CHECK_ROWS) && (reached(1u) == 5u) && (reached(5u) == 8u) && (reached(2u) == 3u) &&
                  (reached(3u) == 5u) && (reached(8u) == CHECK_ROWS),
              "a dot sets the rows under it, and the dot of a bone leaves out the event");
    int dotted = 1;
    for (unsigned int at = 0u; at < CHECK_ROWS; at += 1u)
    {
        const int wanted = (at != 0u) && (at != 1u) && (at != 5u);
        dotted = dotted && (EMBED_CALL(r2d_skeleton_graph_row.dotted, R2dSkeletonGraphRowCfg, .rows = s_rows,
                                       .count = CHECK_ROWS, .at = at) == wanted);
    }
    cli_check(dotted, "each property and the event keep a dot of their own");
    rows_shown(3u, 5u);
    cli_check(alone(3u) && !alone(1u) && !alone(2u) && !alone(0u), "Translate alone is on show");
    rows_shown(1u, 5u);
    cli_check(alone(1u) && !alone(3u) && !alone(5u), "the first bone alone is on show");
    rows_shown(0u, CHECK_ROWS);
    cli_check(alone(0u) && !alone(1u), "with each dot on, the overview alone covers them");
    return cli_on_check();
}
