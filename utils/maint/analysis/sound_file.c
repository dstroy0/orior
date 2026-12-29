// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// sound_file.c: the form of a file by its first bytes, the parts of a WAV, and the mean of the channels
#include "sound_file.h"

#include "formats/mp3/mp3.h"
#include "formats/ogg/ogg.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

// the head of a WAV, and that of one of its parts
#define FILE_WAVE_HEAD 12ULL
#define FILE_PART_HEAD 8ULL
#define FILE_FORMAT_LEAST 16ULL
#define FILE_PCM 1u
#define FILE_FLOAT 3u
#define FILE_EXTENDED 0xFFFEu
#define FILE_WORD 32768.0

typedef enum
{
    FILE_OTHER,
    FILE_WAVE,
    FILE_OGG,
    FILE_MP3
} FileKind;

// a WAV by its two parts: how a sample is, and where the samples are
typedef struct
{
    unsigned int form;
    unsigned int bits;
    unsigned int block;
    unsigned long long data;
    unsigned long long bytes;
} FileWave;

static unsigned int file_number(const unsigned char *bytes, unsigned int count)
{
    unsigned int number = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        number |= (unsigned int)bytes[at] << (8u * at);
    }
    return number;
}

static int file_named(const unsigned char *bytes, const char *name)
{
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = bytes, .other = name, .bytes = 4u) == 0;
}

static FileKind file_kind(const unsigned char *bytes, unsigned long long size)
{
    if (size < FILE_WAVE_HEAD)
    {
        return FILE_OTHER;
    }
    if (file_named(bytes, "RIFF") && file_named(&bytes[8], "WAVE"))
    {
        return FILE_WAVE;
    }
    if (file_named(bytes, "OggS"))
    {
        return FILE_OGG;
    }
    // a tag before the first frame, or the eleven bits that start one
    const int tag = (bytes[0] == 'I') && (bytes[1] == 'D') && (bytes[2] == '3');
    return (tag || ((bytes[0] == 0xFFu) && ((bytes[1] & 0xE0u) == 0xE0u))) ? FILE_MP3 : FILE_OTHER;
}

// the parts of a WAV. 1, or 0 where one of the two is not there or where a sample is in another form
static int file_wave(const unsigned char *bytes, unsigned long long size, FileWave *wave, SoundFile *sound)
{
    unsigned long long at = FILE_WAVE_HEAD;
    *wave = (FileWave){0};
    while ((at + FILE_PART_HEAD) <= size)
    {
        const unsigned char *const part = &bytes[at];
        const unsigned long long length = file_number(&part[4], 4u);
        const unsigned long long left = size - at - FILE_PART_HEAD;
        if (file_named(part, "fmt ") && (length >= FILE_FORMAT_LEAST) && (length <= left))
        {
            wave->form = file_number(&part[8], 2u);
            sound->channels = file_number(&part[10], 2u);
            sound->rate = file_number(&part[12], 4u);
            wave->block = file_number(&part[20], 2u);
            wave->bits = file_number(&part[22], 2u);
            // an extended form has its true one 24 bytes on
            wave->form = ((wave->form == FILE_EXTENDED) && (length >= 26ULL)) ? file_number(&part[32], 2u) : wave->form;
        }
        if (file_named(part, "data") && (wave->data == 0ULL))
        {
            wave->data = at + FILE_PART_HEAD;
            wave->bytes = (length < left) ? length : left;
        }
        // a part of an odd length has one byte more after it
        at += FILE_PART_HEAD + length + (length & 1ULL);
    }
    const int whole = (wave->form == FILE_PCM) &&
                      ((wave->bits == 8u) || (wave->bits == 16u) || (wave->bits == 24u) || (wave->bits == 32u));
    const int real = (wave->form == FILE_FLOAT) && ((wave->bits == 32u) || (wave->bits == 64u));
    const int ok = (whole || real) && (wave->data != 0ULL) && (sound->channels != 0u) && (sound->rate != 0u) &&
                   (wave->block == (sound->channels * (wave->bits / 8u))) &&
                   ((wave->bytes / wave->block) <= 0xFFFFFFFFULL);
    // Explicit cast of a count that the line above bounds
    sound->count = ok ? (unsigned int)(wave->bytes / wave->block) : 0u;
    return ok;
}

static double file_sample(const FileWave *wave, const unsigned char *bytes)
{
    if (wave->form == FILE_FLOAT)
    {
        float single = 0.0f;
        double number = 0.0;
        if (wave->bits == 32u)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &single, .src = bytes, .bytes = EMBED_SIZEOF(float));
            return (double)single;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &number, .src = bytes, .bytes = EMBED_SIZEOF(double));
        return number;
    }
    if (wave->bits == 8u)
    {
        // 8 bits have their middle at 128, and the others have a sign
        return ((double)bytes[0] - 128.0) / 128.0;
    }
    // the bytes go to the top of a word of 32 bits, whose sign is then that of the sample
    const unsigned int word = file_number(bytes, wave->bits / 8u) << (32u - wave->bits);
    // Explicit cast of a word with a sign bit to the number that it is
    return (double)(embed_i32)word / 2147483648.0;
}

static SoundFileAnswer file_packed_sized(FileKind kind, const unsigned char *bytes, unsigned int size, SoundFile *sound)
{
    // the two readers count in a cell of their own, and this call runs before the pool is there
    static double s_cell[OGG_COUNT_BYTES / EMBED_SIZEOF(double)];
    Mp3Sound music = {0};
    OggSound vorbis = {0};
    if (kind == FILE_MP3)
    {
        const Mp3Cfg count = {.text = bytes, .length = size, .sound_out = &music, .cell = s_cell};
        const int ok = mp3.counted(&count) == MP3_READ;
        *sound = (SoundFile){.rate = music.rate, .channels = music.channels, .count = music.count};
        return ok ? SOUND_FILE_READ : SOUND_FILE_UNREAD;
    }
    const OggCfg count = {
        .text = bytes, .length = size, .sound_out = &vorbis, .cell = s_cell, .cell_bytes = OGG_COUNT_BYTES};
    const int ok = ogg.counted(&count) == OGG_READ;
    *sound = (SoundFile){.rate = vorbis.rate, .channels = vorbis.channels, .count = vorbis.count};
    return ok ? SOUND_FILE_READ : SOUND_FILE_UNREAD;
}

SoundFileAnswer sound_file_sized(const char *path, SoundFile *sound)
{
    unsigned long long size = 0ULL;
    FileWave wave;
    *sound = (SoundFile){0};
    const unsigned char *const bytes = platform_file_mapped(path, &size);
    if (bytes == EMBED_NULL)
    {
        return SOUND_FILE_UNREAD;
    }
    const FileKind kind = file_kind(bytes, size);
    SoundFileAnswer answer = SOUND_FILE_UNREAD;
    if (kind == FILE_WAVE)
    {
        answer = file_wave(bytes, size, &wave, sound) ? SOUND_FILE_READ : SOUND_FILE_UNREAD;
    }
    else if ((kind != FILE_OTHER) && (size <= 0xFFFFFFFFULL))
    {
        // Explicit cast of a size that the line above bounds
        answer = file_packed_sized(kind, bytes, (unsigned int)size, sound);
    }
    platform_file_unmapped(bytes, size);
    return answer;
}

// an MP3 or an Ogg through its reader into samples of 16 bits, and their means
static SoundFileAnswer file_packed_read(FileKind kind, const unsigned char *bytes, unsigned int size,
                                        unsigned int place, const SoundFile *sound, double *samples)
{
    const unsigned long long values = (unsigned long long)sound->count * sound->channels;
    embed_i16 *const words =
        (embed_i16 *)platform_cell_taken((values + 1ULL) * EMBED_SIZEOF(embed_i16), place, PLATFORM_TIER_TEMPORARY);
    unsigned int cell_bytes = MP3_CELL_BYTES;
    if (kind == FILE_OGG)
    {
        cell_bytes = OGG_READ_BYTES;
    }
    void *const cell = platform_cell_taken(cell_bytes, place, PLATFORM_TIER_TEMPORARY);
    SoundFileAnswer answer = ((words != EMBED_NULL) && (cell != EMBED_NULL)) ? SOUND_FILE_UNREAD : SOUND_FILE_NO_ROOM;
    if (answer == SOUND_FILE_UNREAD)
    {
        const Mp3Cfg music = {.text = bytes, .length = size, .samples = words, .count = sound->count, .cell = cell};
        const OggCfg vorbis = {.text = bytes,
                               .length = size,
                               .samples = words,
                               .count = sound->count,
                               .cell = cell,
                               .cell_bytes = cell_bytes};
        const int ok = (kind == FILE_MP3) ? (mp3.read(&music) == MP3_READ) : (ogg.read(&vorbis) == OGG_READ);
        answer = ok ? SOUND_FILE_READ : SOUND_FILE_UNREAD;
    }
    for (unsigned int at = 0u; (answer == SOUND_FILE_READ) && (at < sound->count); at += 1u)
    {
        double sum = 0.0;
        for (unsigned int channel = 0u; channel < sound->channels; channel += 1u)
        {
            sum += (double)words[((unsigned long long)at * sound->channels) + channel] / FILE_WORD;
        }
        samples[at] = sum / (double)sound->channels;
    }
    platform_cell_released(cell, place);
    platform_cell_released(words, place);
    return answer;
}

SoundFileAnswer sound_file_read(const char *path, unsigned int place, const SoundFile *sound, double *samples)
{
    unsigned long long size = 0ULL;
    FileWave wave;
    SoundFile found = {0};
    SoundFileAnswer answer = SOUND_FILE_UNREAD;
    const unsigned char *const bytes = platform_file_mapped(path, &size);
    if (bytes == EMBED_NULL)
    {
        return SOUND_FILE_UNREAD;
    }
    const FileKind kind = file_kind(bytes, size);
    if ((kind == FILE_WAVE) && file_wave(bytes, size, &wave, &found) && (found.count == sound->count))
    {
        const unsigned int wide = wave.bits / 8u;
        for (unsigned int at = 0u; at < found.count; at += 1u)
        {
            const unsigned char *const block = &bytes[wave.data + ((unsigned long long)at * wave.block)];
            double sum = 0.0;
            for (unsigned int channel = 0u; channel < found.channels; channel += 1u)
            {
                sum += file_sample(&wave, &block[channel * wide]);
            }
            samples[at] = sum / (double)found.channels;
        }
        answer = SOUND_FILE_READ;
    }
    else if ((kind == FILE_MP3) || (kind == FILE_OGG))
    {
        // Explicit cast of a size that sound_file_sized bounded
        answer = file_packed_read(kind, bytes, (unsigned int)size, place, sound, samples);
    }
    platform_file_unmapped(bytes, size);
    return answer;
}
