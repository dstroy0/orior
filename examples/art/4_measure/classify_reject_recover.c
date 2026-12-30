// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: ART-4-007
//
// A stack of frames with its noise named, taken off, and the pixels that have no sure value marked.
//
//   Usage:  examples/art/build_art.sh classify_reject_recover
//           examples/art/build_art.sh classify_reject_recover --mode fixed-pattern|repeat --in FOLDER --out FOLDER
//
// Frames of one size have a part in common, and the data does not say what it is. It is a pattern of the camera under a
// subject that moves, or it is the subject itself under a noise that changes. The person thus names the mode:
//
//   fixed-pattern  the common part is the noise. The mean of each pixel goes, and only where the period of one frame is
//                  above every drawn order of the same values. Else nothing goes.
//   repeat         the common part is the subject. The most frequent value of each pixel stays. A pixel whose median is
//                  another value has no majority. The program marks it, and it is no part of the subject.
//
// With no folders the program runs both modes on stacks of its own. Each mode gets the noise that it is for, and one
// that shows its bound. With folders it reads each PNG, TIFF and PGM of the first one in the order of their names.
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#include "../picture_file.h"
#include "../picture_noise.h"

#define CLASSIFY_PLACE platform_place_g_program_owner
#define CLASSIFY_NAMES 4096u
#define CLASSIFY_NAME 256u
#define CLASSIFY_FRAMES_LEAST 3u
#define CLASSIFY_LABEL 27u
#define CLASSIFY_REPEAT_SIGMA 12.0
#define CLASSIFY_FOLDER_MODE 0777u

// The names of the pictures of a folder, each one filled with zeros past its end. `full` is 1 where a name or the count
// of them passed its bound
typedef struct
{
    char names[CLASSIFY_NAMES][CLASSIFY_NAME];
    unsigned int count;
    int full;
} ClassifyNames;

typedef struct
{
    unsigned int width;
    unsigned int height;
} ClassifySize;

typedef struct
{
    const char *mode;
    const char *from;
    const char *to;
} ClassifyWords;

static ClassifyNames s_names;

static int classify_equal(const char *text, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = other,
                      .ci = EMBED_FALSE) == EMBED_TRUE;
}

static ClassifyWords classify_words(int count, char **words)
{
    ClassifyWords found = {0};
    for (int at = 1; (at + 1) < count; at += 1)
    {
        found.mode = classify_equal(words[at], "--mode") ? words[at + 1] : found.mode;
        found.from = classify_equal(words[at], "--in") ? words[at + 1] : found.from;
        found.to = classify_equal(words[at], "--out") ? words[at + 1] : found.to;
    }
    return found;
}

// one entry of the folder, kept where its name ends as a picture that the program reads does
static void classify_heard(void *context, const char *name, int folder)
{
    static const char *const s_ends[] = {".png", ".tif", ".tiff", ".pgm"};
    ClassifyNames *const names = (ClassifyNames *)context;
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '.');
    int picture = 0;
    for (unsigned int at = 0u; (dot != EMBED_NULL) && (at < (EMBED_SIZEOF(s_ends) / EMBED_SIZEOF(s_ends[0]))); at += 1u)
    {
        picture = picture || (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = dot, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                         .other = s_ends[at], .ci = EMBED_TRUE) == EMBED_TRUE);
    }
    if (folder || !picture)
    {
        return;
    }
    if ((length >= CLASSIFY_NAME) || (names->count == CLASSIFY_NAMES))
    {
        names->full = 1;
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = names->names[names->count], .src = name, .bytes = length);
    names->count += 1u;
}

static int classify_name_order(const void *left, const void *right)
{
    const embed_iword order = EMBED_CALL(memor.cmp, MemoriaCfg, .src = left, .other = right, .bytes = CLASSIFY_NAME);
    return (order > 0) - (order < 0);
}

static int classify_path(const char *folder, const char *name, char path[PICTURE_PATH])
{
    VerbaLinea words = mmgr_line_over(path, PICTURE_PATH);
    mmgr_line_put(&words, folder);
    mmgr_line_ch(&words, '/');
    mmgr_line_put(&words, name);
    const int ok = mmgr_line_ok(&words);
    (void)mmgr_line_finish(&words);
    return ok;
}

// The largest picture of the folder gives the bytes of the pool. A stack has a word for each value, and so have its
// bytes and a drawn order. A read takes the file and its colors
unsigned long long program_pool_bytes(int count, char **words)
{
    const ClassifyWords found = classify_words(count, words);
    unsigned long long pixels = 0ULL;
    unsigned long long file = 0ULL;
    if (found.from != EMBED_NULL)
    {
        (void)platform_folder_listed(found.from, classify_heard, &s_names);
    }
    for (unsigned int at = 0u; at < s_names.count; at += 1u)
    {
        char path[PICTURE_PATH];
        unsigned int width = 0u;
        unsigned int height = 0u;
        unsigned long long bytes = 0ULL;
        if (classify_path(found.from, s_names.names[at], path) && platform_file_size(path, &bytes))
        {
            (void)picture_sized(path, &width, &height);
            const unsigned long long here = (unsigned long long)width * height;
            pixels = (here > pixels) ? here : pixels;
            file = (bytes > file) ? bytes : file;
        }
    }
    return (pixels * s_names.count * 16ULL) + (pixels * 64ULL) + (file * 2ULL) + (1ULL << 27u);
}

static void classify_label_put(VerbaLinea *line, const char *label)
{
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, label, CLASSIFY_LABEL);
}

static void classify_ratios_put(VerbaLinea *line, const PictureDetection *detection)
{
    mmgr_line_put(line, detection->present ? "True" : "False");
    mmgr_line_put(line, " (live ");
    picture_ratio_put(line, detection->live.found, &detection->live.ratio, 2u);
    mmgr_line_put(line, " / band ");
    picture_ratio_put(line, detection->band.drawn != 0u, &detection->band.high, 2u);
    mmgr_line_put(line, ")\n");
}

// The period of a stack, which must be one frame for the pattern to be there
static void classify_detected(const int *stack, unsigned int count, unsigned int frame, int *bytes, int *room,
                              PictureDetection *detection)
{
    picture_bytes(stack, count, bytes);
    picture_detected(bytes, count, frame, room, detection);
    detection->present = detection->present && (detection->live.period == frame);
}

static int classify_pattern_put(VerbaLinea *line, const char *label, const int *stack, const int *truth)
{
    static int s_bytes[PICTURE_VALUES];
    static int s_room[PICTURE_VALUES];
    PictureDetection detection;
    PictureRemoval removal;
    unsigned int apart = 0u;
    int splits = 0;
    classify_detected(stack, PICTURE_VALUES, PICTURE_FRAME, s_bytes, s_room, &detection);
    classify_label_put(line, label);
    mmgr_line_put(line, "mode fixed-pattern: coherent component present: ");
    classify_ratios_put(line, &detection);
    classify_label_put(line, "");
    if (!detection.present)
    {
        mmgr_line_put(line, "declined: no fixed pattern above the null; uncertainty is not zero.\n\n");
        return 1;
    }
    const int ok = picture_routes(stack, PICTURE_VALUES, PICTURE_FRAME, &apart, &splits) &&
                   picture_removed(stack, truth, PICTURE_VALUES, PICTURE_FRAME, &removal);
    if (!ok)
    {
        // a stack that a step refuses has no removal to print
        mmgr_line_put(line, "the removal did not run.\n\n");
        return 0;
    }
    mmgr_line_put(line, "reject per-pixel mean -> subject == truth bit-exact: ");
    mmgr_line_put(line, removal.exact ? "True" : "False");
    mmgr_line_put(line, ", NRR ");
    picture_value_put(line, &removal.share, 100.0, 4u);
    mmgr_line_put(line, "%\n");
    classify_label_put(line, "");
    mmgr_line_put(line, "uncertainty: ");
    mmgr_line_decimal(line, apart, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, PICTURE_FRAME, 1u);
    mmgr_line_put(line, " pixels flagged (");
    mmgr_line_put(line, (apart == 0u) ? "exact zero everywhere)\n\n" : "route defect)\n\n");
    return ok;
}

static void classify_repeat_put(VerbaLinea *line, const char *label, const int *stack, const int *truth)
{
    int majority[PICTURE_FRAME];
    int median[PICTURE_FRAME];
    unsigned int flagged = 0u;
    int exact = 1;
    phase_majority(stack, PICTURE_VALUES, PICTURE_FRAME, majority);
    phase_median(stack, PICTURE_VALUES, PICTURE_FRAME, median);
    for (unsigned int pixel = 0u; pixel < PICTURE_FRAME; pixel += 1u)
    {
        const int sure = majority[pixel] == median[pixel];
        flagged += sure ? 0u : 1u;
        exact = exact && (!sure || (majority[pixel] == truth[pixel]));
    }
    classify_label_put(line, label);
    mmgr_line_put(line, "mode repeat: subject by per-pixel consensus\n");
    classify_label_put(line, "");
    mmgr_line_put(line, "exact where a strict majority survives: ");
    mmgr_line_put(line, exact ? "True; " : "False; ");
    mmgr_line_decimal(line, flagged, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, PICTURE_FRAME, 1u);
    mmgr_line_put(line, " pixels flagged (the floor)\n\n");
}

static int classify_controls(VerbaLinea *line)
{
    static int s_scene[PICTURE_VALUES];
    static int s_subject[PICTURE_VALUES];
    static int s_stack[PICTURE_VALUES];
    int pattern[PICTURE_FRAME];
    int one[PICTURE_FRAME];
    ZetaTwister twister;
    mmgr_line_put(line, "  classify -> reject -> clean subject, uncertainty stated exactly\n  declared inputs: frame=");
    mmgr_line_decimal(line, PICTURE_SIDE, 1u);
    mmgr_line_ch(line, 'x');
    mmgr_line_decimal(line, PICTURE_SIDE, 1u);
    mmgr_line_put(line, " frames=");
    mmgr_line_decimal(line, PICTURE_FRAMES, 1u);
    mmgr_line_put(line, " seed=0xF17A draws=");
    mmgr_line_decimal(line, PICTURE_DRAWS, 1u);
    mmgr_line_put(line, "\n\n");

    drawn_scene(PICTURE_FRAME, PICTURE_FRAMES, PICTURE_SWING, PICTURE_SEED, s_scene);
    picture_pattern(PICTURE_FRAME, PICTURE_PATTERN, PICTURE_SEED, pattern);
    picture_stacked(s_scene, PICTURE_VALUES, pattern, PICTURE_FRAME, s_stack);
    int ok = classify_pattern_put(line, "fixed pattern, varies", s_stack, s_scene);
    picture_normal(s_scene, PICTURE_VALUES, (double)PICTURE_PATTERN, PICTURE_SEED, s_stack);
    ok = classify_pattern_put(line, "incoherent, varies", s_stack, s_scene) && ok;

    twister_seed(&twister, PICTURE_SEED);
    for (unsigned int pixel = 0u; pixel < PICTURE_FRAME; pixel += 1u)
    {
        // Explicit cast of a draw from 0 to 200
        one[pixel] = (int)twister_below(&twister, 201u);
    }
    for (unsigned int at = 0u; at < PICTURE_VALUES; at += 1u)
    {
        s_subject[at] = one[at % PICTURE_FRAME];
        s_stack[at] = s_subject[at];
    }
    picture_impulses(s_stack, PICTURE_VALUES, PICTURE_VALUES / 10u, 0, 255, PICTURE_SEED);
    classify_repeat_put(line, "impulses on a repeat", s_stack, one);
    picture_normal(s_subject, PICTURE_VALUES, CLASSIFY_REPEAT_SIGMA, PICTURE_SEED, s_stack);
    classify_repeat_put(line, "incoherent on a repeat", s_stack, one);
    mmgr_line_put(line, "  fixed-pattern removes a shared pattern from a varying subject to the bit and declines\n"
                        "  incoherent noise. repeat retains a shared subject and recovers it exactly where a majority\n"
                        "  survives, flagging the rest. neither mode guesses which the shared component is.\n");
    return ok;
}

// a quotient rounded down, for a divisor above 0
static long long classify_floor(long long part, long long whole)
{
    return (whole != 0LL) ? ((part / whole) - (((part % whole) < 0LL) ? 1LL : 0LL)) : 0LL;
}

// `values` as a gray PNG of 8 bits or 16 with the name `name`, and `number` in it where `numbered` is 1
static int classify_picture_written(const char *folder, const char *name, unsigned int number, int numbered,
                                    const Picture *picture)
{
    char file[CLASSIFY_NAME];
    char path[PICTURE_PATH];
    VerbaLinea words = mmgr_line_over(file, CLASSIFY_NAME);
    mmgr_line_put(&words, name);
    if (numbered)
    {
        mmgr_line_decimal(&words, number, 3u);
    }
    mmgr_line_put(&words, ".png");
    (void)mmgr_line_finish(&words);
    return classify_path(folder, file, path) && (picture_png_written(path, picture) == PICTURE_MADE);
}

// The frames less the mean of each pixel, and those means, each from its lowest value up
static int classify_clean_written(const char *folder, const int *stack, unsigned int frames, Picture *out)
{
    const unsigned int frame = out->width * out->height;
    const unsigned int count = frame * frames;
    long long *const sums =
        (long long *)platform_cell_cleared(frame, EMBED_SIZEOF(long long), CLASSIFY_PLACE, PLATFORM_TIER_TEMPORARY);
    long long low = 0LL;
    long long pattern_low = 0LL;
    int ok = sums != EMBED_NULL;
    for (unsigned int at = 0u; ok && (at < count); at += 1u)
    {
        sums[at % frame] += stack[at];
    }
    for (unsigned int at = 0u; ok && (at < count); at += 1u)
    {
        const long long rest = classify_floor(((long long)stack[at] * frames) - sums[at % frame], frames);
        const long long mean = classify_floor(sums[at % frame], frames);
        low = ((at == 0u) || (rest < low)) ? rest : low;
        pattern_low = ((at == 0u) || (mean < pattern_low)) ? mean : pattern_low;
    }
    for (unsigned int index = 0u; ok && (index < frames); index += 1u)
    {
        for (unsigned int pixel = 0u; pixel < frame; pixel += 1u)
        {
            const long long value = (long long)stack[(index * frame) + pixel] * frames;
            // Explicit cast of a distance between two values of a stack of bytes
            out->values[pixel] = (int)(classify_floor(value - sums[pixel], frames) - low);
        }
        ok = classify_picture_written(folder, "clean_", index, 1, out);
    }
    for (unsigned int pixel = 0u; ok && (pixel < frame); pixel += 1u)
    {
        // Explicit cast of a distance between two means of bytes
        out->values[pixel] = (int)(classify_floor(sums[pixel], frames) - pattern_low);
    }
    ok = ok && classify_picture_written(folder, "shared_pattern", 0u, 0, out);
    platform_cell_released(sums, CLASSIFY_PLACE);
    return ok;
}

static void classify_counted_put(VerbaLinea *line, unsigned int frames, const Picture *picture, const char *after)
{
    mmgr_line_put(line, "  ");
    mmgr_line_decimal(line, frames, 1u);
    mmgr_line_put(line, " frames, ");
    mmgr_line_decimal(line, picture->width, 1u);
    mmgr_line_ch(line, 'x');
    mmgr_line_decimal(line, picture->height, 1u);
    mmgr_line_put(line, after);
}

static int classify_pattern_run(VerbaLinea *line, const char *folder, const int *stack, unsigned int frames,
                                Picture *out)
{
    const unsigned int frame = out->width * out->height;
    const unsigned int count = frame * frames;
    int *const bytes =
        (int *)platform_cell_taken(2ULL * count * EMBED_SIZEOF(int), CLASSIFY_PLACE, PLATFORM_TIER_TEMPORARY);
    PictureDetection detection = {0};
    unsigned int apart = 0u;
    int splits = 0;
    if (bytes == EMBED_NULL)
    {
        return 0;
    }
    picture_bytes(stack, count, bytes);
    const int fits = phase_energy_fits(bytes, count);
    if (fits)
    {
        classify_detected(stack, count, frame, bytes, &bytes[count], &detection);
    }
    platform_cell_released(bytes, CLASSIFY_PLACE);
    if (!fits)
    {
        mmgr_line_put(line, "  the stack is too long for the energy of its phases\n");
        return 0;
    }
    classify_counted_put(line, frames, out, ", mode fixed-pattern: pattern present: ");
    classify_ratios_put(line, &detection);
    if (!detection.present)
    {
        mmgr_line_put(line, "  declined: no fixed pattern above the null. nothing removed, and that is the finding.\n");
        return 1;
    }
    out->bits = 16u;
    const int ok =
        picture_routes(stack, count, frame, &apart, &splits) && classify_clean_written(folder, stack, frames, out);
    if (ok)
    {
        mmgr_line_put(line, "  wrote clean_000..");
        mmgr_line_decimal(line, frames - 1u, 3u);
        mmgr_line_put(line, ".png and shared_pattern.png; ");
        mmgr_line_decimal(line, apart, 1u);
        mmgr_line_put(line, " of ");
        mmgr_line_decimal(line, frame, 1u);
        mmgr_line_put(line, " pixels flagged\n");
    }
    return ok;
}

static int classify_repeat_run(VerbaLinea *line, const char *folder, const int *stack, unsigned int frames,
                               Picture *out)
{
    const unsigned int frame = out->width * out->height;
    int *const majority =
        (int *)platform_cell_taken(2ULL * frame * EMBED_SIZEOF(int), CLASSIFY_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned int flagged = 0u;
    if (majority == EMBED_NULL)
    {
        return 0;
    }
    int *const median = &majority[frame];
    phase_majority(stack, frame * frames, frame, majority);
    phase_median(stack, frame * frames, frame, median);
    out->bits = 8u;
    for (unsigned int pixel = 0u; pixel < frame; pixel += 1u)
    {
        out->values[pixel] = majority[pixel];
    }
    int ok = classify_picture_written(folder, "consensus", 0u, 0, out);
    for (unsigned int pixel = 0u; pixel < frame; pixel += 1u)
    {
        const int sure = majority[pixel] == median[pixel];
        flagged += sure ? 0u : 1u;
        out->values[pixel] = sure ? 0 : 255;
    }
    ok = ok && classify_picture_written(folder, "uncertainty", 0u, 0, out);
    platform_cell_released(majority, CLASSIFY_PLACE);
    classify_counted_put(line, frames, out, ", mode repeat: consensus.png written; ");
    mmgr_line_decimal(line, flagged, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, frame, 1u);
    mmgr_line_put(line, " pixels flagged (floor)\n");
    return ok;
}

static void classify_refused_put(VerbaLinea *line, const char *why, const char *name)
{
    mmgr_line_put(line, "  stack not usable: ");
    mmgr_line_put(line, why);
    mmgr_line_put(line, name);
}

static void classify_register_put(VerbaLinea *line)
{
    mmgr_line_put(line, "\n  register the pages to one size first; translation alone cannot absorb a scale drift,\n"
                        "  and scale and rotation registration are design-only today.\n");
}

static int classify_size_order(const void *left, const void *right)
{
    const ClassifySize *const one = (const ClassifySize *)left;
    const ClassifySize *const other = (const ClassifySize *)right;
    if (one->height != other->height)
    {
        return (one->height < other->height) ? -1 : 1;
    }
    return (one->width < other->width) ? -1 : ((one->width > other->width) ? 1 : 0);
}

// The one size of all of the pictures. A picture that does not read is a refusal, and so are two sizes, which the
// refusal names from the lowest up
static int classify_sized(VerbaLinea *line, const char *folder, ClassifySize *size)
{
    static ClassifySize s_sizes[CLASSIFY_NAMES];
    static ClassifySize s_spare[CLASSIFY_NAMES];
    for (unsigned int at = 0u; at < s_names.count; at += 1u)
    {
        char path[PICTURE_PATH];
        if (!classify_path(folder, s_names.names[at], path) ||
            (picture_sized(path, &s_sizes[at].width, &s_sizes[at].height) != PICTURE_MADE))
        {
            classify_refused_put(line, "no picture reads at ", s_names.names[at]);
            classify_register_put(line);
            return 0;
        }
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = s_sizes, .bytes = EMBED_SIZEOF(ClassifySize), .scratch = s_spare,
                     .count = (embed_word)s_names.count, .order = classify_size_order);
    *size = s_sizes[0];
    if (classify_size_order(&s_sizes[0], &s_sizes[s_names.count - 1u]) == 0)
    {
        return 1;
    }
    classify_refused_put(line, "images are not one size. The stack is not registered: [", "");
    for (unsigned int at = 0u; at < s_names.count; at += 1u)
    {
        if ((at == 0u) || (classify_size_order(&s_sizes[at - 1u], &s_sizes[at]) != 0))
        {
            mmgr_line_put(line, (at == 0u) ? "(" : ", (");
            mmgr_line_decimal(line, s_sizes[at].height, 1u);
            mmgr_line_put(line, ", ");
            mmgr_line_decimal(line, s_sizes[at].width, 1u);
            mmgr_line_ch(line, ')');
        }
    }
    mmgr_line_ch(line, ']');
    classify_register_put(line);
    return 0;
}

// The pictures of the folder into one stack, in the order of their names. One that does not read is a refusal
static int classify_stack_read(VerbaLinea *line, const char *folder, unsigned int frame, int *stack)
{
    char path[PICTURE_PATH];
    for (unsigned int at = 0u; at < s_names.count; at += 1u)
    {
        Picture picture = {.channels = 1u, .bits = 8u, .values = &stack[(unsigned long long)at * frame]};
        if (!classify_path(folder, s_names.names[at], path) || (picture_read(path, &picture, frame) != PICTURE_MADE))
        {
            classify_refused_put(line, "no picture reads at ", s_names.names[at]);
            classify_register_put(line);
            return 0;
        }
    }
    return 1;
}

static int classify_folder(VerbaLinea *line, const ClassifyWords *words)
{
    static char s_spare[CLASSIFY_NAMES][CLASSIFY_NAME];
    ClassifySize size = {0};
    if (s_names.full)
    {
        classify_refused_put(line, "a name or the count of the names is past its bound", "");
        classify_register_put(line);
        return 1;
    }
    if (s_names.count < CLASSIFY_FRAMES_LEAST)
    {
        classify_refused_put(line, "fewer than three images", "");
        classify_register_put(line);
        return 1;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = s_names.names, .bytes = CLASSIFY_NAME, .scratch = s_spare,
                     .count = (embed_word)s_names.count, .order = classify_name_order);
    if (!classify_sized(line, words->from, &size))
    {
        return 1;
    }
    Picture picture = {.width = size.width, .height = size.height, .channels = 1u, .bits = 8u};
    const unsigned int frame = picture.width * picture.height;
    int *const stack =
        (int *)platform_cell_taken((unsigned long long)frame * (s_names.count + 1ULL) * EMBED_SIZEOF(int),
                                   CLASSIFY_PLACE, PLATFORM_TIER_TEMPORARY);
    int ok = 0;
    if (stack == EMBED_NULL)
    {
        mmgr_line_put(line, "  the pool has no room for the stack\n");
    }
    else if (classify_stack_read(line, words->from, frame, stack) &&
             platform_folders_made(words->to, CLASSIFY_FOLDER_MODE))
    {
        // the last frame of the cell is the room of a picture that goes out
        picture.values = &stack[(unsigned long long)frame * s_names.count];
        ok = classify_equal(words->mode, "repeat")
                 ? classify_repeat_run(line, words->to, stack, s_names.count, &picture)
                 : classify_pattern_run(line, words->to, stack, s_names.count, &picture);
    }
    platform_cell_released(stack, CLASSIFY_PLACE);
    return ok ? 0 : 1;
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    const ClassifyWords words = classify_words(argc, argv);
    if ((words.from == EMBED_NULL) || (words.to == EMBED_NULL))
    {
        return classify_controls(line) ? 0 : 1;
    }
    if ((words.mode == EMBED_NULL) ||
        (!classify_equal(words.mode, "fixed-pattern") && !classify_equal(words.mode, "repeat")))
    {
        mmgr_line_put(line, "  --mode must be fixed-pattern or repeat: the data cannot tell which the shared\n"
                            "  component is. You declare it. See the header.\n");
        return 2;
    }
    return classify_folder(line, &words);
}
