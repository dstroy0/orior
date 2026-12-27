/* Greedy packing on a surface, on the device. The count can be taken where sampling on a host
 * cannot reach.
 *
 * Prints one line: shape dims gap typical accepted candidates
 *
 * WHAT IS ON THE DEVICE AND WHAT IS NOT
 *
 * Greedy packing is sequential by definition: whether a point is accepted depends on every point accepted
 * before it. What parallelizes is the expensive half, which is testing one candidate whether it
 * clears every point already accepted. So the device answers that for a batch at a time and the host
 * walks the batch in order, settling the few candidates that clear the accepted set against each other.
 *
 * The answer is the same answer a purely sequential pass would give, and that is checked instead of
 * asserted: the driver runs this and the host version over the same shapes at low dimensions
 * where both can reach, and the counts have to agree.
 *
 * WHY THE GAP IS NOT PASSED IN
 *
 * A gap that means one thing on a sphere means another on a cube of nominally similar size, and a
 * fixed gap stops meaning anything at all as the dimension climbs. So the caller requests for a
 * fraction, the device measures the middle distance between two points on this surface, and the gap
 * is that fraction of it. The fraction is comparable across shapes and dimensions where an absolute
 * length is not.
 */

#include "../../includes/base/arith/arith.h"
#include "../../includes/base/error_frame/error_note.h"
#include "../../includes/platform/platform.h"
#include "../../includes/platform/platform_device.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"

// the order of two gaps: below 0, 0 or above 0
static int pack_gap_order(const void *left, const void *right)
{
    const float one = *(const float *)left;
    const float other = *(const float *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// a cell of the temporary tier of `count` elements of `size` bytes, EMBED_NULL where the pool cannot meet it
static void *pack_cell(unsigned long long count, unsigned long long size)
{
    return platform_cell_taken(count * size, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
}

#define SPHERE 0
#define CUBE 1
#define ORTHOPLEX 2

#define MAX_DIMS 64

EMBED_HOST_DEVICE inline embed_u64 stir(embed_u64 value)
{
    value += 0x9E3779B97F4A7C15ULL;
    value = (value ^ (value >> 30)) * 0xBF58476D1CE4E5B9ULL;
    value = (value ^ (value >> 27)) * 0x94D049BB133111EBULL;
    return value ^ (value >> 31);
}

EMBED_HOST_DEVICE inline float next_unit(embed_u64 *state)
{
    *state = stir(*state);
    return (float)((*state >> 11) & 0x1FFFFFFFFFFFFFULL) * (1.0f / 9007199254740992.0f);
}

// The math of the points in single precision: that of the device in the device pass, and arith on the host
EMBED_HOST_DEVICE static inline float pack_root(float value)
{
#if defined(__CUDA_ARCH__)
    return sqrtf(value);
#else
    return arith_root_f32(value);
#endif
}

EMBED_HOST_DEVICE static inline float pack_log(float value)
{
#if defined(__CUDA_ARCH__)
    return logf(value);
#else
    // Explicit casts take the value to double for the log of arith and the log back, which a float holds to its
    // precision
    return (float)arith_log((double)value);
#endif
}

EMBED_HOST_DEVICE static inline float pack_cosine(float angle)
{
#if defined(__CUDA_ARCH__)
    return cosf(angle);
#else
    return arith_cos_f32(angle);
#endif
}

EMBED_HOST_DEVICE inline float next_normal(embed_u64 *state)
{
    /* Box-Muller. The log is guarded because a uniform of exactly zero is representable and its
     * logarithm is not, and one infinity in a coordinate poisons every distance it appears in. */
    float first = next_unit(state);
    if (first < 1e-7f)
    {
        first = 1e-7f;
    }
    float second = next_unit(state);
    return pack_root(-2.0f * pack_log(first)) * pack_cosine(6.2831853071795864f * second);
}

/** @brief One point on the named surface, written into `out`. */
EMBED_HOST_DEVICE inline void place(float *out, int dims, int shape, embed_u64 *state)
{
    int at;
    if (shape == SPHERE)
    {
        float total = 0.0f;
        for (at = 0; at < dims; at++)
        {
            out[at] = next_normal(state);
            total += out[at] * out[at];
        }
        float length = pack_root(total);
        if (length < 1e-20f)
        {
            length = 1.0f;
        }
        for (at = 0; at < dims; at++)
        {
            out[at] /= length;
        }
        return;
    }

    if (shape == CUBE)
    {
        /* A facet first and then a place on it. Drawing inside the solid and pushing outward
         * instead crowds the corners. A cube then looks as though it contains more than it
         * does, and the error grows with the dimension. */
        int facet = (int)(next_unit(state) * dims);
        if (facet >= dims)
        {
            facet = dims - 1;
        }
        for (at = 0; at < dims; at++)
        {
            out[at] = 2.0f * next_unit(state) - 1.0f;
        }
        out[facet] = (next_unit(state) < 0.5f) ? 1.0f : -1.0f;
        return;
    }

    /* The cross-polytope: the surface where the coordinates sum to one in absolute value. Drawn by
     * taking exponentials and normalizing their sum, which lands uniformly over each facet, then
     * giving every coordinate its own sign. */
    float total = 0.0f;
    for (at = 0; at < dims; at++)
    {
        float unit = next_unit(state);
        if (unit < 1e-7f)
        {
            unit = 1e-7f;
        }
        out[at] = -pack_log(unit);
        total += out[at];
    }
    if (total < 1e-20f)
    {
        total = 1.0f;
    }
    for (at = 0; at < dims; at++)
    {
        out[at] /= total;
        if (next_unit(state) < 0.5f)
        {
            out[at] = -out[at];
        }
    }
}

PLATFORM_DEVICE_KERNEL(make_points, float *points, int count, int dims, int shape, embed_u64 seed)
#if defined(__CUDACC__)
{
    int index = blockIdx.x * blockDim.x + threadIdx.x;
    if (index >= count)
    {
        return;
    }
    embed_u64 state = stir(seed ^ ((embed_u64)index * 0x2545F4914F6CDD1DULL));
    place(points + (embed_word)index * dims, dims, shape, &state);
}
#endif

/**
 * @brief Marks which candidates in this batch sit clear of every point already accepted.
 *
 * One thread per candidate, walking the accepted set. The accepted set is read by every thread in the
 * block in the same order. It streams out of cache instead of being fetched per thread.
 */
PLATFORM_DEVICE_KERNEL(clear_of_placed, const float *placed, int placed_count, const float *batch, int batch_count,
                       int dims, float limit, int *ok)
#if defined(__CUDACC__)
{
    int index = blockIdx.x * blockDim.x + threadIdx.x;
    if (index >= batch_count)
    {
        return;
    }
    const float *mine = batch + (embed_word)index * dims;
    int clear = 1;
    for (int other = 0; other < placed_count && clear; other++)
    {
        const float *theirs = placed + (embed_word)other * dims;
        float total = 0.0f;
        for (int at = 0; at < dims; at++)
        {
            float gap = mine[at] - theirs[at];
            total += gap * gap;
            if (total >= limit)
            {
                break;
            }
        }
        if (total < limit)
        {
            clear = 0;
        }
    }
    ok[index] = clear;
}
#endif

/**
 * @brief The same test with the running total stored in double.
 *
 * The points are the same points and only the accumulator changes. Nineteen squared differences
 * summed in single precision carry about a part in ten million of error, and the decision being
 * made is whether that total sits under a threshold. A candidate landing within that of the
 * threshold could be decided either way. Whether any candidate ever does is a question about this
 * arrangement and not about floating point in general. It is cheaper to answer than to argue:
 * run both and see whether the count moves.
 */
PLATFORM_DEVICE_KERNEL(clear_of_placed_wide, const float *placed, int placed_count, const float *batch, int batch_count,
                       int dims, double limit, int *ok)
#if defined(__CUDACC__)
{
    int index = blockIdx.x * blockDim.x + threadIdx.x;
    if (index >= batch_count)
    {
        return;
    }
    const float *mine = batch + (embed_word)index * dims;
    int clear = 1;
    for (int other = 0; other < placed_count && clear; other++)
    {
        const float *theirs = placed + (embed_word)other * dims;
        double total = 0.0;
        for (int at = 0; at < dims; at++)
        {
            double gap = (double)mine[at] - (double)theirs[at];
            total += gap * gap;
            if (total >= limit)
            {
                break;
            }
        }
        if (total < limit)
        {
            clear = 0;
        }
    }
    ok[index] = clear;
}
#endif

static float apart(const float *one, const float *two, int dims)
{
    float total = 0.0f;
    for (int at = 0; at < dims; at++)
    {
        float gap = one[at] - two[at];
        total += gap * gap;
    }
    return total;
}

int program_main(int argc, char **argv)
{
    int shape = SPHERE;
    int dims = 3;
    float fraction = 0.40f;
    int candidates = 400000;
    embed_u64 seed = 7;
    int wide_math = 0;

    for (int at = 1; at + 1 < argc; at += 2)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "--shape", .ci = EMBED_FALSE))
        {
            if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at + 1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = "sphere", .ci = EMBED_FALSE))
            {
                shape = SPHERE;
            }
            else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at + 1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                .other = "cube", .ci = EMBED_FALSE))
            {
                shape = CUBE;
            }
            else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at + 1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                .other = "orthoplex", .ci = EMBED_FALSE))
            {
                shape = ORTHOPLEX;
            }
            else
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, "shape takes sphere, cube or orthoplex");
                    mmgr_line_ch(&engine_note.line, '\n');
                    engine_note_written(&engine_note);
                }
                return 2;
            }
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--dims", .ci = EMBED_FALSE))
        {
            dims = (int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = argv[at + 1], .end = EMBED_NULL);
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--fraction", .ci = EMBED_FALSE))
        {
            fraction = EMBED_CALL(cellul.to_float, TransfiguroCfg, .src = argv[at + 1], .end = EMBED_NULL);
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--candidates", .ci = EMBED_FALSE))
        {
            candidates = (int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = argv[at + 1], .end = EMBED_NULL);
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--seed", .ci = EMBED_FALSE))
        {
            seed = (unsigned long long)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = argv[at + 1],
                                                  .end = EMBED_NULL, .base = 10);
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--wide", .ci = EMBED_FALSE))
        {
            wide_math = (int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = argv[at + 1], .end = EMBED_NULL);
        }
    }

    if (dims < 2 || dims > MAX_DIMS)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "dims sits between 2 and ");
            mmgr_line_decimal_signed(&engine_note.line, MAX_DIMS);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }

    /* Candidates are drawn a batch at a time and thrown away again, never stored all at once. A pool
     * big enough to saturate a surface in nineteen dimensions is large and almost all of it is
     * errored. Storing it costs memory to store points that were only ever going to be rejected.
     * Drawing fresh ones against a accepted set that is already growing does the same work, maintains the
     * footprint at one batch, and lets the run stop when it stops finding anything and not when
     * a number chosen in advance runs out. */
    int block = 256;
    int batch = 4096;
    float *scratch = EMBED_NULL;
    int *flags = EMBED_NULL;
    float *placed = EMBED_NULL;

    if (!platform_device_room_taken((embed_word)batch * dims * EMBED_SIZEOF(float), platform_place_g_program_owner, 1,
                                    (void **)&scratch))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "the device errored on a batch at ");
            mmgr_line_decimal_signed(&engine_note.line, dims);
            mmgr_line_put(&engine_note.line, " dimensions");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }
    (void)platform_device_room_taken((embed_word)batch * EMBED_SIZEOF(int), platform_place_g_program_owner, 1,
                                     (void **)&flags);

    /* One batch first, to measure what the middle distance between two points on this surface is.
     * The gap is a fraction of that, measured on the same type of points that are about to be
     * packed and not on a fresh draw with its own character. */
    PLATFORM_DEVICE_LAUNCH(make_points, (batch + block - 1) / block, block, 0u, scratch, batch, dims, shape, seed);
    if (!platform_device_waited())
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "placing the candidates failed");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }
    // the batch's points and the gaps of 2000 pairs of them, cells of the temporary tier that this measure gives back
    float *const some = (float *)pack_cell((unsigned long long)batch * dims, EMBED_SIZEOF(float));
    float *const gaps = (float *)pack_cell(2000ULL, EMBED_SIZEOF(float));
    float *const gaps_room = (float *)pack_cell(2000ULL, EMBED_SIZEOF(float));
    if ((some == EMBED_NULL) || (gaps == EMBED_NULL) || (gaps_room == EMBED_NULL))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "the pool could not meet the cells of the measure");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }
    (void)platform_device_crossed_out(some, scratch, (embed_word)batch * dims * EMBED_SIZEOF(float));
    unsigned int gap_count = 0u;
    for (int pair = 0; pair < 2000; pair++)
    {
        int one = (pair * 7919) % batch;
        int two = (pair * 104729 + 13) % batch;
        if (one == two)
        {
            continue;
        }
        gaps[gap_count] = pack_root(apart(&some[(embed_word)one * dims], &some[(embed_word)two * dims], dims));
        gap_count += 1u;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = gaps, .bytes = EMBED_SIZEOF(float), .scratch = gaps_room,
                     .count = gap_count, .order = pack_gap_order);
    float typical = (gap_count == 0u) ? 1.0f : gaps[gap_count / 2u];
    platform_cell_released(gaps_room, platform_place_g_program_owner);
    platform_cell_released(gaps, platform_place_g_program_owner);
    platform_cell_released(some, platform_place_g_program_owner);
    float gap = fraction * typical;
    float limit = gap * gap;

    int capacity = 300000;
    if (!platform_device_room_taken((embed_word)capacity * dims * EMBED_SIZEOF(float), platform_place_g_program_owner,
                                    1, (void **)&placed))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "the device errored memory for the accepted set");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }

    // a batch's points, which of them clear the set, and the accepted set itself on the host, cells of the temporary
    // tier at their counts that the run gives back as it ends
    float *const here = (float *)pack_cell((unsigned long long)batch * dims, EMBED_SIZEOF(float));
    int *const clear = (int *)pack_cell((unsigned long long)batch, EMBED_SIZEOF(int));
    float *const mine = (float *)pack_cell((unsigned long long)capacity * dims, EMBED_SIZEOF(float));
    if ((here == EMBED_NULL) || (clear == EMBED_NULL) || (mine == EMBED_NULL))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "the pool could not meet the cells of the accepted set");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }
    int count = 0;
    int tried = 0;
    int quiet = 0;
    int capped = 0;
    int rounds = (candidates + batch - 1) / batch;

    for (int round = 0; round < rounds; round++)
    {
        int wide = batch;
        PLATFORM_DEVICE_LAUNCH(make_points, (wide + block - 1) / block, block, 0u, scratch, wide, dims, shape,
                               stir(seed + 0x9E3779B9ULL * (embed_u64)(round + 1)));

        if (wide_math)
        {
            PLATFORM_DEVICE_LAUNCH(clear_of_placed_wide, (wide + block - 1) / block, block, 0u, placed, count, scratch,
                                   wide, dims, (double)limit, flags);
        }
        else
        {
            PLATFORM_DEVICE_LAUNCH(clear_of_placed, (wide + block - 1) / block, block, 0u, placed, count, scratch, wide,
                                   dims, limit, flags);
        }
        (void)platform_device_crossed_out(clear, flags, (embed_word)wide * EMBED_SIZEOF(int));
        (void)platform_device_crossed_out(here, scratch, (embed_word)wide * dims * EMBED_SIZEOF(float));
        tried += wide;

        /* The device reported which candidates clear everything accepted before this batch began. What it
         * cannot report is which of them clear each other, because that depends on decisions being
         * made now. So they are settled here, in the order they arrived. That order gives
         * the same answer a sequential pass would reach. */
        int added = 0;
        int was = count;
        for (int index = 0; index < wide; index++)
        {
            if (!clear[index])
            {
                continue;
            }
            const float *candidate = &here[(embed_word)index * dims];
            bool accepted = true;
            for (int other = 0; other < added && accepted; other++)
            {
                const float *earlier = &mine[(embed_word)(was + other) * dims];
                if (apart(candidate, earlier, dims) < limit)
                {
                    accepted = false;
                }
            }
            if (!accepted)
            {
                continue;
            }
            if (count >= capacity)
            {
                capped = 1;
                break;
            }
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &mine[(embed_word)count * dims], .src = candidate,
                       .bytes = (embed_word)dims * EMBED_SIZEOF(float));
            count++;
            added++;
        }

        if (added > 0)
        {
            (void)platform_device_crossed_into(placed + (embed_word)was * dims, &mine[(embed_word)was * dims],
                                               (embed_word)added * dims * EMBED_SIZEOF(float));
        }
        if (count >= capacity)
        {
            capped = 1;
            break;
        }

        /* Saturated when a whole batch of fresh candidates finds nowhere to sit, several batches
         * running. Stopping at the first empty batch would stop early, since a nearly full surface
         * still has room that a few thousand draws can miss by chance. */
        quiet = (added == 0) ? quiet + 1 : 0;
        if (quiet >= 12)
        {
            break;
        }
    }

    /* Three states and never two. Filling the accepted buffer breaks the loop before the quiet
     * counter can reach twelve, and a capped run is not one that ran out of candidates: raising the
     * candidate count cannot help, because the wall is compiled in at `capacity`. */
    const char *name = shape == SPHERE ? "sphere" : (shape == CUBE ? "cube" : "orthoplex");
    const char *state = capped ? "capped" : (quiet >= 12 ? "saturated" : "ranout");
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_signed(output_line, dims);
        mmgr_line_put(output_line, " ");
        mmgr_line_fixed(output_line, (double)(gap), 8u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " ");
        mmgr_line_fixed(output_line, (double)(typical), 8u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_signed(output_line, count);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_signed(output_line, tried);
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, state);
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, wide_math ? "double" : "single");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    platform_cell_released(mine, platform_place_g_program_owner);
    platform_cell_released(clear, platform_place_g_program_owner);
    platform_cell_released(here, platform_place_g_program_owner);
    platform_device_given(scratch, platform_place_g_program_owner);
    platform_device_given(placed, platform_place_g_program_owner);
    platform_device_given(flags, platform_place_g_program_owner);
    return 0;
}
