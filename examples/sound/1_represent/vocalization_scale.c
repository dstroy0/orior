// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: SND-1-001
//
// The same recordings at three scales. The scale of one sample answers a different question.
//
//   Usage:  examples/sound/build_sound.sh vocalization_scale corpus.sym [more.sym ...]
//
// A corpus is a recording at 8 kHz with one byte for each sample. A unit of the song of a whale is one to three seconds
// long, and the howl of a wolf is also seconds long. A statistic on the gaps between rare amplitudes at 8 kHz is thus
// all inside one call. It does not measure the order of the calls.
//
// The envelope has one symbol for each block of samples: the root of the mean squared distance from the middle. The
// blocks here are 10 ms and 50 ms long. Neither of the two is the true scale of a unit, and that one needs recordings
// tens of minutes long.
//
// Another cause can give the same numbers, and this program does not keep it out. The call of a bird stops and starts,
// and a person who reads aloud does not stop. A recording with silence in it has rare amplitudes in groups for that
// reason alone. A test for that needs calls with known ends.
#include "base/arith/arith.h"
#include "platform/platform.h"

#include "../../any_corpus/byte_corpus.h"

#define VOCAL_PLACE platform_place_g_program_owner
#define VOCAL_RATE 8000u
#define VOCAL_BLOCKS 2u
#define VOCAL_MIDDLE 128
// the fewest samples of a recording, and the fewest symbols of an envelope
#define VOCAL_SAMPLES_LEAST 100000u
#define VOCAL_MARKS_LEAST 2000u
// the levels of an envelope above the lowest one
#define VOCAL_LEVELS 254u
#define VOCAL_NAME_COLUMNS 26u
#define VOCAL_COLUMNS 11u

static const unsigned int s_blocks[VOCAL_BLOCKS] = {80u, 400u};

// The words of the command give the bytes of each corpus. A symbol is a word of four bytes, and a drawn order is as
// large
unsigned long long program_pool_bytes(int count, char **words)
{
    unsigned long long most = 0ULL;
    for (int at = 1; at < count; at += 1)
    {
        unsigned long long bytes = 0ULL;
        most = (platform_file_size(words[at], &bytes) && (bytes > most)) ? bytes : most;
    }
    return (most * 16ULL) + (1ULL << 24u);
}

// The envelope of a recording into `marks`, with its lowest level at 1 and its highest at 255. A recording with one
// level has no range, and its levels stay as they are. The answer is how many blocks it has
static unsigned int vocal_envelope(const ByteCorpus *corpus, unsigned int block, unsigned int *marks)
{
    const unsigned int count = corpus->count / block;
    unsigned int low = BYTE_CORPUS_WIDTH;
    unsigned int high = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        long long total = 0LL;
        for (unsigned int sample = at * block; sample < ((at + 1u) * block); sample += 1u)
        {
            // Explicit cast of a symbol below 256
            const long long apart = (int)corpus->symbols[sample] - VOCAL_MIDDLE;
            total += apart * apart;
        }
        // Explicit cast of a root of at most 128, with its fraction cut
        marks[at] = (unsigned int)arith_root((double)total / (double)block);
        low = (marks[at] < low) ? marks[at] : low;
        high = (marks[at] > high) ? marks[at] : high;
    }
    for (unsigned int at = 0u; (high > low) && (at < count); at += 1u)
    {
        marks[at] = 1u + ((VOCAL_LEVELS * (marks[at] - low)) / (high - low));
    }
    return count;
}

// the rare half of a row of symbols against its drawn order, or the words for a row that has none
static void vocal_rare_put(VerbaLinea *line, const unsigned int *symbols, unsigned int count, unsigned int *room,
                           const char *none)
{
    ByteCorpusHalves halves;
    char cell[32];
    VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
    if (byte_corpus_against_null(symbols, count, room, &halves))
    {
        mmgr_line_fixed(&words, halves.tail, 4u, 0u, EMBED_FALSE);
    }
    else
    {
        mmgr_line_put(&words, none);
    }
    (void)mmgr_line_finish(&words);
    mmgr_line_put_columns(line, cell, VOCAL_COLUMNS);
}

static void vocal_row_put(VerbaLinea *line, const char *path, const ByteCorpus *corpus, unsigned int *marks,
                          unsigned int *room)
{
    char name[BYTE_CORPUS_NAME];
    byte_corpus_name(path, 1, name);
    mmgr_line_put(line, "  ");
    byte_corpus_name_put(line, name, VOCAL_NAME_COLUMNS);
    if (corpus->count < VOCAL_SAMPLES_LEAST)
    {
        mmgr_line_decimal(line, corpus->count, 1u);
        mmgr_line_put(line, " samples, too few\n");
        return;
    }
    vocal_rare_put(line, corpus->symbols, corpus->count, room, "none");
    mmgr_line_ch(line, ' ');
    for (unsigned int at = 0u; at < VOCAL_BLOCKS; at += 1u)
    {
        const unsigned int count = vocal_envelope(corpus, s_blocks[at], marks);
        mmgr_line_put(line, (at != 0u) ? "  " : "");
        // a row below the fewest symbols has no uses to count, and it says that it has few symbols
        vocal_rare_put(line, marks, (count >= VOCAL_MARKS_LEAST) ? count : 0u, room, "few symbols");
    }
    mmgr_line_ch(line, '\n');
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    if (argc < 2)
    {
        mmgr_line_put(line, "usage: vocalization_scale corpus.sym [more.sym ...]\n");
        return 1;
    }
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, "recording", VOCAL_NAME_COLUMNS + 1u);
    mmgr_line_put_columns(line, "at samples", VOCAL_COLUMNS + 1u);
    for (unsigned int at = 0u; at < VOCAL_BLOCKS; at += 1u)
    {
        mmgr_line_put(line, (at != 0u) ? "  at " : "at ");
        mmgr_line_decimal(line, (s_blocks[at] * 1000u) / VOCAL_RATE, 1u);
        mmgr_line_put(line, " ms");
    }
    mmgr_line_ch(line, '\n');
    for (int at = 1; at < argc; at += 1)
    {
        ByteCorpus corpus;
        if (byte_corpus_read(argv[at], 0u, VOCAL_PLACE, &corpus) == BYTE_CORPUS_READ)
        {
            const unsigned long long bytes = ((unsigned long long)corpus.count + 1ULL) * EMBED_SIZEOF(unsigned int);
            unsigned int *const room = (unsigned int *)platform_cell_taken(bytes, VOCAL_PLACE, PLATFORM_TIER_TEMPORARY);
            unsigned int *const marks =
                (unsigned int *)platform_cell_taken(bytes / s_blocks[0], VOCAL_PLACE, PLATFORM_TIER_TEMPORARY);
            if ((room == EMBED_NULL) || (marks == EMBED_NULL))
            {
                mmgr_line_put(line, "  the pool has no room for a recording\n");
                return 1;
            }
            vocal_row_put(line, argv[at], &corpus, marks, room);
            platform_cell_released(marks, VOCAL_PLACE);
            platform_cell_released(room, VOCAL_PLACE);
            byte_corpus_released(&corpus);
        }
    }
    mmgr_line_put(line, "\n  the envelope leaves few distinct levels. The rare half out there is a\n"
                        "  handful of symbols and those figures are thin. The agreement of separate\n"
                        "  populations is the strongest thing about the result and the symbol count\n"
                        "  is the weakest\n");
    return 0;
}
