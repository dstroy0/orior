// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
//
// points_check: S0's and S1's files, read apart from the scan by a reader of their own. From the set's scan.set it
// takes the samples the contrast was counted over and sums their .readings; from that sum it rebuilds the set's
// readings, the contrast's bits (the least b with readings >> b == 0) and the contrast C (the running count). scan.set
// must name the same readings and bits. Then each named sample's .points: its head (frames, depth, height, width,
// limbs, bits), the set's readings and C, which must agree across the samples and equal the rebuilt ones; and each
// frame, whose count must fit the view, whose voxels must rise strictly and lie inside the view, and whose levels must
// each be positive (the top limb's top bit clear, and not every limb 0). A sample's readings must be its frames times
// its view, and its .points must end at its last frame. Reads only; every word is little-endian, as the scan writes it.
//   points_check <set> <sample> [<sample> ...]
//
// The formats, restated here from what the scan writes instead of read from its code: a change to them must be made
// here too.
//   scan.set   "readings R", "bits B", "samples S", then the S names, a line each
//   .readings  65536 64-bit counts, one a reading's value, then the footing: found, lo, hi, lo's steps, hi's steps
//   .points    six 32-bit words (frames, depth, height, width, limbs, bits), the readings (64 bits), C (65536 64-bit
//              words), then a frame after another: its count, each point's voxel, each point's levels (limbs words,
//              the lowest first)
#include "../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"

#define POINTS_CHECK_READINGS 65536u

#define POINTS_CHECK_FOOTING_WORDS 5u

#define POINTS_CHECK_HEAD_WORDS 6u

#define POINTS_CHECK_PATH 4096u

#define POINTS_CHECK_TOP_BIT 0x80000000u

// the faults, each counted and named in the last line
enum
{
    POINTS_CHECK_SET_UNREAD = 0,
    POINTS_CHECK_READINGS_UNREAD,
    POINTS_CHECK_SUM_PAST_64,
    POINTS_CHECK_SET_NOT_REBUILT,
    POINTS_CHECK_NOT_LISTED,
    POINTS_CHECK_POINTS_UNREAD,
    POINTS_CHECK_HEAD_DIFFERS,
    POINTS_CHECK_HEAD_NOT_REBUILT,
    POINTS_CHECK_EMPTY_VIEW,
    POINTS_CHECK_COUNT_PAST_VIEW,
    POINTS_CHECK_FRAME_SHORT,
    POINTS_CHECK_OUT_OF_ORDER,
    POINTS_CHECK_OUTSIDE,
    POINTS_CHECK_NOT_POSITIVE,
    POINTS_CHECK_PAST_LAST_FRAME,
    POINTS_CHECK_READINGS_NOT_VIEW,
    POINTS_CHECK_FAULTS
};

static const char *const POINTS_CHECK_FAULT_NAMES[POINTS_CHECK_FAULTS] = {
    "scan.set does not read",
    "a .readings does not read whole",
    "a sum passes 64 bits",
    "scan.set is not the rebuilt readings and bits",
    "a sample not in scan.set",
    "a .points does not open or its head does not read",
    "a head differs from the first sample's",
    "a head is not the rebuilt readings, bits and C",
    "a view or frame count of 0",
    "a frame's count past its view",
    "a frame stops short",
    "voxels out of order",
    "voxels outside the view",
    "levels not positive",
    "a .points goes on past its last frame",
    "a sample's readings are not its frames times its view"};

// a file read whole into one cell, taken at its size and one byte more, then read on from `at`
typedef struct
{
    unsigned char *bytes;
    unsigned long long size;
    unsigned long long at;
} PointsCheckFile;

// scan.set: its text read whole, and each name a line of that text in place
typedef struct
{
    PointsCheckFile text;
    const char **names;
    unsigned int count;
    unsigned long long readings;
    unsigned int bits;
    unsigned long long *totals;
    unsigned long long *counts;
    unsigned long long *contrast;
    unsigned long long rebuilt_readings;
    unsigned int rebuilt_bits;
} PointsCheckSet;

typedef struct
{
    int recorded;
    unsigned int head[POINTS_CHECK_HEAD_WORDS];
    unsigned long long readings;
    unsigned long long *contrast;
} PointsCheckFirst;

static int points_check_path(char *path, embed_word capacity, const char *set, const char *sample, const char *suffix)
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
    return (written > 0) && ((embed_word)written < capacity);
}

static void points_check_unloaded(PointsCheckFile *file)
{
    platform_cell_released(file->bytes, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = file, .bytes = EMBED_SIZEOF(*file), .val = 0);
}

// The file at `path`, read whole into one cell on `tier`, taken at its size and one byte more. The byte past the end
// is 0. 0 where the file does not open or does not read whole
static int points_check_loaded(const char *path, int tier, PointsCheckFile *file)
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
        points_check_unloaded(file);
        return 0;
    }
    file->bytes[size] = 0u;
    file->size = size;
    return 1;
}

// the sample's file of `suffix`, read whole on the temporary tier; 0 where it does not open or does not read whole
static int points_check_sample_loaded(const char *root, const char *sample, const char *suffix, PointsCheckFile *file)
{
    char path[POINTS_CHECK_PATH];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = file, .bytes = EMBED_SIZEOF(*file), .val = 0);
    return points_check_path(path, EMBED_SIZEOF(path), root, sample, suffix) &&
           points_check_loaded(path, PLATFORM_TIER_TEMPORARY, file);
}

// the next `bytes` of the file into `words`; 0 where the file holds fewer
static int points_check_read(PointsCheckFile *file, void *words, embed_word bytes)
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

// The next `words` 32-bit words of the file, read in place, and the file read on past them. EMBED_NULL where the file
// holds fewer
static const unsigned int *points_check_words(PointsCheckFile *file, unsigned long long words)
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

// the file's place is its end: nothing past what was read
static int points_check_ended(const PointsCheckFile *file)
{
    return file->at == file->size;
}

// The next line of scan.set, its line feed taken off, at `line` in place. 0 where no line ends in a line feed
static int points_check_line(PointsCheckFile *file, const char **line)
{
    char *const start = (char *)&file->bytes[file->at];
    // Explicit cast reads the found place as the bytes of the text
    const char *const feed = (file->at < file->size)
                                 ? (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = start,
                                                            .bytes = (embed_word)(file->size - file->at), .val = '\n')
                                 : EMBED_NULL;
    if (feed == EMBED_NULL)
    {
        return 0;
    }
    // a line feed lies at or past the start of its line
    const embed_word length = (embed_word)(feed - start);
    start[length] = '\0';
    *line = start;
    file->at += length + 1u;
    return 1;
}

static void points_check_set_free(PointsCheckSet *set)
{
    points_check_unloaded(&set->text);
    platform_cell_released(set->names, platform_place_g_program_owner);
    platform_cell_released(set->totals, platform_place_g_program_owner);
    platform_cell_released(set->counts, platform_place_g_program_owner);
    platform_cell_released(set->contrast, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = set, .bytes = EMBED_SIZEOF(*set), .val = 0);
}

// scan.set's readings, bits and names
static int points_check_set_read(const char *root, PointsCheckSet *set)
{
    char path[POINTS_CHECK_PATH];
    VerbaLinea formed_line_2 = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&formed_line_2, root);
    mmgr_line_put(&formed_line_2, "/scan.set");
    (void)mmgr_line_finish(&formed_line_2);
    const int written = (int)formed_line_2.at;
    PointsCheckFile *const file = &set->text;
    const char *line = EMBED_NULL;
    PlatformFields scanned;
    // The set and its text last past this call until points_check_set_free. No call below the caller holds that life:
    // the persistent tier
    int ok = (written > 0) && ((embed_word)written < EMBED_SIZEOF(path)) &&
             points_check_loaded(path, PLATFORM_TIER_PERSISTENT, file) && points_check_line(file, &line) &&
             (platform_fields_text(&scanned, line) && platform_field_text(&scanned, "readings ") &&
              platform_field_u64(&scanned, &set->readings) && platform_fields_ended(&scanned)) &&
             points_check_line(file, &line) &&
             (platform_fields_text(&scanned, line) && platform_field_text(&scanned, "bits ") &&
              platform_field_u32(&scanned, &set->bits) && platform_fields_ended(&scanned)) &&
             points_check_line(file, &line) &&
             (platform_fields_text(&scanned, line) && platform_field_text(&scanned, "samples ") &&
              platform_field_u32(&scanned, &set->count) && platform_fields_ended(&scanned)) &&
             (set->count != 0u);
    set->names = ok ? (const char **)platform_cell_cleared(set->count, EMBED_SIZEOF(char *),
                                                           platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT)
                    : EMBED_NULL;
    set->totals =
        ok ? (unsigned long long *)platform_cell_cleared(set->count, EMBED_SIZEOF(unsigned long long),
                                                         platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT)
           : EMBED_NULL;
    ok = ok && (set->names != EMBED_NULL) && (set->totals != EMBED_NULL);
    for (unsigned int at = 0u; ok && (at < set->count); at += 1u)
    {
        ok = points_check_line(file, &line) && (line[0] != '\0');
        set->names[at] = ok ? line : EMBED_NULL;
    }
    ok = ok && points_check_ended(file);
    if (ok == 0)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, path);
        mmgr_line_put(output_line,
                      " does not read: readings, bits, samples and one name a line, and nothing after them");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return ok;
}

// every sample's .readings summed; the set's readings, bits and C rebuilt from the sum; the footings' ranges printed
static int points_check_rebuild(const char *root, PointsCheckSet *set, unsigned long long *faults)
{
    // The counts and the contrast last past this call until points_check_set_free. No call below the caller holds
    // that life: the persistent tier
    set->counts = (unsigned long long *)platform_cell_cleared(POINTS_CHECK_READINGS, EMBED_SIZEOF(unsigned long long),
                                                              platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    set->contrast =
        (unsigned long long *)platform_cell_cleared(POINTS_CHECK_READINGS, EMBED_SIZEOF(unsigned long long),
                                                    platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    unsigned long long *const one =
        (unsigned long long *)platform_cell_taken(POINTS_CHECK_READINGS * EMBED_SIZEOF(unsigned long long),
                                                  platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((set->counts == EMBED_NULL) || (set->contrast == EMBED_NULL) || (one == EMBED_NULL))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  the counts' memory could not be reserved");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(one, platform_place_g_program_owner);
        return 0;
    }
    unsigned long long found_count = 0ULL;
    unsigned long long least[POINTS_CHECK_FOOTING_WORDS];
    unsigned long long max[POINTS_CHECK_FOOTING_WORDS];
    for (unsigned int word = 0u; word < POINTS_CHECK_FOOTING_WORDS; word += 1u)
    {
        least[word] = ~0ULL;
        max[word] = 0ULL;
    }
    int complete = 1;
    for (unsigned int at = 0u; at < set->count; at += 1u)
    {
        unsigned long long footing[POINTS_CHECK_FOOTING_WORDS];
        PointsCheckFile file;
        const int read = points_check_sample_loaded(root, set->names[at], ".readings", &file) &&
                         points_check_read(&file, one, POINTS_CHECK_READINGS * EMBED_SIZEOF(*one)) &&
                         points_check_read(&file, footing, EMBED_SIZEOF(footing)) && points_check_ended(&file);
        points_check_unloaded(&file);
        if (read == 0)
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  ");
                mmgr_line_put(output_line, set->names[at]);
                mmgr_line_put(
                    output_line,
                    ": its .readings does not read whole: 65536 counts and a footing of 5 words, nothing after");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            faults[POINTS_CHECK_READINGS_UNREAD] += 1ULL;
            complete = 0;
            continue;
        }
        unsigned long long total = 0ULL;
        for (unsigned int value = 0u; value < POINTS_CHECK_READINGS; value += 1u)
        {
            const int fits = (one[value] <= (~0ULL - total)) && (one[value] <= (~0ULL - set->counts[value]));
            faults[POINTS_CHECK_SUM_PAST_64] += fits ? 0ULL : 1ULL;
            complete = complete && fits;
            total += fits ? one[value] : 0ULL;
            set->counts[value] += fits ? one[value] : 0ULL;
        }
        set->totals[at] = total;
        found_count += (footing[0] == 1ULL) ? 1ULL : 0ULL;
        for (unsigned int word = 1u; (footing[0] == 1ULL) && (word < POINTS_CHECK_FOOTING_WORDS); word += 1u)
        {
            least[word] = (footing[word] < least[word]) ? footing[word] : least[word];
            max[word] = (footing[word] > max[word]) ? footing[word] : max[word];
        }
    }
    platform_cell_released(one, platform_place_g_program_owner);
    unsigned long long running = 0ULL;
    for (unsigned int value = 0u; value < POINTS_CHECK_READINGS; value += 1u)
    {
        const int fits = set->counts[value] <= (~0ULL - running);
        faults[POINTS_CHECK_SUM_PAST_64] += fits ? 0ULL : 1ULL;
        complete = complete && fits;
        running += fits ? set->counts[value] : 0ULL;
        set->contrast[value] = running;
    }
    set->rebuilt_readings = running;
    set->rebuilt_bits = 0u;
    while ((set->rebuilt_bits < 64u) && ((running >> set->rebuilt_bits) != 0ULL))
    {
        set->rebuilt_bits += 1u;
    }
    const int agrees = complete && (set->rebuilt_readings == set->readings) && (set->rebuilt_bits == set->bits);
    faults[POINTS_CHECK_SET_NOT_REBUILT] += agrees ? 0ULL : 1ULL;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  rebuilt from the ");
        mmgr_line_decimal(output_line, set->count, 1u);
        mmgr_line_put(output_line, " samples' .readings: ");
        mmgr_line_decimal(output_line, set->rebuilt_readings, 1u);
        mmgr_line_put(output_line, " readings, so the contrast is ");
        mmgr_line_decimal(output_line, set->rebuilt_bits, 1u);
        mmgr_line_put(output_line, " bits; scan.set reads ");
        mmgr_line_decimal(output_line, set->readings, 1u);
        mmgr_line_put(output_line, " readings and ");
        mmgr_line_decimal(output_line, set->bits, 1u);
        mmgr_line_put(output_line, " bits: ");
        mmgr_line_put(output_line, agrees ? "the same" : "NOT the same");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the footings as stored: found on ");
        mmgr_line_decimal(output_line, found_count, 1u);
        mmgr_line_put(output_line, " of ");
        mmgr_line_decimal(output_line, set->count, 1u);
        mmgr_line_put(output_line, "; lo ");
        mmgr_line_decimal(output_line, least[1], 1u);
        mmgr_line_put(output_line, " to ");
        mmgr_line_decimal(output_line, max[1], 1u);
        mmgr_line_put(output_line, ", hi ");
        mmgr_line_decimal(output_line, least[2], 1u);
        mmgr_line_put(output_line, " to ");
        mmgr_line_decimal(output_line, max[2], 1u);
        mmgr_line_put(output_line, ", lo's steps ");
        mmgr_line_decimal(output_line, least[3], 1u);
        mmgr_line_put(output_line, " to ");
        mmgr_line_decimal(output_line, max[3], 1u);
        mmgr_line_put(output_line, ", hi's steps ");
        mmgr_line_decimal(output_line, least[4], 1u);
        mmgr_line_put(output_line, " to ");
        mmgr_line_decimal(output_line, max[4], 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return complete;
}

// one sample's .points against the set, its faults added to `faults`; 1 when it contains none
static int points_check_sample(const char *root, const char *sample, const PointsCheckSet *set, PointsCheckFirst *first,
                               unsigned long long *faults, unsigned long long *points_seen)
{
    unsigned long long mine[POINTS_CHECK_FAULTS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = mine, .bytes = EMBED_SIZEOF(mine), .val = 0);
    unsigned int listed = set->count;
    for (unsigned int at = 0u; at < set->count; at += 1u)
    {
        listed = ((listed == set->count) &&
                  (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = set->names[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                              .other = sample, .ci = EMBED_FALSE)))
                     ? at
                     : listed;
    }
    mine[POINTS_CHECK_NOT_LISTED] += (listed == set->count) ? 1ULL : 0ULL;
    PointsCheckFile file;
    unsigned int head[POINTS_CHECK_HEAD_WORDS];
    unsigned long long readings = 0ULL;
    const int loaded = points_check_sample_loaded(root, sample, ".points", &file);
    unsigned long long *const contrast =
        (unsigned long long *)platform_cell_taken(POINTS_CHECK_READINGS * EMBED_SIZEOF(unsigned long long),
                                                  platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = loaded && (contrast != EMBED_NULL) && points_check_read(&file, head, EMBED_SIZEOF(head)) &&
             points_check_read(&file, &readings, EMBED_SIZEOF(readings)) &&
             points_check_read(&file, contrast, POINTS_CHECK_READINGS * EMBED_SIZEOF(unsigned long long));
    if (ok == 0)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, sample);
            mmgr_line_put(output_line, ": its .points does not open, or its head does not read");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        faults[POINTS_CHECK_POINTS_UNREAD] += 1ULL;
        faults[POINTS_CHECK_NOT_LISTED] += mine[POINTS_CHECK_NOT_LISTED];
        platform_cell_released(contrast, platform_place_g_program_owner);
        points_check_unloaded(&file);
        return 0;
    }
    unsigned int contrast_differs = POINTS_CHECK_READINGS;
    for (unsigned int value = 0u; value < POINTS_CHECK_READINGS; value += 1u)
    {
        contrast_differs = ((contrast_differs == POINTS_CHECK_READINGS) && (contrast[value] != set->contrast[value]))
                               ? value
                               : contrast_differs;
    }
    const int rebuilt = (head[5] == set->rebuilt_bits) && (readings == set->rebuilt_readings) &&
                        (contrast_differs == POINTS_CHECK_READINGS);
    mine[POINTS_CHECK_HEAD_NOT_REBUILT] += rebuilt ? 0ULL : 1ULL;
    if (first->recorded == 0)
    {
        first->recorded = 1;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = first->head, .src = head, .bytes = EMBED_SIZEOF(head));
        first->readings = readings;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = first->contrast, .src = contrast,
                   .bytes = POINTS_CHECK_READINGS * EMBED_SIZEOF(unsigned long long));
    }
    const int agrees = (head[4] == first->head[4]) && (head[5] == first->head[5]) && (readings == first->readings) &&
                       (EMBED_CALL(memor.cmp, MemoriaCfg, .src = contrast, .other = first->contrast,
                                   .bytes = POINTS_CHECK_READINGS * EMBED_SIZEOF(unsigned long long)) == 0);
    mine[POINTS_CHECK_HEAD_DIFFERS] += agrees ? 0ULL : 1ULL;
    platform_cell_released(contrast, platform_place_g_program_owner);
    const unsigned long long plane = (unsigned long long)head[2] * head[3];
    const unsigned long long view = plane * head[1];
    mine[POINTS_CHECK_EMPTY_VIEW] += ((head[0] == 0u) || (view == 0ULL)) ? 1ULL : 0ULL;
    const unsigned int limbs = head[4];
    unsigned long long points = 0ULL;
    unsigned int least = 0xFFFFFFFFu;
    unsigned int max = 0u;
    unsigned int frame = 0u;
    for (frame = 0u; ok && (frame < head[0]); frame += 1u)
    {
        unsigned int count = 0u;
        ok = points_check_read(&file, &count, EMBED_SIZEOF(count));
        if (ok && ((unsigned long long)count > view))
        {
            mine[POINTS_CHECK_COUNT_PAST_VIEW] += 1ULL;
            ok = 0;
        }
        // a count and a limb count are each below 2^32, and so their product stays below 2^64
        const unsigned long long words = (unsigned long long)count * limbs;
        const unsigned int *const voxels = ok ? points_check_words(&file, count) : EMBED_NULL;
        const unsigned int *const levels = (voxels != EMBED_NULL) ? points_check_words(&file, words) : EMBED_NULL;
        ok = ok && (levels != EMBED_NULL);
        if (ok == 0)
        {
            mine[POINTS_CHECK_FRAME_SHORT] += (mine[POINTS_CHECK_COUNT_PAST_VIEW] == 0ULL) ? 1ULL : 0ULL;
            break;
        }
        for (unsigned int point = 0u; point < count; point += 1u)
        {
            mine[POINTS_CHECK_OUT_OF_ORDER] += ((point != 0u) && (voxels[point] <= voxels[point - 1u])) ? 1ULL : 0ULL;
            mine[POINTS_CHECK_OUTSIDE] += ((unsigned long long)voxels[point] >= view) ? 1ULL : 0ULL;
            const unsigned int *const level = &levels[(embed_word)point * limbs];
            int nonzero = 0;
            for (unsigned int limb = 0u; limb < limbs; limb += 1u)
            {
                nonzero = nonzero || (level[limb] != 0u);
            }
            const int positive = (limbs != 0u) && nonzero && ((level[limbs - 1u] & POINTS_CHECK_TOP_BIT) == 0u);
            mine[POINTS_CHECK_NOT_POSITIVE] += positive ? 0ULL : 1ULL;
        }
        points += count;
        least = (count < least) ? count : least;
        max = (count > max) ? count : max;
    }
    const int ended = ok && points_check_ended(&file);
    mine[POINTS_CHECK_PAST_LAST_FRAME] += (ok && (ended == 0)) ? 1ULL : 0ULL;
    points_check_unloaded(&file);
    // a sample's readings are every voxel of every frame, read once; a sample not in scan.set has no readings to
    // contain
    const unsigned long long total = (listed != set->count) ? set->totals[listed] : 0ULL;
    const int counted =
        (listed != set->count) && (head[0] != 0u) && (view <= (~0ULL / head[0])) && (total == (view * head[0]));
    mine[POINTS_CHECK_READINGS_NOT_VIEW] += ((listed != set->count) && (counted == 0)) ? 1ULL : 0ULL;
    unsigned long long fault_count = 0ULL;
    for (unsigned int fault = 0u; fault < POINTS_CHECK_FAULTS; fault += 1u)
    {
        faults[fault] += mine[fault];
        fault_count += mine[fault];
    }
    *points_seen += points;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, sample, 16u);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_columns(output_line, frame, 4u);
        mmgr_line_put(output_line, " of ");
        mmgr_line_decimal_columns(output_line, head[0], 4u);
        mmgr_line_put(output_line, " frames of ");
        mmgr_line_decimal(output_line, head[1], 1u);
        mmgr_line_put(output_line, " x ");
        mmgr_line_decimal(output_line, head[2], 1u);
        mmgr_line_put(output_line, " x ");
        mmgr_line_decimal(output_line, head[3], 1u);
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal_columns(output_line, points, 9u);
        mmgr_line_put(output_line, " points, ");
        mmgr_line_decimal(output_line, (points != 0ULL) ? least : 0u, 1u);
        mmgr_line_put(output_line, " to ");
        mmgr_line_decimal(output_line, max, 1u);
        mmgr_line_put(output_line, " a frame; limbs ");
        mmgr_line_decimal(output_line, limbs, 1u);
        mmgr_line_put(output_line, ", bits ");
        mmgr_line_decimal(output_line, head[5], 1u);
        mmgr_line_put(output_line, "; not positive ");
        mmgr_line_decimal(output_line, mine[POINTS_CHECK_NOT_POSITIVE], 1u);
        mmgr_line_put(output_line, ", out of order ");
        mmgr_line_decimal(output_line, mine[POINTS_CHECK_OUT_OF_ORDER], 1u);
        mmgr_line_put(output_line, ", outside ");
        mmgr_line_decimal(output_line, mine[POINTS_CHECK_OUTSIDE], 1u);
        mmgr_line_put(output_line, "; C ");
        mmgr_line_put(output_line,
                      (contrast_differs == POINTS_CHECK_READINGS) ? "is the rebuilt" : "differs from the rebuilt");
        mmgr_line_put(output_line, "; readings ");
        mmgr_line_decimal(output_line, total, 1u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, counted ? "=" : "!=");
        mmgr_line_put(output_line, " frames x view; ");
        mmgr_line_decimal(output_line, fault_count, 1u);
        mmgr_line_put(output_line, " faults");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    if (contrast_differs != POINTS_CHECK_READINGS)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, sample, 16u);
        mmgr_line_put(output_line, " C first differs at value ");
        mmgr_line_decimal(output_line, contrast_differs, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return fault_count == 0ULL;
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
    if (count < 3)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  usage: points_check <set> <sample> [<sample> ...]");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }
    const char *const root = arguments[1];
    unsigned long long faults[POINTS_CHECK_FAULTS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = faults, .bytes = EMBED_SIZEOF(faults), .val = 0);
    PointsCheckSet set;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &set, .bytes = EMBED_SIZEOF(set), .val = 0);
    if (points_check_set_read(root, &set) == 0)
    {
        faults[POINTS_CHECK_SET_UNREAD] += 1ULL;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  faults: ");
            mmgr_line_put(output_line, POINTS_CHECK_FAULT_NAMES[POINTS_CHECK_SET_UNREAD]);
            mmgr_line_put(output_line, " 1");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        points_check_set_free(&set);
        return 1;
    }
    (void)points_check_rebuild(root, &set, faults);
    PointsCheckFirst first;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &first, .bytes = EMBED_SIZEOF(first), .val = 0);
    first.contrast = (unsigned long long *)platform_cell_taken(POINTS_CHECK_READINGS * EMBED_SIZEOF(unsigned long long),
                                                               platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (first.contrast == EMBED_NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  the first head's memory could not be reserved");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        points_check_set_free(&set);
        return 1;
    }
    unsigned int clean = 0u;
    unsigned long long points = 0ULL;
    for (int at = 2; at < count; at += 1)
    {
        clean += points_check_sample(root, arguments[at], &set, &first, faults, &points) ? 1u : 0u;
    }
    unsigned long long total = 0ULL;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  checked ");
        mmgr_line_decimal_signed(output_line, count - 2);
        mmgr_line_put(output_line, " samples, ");
        mmgr_line_decimal(output_line, clean, 1u);
        mmgr_line_put(output_line, " with no fault, ");
        mmgr_line_decimal(output_line, points, 1u);
        mmgr_line_put(output_line, " points; faults:");
        platform_line_out_ended();
    }
    for (unsigned int fault = 0u; fault < POINTS_CHECK_FAULTS; fault += 1u)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, (fault == 0u) ? "" : ",");
            mmgr_line_put(output_line, " ");
            mmgr_line_put(output_line, POINTS_CHECK_FAULT_NAMES[fault]);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal(output_line, faults[fault], 1u);
            platform_line_out_ended();
        }
        total += faults[fault];
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  ");
        mmgr_line_decimal(output_line, total, 1u);
        mmgr_line_put(output_line, " faults");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(first.contrast, platform_place_g_program_owner);
    points_check_set_free(&set);
    return (total == 0ULL) ? 0 : 1;
}
