// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
//
// The two fields of bits of every recording in build/audio.
//
//   Usage:  utils/maint/analysis/build_analysis.sh binary_sound [name ...]
//
// A recording NAME.wav, NAME.mp3 or NAME.ogg gives build/sound/NAME.bits.tsv. A row of it is 10 ms: the time, the
// segment field and the prosody field (sound_code.h).
//
// The program reads any recording, and nothing in it knows a language. The recordings do not come with it.
//
// The report is how a recording uses the states of a field. Each bit is 1 on half of the frames, and no bit repeats
// another one. A recording that used all of the states evenly would be noise. What it has less than that is the
// structure in it.
//
// A field of 24 bits has 16.8 million states, and a recording of twenty minutes has 120 thousand frames. Its distance
// from an even use is thus near 1 for any recording. The report also takes the first bits of the segment field alone.
// At 12 bits each state has many frames, and the distance there belongs to the recording.
#include "cellularum_laboro/cellularum_laboro.h"
#include "compute/instrument/sound_code/sound_code.h"
#include "memoria_operor/memoria_operor.h"

#include "../sound_file.h"
#include "../survey_files.h"

#define BINARY_FOLDER "build/audio"
#define BINARY_OUT "build/sound"
#define BINARY_FOLDER_MODE 0777u
#define BINARY_DEPTH 16u
#define BINARY_RECORDINGS 4096u
#define BINARY_WIDTHS 5u
// the bytes of one row: the seconds, the two fields, two tabs and a line end
#define BINARY_ROW 64u

typedef struct
{
    char name[SURVEY_NAME];
    char path[SURVEY_PATH];
} BinaryRecording;

// The recordings of the folder and of the folders in it. `full` is 1 where one of them passed a bound
typedef struct
{
    BinaryRecording recordings[BINARY_RECORDINGS];
    unsigned int count;
    int full;
    int there;
} BinaryList;

typedef struct
{
    const char *folder;
    unsigned int depth;
} BinaryWalk;

static const unsigned int s_widths[BINARY_WIDTHS] = {6u, 8u, 10u, 12u, 14u};
static BinaryList s_list;

static void binary_walked(const char *folder, unsigned int depth);

static int binary_sound_name(const char *name)
{
    static const char *const s_ends[] = {".mp3", ".wav", ".flac", ".m4a", ".ogg"};
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '.');
    int sound = 0;
    for (unsigned int at = 0u; (dot != EMBED_NULL) && (at < (EMBED_SIZEOF(s_ends) / EMBED_SIZEOF(s_ends[0]))); at += 1u)
    {
        sound = sound || (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = dot, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                     .other = s_ends[at], .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                                     .ci = EMBED_TRUE) == EMBED_TRUE);
    }
    return sound;
}

static void binary_heard(void *context, const char *name, int folder)
{
    const BinaryWalk *const walk = (const BinaryWalk *)context;
    char path[SURVEY_PATH];
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if (!folder && !binary_sound_name(name))
    {
        return;
    }
    if (!survey_path(walk->folder, name, path) || (!folder && (length >= SURVEY_NAME)) ||
        (s_list.count == BINARY_RECORDINGS) || (folder && (walk->depth == BINARY_DEPTH)))
    {
        s_list.full = 1;
        return;
    }
    if (folder)
    {
        binary_walked(path, walk->depth + 1u);
        return;
    }
    BinaryRecording *const recording = &s_list.recordings[s_list.count];
    (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .src = name, .dst = recording->name, .cap = SURVEY_NAME);
    (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .src = path, .dst = recording->path, .cap = SURVEY_PATH);
    s_list.count += 1u;
}

static void binary_walked(const char *folder, unsigned int depth)
{
    BinaryWalk walk = {.folder = folder, .depth = depth};
    const int there = platform_folder_listed(folder, binary_heard, &walk);
    s_list.there = (depth == 0u) ? there : s_list.there;
}

// The largest recording gives the bytes of the pool. Its samples are there one time as doubles, and one time as the
// words of its reader
unsigned long long program_pool_bytes(int count, char **words)
{
    unsigned long long most = 0ULL;
    (void)count;
    (void)words;
    binary_walked(BINARY_FOLDER, 0u);
    for (unsigned int at = 0u; at < s_list.count; at += 1u)
    {
        SoundFile sound;
        if (sound_file_sized(s_list.recordings[at].path, &sound) == SOUND_FILE_READ)
        {
            const unsigned long long samples = (unsigned long long)sound.count * (8ULL + (2ULL * sound.channels));
            const unsigned long long frames = (unsigned long long)sound.count / ((sound.rate / 100ULL) + 1ULL);
            const unsigned long long here = samples + sound_code_bytes(sound.count, sound.rate) + (frames * 128ULL);
            most = (here > most) ? here : most;
        }
    }
    return most + (1ULL << 27u);
}

static int binary_order(const void *left, const void *right)
{
    const BinaryRecording *const one = (const BinaryRecording *)left;
    const BinaryRecording *const other = (const BinaryRecording *)right;
    const int names = EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->name, .other = other->name, .bytes = SURVEY_NAME);
    return (names != 0)
               ? names
               : EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->path, .other = other->path, .bytes = SURVEY_PATH);
}

static void binary_bits_put(VerbaLinea *line, const unsigned char *bits, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_ch(line, (bits[at] != 0u) ? '1' : '0');
    }
}

// the rows of one recording into their file
static int binary_written(const char *stem, const SoundCode *code)
{
    char file[SURVEY_NAME];
    char path[SURVEY_PATH];
    VerbaLinea words = mmgr_line_over(file, SURVEY_NAME);
    mmgr_line_put(&words, stem);
    mmgr_line_put(&words, ".bits.tsv");
    int ok = mmgr_line_ok(&words);
    (void)mmgr_line_finish(&words);
    const unsigned long long room = ((unsigned long long)code->frames + 1ULL) * BINARY_ROW;
    char *const bytes = (char *)platform_cell_taken(room, SURVEY_PLACE, PLATFORM_TIER_TEMPORARY);
    ok = ok && (bytes != EMBED_NULL) && survey_path(BINARY_OUT, file, path);
    if (ok)
    {
        VerbaLinea rows = mmgr_line_over(bytes, (embed_word)room);
        mmgr_line_put(&rows, "seconds\tsegment\tprosody\n");
        for (unsigned int frame = 0u; frame < code->frames; frame += 1u)
        {
            mmgr_line_fixed(&rows, (double)frame * SOUND_CODE_HOP, 3u, 0u, EMBED_FALSE);
            mmgr_line_ch(&rows, '\t');
            binary_bits_put(&rows, &code->segment[(unsigned long long)frame * SOUND_CODE_SEGMENT], SOUND_CODE_SEGMENT);
            mmgr_line_ch(&rows, '\t');
            binary_bits_put(&rows, &code->prosody[(unsigned long long)frame * SOUND_CODE_PROSODY], SOUND_CODE_PROSODY);
            mmgr_line_ch(&rows, '\n');
        }
        const int formed = mmgr_line_ok(&rows);
        const embed_word length = mmgr_line_finish(&rows);
        ok = formed && platform_file_written(path, bytes, length);
    }
    platform_cell_released(bytes, SURVEY_PLACE);
    return ok;
}

static void binary_field_put(VerbaLinea *line, const char *label, unsigned int width, const SoundCodeUse *use)
{
    mmgr_line_put(line, "    ");
    mmgr_line_put_columns(line, label, 9u);
    mmgr_line_decimal(line, width, 1u);
    mmgr_line_put(line, " bit field, ");
    mmgr_line_decimal(line, use->states, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, 1ULL << width, 1u);
    mmgr_line_put(line, " states used, H ");
    survey_value_put(line, use->entropy, 2u, 0u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, width, 1u);
    mmgr_line_put(line, ", ");
    survey_value_put(line, use->from_even, 4u, 0u);
    mmgr_line_put(line, " from flat\n");
}

// The share of the frames on which each bit of the segment field is 1, from the lowest to the highest
static void binary_even_put(VerbaLinea *line, const SoundCode *code)
{
    double low = 1.0;
    double high = 0.0;
    for (unsigned int bit = 0u; bit < SOUND_CODE_SEGMENT; bit += 1u)
    {
        unsigned int set = 0u;
        for (unsigned int frame = 0u; frame < code->frames; frame += 1u)
        {
            set += code->segment[((unsigned long long)frame * SOUND_CODE_SEGMENT) + bit];
        }
        const double share = (double)set / (double)code->frames;
        low = (share < low) ? share : low;
        high = (share > high) ? share : high;
    }
    mmgr_line_put(line, "    each segment bit is set on ");
    survey_value_put(line, low, 3u, 0u);
    mmgr_line_put(line, " to ");
    survey_value_put(line, high, 3u, 0u);
    mmgr_line_put(line, " of frames\n");
}

static void binary_width_put(VerbaLinea *line, unsigned int width, unsigned int frames, const SoundCodeUse *use)
{
    const double states = (double)(1ULL << width);
    mmgr_line_put(line, "      segment at ");
    survey_value_right_put(line, (double)width, 0u, 2u);
    mmgr_line_put(line, " bits, ");
    survey_value_right_put(line, (double)use->states, 0u, 5u);
    mmgr_line_put(line, " of ");
    survey_value_right_put(line, states, 0u, 6u);
    mmgr_line_put(line, " states, ");
    survey_value_right_put(line, (double)frames / states, 1u, 5u);
    mmgr_line_put(line, " frames a state, H ");
    survey_value_right_put(line, use->entropy, 2u, 5u);
    mmgr_line_put(line, ", ");
    survey_value_put(line, use->from_even, 4u, 0u);
    mmgr_line_put(line, " from flat\n");
}

static int binary_report_put(VerbaLinea *line, const SoundCode *code)
{
    SoundCodeUse use;
    unsigned int *const room = (unsigned int *)platform_cell_taken(2ULL * code->frames * EMBED_SIZEOF(unsigned int),
                                                                   SURVEY_PLACE, PLATFORM_TIER_TEMPORARY);
    if (room == EMBED_NULL)
    {
        return 0;
    }
    sound_code_use(code->segment, code->frames, SOUND_CODE_SEGMENT, SOUND_CODE_SEGMENT, room, &use);
    binary_field_put(line, "segment", SOUND_CODE_SEGMENT, &use);
    sound_code_use(code->prosody, code->frames, SOUND_CODE_PROSODY, SOUND_CODE_PROSODY, room, &use);
    binary_field_put(line, "prosody", SOUND_CODE_PROSODY, &use);
    binary_even_put(line, code);
    for (unsigned int at = 0u; at < BINARY_WIDTHS; at += 1u)
    {
        sound_code_use(code->segment, code->frames, SOUND_CODE_SEGMENT, s_widths[at], room, &use);
        binary_width_put(line, s_widths[at], code->frames, &use);
    }
    platform_cell_released(room, SURVEY_PLACE);
    return 1;
}

// One recording. 1, or 0 with a line that says why it has no fields
static int binary_recording(VerbaLinea *line, const BinaryRecording *recording, const char *stem)
{
    SoundFile sound;
    SoundCode code = {.place = SURVEY_PLACE};
    const SoundFileAnswer sized = sound_file_sized(recording->path, &sound);
    double *const samples =
        (sized == SOUND_FILE_READ)
            ? (double *)platform_cell_taken(((unsigned long long)sound.count + 1ULL) * EMBED_SIZEOF(double),
                                            SURVEY_PLACE, PLATFORM_TIER_TEMPORARY)
            : EMBED_NULL;
    int ok =
        (samples != EMBED_NULL) && (sound_file_read(recording->path, SURVEY_PLACE, &sound, samples) == SOUND_FILE_READ);
    mmgr_line_put(line, "  ");
    mmgr_line_put(line, stem);
    mmgr_line_ch(line, '\n');
    if (!ok)
    {
        mmgr_line_put(line, "    no samples: the program reads WAV, MP3 and Ogg Vorbis\n");
    }
    const SoundCodeAnswer answer =
        ok ? sound_code_made(samples, sound.count, sound.rate, EMBED_NULL, SURVEY_PLACE, &code) : SOUND_CODE_SHORT;
    platform_cell_released(samples, SURVEY_PLACE);
    if (ok)
    {
        mmgr_line_put(line, "    ");
        mmgr_line_decimal(line, sound.rate, 1u);
        mmgr_line_put(line, " Hz, ");
        survey_value_put(line, (double)sound.count / (double)sound.rate, 1u, 0u);
        mmgr_line_put(line, " s, ");
        mmgr_line_decimal(line, code.frames, 1u);
        mmgr_line_put(line, " frames\n");
        ok = (answer == SOUND_CODE_MADE) && binary_written(stem, &code) && binary_report_put(line, &code);
        mmgr_line_put(line, ok ? "" : "    no fields: it is shorter than a window, or the pool has no room\n");
    }
    sound_code_released(&code);
    return ok;
}

static int binary_wanted(int argc, char **argv, const char *stem)
{
    int wanted = argc < 2;
    for (int at = 1; at < argc; at += 1)
    {
        wanted = wanted || survey_same(argv[at], stem);
    }
    return wanted;
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    unsigned int done = 0u;
    if (!s_list.there)
    {
        mmgr_line_put(line, "  no build/audio. There is nothing to read.\n"
                            "  Put recordings there: WAV, MP3 or Ogg Vorbis.\n");
        return 1;
    }
    BinaryRecording *const spare = (BinaryRecording *)platform_cell_taken(((unsigned long long)s_list.count + 1ULL) *
                                                                              EMBED_SIZEOF(BinaryRecording),
                                                                          SURVEY_PLACE, PLATFORM_TIER_TEMPORARY);
    if (s_list.full || (spare == EMBED_NULL) || !platform_folders_made(BINARY_OUT, BINARY_FOLDER_MODE))
    {
        platform_cell_released(spare, SURVEY_PLACE);
        mmgr_line_put(line,
                      "  a name or the count of the recordings is past its bound, or no folder at " BINARY_OUT "\n");
        return 1;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = s_list.recordings, .bytes = EMBED_SIZEOF(BinaryRecording),
                     .scratch = spare, .count = (embed_word)s_list.count, .order = binary_order);
    platform_cell_released(spare, SURVEY_PLACE);
    for (unsigned int at = 0u; at < s_list.count; at += 1u)
    {
        char stem[SURVEY_NAME] = {0};
        const char *const name = s_list.recordings[at].name;
        const char *const dot =
            EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = SURVEY_NAME, .byte = '.');
        // Explicit cast of a distance inside the name
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = stem, .src = name, .bytes = (embed_word)(dot - name));
        if (binary_wanted(argc, argv, stem))
        {
            done += binary_recording(line, &s_list.recordings[at], stem) ? 1u : 0u;
        }
    }
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, done, 1u);
    mmgr_line_put(line, " recordings written to " BINARY_OUT "\n");
    return (done != 0u) ? 0 : 1;
}
