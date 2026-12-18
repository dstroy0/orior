// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_curve.c: the curve of its own of a key across a write of the Dopesheet. The take keeps each handle against
// its key. A cx becomes a part of the step to the next key. A cy becomes an offset from the value at its end of the
// step. The write puts the handles back against the new times and values, as Spine moves the handles with their keys.
// Thus
// a move, a copy, a delete or a new value keeps the shape of each curve
#include "cellularum_laboro/cellularum_laboro.h"
#include "dopesheet_internal.h"
#include "statement.h"

// the words of the curves, in the order of their codes
static const char *const s_curve_words[] = {"linear", "stepped", "bezier"};

void dopesheet_curve_taken(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key, const Reddo2dKey *next,
                           Reddo2dDopesheetEntry *entry)
{
    float ends[REDDO2D_CURVES] = {0.0f};
    entry->timeline = key->timeline;
    entry->owned = key->owned;
    entry->own = key->own;
    entry->curves = EMBED_CALL(reddo2d_skeleton.curves, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .key_read = key,
                               .values_out = entry->values);
    if (next != NULL)
    {
        (void)EMBED_CALL(reddo2d_skeleton.curves, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .key_read = next,
                         .values_out = ends, .end = 1);
    }
    // a key with no next key keeps its handles at a step of one second and no rise
    const double span = ((next != NULL) && (next->time > key->time)) ? (next->time - key->time) : 1.0;
    entry->span = span;
    for (unsigned int curve = 0u; curve < entry->curves; curve += 1u)
    {
        const float *const handles = key->handles[curve];
        const float end = (next != NULL) ? ends[curve] : entry->values[curve];
        entry->rise[curve] = end - entry->values[curve];
        // a part of a step and an offset of a value lie far inside the range of a float
        entry->handles[curve][0] = (float)(((double)handles[0] - key->time) / span);
        entry->handles[curve][1] = handles[1] - entry->values[curve];
        entry->handles[curve][2] = (float)(((double)handles[2] - key->time) / span);
        entry->handles[curve][3] = handles[3] - end;
    }
}

void dopesheet_curve_put(VerbaLinea *out, StatementLine statement, const Reddo2dDopesheetEntry *entry, double time,
                         const Reddo2dDopesheetEntry *next, double next_time)
{
    const char *const close =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = statement.text, .cap = statement.length, .byte = ')');
    // the bracket, where found, lies inside the statement
    const unsigned int kept = (close != NULL) ? (unsigned int)(close - statement.text) + 1u : statement.length;
    (void)mmgr_line_put_n(out, statement.text, kept);
    const unsigned int own = (entry->own <= REDDO2D_CURVE_BEZIER) ? entry->own : REDDO2D_CURVE_LINEAR;
    mmgr_line_put(out, " curve ");
    mmgr_line_put(out, s_curve_words[own]);
    const double span = (next != NULL) ? (next_time - time) : entry->span;
    for (unsigned int curve = 0u; (own == REDDO2D_CURVE_BEZIER) && (curve < entry->curves); curve += 1u)
    {
        const float *const handles = entry->handles[curve];
        const float value = entry->values[curve];
        // a deform key ends its step at 1, and a key with no next key keeps the rise of its take
        const float end = (next == NULL)                                 ? (value + entry->rise[curve])
                          : (entry->timeline == REDDO2D_TIMELINE_DEFORM) ? 1.0f
                                                                         : next->values[curve];
        const double numbers[4] = {time + ((double)handles[0] * span), (double)(value + handles[1]),
                                   time + ((double)handles[2] * span), (double)(end + handles[3])};
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            mmgr_line_ch(out, ' ');
            dopesheet_number_put(out, numbers[at]);
        }
    }
    mmgr_line_ch(out, '\n');
}
