// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
//
// output_check: S11's nodes file and submission, read apart from the output by a reader of their own. From each named
// sample's .points, .links, and its .faces and .divide when it has them, it rebuilds the sample's graph (each point's
// voxel, the chosen link out of it with that link's cost, a division's second link, the link into it, and the faces
// its back-prediction and its prediction cross) and from the graph every row both files should contain, then checks
// each row of each file against its rebuilt row, byte for byte. It also checks the graph as it reads it: the .links'
// frames and view are the .points', each pair record's sources and targets are its frames' points, each chosen link
// lies within them, no point has two chosen links out or two in, each pair's chosen links are its record's count, and
// both files end at their last frame. A .faces must contain the .points' frames and view and the CRC-64 of the .links
// beside it, and each point's back-prediction and flags as this reader rebuilds them from the .points, the .drift's
// lags, the .shape's faces and the sort's links and predictions, before any .divide; each .links outside flag must be
// its prediction's, and the .faces, the .drift and the .shape end at their last frame. A .divide must contain the
// .points' frames and view and the CRC-64 of the .links beside it, and each division, in its parents' order, a parent
// within the frame whose chosen link goes to daughter one, a daughter two within the next frame other than daughter one
// whose link in comes from the point the division names (none for a start), and that point not a parent; the .divide
// ends at its last pair. It counts every file's bytes, line feeds and carriage returns. Reads only.
//   output_check <set> <nodes.tsv> <submission.csv> <sample> [<sample> ...]
//
// The formats, restated here from what the scan, the sort and the output write instead of read from their code: a
// change to them must be made here too. Every word is little-endian.
//   .points     six 32-bit words (frames, depth, height, width, limbs, bits), the readings (64 bits), C (65536 64-bit
//               words), then a frame after another: its count, each point's voxel, each point's levels (limbs words)
//   .links      eight 32-bit words (frames, depth, height, width, three weights, the cost's terms), then for each frame
//               pair a record of 11 words (sources, targets, gate pairs, components, chosen, then retained, level and
//               crossed at 64 bits), each source's 4 words (a prediction z, y, x and flags), and each gate pair's 7
//               words (source, target, the cost's low word and high word, weight, component, flags; flag 1 chosen)
//   .drift      seven 32-bit words (frames, depth, height, width, three weights), then a frame after another: its
//               positive voxels, and after frame 0 the lag (z, y, x, signed) carrying the frame before onto it and the
//               agreement at that lag
//   .shape      six 32-bit words (frames, depth, height, width, the .points' limbs, and one more), then a frame after
//               another: its count, each point's faces (bit 1 << 2 axis for the low face of axis z, y, x cutting its
//               neighborhood, 2 << 2 axis for the high), then each point's six differences of limbs + 1 words
//   .faces      six 32-bit words (frames, depth, height, width, then the .links' CRC-64 as its low word and its high),
//               then a frame after another: its count, and each point's 4 words: its back-prediction z, y, x, signed,
//               and its flags. A place crosses the faces bit 1 << 2 axis when it lies below 0 on the axis, 2 << 2 axis
//               when it lies at or past the extent. The back-prediction of a point of frame 0 is its place; of a point
//               q of frame f > 0 it is q's place less the lag at f, and when f is not the last frame and q has a
//               chosen link out to q', less q' - q - the lag at f + 1 too. The flags: entering 1 (a start, a point
//               after frame 0 with no chosen link in, whose back-prediction crosses a face), leaving 2 (an end, a point
//               before the last frame with no chosen link out, whose prediction crosses one), first 4 (frame 0), last
//               8 (the last frame), carried 16 (a point of neither with a chosen link out), then the faces its
//               back-prediction crosses at bit 8, those its .links prediction crosses at bit 16 (none in the last
//               frame), and its .shape faces at bit 24. The links are the sort's, before any .divide
//   .divide     six 32-bit words (frames, depth, height, width, then the .links' CRC-64 as its low word and its high),
//               then for each frame pair its count of divisions and each division's 4 words (the parent in frame t,
//               daughter one, daughter two, and the point of t daughter two's link came from, or 0xFFFFFFFF for none).
//               The CRC-64 is CRC-64/XZ over the whole .links: reflected, the polynomial 0xC96C5795D7870F42, from all
//               ones, ended complemented. A division moves daughter two's link to the parent, and the point it left
//               ends
//   nodes       the header below; then a row a point, sample by sample in the order named, frame by frame, point by
//               point: sample, time, leaf (its index in the frame), z, y, x, then voxels 0, object (the leaf), members
//               1, forward (the target's leaf, or -1), departure (the link's cost, or 0), retained 0, object_link (the
//               forward), object_links (its links out: 0, 1, or 2 for a division's parent), the null's three 0,
//               tower_target -1, tower_rounds 0, backward (the source's leaf, or -1), body (the point's node id),
//               state, parent -1, touches 0, split_from (daughter two's parent's leaf, else -1). The state is the sum
//               of 8 for daughter two, 1 for a start whose back-prediction crosses a face and 32 for an end whose
//               prediction crosses one, a start and an end being the graph's after any .divide; 0 with no .faces and
//               no .divide
//   submission  the header below; then for each sample its node rows (id, sample, "node", node id, t, z, y, x, -1, -1),
//               the node ids from 1 in the sample, and then its edge rows (id, sample, "edge", five -1, the source's
//               node id, the target's), in their sources' order, a parent's link to daughter one before its link to
//               daughter two; the ids count every row of the file from 0
// A voxel v of a view depth x height x width lies at z = v / (height width), y = (v mod height width) / width,
// x = v mod width.
#include "../../../../includes/platform/platform.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"

#define OUTPUT_CHECK_READINGS 65536u

#define OUTPUT_CHECK_POINTS_HEAD 6u

#define OUTPUT_CHECK_LINKS_HEAD 8u

#define OUTPUT_CHECK_PAIR_WORDS 11u

#define OUTPUT_CHECK_SOURCE_WORDS 4u

#define OUTPUT_CHECK_GATE_WORDS 7u

#define OUTPUT_CHECK_CHOSEN 0x1u

// a source record's flag: its prediction lies outside the view
#define OUTPUT_CHECK_OUTSIDE 0x1u

#define OUTPUT_CHECK_NONE 0xFFFFFFFFu

#define OUTPUT_CHECK_DIVIDE_HEAD 6u

#define OUTPUT_CHECK_DIVISION_WORDS 4u

#define OUTPUT_CHECK_DRIFT_HEAD 7u

#define OUTPUT_CHECK_HESSIAN_HEAD 6u

// a .shape point's differences, each of the shape's limbs
#define OUTPUT_CHECK_HESSIAN_ENTRIES 6u

#define OUTPUT_CHECK_FACES_HEAD 6u

#define OUTPUT_CHECK_FACES_WORDS 4u

#define OUTPUT_CHECK_AXES 3u

// the six faces, z low and high, y low and high, x low and high
#define OUTPUT_CHECK_SIX 0x3Fu

#define OUTPUT_CHECK_ENTERING 0x1u

#define OUTPUT_CHECK_LEAVING 0x2u

#define OUTPUT_CHECK_FIRST 0x4u

#define OUTPUT_CHECK_LAST 0x8u

#define OUTPUT_CHECK_CARRIED 0x10u

#define OUTPUT_CHECK_BACK_SHIFT 8u

#define OUTPUT_CHECK_AHEAD_SHIFT 16u

#define OUTPUT_CHECK_HESSIAN_SHIFT 24u

// the nodes' state: a start entering the view, daughter two, an end leaving it
#define OUTPUT_CHECK_STATE_ENTERED 0x1u

#define OUTPUT_CHECK_STATE_SPLIT 0x8u

#define OUTPUT_CHECK_STATE_LEFT 0x20u

// CRC-64/XZ's polynomial, reflected
#define OUTPUT_CHECK_POLYNOMIAL 0xC96C5795D7870F42ULL

#define OUTPUT_CHECK_PATH 4096u

#define OUTPUT_CHECK_ROW 1024u

#define OUTPUT_CHECK_CHUNK (1u << 20u)

// the differing rows displayed in full, each file's first
#define OUTPUT_CHECK_DISPLAYED 5u

static const char OUTPUT_CHECK_NODES_HEADER[] =
    "sample\ttime\tleaf\tz\ty\tx\tvoxels\tobject\tobject_members\tforward\tdeparture\tretained\tobject_link\tobject_"
    "links"
    "\tnull_draws\tnull_at_least\tnull_best\ttower_target\ttower_rounds\tbackward\tbody\tstate\tparent\ttouches"
    "\tsplit_from";

static const char OUTPUT_CHECK_SUBMISSION_HEADER[] = "id,dataset,row_type,node_id,t,z,y,x,source_id,target_id";

// a file read a line at a time through a chunk, counting its bytes, line feeds and carriage returns as they pass
typedef struct
{
    const char *name;
    PlatformFile *file;
    unsigned char *chunk;
    size_t size;
    size_t at;
    char *line;
    size_t capacity;
    size_t length;
    int ended;
    unsigned long long bytes;
    unsigned long long feeds;
    unsigned long long returns;
    unsigned long long lines;
    unsigned long long compared;
    unsigned long long differing;
    unsigned long long missing;
} OutputCheckText;

// a sample's graph: each frame's first point among the sample's points, and each point's voxel, its link out (the
// target's leaf) with the link's cost, its second link out when it is a division's parent (daughter two's leaf), its
// link in (the source's leaf), the faces its .links prediction crosses with the .links' outside flag, and its .faces
// flags (0 without a .faces). `divisions` and `moved` count the divisions its .divide made, and those that moved a
// link; `faced` is 1 when it has a .faces; `summed` is 1 once the .links' CRC-64 is `crc`, -1 when it did not read
typedef struct
{
    unsigned int head[OUTPUT_CHECK_POINTS_HEAD];
    unsigned long long points;
    unsigned long long *first;
    unsigned int *voxels;
    unsigned int *forward;
    unsigned int *second;
    unsigned int *backward;
    unsigned long long *cost;
    unsigned int *ahead;
    unsigned int *outside;
    unsigned int *faces;
    size_t capacity;
    size_t first_capacity;
    unsigned long long edges;
    unsigned long long divisions;
    unsigned long long moved;
    unsigned long long faults;
    unsigned long long crc;
    int summed;
    int faced;
} OutputCheckGraph;

static int output_check_read(PlatformFile *file, void *words, size_t bytes)
{
    return (bytes == 0u) || (platform_file_read_items(words, 1u, bytes, file) == bytes);
}

static int output_check_ended(PlatformFile *file)
{
    return (platform_file_char_get(file) == PLATFORM_FILE_END) && (platform_file_ended(file) != 0);
}

static int output_check_path(char *path, size_t capacity, const char *set, const char *sample, const char *suffix)
{
    VerbaLinea formed_line_1 = mmgr_line_over(path, capacity);
    mmgr_line_put(&formed_line_1, set);
    mmgr_line_put(&formed_line_1, "/");
    mmgr_line_put(&formed_line_1, sample);
    mmgr_line_put(&formed_line_1, "/");
    mmgr_line_put(&formed_line_1, sample);
    mmgr_line_put(&formed_line_1, suffix);
    (void)mmgr_line_finish(&formed_line_1);
    const int written = (int)formed_line_1.at;
    // the compare takes a non-negative length whole against the capacity
    return (written > 0) && ((size_t)written < capacity);
}

// the next line, its line feed taken off, into text->line; 0 at the file's end
static int output_check_next(OutputCheckText *text)
{
    text->length = 0u;
    int any = 0;
    for (;;)
    {
        if (text->at == text->size)
        {
            text->size = text->ended ? 0u : platform_file_read_items(text->chunk, 1u, OUTPUT_CHECK_CHUNK, text->file);
            text->at = 0u;
            text->ended = text->ended || (text->size == 0u);
            if (text->size == 0u)
            {
                text->lines += any ? 1ULL : 0ULL;
                return any;
            }
            text->bytes += text->size;
            for (size_t at = 0u; at < text->size; at += 1u)
            {
                text->feeds += (text->chunk[at] == '\n') ? 1ULL : 0ULL;
                text->returns += (text->chunk[at] == '\r') ? 1ULL : 0ULL;
            }
        }
        const unsigned char *const start = &text->chunk[text->at];
        // Explicit cast reads the found place as the bytes of the chunk
        const unsigned char *const feed = (const unsigned char *)EMBED_CALL(
            memor.chr, MemoriaCfg, .src = start, .bytes = text->size - text->at, .val = '\n');
        const size_t taken = (feed != NULL) ? (size_t)(feed - start) : (text->size - text->at);
        if ((text->length + taken + 1u) > text->capacity)
        {
            const size_t capacity = 2u * (text->length + taken + 1u);
            char *const grown = (char *)platform_cell_grown(text->line, text->capacity, capacity,
                                                            platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
            if (grown == NULL)
            {
                {
                    VerbaLinea *const output_line = platform_line_out();
                    mmgr_line_put(output_line, "  ");
                    mmgr_line_put(output_line, text->name);
                    mmgr_line_put(output_line, ": a line's memory could not be reserved");
                    mmgr_line_ch(output_line, '\n');
                    platform_line_out_ended();
                }
                return 0;
            }
            text->line = grown;
            text->capacity = capacity;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &text->line[text->length], .src = start, .bytes = taken);
        text->length += taken;
        text->line[text->length] = '\0';
        any = 1;
        text->at += taken + ((feed != NULL) ? 1u : 0u);
        if (feed != NULL)
        {
            text->lines += 1ULL;
            return 1;
        }
    }
}

static int output_check_open(OutputCheckText *text, const char *name)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = text, .bytes = sizeof(*text), .val = 0);
    text->name = name;
    text->file = platform_file_open(name, "rb");
    // The text lasts past this call until the caller closes it, and its line grows across the rows. No call below the
    // caller holds that life: the persistent tier
    text->chunk = (unsigned char *)platform_cell_taken(OUTPUT_CHECK_CHUNK, platform_place_g_program_owner,
                                                       PLATFORM_TIER_PERSISTENT);
    text->capacity = OUTPUT_CHECK_ROW;
    text->line = (char *)platform_cell_taken(text->capacity, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    return (text->file != NULL) && (text->chunk != NULL) && (text->line != NULL);
}

static void output_check_close(OutputCheckText *text)
{
    if (text->file != NULL)
    {
        platform_file_close(text->file);
    }
    platform_cell_released(text->chunk, platform_place_g_program_owner);
    platform_cell_released(text->line, platform_place_g_program_owner);
    text->file = NULL;
    text->chunk = NULL;
    text->line = NULL;
}

// the file's next row against the rebuilt one; `number` is the row's line in the file, counting from 1
static void output_check_row(OutputCheckText *text, const char *expected, size_t length)
{
    if (output_check_next(text) == 0)
    {
        text->missing += 1ULL;
        return;
    }
    text->compared += 1ULL;
    const int same = (text->length == length) &&
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text->line, .other = expected, .bytes = length) == 0);
    if (same == 0)
    {
        text->differing += 1ULL;
        if (text->differing <= OUTPUT_CHECK_DISPLAYED)
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, text->name);
            mmgr_line_put(output_line, " line ");
            mmgr_line_decimal(output_line, text->lines, 1u);
            mmgr_line_put(output_line, " reads:\n    ");
            mmgr_line_put(output_line, text->line);
            mmgr_line_put(output_line, "\n  and was rebuilt as:\n    ");
            mmgr_line_put(output_line, expected);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

static int output_check_reserve(OutputCheckGraph *graph, unsigned long long points, unsigned int frames)
{
    if (((size_t)frames + 2u) > graph->first_capacity)
    {
        // The graph grows across the samples until program_main gives it back. The temporary tier would leave a
        // hole at each growth: the persistent tier
        unsigned long long *const first = (unsigned long long *)platform_cell_grown(
            graph->first, graph->first_capacity * sizeof(unsigned long long),
            ((size_t)frames + 2u) * sizeof(unsigned long long), platform_place_g_program_owner,
            PLATFORM_TIER_PERSISTENT);
        graph->first = (first != NULL) ? first : graph->first;
        graph->first_capacity = (first != NULL) ? ((size_t)frames + 2u) : graph->first_capacity;
    }
    if ((points > ((~(size_t)0) / sizeof(unsigned long long))) || ((size_t)frames + 2u) > graph->first_capacity)
    {
        return 0;
    }
    if ((size_t)points <= graph->capacity)
    {
        return 1;
    }
    const size_t capacity = ((size_t)points > (2u * graph->capacity)) ? (size_t)points : (2u * graph->capacity);
    // The graph grows across the samples until program_main gives it back. The temporary tier would leave a hole at
    // each growth: the persistent tier
    unsigned int *const voxels = (unsigned int *)platform_cell_grown(
        graph->voxels, (graph->capacity + 1u) * sizeof(unsigned int), (capacity + 1u) * sizeof(unsigned int),
        platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    graph->voxels = (voxels != NULL) ? voxels : graph->voxels;
    unsigned int *const forward = (unsigned int *)platform_cell_grown(
        graph->forward, (graph->capacity + 1u) * sizeof(unsigned int), (capacity + 1u) * sizeof(unsigned int),
        platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    graph->forward = (forward != NULL) ? forward : graph->forward;
    unsigned int *const second = (unsigned int *)platform_cell_grown(
        graph->second, (graph->capacity + 1u) * sizeof(unsigned int), (capacity + 1u) * sizeof(unsigned int),
        platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    graph->second = (second != NULL) ? second : graph->second;
    unsigned int *const backward = (unsigned int *)platform_cell_grown(
        graph->backward, (graph->capacity + 1u) * sizeof(unsigned int), (capacity + 1u) * sizeof(unsigned int),
        platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    graph->backward = (backward != NULL) ? backward : graph->backward;
    unsigned long long *const cost = (unsigned long long *)platform_cell_grown(
        graph->cost, (graph->capacity + 1u) * sizeof(unsigned long long), (capacity + 1u) * sizeof(unsigned long long),
        platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    graph->cost = (cost != NULL) ? cost : graph->cost;
    unsigned int *const ahead = (unsigned int *)platform_cell_grown(
        graph->ahead, (graph->capacity + 1u) * sizeof(unsigned int), (capacity + 1u) * sizeof(unsigned int),
        platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    graph->ahead = (ahead != NULL) ? ahead : graph->ahead;
    unsigned int *const outside = (unsigned int *)platform_cell_grown(
        graph->outside, (graph->capacity + 1u) * sizeof(unsigned int), (capacity + 1u) * sizeof(unsigned int),
        platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    graph->outside = (outside != NULL) ? outside : graph->outside;
    unsigned int *const faces = (unsigned int *)platform_cell_grown(
        graph->faces, (graph->capacity + 1u) * sizeof(unsigned int), (capacity + 1u) * sizeof(unsigned int),
        platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    graph->faces = (faces != NULL) ? faces : graph->faces;
    const int ok = (voxels != NULL) && (forward != NULL) && (second != NULL) && (backward != NULL) && (cost != NULL) &&
                   (ahead != NULL) && (outside != NULL) && (faces != NULL);
    graph->capacity = ok ? capacity : graph->capacity;
    return ok;
}

// a fault in the graph, named and counted
static void output_check_fault(OutputCheckGraph *graph, const char *sample, const char *what, unsigned int frame)
{
    graph->faults += 1ULL;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, sample);
        mmgr_line_put(output_line, ": frame ");
        mmgr_line_decimal(output_line, frame, 1u);
        mmgr_line_put(output_line, ": ");
        mmgr_line_put(output_line, what);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

// the faces `place` crosses on `axis` (z 0, y 1, x 2) of `extent`: below 0 the low face, bit 1 << 2 axis, and at or
// past the extent the high, bit 2 << 2 axis
static unsigned int output_check_crossed(unsigned int axis, long long place, long long extent)
{
    return ((place < 0LL) ? (1u << (2u * axis)) : 0u) | ((place >= extent) ? (2u << (2u * axis)) : 0u);
}

// the sample's .points: its head and each frame's voxels, the levels passed over
static int output_check_points(const char *set, const char *sample, OutputCheckGraph *graph)
{
    char path[OUTPUT_CHECK_PATH];
    PlatformFile *const file =
        output_check_path(path, sizeof(path), set, sample, ".points") ? platform_file_open(path, "rb") : NULL;
    // the readings and C, passed over
    unsigned long long *const skipped = (unsigned long long *)platform_cell_taken(
        (1u + OUTPUT_CHECK_READINGS) * sizeof(unsigned long long), platform_place_g_program_owner,
        PLATFORM_TIER_TEMPORARY);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = graph->head, .bytes = sizeof(graph->head), .val = 0);
    int ok = (file != NULL) && (skipped != NULL) && output_check_read(file, graph->head, sizeof(graph->head)) &&
             output_check_read(file, skipped, (1u + OUTPUT_CHECK_READINGS) * sizeof(unsigned long long));
    platform_cell_released(skipped, platform_place_g_program_owner);
    const unsigned long long view = (unsigned long long)graph->head[1] * graph->head[2] * graph->head[3];
    graph->points = 0ULL;
    ok = ok && output_check_reserve(graph, 0ULL, graph->head[0]);
    unsigned int *levels = NULL;
    size_t level_capacity = 0u;
    for (unsigned int frame = 0u; ok && (frame < graph->head[0]); frame += 1u)
    {
        unsigned int count = 0u;
        graph->first[frame] = graph->points;
        ok = output_check_read(file, &count, sizeof(count)) && ((unsigned long long)count <= view) &&
             output_check_reserve(graph, graph->points + count, graph->head[0]) &&
             output_check_read(file, &graph->voxels[graph->points], (size_t)count * sizeof(unsigned int));
        const size_t words = (size_t)count * graph->head[4];
        if (ok && (words > level_capacity))
        {
            unsigned int *const grown = (unsigned int *)platform_cell_grown(
                levels, (level_capacity + 1u) * sizeof(unsigned int), (words + 1u) * sizeof(unsigned int),
                platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
            levels = (grown != NULL) ? grown : levels;
            level_capacity = (grown != NULL) ? words : level_capacity;
        }
        ok = ok && (words <= level_capacity) && output_check_read(file, levels, words * sizeof(unsigned int));
        for (unsigned int point = 0u; ok && (point < count); point += 1u)
        {
            const unsigned long long at = graph->points + point;
            if ((unsigned long long)graph->voxels[at] >= view)
            {
                output_check_fault(graph, sample, "a voxel lies outside the view", frame);
            }
            graph->forward[at] = OUTPUT_CHECK_NONE;
            graph->second[at] = OUTPUT_CHECK_NONE;
            graph->backward[at] = OUTPUT_CHECK_NONE;
            graph->cost[at] = 0ULL;
            graph->ahead[at] = 0u;
            graph->outside[at] = 0u;
            graph->faces[at] = 0u;
        }
        graph->points += ok ? count : 0u;
    }
    if (ok)
    {
        graph->first[graph->head[0]] = graph->points;
    }
    ok = ok && output_check_ended(file);
    if (file != NULL)
    {
        platform_file_close(file);
    }
    platform_cell_released(levels, platform_place_g_program_owner);
    if (ok == 0)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, sample);
            mmgr_line_put(output_line, ": its .points does not open, stops short, or goes on past its last frame");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        graph->faults += 1ULL;
    }
    return ok;
}

// the sample's .links: each pair's chosen links, checked against the points
static int output_check_links(const char *set, const char *sample, OutputCheckGraph *graph)
{
    char path[OUTPUT_CHECK_PATH];
    PlatformFile *const file =
        output_check_path(path, sizeof(path), set, sample, ".links") ? platform_file_open(path, "rb") : NULL;
    unsigned int head[OUTPUT_CHECK_LINKS_HEAD];
    int ok = (file != NULL) && output_check_read(file, head, sizeof(head));
    if (ok &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = head, .other = graph->head, .bytes = 4u * sizeof(unsigned int)) != 0))
    {
        output_check_fault(graph, sample, "the .links' frames or view are not the .points'", 0u);
        ok = 0;
    }
    unsigned int words[OUTPUT_CHECK_GATE_WORDS];
    for (unsigned int frame = 0u; ok && ((frame + 1u) < graph->head[0]); frame += 1u)
    {
        const unsigned long long now = graph->first[frame];
        const unsigned long long next = graph->first[frame + 1u];
        const unsigned long long sources = next - now;
        const unsigned long long targets = graph->first[frame + 2u] - next;
        unsigned int record[OUTPUT_CHECK_PAIR_WORDS];
        ok = output_check_read(file, record, sizeof(record));
        if (ok && ((record[0] != sources) || (record[1] != targets)))
        {
            output_check_fault(graph, sample, "the pair record's sources or targets are not the frames' points", frame);
            ok = 0;
        }
        for (unsigned int source = 0u; ok && (source < record[0]); source += 1u)
        {
            ok = output_check_read(file, words, OUTPUT_CHECK_SOURCE_WORDS * sizeof(unsigned int));
            unsigned int ahead = 0u;
            for (unsigned int axis = 0u; ok && (axis < OUTPUT_CHECK_AXES); axis += 1u)
            {
                // a prediction is written as its two's complement word
                ahead |= output_check_crossed(axis, (long long)(int)words[axis], (long long)graph->head[1u + axis]);
            }
            graph->ahead[now + source] = ok ? ahead : 0u;
            graph->outside[now + source] = (ok && ((words[3] & OUTPUT_CHECK_OUTSIDE) != 0u)) ? 1u : 0u;
        }
        unsigned int chosen = 0u;
        for (unsigned int pair = 0u; ok && (pair < record[2]); pair += 1u)
        {
            ok = output_check_read(file, words, OUTPUT_CHECK_GATE_WORDS * sizeof(unsigned int));
            if ((ok == 0) || ((words[6] & OUTPUT_CHECK_CHOSEN) == 0u))
            {
                continue;
            }
            chosen += 1u;
            if ((words[0] >= record[0]) || (words[1] >= record[1]))
            {
                output_check_fault(graph, sample, "a chosen link lies past the frames' points", frame);
                continue;
            }
            if (graph->forward[now + words[0]] != OUTPUT_CHECK_NONE)
            {
                output_check_fault(graph, sample, "a point has two chosen links out", frame);
            }
            if (graph->backward[next + words[1]] != OUTPUT_CHECK_NONE)
            {
                output_check_fault(graph, sample, "a point has two chosen links in", frame + 1u);
            }
            graph->forward[now + words[0]] = words[1];
            graph->backward[next + words[1]] = words[0];
            graph->cost[now + words[0]] = (unsigned long long)words[2] | ((unsigned long long)words[3] << 32u);
        }
        if (ok && (chosen != record[4]))
        {
            output_check_fault(graph, sample, "the pair's chosen links are not its record's count", frame);
        }
    }
    ok = ok && output_check_ended(file);
    if (file != NULL)
    {
        platform_file_close(file);
    }
    if (ok == 0)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, sample);
            mmgr_line_put(
                output_line,
                ": its .links does not open, stops short, disagrees with its .points, or goes on past its last frame");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        graph->faults += 1ULL;
    }
    return ok;
}

// the whole file's CRC-64/XZ, a bit at a time from the polynomial; 0 when the file does not read whole
static int output_check_crc(const char *path, unsigned long long *crc)
{
    PlatformFile *const file = platform_file_open(path, "rb");
    unsigned char *const chunk = (unsigned char *)platform_cell_taken(OUTPUT_CHECK_CHUNK,
                                                                      platform_place_g_program_owner,
                                                                      PLATFORM_TIER_TEMPORARY);
    unsigned long long table[256];
    for (unsigned int byte = 0u; byte < 256u; byte += 1u)
    {
        unsigned long long value = byte;
        for (unsigned int bit = 0u; bit < 8u; bit += 1u)
        {
            value = ((value & 1ULL) != 0ULL) ? ((value >> 1u) ^ OUTPUT_CHECK_POLYNOMIAL) : (value >> 1u);
        }
        table[byte] = value;
    }
    unsigned long long running = ~0ULL;
    size_t read = 0u;
    do
    {
        read = ((file != NULL) && (chunk != NULL)) ? platform_file_read_items(chunk, 1u, OUTPUT_CHECK_CHUNK, file) : 0u;
        for (size_t at = 0u; at < read; at += 1u)
        {
            running = table[(running ^ chunk[at]) & 0xFFULL] ^ (running >> 8u);
        }
    } while (read == OUTPUT_CHECK_CHUNK);
    const int complete =
        (file != NULL) && (chunk != NULL) && (platform_file_failed(file) == 0) && (platform_file_ended(file) != 0);
    if (file != NULL)
    {
        platform_file_close(file);
    }
    platform_cell_released(chunk, platform_place_g_program_owner);
    *crc = ~running;
    return complete;
}

// the CRC-64 of the sample's .links, read once for its .faces and its .divide; 0 when the .links does not read whole
static int output_check_links_crc(const char *set, const char *sample, OutputCheckGraph *graph)
{
    if (graph->summed == 0)
    {
        char path[OUTPUT_CHECK_PATH];
        const int complete =
            output_check_path(path, sizeof(path), set, sample, ".links") && output_check_crc(path, &graph->crc);
        graph->summed = complete ? 1 : -1;
    }
    return graph->summed == 1;
}

// `bytes` of the file read and passed over through `chunk`, which contains OUTPUT_CHECK_CHUNK bytes
static int output_check_pass(PlatformFile *file, unsigned long long bytes, unsigned char *chunk)
{
    while (bytes > 0ULL)
    {
        const size_t taken = (bytes < OUTPUT_CHECK_CHUNK) ? (size_t)bytes : OUTPUT_CHECK_CHUNK;
        if (platform_file_read_items(chunk, 1u, taken, file) != taken)
        {
            return 0;
        }
        bytes -= taken;
    }
    return 1;
}

// the sample's .drift: its head against the .points' frames and view, and each frame's lag onto it (0 at frame 0) into
// `lags`, three a frame. The file ended at its last frame
static int output_check_drift(const char *set, const char *sample, OutputCheckGraph *graph, int *lags)
{
    char path[OUTPUT_CHECK_PATH];
    PlatformFile *const file =
        output_check_path(path, sizeof(path), set, sample, ".drift") ? platform_file_open(path, "rb") : NULL;
    unsigned int head[OUTPUT_CHECK_DRIFT_HEAD];
    int ok = (file != NULL) && output_check_read(file, head, sizeof(head));
    if (ok &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = head, .other = graph->head, .bytes = 4u * sizeof(unsigned int)) != 0))
    {
        output_check_fault(graph, sample, "the .drift's frames or view are not the .points'", 0u);
        ok = 0;
    }
    for (unsigned int frame = 0u; ok && (frame < graph->head[0]); frame += 1u)
    {
        unsigned int positives = 0u;
        unsigned int agreement = 0u;
        int *const lag = &lags[OUTPUT_CHECK_AXES * (size_t)frame];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = lag, .bytes = OUTPUT_CHECK_AXES * sizeof(int), .val = 0);
        ok = output_check_read(file, &positives, sizeof(positives)) &&
             ((frame == 0u) || (output_check_read(file, lag, OUTPUT_CHECK_AXES * sizeof(int)) &&
                                output_check_read(file, &agreement, sizeof(agreement))));
    }
    ok = ok && output_check_ended(file);
    if (file != NULL)
    {
        platform_file_close(file);
    }
    if (ok == 0)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, sample);
        mmgr_line_put(
            output_line,
            ": its .drift does not open, stops short, disagrees with its .points, or goes on past its last frame");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return ok;
}

// the sample's .shape: its head against the .points' frames, view and limbs, and each point's faces into
// graph->faces, the differences passed over; each frame counts its points, each point's faces are among the six, and
// the file ends at its last frame
static int output_check_hessian(const char *set, const char *sample, OutputCheckGraph *graph, unsigned char *chunk)
{
    char path[OUTPUT_CHECK_PATH];
    PlatformFile *const file =
        output_check_path(path, sizeof(path), set, sample, ".shape") ? platform_file_open(path, "rb") : NULL;
    unsigned int head[OUTPUT_CHECK_HESSIAN_HEAD];
    int ok = (file != NULL) && output_check_read(file, head, sizeof(head));
    if (ok &&
        ((EMBED_CALL(memor.cmp, MemoriaCfg, .src = head, .other = graph->head, .bytes = 4u * sizeof(unsigned int)) !=
          0) ||
         (head[4] != graph->head[4]) || ((unsigned long long)head[5] != ((unsigned long long)graph->head[4] + 1ULL))))
    {
        output_check_fault(graph, sample, "the .shape's frames, view or limbs are not the .points'", 0u);
        ok = 0;
    }
    // a point's differences, in words: six of the shape's limbs, below 6 x 2^32. A head that no read gave has none
    const unsigned long long differences = ok ? ((unsigned long long)OUTPUT_CHECK_HESSIAN_ENTRIES * head[5]) : 0ULL;
    for (unsigned int frame = 0u; ok && (frame < graph->head[0]); frame += 1u)
    {
        const unsigned long long now = graph->first[frame];
        const unsigned long long points = graph->first[frame + 1u] - now;
        unsigned int count = 0u;
        ok = output_check_read(file, &count, sizeof(count));
        if (ok && (count != points))
        {
            output_check_fault(graph, sample, "the .shape's count is not the frame's points", frame);
            ok = 0;
        }
        const int fits = (count == 0u) || (differences <= ((0x7FFFFFFFFFFFFFFFULL / 4ULL) / count));
        ok = ok && fits && output_check_read(file, &graph->faces[now], (size_t)count * sizeof(unsigned int)) &&
             output_check_pass(file, (unsigned long long)count * differences * 4ULL, chunk);
        for (unsigned long long point = now; ok && (point < (now + count)); point += 1ULL)
        {
            if ((graph->faces[point] & ~OUTPUT_CHECK_SIX) != 0u)
            {
                output_check_fault(graph, sample, "a point's .shape faces are not among the six", frame);
                ok = 0;
            }
        }
    }
    ok = ok && output_check_ended(file);
    if (file != NULL)
    {
        platform_file_close(file);
    }
    if (ok == 0)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, sample);
        mmgr_line_put(
            output_line,
            ": its .shape does not open, stops short, disagrees with its .points, or goes on past its last frame");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return ok;
}

// each point's .faces words as this reader makes them from the graph as the .links gave it, before any .divide, the
// lags and the .shape's faces in graph->faces; the flags go back into graph->faces. Each .links outside flag must be
// its prediction's. `words` contains OUTPUT_CHECK_FACES_WORDS a point
static int output_check_rebuild(const char *sample, OutputCheckGraph *graph, const int *lags, unsigned int *words)
{
    const unsigned long long plane = (unsigned long long)graph->head[2] * graph->head[3];
    const unsigned long long width = graph->head[3];
    const long long extent[OUTPUT_CHECK_AXES] = {graph->head[1], graph->head[2], graph->head[3]};
    for (unsigned int frame = 0u; frame < graph->head[0]; frame += 1u)
    {
        const int later = (frame + 1u) < graph->head[0];
        for (unsigned long long point = graph->first[frame]; point < graph->first[frame + 1u]; point += 1ULL)
        {
            const unsigned long long voxel = graph->voxels[point];
            const long long place[OUTPUT_CHECK_AXES] = {
                (long long)(voxel / plane), (long long)((voxel % plane) / width), (long long)(voxel % width)};
            const unsigned int onto = graph->forward[point];
            const int carried = (frame != 0u) && later && (onto != OUTPUT_CHECK_NONE);
            long long target[OUTPUT_CHECK_AXES] = {0LL, 0LL, 0LL};
            if (carried)
            {
                const unsigned long long reached = graph->voxels[graph->first[frame + 1u] + onto];
                target[0] = (long long)(reached / plane);
                target[1] = (long long)((reached % plane) / width);
                target[2] = (long long)(reached % width);
            }
            unsigned int back = 0u;
            unsigned int *const word = &words[OUTPUT_CHECK_FACES_WORDS * point];
            for (unsigned int axis = 0u; axis < OUTPUT_CHECK_AXES; axis += 1u)
            {
                long long backward = place[axis];
                if (frame != 0u)
                {
                    backward -= lags[(OUTPUT_CHECK_AXES * (size_t)frame) + axis];
                }
                if (carried)
                {
                    // the link's motion less the drift onto its target's frame
                    backward -= target[axis] - place[axis] - lags[(OUTPUT_CHECK_AXES * ((size_t)frame + 1u)) + axis];
                }
                if ((backward < -0x80000000LL) || (backward > 0x7FFFFFFFLL))
                {
                    output_check_fault(graph, sample, "a point's back-prediction passes 32 bits", frame);
                    return 0;
                }
                // a back-prediction represented in [-2^31, 2^31) is written as its two's complement word
                word[axis] = (unsigned int)(int)backward;
                back |= output_check_crossed(axis, backward, extent[axis]);
            }
            const unsigned int ahead = later ? graph->ahead[point] : 0u;
            if (later && ((ahead != 0u) != (graph->outside[point] != 0u)))
            {
                output_check_fault(graph, sample, "a .links outside flag is not its prediction's", frame);
                return 0;
            }
            const int start = (frame != 0u) && (graph->backward[point] == OUTPUT_CHECK_NONE);
            const int end = later && (onto == OUTPUT_CHECK_NONE);
            unsigned int flags = (back << OUTPUT_CHECK_BACK_SHIFT) | (ahead << OUTPUT_CHECK_AHEAD_SHIFT) |
                                 (graph->faces[point] << OUTPUT_CHECK_HESSIAN_SHIFT);
            flags |= (frame == 0u) ? OUTPUT_CHECK_FIRST : 0u;
            flags |= later ? 0u : OUTPUT_CHECK_LAST;
            flags |= carried ? OUTPUT_CHECK_CARRIED : 0u;
            flags |= (start && (back != 0u)) ? OUTPUT_CHECK_ENTERING : 0u;
            flags |= (end && (ahead != 0u)) ? OUTPUT_CHECK_LEAVING : 0u;
            word[OUTPUT_CHECK_AXES] = flags;
            graph->faces[point] = flags;
        }
    }
    return 1;
}

// the sample's .faces, when there is one: its head against the .points' frames and view and the CRC-64 of the .links
// beside it, then each point's words against those rebuilt from the .points, the .drift, the .shape and the .links
// (output_check_rebuild), the file ended at its last frame. A .faces that does not open is none, and every point's
// flags stay 0
static int output_check_faces(const char *set, const char *sample, OutputCheckGraph *graph)
{
    char path[OUTPUT_CHECK_PATH];
    PlatformFile *const file =
        output_check_path(path, sizeof(path), set, sample, ".faces") ? platform_file_open(path, "rb") : NULL;
    graph->faced = 0;
    if (file == NULL)
    {
        return 1;
    }
    graph->faced = 1;
    unsigned int head[OUTPUT_CHECK_FACES_HEAD];
    int ok = output_check_read(file, head, sizeof(head));
    if (ok &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = head, .other = graph->head, .bytes = 4u * sizeof(unsigned int)) != 0))
    {
        output_check_fault(graph, sample, "the .faces' frames or view are not the .points'", 0u);
        ok = 0;
    }
    if (ok && ((output_check_links_crc(set, sample, graph) == 0) ||
               (graph->crc != ((unsigned long long)head[4] | ((unsigned long long)head[5] << 32u)))))
    {
        output_check_fault(graph, sample, "the .faces was not made from the .links beside it: the CRC-64 differs", 0u);
        ok = 0;
    }
    int *const lags = (int *)platform_cell_taken(((size_t)graph->head[0] + 1u) * OUTPUT_CHECK_AXES * sizeof(int),
                                                 platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const chunk = (unsigned char *)platform_cell_taken(OUTPUT_CHECK_CHUNK,
                                                                      platform_place_g_program_owner,
                                                                      PLATFORM_TIER_TEMPORARY);
    unsigned int *const rebuilt = (unsigned int *)platform_cell_taken(
        ((size_t)graph->points + 1u) * OUTPUT_CHECK_FACES_WORDS * sizeof(unsigned int), platform_place_g_program_owner,
        PLATFORM_TIER_TEMPORARY);
    ok = ok && (lags != NULL) && (chunk != NULL) && (rebuilt != NULL) && output_check_drift(set, sample, graph, lags) &&
         output_check_hessian(set, sample, graph, chunk) && output_check_rebuild(sample, graph, lags, rebuilt);
    for (unsigned int frame = 0u; ok && (frame < graph->head[0]); frame += 1u)
    {
        const unsigned long long now = graph->first[frame];
        const unsigned long long points = graph->first[frame + 1u] - now;
        unsigned int count = 0u;
        ok = output_check_read(file, &count, sizeof(count));
        if (ok && (count != points))
        {
            output_check_fault(graph, sample, "the .faces' count is not the frame's points", frame);
            ok = 0;
        }
        for (unsigned long long point = now; ok && (point < (now + count)); point += 1ULL)
        {
            unsigned int words[OUTPUT_CHECK_FACES_WORDS];
            ok = output_check_read(file, words, sizeof(words));
            const unsigned int *const expected = &rebuilt[OUTPUT_CHECK_FACES_WORDS * point];
            if (ok && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = words, .other = expected, .bytes = sizeof(words)) != 0))
            {
                {
                    VerbaLinea *const output_line = platform_line_out();
                    mmgr_line_put(output_line, "  ");
                    mmgr_line_put(output_line, sample);
                    mmgr_line_put(output_line, ": frame ");
                    mmgr_line_decimal(output_line, frame, 1u);
                    mmgr_line_put(output_line, ": point ");
                    mmgr_line_decimal(output_line, point - now, 1u);
                    mmgr_line_put(output_line, " of its .faces reads (");
                    mmgr_line_decimal_signed(output_line, (int)words[0]);
                    mmgr_line_put(output_line, ", ");
                    mmgr_line_decimal_signed(output_line, (int)words[1]);
                    mmgr_line_put(output_line, ", ");
                    mmgr_line_decimal_signed(output_line, (int)words[2]);
                    mmgr_line_put(output_line, ") ");
                    {
                        char linea_piece[24u];
                        VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, sizeof linea_piece);
                        mmgr_line_hex(&linea_piece_line, (embed_u64)(words[3]), 8u);
                        const size_t linea_length = mmgr_line_finish(&linea_piece_line);
                        for (size_t linea_at = 0u; linea_at < linea_length; linea_at += 1u)
                        {
                            if (linea_piece[linea_at] >= 'a')
                            {
                                linea_piece[linea_at] = (char)(linea_piece[linea_at] - ('a' - 'A'));
                            }
                        }
                        (void)mmgr_line_put_n(output_line, linea_piece, linea_length);
                    }
                    mmgr_line_put(output_line, ", and was rebuilt as (");
                    mmgr_line_decimal_signed(output_line, (int)expected[0]);
                    mmgr_line_put(output_line, ", ");
                    mmgr_line_decimal_signed(output_line, (int)expected[1]);
                    mmgr_line_put(output_line, ", ");
                    mmgr_line_decimal_signed(output_line, (int)expected[2]);
                    mmgr_line_put(output_line, ") ");
                    {
                        char linea_piece[24u];
                        VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, sizeof linea_piece);
                        mmgr_line_hex(&linea_piece_line, (embed_u64)(expected[3]), 8u);
                        const size_t linea_length = mmgr_line_finish(&linea_piece_line);
                        for (size_t linea_at = 0u; linea_at < linea_length; linea_at += 1u)
                        {
                            if (linea_piece[linea_at] >= 'a')
                            {
                                linea_piece[linea_at] = (char)(linea_piece[linea_at] - ('a' - 'A'));
                            }
                        }
                        (void)mmgr_line_put_n(output_line, linea_piece, linea_length);
                    }
                    mmgr_line_ch(output_line, '\n');
                    platform_line_out_ended();
                }
                output_check_fault(graph, sample,
                                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = words, .other = expected,
                                               .bytes = 3u * sizeof(unsigned int)) != 0)
                                       ? "a point's back-prediction is not the one rebuilt"
                                       : "a point's flags are not the ones rebuilt",
                                   frame);
                ok = 0;
            }
        }
    }
    ok = ok && output_check_ended(file);
    platform_file_close(file);
    platform_cell_released(lags, platform_place_g_program_owner);
    platform_cell_released(chunk, platform_place_g_program_owner);
    platform_cell_released(rebuilt, platform_place_g_program_owner);
    if (ok == 0)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, sample);
            mmgr_line_put(output_line, ": its .faces stops short, breaks a rule above, or goes on past its last frame");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        graph->faults += 1ULL;
    }
    return ok;
}

// the sample's .divide, when there is one: its head, then each division checked against the graph as it is and
// made. A .divide that does not open is none
static int output_check_divide(const char *set, const char *sample, OutputCheckGraph *graph)
{
    char path[OUTPUT_CHECK_PATH];
    PlatformFile *const file =
        output_check_path(path, sizeof(path), set, sample, ".divide") ? platform_file_open(path, "rb") : NULL;
    graph->divisions = 0ULL;
    graph->moved = 0ULL;
    if (file == NULL)
    {
        return 1;
    }
    unsigned int head[OUTPUT_CHECK_DIVIDE_HEAD];
    int ok = output_check_read(file, head, sizeof(head));
    if (ok &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = head, .other = graph->head, .bytes = 4u * sizeof(unsigned int)) != 0))
    {
        output_check_fault(graph, sample, "the .divide's frames or view are not the .points'", 0u);
        ok = 0;
    }
    if (ok && ((output_check_links_crc(set, sample, graph) == 0) ||
               (graph->crc != ((unsigned long long)head[4] | ((unsigned long long)head[5] << 32u)))))
    {
        output_check_fault(graph, sample, "the .divide was not made from the .links beside it: the CRC-64 differs", 0u);
        ok = 0;
    }
    for (unsigned int frame = 0u; ok && ((frame + 1u) < graph->head[0]); frame += 1u)
    {
        const unsigned long long now = graph->first[frame];
        const unsigned long long next = graph->first[frame + 1u];
        const unsigned long long sources = next - now;
        const unsigned long long targets = graph->first[frame + 2u] - next;
        unsigned int count = 0u;
        ok = output_check_read(file, &count, sizeof(count)) && ((unsigned long long)count <= sources);
        long long previous = -1LL;
        for (unsigned int at = 0u; ok && (at < count); at += 1u)
        {
            unsigned int words[OUTPUT_CHECK_DIVISION_WORDS];
            ok = output_check_read(file, words, sizeof(words));
            if (ok == 0)
            {
                continue;
            }
            const unsigned int parent = words[0];
            const unsigned int one = words[1];
            const unsigned int two = words[2];
            const unsigned int left = words[3];
            const char *fault = NULL;
            if (((unsigned long long)parent >= sources) || ((long long)parent <= previous))
            {
                fault = "a division's parent lies past the frame's points or out of order";
            }
            else if ((graph->forward[now + parent] == OUTPUT_CHECK_NONE) || (graph->forward[now + parent] != one))
            {
                fault = "a division's daughter one is not its parent's link";
            }
            else if (((unsigned long long)two >= targets) || (two == one))
            {
                fault = "a division's daughter two lies past the frame's points or is daughter one";
            }
            else if (graph->backward[next + two] != left)
            {
                fault = "a division's daughter two does not come from the point it names";
            }
            else if ((left != OUTPUT_CHECK_NONE) && (graph->second[now + left] != OUTPUT_CHECK_NONE))
            {
                fault = "a division takes daughter two from a point that divides";
            }
            if (fault != NULL)
            {
                output_check_fault(graph, sample, fault, frame);
                ok = 0;
                continue;
            }
            if (left != OUTPUT_CHECK_NONE)
            {
                graph->forward[now + left] = OUTPUT_CHECK_NONE;
                graph->cost[now + left] = 0ULL;
                graph->moved += 1ULL;
            }
            graph->second[now + parent] = two;
            graph->backward[next + two] = parent;
            graph->divisions += 1ULL;
            previous = (long long)parent;
        }
    }
    ok = ok && output_check_ended(file);
    platform_file_close(file);
    if (ok == 0)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, sample);
            mmgr_line_put(output_line,
                          ": its .divide stops short, breaks a rule above, or goes on past its last frame pair");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        graph->faults += 1ULL;
    }
    return ok;
}

// every rebuilt row of the sample, each checked against the files' next rows; `row` is the submission's running id
static void output_check_rows(const char *sample, const OutputCheckGraph *graph, OutputCheckText *nodes,
                              OutputCheckText *submission, unsigned long long *row)
{
    char expected[OUTPUT_CHECK_ROW];
    const unsigned long long plane = (unsigned long long)graph->head[2] * graph->head[3];
    const unsigned long long width = graph->head[3];
    for (unsigned int frame = 0u; frame < graph->head[0]; frame += 1u)
    {
        for (unsigned long long point = graph->first[frame]; point < graph->first[frame + 1u]; point += 1u)
        {
            const unsigned long long voxel = graph->voxels[point];
            const unsigned long long z = voxel / plane;
            const unsigned long long y = (voxel % plane) / width;
            const unsigned long long x = voxel % width;
            const unsigned long long leaf = point - graph->first[frame];
            const long long forward =
                (graph->forward[point] != OUTPUT_CHECK_NONE) ? (long long)graph->forward[point] : -1LL;
            const long long backward =
                (graph->backward[point] != OUTPUT_CHECK_NONE) ? (long long)graph->backward[point] : -1LL;
            const int links = ((forward >= 0LL) ? 1 : 0) + ((graph->second[point] != OUTPUT_CHECK_NONE) ? 1 : 0);
            long long split_from = -1LL;
            if ((frame > 0u) && (backward >= 0LL) &&
                (graph->second[graph->first[frame - 1u] + (unsigned long long)backward] == (unsigned int)leaf))
            {
                split_from = backward;
            }
            // a start and an end are the graph's as it is, after any .divide
            const int start = (frame != 0u) && (backward < 0LL);
            const int end = ((frame + 1u) < graph->head[0]) && (forward < 0LL);
            const unsigned int faces = graph->faces[point];
            const unsigned int state =
                ((split_from >= 0LL) ? OUTPUT_CHECK_STATE_SPLIT : 0u) |
                ((start && (((faces >> OUTPUT_CHECK_BACK_SHIFT) & OUTPUT_CHECK_SIX) != 0u)) ? OUTPUT_CHECK_STATE_ENTERED
                                                                                            : 0u) |
                ((end && (((faces >> OUTPUT_CHECK_AHEAD_SHIFT) & OUTPUT_CHECK_SIX) != 0u)) ? OUTPUT_CHECK_STATE_LEFT
                                                                                           : 0u);
            VerbaLinea formed_line_2 = mmgr_line_over(expected, sizeof(expected));
            mmgr_line_put(&formed_line_2, sample);
            mmgr_line_put(&formed_line_2, "\t");
            mmgr_line_decimal(&formed_line_2, frame, 1u);
            mmgr_line_put(&formed_line_2, "\t");
            mmgr_line_decimal(&formed_line_2, leaf, 1u);
            mmgr_line_put(&formed_line_2, "\t");
            mmgr_line_decimal(&formed_line_2, z, 1u);
            mmgr_line_put(&formed_line_2, "\t");
            mmgr_line_decimal(&formed_line_2, y, 1u);
            mmgr_line_put(&formed_line_2, "\t");
            mmgr_line_decimal(&formed_line_2, x, 1u);
            mmgr_line_put(&formed_line_2, "\t0\t");
            mmgr_line_decimal(&formed_line_2, leaf, 1u);
            mmgr_line_put(&formed_line_2, "\t1\t");
            mmgr_line_decimal_signed(&formed_line_2, forward);
            mmgr_line_put(&formed_line_2, "\t");
            mmgr_line_decimal(&formed_line_2, graph->cost[point], 1u);
            mmgr_line_put(&formed_line_2, "\t0\t");
            mmgr_line_decimal_signed(&formed_line_2, forward);
            mmgr_line_put(&formed_line_2, "\t");
            mmgr_line_decimal_signed(&formed_line_2, links);
            mmgr_line_put(&formed_line_2, "\t0\t0\t0\t-1\t0\t");
            mmgr_line_decimal_signed(&formed_line_2, backward);
            mmgr_line_put(&formed_line_2, "\t");
            mmgr_line_decimal(&formed_line_2, point + 1ULL, 1u);
            mmgr_line_put(&formed_line_2, "\t");
            mmgr_line_decimal(&formed_line_2, state, 1u);
            mmgr_line_put(&formed_line_2, "\t-1\t0\t");
            mmgr_line_decimal_signed(&formed_line_2, split_from);
            (void)mmgr_line_finish(&formed_line_2);
            int length = (int)formed_line_2.at;
            output_check_row(nodes, expected, (length > 0) ? (size_t)length : 0u);
            VerbaLinea formed_line_3 = mmgr_line_over(expected, sizeof(expected));
            mmgr_line_decimal(&formed_line_3, *row, 1u);
            mmgr_line_put(&formed_line_3, ",");
            mmgr_line_put(&formed_line_3, sample);
            mmgr_line_put(&formed_line_3, ",node,");
            mmgr_line_decimal(&formed_line_3, point + 1ULL, 1u);
            mmgr_line_put(&formed_line_3, ",");
            mmgr_line_decimal(&formed_line_3, frame, 1u);
            mmgr_line_put(&formed_line_3, ",");
            mmgr_line_decimal(&formed_line_3, z, 1u);
            mmgr_line_put(&formed_line_3, ",");
            mmgr_line_decimal(&formed_line_3, y, 1u);
            mmgr_line_put(&formed_line_3, ",");
            mmgr_line_decimal(&formed_line_3, x, 1u);
            mmgr_line_put(&formed_line_3, ",-1,-1");
            (void)mmgr_line_finish(&formed_line_3);
            length = (int)formed_line_3.at;
            output_check_row(submission, expected, (length > 0) ? (size_t)length : 0u);
            *row += 1ULL;
        }
    }
    for (unsigned int frame = 0u; (frame + 1u) < graph->head[0]; frame += 1u)
    {
        for (unsigned long long point = graph->first[frame]; point < graph->first[frame + 1u]; point += 1u)
        {
            const unsigned int targets[2] = {graph->forward[point], graph->second[point]};
            for (unsigned int at = 0u; at < 2u; at += 1u)
            {
                if (targets[at] == OUTPUT_CHECK_NONE)
                {
                    continue;
                }
                VerbaLinea formed_line_4 = mmgr_line_over(expected, sizeof(expected));
                mmgr_line_decimal(&formed_line_4, *row, 1u);
                mmgr_line_put(&formed_line_4, ",");
                mmgr_line_put(&formed_line_4, sample);
                mmgr_line_put(&formed_line_4, ",edge,-1,-1,-1,-1,-1,");
                mmgr_line_decimal(&formed_line_4, point + 1ULL, 1u);
                mmgr_line_put(&formed_line_4, ",");
                mmgr_line_decimal(&formed_line_4, graph->first[frame + 1u] + targets[at] + 1ULL, 1u);
                (void)mmgr_line_finish(&formed_line_4);
                const int length = (int)formed_line_4.at;
                output_check_row(submission, expected, (length > 0) ? (size_t)length : 0u);
                *row += 1ULL;
            }
        }
    }
}

static void output_check_report(OutputCheckText *text)
{
    unsigned long long extra = 0ULL;
    while (output_check_next(text))
    {
        extra += 1ULL;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, text->name);
        mmgr_line_put(output_line, ": ");
        mmgr_line_decimal(output_line, text->bytes, 1u);
        mmgr_line_put(output_line, " bytes, ");
        mmgr_line_decimal(output_line, text->feeds, 1u);
        mmgr_line_put(output_line, " LF, ");
        mmgr_line_decimal(output_line, text->returns, 1u);
        mmgr_line_put(output_line, " CR, ");
        mmgr_line_decimal(output_line, text->lines, 1u);
        mmgr_line_put(output_line, " lines; ");
        mmgr_line_decimal(output_line, text->compared, 1u);
        mmgr_line_put(output_line, " rows checked against the rebuilt, ");
        mmgr_line_decimal(output_line, text->differing, 1u);
        mmgr_line_put(output_line, " differ, ");
        mmgr_line_decimal(output_line, text->missing, 1u);
        mmgr_line_put(output_line, " missing, ");
        mmgr_line_decimal(output_line, extra, 1u);
        mmgr_line_put(output_line, " past the rebuilt");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    text->missing += extra;
}

int program_main(int count, char **arguments)
{
    const embed_u32 probe = 1u;
    if (*(const unsigned char *)&probe != 1u)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  this host is not little-endian, and the files are");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }
    if (count < 5)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line,
                          "  usage: output_check <set> <nodes.tsv> <submission.csv> <sample> [<sample> ...]");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }
    const char *const set = arguments[1];
    OutputCheckText nodes;
    OutputCheckText submission;
    // both are opened, and so both are set, before either is closed
    const int nodes_opened = output_check_open(&nodes, arguments[2]);
    const int submission_opened = output_check_open(&submission, arguments[3]);
    const int opened = nodes_opened && submission_opened;
    if (opened == 0)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  the nodes or the submission does not open");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        output_check_close(&nodes);
        output_check_close(&submission);
        return 1;
    }
    output_check_row(&nodes, OUTPUT_CHECK_NODES_HEADER, sizeof(OUTPUT_CHECK_NODES_HEADER) - 1u);
    output_check_row(&submission, OUTPUT_CHECK_SUBMISSION_HEADER, sizeof(OUTPUT_CHECK_SUBMISSION_HEADER) - 1u);
    OutputCheckGraph graph;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &graph, .bytes = sizeof(graph), .val = 0);
    unsigned long long row = 0ULL;
    unsigned long long frames = 0ULL;
    unsigned long long points = 0ULL;
    unsigned long long edges = 0ULL;
    unsigned long long divisions = 0ULL;
    unsigned long long moved = 0ULL;
    unsigned long long faults = 0ULL;
    unsigned int read = 0u;
    // the samples with a .faces, and on the graphs as they are their starts and ends and those crossing a face
    unsigned int faced = 0u;
    unsigned long long totals[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "sample", 16u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "frames", 6u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "nodes", 10u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "edges", 10u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, "faults in its graph; divisions (moving a link)");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    for (int at = 4; at < count; at += 1)
    {
        const char *const sample = arguments[at];
        graph.faults = 0ULL;
        graph.divisions = 0ULL;
        graph.moved = 0ULL;
        graph.summed = 0;
        graph.faced = 0;
        const int complete = output_check_points(set, sample, &graph) && output_check_links(set, sample, &graph) &&
                             output_check_faces(set, sample, &graph) && output_check_divide(set, sample, &graph);
        unsigned long long linked = 0ULL;
        // starts, those entering the view, ends, those leaving it
        unsigned long long crossed[4] = {0ULL, 0ULL, 0ULL, 0ULL};
        for (unsigned int frame = 0u; complete && (frame < graph.head[0]); frame += 1u)
        {
            for (unsigned long long point = graph.first[frame]; point < graph.first[frame + 1u]; point += 1ULL)
            {
                linked += (graph.forward[point] != OUTPUT_CHECK_NONE) ? 1ULL : 0ULL;
                linked += (graph.second[point] != OUTPUT_CHECK_NONE) ? 1ULL : 0ULL;
                const unsigned long long start =
                    ((frame != 0u) && (graph.backward[point] == OUTPUT_CHECK_NONE)) ? 1ULL : 0ULL;
                const unsigned long long end =
                    (((frame + 1u) < graph.head[0]) && (graph.forward[point] == OUTPUT_CHECK_NONE)) ? 1ULL : 0ULL;
                crossed[0] += start;
                crossed[1] +=
                    (((graph.faces[point] >> OUTPUT_CHECK_BACK_SHIFT) & OUTPUT_CHECK_SIX) != 0u) ? start : 0ULL;
                crossed[2] += end;
                crossed[3] +=
                    (((graph.faces[point] >> OUTPUT_CHECK_AHEAD_SHIFT) & OUTPUT_CHECK_SIX) != 0u) ? end : 0ULL;
            }
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_columns(output_line, sample, 16u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_columns(output_line, graph.head[0], 6u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_columns(output_line, graph.points, 10u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_columns(output_line, linked, 10u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal(output_line, graph.faults, 1u);
            mmgr_line_put(output_line, "; ");
            mmgr_line_decimal(output_line, graph.divisions, 1u);
            mmgr_line_put(output_line, " (");
            mmgr_line_decimal(output_line, graph.moved, 1u);
            mmgr_line_put(output_line, ")");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        faults += graph.faults;
        if (complete == 0)
        {
            continue;
        }
        if (graph.faced)
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  ");
                mmgr_line_put_columns(output_line, sample, 16u);
                mmgr_line_put(output_line, " its .faces: ");
                mmgr_line_decimal(output_line, crossed[1], 1u);
                mmgr_line_put(output_line, " of its ");
                mmgr_line_decimal(output_line, crossed[0], 1u);
                mmgr_line_put(output_line, " starts enter the view, ");
                mmgr_line_decimal(output_line, crossed[3], 1u);
                mmgr_line_put(output_line, " of its ");
                mmgr_line_decimal(output_line, crossed[2], 1u);
                mmgr_line_put(output_line, " ends leave it");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            faced += 1u;
            for (unsigned int type = 0u; type < 4u; type += 1u)
            {
                totals[type] += crossed[type];
            }
        }
        read += 1u;
        frames += graph.head[0];
        points += graph.points;
        edges += linked;
        divisions += graph.divisions;
        moved += graph.moved;
        output_check_rows(sample, &graph, &nodes, &submission, &row);
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  rebuilt ");
        mmgr_line_decimal(output_line, read, 1u);
        mmgr_line_put(output_line, " of ");
        mmgr_line_decimal_signed(output_line, count - 4);
        mmgr_line_put(output_line, " samples: ");
        mmgr_line_decimal(output_line, frames, 1u);
        mmgr_line_put(output_line, " frames, ");
        mmgr_line_decimal(output_line, points, 1u);
        mmgr_line_put(output_line, " nodes, ");
        mmgr_line_decimal(output_line, edges, 1u);
        mmgr_line_put(output_line, " edges, ");
        mmgr_line_decimal(output_line, divisions, 1u);
        mmgr_line_put(output_line, " divisions (");
        mmgr_line_decimal(output_line, moved, 1u);
        mmgr_line_put(output_line, " moving a link); ");
        mmgr_line_decimal(output_line, faults, 1u);
        mmgr_line_put(output_line, " faults in the graphs; the nodes should contain ");
        mmgr_line_decimal(output_line, points, 1u);
        mmgr_line_put(output_line, " rows after the header, the submission ");
        mmgr_line_decimal(output_line, row, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    if (faced != 0u)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_decimal(output_line, faced, 1u);
        mmgr_line_put(output_line, " of them with a .faces: ");
        mmgr_line_decimal(output_line, totals[1], 1u);
        mmgr_line_put(output_line, " of their ");
        mmgr_line_decimal(output_line, totals[0], 1u);
        mmgr_line_put(output_line, " starts enter the view, ");
        mmgr_line_decimal(output_line, totals[3], 1u);
        mmgr_line_put(output_line, " of their ");
        mmgr_line_decimal(output_line, totals[2], 1u);
        mmgr_line_put(output_line, " ends leave it");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    output_check_report(&nodes);
    output_check_report(&submission);
    const unsigned long long problems = faults + nodes.differing + nodes.missing + submission.differing +
                                        submission.missing + nodes.returns + submission.returns +
                                        (unsigned long long)(count - 4 - (int)read);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_decimal(output_line, problems, 1u);
        mmgr_line_put(output_line, " problems");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    output_check_close(&nodes);
    output_check_close(&submission);
    platform_cell_released(graph.first, platform_place_g_program_owner);
    platform_cell_released(graph.voxels, platform_place_g_program_owner);
    platform_cell_released(graph.forward, platform_place_g_program_owner);
    platform_cell_released(graph.second, platform_place_g_program_owner);
    platform_cell_released(graph.backward, platform_place_g_program_owner);
    platform_cell_released(graph.cost, platform_place_g_program_owner);
    platform_cell_released(graph.ahead, platform_place_g_program_owner);
    platform_cell_released(graph.outside, platform_place_g_program_owner);
    platform_cell_released(graph.faces, platform_place_g_program_owner);
    return (problems == 0ULL) ? 0 : 1;
}
