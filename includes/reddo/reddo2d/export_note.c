// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// export_note.c: the warnings of the data export that do not come from its version. A mesh with an internal vertex
// outside of its hull gives one, as Spine gives it. The hull is the first vertices of the mesh, and their places are
// those on the image, as a weight does not move them
#include "../../platform/platform.h"
#include "box_select.h"
#include "export_internal.h"

// the square of the distance from the hull at which a vertex still is on it, in sides of the image
#define EXPORT_NEAR (0.0005f * 0.0005f)

// 1 where the place `place` lies on the line from `one` to `two`, or nearer to it than EXPORT_NEAR
static int export_on_line(const float *place, const float *one, const float *two)
{
    const float across = two[0] - one[0];
    const float down = two[1] - one[1];
    const float x = place[0] - one[0];
    const float y = place[1] - one[1];
    const float square = (across * across) + (down * down);
    // a line of no length is a point, and its share is 0
    const float share = (square > 0.0f) ? (((x * across) + (y * down)) / square) : 0.0f;
    const float held = (share < 0.0f) ? 0.0f : ((share > 1.0f) ? 1.0f : share);
    const float left = x - (held * across);
    const float top = y - (held * down);
    return ((left * left) + (top * top)) <= EXPORT_NEAR;
}

// 1 where the place `place` is inside the hull of the `count` places at `hull`, or on it
static int export_hulled(const float *place, const float *hull, unsigned int count)
{
    int held = EMBED_CALL(reddo2d_box_select.inside, Reddo2dBoxSelectCfg, .from = {place[0], place[1]},
                          .places_read = hull, .count = count);
    for (unsigned int at = 0u; !held && (at < count); at += 1u)
    {
        const unsigned int next = ((at + 1u) < count) ? (at + 1u) : 0u;
        held = export_on_line(place, &hull[2u * (embed_word)at], &hull[2u * (embed_word)next]);
    }
    return held;
}

void export_meshes_noted(const Reddo2dSkeleton *skeleton, PlatformText *notes)
{
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const mesh = &skeleton->attachments[at];
        // the read holds the hull to the count of the vertices, and each vertex has two numbers of `uvs`
        const unsigned int hull =
            (mesh->type == REDDO2D_ATTACHMENT_MESH) ? (unsigned int)mesh->value[REDDO2D_ATTACHMENT_HULL] : 0u;
        const float *const places = &skeleton->numbers[mesh->first_uv];
        int held = 1;
        for (unsigned int vertex = hull; held && (hull != 0u) && (vertex < (mesh->uvs / 2u)); vertex += 1u)
        {
            held = export_hulled(&places[2u * (embed_word)vertex], places, hull);
        }
        if (!held)
        {
            mmgr_line_decimal(&notes->line, mesh->line, 1u);
            mmgr_line_put(&notes->line, ": a mesh with an internal vertex outside the hull: ");
            mmgr_line_put(&notes->line, mesh->name);
            mmgr_line_ch(&notes->line, '\n');
        }
    }
}
