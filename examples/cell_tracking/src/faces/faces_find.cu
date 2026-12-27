// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../../../includes/base/error_frame/error_note.h"
#include "../../../../includes/platform/platform.h"
#include "crc.h"
#include "faces.h"
#include "hessian.h"
#include "scan.h"
#include "sort.h"

#include "memoria_operor/memoria_operor.h"

// .points and .shape each open with frames, depth, height, width, the residual's limbs and a sixth word: the contrast's
// bits in .points, the shape's limbs (the residual's and one more) in .shape. A .points frame is its count, each
// point's voxel, then each point's levels; a .shape frame is its count, each point's faces, then each point's six
// differences
#define FACES_SCAN_HEADER_WORDS 6u

// .drift opens with frames, depth, height, width and the three weights; each frame then contains its positive voxels,
// and every frame after the first the lag (z, y, x) carrying the frame before onto it and the agreement at that lag
#define FACES_DRIFT_HEADER_WORDS 7u

// a pair's source records and gate records, and the .links' bytes for its CRC-64, are read this many at a time
#define FACES_CHUNK 65536u

#define FACES_NONE 0xFFFFFFFFu

// one frame as the part stores it: its lag from the frame before (0 at frame 0), and for each point its place, its own
// faces from the .shape, its chosen link in (the source's index in the frame before) and out (the target's index in
// the next), and the faces its prediction crosses
typedef struct
{
    unsigned int count;
    unsigned int capacity;
    int lag[ENGINE_AXES];
    unsigned int *voxels;
    int *places;
    unsigned int *hessian;
    unsigned int *in;
    unsigned int *out;
    unsigned int *ahead;
} FacesFrame;

typedef struct
{
    FacesFrame frames[2];
    unsigned int *words;
    embed_word word_capacity;
    unsigned int *chunk;
} FacesWalk;

// a sample's counts: its starts (the points after frame 0 with no chosen link in) and those entering, its ends (the
// points before the last frame with no chosen link out) and those leaving, the points of the first and last frames, and
// the back-predictions that took a link's motion
typedef struct
{
    unsigned long long frames;
    unsigned long long points;
    unsigned long long starts;
    unsigned long long entering;
    unsigned long long ends;
    unsigned long long leaving;
    unsigned long long first;
    unsigned long long last;
    unsigned long long carried;
} FacesResults;

static int faces_read(PlatformFile *file, void *words, embed_word bytes)
{
    return (bytes == 0u) || (platform_file_read_items(words, 1u, bytes, file) == bytes);
}

static int faces_write(PlatformFile *file, const void *words, embed_word bytes)
{
    return (bytes == 0u) || (platform_file_write_items(words, 1u, bytes, file) == bytes);
}

// a skip past 2^63 - 1 bytes is no file this reads
static int faces_skip(PlatformFile *file, unsigned long long bytes)
{
    return (bytes <= 0x7FFFFFFFFFFFFFFFULL) &&
           (platform_file_seek(file, (long long)bytes, PLATFORM_FILE_FROM_HERE) == 0);
}

// `count` points of `words` 32-bit words each, in bytes, or all ones when that passes 2^63 - 1
static unsigned long long faces_frame_bytes(unsigned long long count, unsigned long long words)
{
    return ((count != 0ULL) && (words > ((0x7FFFFFFFFFFFFFFFULL / 4ULL) / count))) ? ~0ULL : (count * words * 4ULL);
}

// the file's place is its end: every frame read whole, and nothing past the last
static int faces_at_end(PlatformFile *file)
{
    const long long place = platform_file_tell(file);
    const int ended = (place >= 0LL) && (platform_file_seek(file, 0LL, PLATFORM_FILE_FROM_END) == 0);
    return ended && (platform_file_tell(file) == place);
}

// the faces `place` crosses on `axis` of `extent`: below 0 its low face, at or past the extent its high, as the shape's
// face bits order them
static unsigned int faces_crossed(unsigned int axis, long long place, long long extent)
{
    return ((place < 0LL) ? (1u << (2u * axis)) : 0u) | ((place >= extent) ? (2u << (2u * axis)) : 0u);
}

// The frame's arrays, each taken once at the most points of any frame of the set. The count pass over the samples
// finds that count before the first frame fills. The arrays last for faces_find_set alone: the temporary tier. 1, or 0
// where the pool cannot meet an array
static int faces_frame_taken(FacesFrame *frame, unsigned int count)
{
    const embed_word capacity = (embed_word)count + 1u;
    frame->voxels = (unsigned int *)platform_cell_taken(capacity * EMBED_SIZEOF(unsigned int),
                                                        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    frame->places = (int *)platform_cell_taken(ENGINE_AXES * capacity * EMBED_SIZEOF(int),
                                               platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    frame->hessian = (unsigned int *)platform_cell_taken(capacity * EMBED_SIZEOF(unsigned int),
                                                         platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    frame->in = (unsigned int *)platform_cell_taken(capacity * EMBED_SIZEOF(unsigned int),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    frame->out = (unsigned int *)platform_cell_taken(capacity * EMBED_SIZEOF(unsigned int),
                                                     platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    frame->ahead = (unsigned int *)platform_cell_taken(capacity * EMBED_SIZEOF(unsigned int),
                                                       platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const int ok = (frame->voxels != EMBED_NULL) && (frame->places != EMBED_NULL) && (frame->hessian != EMBED_NULL) &&
                   (frame->in != EMBED_NULL) && (frame->out != EMBED_NULL) && (frame->ahead != EMBED_NULL);
    frame->capacity = ok ? count : 0u;
    return ok;
}

// the frame's arrays given back, the last taken first
static void faces_frame_free(FacesFrame *frame)
{
    platform_cell_released(frame->ahead, platform_place_g_program_owner);
    platform_cell_released(frame->out, platform_place_g_program_owner);
    platform_cell_released(frame->in, platform_place_g_program_owner);
    platform_cell_released(frame->hessian, platform_place_g_program_owner);
    platform_cell_released(frame->places, platform_place_g_program_owner);
    platform_cell_released(frame->voxels, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = frame, .bytes = EMBED_SIZEOF(*frame), .val = 0);
}

// The most points of any frame of the sample's .points, counted with no array filled. 1, or 0 where the .points does
// not open or its head does not read. The walk of the sample then names its fault
static int faces_sample_counted(const FacesRequest *request, const char *sample, unsigned int *most)
{
    char points_path[ENGINE_PATH_CAPACITY];
    PlatformFile *const points =
        engine_sample_path(points_path, EMBED_SIZEOF(points_path), request->set, sample, ".points")
            ? platform_file_open(points_path, "rb")
            : EMBED_NULL;
    unsigned int head[FACES_SCAN_HEADER_WORDS];
    *most = 0u;
    int ok = (points != EMBED_NULL) && faces_read(points, head, EMBED_SIZEOF(head)) &&
             faces_skip(points, (1ULL + SCAN_READINGS) * EMBED_SIZEOF(unsigned long long));
    const int headed = ok;
    for (unsigned int frame = 0u; ok && (frame < head[0]); frame += 1u)
    {
        unsigned int count = 0u;
        ok = faces_read(points, &count, EMBED_SIZEOF(count)) &&
             faces_skip(points, (unsigned long long)count * EMBED_SIZEOF(unsigned int)) &&
             faces_skip(points, faces_frame_bytes(count, head[4]));
        *most = (ok && (count > *most)) ? count : *most;
    }
    if (points != EMBED_NULL)
    {
        (void)platform_file_close(points);
    }
    return headed;
}

// the CRC-64 of the whole file (includes/codecs/crc/crc.h's key), read through `chunk`, which contains FACES_CHUNK *
// 4 bytes
static int faces_file_crc(const char *path, unsigned int *chunk, unsigned long long *crc)
{
    PlatformFile *const file = platform_file_open(path, "rb");
    unsigned char *const bytes = (unsigned char *)chunk;
    const embed_word capacity = (embed_word)FACES_CHUNK * EMBED_SIZEOF(unsigned int);
    unsigned long long running = ~0ULL;
    embed_word read = 0u;
    do
    {
        read = (file != EMBED_NULL) ? platform_file_read_items(bytes, 1u, capacity, file) : 0u;
        for (embed_word at = 0u; at < read; at += 1u)
        {
            running = crc_step(CRC_TABLE, running, bytes[at]);
        }
    } while (read == capacity);
    const int complete = (file != EMBED_NULL) && (platform_file_failed(file) == 0) && (platform_file_ended(file) != 0);
    if (file != EMBED_NULL)
    {
        platform_file_close(file);
    }
    *crc = ~running;
    return complete;
}

// frame `frame` of the .points, the .drift and the .shape: the points' voxels (the levels passed over) and places, the
// lag onto the frame, and each point's faces (the differences passed over). Every voxel lies in the view, the .shape
// counts the .points' points, and a point's faces are among the six
static int faces_frame_read(const char *sample, PlatformFile *points, PlatformFile *drift, PlatformFile *hessian,
                            const unsigned int head[FACES_SCAN_HEADER_WORDS], unsigned int hessian_limbs,
                            unsigned int frame, FacesFrame *read)
{
    const unsigned int plane = head[2] * head[3];
    const unsigned int voxels = head[1] * plane;
    unsigned int count = 0u;
    unsigned int shaped = 0u;
    unsigned int positives = 0u;
    unsigned int agreement = 0u;
    int lag[ENGINE_AXES] = {0, 0, 0};
    int ok = faces_read(points, &count, EMBED_SIZEOF(count)) && (count <= voxels) && (count <= read->capacity) &&
             faces_read(points, read->voxels, (embed_word)count * EMBED_SIZEOF(unsigned int)) &&
             faces_skip(points, faces_frame_bytes(count, head[4]));
    ok = ok && faces_read(drift, &positives, EMBED_SIZEOF(positives)) &&
         ((frame == 0u) ||
          (faces_read(drift, lag, EMBED_SIZEOF(lag)) && faces_read(drift, &agreement, EMBED_SIZEOF(agreement))));
    ok = ok && faces_read(hessian, &shaped, EMBED_SIZEOF(shaped)) && (shaped == count) &&
         faces_read(hessian, read->hessian, (embed_word)count * EMBED_SIZEOF(unsigned int)) &&
         faces_skip(hessian, faces_frame_bytes(count, (unsigned long long)HESSIAN_ENTRIES * hessian_limbs));
    for (unsigned int point = 0u; ok && (point < count); point += 1u)
    {
        const unsigned int voxel = read->voxels[point];
        ok = (voxel < voxels) && ((read->hessian[point] & ~FACES_SIX) == 0u);
        // a voxel below the view's voxels, below 2^31, gives places below 2^31, each fitting int
        read->places[(ENGINE_AXES * (embed_word)point) + 0u] = (int)(voxel / plane);
        read->places[(ENGINE_AXES * (embed_word)point) + 1u] = (int)((voxel % plane) / head[3]);
        read->places[(ENGINE_AXES * (embed_word)point) + 2u] = (int)(voxel % head[3]);
        read->in[point] = FACES_NONE;
        read->out[point] = FACES_NONE;
        read->ahead[point] = 0u;
    }
    if (ok == 0)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  faces: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": frame ");
        mmgr_line_decimal(&engine_note.line, frame, 1u);
        mmgr_line_put(&engine_note.line,
                      " did not read whole from the .points, .drift and .shape, a voxel lies outside the view, the "
                      ".shape counts other points, or a point's faces are not among the six");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    read->count = ok ? count : 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = read->lag, .src = lag, .bytes = EMBED_SIZEOF(lag));
    return ok;
}

// frame pair (frame, frame + 1) of the .links: its record against the two frames' points, each source's prediction's
// faces against the source's own flag, and each chosen gate pair as a link, at max one out of each source and one
// into each target (O20)
static int faces_pair_read(const char *sample, PlatformFile *links, const unsigned int head[FACES_SCAN_HEADER_WORDS],
                           unsigned int frame, FacesFrame *now, FacesFrame *next, unsigned int *chunk)
{
    const long long extent[ENGINE_AXES] = {head[1], head[2], head[3]};
    unsigned int record[SORT_PAIR_WORDS];
    if (faces_read(links, record, EMBED_SIZEOF(record)) == 0)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  faces: ");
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
    if ((record[0] != now->count) || (record[1] != next->count))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  faces: ");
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
            mmgr_line_decimal(&engine_note.line, now->count, 1u);
            mmgr_line_put(&engine_note.line, " and ");
            mmgr_line_decimal(&engine_note.line, next->count, 1u);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    const unsigned int batch_max = FACES_CHUNK / SORT_GATE_WORDS;
    for (unsigned int done = 0u; done < record[0];)
    {
        const unsigned int batch = ((record[0] - done) < batch_max) ? (record[0] - done) : batch_max;
        if (faces_read(links, chunk, (embed_word)batch * SORT_SOURCE_WORDS * EMBED_SIZEOF(unsigned int)) == 0)
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  faces: ");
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
        for (unsigned int at = 0u; at < batch; at += 1u)
        {
            const unsigned int *const source = &chunk[SORT_SOURCE_WORDS * at];
            unsigned int ahead = 0u;
            for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
            {
                // a prediction is written as its two's complement word
                ahead |= faces_crossed(axis, (long long)(int)source[axis], extent[axis]);
            }
            const int flagged = (source[ENGINE_AXES] & SORT_SOURCE_OUTSIDE) != 0u;
            if (flagged != (ahead != 0u))
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, "  faces: ");
                    mmgr_line_put(&engine_note.line, sample);
                    mmgr_line_put(&engine_note.line, ": frames ");
                    mmgr_line_decimal(&engine_note.line, frame, 1u);
                    mmgr_line_put(&engine_note.line, " and ");
                    mmgr_line_decimal(&engine_note.line, frame + 1u, 1u);
                    mmgr_line_put(&engine_note.line, ": point ");
                    mmgr_line_decimal(&engine_note.line, done + at, 1u);
                    mmgr_line_put(&engine_note.line, "'s prediction (");
                    mmgr_line_decimal_signed(&engine_note.line, (int)source[0]);
                    mmgr_line_put(&engine_note.line, ", ");
                    mmgr_line_decimal_signed(&engine_note.line, (int)source[1]);
                    mmgr_line_put(&engine_note.line, ", ");
                    mmgr_line_decimal_signed(&engine_note.line, (int)source[2]);
                    mmgr_line_put(&engine_note.line, ") is ");
                    mmgr_line_put(&engine_note.line, (ahead != 0u) ? "outside" : "inside");
                    mmgr_line_put(&engine_note.line, " the view, and the .links flags it ");
                    mmgr_line_put(&engine_note.line, flagged ? "outside" : "inside");
                    mmgr_line_ch(&engine_note.line, '\n');
                    engine_note_written(&engine_note);
                }
                return 0;
            }
            now->ahead[done + at] = ahead;
        }
        done += batch;
    }
    unsigned int chosen = 0u;
    for (unsigned int done = 0u; done < record[2];)
    {
        const unsigned int batch = ((record[2] - done) < batch_max) ? (record[2] - done) : batch_max;
        if (faces_read(links, chunk, (embed_word)batch * SORT_GATE_WORDS * EMBED_SIZEOF(unsigned int)) == 0)
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  faces: ");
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
        for (unsigned int at = 0u; at < batch; at += 1u)
        {
            const unsigned int *const pair = &chunk[SORT_GATE_WORDS * at];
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
                    mmgr_line_put(&engine_note.line, "  faces: ");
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
            if ((now->out[source] != FACES_NONE) || (next->in[target] != FACES_NONE))
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, "  faces: ");
                    mmgr_line_put(&engine_note.line, sample);
                    mmgr_line_put(&engine_note.line, ": frames ");
                    mmgr_line_decimal(&engine_note.line, frame, 1u);
                    mmgr_line_put(&engine_note.line, " and ");
                    mmgr_line_decimal(&engine_note.line, frame + 1u, 1u);
                    mmgr_line_put(&engine_note.line, ": the chosen link ");
                    mmgr_line_decimal(&engine_note.line, source, 1u);
                    mmgr_line_put(&engine_note.line, " to ");
                    mmgr_line_decimal(&engine_note.line, target, 1u);
                    mmgr_line_put(&engine_note.line, " makes two links out of its source or two into its target");
                    mmgr_line_ch(&engine_note.line, '\n');
                    engine_note_written(&engine_note);
                }
                return 0;
            }
            now->out[source] = target;
            next->in[target] = source;
            chosen += 1u;
        }
        done += batch;
    }
    if (chosen != record[4])
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  faces: ");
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

// frame `frame`'s words: its count, then each point's back-prediction and flags. `next` is frame + 1, or EMBED_NULL at
// the last frame
static int faces_frame_write(const char *sample, PlatformFile *faces, const unsigned int head[FACES_SCAN_HEADER_WORDS],
                             unsigned int frame, const FacesFrame *now, const FacesFrame *next, FacesWalk *walk,
                             FacesResults *results)
{
    const long long extent[ENGINE_AXES] = {head[1], head[2], head[3]};
    const embed_word words = 1u + (FACES_POINT_WORDS * (embed_word)now->count);
    if (words > walk->word_capacity)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  faces: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": frame ");
            mmgr_line_decimal(&engine_note.line, frame, 1u);
            mmgr_line_put(&engine_note.line, ": its words pass the count that the walk took");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    walk->words[0] = now->count;
    for (unsigned int point = 0u; point < now->count; point += 1u)
    {
        unsigned int *const word = &walk->words[1u + (FACES_POINT_WORDS * (embed_word)point)];
        const unsigned int onto = now->out[point];
        const int carried = (frame != 0u) && (next != EMBED_NULL) && (onto != FACES_NONE);
        unsigned int back = 0u;
        for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
        {
            const long long place = now->places[(ENGINE_AXES * (embed_word)point) + axis];
            long long backward = (frame == 0u) ? place : (place - (long long)now->lag[axis]);
            if (carried)
            {
                const long long motion = (long long)next->places[(ENGINE_AXES * (embed_word)onto) + axis] - place -
                                         (long long)next->lag[axis];
                backward -= motion;
            }
            if ((backward < -0x80000000LL) || (backward > 0x7FFFFFFFLL))
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, "  faces: ");
                    mmgr_line_put(&engine_note.line, sample);
                    mmgr_line_put(&engine_note.line, ": frame ");
                    mmgr_line_decimal(&engine_note.line, frame, 1u);
                    mmgr_line_put(&engine_note.line, ": point ");
                    mmgr_line_decimal(&engine_note.line, point, 1u);
                    mmgr_line_put(&engine_note.line, "'s back-prediction on axis ");
                    mmgr_line_decimal(&engine_note.line, axis, 1u);
                    mmgr_line_put(&engine_note.line, ", ");
                    mmgr_line_decimal_signed(&engine_note.line, backward);
                    mmgr_line_put(&engine_note.line, ", passes 32 bits");
                    mmgr_line_ch(&engine_note.line, '\n');
                    engine_note_written(&engine_note);
                }
                return 0;
            }
            // a back-prediction represented in [-2^31, 2^31) is written as its two's complement word
            word[axis] = (unsigned int)(int)backward;
            back |= faces_crossed(axis, backward, extent[axis]);
        }
        const int start = (frame != 0u) && (now->in[point] == FACES_NONE);
        const int end = (next != EMBED_NULL) && (onto == FACES_NONE);
        unsigned int flags = (back << FACES_BACK_SHIFT) | (now->ahead[point] << FACES_AHEAD_SHIFT) |
                             (now->hessian[point] << FACES_HESSIAN_SHIFT);
        flags |= (frame == 0u) ? FACES_FIRST : 0u;
        flags |= (next == EMBED_NULL) ? FACES_LAST : 0u;
        flags |= carried ? FACES_CARRIED : 0u;
        flags |= (start && (back != 0u)) ? FACES_ENTERING : 0u;
        flags |= (end && (now->ahead[point] != 0u)) ? FACES_LEAVING : 0u;
        word[ENGINE_AXES] = flags;
        results->starts += start ? 1ULL : 0ULL;
        results->entering += ((flags & FACES_ENTERING) != 0u) ? 1ULL : 0ULL;
        results->ends += end ? 1ULL : 0ULL;
        results->leaving += ((flags & FACES_LEAVING) != 0u) ? 1ULL : 0ULL;
        results->carried += carried ? 1ULL : 0ULL;
    }
    results->frames += 1ULL;
    results->points += now->count;
    results->first += (frame == 0u) ? now->count : 0ULL;
    results->last += (next == EMBED_NULL) ? now->count : 0ULL;
    if (faces_write(faces, walk->words, words * EMBED_SIZEOF(unsigned int)) == 0)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  faces: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": frame ");
            mmgr_line_decimal(&engine_note.line, frame, 1u);
            mmgr_line_put(&engine_note.line, " could not be written");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    return 1;
}

static int faces_frames(const char *sample, PlatformFile *points, PlatformFile *drift, PlatformFile *hessian,
                        PlatformFile *links, unsigned long long crc, PlatformFile *faces, FacesWalk *walk,
                        FacesResults *results)
{
    unsigned int head[FACES_SCAN_HEADER_WORDS];
    unsigned int drift_head[FACES_DRIFT_HEADER_WORDS];
    unsigned int hessian_head[FACES_SCAN_HEADER_WORDS];
    unsigned int links_head[SORT_HEADER_WORDS];
    int ok = faces_read(points, head, EMBED_SIZEOF(head)) &&
             faces_skip(points, (1ULL + SCAN_READINGS) * EMBED_SIZEOF(unsigned long long)) &&
             faces_read(drift, drift_head, EMBED_SIZEOF(drift_head)) &&
             faces_read(hessian, hessian_head, EMBED_SIZEOF(hessian_head)) &&
             faces_read(links, links_head, EMBED_SIZEOF(links_head));
    if (ok == 0)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  faces: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": its .points, .drift, .shape or .links head did not read");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    const int agree = (EMBED_CALL(memor.cmp, MemoriaCfg, .src = head, .other = drift_head,
                                  .bytes = 4u * EMBED_SIZEOF(unsigned int)) == 0) &&
                      (EMBED_CALL(memor.cmp, MemoriaCfg, .src = head, .other = hessian_head,
                                  .bytes = 4u * EMBED_SIZEOF(unsigned int)) == 0) &&
                      (EMBED_CALL(memor.cmp, MemoriaCfg, .src = head, .other = links_head,
                                  .bytes = 4u * EMBED_SIZEOF(unsigned int)) == 0);
    // the residual's limbs are below 2^30 for any orders of 32 bits. One more does not wrap
    const int limbed = (hessian_head[4] == head[4]) && (hessian_head[5] == (head[4] + 1u));
    const unsigned long long plane = (unsigned long long)head[2] * head[3];
    const int sized = (head[1] != 0u) && (plane != 0ULL) && (plane <= (0x7FFFFFFFULL / head[1]));
    if (agree == 0)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  faces: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": its .points reads ");
            mmgr_line_decimal(&engine_note.line, head[0], 1u);
            mmgr_line_put(&engine_note.line, " frames of ");
            mmgr_line_decimal(&engine_note.line, head[1], 1u);
            mmgr_line_put(&engine_note.line, " x ");
            mmgr_line_decimal(&engine_note.line, head[2], 1u);
            mmgr_line_put(&engine_note.line, " x ");
            mmgr_line_decimal(&engine_note.line, head[3], 1u);
            mmgr_line_put(&engine_note.line, ", its .drift ");
            mmgr_line_decimal(&engine_note.line, drift_head[0], 1u);
            mmgr_line_put(&engine_note.line, " of ");
            mmgr_line_decimal(&engine_note.line, drift_head[1], 1u);
            mmgr_line_put(&engine_note.line, " x ");
            mmgr_line_decimal(&engine_note.line, drift_head[2], 1u);
            mmgr_line_put(&engine_note.line, " x ");
            mmgr_line_decimal(&engine_note.line, drift_head[3], 1u);
            mmgr_line_put(&engine_note.line, ", its .shape ");
            mmgr_line_decimal(&engine_note.line, hessian_head[0], 1u);
            mmgr_line_put(&engine_note.line, " of ");
            mmgr_line_decimal(&engine_note.line, hessian_head[1], 1u);
            mmgr_line_put(&engine_note.line, " x ");
            mmgr_line_decimal(&engine_note.line, hessian_head[2], 1u);
            mmgr_line_put(&engine_note.line, " x ");
            mmgr_line_decimal(&engine_note.line, hessian_head[3], 1u);
            mmgr_line_put(&engine_note.line, ", its .links ");
            mmgr_line_decimal(&engine_note.line, links_head[0], 1u);
            mmgr_line_put(&engine_note.line, " of ");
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
    if (limbed == 0)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  faces: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": its .shape reads ");
            mmgr_line_decimal(&engine_note.line, hessian_head[4], 1u);
            mmgr_line_put(&engine_note.line, " and ");
            mmgr_line_decimal(&engine_note.line, hessian_head[5], 1u);
            mmgr_line_put(&engine_note.line, " limbs, its .points ");
            mmgr_line_decimal(&engine_note.line, head[4], 1u);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    if (sized == 0)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  faces: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": its view ");
            mmgr_line_decimal(&engine_note.line, head[1], 1u);
            mmgr_line_put(&engine_note.line, " x ");
            mmgr_line_decimal(&engine_note.line, head[2], 1u);
            mmgr_line_put(&engine_note.line, " x ");
            mmgr_line_decimal(&engine_note.line, head[3], 1u);
            mmgr_line_put(&engine_note.line, " passes 2^31 - 1 voxels");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    const unsigned int header[FACES_HEADER_WORDS] = {
        head[0], head[1], head[2], head[3], (unsigned int)(crc & 0xFFFFFFFFULL), (unsigned int)(crc >> 32u)};
    if (faces_write(faces, header, EMBED_SIZEOF(header)) == 0)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  faces: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": its .faces header could not be written");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    FacesFrame *now = &walk->frames[0];
    FacesFrame *next = &walk->frames[1];
    ok = (head[0] == 0u) || faces_frame_read(sample, points, drift, hessian, head, hessian_head[5], 0u, now);
    for (unsigned int frame = 0u; ok && (frame < head[0]); frame += 1u)
    {
        const int later = (frame + 1u) < head[0];
        ok = (later == 0) ||
             (faces_frame_read(sample, points, drift, hessian, head, hessian_head[5], frame + 1u, next) &&
              faces_pair_read(sample, links, head, frame, now, next, walk->chunk));
        ok = ok && faces_frame_write(sample, faces, head, frame, now, later ? next : EMBED_NULL, walk, results);
        FacesFrame *const passed = now;
        now = next;
        next = passed;
    }
    const int ended = ok && faces_at_end(points) && faces_at_end(drift) && faces_at_end(hessian) && faces_at_end(links);
    if (ok && (ended == 0))
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  faces: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": its .points, .drift, .shape or .links does not end at its last frame");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    return ended;
}

static int faces_sample(const FacesRequest *request, const char *sample, FacesWalk *walk, FacesResults *results)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = results, .bytes = EMBED_SIZEOF(*results), .val = 0);
    char points_path[ENGINE_PATH_CAPACITY];
    char drift_path[ENGINE_PATH_CAPACITY];
    char hessian_path[ENGINE_PATH_CAPACITY];
    char links_path[ENGINE_PATH_CAPACITY];
    char faces_path[ENGINE_PATH_CAPACITY];
    PlatformFile *const points =
        engine_sample_path(points_path, EMBED_SIZEOF(points_path), request->set, sample, ".points")
            ? platform_file_open(points_path, "rb")
            : EMBED_NULL;
    PlatformFile *const drift = engine_sample_path(drift_path, EMBED_SIZEOF(drift_path), request->set, sample, ".drift")
                                    ? platform_file_open(drift_path, "rb")
                                    : EMBED_NULL;
    PlatformFile *const hessian =
        engine_sample_path(hessian_path, EMBED_SIZEOF(hessian_path), request->set, sample, ".shape")
            ? platform_file_open(hessian_path, "rb")
            : EMBED_NULL;
    const int linked = engine_sample_path(links_path, EMBED_SIZEOF(links_path), request->set, sample, ".links");
    PlatformFile *const links = linked ? platform_file_open(links_path, "rb") : EMBED_NULL;
    const int named = engine_sample_path(faces_path, EMBED_SIZEOF(faces_path), request->set, sample, ".faces");
    const int opened =
        (points != EMBED_NULL) && (drift != EMBED_NULL) && (hessian != EMBED_NULL) && (links != EMBED_NULL) && named;
    unsigned long long crc = 0ULL;
    const int summed = opened && faces_file_crc(links_path, walk->chunk, &crc);
    PlatformFile *const faces = summed ? platform_file_open(faces_path, "wb") : EMBED_NULL;
    if (opened == 0)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  faces: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": its .points, .drift, .shape or .links in ");
        mmgr_line_put(&engine_note.line, request->set);
        mmgr_line_put(&engine_note.line, " did not open");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    else if (summed == 0)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  faces: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": its .links did not read whole for its CRC-64");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    else if (faces == EMBED_NULL)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  faces: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": its .faces could not be made");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    const int ok =
        (faces != EMBED_NULL) && faces_frames(sample, points, drift, hessian, links, crc, faces, walk, results);
    const int closed = (faces != EMBED_NULL) && (platform_file_close(faces) == 0);
    PlatformFile *const opens[4] = {points, drift, hessian, links};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if (opens[at] != EMBED_NULL)
        {
            platform_file_close(opens[at]);
        }
    }
    // a sample that errors leaves no .faces, not even one an earlier run wrote
    if (named && ((ok == 0) || (closed == 0)))
    {
        (void)platform_file_removed(faces_path);
    }
    return ok && closed;
}

extern "C" long faces_find_set(const FacesRequest *request)
{
    if ((request == EMBED_NULL) || (request->set == EMBED_NULL) || (request->samples == EMBED_NULL) ||
        (request->count == 0u) || (request->report == EMBED_NULL))
    {
        return FACES_ERROR;
    }
    PlatformFile *const report = request->report;
    FacesWalk walk;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &walk, .bytes = EMBED_SIZEOF(walk), .val = 0);
    walk.chunk = (unsigned int *)platform_cell_taken((embed_word)FACES_CHUNK * EMBED_SIZEOF(unsigned int),
                                                     platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (walk.chunk == EMBED_NULL)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  faces: the memory for reading could not be reserved");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return FACES_ERROR;
    }
    // The count pass finds the most points of any frame of any sample. The frames and the words then take one cell each
    unsigned int most = 0u;
    for (unsigned int at = 0u; at < request->count; at += 1u)
    {
        unsigned int sample_most = 0u;
        if (faces_sample_counted(request, request->samples[at], &sample_most))
        {
            most = (sample_most > most) ? sample_most : most;
        }
    }
    const embed_word word_capacity = 1u + (FACES_POINT_WORDS * (embed_word)most);
    walk.words = (unsigned int *)platform_cell_taken((word_capacity + 1u) * EMBED_SIZEOF(unsigned int),
                                                     platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    walk.word_capacity = (walk.words != EMBED_NULL) ? word_capacity : 0u;
    if ((walk.words == EMBED_NULL) || (faces_frame_taken(&walk.frames[0], most) == 0) ||
        (faces_frame_taken(&walk.frames[1], most) == 0))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  faces: the memory for the largest frame could not be reserved");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        faces_frame_free(&walk.frames[1]);
        faces_frame_free(&walk.frames[0]);
        platform_cell_released(walk.words, platform_place_g_program_owner);
        platform_cell_released(walk.chunk, platform_place_g_program_owner);
        return FACES_ERROR;
    }
    {
        mmgr_line_put(platform_file_line(report), "  ");
        mmgr_line_put_columns(platform_file_line(report), "sample", 24u);
        mmgr_line_put(platform_file_line(report), " ");
        mmgr_line_put_right(platform_file_line(report), "frames", 6u);
        mmgr_line_put(platform_file_line(report), " ");
        mmgr_line_put_right(platform_file_line(report), "points", 10u);
        mmgr_line_put(platform_file_line(report), " ");
        mmgr_line_put(platform_file_line(report),
                      "starts (entering the view), ends (leaving it); first frame, last frame; carried back");
        mmgr_line_put(platform_file_line(report), "\n");
    }
    FacesResults totals;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &totals, .bytes = EMBED_SIZEOF(totals), .val = 0);
    unsigned int failed = 0u;
    for (unsigned int at = 0u; at < request->count; at += 1u)
    {
        FacesResults results;
        const char *const sample = request->samples[at];
        if (faces_sample(request, sample, &walk, &results) == 0)
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  faces: ");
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
            mmgr_line_decimal_columns(platform_file_line(report), results.frames, 6u);
            mmgr_line_put(platform_file_line(report), " ");
            mmgr_line_decimal_columns(platform_file_line(report), results.points, 10u);
            mmgr_line_put(platform_file_line(report), " ");
            mmgr_line_decimal(platform_file_line(report), results.starts, 1u);
            mmgr_line_put(platform_file_line(report), " (");
            mmgr_line_decimal(platform_file_line(report), results.entering, 1u);
            mmgr_line_put(platform_file_line(report), "), ");
            mmgr_line_decimal(platform_file_line(report), results.ends, 1u);
            mmgr_line_put(platform_file_line(report), " (");
            mmgr_line_decimal(platform_file_line(report), results.leaving, 1u);
            mmgr_line_put(platform_file_line(report), "); ");
            mmgr_line_decimal(platform_file_line(report), results.first, 1u);
            mmgr_line_put(platform_file_line(report), ", ");
            mmgr_line_decimal(platform_file_line(report), results.last, 1u);
            mmgr_line_put(platform_file_line(report), "; ");
            mmgr_line_decimal(platform_file_line(report), results.carried, 1u);
            mmgr_line_put(platform_file_line(report), "\n");
        }
        totals.frames += results.frames;
        totals.points += results.points;
        totals.starts += results.starts;
        totals.entering += results.entering;
        totals.ends += results.ends;
        totals.leaving += results.leaving;
        totals.first += results.first;
        totals.last += results.last;
        totals.carried += results.carried;
    }
    {
        mmgr_line_put(platform_file_line(report), "  faces on ");
        mmgr_line_decimal(platform_file_line(report), request->count - failed, 1u);
        mmgr_line_put(platform_file_line(report), " of ");
        mmgr_line_decimal(platform_file_line(report), request->count, 1u);
        mmgr_line_put(platform_file_line(report), " samples: ");
        mmgr_line_decimal(platform_file_line(report), totals.frames, 1u);
        mmgr_line_put(platform_file_line(report), " frames, ");
        mmgr_line_decimal(platform_file_line(report), totals.points, 1u);
        mmgr_line_put(platform_file_line(report), " points; ");
        mmgr_line_decimal(platform_file_line(report), totals.starts, 1u);
        mmgr_line_put(platform_file_line(report), " starts, ");
        mmgr_line_decimal(platform_file_line(report), totals.entering, 1u);
        mmgr_line_put(platform_file_line(report), " of them entering the view; ");
        mmgr_line_decimal(platform_file_line(report), totals.ends, 1u);
        mmgr_line_put(platform_file_line(report), " ends, ");
        mmgr_line_decimal(platform_file_line(report), totals.leaving, 1u);
        mmgr_line_put(platform_file_line(report), " of them leaving it; ");
        mmgr_line_decimal(platform_file_line(report), totals.first, 1u);
        mmgr_line_put(platform_file_line(report), " points in the first frames, ");
        mmgr_line_decimal(platform_file_line(report), totals.last, 1u);
        mmgr_line_put(platform_file_line(report), " in the last; ");
        mmgr_line_decimal(platform_file_line(report), totals.carried, 1u);
        mmgr_line_put(platform_file_line(report), " back-predictions carried by a link's motion\n");
    }
    faces_frame_free(&walk.frames[1]);
    faces_frame_free(&walk.frames[0]);
    platform_cell_released(walk.words, platform_place_g_program_owner);
    platform_cell_released(walk.chunk, platform_place_g_program_owner);
    return (failed == 0u) ? 0L : FACES_ERROR;
}
