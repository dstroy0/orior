// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// sift_counts.c: the counts and the distances of the sift for a Python script, one request after another.
//
//     utils/maint/analysis/build_analysis.sh sift_counts
//
// The Python modules beside this file start the program (orior.py). A request is five words on the input, and its bytes
// come after them. The answer is one record on the output, and a curve has one more record for each step. The program
// ends at the end of its input.
//
// A body is the counts of the pairs of bytes of some texts (byte_pairs.h). The program keeps it under a number that
// the caller chooses. Texts go in as their count, the length of each one, and then their bytes with nothing between.
#include "compute/instrument/byte_pairs/byte_pairs.h"
#include "compute/instrument/english_sift/english_sift.h"
#include "compute/instrument/interlinear_gloss/interlinear_gloss.h"
#include "compute/instrument/text_corpus/text_corpus.h"
#include "platform/platform.h"

#define SIFT_PLACE platform_place_g_program_owner
// the most bodies at one time, the most steps of a curve, and the bytes of the pool past the bodies
#define SIFT_BODIES 2048u
#define SIFT_STEPS 64u
#define SIFT_ROOM (1ULL << 28u)
// the words of a cell and its count in the bytes of a request
#define SIFT_CELL_WORDS 2u

// the work of a request. orior.py has the same numbers
typedef enum
{
    SIFT_CLEARED = 1, // the body gives back its counts
    SIFT_TEXTS,       // the pairs of the texts go into the body
    SIFT_CELLS,       // cells and their counts go into the body
    SIFT_JOINED,      // `number` times the counts of the other body go into the body
    SIFT_FILE,        // the lines of the file at the path go into the body
    SIFT_MARKED,      // the English spans of the marked file at the path go into the body
    SIFT_NUMBERS,     // the pairs, the support and the entropy of the body
    SIFT_DISTANCE,    // the body to the other body
    SIFT_SURPRISE,    // the bits for each pair of a text by the body
    SIFT_SELF,        // the texts against themselves
    SIFT_CURVE,       // the texts at `number` even parts
    SIFT_WRITING,     // 1 where a text is in letters
    SIFT_SIDE,        // which of the two bodies a text is nearer to
    SIFT_GLOSSES      // the glossed examples of the volume at the path
} SiftWork;

typedef struct
{
    unsigned int work;
    unsigned int body;
    unsigned int other;
    unsigned int number;
    unsigned int bytes;
} SiftRequest;

typedef struct
{
    unsigned int done;
    unsigned int count;
    unsigned int support;
    unsigned int side;
    unsigned long long pairs;
    double number;
    double entropy;
} SiftAnswer;

// the bytes of a request, its texts in them, and the steps of its curve
typedef struct
{
    const unsigned char *bytes;
    BytePairsText *texts;
    unsigned int count;
    BytePairsStep steps[SIFT_STEPS];
} SiftInput;

static BytePairs *s_bodies[SIFT_BODIES];
static BytePairs s_room[3];

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return (SIFT_BODIES * platform_cell_bytes(EMBED_SIZEOF(BytePairs))) + SIFT_ROOM;
}

// The body of a number, and a new one with no pair where the number has none. EMBED_NULL where the number is past the
// bound or the pool cannot meet the cell
static BytePairs *sift_body(unsigned int at)
{
    if (at >= SIFT_BODIES)
    {
        return EMBED_NULL;
    }
    if (s_bodies[at] == EMBED_NULL)
    {
        // a body outlasts the request that made it, and the caller gives it back: the persistent tier
        s_bodies[at] =
            (BytePairs *)platform_cell_cleared(1ULL, EMBED_SIZEOF(BytePairs), SIFT_PLACE, PLATFORM_TIER_PERSISTENT);
    }
    return s_bodies[at];
}

// The texts in the bytes of a request, into a cell at their count. 0 where the lengths do not agree with the bytes
static int sift_texts(const SiftRequest *request, SiftInput *input)
{
    // The cell of the bytes starts at a word, and the lengths are its first words
    const unsigned int *const words = (const unsigned int *)(const void *)input->bytes;
    const unsigned long long count = (request->bytes >= EMBED_SIZEOF(unsigned int)) ? words[0] : 0ULL;
    unsigned long long at = (count + 1ULL) * EMBED_SIZEOF(unsigned int);
    if (at > request->bytes)
    {
        return 0;
    }
    input->texts = (BytePairsText *)platform_cell_taken((count + 1ULL) * EMBED_SIZEOF(BytePairsText), SIFT_PLACE,
                                                        PLATFORM_TIER_TEMPORARY);
    if (input->texts == EMBED_NULL)
    {
        return 0;
    }
    for (unsigned int one = 0u; one < count; one += 1u)
    {
        const unsigned int length = words[one + 1u];
        if ((at + length) > request->bytes)
        {
            return 0;
        }
        input->texts[one] = (BytePairsText){.bytes = &input->bytes[at], .length = length};
        at += length;
    }
    // Explicit cast of a count below the bytes of a request
    input->count = (unsigned int)count;
    return 1;
}

static int sift_cells(BytePairs *body, const SiftRequest *request, const SiftInput *input)
{
    const unsigned int *const words = (const unsigned int *)(const void *)input->bytes;
    const unsigned int count = request->bytes / (SIFT_CELL_WORDS * (unsigned int)EMBED_SIZEOF(unsigned int));
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int cell = words[at * SIFT_CELL_WORDS];
        const unsigned int seen = words[(at * SIFT_CELL_WORDS) + 1u];
        if ((cell >= BYTE_PAIRS_CELLS) || (seen > (0xFFFFFFFFu - body->counts[cell])))
        {
            return 0;
        }
        body->counts[cell] += seen;
        body->total += seen;
    }
    return 1;
}

// what a request asks of one line: if it is in letters, and which body it is nearer to
static int sift_line(const SiftRequest *request, const SiftInput *input, SiftAnswer *answer)
{
    unsigned int *const symbols = (unsigned int *)platform_cell_taken(
        (request->bytes + 1ULL) * EMBED_SIZEOF(unsigned int), SIFT_PLACE, PLATFORM_TIER_TEMPORARY);
    if (symbols == EMBED_NULL)
    {
        return 0;
    }
    const EnglishLine line = {.symbols = symbols,
                              .count = text_corpus_symbols(input->bytes, request->bytes, symbols, request->bytes),
                              .bytes = input->bytes,
                              .length = request->bytes};
    int done = 1;
    if (request->work == SIFT_WRITING)
    {
        answer->side = english_writing(&line) ? 1u : 0u;
    }
    else
    {
        const BytePairs *const english = sift_body(request->body);
        const BytePairs *const language = sift_body(request->other);
        done = (english != EMBED_NULL) && (language != EMBED_NULL);
        // Explicit cast of one of three sides
        answer->side = done ? (unsigned int)english_side(&line, english, language) : 0u;
    }
    platform_cell_released(symbols, SIFT_PLACE);
    return done;
}

// what a request asks of its texts
static int sift_corpus(const SiftRequest *request, SiftInput *input, SiftAnswer *answer)
{
    if (!sift_texts(request, input))
    {
        return 0;
    }
    if (request->work == SIFT_SELF)
    {
        answer->number = byte_pairs_self(input->texts, input->count, s_room);
        return 1;
    }
    if (request->work == SIFT_CURVE)
    {
        const int fits = (request->number != 0u) && (request->number <= SIFT_STEPS);
        answer->count = fits ? byte_pairs_curve(input->texts, input->count, request->number, s_room, input->steps) : 0u;
        return fits;
    }
    BytePairs *const body = sift_body(request->body);
    for (unsigned int at = 0u; (body != EMBED_NULL) && (at < input->count); at += 1u)
    {
        byte_pairs_added(body, input->texts[at].bytes, input->texts[at].length);
    }
    return body != EMBED_NULL;
}

// what a request asks of the bodies that the program keeps
static int sift_bodies(const SiftRequest *request, const SiftInput *input, SiftAnswer *answer)
{
    BytePairs *const body = sift_body(request->body);
    if (body == EMBED_NULL)
    {
        return 0;
    }
    if ((request->work == SIFT_JOINED) || (request->work == SIFT_DISTANCE))
    {
        const BytePairs *const other = sift_body(request->other);
        if (other == EMBED_NULL)
        {
            return 0;
        }
        if (request->work == SIFT_JOINED)
        {
            return byte_pairs_joined(body, other, request->number);
        }
        answer->number = byte_pairs_distance(body, other);
        return 1;
    }
    switch (request->work)
    {
    case SIFT_CLEARED:
        platform_cell_released(body, SIFT_PLACE);
        s_bodies[request->body] = EMBED_NULL;
        return 1;
    case SIFT_CELLS:
        return sift_cells(body, request, input);
    case SIFT_FILE:
        // Explicit casts of a path, which has a terminator after it in its cell
        return english_file_added((const char *)input->bytes, SIFT_PLACE, body, &answer->count);
    case SIFT_MARKED:
        return english_marked_added((const char *)input->bytes, SIFT_PLACE, body, &answer->count);
    case SIFT_NUMBERS:
        answer->support = byte_pairs_support(body);
        answer->entropy = byte_pairs_entropy(body);
        return 1;
    case SIFT_SURPRISE:
        answer->number = byte_pairs_surprise(body, input->bytes, request->bytes);
        return 1;
    default:
        return 0;
    }
}

// the count of the glossed examples in the text of a volume
static int sift_glosses(const SiftInput *input, SiftAnswer *answer)
{
    InterlinearVolume volume;
    // Explicit cast of a path, which has a terminator after it in its cell
    if (!interlinear_volume_read((const char *)input->bytes, SIFT_PLACE, &volume))
    {
        return 0;
    }
    answer->count = interlinear_examples(&volume, EMBED_NULL);
    interlinear_volume_released(&volume);
    return 1;
}

static int sift_answered(const SiftRequest *request, SiftInput *input, SiftAnswer *answer)
{
    int done;
    switch (request->work)
    {
    case SIFT_TEXTS:
    case SIFT_SELF:
    case SIFT_CURVE:
        done = sift_corpus(request, input, answer);
        break;
    case SIFT_WRITING:
    case SIFT_SIDE:
        done = sift_line(request, input, answer);
        break;
    case SIFT_GLOSSES:
        done = sift_glosses(input, answer);
        break;
    default:
        done = sift_bodies(request, input, answer);
        break;
    }
    if (done && (request->body < SIFT_BODIES) && (s_bodies[request->body] != EMBED_NULL))
    {
        answer->pairs = s_bodies[request->body]->total;
    }
    return done;
}

static int sift_written(const SiftAnswer *answer, const SiftInput *input, PlatformFile *out)
{
    int written = platform_file_write_items(answer, EMBED_SIZEOF(SiftAnswer), 1u, out) == 1u;
    for (unsigned int at = 0u; written && (input->steps[0].texts != 0u) && (at < answer->count); at += 1u)
    {
        const BytePairsStep *const step = &input->steps[at];
        const SiftAnswer one = {.done = 1u,
                                .count = step->texts,
                                .support = step->support,
                                .pairs = step->pairs,
                                .number = step->self,
                                .entropy = step->entropy};
        written = platform_file_write_items(&one, EMBED_SIZEOF(SiftAnswer), 1u, out) == 1u;
    }
    return written && (platform_file_flush(out) == 0);
}

int program_main(int argc, char **argv)
{
    PlatformFile *const in = platform_file_input(1);
    PlatformFile *const out = platform_file_output();
    SiftRequest request;
    int going = (in != EMBED_NULL) && (out != EMBED_NULL);
    (void)argc;
    (void)argv;
    if (!going)
    {
        return 1;
    }
    while (going && (platform_file_read_items(&request, EMBED_SIZEOF(SiftRequest), 1u, in) == 1u))
    {
        SiftInput input = {0};
        SiftAnswer answer = {0};
        // one byte more than the request has, which is 0 and ends a path
        unsigned char *const bytes =
            (unsigned char *)platform_cell_cleared(request.bytes + 1ULL, 1ULL, SIFT_PLACE, PLATFORM_TIER_TEMPORARY);
        going = (bytes != EMBED_NULL) && (platform_file_read_items(bytes, 1u, request.bytes, in) == request.bytes);
        if (going)
        {
            input.bytes = bytes;
            answer.done = sift_answered(&request, &input, &answer) ? 1u : 0u;
        }
        going = sift_written(&answer, &input, out) && going;
        platform_cell_released(input.texts, SIFT_PLACE);
        platform_cell_released(bytes, SIFT_PLACE);
    }
    (void)platform_file_close(in);
    return going ? 0 : 1;
}
