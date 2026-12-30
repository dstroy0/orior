// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: ART-4-006
//
// The removal of a fixed pattern through the formats of a picture, and on noises that are no fixed pattern.
//
//   Usage:  examples/art/build_art.sh noise_across_formats_and_qualities [ARCHIVE]
//
// The method reads whole numbers. A format with no loss gives the same numbers back, and the removal is then exact. A
// JPEG gives other numbers, and it is thus a noise of its own. Each frame here goes into a file and comes back from it.
//
// The second part changes the noise. The method must see a pattern above its null. It must not see a normal noise,
// impulses or the noise of a count of photons. None of those comes back in each frame.
//
// The third part takes a small square from the middle of real frames of 16 bits. ARCHIVE is the zip of a sequence of
// the Cell Tracking Challenge (https://celltrackingchallenge.net/2d-datasets/), Fluo-N2DH-SIM+. A real picture has a
// background that does not move, and the removal takes that with a pattern that the program adds. What is less than
// 100% there is this floor.
#include "base/arith/arith.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "codecs/inflate/inflate.h"
#include "codecs/zip/zip.h"
#include "memoria_operor/memoria_operor.h"

#include "../picture_file.h"
#include "../picture_noise.h"

#define QUALITY_PLACE platform_place_g_program_owner
#define QUALITY_COLORS (PICTURE_VALUES * PICTURE_RED_GREEN_BLUE)
#define QUALITY_COLOR_FRAME (PICTURE_FRAME * PICTURE_RED_GREEN_BLUE)
#define QUALITY_PEDESTAL 128
#define QUALITY_WIDE 300
#define QUALITY_WIDE_PEDESTAL 32768
#define QUALITY_JPEG 92u
#define QUALITY_AMPLITUDES 5u
#define QUALITY_FOLDER "build/art"
#define QUALITY_FILE "build/art/frame"
#define QUALITY_ARCHIVE "../../../external/datasets/ctc_fluo_n2dh_simplus_training.zip"
// the frames of a real sequence, the side of the square out of each one, and the pattern on it
#define QUALITY_REAL_FRAMES 32u
#define QUALITY_REAL_SIDE 8u
#define QUALITY_REAL_FRAME (QUALITY_REAL_SIDE * QUALITY_REAL_SIDE)
#define QUALITY_REAL_VALUES (QUALITY_REAL_FRAME * QUALITY_REAL_FRAMES)
#define QUALITY_REAL_PATTERN 900u
#define QUALITY_REAL_PIXELS (2048ULL * 2048ULL)
#define QUALITY_MEMBERS 4096u
#define QUALITY_MEMBER 256u

static const unsigned int s_amplitudes[QUALITY_AMPLITUDES] = {4u, 8u, 16u, 32u, 64u};

// What one stack gives: its period against the null, the two routes, and what the removal takes
typedef struct
{
    PictureDetection detection;
    PictureRemoval removal;
    unsigned int apart;
    int splits;
} QualityArm;

typedef enum
{
    QUALITY_PNG,
    QUALITY_TIFF,
    QUALITY_JPEG_FILE
} QualityFormat;

static int s_bytes[QUALITY_COLORS];
static int s_room[QUALITY_COLORS];

// a frame of an archive, with its name filled with zeros past its end
typedef struct
{
    char name[QUALITY_MEMBER];
    ZipEntry entry;
} QualityMember;

static QualityMember s_members[QUALITY_MEMBERS];

// a frame of the archive, its colors and the work of its codec, beside the small stacks
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

static int quality_arm(const int *stack, const int *scene, unsigned int count, unsigned int frame, QualityArm *arm)
{
    picture_bytes(stack, count, s_bytes);
    picture_detected(s_bytes, count, frame, s_room, &arm->detection);
    return picture_routes(stack, count, frame, &arm->apart, &arm->splits) &&
           picture_removed(stack, scene, count, frame, &arm->removal);
}

// Each frame of a stack through a file: lifted by `pedestal`, written, read, and lowered by as much
static int quality_through(const int *stack, unsigned int channels, int pedestal, QualityFormat format, int *back)
{
    static const char *const s_ends[] = {".png", ".tif", ".jpg"};
    const unsigned int frame = PICTURE_FRAME * channels;
    char path[PICTURE_PATH];
    int values[QUALITY_COLOR_FRAME];
    int ok = platform_folders_made(QUALITY_FOLDER, 0777u);
    VerbaLinea words = mmgr_line_over(path, PICTURE_PATH);
    mmgr_line_put(&words, QUALITY_FILE);
    mmgr_line_put(&words, s_ends[format]);
    (void)mmgr_line_finish(&words);
    for (unsigned int step = 0u; ok && (step < PICTURE_FRAMES); step += 1u)
    {
        Picture picture = {.width = PICTURE_SIDE,
                           .height = PICTURE_SIDE,
                           .channels = channels,
                           .bits = (format == QUALITY_TIFF) ? 16u : 8u,
                           .values = values};
        PictureAnswer answer = PICTURE_UNREAD;
        for (unsigned int at = 0u; at < frame; at += 1u)
        {
            values[at] = stack[(step * frame) + at] + pedestal;
        }
        answer = (format == QUALITY_PNG)
                     ? picture_png_written(path, &picture)
                     : ((format == QUALITY_TIFF) ? picture_tiff_written(path, &picture)
                                                 : picture_jpeg_written(path, &picture, QUALITY_JPEG));
        ok = (answer == PICTURE_MADE) && (picture_read(path, &picture, frame) == PICTURE_MADE);
        for (unsigned int at = 0u; ok && (at < frame); at += 1u)
        {
            back[(step * frame) + at] = values[at] - pedestal;
        }
    }
    (void)platform_file_removed(path);
    return ok;
}

static void quality_format_put(VerbaLinea *line, const char *format, const char *depth, const char *identical,
                               const QualityArm *arm)
{
    char cell[32];
    VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
    picture_value_put(&words, &arm->removal.share, 100.0, 4u);
    (void)mmgr_line_finish(&words);
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, format, 23u);
    mmgr_line_put_columns(line, depth, 13u);
    mmgr_line_put_columns(line, identical, 17u);
    mmgr_line_put_columns(line, cell, 11u);
    mmgr_line_put(line, "% ");
    picture_ratio_put(line, arm->detection.live.found, &arm->detection.live.ratio, 3u);
    mmgr_line_put(line, " / ");
    picture_ratio_put(line, arm->detection.band.drawn != 0u, &arm->detection.band.high, 3u);
    mmgr_line_ch(line, '\n');
}

// one format: the stack through its files, and the removal on what came back
static int quality_format(VerbaLinea *line, const char *name, const char *depth, const int *stack, const int *scene,
                          unsigned int channels, int pedestal, QualityFormat format)
{
    static int s_back[QUALITY_COLORS];
    const unsigned int count = PICTURE_VALUES * channels;
    QualityArm arm;
    if (!quality_through(stack, channels, pedestal, format, s_back))
    {
        mmgr_line_put(line, "  a frame did not go through its file\n");
        return 0;
    }
    const int same = EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_back, .other = stack,
                                .bytes = (embed_word)count * EMBED_SIZEOF(int)) == 0;
    const int ok = quality_arm(s_back, scene, count, PICTURE_FRAME * channels, &arm);
    quality_format_put(line, name, depth, same ? "identical: True" : "identical: False", &arm);
    return ok;
}

static int quality_formats(VerbaLinea *line, const int *scene, const int *stack, const QualityArm *base)
{
    static int s_scene[QUALITY_COLORS];
    static int s_stack[QUALITY_COLORS];
    int pattern[QUALITY_COLOR_FRAME];
    mmgr_line_put(line,
                  "  A. FORMATS: the detector reads integers; a lossless format changes nothing and a\n"
                  "     lossy one is itself a noise source. round-trip is bit-exact where NRR stays 100.\n"
                  "  format                 depth        round-trip       NRR         detector live / band top\n");
    quality_format_put(line, "in-memory (no file)", "8-bit", "n/a (exact)", base);
    int ok = quality_format(line, "PNG", "8-bit gray", stack, scene, 1u, QUALITY_PEDESTAL, QUALITY_PNG);
    for (unsigned int at = 0u; at < PICTURE_VALUES; at += 1u)
    {
        s_scene[at] = scene[at] * QUALITY_WIDE;
        s_stack[at] = stack[at] * QUALITY_WIDE;
    }
    ok = quality_format(line, "TIFF", "16-bit gray", s_stack, s_scene, 1u, QUALITY_WIDE_PEDESTAL, QUALITY_TIFF) && ok;
    drawn_scene(QUALITY_COLOR_FRAME, PICTURE_FRAMES, PICTURE_SWING, PICTURE_SEED, s_scene);
    picture_pattern(QUALITY_COLOR_FRAME, PICTURE_PATTERN, PICTURE_SEED, pattern);
    picture_stacked(s_scene, QUALITY_COLORS, pattern, QUALITY_COLOR_FRAME, s_stack);
    ok = quality_format(line, "PNG", "8-bit RGB", s_stack, s_scene, PICTURE_RED_GREEN_BLUE, QUALITY_PEDESTAL,
                        QUALITY_PNG) &&
         ok;
    ok = quality_format(line, "JPEG q92 (lossy)", "8-bit", stack, scene, 1u, QUALITY_PEDESTAL, QUALITY_JPEG_FILE) && ok;
    mmgr_line_ch(line, '\n');
    return ok;
}

// a row of the second part, up to what the method does with the noise
static void quality_row_put(VerbaLinea *line, const char *name, const QualityArm *arm)
{
    char cell[48];
    VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
    picture_ratio_put(&words, arm->detection.live.found, &arm->detection.live.ratio, 2u);
    mmgr_line_put(&words, " / ");
    picture_ratio_put(&words, arm->detection.band.drawn != 0u, &arm->detection.band.high, 2u);
    (void)mmgr_line_finish(&words);
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, name, 27u);
    mmgr_line_put_columns(line, cell, 15u);
    mmgr_line_put_columns(line, arm->detection.present ? "True" : "False", 9u);
}

static void quality_share_put(VerbaLinea *line, const char *before, const QualityArm *arm, const char *after)
{
    mmgr_line_put(line, before);
    picture_value_put(line, &arm->removal.share, 100.0, 2u);
    mmgr_line_put(line, after);
}

static int quality_other(VerbaLinea *line, const char *name, const int *stack, const int *scene)
{
    QualityArm arm;
    const int ok = quality_arm(stack, scene, PICTURE_VALUES, PICTURE_FRAME, &arm);
    quality_row_put(line, name, &arm);
    quality_share_put(line, arm.detection.present ? "seen -> NRR " : "decline -> left intact, NRR ", &arm, "%\n");
    return ok;
}

// A count of photons around each value: products of draws until they are at or below e to the minus the value (Knuth)
static void quality_photons(const int *scene, int *stack)
{
    ZetaTwister twister;
    twister_seed(&twister, PICTURE_SEED);
    for (unsigned int at = 0u; at < PICTURE_VALUES; at += 1u)
    {
        const int mean = scene[at] + QUALITY_PEDESTAL;
        int count = 0;
        if (mean > 0)
        {
            const double limit = arith_exp(-(double)mean);
            double product = twister_random(&twister);
            while (product > limit)
            {
                count += 1;
                product *= twister_random(&twister);
            }
        }
        stack[at] = count - QUALITY_PEDESTAL;
    }
}

static int quality_noises(VerbaLinea *line, const int *scene, const int *stack)
{
    static int s_stack[PICTURE_VALUES];
    const int reach = 2 * (int)PICTURE_SWING;
    int pattern[PICTURE_FRAME];
    QualityArm arm;
    int ok = 1;
    mmgr_line_put(line, "  B. NOISE QUALITIES on 8-bit gray. exact removal is one type of noise only.\n"
                        "  quality                    live / band    seen?    outcome\n");
    for (unsigned int row = 0u; row < QUALITY_AMPLITUDES; row += 1u)
    {
        char name[48];
        VerbaLinea words = mmgr_line_over(name, EMBED_SIZEOF(name));
        mmgr_line_put(&words, "fixed pattern amp=");
        mmgr_line_decimal(&words, s_amplitudes[row], 1u);
        (void)mmgr_line_finish(&words);
        picture_pattern(PICTURE_FRAME, s_amplitudes[row], PICTURE_SEED, pattern);
        picture_stacked(scene, PICTURE_VALUES, pattern, PICTURE_FRAME, s_stack);
        ok = quality_arm(s_stack, scene, PICTURE_VALUES, PICTURE_FRAME, &arm) && ok;
        quality_row_put(line, name, &arm);
        if (arm.detection.present)
        {
            quality_share_put(line, "remove -> NRR ", &arm, "%\n");
        }
        else
        {
            mmgr_line_put(line, "decline -> below band (would remove exactly if seen)\n");
        }
    }
    picture_normal(scene, PICTURE_VALUES, (double)PICTURE_PATTERN, PICTURE_SEED, s_stack);
    ok = quality_other(line, "per-frame gaussian s=40", s_stack, scene) && ok;
    for (unsigned int at = 0u; at < PICTURE_VALUES; at += 1u)
    {
        s_stack[at] = scene[at];
    }
    picture_impulses(s_stack, PICTURE_VALUES, PICTURE_VALUES / 12u, -reach, reach, PICTURE_SEED);
    ok = quality_other(line, "impulses (replacement)", s_stack, scene) && ok;
    quality_photons(scene, s_stack);
    ok = quality_other(line, "poisson shot", s_stack, scene) && ok;
    picture_normal(stack, PICTURE_VALUES, (double)(PICTURE_PATTERN / 2u), PICTURE_SEED, s_stack);
    ok = quality_arm(s_stack, scene, PICTURE_VALUES, PICTURE_FRAME, &arm) && ok;
    quality_row_put(line, "pattern + gaussian (mix)", &arm);
    quality_share_put(line, "remove coherent part -> NRR ", &arm, "% (measured, not 100)\n\n");
    return ok;
}

static long long quality_range(const EngineFileRange *range)
{
    unsigned long long bytes = 0ULL;
    const int read = platform_file_read_at(range->path, range->offset, range->out, range->bytes, &bytes);
    // Explicit cast of a size of a file, which a long long holds
    return read ? (long long)bytes : ENGINE_BYTES_ERROR;
}

static long long quality_size(const char *path)
{
    unsigned long long bytes = 0ULL;
    // Explicit cast of a size of a file, which a long long holds
    return platform_file_size(path, &bytes) ? (long long)bytes : ENGINE_BYTES_ERROR;
}

static const EngineIngestTools s_quality_tools = {
    .decode = {[ENGINE_CODEC_DEFLATE] = inflate_raw_decode}, .read = quality_range, .size = quality_size};

static int quality_member_order(const void *left, const void *right)
{
    const embed_iword order = EMBED_CALL(memor.cmp, MemoriaCfg, .src = ((const QualityMember *)left)->name,
                                         .other = ((const QualityMember *)right)->name, .bytes = QUALITY_MEMBER);
    return (order > 0) - (order < 0);
}

// 1 where the `length` bytes of a name have `part` in them, in small letters or in capitals
static int quality_has(const char *name, unsigned long long length, const char *part)
{
    // Explicit cast of a length below QUALITY_MEMBER
    return EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = name, .cap = (embed_word)length, .other = part,
                      .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_TRUE) == EMBED_TRUE;
}

// The frames of the archive in the order of their names. A frame is a TIFF whose name starts with t, and the answers of
// the challenge are none. 0 where an entry does not read, or where a name or the count of them passes its bound
static int quality_members(const ZipArchive *archive, unsigned int *members)
{
    static QualityMember s_spare[QUALITY_MEMBERS];
    EngineError error = {0};
    unsigned long long at = 0ULL;
    int ok = 1;
    *members = 0u;
    for (unsigned long long one = 0ULL; ok && (one < archive->entries); one += 1ULL)
    {
        ZipEntry entry;
        ok = zip_entry_next(archive, &at, &entry, &error) && (entry.name_length < QUALITY_MEMBER) &&
             (*members < QUALITY_MEMBERS);
        if (ok)
        {
            QualityMember *const member = &s_members[*members];
            const unsigned long long length = entry.name_length;
            *member = (QualityMember){.entry = entry};
            // Explicit cast of a length below QUALITY_MEMBER
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = member->name, .src = entry.name, .bytes = (embed_word)length);
            const int tiff = (length > 4ULL) && quality_has(&member->name[length - 4ULL], 4ULL, ".tif");
            const int answer = quality_has(member->name, length, "_gt") || quality_has(member->name, length, "_st");
            *members += (tiff && !answer && quality_has(member->name, length, "/t")) ? 1u : 0u;
        }
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = s_members, .bytes = EMBED_SIZEOF(QualityMember), .scratch = s_spare,
                     .count = (embed_word)*members, .order = quality_member_order);
    return ok;
}

// The square in the middle of one frame, which goes out of the archive into a file first
static int quality_tile(const char *path, const ZipArchive *archive, const ZipEntry *entry, int *values, int *tile)
{
    static const char s_frame[] = QUALITY_FILE ".tif";
    Picture picture = {.channels = 1u, .bits = 16u, .values = values};
    EngineError error = {0};
    unsigned char *const bytes =
        (unsigned char *)platform_cell_taken(entry->uncompressed + 1ULL, QUALITY_PLACE, PLATFORM_TIER_TEMPORARY);
    const int ok =
        (bytes != EMBED_NULL) &&
        (zip_member_read(&s_quality_tools, path, archive, entry, bytes, entry->uncompressed, &error) != ZIP_ERROR) &&
        platform_file_written(s_frame, bytes, entry->uncompressed) &&
        (picture_read(s_frame, &picture, QUALITY_REAL_PIXELS) == PICTURE_MADE) &&
        (picture.width >= QUALITY_REAL_SIDE) && (picture.height >= QUALITY_REAL_SIDE);
    platform_cell_released(bytes, QUALITY_PLACE);
    for (unsigned int at = 0u; ok && (at < QUALITY_REAL_FRAME); at += 1u)
    {
        const unsigned int row = ((picture.height - QUALITY_REAL_SIDE) / 2u) + (at / QUALITY_REAL_SIDE);
        const unsigned int column = ((picture.width - QUALITY_REAL_SIDE) / 2u) + (at % QUALITY_REAL_SIDE);
        tile[at] = values[((unsigned long long)row * picture.width) + column];
    }
    (void)platform_file_removed(s_frame);
    return ok;
}

// the squares of the first frames of the archive at `path`. EMBED_NULL, or why there are none
static const char *quality_tiles(const char *path, int *stack)
{
    ZipArchive archive = {0};
    EngineError error = {0};
    unsigned long long size = 0ULL;
    unsigned int members = 0u;
    const char *why = EMBED_NULL;
    if (!platform_file_size(path, &size))
    {
        return "zip not present";
    }
    if (!zip_archive_open(&s_quality_tools, path, &archive, &error))
    {
        return "the archive does not read";
    }
    int *const values =
        (int *)platform_cell_taken(QUALITY_REAL_PIXELS * EMBED_SIZEOF(int), QUALITY_PLACE, PLATFORM_TIER_TEMPORARY);
    if (values == EMBED_NULL)
    {
        why = "the pool has no room for a frame";
    }
    else if (!quality_members(&archive, &members))
    {
        why = "the archive does not read";
    }
    else if (members < QUALITY_REAL_FRAMES)
    {
        why = "sequence shorter than 32 frames";
    }
    for (unsigned int frame = 0u; (why == EMBED_NULL) && (frame < QUALITY_REAL_FRAMES); frame += 1u)
    {
        why = quality_tile(path, &archive, &s_members[frame].entry, values, &stack[frame * QUALITY_REAL_FRAME])
                  ? EMBED_NULL
                  : "a frame does not decode";
    }
    platform_cell_released(values, QUALITY_PLACE);
    zip_archive_release(&archive);
    return why;
}

static void quality_real_read_put(VerbaLinea *line, const int *real)
{
    int low = real[0];
    int high = real[0];
    for (unsigned int at = 1u; at < QUALITY_REAL_VALUES; at += 1u)
    {
        low = (real[at] < low) ? real[at] : low;
        high = (real[at] > high) ? real[at] : high;
    }
    mmgr_line_put(line, "  read ");
    mmgr_line_decimal(line, QUALITY_REAL_FRAMES, 1u);
    mmgr_line_put(line, " frames, ");
    mmgr_line_decimal(line, QUALITY_REAL_SIDE, 1u);
    mmgr_line_ch(line, 'x');
    mmgr_line_decimal(line, QUALITY_REAL_SIDE, 1u);
    mmgr_line_put(line, " tile, values in [");
    mmgr_line_decimal_signed(line, low);
    mmgr_line_put(line, ", ");
    mmgr_line_decimal_signed(line, high);
    mmgr_line_put(line, "]\n");
}

static int quality_real(VerbaLinea *line, const char *path)
{
    static int s_real[QUALITY_REAL_VALUES];
    static int s_stack[QUALITY_REAL_VALUES];
    char name[PICTURE_PATH];
    int pattern[QUALITY_REAL_FRAME];
    PictureDetection seen;
    QualityArm arm;
    const char *const slash =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '/');
    VerbaLinea words = mmgr_line_over(name, PICTURE_PATH);
    mmgr_line_put(&words, (slash != EMBED_NULL) ? (slash + 1) : path);
    (void)mmgr_line_finish(&words);
    mmgr_line_put(line, "  C. CTC real 16-bit TIFF tiles (");
    mmgr_line_put(line, name);
    mmgr_line_put(line, ")\n");
    const char *const why = quality_tiles(path, s_real);
    if (why != EMBED_NULL)
    {
        mmgr_line_put(line, "  CTC arm not run: ");
        mmgr_line_put(line, why);
        mmgr_line_put(line, " (looked in ");
        mmgr_line_put(line, path);
        mmgr_line_put(line, ")\n\n");
        return 1;
    }
    quality_real_read_put(line, s_real);
    picture_bytes(s_real, QUALITY_REAL_VALUES, s_bytes);
    picture_detected(s_bytes, QUALITY_REAL_VALUES, QUALITY_REAL_FRAME, s_room, &seen);
    mmgr_line_put(line, "  real as-is: detector live ");
    picture_ratio_put(line, seen.live.found, &seen.live.ratio, 3u);
    mmgr_line_put(line, " vs band top ");
    picture_ratio_put(line, seen.band.drawn != 0u, &seen.band.high, 3u);
    mmgr_line_put(line, seen.present ? " -> fixed pattern present\n" : " -> declined (real-world negative control)\n");
    picture_pattern(QUALITY_REAL_FRAME, QUALITY_REAL_PATTERN, PICTURE_SEED, pattern);
    picture_stacked(s_real, QUALITY_REAL_VALUES, pattern, QUALITY_REAL_FRAME, s_stack);
    const int ok = quality_arm(s_stack, s_real, QUALITY_REAL_VALUES, QUALITY_REAL_FRAME, &arm);
    mmgr_line_put(line, "  real + known pattern amp=");
    mmgr_line_decimal(line, QUALITY_REAL_PATTERN, 1u);
    mmgr_line_put(line, ": seen=");
    mmgr_line_put(line, arm.detection.present ? "True" : "False");
    mmgr_line_put(line, ", routes agree=");
    mmgr_line_put(line, (arm.apart == 0u) ? "True, NRR " : "False, NRR ");
    picture_value_put(line, &arm.removal.share, 100.0, 4u);
    mmgr_line_put(line, "%\n  the shortfall from 100 is the floor: real static background is a per-pixel offset\n"
                        "  across the stack, the exact shape of the pattern. It is removed with it.\n\n");
    return ok;
}

int program_main(int argc, char **argv)
{
    static int s_scene[PICTURE_VALUES];
    static int s_stack[PICTURE_VALUES];
    VerbaLinea *const line = platform_line_out();
    int pattern[PICTURE_FRAME];
    QualityArm base;
    drawn_scene(PICTURE_FRAME, PICTURE_FRAMES, PICTURE_SWING, PICTURE_SEED, s_scene);
    picture_pattern(PICTURE_FRAME, PICTURE_PATTERN, PICTURE_SEED, pattern);
    picture_stacked(s_scene, PICTURE_VALUES, pattern, PICTURE_FRAME, s_stack);
    mmgr_line_put(line, "  fixed-pattern removal across formats and qualities of noise\n"
                        "  declared inputs: frame=8x8 frames=48 swing=20 pattern=40 draws=8 seed=0xF17A\n\n");
    int ok = quality_arm(s_stack, s_scene, PICTURE_VALUES, PICTURE_FRAME, &base);
    ok = quality_formats(line, s_scene, s_stack, &base) && ok;
    ok = quality_noises(line, s_scene, s_stack) && ok;
    ok = quality_real(line, (argc > 1) ? argv[1] : QUALITY_ARCHIVE) && ok;
    mmgr_line_put(line, "  every removal above is exact rational, the per-pixel mean by two routes checked\n"
                        "  bit-exact, the decision drawn against a shuffle null. no float, no threshold.\n");
    return (ok && base.removal.exact && (base.apart == 0u) && base.splits) ? 0 : 1;
}
