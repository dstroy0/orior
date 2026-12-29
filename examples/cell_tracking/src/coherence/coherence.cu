// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#include "base/error_frame/error_note.h"
#include "platform/platform.h"
#include "coherence.h"

#include "../../../../src/cu/engine/analysis/shift_agreement/shift_agreement.h"
#include "../../../../src/cu/engine/runtime/radix_keys/radix_keys.h"
#include "answer_key.h"
#include "track.h"
#include "vis_png.h"

#include "memoria_operor/memoria_operor.h"

void links_of_node(const NodeIndex *index, unsigned int node, const unsigned int **first, unsigned int *count)
{
    const unsigned int frame = index->node_frame[node];
    const TreeFrame *const tree = &index->frames[frame];
    if (tree->link_start == EMBED_NULL)
    {
        *first = EMBED_NULL;
        *count = 0u;
        return;
    }
    const unsigned int object = node - index->node_offset[frame];
    *first = &tree->link_target[tree->link_start[object]];
    *count = tree->link_start[object + 1u] - tree->link_start[object];
}

static unsigned int frame_of_unified(const CoherenceInputs *inputs, unsigned int unified)
{
    unsigned int low = 0u;
    unsigned int high = inputs->frame_count;
    while (low + 1u < high)
    {
        const unsigned int middle = low + (high - low) / 2u;
        if (inputs->unified_first[middle] <= unified)
        {
            low = middle;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

int export_capacity(const EngineBuffers *buffers, const CoherenceInputs *inputs, const char *directory)
{
    char path[ENGINE_PATH_CAPACITY];
    VerbaLinea formed_line_1 = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&formed_line_1, directory);
    mmgr_line_put(&formed_line_1, "/");
    mmgr_line_put(&formed_line_1, inputs->sample);
    mmgr_line_put(&formed_line_1, ".room");
    (void)mmgr_line_finish(&formed_line_1);
    const int written = (int)formed_line_1.at;
    const embed_word unified = inputs->unified_first[inputs->frame_count];
    const unsigned int link_total = inputs->unified_start[unified];
    unsigned long long *const cells =
        (unsigned long long *)platform_cell_cleared((unified + 1u) * 12u, EMBED_SIZEOF(unsigned long long),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const frame_table =
        (unsigned int *)platform_cell_cleared(((embed_word)inputs->frame_count + 1u) * 12u, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const links =
        (unsigned int *)platform_cell_taken(((embed_word)link_total + 1u) * 3u * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    // The count pass: each joined pair of a frame gives at most one contact
    embed_word contact_capacity = 0u;
    for (unsigned int frame = 0u; frame < inputs->frame_count; frame += 1u)
    {
        contact_capacity += inputs->frames[frame].joined_count;
    }
    embed_word contact_total = 0u;
    unsigned int *const contacts =
        (unsigned int *)platform_cell_taken((contact_capacity + 1u) * 3u * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = (written > 0) && ((embed_word)written < EMBED_SIZEOF(path)) && (cells != EMBED_NULL) &&
             (frame_table != EMBED_NULL) && (links != EMBED_NULL) && (contacts != EMBED_NULL);

    for (unsigned int frame = 0u; (ok != 0) && (frame < inputs->frame_count); frame += 1u)
    {
        const TreeFrame *const tree = &inputs->frames[frame];
        for (unsigned int leaf = 0u; leaf < tree->leaf_count; leaf += 1u)
        {
            const unsigned int object = inputs->unified_of[inputs->node_offset[frame] + tree->object_of[leaf]];
            unsigned long long *const cell = &cells[(embed_word)object * 12u];
            cell[0] += tree->sizes[leaf];
            cell[1] += tree->sums[(embed_word)leaf * 3u];
            cell[2] += tree->sums[(embed_word)leaf * 3u + 1u];
            cell[3] += tree->sums[(embed_word)leaf * 3u + 2u];
            for (unsigned int moment = 0u; (tree->moments != EMBED_NULL) && (moment < 6u); moment += 1u)
            {
                cell[4u + moment] += tree->moments[(embed_word)leaf * 6u + moment];
            }
            cell[10] += 1u;
            cell[11] += (tree->exposed != EMBED_NULL) ? tree->exposed[leaf] : 0u;
        }
        unsigned long long *const keys = (unsigned long long *)platform_cell_taken(
            ((embed_word)tree->joined_count + 1u) * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner,
            PLATFORM_TIER_TEMPORARY);
        ok = (keys != EMBED_NULL);
        unsigned int key_count = 0u;
        for (unsigned int pair = 0u; (ok != 0) && (tree->contact_faces != EMBED_NULL) && (pair < tree->joined_count);
             pair += 1u)
        {
            const unsigned int first =
                inputs->unified_of[inputs->node_offset[frame] + tree->object_of[tree->joined[2u * pair]]];
            const unsigned int second =
                inputs->unified_of[inputs->node_offset[frame] + tree->object_of[tree->joined[2u * pair + 1u]]];
            if ((first == second) || (tree->contact_faces[pair] == 0u))
            {
                continue;
            }
            cells[(embed_word)first * 12u + 11u] += tree->contact_faces[pair];
            cells[(embed_word)second * 12u + 11u] += tree->contact_faces[pair];
            const unsigned int low = ((first < second) ? first : second) - inputs->unified_first[frame];
            const unsigned int high = ((first < second) ? second : first) - inputs->unified_first[frame];
            keys[key_count] =
                ((unsigned long long)low << 42u) | ((unsigned long long)high << 20u) | tree->contact_faces[pair];
            key_count += 1u;
        }
        ok = (ok != 0) && radix_sort_keys(keys, key_count);
        frame_table[(embed_word)frame * 12u] = tree->time;
        frame_table[(embed_word)frame * 12u + 1u] = (tree->forward != EMBED_NULL) ? 1u : 0u;
        for (unsigned int axis = 0u; axis < 3u; axis += 1u)
        {
            frame_table[(embed_word)frame * 12u + 2u + axis] = (unsigned int)tree->lag_to_next[axis];
        }
        frame_table[(embed_word)frame * 12u + 5u] = inputs->unified_first[frame];
        frame_table[(embed_word)frame * 12u + 6u] = inputs->unified_first[frame + 1u] - inputs->unified_first[frame];
        frame_table[(embed_word)frame * 12u + 9u] = (unsigned int)contact_total;
        for (unsigned int at = 0u; (ok != 0) && (at < key_count);)
        {
            const unsigned long long pair = keys[at] >> 20u;
            unsigned long long faces = 0ULL;
            while ((at < key_count) && ((keys[at] >> 20u) == pair))
            {
                faces += keys[at] & 0xFFFFFULL;
                at += 1u;
            }
            if (contact_total == contact_capacity)
            {
                ok = 0;
                break;
            }
            contacts[contact_total * 3u] = (unsigned int)(pair >> 22u);
            contacts[contact_total * 3u + 1u] = (unsigned int)(pair & 0x3FFFFFULL);
            contacts[contact_total * 3u + 2u] = (unsigned int)faces;
            contact_total += 1u;
        }
        frame_table[(embed_word)frame * 12u + 10u] =
            (unsigned int)contact_total - frame_table[(embed_word)frame * 12u + 9u];
        platform_cell_released(keys, platform_place_g_program_owner);
    }
    for (unsigned int link = 0u; (ok != 0) && (link < link_total); link += 1u)
    {
        const unsigned int source = (unsigned int)(inputs->unified_link[link] >> 32u);
        const unsigned int child = (unsigned int)(inputs->unified_link[link] & 0xFFFFFFFFULL);
        const unsigned int frame = frame_of_unified(inputs, source);
        links[3u * link] = frame;
        links[3u * link + 1u] = source - inputs->unified_first[frame];
        links[3u * link + 2u] = child - inputs->unified_first[frame + 1u];
        if (frame_table[(embed_word)frame * 12u + 8u] == 0u)
        {
            frame_table[(embed_word)frame * 12u + 7u] = link;
        }
        frame_table[(embed_word)frame * 12u + 8u] += 1u;
    }

    unsigned int edge_total = 0u;
    for (unsigned int edge = 0u; edge < inputs->key->edge_count; edge += 1u)
    {
        edge_total += (inputs->edge_status[edge] >= 0) ? 1u : 0u;
    }
    PlatformFile *const out = (ok != 0) ? platform_file_open(path, "wb") : EMBED_NULL;
    ok = (out != EMBED_NULL);
    if (ok != 0)
    {
        const unsigned int header[12] = {0x31525443u,
                                         1u,
                                         inputs->frame_count,
                                         buffers->depth,
                                         buffers->height,
                                         buffers->width,
                                         (unsigned int)unified,
                                         link_total,
                                         (unsigned int)contact_total,
                                         inputs->key->node_count,
                                         edge_total,
                                         0u};
        platform_file_write_items(header, EMBED_SIZEOF(unsigned int), 12u, out);
        platform_file_write_items(frame_table, EMBED_SIZEOF(unsigned int), (embed_word)inputs->frame_count * 12u, out);
        platform_file_write_items(cells, EMBED_SIZEOF(unsigned long long), unified * 12u, out);
        platform_file_write_items(links, EMBED_SIZEOF(unsigned int), (embed_word)link_total * 3u, out);
        platform_file_write_items(contacts, EMBED_SIZEOF(unsigned int), contact_total * 3u, out);
        for (unsigned int node = 0u; node < inputs->key->node_count; node += 1u)
        {
            const int *const place = &inputs->key->node_coordinates[(embed_word)node * 4u];
            int record[7] = {(int)(inputs->key->node_identity[node] & 0xFFFFFFFFLL),
                             (int)(inputs->key->node_identity[node] >> 32),
                             place[0],
                             place[1],
                             place[2],
                             place[3],
                             -1};
            if ((place[0] >= 0) && ((unsigned int)place[0] < inputs->volume_frames) && (inputs->node_leaf[node] >= 0))
            {
                const int frame = inputs->tree_index_of_time[place[0]];
                if (frame >= 0)
                {
                    const unsigned int id =
                        inputs->unified_of[inputs->node_offset[(unsigned int)frame] +
                                           inputs->frames[frame].object_of[(unsigned int)inputs->node_leaf[node]]];
                    record[6] = (int)(id - inputs->unified_first[frame]);
                }
            }
            platform_file_write_items(record, EMBED_SIZEOF(int), 7u, out);
        }
        for (unsigned int edge = 0u; edge < inputs->key->edge_count; edge += 1u)
        {
            const int status = inputs->edge_status[edge];
            if (status < 0)
            {
                continue;
            }
            int record[9] = {(int)node_index_of(inputs->key, inputs->key->edge_ends[2u * edge]),
                             (int)node_index_of(inputs->key, inputs->key->edge_ends[2u * edge + 1u]),
                             status,
                             0,
                             0,
                             0,
                             -1,
                             -1,
                             -1};
            if (status != 4)
            {
                const int time = inputs->key->node_coordinates[(embed_word)record[0] * 4u];
                const int frame = inputs->tree_index_of_time[time];
                const TreeFrame *const tree = &inputs->frames[frame];
                const unsigned int leaf = (unsigned int)inputs->node_leaf[record[0]];
                const int *const carried =
                    (tree->forward_lag != EMBED_NULL) ? &tree->forward_lag[3u * leaf] : tree->lag_to_next;
                const unsigned int plane = buffers->height * buffers->width;
                record[3] = carried[0];
                record[4] = carried[1];
                record[5] = carried[2];
                record[6] = (int)(tree->peaks[leaf] / plane);
                record[7] = (int)((tree->peaks[leaf] % plane) / buffers->width);
                record[8] = (int)((tree->peaks[leaf] % plane) % buffers->width);
            }
            platform_file_write_items(record, EMBED_SIZEOF(int), 9u, out);
        }
        ok = (platform_file_failed(out) == 0);
        platform_file_close(out);
    }
    platform_cell_released(cells, platform_place_g_program_owner);
    platform_cell_released(frame_table, platform_place_g_program_owner);
    platform_cell_released(links, platform_place_g_program_owner);
    platform_cell_released(contacts, platform_place_g_program_owner);
    return ok;
}

static unsigned int object_cell_of_node(const CoherenceInputs *inputs, long node)
{
    const int time = (node >= 0L) ? inputs->key->node_coordinates[(embed_word)node * 4u] : -1;
    const bool timed = (time >= 0) && ((unsigned int)time < inputs->volume_frames);
    const int frame = timed ? inputs->tree_index_of_time[time] : -1;
    const bool placed = (frame >= 0) && (inputs->node_leaf[node] >= 0);
    return placed ? inputs->unified_of[inputs->node_offset[(unsigned int)frame] +
                                       inputs->frames[frame].object_of[(unsigned int)inputs->node_leaf[node]]]
                  : 0xFFFFFFFFu;
}

int export_object(const EngineBuffers *buffers, const CoherenceInputs *inputs, const unsigned int *runs,
                  const unsigned int *first_run, const unsigned int *leaf_runs, const TreeRules *rules)
{
    char path[ENGINE_PATH_CAPACITY];
    VerbaLinea formed_line_2 = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&formed_line_2, rules->object_directory);
    mmgr_line_put(&formed_line_2, "/");
    mmgr_line_put(&formed_line_2, inputs->sample);
    mmgr_line_put(&formed_line_2, ".vbo");
    (void)mmgr_line_finish(&formed_line_2);
    const int written = (int)formed_line_2.at;
    const unsigned int frame_count = inputs->frame_count;
    const unsigned int cell_count = inputs->unified_first[frame_count];
    const unsigned int link_count = inputs->unified_start[cell_count];
    const unsigned int run_count = first_run[frame_count];
    unsigned int leaf_count = 0u;
    unsigned int edge_count = 0u;
    for (unsigned int frame = 0u; frame < frame_count; frame += 1u)
    {
        leaf_count += inputs->frames[frame].leaf_count;
    }
    for (unsigned int edge = 0u; edge < inputs->key->edge_count; edge += 1u)
    {
        edge_count += (unsigned int)(inputs->edge_status[edge] >= 0);
    }
    unsigned int *const frame_table =
        (unsigned int *)platform_cell_cleared(((embed_word)frame_count + 1u) * 10u, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const leaves =
        (unsigned int *)platform_cell_taken(((embed_word)leaf_count + 1u) * 4u * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const sums = (unsigned long long *)platform_cell_cleared(
        ((embed_word)cell_count + 1u) * 4u, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner,
        PLATFORM_TIER_TEMPORARY);
    unsigned int *const cells =
        (unsigned int *)platform_cell_taken(((embed_word)cell_count + 1u) * 4u * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const links =
        (unsigned int *)platform_cell_taken(((embed_word)link_count + 1u) * 2u * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const edges =
        (unsigned int *)platform_cell_taken(((embed_word)edge_count + 1u) * 3u * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = (written > 0) && ((embed_word)written < EMBED_SIZEOF(path)) && frame_table && leaves && sums && cells &&
             links && edges;

    unsigned int leaf_base = 0u;
    unsigned int aberrant_leaves = 0u;
    unsigned int aberrant_voxels = 0u;
    for (unsigned int frame = 0u; ok && (frame < frame_count); frame += 1u)
    {
        const TreeFrame *const tree = &inputs->frames[frame];
        unsigned int *const row = &frame_table[(embed_word)frame * 10u];
        row[0] = tree->time;
        row[1] = leaf_base;
        row[2] = tree->leaf_count;
        row[3] = first_run[frame];
        row[4] = first_run[frame + 1u] - first_run[frame];
        row[5] = inputs->unified_first[frame];
        row[6] = inputs->unified_first[frame + 1u] - inputs->unified_first[frame];
        row[7] = inputs->unified_start[inputs->unified_first[frame]];
        row[8] = inputs->unified_start[inputs->unified_first[frame + 1u]] - row[7];
        for (unsigned int leaf = 0u; leaf < tree->leaf_count; leaf += 1u)
        {
            const unsigned int cell = inputs->unified_of[inputs->node_offset[frame] + tree->object_of[leaf]];
            const unsigned int *const range = &leaf_runs[2u * ((embed_word)leaf_base + leaf)];
            unsigned int *const record = &leaves[4u * ((embed_word)leaf_base + leaf)];
            record[0] = cell;
            record[1] = frame;
            record[2] = range[0];
            record[3] = range[1];
            unsigned int length = 0u;
            for (unsigned int run = range[0]; run < range[0] + range[1]; run += 1u)
            {
                length += runs[(2u * (embed_word)run) + 1u];
            }
            const unsigned int over = (unsigned int)(length > tree->sizes[leaf]);
            aberrant_leaves += (unsigned int)(length != tree->sizes[leaf]);
            aberrant_voxels += (over * (length - tree->sizes[leaf])) + ((1u - over) * (tree->sizes[leaf] - length));
            sums[4u * (embed_word)cell] += tree->sizes[leaf];
            sums[(4u * (embed_word)cell) + 1u] += tree->sums[3u * (embed_word)leaf];
            sums[(4u * (embed_word)cell) + 2u] += tree->sums[(3u * (embed_word)leaf) + 1u];
            sums[(4u * (embed_word)cell) + 3u] += tree->sums[(3u * (embed_word)leaf) + 2u];
        }
        leaf_base += tree->leaf_count;
    }
    unsigned int wide_sums = 0u;
    for (embed_word at = 0u; ok && (at < (embed_word)cell_count * 4u); at += 1u)
    {
        wide_sums += (unsigned int)!!(sums[at] >> 32u);
        cells[at] = (unsigned int)sums[at];
    }
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  object ");
        mmgr_line_put(&engine_note.line, inputs->sample);
        mmgr_line_put(&engine_note.line, ": ");
        mmgr_line_decimal(&engine_note.line, aberrant_leaves, 1u);
        mmgr_line_put(&engine_note.line, " aberrant leaves, ");
        mmgr_line_decimal(&engine_note.line, aberrant_voxels, 1u);
        mmgr_line_put(&engine_note.line, " aberrant voxels, ");
        mmgr_line_decimal(&engine_note.line, wide_sums, 1u);
        mmgr_line_put(&engine_note.line, " wide sums");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    for (unsigned int link = 0u; ok && (link < link_count); link += 1u)
    {
        links[2u * link] = (unsigned int)(inputs->unified_link[link] >> 32u);
        links[(2u * link) + 1u] = (unsigned int)(inputs->unified_link[link] & 0xFFFFFFFFULL);
    }
    unsigned int scored = 0u;
    for (unsigned int edge = 0u; ok && (edge < inputs->key->edge_count); edge += 1u)
    {
        const long source = node_index_of(inputs->key, inputs->key->edge_ends[2u * edge]);
        const long target = node_index_of(inputs->key, inputs->key->edge_ends[(2u * edge) + 1u]);
        edges[3u * scored] = object_cell_of_node(inputs, source);
        edges[(3u * scored) + 1u] = object_cell_of_node(inputs, target);
        edges[(3u * scored) + 2u] = (unsigned int)inputs->edge_status[edge];
        scored += (unsigned int)(inputs->edge_status[edge] >= 0);
    }

    // The object is the pair the engine view draws: the .vbo contains the header, frames, leaves, cells, runs and the
    // .cfg padded to a word, and the .ibo contains its own four-word header, the links and the edges. A run is two
    // words, its first voxel in the frame and its length. The view positions the .ibo straight after the .vbo in one
    // buffer; every offset it reads into the .ibo starts at the .vbo's word count.
    PlatformFile *const out = ok ? platform_file_open(path, "wb") : EMBED_NULL;
    ok = ok && out;
    if (ok)
    {
        const unsigned int cfg_bytes = (unsigned int)rules->cfg_length;
        const unsigned char padding[4] = {0u, 0u, 0u, 0u};
        const unsigned int header[16] = {
            0x314F4256u, 2u,         frame_count, buffers->depth, buffers->height, buffers->width,  leaf_count,
            run_count,   cell_count, link_count,  edge_count,     aberrant_leaves, aberrant_voxels, wide_sums,
            cfg_bytes,   0u};
        ok = (platform_file_write_items(header, EMBED_SIZEOF(unsigned int), 16u, out) == 16u) &&
             (platform_file_write_items(frame_table, EMBED_SIZEOF(unsigned int), (embed_word)frame_count * 10u, out) ==
              (embed_word)frame_count * 10u) &&
             (platform_file_write_items(leaves, EMBED_SIZEOF(unsigned int), (embed_word)leaf_count * 4u, out) ==
              (embed_word)leaf_count * 4u) &&
             (platform_file_write_items(cells, EMBED_SIZEOF(unsigned int), (embed_word)cell_count * 4u, out) ==
              (embed_word)cell_count * 4u) &&
             (platform_file_write_items(runs, EMBED_SIZEOF(unsigned int), (embed_word)run_count * 2u, out) ==
              (embed_word)run_count * 2u) &&
             (platform_file_write_items(rules->cfg_text, 1u, cfg_bytes, out) == cfg_bytes) &&
             (platform_file_write_items(padding, 1u, (4u - (cfg_bytes & 3u)) & 3u, out) ==
              ((4u - (cfg_bytes & 3u)) & 3u));
        ok = (platform_file_close(out) == 0) && ok;
    }
    VerbaLinea formed_line_3 = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&formed_line_3, rules->object_directory);
    mmgr_line_put(&formed_line_3, "/");
    mmgr_line_put(&formed_line_3, inputs->sample);
    mmgr_line_put(&formed_line_3, ".ibo");
    (void)mmgr_line_finish(&formed_line_3);
    const int index_written = (int)formed_line_3.at;
    ok = ok && (index_written > 0) && ((embed_word)index_written < EMBED_SIZEOF(path));
    PlatformFile *const index = ok ? platform_file_open(path, "wb") : EMBED_NULL;
    ok = ok && index;
    if (ok)
    {
        const unsigned int index_header[4] = {0x314F4249u, 1u, link_count, edge_count};
        ok = (platform_file_write_items(index_header, EMBED_SIZEOF(unsigned int), 4u, index) == 4u) &&
             (platform_file_write_items(links, EMBED_SIZEOF(unsigned int), (embed_word)link_count * 2u, index) ==
              (embed_word)link_count * 2u) &&
             (platform_file_write_items(edges, EMBED_SIZEOF(unsigned int), (embed_word)edge_count * 3u, index) ==
              (embed_word)edge_count * 3u);
        ok = (platform_file_close(index) == 0) && ok;
    }
    platform_cell_released(frame_table, platform_place_g_program_owner);
    platform_cell_released(leaves, platform_place_g_program_owner);
    platform_cell_released(sums, platform_place_g_program_owner);
    platform_cell_released(cells, platform_place_g_program_owner);
    platform_cell_released(links, platform_place_g_program_owner);
    platform_cell_released(edges, platform_place_g_program_owner);
    return ok;
}

int read_coherence(EngineBuffers *buffers, const CoherenceInputs *inputs, PlatformFile *out)
{
    const AnswerKey *const key = inputs->key;
    const embed_word voxels = (embed_word)buffers->depth * buffers->height * buffers->width;
    const embed_word words = (voxels + 63u) / 64u;
    const unsigned int plane = buffers->height * buffers->width;
    unsigned char *const failing_time = (unsigned char *)platform_cell_cleared(
        (embed_word)inputs->volume_frames + 1u, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int *const leaf_at_peak[2] = {
        (int *)platform_cell_taken(voxels * EMBED_SIZEOF(int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY),
        (int *)platform_cell_taken(voxels * EMBED_SIZEOF(int), platform_place_g_program_owner,
                                   PLATFORM_TIER_TEMPORARY)};
    unsigned long long *const mask = (unsigned long long *)platform_cell_taken(
        words * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const leaf_in_cell =
        (unsigned char *)platform_cell_taken(voxels / 8u + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const unified_size =
        (unsigned int *)platform_cell_cleared((embed_word)inputs->unified_count + 1u, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const landing =
        (unsigned int *)platform_cell_cleared((embed_word)inputs->unified_count + 1u, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const touched =
        (unsigned int *)platform_cell_taken(((embed_word)inputs->unified_count + 1u) * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    // the voxels of one cell, which the volume bounds
    const embed_word cell_capacity = voxels + 1u;
    unsigned int *const cell_voxels = (unsigned int *)platform_cell_taken(
        cell_capacity * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = (failing_time != EMBED_NULL) && (leaf_at_peak[0] != EMBED_NULL) && (leaf_at_peak[1] != EMBED_NULL) &&
             (mask != EMBED_NULL) && (leaf_in_cell != EMBED_NULL) && (unified_size != EMBED_NULL) &&
             (landing != EMBED_NULL) && (touched != EMBED_NULL) && (cell_voxels != EMBED_NULL) &&
             (inputs->volume != EMBED_NULL);
    for (embed_word voxel = 0u; (ok != 0) && (voxel < voxels); voxel += 1u)
    {
        leaf_at_peak[0][voxel] = -1;
        leaf_at_peak[1][voxel] = -1;
    }
    for (unsigned int edge = 0u; (ok != 0) && (edge < key->edge_count); edge += 1u)
    {
        if ((inputs->edge_status[edge] >= 1) && (inputs->edge_status[edge] <= 3))
        {
            const long source = node_index_of(key, key->edge_ends[2u * edge]);
            failing_time[(unsigned int)key->node_coordinates[(embed_word)source * 4u]] = 1u;
        }
    }

    for (unsigned int frame = 0u; (ok != 0) && (frame + 1u < inputs->frame_count); frame += 1u)
    {
        const TreeFrame *const earlier = &inputs->frames[frame];
        if ((failing_time[earlier->time] == 0u) || (earlier->forward == EMBED_NULL))
        {
            continue;
        }
        TreeFrame tree_frames[2];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = tree_frames, .bytes = EMBED_SIZEOF(tree_frames), .val = 0);
        for (unsigned int at = 0u; (ok != 0) && (at < 2u); at += 1u)
        {
            ok = ((earlier->time + at) < inputs->volume_frames);
            if (ok != 0)
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = buffers->volume,
                           .src = &inputs->volume[(embed_word)(earlier->time + at) * voxels],
                           .bytes = voxels * EMBED_SIZEOF(unsigned short));
            }
            ok = (ok != 0) && (track_frame_bodies(buffers, at, &tree_frames[at]) != 0);
            for (unsigned int leaf = 0u; (ok != 0) && (leaf < tree_frames[at].leaf_count); leaf += 1u)
            {
                leaf_at_peak[at][tree_frames[at].peaks[leaf]] = (int)leaf;
            }
        }
        const unsigned int *const labels_before = buffers->labels[0];
        const unsigned int *const labels_after = buffers->labels[1];
        const unsigned long long *const positive_before = buffers->positive[0];
        const unsigned long long *const positive_after = buffers->positive[1];
        const unsigned int offset_before = inputs->node_offset[frame];
        const unsigned int offset_after = inputs->node_offset[frame + 1u];
        const TreeFrame *const later = &inputs->frames[frame + 1u];

        for (embed_word voxel = 0u; (ok != 0) && (voxel < voxels); voxel += 1u)
        {
            if (((positive_after[voxel / 64u] >> (voxel % 64u)) & 1ULL) == 0ULL)
            {
                continue;
            }
            const int leaf = leaf_at_peak[1][labels_after[voxel]];
            if (leaf >= 0)
            {
                unified_size[inputs->unified_of[offset_after + later->object_of[(unsigned int)leaf]]] += 1u;
            }
        }

        for (unsigned int edge = 0u; (ok != 0) && (edge < key->edge_count); edge += 1u)
        {
            const int status = inputs->edge_status[edge];
            if ((status < 0) || (status > 3))
            {
                continue;
            }
            const long source = node_index_of(key, key->edge_ends[2u * edge]);
            const long target = node_index_of(key, key->edge_ends[2u * edge + 1u]);
            const int *const from = &key->node_coordinates[(embed_word)source * 4u];
            const int *const to = &key->node_coordinates[(embed_word)target * 4u];
            if (((unsigned int)from[0] != earlier->time) || ((unsigned int)to[0] != earlier->time + 1u))
            {
                continue;
            }
            const unsigned int cell =
                inputs->unified_of[offset_before + earlier->object_of[(unsigned int)inputs->node_leaf[source]]];
            const unsigned int true_target =
                inputs->unified_of[offset_after + later->object_of[(unsigned int)inputs->node_leaf[target]]];

            EMBED_CALL(memor.set, MemoriaCfg, .dst = leaf_in_cell, .bytes = voxels / 8u + 1u, .val = 0);
            unsigned int leaves = 0u;
            for (unsigned int leaf = 0u; leaf < earlier->leaf_count; leaf += 1u)
            {
                if (inputs->unified_of[offset_before + earlier->object_of[leaf]] == cell)
                {
                    leaf_in_cell[leaf / 8u] |= (unsigned char)(1u << (leaf % 8u));
                    leaves += 1u;
                }
            }
            EMBED_CALL(memor.set, MemoriaCfg, .dst = mask, .bytes = words * EMBED_SIZEOF(unsigned long long), .val = 0);
            embed_word cell_size = 0u;
            for (embed_word voxel = 0u; (ok != 0) && (voxel < voxels); voxel += 1u)
            {
                if (((positive_before[voxel / 64u] >> (voxel % 64u)) & 1ULL) == 0ULL)
                {
                    continue;
                }
                const int leaf = leaf_at_peak[0][labels_before[voxel]];
                if ((leaf < 0) || (((leaf_in_cell[(unsigned int)leaf / 8u] >> ((unsigned int)leaf % 8u)) & 1u) == 0u))
                {
                    continue;
                }
                mask[voxel / 64u] |= 1ULL << (voxel % 64u);
                cell_voxels[cell_size] = (unsigned int)voxel;
                cell_size += 1u;
            }

            ShiftAgreementRequest motion;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &motion, .bytes = EMBED_SIZEOF(motion), .val = 0);
            motion.axes = 3u;
            motion.extents[0] = buffers->depth;
            motion.extents[1] = buffers->height;
            motion.extents[2] = buffers->width;
            for (unsigned int axis = 0u; axis < 3u; axis += 1u)
            {
                motion.weights[axis] = AXIS_WEIGHTS[axis];
            }
            motion.before = mask;
            motion.after = positive_after;
            motion.counts = EMBED_NULL;
            EngineError motion_error;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &motion_error, .bytes = EMBED_SIZEOF(motion_error), .val = 0);
            motion.error = &motion_error;
            ok = (ok != 0) && (cell_size > 0u) && (shift_agreement_run(&motion) == 0L);
            if (motion_error.type != ENGINE_ERROR_NONE)
            {
                track_error_report("motion", &motion_error);
            }
            if (ok == 0)
            {
                break;
            }
            const int true_lag[3] = {to[1] - from[1], to[2] - from[2], to[3] - from[3]};
            const int *const lags[3] = {motion.lag, earlier->lag_to_next, true_lag};
            unsigned long long agreement[3] = {0ULL, 0ULL, 0ULL};
            unsigned int touched_count = 0u;
            for (unsigned int which = 0u; which < 3u; which += 1u)
            {
                for (embed_word member = 0u; member < cell_size; member += 1u)
                {
                    const unsigned int voxel = cell_voxels[member];
                    const unsigned int rest = voxel % plane;
                    const long z = (long)(voxel / plane) + (long)lags[which][0];
                    const long y = (long)(rest / buffers->width) + (long)lags[which][1];
                    const long x = (long)(rest % buffers->width) + (long)lags[which][2];
                    if ((z < 0L) || (z >= (long)buffers->depth) || (y < 0L) || (y >= (long)buffers->height) ||
                        (x < 0L) || (x >= (long)buffers->width))
                    {
                        continue;
                    }
                    const unsigned int landed =
                        (unsigned int)((z * (long)buffers->height + y) * (long)buffers->width + x);
                    if (((positive_after[landed / 64u] >> (landed % 64u)) & 1ULL) == 0ULL)
                    {
                        continue;
                    }
                    agreement[which] += 1ULL;
                    if (which != 1u)
                    {
                        continue;
                    }
                    const int leaf = leaf_at_peak[1][labels_after[landed]];
                    if (leaf >= 0)
                    {
                        const unsigned int object =
                            inputs->unified_of[offset_after + later->object_of[(unsigned int)leaf]];
                        if (landing[object] == 0u)
                        {
                            touched[touched_count] = object;
                            touched_count += 1u;
                        }
                        landing[object] += 1u;
                    }
                }
            }
            unsigned long long land_max = 0ULL;
            unsigned long long land_sumsq = 0ULL;
            for (unsigned int at = 0u; at < touched_count; at += 1u)
            {
                const unsigned long long count = landing[touched[at]];
                land_max = (count > land_max) ? count : land_max;
                land_sumsq += count * count;
            }
            const unsigned int land_true = landing[true_target];
            for (unsigned int at = 0u; at < touched_count; at += 1u)
            {
                landing[touched[at]] = 0u;
            }
            if (out != EMBED_NULL)
            {
                mmgr_line_put(platform_file_line(out), inputs->sample);
                mmgr_line_put(platform_file_line(out), "\t");
                mmgr_line_decimal(platform_file_line(out), earlier->time, 1u);
                mmgr_line_put(platform_file_line(out), "\t");
                mmgr_line_put(platform_file_line(out), EDGE_STATUS_NAMES[status]);
                mmgr_line_put(platform_file_line(out), "\t");
                mmgr_line_decimal(platform_file_line(out), cell_size, 1u);
                mmgr_line_put(platform_file_line(out), "\t");
                mmgr_line_decimal(platform_file_line(out), leaves, 1u);
                mmgr_line_put(platform_file_line(out), "\t");
                mmgr_line_decimal(platform_file_line(out), unified_size[true_target], 1u);
                mmgr_line_put(platform_file_line(out), "\t");
                mmgr_line_decimal_signed(platform_file_line(out), motion.lag[0]);
                mmgr_line_put(platform_file_line(out), "\t");
                mmgr_line_decimal_signed(platform_file_line(out), motion.lag[1]);
                mmgr_line_put(platform_file_line(out), "\t");
                mmgr_line_decimal_signed(platform_file_line(out), motion.lag[2]);
                mmgr_line_put(platform_file_line(out), "\t");
                mmgr_line_decimal_signed(platform_file_line(out), earlier->lag_to_next[0]);
                mmgr_line_put(platform_file_line(out), "\t");
                mmgr_line_decimal_signed(platform_file_line(out), earlier->lag_to_next[1]);
                mmgr_line_put(platform_file_line(out), "\t");
                mmgr_line_decimal_signed(platform_file_line(out), earlier->lag_to_next[2]);
                mmgr_line_put(platform_file_line(out), "\t");
                mmgr_line_decimal_signed(platform_file_line(out), true_lag[0]);
                mmgr_line_put(platform_file_line(out), "\t");
                mmgr_line_decimal_signed(platform_file_line(out), true_lag[1]);
                mmgr_line_put(platform_file_line(out), "\t");
                mmgr_line_decimal_signed(platform_file_line(out), true_lag[2]);
                mmgr_line_put(platform_file_line(out), "\t");
                mmgr_line_decimal(platform_file_line(out), agreement[0], 1u);
                mmgr_line_put(platform_file_line(out), "\t");
                mmgr_line_decimal(platform_file_line(out), agreement[1], 1u);
                mmgr_line_put(platform_file_line(out), "\t");
                mmgr_line_decimal(platform_file_line(out), agreement[2], 1u);
                mmgr_line_put(platform_file_line(out), "\t");
                mmgr_line_decimal(platform_file_line(out), land_true, 1u);
                mmgr_line_put(platform_file_line(out), "\t");
                mmgr_line_decimal(platform_file_line(out), land_max, 1u);
                mmgr_line_put(platform_file_line(out), "\t");
                mmgr_line_decimal(platform_file_line(out), land_sumsq, 1u);
                mmgr_line_put(platform_file_line(out), "\t");
                mmgr_line_decimal(platform_file_line(out), touched_count, 1u);
                mmgr_line_put(platform_file_line(out), "\n");
            }
            if ((inputs->vis_index != EMBED_NULL) && (status >= 1) && (status <= 3))
            {
                VisCase view;
                EMBED_CALL(memor.set, MemoriaCfg, .dst = &view, .bytes = EMBED_SIZEOF(view), .val = 0);
                view.edge = edge;
                view.status = status;
                view.earlier = earlier;
                view.later = later;
                view.offset_before = offset_before;
                view.offset_after = offset_after;
                view.leaf_at_peak[0] = leaf_at_peak[0];
                view.leaf_at_peak[1] = leaf_at_peak[1];
                view.from = from;
                view.to = to;
                view.source_leaf = (unsigned int)inputs->node_leaf[source];
                view.cell = cell;
                view.true_target = true_target;
                view.cell_size = cell_size;
                view.leaves = leaves;
                view.target_size = unified_size[true_target];
                view.agree_view = agreement[1];
                view.agree_true = agreement[2];
                view.land_true = land_true;
                view.land_objects = touched_count;
                ok = render_case(buffers, inputs, &view);
            }
        }

        for (unsigned int at = 0u; at < 2u; at += 1u)
        {
            for (unsigned int leaf = 0u; leaf < tree_frames[at].leaf_count; leaf += 1u)
            {
                leaf_at_peak[at][tree_frames[at].peaks[leaf]] = -1;
            }
            platform_cell_released(tree_frames[at].peaks, platform_place_g_program_owner);
            platform_cell_released(tree_frames[at].sizes, platform_place_g_program_owner);
            platform_cell_released(tree_frames[at].sums, platform_place_g_program_owner);
            platform_cell_released(tree_frames[at].joined, platform_place_g_program_owner);
        }
        for (unsigned int node = offset_after; node < inputs->node_offset[frame + 2u]; node += 1u)
        {
            unified_size[inputs->unified_of[node]] = 0u;
        }
    }
    platform_file_flush(out);
    platform_cell_released(cell_voxels, platform_place_g_program_owner);
    platform_cell_released(touched, platform_place_g_program_owner);
    platform_cell_released(landing, platform_place_g_program_owner);
    platform_cell_released(unified_size, platform_place_g_program_owner);
    platform_cell_released(leaf_in_cell, platform_place_g_program_owner);
    platform_cell_released(mask, platform_place_g_program_owner);
    platform_cell_released(leaf_at_peak[0], platform_place_g_program_owner);
    platform_cell_released(leaf_at_peak[1], platform_place_g_program_owner);
    platform_cell_released(failing_time, platform_place_g_program_owner);
    return ok;
}
