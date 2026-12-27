// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../../../includes/base/error_frame/error_note.h"
#include "../../../../includes/platform/platform.h"
#include "crc.h"
#include "divide.h"
#include "embed_types.h"
#include "faces.h"
#include "output.h"
#include "scan.h"
#include "sort.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// .points opens with frames, depth, height, width, the residual's limbs and the contrast's bits, then the set's
// readings and its cumulative count; a frame is its count, each point's voxel, then each point's levels
#define OUTPUT_POINTS_HEADER_WORDS 6u

#define OUTPUT_NONE 0xFFFFFFFFu

#ifdef OUTPUT_TEST_FAULTS
static unsigned long long s_test_skew = 0ULL;
static void (*s_test_between)(const OutputRequest *request) = EMBED_NULL;

extern "C" void output_test_skew_set(unsigned long long skew)
{
    s_test_skew = skew;
}

extern "C" void output_test_between_set(void (*between)(const OutputRequest *request))
{
    s_test_between = between;
}
#endif

// a sample's graph as S11 reads it: each frame's first point among the sample's points, and for each point its voxel,
// the chosen link out of it (its target's index in the next frame) with that link's cost, the second link out of it
// when it is a division's parent (daughter two's index), the link into it (its source's index in the frame before),
// whether its prediction lies outside the view, and its .faces flags (0 with no .faces)
typedef struct
{
    unsigned int frames;
    unsigned int view[ENGINE_AXES];
    unsigned long long points;
    unsigned long long *first;
    embed_word first_capacity;
    embed_word capacity;
    unsigned int *voxels;
    unsigned int *forward;
    unsigned int *second;
    unsigned int *backward;
    unsigned long long *departure;
    unsigned char *outside;
    unsigned int *faces;
} OutputGraph;

// what O20 and H4 count on a sample. The ends are the points before the last frame with no link out, `outside` those of
// them whose prediction lies outside the view; the starts are the points after the first frame with no link in. With
// no lysis (S8) yet, no end is explained but by the view's faces, and with no .faces (S9) none is. `faces` is 1 when
// the sample's .faces was read, `leaving` its ends whose prediction crosses a face, `entering` its starts whose
// back-prediction does, and `first` and `last` the points of its first and last frames, which start and end with the
// movie. `divide` is 1 when the sample's .divide was read, `divisions` its divisions and `moved` those that took
// daughter two from another point's link; daughter two is no start, since the division gives it its link in. The
// fingerprint is a CRC-64 of what the sample's rows are written from (output_graph_fingerprint)
typedef struct
{
    unsigned long long frames;
    unsigned long long nodes;
    unsigned long long edges;
    unsigned long long ends;
    unsigned long long outside;
    unsigned long long ends_max;
    unsigned long long starts;
    unsigned long long starts_max;
    unsigned long long pairs;
    unsigned long long balanced;
    unsigned long long faces;
    unsigned long long leaving;
    unsigned long long entering;
    unsigned long long first;
    unsigned long long last;
    unsigned long long divide;
    unsigned long long divisions;
    unsigned long long moved;
    unsigned long long fingerprint;
} OutputResults;

// the CRC-64 of a sample's .links, taken once for its .faces and its .divide: `summed` once taken
typedef struct
{
    int summed;
    unsigned long long value;
} OutputLinksCrc;

// a file read whole into one cell, taken at its size, then read on from `at`
typedef struct
{
    unsigned char *bytes;
    unsigned long long size;
    unsigned long long at;
} OutputFile;

static void output_unloaded(OutputFile *file)
{
    platform_cell_released(file->bytes, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = file, .bytes = EMBED_SIZEOF(*file), .val = 0);
}

// The file at `path`, read whole into one cell on `tier`, taken at its size and one byte more. 0 where the file does
// not open or does not read whole
static int output_loaded(const char *path, int tier, OutputFile *file)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = file, .bytes = EMBED_SIZEOF(*file), .val = 0);
    unsigned long long size = 0ULL;
    if (!platform_file_size(path, &size))
    {
        return 0;
    }
    file->bytes = (unsigned char *)platform_cell_taken(size + 1ULL, platform_place_g_program_owner, tier);
    unsigned long long got = 0ULL;
    if ((file->bytes == EMBED_NULL) ||
        ((size != 0ULL) && (!platform_file_read(path, file->bytes, size, &got) || (got != size))))
    {
        output_unloaded(file);
        return 0;
    }
    file->size = size;
    return 1;
}

// the next `bytes` of the file into `words`; 0 where the file holds fewer
static int output_read(OutputFile *file, void *words, embed_word bytes)
{
    if ((file->size - file->at) < bytes)
    {
        return 0;
    }
    if (bytes != 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = words, .src = &file->bytes[file->at], .bytes = bytes);
    }
    file->at += bytes;
    return 1;
}

// the file read on past `bytes`; 0 where the file holds fewer
static int output_skip(OutputFile *file, unsigned long long bytes)
{
    if ((file->size - file->at) < bytes)
    {
        return 0;
    }
    file->at += bytes;
    return 1;
}

// The next `words` 32-bit words of the file, read in place, and the file read on past them. EMBED_NULL where the file
// holds fewer
static const unsigned int *output_words(OutputFile *file, unsigned long long words)
{
    if (words > ((file->size - file->at) / EMBED_SIZEOF(unsigned int)))
    {
        return EMBED_NULL;
    }
    // Explicit cast reads the words of the file in place. Each place is a whole number of words from the start of the
    // cell
    const unsigned int *const place = (const unsigned int *)(const void *)&file->bytes[file->at];
    file->at += words * EMBED_SIZEOF(unsigned int);
    return place;
}

// `count` points of `words` 32-bit words each, in bytes, or all ones when that passes 2^63 - 1
static unsigned long long output_frame_bytes(unsigned long long count, unsigned long long words)
{
    return ((count != 0ULL) && (words > ((0x7FFFFFFFFFFFFFFFULL / 4ULL) / count))) ? ~0ULL : (count * words * 4ULL);
}

// the file's place is its end: every frame read whole, and nothing past the last
static int output_at_end(const OutputFile *file)
{
    return file->at == file->size;
}

// the voxels of the view, or 2^32 when there are more: every 32-bit voxel lies below that
static unsigned long long output_view_voxels(const unsigned int view[ENGINE_AXES])
{
    const unsigned long long plane = (unsigned long long)view[1] * view[2];
    return ((plane != 0ULL) && (view[0] > (0x100000000ULL / plane))) ? 0x100000000ULL : (view[0] * plane);
}

// The graph's arrays, each taken once at the most frames and points of any sample. The count pass over the samples
// finds them before the first sample fills. The arrays last for output_graph_set alone: the temporary tier. 1, or 0
// where the pool cannot meet an array
static int output_graph_taken(OutputGraph *graph, unsigned int frames, unsigned long long points)
{
    const unsigned long long wanted = points + 1ULL;
    // a capacity whose widest array passes what an embed_word counts errors here
    if (wanted > ((~(embed_word)0) / EMBED_SIZEOF(unsigned long long)))
    {
        return 0;
    }
    const embed_word capacity = (embed_word)wanted;
    const embed_word first_capacity = (embed_word)frames + 1u;
    graph->first = (unsigned long long *)platform_cell_taken(first_capacity * EMBED_SIZEOF(unsigned long long),
                                                             platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    graph->voxels = (unsigned int *)platform_cell_taken(capacity * EMBED_SIZEOF(unsigned int),
                                                        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    graph->forward = (unsigned int *)platform_cell_taken(capacity * EMBED_SIZEOF(unsigned int),
                                                         platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    graph->second = (unsigned int *)platform_cell_taken(capacity * EMBED_SIZEOF(unsigned int),
                                                        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    graph->backward = (unsigned int *)platform_cell_taken(capacity * EMBED_SIZEOF(unsigned int),
                                                          platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    graph->departure = (unsigned long long *)platform_cell_taken(
        capacity * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    graph->outside =
        (unsigned char *)platform_cell_taken(capacity, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    graph->faces = (unsigned int *)platform_cell_taken(capacity * EMBED_SIZEOF(unsigned int),
                                                       platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const int ok = (graph->first != EMBED_NULL) && (graph->voxels != EMBED_NULL) && (graph->forward != EMBED_NULL) &&
                   (graph->second != EMBED_NULL) && (graph->backward != EMBED_NULL) &&
                   (graph->departure != EMBED_NULL) && (graph->outside != EMBED_NULL) && (graph->faces != EMBED_NULL);
    graph->capacity = ok ? capacity : 0u;
    graph->first_capacity = ok ? first_capacity : 0u;
    return ok;
}

// 1 where the graph's arrays hold a sample of `frames` frames and `points` points
static int output_graph_fits(const OutputGraph *graph, unsigned int frames, unsigned long long points)
{
    return (((embed_word)frames + 1u) <= graph->first_capacity) &&
           ((points + 1ULL) <= (unsigned long long)graph->capacity);
}

// the graph's arrays given back, the last taken first
static void output_graph_free(OutputGraph *graph)
{
    platform_cell_released(graph->faces, platform_place_g_program_owner);
    platform_cell_released(graph->outside, platform_place_g_program_owner);
    platform_cell_released(graph->departure, platform_place_g_program_owner);
    platform_cell_released(graph->backward, platform_place_g_program_owner);
    platform_cell_released(graph->second, platform_place_g_program_owner);
    platform_cell_released(graph->forward, platform_place_g_program_owner);
    platform_cell_released(graph->voxels, platform_place_g_program_owner);
    platform_cell_released(graph->first, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = graph, .bytes = EMBED_SIZEOF(*graph), .val = 0);
}

// frame `frame` of the .points, its points after the frames before it; the levels are passed over, and every voxel must
// lie in the view
static int output_frame_read(OutputFile *points, const unsigned int head[OUTPUT_POINTS_HEADER_WORDS],
                             unsigned int frame, OutputGraph *graph)
{
    const unsigned long long voxels = output_view_voxels(graph->view);
    const unsigned long long at = graph->points;
    unsigned int count = 0u;
    int ok = output_read(points, &count, EMBED_SIZEOF(count)) && (count <= voxels) &&
             ((at + count) <= graph->capacity) &&
             output_read(points, &graph->voxels[at], (embed_word)count * EMBED_SIZEOF(unsigned int)) &&
             output_skip(points, output_frame_bytes(count, head[4]));
    for (unsigned int point = 0u; ok && (point < count); point += 1u)
    {
        ok = graph->voxels[at + point] < voxels;
        graph->forward[at + point] = OUTPUT_NONE;
        graph->second[at + point] = OUTPUT_NONE;
        graph->backward[at + point] = OUTPUT_NONE;
        graph->departure[at + point] = 0ULL;
        graph->outside[at + point] = 0u;
        graph->faces[at + point] = 0u;
    }
    graph->points = ok ? (at + count) : at;
    graph->first[frame + 1u] = graph->points;
    return ok;
}

// frame pair (frame, frame + 1) of the .links: its record against the two frames' points, each source's flags, and each
// chosen gate pair as a link, at max one out of each source and one into each target (O20)
static int output_pair_read(const char *sample, OutputFile *links, unsigned int frame, OutputGraph *graph)
{
    const unsigned long long now = graph->first[frame];
    const unsigned long long next = graph->first[frame + 1u];
    const unsigned long long sources = next - now;
    const unsigned long long targets = graph->first[frame + 2u] - next;
    unsigned int record[SORT_PAIR_WORDS];
    if (output_read(links, record, EMBED_SIZEOF(record)) == 0)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  output: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": frames ");
            mmgr_line_decimal(&engine_note.line, frame, 1u);
            mmgr_line_put(&engine_note.line, " and ");
            mmgr_line_decimal(&engine_note.line, frame + 1u, 1u);
            mmgr_line_put(&engine_note.line, ": the pair record did not read");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    if ((record[0] != sources) || (record[1] != targets))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  output: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": frames ");
            mmgr_line_decimal(&engine_note.line, frame, 1u);
            mmgr_line_put(&engine_note.line, " and ");
            mmgr_line_decimal(&engine_note.line, frame + 1u, 1u);
            mmgr_line_put(&engine_note.line, ": the pair record reads ");
            mmgr_line_decimal(&engine_note.line, record[0], 1u);
            mmgr_line_put(&engine_note.line, " sources and ");
            mmgr_line_decimal(&engine_note.line, record[1], 1u);
            mmgr_line_put(&engine_note.line, " targets, the .points ");
            mmgr_line_decimal(&engine_note.line, sources, 1u);
            mmgr_line_put(&engine_note.line, " and ");
            mmgr_line_decimal(&engine_note.line, targets, 1u);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    const unsigned int *const sources_words = output_words(links, (unsigned long long)record[0] * SORT_SOURCE_WORDS);
    if (sources_words == EMBED_NULL)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  output: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": frames ");
            mmgr_line_decimal(&engine_note.line, frame, 1u);
            mmgr_line_put(&engine_note.line, " and ");
            mmgr_line_decimal(&engine_note.line, frame + 1u, 1u);
            mmgr_line_put(&engine_note.line, ": the source records did not read");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    for (unsigned int at = 0u; at < record[0]; at += 1u)
    {
        const unsigned int flags = sources_words[((embed_word)SORT_SOURCE_WORDS * at) + ENGINE_AXES];
        graph->outside[now + at] = ((flags & SORT_SOURCE_OUTSIDE) != 0u) ? 1u : 0u;
    }
    unsigned int chosen = 0u;
    const unsigned int *const gates_words = output_words(links, (unsigned long long)record[2] * SORT_GATE_WORDS);
    if (gates_words == EMBED_NULL)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  output: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": frames ");
            mmgr_line_decimal(&engine_note.line, frame, 1u);
            mmgr_line_put(&engine_note.line, " and ");
            mmgr_line_decimal(&engine_note.line, frame + 1u, 1u);
            mmgr_line_put(&engine_note.line, ": the gate records did not read");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    for (unsigned int at = 0u; at < record[2]; at += 1u)
    {
        const unsigned int *const pair = &gates_words[(embed_word)SORT_GATE_WORDS * at];
        if ((pair[6] & SORT_GATE_CHOSEN) == 0u)
        {
            continue;
        }
        const unsigned int source = pair[0];
        const unsigned int target = pair[1];
        if ((source >= record[0]) || (target >= record[1]))
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  output: ");
                mmgr_line_put(&engine_note.line, sample);
                mmgr_line_put(&engine_note.line, ": frames ");
                mmgr_line_decimal(&engine_note.line, frame, 1u);
                mmgr_line_put(&engine_note.line, " and ");
                mmgr_line_decimal(&engine_note.line, frame + 1u, 1u);
                mmgr_line_put(&engine_note.line, ": a chosen link ");
                mmgr_line_decimal(&engine_note.line, source, 1u);
                mmgr_line_put(&engine_note.line, " to ");
                mmgr_line_decimal(&engine_note.line, target, 1u);
                mmgr_line_put(&engine_note.line, " lies past the frames' points");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            return 0;
        }
        if (graph->forward[now + source] != OUTPUT_NONE)
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  output: ");
                mmgr_line_put(&engine_note.line, sample);
                mmgr_line_put(&engine_note.line, ": point ");
                mmgr_line_decimal(&engine_note.line, source, 1u);
                mmgr_line_put(&engine_note.line, " of frame ");
                mmgr_line_decimal(&engine_note.line, frame, 1u);
                mmgr_line_put(&engine_note.line, " has two chosen links out");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            return 0;
        }
        if (graph->backward[next + target] != OUTPUT_NONE)
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  output: ");
                mmgr_line_put(&engine_note.line, sample);
                mmgr_line_put(&engine_note.line, ": point ");
                mmgr_line_decimal(&engine_note.line, target, 1u);
                mmgr_line_put(&engine_note.line, " of frame ");
                mmgr_line_decimal(&engine_note.line, frame + 1u, 1u);
                mmgr_line_put(&engine_note.line, " has two chosen links in");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            return 0;
        }
        graph->forward[now + source] = target;
        graph->backward[next + target] = source;
        // the cost as its low word, then its high
        graph->departure[now + source] = (unsigned long long)pair[2] | ((unsigned long long)pair[3] << 32u);
        chosen += 1u;
    }
    if (chosen != record[4])
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  output: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": frames ");
            mmgr_line_decimal(&engine_note.line, frame, 1u);
            mmgr_line_put(&engine_note.line, " and ");
            mmgr_line_decimal(&engine_note.line, frame + 1u, 1u);
            mmgr_line_put(&engine_note.line, ": the pair record reads ");
            mmgr_line_decimal(&engine_note.line, record[4], 1u);
            mmgr_line_put(&engine_note.line, " chosen links, its gate ");
            mmgr_line_decimal(&engine_note.line, chosen, 1u);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    return 1;
}

// The points of the frames of the .points from its place after the head, each frame's levels passed over. The count
// stops at a frame that does not read or passes the view, and the fill finds that frame. The place goes back to where
// it was
static unsigned long long output_points_counted(OutputFile *points, const unsigned int head[OUTPUT_POINTS_HEADER_WORDS],
                                                unsigned long long voxels)
{
    const unsigned long long frames_at = points->at;
    unsigned long long total = 0ULL;
    int ok = 1;
    for (unsigned int frame = 0u; ok && (frame < head[0]); frame += 1u)
    {
        unsigned int count = 0u;
        ok = output_read(points, &count, EMBED_SIZEOF(count)) && (count <= voxels) &&
             output_skip(points, (unsigned long long)count * EMBED_SIZEOF(unsigned int)) &&
             output_skip(points, output_frame_bytes(count, head[4]));
        total += ok ? count : 0ULL;
    }
    points->at = frames_at;
    return total;
}

// The frames and the points of the sample's .points, counted with no array filled. 1, or 0 where the .points does not
// open or its head does not read. The read of the sample then names its fault
static int output_sample_counted(const OutputRequest *request, const char *sample, unsigned int *frames,
                                 unsigned long long *points)
{
    char points_path[ENGINE_PATH_CAPACITY];
    OutputFile file;
    unsigned int head[OUTPUT_POINTS_HEADER_WORDS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &file, .bytes = EMBED_SIZEOF(file), .val = 0);
    *frames = 0u;
    *points = 0ULL;
    // The file lasts for this call alone: the temporary tier
    const int ok = engine_sample_path(points_path, EMBED_SIZEOF(points_path), request->set, sample, ".points") &&
                   output_loaded(points_path, PLATFORM_TIER_TEMPORARY, &file) &&
                   output_read(&file, head, EMBED_SIZEOF(head)) &&
                   output_skip(&file, (1ULL + SCAN_READINGS) * EMBED_SIZEOF(unsigned long long));
    if (ok)
    {
        *frames = head[0];
        *points = output_points_counted(&file, head, output_view_voxels(&head[1]));
    }
    output_unloaded(&file);
    return ok;
}

static int output_graph_read(const char *sample, OutputFile *points, OutputFile *links, OutputGraph *graph)
{
    unsigned int head[OUTPUT_POINTS_HEADER_WORDS];
    unsigned int links_head[SORT_HEADER_WORDS];
    int ok = output_read(points, head, EMBED_SIZEOF(head)) &&
             output_skip(points, (1ULL + SCAN_READINGS) * EMBED_SIZEOF(unsigned long long)) &&
             output_read(links, links_head, EMBED_SIZEOF(links_head));
    if (ok == 0)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  output: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": its .points or .links head did not read");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    if ((head[0] != links_head[0]) || (head[1] != links_head[1]) || (head[2] != links_head[2]) ||
        (head[3] != links_head[3]))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  output: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": its .points reads ");
            mmgr_line_decimal(&engine_note.line, head[0], 1u);
            mmgr_line_put(&engine_note.line, " frames of ");
            mmgr_line_decimal(&engine_note.line, head[1], 1u);
            mmgr_line_put(&engine_note.line, " x ");
            mmgr_line_decimal(&engine_note.line, head[2], 1u);
            mmgr_line_put(&engine_note.line, " x ");
            mmgr_line_decimal(&engine_note.line, head[3], 1u);
            mmgr_line_put(&engine_note.line, ", its .links ");
            mmgr_line_decimal(&engine_note.line, links_head[0], 1u);
            mmgr_line_put(&engine_note.line, " frames of ");
            mmgr_line_decimal(&engine_note.line, links_head[1], 1u);
            mmgr_line_put(&engine_note.line, " x ");
            mmgr_line_decimal(&engine_note.line, links_head[2], 1u);
            mmgr_line_put(&engine_note.line, " x ");
            mmgr_line_decimal(&engine_note.line, links_head[3], 1u);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = graph->view, .src = &head[1], .bytes = EMBED_SIZEOF(graph->view));
    const unsigned long long counted = output_points_counted(points, head, output_view_voxels(graph->view));
    if (output_graph_fits(graph, head[0], counted) == 0)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  output: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": the memory for ");
            mmgr_line_decimal(&engine_note.line, head[0], 1u);
            mmgr_line_put(&engine_note.line, " frames and ");
            mmgr_line_decimal(&engine_note.line, counted, 1u);
            mmgr_line_put(&engine_note.line, " points could not be reserved");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    graph->frames = head[0];
    graph->points = 0ULL;
    graph->first[0] = 0ULL;
    ok = (head[0] == 0u) || output_frame_read(points, head, 0u, graph);
    if (ok == 0)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  output: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": frame 0 did not read, or a voxel lies outside the view");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    for (unsigned int frame = 0u; ok && ((frame + 1u) < head[0]); frame += 1u)
    {
        const int read_complete = output_frame_read(points, head, frame + 1u, graph);
        if (read_complete == 0)
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  output: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": frame ");
            mmgr_line_decimal(&engine_note.line, frame + 1u, 1u);
            mmgr_line_put(&engine_note.line, " did not read, or a voxel lies outside the view");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        ok = read_complete && output_pair_read(sample, links, frame, graph);
    }
    const int ended = ok && output_at_end(points) && output_at_end(links);
    if (ok && (ended == 0))
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  output: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": its .points or .links does not end at its last frame");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    return ended;
}

// The CRC-64 of the whole .links (includes/codecs/crc/crc.h's key). The first request takes it, and the next request
// reads the same value. Each byte of the file is a step of the CRC
static unsigned long long output_links_crc(const OutputFile *links, OutputLinksCrc *crc)
{
    if (crc->summed == 0)
    {
        unsigned long long running = ~0ULL;
        for (unsigned long long at = 0ULL; at < links->size; at += 1ULL)
        {
            running = crc_step(CRC_TABLE, running, links->bytes[at]);
        }
        crc->value = ~running;
        crc->summed = 1;
    }
    return crc->value;
}

// the faces a place crosses on `axis` of `extent`, as the shape's face bits order them (src/faces/faces.h)
static unsigned int output_crossed(unsigned int axis, long long place, long long extent)
{
    return ((place < 0LL) ? (1u << (2u * axis)) : 0u) | ((place >= extent) ? (2u << (2u * axis)) : 0u);
}

// every flag a .faces point may carry
#define OUTPUT_FACES_KNOWN                                                                                             \
    (FACES_ENTERING | FACES_LEAVING | FACES_FIRST | FACES_LAST | FACES_CARRIED | (FACES_SIX << FACES_BACK_SHIFT) |     \
     (FACES_SIX << FACES_AHEAD_SHIFT) | (FACES_SIX << FACES_HESSIAN_SHIFT))

// one point's .faces words checked against the sort's links as the .links gave them, before any .divide: its flags
// known, its back-prediction's faces those its words cross, its prediction's faces crossed just when the .links flags
// it outside (and none in the last frame), and each verdict the one its links give. Returns the fault, or EMBED_NULL
static const char *output_faces_fault(const OutputGraph *graph, unsigned int frame, unsigned long long point,
                                      const unsigned int words[FACES_POINT_WORDS])
{
    const unsigned int flags = words[ENGINE_AXES];
    unsigned int back = 0u;
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        // a back-prediction is written as its two's complement word
        back |= output_crossed(axis, (long long)(int)words[axis], (long long)graph->view[axis]);
    }
    const unsigned int ahead = (flags >> FACES_AHEAD_SHIFT) & FACES_SIX;
    const int later = (frame + 1u) < graph->frames;
    const int start = (frame != 0u) && (graph->backward[point] == OUTPUT_NONE);
    const int end = later && (graph->forward[point] == OUTPUT_NONE);
    const int carried = (frame != 0u) && later && (graph->forward[point] != OUTPUT_NONE);
    if ((flags & ~OUTPUT_FACES_KNOWN) != 0u)
    {
        return "a flag no .faces sets";
    }
    if (((flags >> FACES_BACK_SHIFT) & FACES_SIX) != back)
    {
        return "the back-prediction's faces are not those its place crosses";
    }
    if ((ahead != 0u) != (later && (graph->outside[point] != 0u)))
    {
        return "the prediction's faces disagree with the .links' outside flag";
    }
    if ((((flags & FACES_FIRST) != 0u) != (frame == 0u)) || (((flags & FACES_LAST) != 0u) == later))
    {
        return "the first or last frame's flag is not the point's frame";
    }
    if (((flags & FACES_CARRIED) != 0u) != carried)
    {
        return "the carried flag disagrees with the point's link out";
    }
    if (((flags & FACES_ENTERING) != 0u) != (start && (back != 0u)))
    {
        return "the entering verdict is not the one its link in and its back-prediction give";
    }
    if (((flags & FACES_LEAVING) != 0u) != (end && (ahead != 0u)))
    {
        return "the leaving verdict is not the one its link out and its prediction give";
    }
    return EMBED_NULL;
}

// the sample's .faces, when it has one: its head against the .points' frames and view and against the CRC-64 of the
// .links, then each frame's count and each point's words checked against the sort's links (output_faces_fault), and
// the file ended at its last frame. A .faces that does not open is none, and every point's flags stay 0
static int output_faces_read(const char *sample, const char *set, const OutputFile *links, OutputGraph *graph,
                             OutputLinksCrc *crc, OutputResults *results)
{
    char path[ENGINE_PATH_CAPACITY];
    unsigned long long size = 0ULL;
    if (!engine_sample_path(path, EMBED_SIZEOF(path), set, sample, ".faces") || !platform_file_size(path, &size))
    {
        return 1;
    }
    results->faces = 1ULL;
    OutputFile loaded;
    OutputFile *const file = &loaded;
    unsigned int head[FACES_HEADER_WORDS];
    int ok = output_loaded(path, PLATFORM_TIER_TEMPORARY, file) && output_read(file, head, EMBED_SIZEOF(head));
    if (ok == 0)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  output: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": its .faces head did not read");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    else if ((head[0] != graph->frames) || (head[1] != graph->view[0]) || (head[2] != graph->view[1]) ||
             (head[3] != graph->view[2]))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  output: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": its .faces reads ");
            mmgr_line_decimal(&engine_note.line, head[0], 1u);
            mmgr_line_put(&engine_note.line, " frames of ");
            mmgr_line_decimal(&engine_note.line, head[1], 1u);
            mmgr_line_put(&engine_note.line, " x ");
            mmgr_line_decimal(&engine_note.line, head[2], 1u);
            mmgr_line_put(&engine_note.line, " x ");
            mmgr_line_decimal(&engine_note.line, head[3], 1u);
            mmgr_line_put(&engine_note.line, ", its .points ");
            mmgr_line_decimal(&engine_note.line, graph->frames, 1u);
            mmgr_line_put(&engine_note.line, " frames of ");
            mmgr_line_decimal(&engine_note.line, graph->view[0], 1u);
            mmgr_line_put(&engine_note.line, " x ");
            mmgr_line_decimal(&engine_note.line, graph->view[1], 1u);
            mmgr_line_put(&engine_note.line, " x ");
            mmgr_line_decimal(&engine_note.line, graph->view[2], 1u);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        ok = 0;
    }
    else if (((unsigned long long)head[4] | ((unsigned long long)head[5] << 32u)) != output_links_crc(links, crc))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  output: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": its .faces was made from a .links of CRC-64 ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_hex(&linea_piece_line,
                              (embed_u64)((unsigned long long)head[4] | ((unsigned long long)head[5] << 32u)), 16u);
                const embed_word linea_length = mmgr_line_finish(&linea_piece_line);
                for (embed_word linea_at = 0u; linea_at < linea_length; linea_at += 1u)
                {
                    if (linea_piece[linea_at] >= 'a')
                    {
                        linea_piece[linea_at] = (char)(linea_piece[linea_at] - ('a' - 'A'));
                    }
                }
                (void)mmgr_line_put_n(&engine_note.line, linea_piece, linea_length);
            }
            mmgr_line_put(&engine_note.line, ", and its .links reads ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_hex(&linea_piece_line, (embed_u64)(crc->value), 16u);
                const embed_word linea_length = mmgr_line_finish(&linea_piece_line);
                for (embed_word linea_at = 0u; linea_at < linea_length; linea_at += 1u)
                {
                    if (linea_piece[linea_at] >= 'a')
                    {
                        linea_piece[linea_at] = (char)(linea_piece[linea_at] - ('a' - 'A'));
                    }
                }
                (void)mmgr_line_put_n(&engine_note.line, linea_piece, linea_length);
            }
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        ok = 0;
    }
    for (unsigned int frame = 0u; ok && (frame < graph->frames); frame += 1u)
    {
        const unsigned long long now = graph->first[frame];
        const unsigned long long points = graph->first[frame + 1u] - now;
        unsigned int count = 0u;
        ok = output_read(file, &count, EMBED_SIZEOF(count)) && (count == points);
        if (ok == 0)
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  output: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": frame ");
            mmgr_line_decimal(&engine_note.line, frame, 1u);
            mmgr_line_put(&engine_note.line, ": the .faces' count did not read, or is not the frame's ");
            mmgr_line_decimal(&engine_note.line, points, 1u);
            mmgr_line_put(&engine_note.line, " points");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        const unsigned int *const frame_words =
            ok ? output_words(file, (unsigned long long)count * FACES_POINT_WORDS) : EMBED_NULL;
        if (ok && (frame_words == EMBED_NULL))
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  output: ");
                mmgr_line_put(&engine_note.line, sample);
                mmgr_line_put(&engine_note.line, ": frame ");
                mmgr_line_decimal(&engine_note.line, frame, 1u);
                mmgr_line_put(&engine_note.line, ": the .faces' points did not read");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            ok = 0;
        }
        for (unsigned int at = 0u; ok && (at < count); at += 1u)
        {
            const unsigned int *const point_words = &frame_words[(embed_word)FACES_POINT_WORDS * at];
            const char *const fault = output_faces_fault(graph, frame, now + at, point_words);
            if (fault != EMBED_NULL)
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, "  output: ");
                    mmgr_line_put(&engine_note.line, sample);
                    mmgr_line_put(&engine_note.line, ": frame ");
                    mmgr_line_decimal(&engine_note.line, frame, 1u);
                    mmgr_line_put(&engine_note.line, ": point ");
                    mmgr_line_decimal(&engine_note.line, at, 1u);
                    mmgr_line_put(&engine_note.line, " of its .faces: ");
                    mmgr_line_put(&engine_note.line, fault);
                    mmgr_line_ch(&engine_note.line, '\n');
                    engine_note_written(&engine_note);
                }
                ok = 0;
            }
            graph->faces[now + at] = point_words[ENGINE_AXES];
        }
    }
    const int ended = ok && output_at_end(file);
    if (ok && (ended == 0))
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  output: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": its .faces does not end at its last frame");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    output_unloaded(file);
    return ended;
}

// a point index as the messages print it: DIVIDE_NONE is -1
static long long output_index(unsigned int index)
{
    return (index == DIVIDE_NONE) ? -1LL : (long long)index;
}

// one division of frame pair (frame, frame + 1) checked against the links as they are and then made: the parent takes
// daughter two as its second link, and the point daughter two leaves, if any, loses its link and ends. `previous` is
// the pair's last parent, or -1
static int output_division(const char *sample, unsigned int frame, const unsigned int division[DIVIDE_WORDS],
                           long long previous, OutputGraph *graph, OutputResults *results)
{
    const unsigned long long now = graph->first[frame];
    const unsigned long long next = graph->first[frame + 1u];
    const unsigned long long sources = next - now;
    const unsigned long long targets = graph->first[frame + 2u] - next;
    const unsigned int parent = division[0];
    const unsigned int one = division[1];
    const unsigned int two = division[2];
    const unsigned int left = division[3];
    if ((parent >= sources) || ((long long)parent <= previous))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  output: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": frames ");
            mmgr_line_decimal(&engine_note.line, frame, 1u);
            mmgr_line_put(&engine_note.line, " and ");
            mmgr_line_decimal(&engine_note.line, frame + 1u, 1u);
            mmgr_line_put(&engine_note.line, ": a division's parent ");
            mmgr_line_decimal(&engine_note.line, parent, 1u);
            mmgr_line_put(&engine_note.line, " lies past the frame's points or does not follow the parent before it");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    if ((graph->forward[now + parent] == OUTPUT_NONE) || (graph->forward[now + parent] != one))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  output: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": frames ");
            mmgr_line_decimal(&engine_note.line, frame, 1u);
            mmgr_line_put(&engine_note.line, " and ");
            mmgr_line_decimal(&engine_note.line, frame + 1u, 1u);
            mmgr_line_put(&engine_note.line, ": the division of parent ");
            mmgr_line_decimal(&engine_note.line, parent, 1u);
            mmgr_line_put(&engine_note.line, " names daughter one ");
            mmgr_line_decimal_signed(&engine_note.line, output_index(one));
            mmgr_line_put(&engine_note.line, ", and the parent's link goes to ");
            mmgr_line_decimal_signed(&engine_note.line, output_index(graph->forward[now + parent]));
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    if ((two >= targets) || (two == one))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  output: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": frames ");
            mmgr_line_decimal(&engine_note.line, frame, 1u);
            mmgr_line_put(&engine_note.line, " and ");
            mmgr_line_decimal(&engine_note.line, frame + 1u, 1u);
            mmgr_line_put(&engine_note.line, ": the division of parent ");
            mmgr_line_decimal(&engine_note.line, parent, 1u);
            mmgr_line_put(&engine_note.line, " names daughter two ");
            mmgr_line_decimal_signed(&engine_note.line, output_index(two));
            mmgr_line_put(&engine_note.line, ", past the frame's points or daughter one");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    if (graph->backward[next + two] != left)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  output: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": frames ");
            mmgr_line_decimal(&engine_note.line, frame, 1u);
            mmgr_line_put(&engine_note.line, " and ");
            mmgr_line_decimal(&engine_note.line, frame + 1u, 1u);
            mmgr_line_put(&engine_note.line, ": the division of parent ");
            mmgr_line_decimal(&engine_note.line, parent, 1u);
            mmgr_line_put(&engine_note.line, " takes daughter two ");
            mmgr_line_decimal(&engine_note.line, two, 1u);
            mmgr_line_put(&engine_note.line, " from ");
            mmgr_line_decimal_signed(&engine_note.line, output_index(left));
            mmgr_line_put(&engine_note.line, ", and its link comes from ");
            mmgr_line_decimal_signed(&engine_note.line, output_index(graph->backward[next + two]));
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    if ((left != DIVIDE_NONE) && (graph->second[now + left] != OUTPUT_NONE))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  output: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": frames ");
            mmgr_line_decimal(&engine_note.line, frame, 1u);
            mmgr_line_put(&engine_note.line, " and ");
            mmgr_line_decimal(&engine_note.line, frame + 1u, 1u);
            mmgr_line_put(&engine_note.line, ": the division of parent ");
            mmgr_line_decimal(&engine_note.line, parent, 1u);
            mmgr_line_put(&engine_note.line, " takes daughter two ");
            mmgr_line_decimal(&engine_note.line, two, 1u);
            mmgr_line_put(&engine_note.line, " from point ");
            mmgr_line_decimal(&engine_note.line, left, 1u);
            mmgr_line_put(&engine_note.line, ", which divides");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    if (left != DIVIDE_NONE)
    {
        graph->forward[now + left] = OUTPUT_NONE;
        graph->departure[now + left] = 0ULL;
        results->moved += 1ULL;
    }
    graph->second[now + parent] = two;
    graph->backward[next + two] = parent;
    results->divisions += 1ULL;
    return 1;
}

// the sample's .divide, when it has one: its head against the .points' frames and view and against the CRC-64 of the
// .links, then each frame pair's divisions made on the sort's links (output_division), and the file ended at its last
// pair. A .divide that does not open is none, and the graph stays the sort's
static int output_divide_read(const char *sample, const char *set, const OutputFile *links, OutputGraph *graph,
                              OutputLinksCrc *crc, OutputResults *results)
{
    char path[ENGINE_PATH_CAPACITY];
    unsigned long long size = 0ULL;
    if (!engine_sample_path(path, EMBED_SIZEOF(path), set, sample, ".divide") || !platform_file_size(path, &size))
    {
        return 1;
    }
    results->divide = 1ULL;
    OutputFile loaded;
    OutputFile *const file = &loaded;
    unsigned int head[DIVIDE_HEADER_WORDS];
    int ok = output_loaded(path, PLATFORM_TIER_TEMPORARY, file) && output_read(file, head, EMBED_SIZEOF(head));
    if (ok == 0)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  output: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": its .divide head did not read");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    else if ((head[0] != graph->frames) || (head[1] != graph->view[0]) || (head[2] != graph->view[1]) ||
             (head[3] != graph->view[2]))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  output: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": its .divide reads ");
            mmgr_line_decimal(&engine_note.line, head[0], 1u);
            mmgr_line_put(&engine_note.line, " frames of ");
            mmgr_line_decimal(&engine_note.line, head[1], 1u);
            mmgr_line_put(&engine_note.line, " x ");
            mmgr_line_decimal(&engine_note.line, head[2], 1u);
            mmgr_line_put(&engine_note.line, " x ");
            mmgr_line_decimal(&engine_note.line, head[3], 1u);
            mmgr_line_put(&engine_note.line, ", its .points ");
            mmgr_line_decimal(&engine_note.line, graph->frames, 1u);
            mmgr_line_put(&engine_note.line, " frames of ");
            mmgr_line_decimal(&engine_note.line, graph->view[0], 1u);
            mmgr_line_put(&engine_note.line, " x ");
            mmgr_line_decimal(&engine_note.line, graph->view[1], 1u);
            mmgr_line_put(&engine_note.line, " x ");
            mmgr_line_decimal(&engine_note.line, graph->view[2], 1u);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        ok = 0;
    }
    else if (((unsigned long long)head[4] | ((unsigned long long)head[5] << 32u)) != output_links_crc(links, crc))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  output: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": its .divide was made from a .links of CRC-64 ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_hex(&linea_piece_line,
                              (embed_u64)((unsigned long long)head[4] | ((unsigned long long)head[5] << 32u)), 16u);
                const embed_word linea_length = mmgr_line_finish(&linea_piece_line);
                for (embed_word linea_at = 0u; linea_at < linea_length; linea_at += 1u)
                {
                    if (linea_piece[linea_at] >= 'a')
                    {
                        linea_piece[linea_at] = (char)(linea_piece[linea_at] - ('a' - 'A'));
                    }
                }
                (void)mmgr_line_put_n(&engine_note.line, linea_piece, linea_length);
            }
            mmgr_line_put(&engine_note.line, ", and its .links reads ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_hex(&linea_piece_line, (embed_u64)(crc->value), 16u);
                const embed_word linea_length = mmgr_line_finish(&linea_piece_line);
                for (embed_word linea_at = 0u; linea_at < linea_length; linea_at += 1u)
                {
                    if (linea_piece[linea_at] >= 'a')
                    {
                        linea_piece[linea_at] = (char)(linea_piece[linea_at] - ('a' - 'A'));
                    }
                }
                (void)mmgr_line_put_n(&engine_note.line, linea_piece, linea_length);
            }
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        ok = 0;
    }
    for (unsigned int frame = 0u; ok && ((frame + 1u) < graph->frames); frame += 1u)
    {
        unsigned int count = 0u;
        const unsigned long long sources = graph->first[frame + 1u] - graph->first[frame];
        ok = output_read(file, &count, EMBED_SIZEOF(count)) && (count <= sources);
        if (ok == 0)
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  output: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": frames ");
            mmgr_line_decimal(&engine_note.line, frame, 1u);
            mmgr_line_put(&engine_note.line, " and ");
            mmgr_line_decimal(&engine_note.line, frame + 1u, 1u);
            mmgr_line_put(&engine_note.line, ": the .divide's count did not read, or passes the frame's points");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        long long previous = -1LL;
        for (unsigned int at = 0u; ok && (at < count); at += 1u)
        {
            unsigned int division[DIVIDE_WORDS];
            ok = output_read(file, division, EMBED_SIZEOF(division));
            if (ok == 0)
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, "  output: ");
                    mmgr_line_put(&engine_note.line, sample);
                    mmgr_line_put(&engine_note.line, ": frames ");
                    mmgr_line_decimal(&engine_note.line, frame, 1u);
                    mmgr_line_put(&engine_note.line, " and ");
                    mmgr_line_decimal(&engine_note.line, frame + 1u, 1u);
                    mmgr_line_put(&engine_note.line, ": a division did not read");
                    mmgr_line_ch(&engine_note.line, '\n');
                    engine_note_written(&engine_note);
                }
                break;
            }
            ok = output_division(sample, frame, division, previous, graph, results);
            previous = (long long)division[0];
        }
    }
    const int ended = ok && output_at_end(file);
    if (ok && (ended == 0))
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  output: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": its .divide does not end at its last frame pair");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    output_unloaded(file);
    return ended;
}

// the counts O20 and H4 require, frame pair by frame pair, and H4 on each: N(t + 1) - N(t) = D(t) - E(t) + S(t + 1),
// with D(t) the points of t with two links out, the parents of the pair's divisions. With a .faces, the ends whose
// prediction crosses a face leave the view, and the starts whose back-prediction crosses one enter it. The links are
// the output's, the .divide's made. The results come in as output_sample_read zeroed them, with the .faces' and the
// .divide's counts
static int output_graph_results(const char *sample, const OutputGraph *graph, OutputResults *results)
{
    results->frames = graph->frames;
    results->nodes = graph->points;
    if ((results->faces != 0ULL) && (graph->frames != 0u))
    {
        results->first = graph->first[1] - graph->first[0];
        results->last = graph->first[graph->frames] - graph->first[graph->frames - 1u];
    }
    int ok = 1;
    for (unsigned int frame = 0u; (frame + 1u) < graph->frames; frame += 1u)
    {
        const unsigned long long now = graph->first[frame];
        const unsigned long long next = graph->first[frame + 1u];
        const unsigned long long frame_end = graph->first[frame + 2u];
        unsigned long long ends = 0ULL;
        unsigned long long outside = 0ULL;
        unsigned long long starts = 0ULL;
        unsigned long long parents = 0ULL;
        for (unsigned long long point = now; point < next; point += 1u)
        {
            const unsigned long long end = (graph->forward[point] == OUTPUT_NONE) ? 1ULL : 0ULL;
            ends += end;
            outside += end * graph->outside[point];
            results->leaving += (((graph->faces[point] >> FACES_AHEAD_SHIFT) & FACES_SIX) != 0u) ? end : 0ULL;
            parents += (graph->second[point] != OUTPUT_NONE) ? 1ULL : 0ULL;
        }
        for (unsigned long long point = next; point < frame_end; point += 1u)
        {
            const unsigned long long start = (graph->backward[point] == OUTPUT_NONE) ? 1ULL : 0ULL;
            starts += start;
            results->entering += (((graph->faces[point] >> FACES_BACK_SHIFT) & FACES_SIX) != 0u) ? start : 0ULL;
        }
#ifdef OUTPUT_TEST_FAULTS
        ends += s_test_skew;
#endif
        // the counts are below 2^63. Each difference is a long long exactly
        const long long change = (long long)(frame_end - next) - (long long)(next - now);
        const long long divided = (long long)parents;
        const int balanced = (change == (divided - (long long)ends + (long long)starts));
        if (balanced == 0)
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  output: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": frames ");
            mmgr_line_decimal(&engine_note.line, frame, 1u);
            mmgr_line_put(&engine_note.line, " and ");
            mmgr_line_decimal(&engine_note.line, frame + 1u, 1u);
            mmgr_line_put(&engine_note.line, ": H4 is not satisfied: N(t + 1) - N(t) = ");
            mmgr_line_decimal_signed(&engine_note.line, change);
            mmgr_line_put(&engine_note.line, ", D - E + S = ");
            mmgr_line_decimal_signed(&engine_note.line, divided);
            mmgr_line_put(&engine_note.line, " - ");
            mmgr_line_decimal(&engine_note.line, ends, 1u);
            mmgr_line_put(&engine_note.line, " + ");
            mmgr_line_decimal(&engine_note.line, starts, 1u);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        ok = ok && balanced;
        results->edges += (next - now) - ends + parents;
        results->ends += ends;
        results->outside += outside;
        results->ends_max = (ends > results->ends_max) ? ends : results->ends_max;
        results->starts += starts;
        results->starts_max = (starts > results->starts_max) ? starts : results->starts_max;
        results->pairs += 1ULL;
        results->balanced += (unsigned long long)balanced;
    }
    return ok;
}

// a word into the CRC-64, its bytes low to high
static unsigned long long output_crc_word(unsigned long long crc, unsigned long long word)
{
    for (unsigned int place = 0u; place < 8u; place += 1u)
    {
        crc = crc_step(CRC_TABLE, crc, (unsigned int)((word >> (8u * place)) & 0xFFULL));
    }
    return crc;
}

// a CRC-64 of everything a sample's rows are written from: the view, each frame's count, and each point's voxel, its
// links out, the first link's cost and its .faces flags, from which its state is made; the links in are the links out
// read backward. The second pass checks each sample against its first pass's. A sample that changed between the passes
// is found even where every count is the same
static unsigned long long output_graph_fingerprint(const OutputGraph *graph)
{
    unsigned long long crc = ~0ULL;
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        crc = output_crc_word(crc, graph->view[axis]);
    }
    for (unsigned int frame = 0u; frame < graph->frames; frame += 1u)
    {
        crc = output_crc_word(crc, graph->first[frame + 1u] - graph->first[frame]);
    }
    for (unsigned long long point = 0ULL; point < graph->points; point += 1ULL)
    {
        crc = output_crc_word(crc, graph->voxels[point]);
        crc = output_crc_word(crc, graph->forward[point]);
        crc = output_crc_word(crc, graph->second[point]);
        crc = output_crc_word(crc, graph->departure[point]);
        crc = output_crc_word(crc, graph->faces[point]);
    }
    return ~crc;
}

static int output_sample_read(const OutputRequest *request, const char *sample, OutputGraph *graph,
                              OutputResults *results)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = results, .bytes = EMBED_SIZEOF(*results), .val = 0);
    // a sample's name is a field of both files, which neither separator nor line break may cut
    if (EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = sample, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                   .other = ",\"\t\r\n") !=
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = sample, .cap = PLATFORM_TEXT_TO_TERMINATOR))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  output: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": its name contains a comma, a quote, a tab or a line break");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    char points_path[ENGINE_PATH_CAPACITY];
    char links_path[ENGINE_PATH_CAPACITY];
    OutputFile points;
    OutputFile links;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &points, .bytes = EMBED_SIZEOF(points), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &links, .bytes = EMBED_SIZEOF(links), .val = 0);
    // Each file lasts for this call alone: the temporary tier
    const int loaded = engine_sample_path(points_path, EMBED_SIZEOF(points_path), request->set, sample, ".points") &&
                       output_loaded(points_path, PLATFORM_TIER_TEMPORARY, &points) &&
                       engine_sample_path(links_path, EMBED_SIZEOF(links_path), request->set, sample, ".links") &&
                       output_loaded(links_path, PLATFORM_TIER_TEMPORARY, &links);
    if (loaded == 0)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  output: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": its .points or .links in ");
        mmgr_line_put(&engine_note.line, request->set);
        mmgr_line_put(&engine_note.line, " did not open");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    const int read = loaded && output_graph_read(sample, &points, &links, graph);
    // the .faces is checked against the sort's links before the .divide moves any
    OutputLinksCrc crc;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &crc, .bytes = EMBED_SIZEOF(crc), .val = 0);
    const int ok = read && output_faces_read(sample, request->set, &links, graph, &crc, results) &&
                   output_divide_read(sample, request->set, &links, graph, &crc, results) &&
                   output_graph_results(sample, graph, results);
    output_unloaded(&links);
    output_unloaded(&points);
    results->fingerprint = ok ? output_graph_fingerprint(graph) : 0ULL;
    return ok;
}

// the sample's rows: in the nodes, one a point in the order (frame, index); in the submission, its node rows in that
// order, the node ids counting from 1 in the sample, then its edge rows in their sources' order, a parent's link to
// daughter one and then its link to daughter two. `row` is the submission's running id
static void output_sample_write(const OutputRequest *request, const char *sample, const OutputGraph *graph,
                                unsigned long long *row, unsigned long long *node_rows, unsigned long long *edge_rows)
{
    const unsigned long long plane = (unsigned long long)graph->view[1] * graph->view[2];
    for (unsigned int frame = 0u; frame < graph->frames; frame += 1u)
    {
        for (unsigned long long point = graph->first[frame]; point < graph->first[frame + 1u]; point += 1u)
        {
            // a point lies in a view of at least one voxel. The plane and the width are not 0
            const unsigned int voxel = graph->voxels[point];
            const unsigned long long z = voxel / plane;
            const unsigned long long y = (voxel % plane) / graph->view[2];
            const unsigned long long x = voxel % graph->view[2];
            const unsigned long long leaf = point - graph->first[frame];
            const long long forward = (graph->forward[point] != OUTPUT_NONE) ? (long long)graph->forward[point] : -1LL;
            const long long backward =
                (graph->backward[point] != OUTPUT_NONE) ? (long long)graph->backward[point] : -1LL;
            const int links = ((forward >= 0LL) ? 1 : 0) + ((graph->second[point] != OUTPUT_NONE) ? 1 : 0);
            // daughter two's split_from is its parent's leaf: a point whose link in is its source's second link
            const long long split_from =
                ((backward >= 0LL) &&
                 (graph->second[graph->first[frame - 1u] + (unsigned long long)backward] == (unsigned int)leaf))
                    ? backward
                    : -1LL;
            // its state: daughter two split; a start whose back-prediction crosses a face entered, and an end whose
            // prediction crosses one left, each by its .faces flags, which are 0 with no .faces
            const unsigned int faces = graph->faces[point];
            const int start = (frame != 0u) && (backward < 0LL);
            const int end = ((frame + 1u) < graph->frames) && (forward < 0LL);
            const unsigned int state =
                ((split_from >= 0LL) ? OUTPUT_STATE_SPLIT : 0u) |
                ((start && (((faces >> FACES_BACK_SHIFT) & FACES_SIX) != 0u)) ? OUTPUT_STATE_ENTERED : 0u) |
                ((end && (((faces >> FACES_AHEAD_SHIFT) & FACES_SIX) != 0u)) ? OUTPUT_STATE_LEFT : 0u);
            // the sort forms no region. A point is its own object of 0 voxels; its body is its node id
            if (request->nodes != EMBED_NULL)
            {
                mmgr_line_put(platform_file_line(request->nodes), sample);
                mmgr_line_put(platform_file_line(request->nodes), "\t");
                mmgr_line_decimal(platform_file_line(request->nodes), frame, 1u);
                mmgr_line_put(platform_file_line(request->nodes), "\t");
                mmgr_line_decimal(platform_file_line(request->nodes), leaf, 1u);
                mmgr_line_put(platform_file_line(request->nodes), "\t");
                mmgr_line_decimal(platform_file_line(request->nodes), z, 1u);
                mmgr_line_put(platform_file_line(request->nodes), "\t");
                mmgr_line_decimal(platform_file_line(request->nodes), y, 1u);
                mmgr_line_put(platform_file_line(request->nodes), "\t");
                mmgr_line_decimal(platform_file_line(request->nodes), x, 1u);
                mmgr_line_put(platform_file_line(request->nodes), "\t0\t");
                mmgr_line_decimal(platform_file_line(request->nodes), leaf, 1u);
                mmgr_line_put(platform_file_line(request->nodes), "\t1\t");
                mmgr_line_decimal_signed(platform_file_line(request->nodes), forward);
                mmgr_line_put(platform_file_line(request->nodes), "\t");
                mmgr_line_decimal(platform_file_line(request->nodes), graph->departure[point], 1u);
                mmgr_line_put(platform_file_line(request->nodes), "\t0\t");
                mmgr_line_decimal_signed(platform_file_line(request->nodes), forward);
                mmgr_line_put(platform_file_line(request->nodes), "\t");
                mmgr_line_decimal_signed(platform_file_line(request->nodes), links);
                mmgr_line_put(platform_file_line(request->nodes), "\t0\t0\t0\t-1\t0\t");
                mmgr_line_decimal_signed(platform_file_line(request->nodes), backward);
                mmgr_line_put(platform_file_line(request->nodes), "\t");
                mmgr_line_decimal(platform_file_line(request->nodes), point + 1ULL, 1u);
                mmgr_line_put(platform_file_line(request->nodes), "\t");
                mmgr_line_decimal(platform_file_line(request->nodes), state, 1u);
                mmgr_line_put(platform_file_line(request->nodes), "\t-1\t0\t");
                mmgr_line_decimal_signed(platform_file_line(request->nodes), split_from);
                mmgr_line_put(platform_file_line(request->nodes), "\n");
            }
            if (request->submission != EMBED_NULL)
            {
                {
                    mmgr_line_decimal(platform_file_line(request->submission), *row, 1u);
                    mmgr_line_put(platform_file_line(request->submission), ",");
                    mmgr_line_put(platform_file_line(request->submission), sample);
                    mmgr_line_put(platform_file_line(request->submission), ",node,");
                    mmgr_line_decimal(platform_file_line(request->submission), point + 1ULL, 1u);
                    mmgr_line_put(platform_file_line(request->submission), ",");
                    mmgr_line_decimal(platform_file_line(request->submission), frame, 1u);
                    mmgr_line_put(platform_file_line(request->submission), ",");
                    mmgr_line_decimal(platform_file_line(request->submission), z, 1u);
                    mmgr_line_put(platform_file_line(request->submission), ",");
                    mmgr_line_decimal(platform_file_line(request->submission), y, 1u);
                    mmgr_line_put(platform_file_line(request->submission), ",");
                    mmgr_line_decimal(platform_file_line(request->submission), x, 1u);
                    mmgr_line_put(platform_file_line(request->submission), ",-1,-1\n");
                }
                *row += 1ULL;
                *node_rows += 1ULL;
            }
        }
    }
    for (unsigned int frame = 0u; (request->submission != EMBED_NULL) && ((frame + 1u) < graph->frames); frame += 1u)
    {
        for (unsigned long long point = graph->first[frame]; point < graph->first[frame + 1u]; point += 1u)
        {
            const unsigned int targets[2] = {graph->forward[point], graph->second[point]};
            for (unsigned int at = 0u; at < 2u; at += 1u)
            {
                if (targets[at] == OUTPUT_NONE)
                {
                    continue;
                }
                {
                    mmgr_line_decimal(platform_file_line(request->submission), *row, 1u);
                    mmgr_line_put(platform_file_line(request->submission), ",");
                    mmgr_line_put(platform_file_line(request->submission), sample);
                    mmgr_line_put(platform_file_line(request->submission), ",edge,-1,-1,-1,-1,-1,");
                    mmgr_line_decimal(platform_file_line(request->submission), point + 1ULL, 1u);
                    mmgr_line_put(platform_file_line(request->submission), ",");
                    mmgr_line_decimal(platform_file_line(request->submission),
                                      graph->first[frame + 1u] + targets[at] + 1ULL, 1u);
                    mmgr_line_put(platform_file_line(request->submission), "\n");
                }
                *row += 1ULL;
                *edge_rows += 1ULL;
            }
        }
    }
}

// a file flushed whole, or none named
static int output_flushed(PlatformFile *file)
{
    return (file == EMBED_NULL) || ((platform_file_flush(file) == 0) && (platform_file_failed(file) == 0));
}

extern "C" long output_graph_set(const OutputRequest *request)
{
    if ((request == EMBED_NULL) || (request->set == EMBED_NULL) || (request->samples == EMBED_NULL) ||
        (request->count == 0u) || (request->report == EMBED_NULL))
    {
        return OUTPUT_ERROR;
    }
    PlatformFile *const report = request->report;
    OutputResults *const tallies = (OutputResults *)platform_cell_cleared(
        request->count, EMBED_SIZEOF(OutputResults), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (tallies == EMBED_NULL)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  output: the memory for reading could not be reserved");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return OUTPUT_ERROR;
    }
    OutputGraph graph;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &graph, .bytes = EMBED_SIZEOF(graph), .val = 0);
    // The count pass finds the most frames and points of any sample. The graph's arrays then take one cell each
    unsigned int most_frames = 0u;
    unsigned long long most_points = 0ULL;
    for (unsigned int at = 0u; at < request->count; at += 1u)
    {
        unsigned int sample_frames = 0u;
        unsigned long long sample_points = 0ULL;
        if (output_sample_counted(request, request->samples[at], &sample_frames, &sample_points))
        {
            most_frames = (sample_frames > most_frames) ? sample_frames : most_frames;
            most_points = (sample_points > most_points) ? sample_points : most_points;
        }
    }
    if (output_graph_taken(&graph, most_frames, most_points) == 0)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  output: the memory for the graph of the largest sample could not be "
                                             "reserved");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        output_graph_free(&graph);
        platform_cell_released(tallies, platform_place_g_program_owner);
        return OUTPUT_ERROR;
    }
    {
        mmgr_line_put(platform_file_line(report), "  ");
        mmgr_line_put_columns(platform_file_line(report), "sample", 24u);
        mmgr_line_put(platform_file_line(report), " ");
        mmgr_line_put_right(platform_file_line(report), "frames", 6u);
        mmgr_line_put(platform_file_line(report), " ");
        mmgr_line_put_right(platform_file_line(report), "nodes", 10u);
        mmgr_line_put(platform_file_line(report), " ");
        mmgr_line_put_right(platform_file_line(report), "edges", 10u);
        mmgr_line_put(platform_file_line(report), " ");
        mmgr_line_put(platform_file_line(report), "ends (outside the view; max a frame), starts (max a frame); H4");
        mmgr_line_put(platform_file_line(report), "\n");
    }
    OutputResults totals;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &totals, .bytes = EMBED_SIZEOF(totals), .val = 0);
    unsigned long long faced_ends = 0ULL;
    unsigned long long faced_starts = 0ULL;
    unsigned int failed = 0u;
    for (unsigned int at = 0u; at < request->count; at += 1u)
    {
        const char *const sample = request->samples[at];
        OutputResults *const results = &tallies[at];
        if (output_sample_read(request, sample, &graph, results) == 0)
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  output: ");
                mmgr_line_put(&engine_note.line, sample);
                mmgr_line_put(&engine_note.line, " failed");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            failed += 1u;
            continue;
        }
        {
            mmgr_line_put(platform_file_line(report), "  ");
            mmgr_line_put_columns(platform_file_line(report), sample, 24u);
            mmgr_line_put(platform_file_line(report), " ");
            mmgr_line_decimal_columns(platform_file_line(report), results->frames, 6u);
            mmgr_line_put(platform_file_line(report), " ");
            mmgr_line_decimal_columns(platform_file_line(report), results->nodes, 10u);
            mmgr_line_put(platform_file_line(report), " ");
            mmgr_line_decimal_columns(platform_file_line(report), results->edges, 10u);
            mmgr_line_put(platform_file_line(report), " ");
            mmgr_line_decimal(platform_file_line(report), results->ends, 1u);
            mmgr_line_put(platform_file_line(report), " (");
            mmgr_line_decimal(platform_file_line(report), results->outside, 1u);
            mmgr_line_put(platform_file_line(report), "; ");
            mmgr_line_decimal(platform_file_line(report), results->ends_max, 1u);
            mmgr_line_put(platform_file_line(report), "), ");
            mmgr_line_decimal(platform_file_line(report), results->starts, 1u);
            mmgr_line_put(platform_file_line(report), " (");
            mmgr_line_decimal(platform_file_line(report), results->starts_max, 1u);
            mmgr_line_put(platform_file_line(report), "); satisfied on ");
            mmgr_line_decimal(platform_file_line(report), results->balanced, 1u);
            mmgr_line_put(platform_file_line(report), " of ");
            mmgr_line_decimal(platform_file_line(report), results->pairs, 1u);
            mmgr_line_put(platform_file_line(report), " frame pairs");
        }
        // a sample with no .divide and no .faces reads as it did before S7 and S9
        if (results->divide != 0ULL)
        {
            mmgr_line_put(platform_file_line(report), "; its .divide: ");
            mmgr_line_decimal(platform_file_line(report), results->divisions, 1u);
            mmgr_line_put(platform_file_line(report), " divisions, ");
            mmgr_line_decimal(platform_file_line(report), results->moved, 1u);
            mmgr_line_put(platform_file_line(report), " of them moving a link");
        }
        if (results->faces != 0ULL)
        {
            mmgr_line_put(platform_file_line(report), "; its .faces: ");
            mmgr_line_decimal(platform_file_line(report), results->leaving, 1u);
            mmgr_line_put(platform_file_line(report), " of the ends leave the view, ");
            mmgr_line_decimal(platform_file_line(report), results->entering, 1u);
            mmgr_line_put(platform_file_line(report), " of the starts enter it; ");
            mmgr_line_decimal(platform_file_line(report), results->first, 1u);
            mmgr_line_put(platform_file_line(report), " points in the first frame, ");
            mmgr_line_decimal(platform_file_line(report), results->last, 1u);
            mmgr_line_put(platform_file_line(report), " in the last");
        }
        {
            mmgr_line_put(platform_file_line(report), "\n");
        }
        totals.frames += results->frames;
        totals.nodes += results->nodes;
        totals.edges += results->edges;
        totals.ends += results->ends;
        totals.outside += results->outside;
        totals.starts += results->starts;
        totals.pairs += results->pairs;
        totals.balanced += results->balanced;
        totals.divide += results->divide;
        totals.divisions += results->divisions;
        totals.moved += results->moved;
        totals.faces += results->faces;
        totals.leaving += results->leaving;
        totals.entering += results->entering;
        totals.first += results->first;
        totals.last += results->last;
        faced_ends += (results->faces != 0ULL) ? results->ends : 0ULL;
        faced_starts += (results->faces != 0ULL) ? results->starts : 0ULL;
    }
    // a set with no .divide and no .faces reads as it did before S7 and S9
    {
        mmgr_line_put(platform_file_line(report), "  checked ");
        mmgr_line_decimal(platform_file_line(report), request->count - failed, 1u);
        mmgr_line_put(platform_file_line(report), " of ");
        mmgr_line_decimal(platform_file_line(report), request->count, 1u);
        mmgr_line_put(platform_file_line(report), " samples: ");
        mmgr_line_decimal(platform_file_line(report), totals.frames, 1u);
        mmgr_line_put(platform_file_line(report), " frames, ");
        mmgr_line_decimal(platform_file_line(report), totals.nodes, 1u);
        mmgr_line_put(platform_file_line(report), " nodes, ");
        mmgr_line_decimal(platform_file_line(report), totals.edges, 1u);
        mmgr_line_put(platform_file_line(report), " edges; ");
    }
    if (totals.divide == 0ULL)
    {
        mmgr_line_put(platform_file_line(report), "no point has two links in or two out, and none divides; ");
    }
    else
    {
        mmgr_line_put(platform_file_line(report),
                      "no point has two links in, and only a division's parent has two out: ");
        mmgr_line_decimal(platform_file_line(report), totals.divisions, 1u);
        mmgr_line_put(platform_file_line(report), " divisions from ");
        mmgr_line_decimal(platform_file_line(report), totals.divide, 1u);
        mmgr_line_put(platform_file_line(report), " .divide files, ");
        mmgr_line_decimal(platform_file_line(report), totals.moved, 1u);
        mmgr_line_put(platform_file_line(report), " of them moving a link; ");
    }
    {
        mmgr_line_decimal(platform_file_line(report), totals.ends, 1u);
        mmgr_line_put(platform_file_line(report), " ends (");
        mmgr_line_decimal(platform_file_line(report), totals.outside, 1u);
        mmgr_line_put(platform_file_line(report), " with their prediction outside the view), ");
        mmgr_line_decimal(platform_file_line(report), totals.starts, 1u);
        mmgr_line_put(platform_file_line(report), " starts, ");
    }
    if (totals.faces == 0ULL)
    {
        mmgr_line_put(platform_file_line(report), "none explained before S8 and S9; ");
    }
    else
    {
        mmgr_line_put(platform_file_line(report), "and in the ");
        mmgr_line_decimal(platform_file_line(report), totals.faces, 1u);
        mmgr_line_put(platform_file_line(report), " samples with a .faces ");
        mmgr_line_decimal(platform_file_line(report), totals.leaving, 1u);
        mmgr_line_put(platform_file_line(report), " of their ");
        mmgr_line_decimal(platform_file_line(report), faced_ends, 1u);
        mmgr_line_put(platform_file_line(report), " ends leave the view and ");
        mmgr_line_decimal(platform_file_line(report), totals.entering, 1u);
        mmgr_line_put(platform_file_line(report), " of their ");
        mmgr_line_decimal(platform_file_line(report), faced_starts, 1u);
        mmgr_line_put(platform_file_line(report), " starts enter it, the rest unexplained before S8, with ");
        mmgr_line_decimal(platform_file_line(report), totals.first, 1u);
        mmgr_line_put(platform_file_line(report), " points in their first frames and ");
        mmgr_line_decimal(platform_file_line(report), totals.last, 1u);
        mmgr_line_put(platform_file_line(report), " in their last; ");
    }
    {
        mmgr_line_put(platform_file_line(report), "H4 satisfied on ");
        mmgr_line_decimal(platform_file_line(report), totals.balanced, 1u);
        mmgr_line_put(platform_file_line(report), " of ");
        mmgr_line_decimal(platform_file_line(report), totals.pairs, 1u);
        mmgr_line_put(platform_file_line(report), " frame pairs\n");
    }
    if (failed != 0u)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  output: ");
            mmgr_line_decimal(&engine_note.line, failed, 1u);
            mmgr_line_put(&engine_note.line, " of ");
            mmgr_line_decimal(&engine_note.line, request->count, 1u);
            mmgr_line_put(&engine_note.line, " samples broke: nothing is written past the headers");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        output_graph_free(&graph);
        platform_cell_released(tallies, platform_place_g_program_owner);
        return OUTPUT_ERROR;
    }
#ifdef OUTPUT_TEST_FAULTS
    if (s_test_between != EMBED_NULL)
    {
        s_test_between(request);
    }
#endif
    // the second pass reads each sample again and writes it; a sample whose counts or fingerprint read otherwise than
    // they did has changed between the passes, and the rows before it are already written
    unsigned long long row = 0ULL;
    unsigned long long node_rows = 0ULL;
    unsigned long long edge_rows = 0ULL;
    unsigned long long nodes_rows = 0ULL;
    int ok = 1;
    for (unsigned int at = 0u; ok && (at < request->count); at += 1u)
    {
        const char *const sample = request->samples[at];
        OutputResults again;
        ok = output_sample_read(request, sample, &graph, &again) &&
             (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &again, .other = &tallies[at], .bytes = EMBED_SIZEOF(again)) ==
              0);
        if (ok == 0)
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  output: ");
                mmgr_line_put(&engine_note.line, sample);
                mmgr_line_put(&engine_note.line, " did not read again as it read before: the outputs are incomplete");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            break;
        }
        output_sample_write(request, sample, &graph, &row, &node_rows, &edge_rows);
        nodes_rows += (request->nodes != EMBED_NULL) ? graph.points : 0ULL;
    }
    const int nodes_complete = output_flushed(request->nodes);
    const int submission_complete = output_flushed(request->submission);
    if (nodes_complete == 0)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  output: the nodes could not be written whole");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    if (submission_complete == 0)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  output: the submission could not be written whole");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    if (request->nodes != EMBED_NULL)
    {
        mmgr_line_put(platform_file_line(report), "  the nodes: ");
        mmgr_line_decimal(platform_file_line(report), nodes_rows, 1u);
        mmgr_line_put(platform_file_line(report), " rows after the header\n");
    }
    else
    {
        mmgr_line_put(platform_file_line(report), "  the nodes: no output named, none written\n");
    }
    if (request->submission != EMBED_NULL)
    {
        mmgr_line_put(platform_file_line(report), "  the submission: ");
        mmgr_line_decimal(platform_file_line(report), row, 1u);
        mmgr_line_put(platform_file_line(report), " rows after the header, ");
        mmgr_line_decimal(platform_file_line(report), node_rows, 1u);
        mmgr_line_put(platform_file_line(report), " node rows and ");
        mmgr_line_decimal(platform_file_line(report), edge_rows, 1u);
        mmgr_line_put(platform_file_line(report), " edge rows\n");
    }
    else
    {
        mmgr_line_put(platform_file_line(report), "  the submission: no output named, none written\n");
    }
    output_graph_free(&graph);
    platform_cell_released(tallies, platform_place_g_program_owner);
    return (ok && nodes_complete && submission_complete) ? 0L : OUTPUT_ERROR;
}

extern "C" int output_close(PlatformFile *file, const char *name)
{
    if (file == EMBED_NULL)
    {
        return 1;
    }
    // the error is read before the close ends the file
    const int unwritten = platform_file_failed(file);
    const int closed = (platform_file_close(file) == 0);
    if ((unwritten != 0) || (closed == 0))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  ");
            mmgr_line_put(&engine_note.line, (name != EMBED_NULL) ? name : "a file");
            mmgr_line_put(&engine_note.line, " could not be closed whole");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    return 1;
}
