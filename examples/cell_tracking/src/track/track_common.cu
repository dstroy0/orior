// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../../../includes/base/error_frame/error_note.h"
#include "embed_types.h"
#include "track.h"

#include "memoria_operor/memoria_operor.h"

void track_error_report(const char *what, const EngineError *error)
{
    static const char *const TYPES[4] = {"none", "request", "resource", "logic"};
    // the type is one of the four enumerated values. It re-signs to unsigned int and indexes TYPES exactly
    const unsigned int type = ((unsigned int)error->type < 4u) ? (unsigned int)error->type : 0u;
    // an address converts to embed_address exactly, and the image base is at or below every address inside the image
    const embed_word base = (embed_word)error->imagebase;
    // an address converts to embed_address exactly
    const embed_word execaddr = (embed_word)error->execaddr;
    // the module is one of the enumerated values. It re-signs to unsigned int exactly
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  ");
        mmgr_line_put(&engine_note.line, what);
        mmgr_line_put(&engine_note.line, ": ");
        mmgr_line_put(&engine_note.line, TYPES[type]);
        mmgr_line_put(&engine_note.line, " error, module ");
        mmgr_line_decimal(&engine_note.line, (unsigned int)error->module, 1u);
        mmgr_line_put(&engine_note.line, ", site ");
        mmgr_line_decimal(&engine_note.line, error->site, 1u);
        mmgr_line_put(&engine_note.line, ", status ");
        mmgr_line_decimal_signed(&engine_note.line, error->status);
        mmgr_line_put(&engine_note.line, ", execaddr +0x");
        mmgr_line_hex(&engine_note.line, (unsigned long long)(execaddr - base), 1u);
        mmgr_line_put(&engine_note.line, ", evacaddr 0x");
        // an address converts to embed_address exactly
        mmgr_line_hex(&engine_note.line, (unsigned long long)(embed_word)error->evacaddr, 1u);
        mmgr_line_put(&engine_note.line, ", frames");
        engine_note_written(&engine_note);
    }
    for (unsigned int frame = 0u; frame < error->frame_count; frame += 1u)
    {
        // an address converts to embed_address exactly
        const embed_word at = (embed_word)error->frames[frame];
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, " +0x");
            mmgr_line_hex(&engine_note.line, (unsigned long long)(at - base), 1u);
            engine_note_written(&engine_note);
        }
    }
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
}

int track_frame_bodies(EngineBuffers *buffers, unsigned int buffer_at, TreeFrame *frame)
{
    EngineBodiesRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0);
    request.residual.volume = buffers->volume;
    request.residual.depth = buffers->depth;
    request.residual.height = buffers->height;
    request.residual.width = buffers->width;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request.residual.smooth_orders, .src = SMOOTH_ORDERS,
               .bytes = EMBED_SIZEOF(request.residual.smooth_orders));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request.residual.background_orders, .src = BACKGROUND_ORDERS,
               .bytes = EMBED_SIZEOF(request.residual.background_orders));
    request.residual.unit_sweep = buffers->unit_sweep;
    request.capacity = buffers->peak_capacity;
    request.bodies = buffers->bodies;
    request.labels = buffers->labels[buffer_at];
    request.positive_words = buffers->positive[buffer_at];
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    request.error = &error;
    EngineLeaves leaves;
    if (engine_frame_bodies(&request, &leaves) == ENGINE_ERROR)
    {
        track_error_report("bodies", &error);
        return 0;
    }
    frame->leaf_count = leaves.leaf_count;
    frame->peaks = leaves.peaks;
    frame->sizes = leaves.sizes;
    frame->sums = leaves.sums;
    frame->moments = leaves.moments;
    frame->touches = leaves.touches;
    frame->joined = leaves.joined;
    frame->joined_count = leaves.joined_count;
    return 1;
}

void track_group_voxels(EngineBuffers *buffers, unsigned int buffer_at, const unsigned int *labels,
                        const TreeFrame *frame)
{
    EngineGroupRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0);
    request.voxels = buffers->depth * buffers->height * buffers->width;
    request.labels = labels;
    request.peaks = frame->peaks;
    request.leaf_count = frame->leaf_count;
    request.leaf_at_peak = buffers->leaf_at_peak[buffer_at];
    request.start = buffers->leaf_start[buffer_at];
    request.grouped = buffers->leaf_voxels[buffer_at];
    engine_group_voxels(&request);
}
