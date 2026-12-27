// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sound_file_test.c: the check of the sound files of MP3 and OGG. Each sample file of sound_samples.h has one tone
// between two silences. Its decoder gives the rate, the channels and the count of the samples that went in, and the
// tone stands at its place. The gap between the samples and the tone is small.
//
// The read of a sound file takes each of them at the rate of the mixer. It gives back each cell that it takes. A cut
// file reads or refuses, and a text of another format refuses
#include "../../../../../../includes/base/arith/arith.h"
#include "../../../../../../includes/codecs/base64/base64.h"
#include "../../../../../../includes/formats/mp3/mp3.h"
#include "../../../../../../includes/formats/ogg/ogg.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/sound_file.h"
#include "../../../ui/cli/cli_check.h"
#include "sound_samples.h"

#define CHECK_PI 3.14159265358979323846
// the bytes of a sample file, and the samples that it gives, at most
#define CHECK_FILE 8192u
#define CHECK_SAMPLES 32768u
// the cell of a decoder, whose largest sample file takes under 2 MiB
#define CHECK_CELL (2u << 20u)

static char s_root[PATH_MAX_LEN];
static unsigned char s_file[CHECK_FILE];
static embed_i16 s_samples[CHECK_SAMPLES];
static double s_cell[CHECK_CELL / EMBED_SIZEOF(double)];

// a sample file: its name, its text, the sound that went in, and the most that its error can be of the tone
typedef struct
{
    const char *name;
    const char *text;
    unsigned long long bytes;
    int is_ogg;
    unsigned int rate;
    unsigned int channels;
    double error;
} CheckSound;

static const CheckSound s_sounds[4] = {
    {"stereo.mp3", s_sample_mp3_stereo, EMBED_SIZEOF(s_sample_mp3_stereo) - 1u, 0, 44100u, 2u, 0.08},
    {"mono.mp3", s_sample_mp3_mono, EMBED_SIZEOF(s_sample_mp3_mono) - 1u, 0, 16000u, 1u, 0.08},
    {"stereo.ogg", s_sample_ogg_stereo, EMBED_SIZEOF(s_sample_ogg_stereo) - 1u, 1, 44100u, 2u, 0.10},
    {"mono.ogg", s_sample_ogg_mono, EMBED_SIZEOF(s_sample_ogg_mono) - 1u, 1, 8000u, 1u, 0.06}};

// the bytes of the sample file `sound` into s_file, their count the answer
static unsigned int file_made(const CheckSound *sound)
{
    const EngineBytesRequest decode = {
        .in = (const unsigned char *)sound->text, .in_bytes = sound->bytes, .out = s_file, .out_capacity = CHECK_FILE};
    const long long bytes = base64_decode(&decode);
    // the cell has CHECK_FILE bytes
    return (bytes > 0) ? (unsigned int)bytes : 0u;
}

// The error of the `count` samples of the channel `channel` of `channels` at `samples`, as a share of the tone. The
// tone has `turns` a second at the size `size`
static double error_of(const embed_i16 *samples, unsigned int count, unsigned int channels, unsigned int channel,
                       unsigned int rate, double turns, double size)
{
    double gaps = 0.0;
    double tone = 0.0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const double time = (double)at / (double)rate;
        const int sounds = (time >= 0.1) && (time <= 0.2);
        const double value = sounds ? (size * arith_sin(2.0 * CHECK_PI * turns * time)) : 0.0;
        const double gap = ((double)samples[(at * channels) + channel] / 32768.0) - value;
        gaps += gap * gap;
        tone += value * value;
    }

    return arith_root(gaps / tone);
}

// the samples of the `length` bytes at s_file through the decoder of `sound`: the answer of its reads
static unsigned int decoded(const CheckSound *sound, unsigned int length, Mp3Sound *out)
{
    if (sound->is_ogg)
    {
        OggSound counted = {0};
        unsigned int answer =
            EMBED_CALL(ogg.counted, OggCfg, .text = s_file, .length = length, .sound_out = &counted, .cell = s_cell);
        *out = (Mp3Sound){.rate = counted.rate, .channels = counted.channels, .count = counted.count};
        const int fits = (counted.cell <= CHECK_CELL) && ((counted.count * counted.channels) <= CHECK_SAMPLES);
        answer = fits ? answer : OGG_LARGE;
        return (answer == OGG_READ)
                   ? EMBED_CALL(ogg.read, OggCfg, .text = s_file, .length = length, .samples = s_samples,
                                .count = counted.count, .cell = s_cell, .cell_bytes = counted.cell)
                   : answer;
    }
    const unsigned int answer = EMBED_CALL(mp3.counted, Mp3Cfg, .text = s_file, .length = length, .sound_out = out);
    const int fits = (out->count * out->channels) <= CHECK_SAMPLES;
    return ((answer == MP3_READ) && fits) ? EMBED_CALL(mp3.read, Mp3Cfg, .text = s_file, .length = length,
                                                       .samples = s_samples, .count = out->count, .cell = s_cell)
                                          : answer;
}

static void decoders_checked(void)
{
    for (unsigned int own = 0u; own < 4u; own += 1u)
    {
        const CheckSound *const sound = &s_sounds[own];
        const unsigned int length = file_made(sound);
        Mp3Sound out = {0};
        const unsigned int answer = decoded(sound, length, &out);
        cli_check((answer == MP3_READ) && (out.rate == sound->rate) && (out.channels == sound->channels) &&
                      (out.count == (sound->rate / 4u)),
                  "a decoder gives the rate, the channels and the count of the samples that went in");
        const double left = error_of(s_samples, out.count, out.channels, 0u, sound->rate, 440.0, 0.5);
        const double right =
            (sound->channels == 2u) ? error_of(s_samples, out.count, 2u, 1u, sound->rate, 880.0, 0.25) : 0.0;
        cli_check((left < sound->error) && (right < sound->error),
                  "the samples of a decoder give the tone at its place, between its two silences");
    }
}

static void path_of(const char *relative, char *path)
{
    VerbaLinea line = mmgr_line_over(path, PATH_MAX_LEN);
    mmgr_line_put(&line, s_root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, relative);
    (void)mmgr_line_finish(&line);
}

static void files_checked(void)
{
    char path[PATH_MAX_LEN];
    for (unsigned int own = 0u; own < 4u; own += 1u)
    {
        const CheckSound *const sound = &s_sounds[own];
        const unsigned int length = file_made(sound);
        path_of(sound->name, path);
        (void)platform_file_written(path, s_file, length);
        const unsigned long long before = mmgr_owner_in_use(g_view_owner);
        AudioSound out = {0};
        void *cell = EMBED_NULL;
        const unsigned int answer = EMBED_CALL(reddo2d_sound_file.read, Reddo2dSoundFileCfg, .path = path,
                                               .sound_out = &out, .cell_out = &cell, .owner = g_view_owner);
        const int read = (answer == REDDO2D_READ) && (cell != EMBED_NULL);
        const double left = read ? error_of(out.frames, out.count, 2u, 0u, AUDIO_RATE, 440.0, 0.5) : 1.0;
        const double turns = (sound->channels == 2u) ? 880.0 : 440.0;
        const double size = (sound->channels == 2u) ? 0.25 : 0.5;
        const double right = read ? error_of(out.frames, out.count, 2u, 1u, AUDIO_RATE, turns, size) : 1.0;
        // the resample of the mixer draws a straight line between two samples, which takes some of the tone
        cli_check(read && (left < (sound->error + 0.03)) && (right < (sound->error + 0.03)),
                  "a sound file of MP3 or OGG reads as a sound of the mixer, and one channel goes to both");
        if (cell != EMBED_NULL)
        {
            g_platform_guard->buf_release(cell, g_view_owner);
        }
        cli_check(mmgr_owner_in_use(g_view_owner) == before, "a read of a sound file gives back each other cell");
    }
}

static void refusals_checked(void)
{
    char path[PATH_MAX_LEN];
    path_of("broken", path);
    int fine = 1;
    for (unsigned int own = 0u; own < 4u; own += 1u)
    {
        const CheckSound *const sound = &s_sounds[own];
        const unsigned int length = file_made(sound);
        for (unsigned int cut = 0u; cut < length; cut += 97u)
        {
            Mp3Sound out = {0};
            const unsigned int answer = decoded(sound, cut, &out);
            fine = fine && ((answer == MP3_NOT) || ((answer == MP3_READ) && (out.count <= (sound->rate / 3u))));
        }
    }
    cli_check(fine, "a file that a cut shortens reads what it has, or refuses");
    static const char *const s_texts[3] = {"", "OggS", "this text is no sound"};
    static const unsigned int s_lengths[3] = {0u, 4u, 21u};
    int refused = 1;
    for (unsigned int own = 0u; own < 3u; own += 1u)
    {
        (void)platform_file_written(path, s_texts[own], s_lengths[own]);
        AudioSound out = {0};
        void *cell = EMBED_NULL;
        const unsigned int answer = EMBED_CALL(reddo2d_sound_file.read, Reddo2dSoundFileCfg, .path = path,
                                               .sound_out = &out, .cell_out = &cell, .owner = g_view_owner);
        refused = refused && (answer == REDDO2D_SOUND_FORMAT) && (cell == EMBED_NULL);
    }
    cli_check(refused, "a text of no sound format refuses, and gives no cell");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check_folder("sound_file", s_root);
    decoders_checked();
    files_checked();
    refusals_checked();
    return cli_on_check();
}
