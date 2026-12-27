// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ogg.c: the read of an Ogg file with Vorbis sound (ogg.h). A file is a run of pages, each with a table of the lengths
// of its segments. A segment of 255 bytes goes on in the next one, and a shorter one ends its packet. A packet can go
// on over the end of its page. Each stream of a file has a number of its own, and the read follows the first one of
// Vorbis.
//
// The first three packets are the setup, and each later one is a block. The last page says how many samples the stream
// has, and the last block can give more than those
#include "ogg.h"

#include "memoria_operor/memoria_operor.h"
#include "vorbis_internal.h"

// the bytes of the head of a page before its table of segments
#define OGG_HEAD_BYTES 27u
// a page on which no packet ends
#define OGG_PLACE_NONE 0xffffffffffffffffULL

// The state of a call: the setup of the stream, and the packet that the walk gives, with the bytes at 0 after it
typedef struct
{
    VorbisSetup setup;
    unsigned char packet[VORBIS_PACKET + VORBIS_PAST];
} OggState;
_Static_assert(EMBED_SIZEOF(OggState) <= OGG_COUNT_BYTES, "ogg.c: the cell of a count holds the state");

// The walk over the packets of a stream. First come the number of the stream, with 1 where it has one, and the byte of
// the next page. Then come the page at hand: its table, its segments, the next one, and the byte of that segment. Last
// are the place of the page in samples, 1 where the page starts inside a packet, and 1 for the last page of the stream
typedef struct
{
    unsigned int stream;
    unsigned int streamed;
    unsigned int at;
    const unsigned char *table;
    unsigned int segments;
    unsigned int segment;
    unsigned int body;
    unsigned long long place;
    unsigned int inside;
    unsigned int last;
} OggWalk;

// A packet of the walk: its bytes, which can be more than the state holds, and the place in samples where it ends. The
// place is OGG_PLACE_NONE where a later packet ends on its page too. `last` is 1 on the last page of the stream
typedef struct
{
    unsigned int bytes;
    unsigned long long place;
    unsigned int last;
} OggPacket;

// the samples of a stream: the count that its blocks give, those before its first place, and those of the stream
typedef struct
{
    unsigned long long given;
    unsigned long long before;
    unsigned long long count;
} OggSpan;

// the number of 32 bits at `text`, low byte first
static unsigned int ogg_u32(const unsigned char *text)
{
    return (unsigned int)text[0] | ((unsigned int)text[1] << 8u) | ((unsigned int)text[2] << 16u) |
           ((unsigned int)text[3] << 24u);
}

// The next page of the stream of `walk` into it: 1, or 0 at the end of the file. A page that the file does not hold
// whole is its end. Where the walk has no stream yet, a page of any stream comes
static int ogg_page_next(const OggCfg *args, OggWalk *walk)
{
    unsigned int at = walk->at;
    while ((at + OGG_HEAD_BYTES) <= args->length)
    {
        const unsigned char *const page = args->text + at;
        if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = page, .other = "OggS", .bytes = 5u) == 0)
        {
            const unsigned int segments = page[26];
            const unsigned int head = OGG_HEAD_BYTES + segments;
            unsigned int bytes = head;
            for (unsigned int own = 0u; ((at + head) <= args->length) && (own < segments); own += 1u)
            {
                bytes += page[OGG_HEAD_BYTES + own];
            }
            if (bytes > (args->length - at))
            {
                return 0;
            }
            const unsigned int stream = ogg_u32(page + 14u);
            if ((walk->streamed == 0u) || (stream == walk->stream))
            {
                walk->stream = stream;
                walk->table = page + OGG_HEAD_BYTES;
                walk->segments = segments;
                walk->segment = 0u;
                walk->body = at + head;
                walk->place = ogg_u32(page + 6u) | ((unsigned long long)ogg_u32(page + 10u) << 32u);
                walk->inside = page[5] & 1u;
                walk->last = (page[5] >> 2u) & 1u;
                walk->at = at + bytes;
                return 1;
            }
            at += bytes;
            continue;
        }
        const unsigned char *const next =
            EMBED_CALL(memor.chr, MemoriaCfg, .src = page + 1u, .val = 'O', .bytes = args->length - at - 1u);
        // the byte lies inside the file, whose length is an unsigned int
        at = (next != EMBED_NULL) ? (unsigned int)(next - args->text) : args->length;
    }
    return 0;
}

// The next packet of the walk into the packet of `state`, with its bytes and its place into `packet`: 1, or 0 at the
// end of the file. A packet whose start or whose end is on a lost page does not come
static int ogg_packet_next(const OggCfg *args, OggWalk *walk, OggState *state, OggPacket *packet)
{
    unsigned int bytes = 0u;
    int begun = 0;
    for (;;)
    {
        while (walk->segment < walk->segments)
        {
            const unsigned int length = walk->table[walk->segment];
            const unsigned int room = (bytes < VORBIS_PACKET) ? (VORBIS_PACKET - bytes) : 0u;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = state->packet + ((room != 0u) ? bytes : 0u),
                       .src = args->text + walk->body, .bytes = (length < room) ? length : room);
            bytes += length;
            walk->body += length;
            walk->segment += 1u;
            begun = 1;
            if (length < 255u)
            {
                const unsigned int left = walk->segments - walk->segment;
                const embed_word open =
                    EMBED_CALL(memor.run, MemoriaCfg, .src = walk->table + walk->segment, .val = 255u, .bytes = left);
                const unsigned int held = (bytes < VORBIS_PACKET) ? bytes : VORBIS_PACKET;
                EMBED_CALL(memor.set, MemoriaCfg, .dst = state->packet + held, .val = 0, .bytes = VORBIS_PAST);
                *packet = (OggPacket){
                    .bytes = bytes, .place = (open == left) ? walk->place : OGG_PLACE_NONE, .last = walk->last};
                return 1;
            }
        }
        if (!ogg_page_next(args, walk))
        {
            return 0;
        }
        // a page that does not go on with the packet at hand ends it, and one that does with no packet at hand skips it
        if (begun && (walk->inside == 0u))
        {
            begun = 0;
            bytes = 0u;
        }
        while (!begun && (walk->inside != 0u) && (walk->segment < walk->segments))
        {
            const unsigned int length = walk->table[walk->segment];
            walk->body += length;
            walk->segment += 1u;
            walk->inside = (length < 255u) ? 0u : 1u;
        }
    }
}

// The setup of the first Vorbis stream of the file into state->setup, with the walk after it. The third packet of the
// stream stays in the state, and `bytes` is its length
static unsigned int ogg_begun(const OggCfg *args, OggState *state, OggWalk *walk, unsigned int *bytes)
{
    *walk = (OggWalk){0};
    OggPacket packet;
    unsigned int answer = OGG_NOT;
    // each stream has its first packet alone on its first page
    while ((answer != OGG_READ) && ogg_packet_next(args, walk, state, &packet))
    {
        answer = vorbis_begun(state->packet, packet.bytes, &state->setup);
    }
    walk->streamed = 1u;
    // the second packet holds the words about the sound, and its length has no bound
    if ((answer != OGG_READ) || !ogg_packet_next(args, walk, state, &packet) ||
        !ogg_packet_next(args, walk, state, &packet) || (packet.bytes > VORBIS_PACKET))
    {
        return OGG_NOT;
    }
    *bytes = packet.bytes;
    return vorbis_setup_read(state->packet, packet.bytes, &state->setup);
}

// The samples of the blocks from `walk` on, which this call walks to the end of the file
static OggSpan ogg_span(const OggCfg *args, OggState *state, OggWalk walk)
{
    OggSpan span = {0};
    OggPacket packet;
    unsigned int before = 0u;
    unsigned long long start = 0ULL;
    int placed = 0;
    while (ogg_packet_next(args, &walk, state, &packet))
    {
        VorbisBits bits = {.text = state->packet, .end = (unsigned long long)packet.bytes * 8ULL};
        VorbisHead head;
        if ((packet.bytes > VORBIS_PACKET) || !vorbis_head_read(&state->setup, &bits, &head))
        {
            continue;
        }
        span.given += vorbis_samples_ended(before, head.size);
        before = head.size;
        if (packet.place != OGG_PLACE_NONE)
        {
            // A first place under the samples of its blocks says how many of them come before the sound. On the last
            // page, it cuts the end of the sound
            const int early = !placed && (packet.last == 0u) && (packet.place < span.given);
            span.before = early ? (span.given - packet.place) : span.before;
            // a first place past them is a stream cut from a longer one
            const unsigned long long cut = (packet.place > span.given) ? (packet.place - span.given) : 0ULL;
            start = placed ? start : cut;
            placed = 1;
            span.count = (packet.place > start) ? (packet.place - start) : 0ULL;
        }
    }
    const unsigned long long most = (span.given > span.before) ? (span.given - span.before) : 0ULL;
    span.count = (placed && (span.count < most)) ? span.count : most;
    return span;
}

unsigned int ogg_counted(const OggCfg *args)
{
    OggState *const state = (OggState *)args->cell;
    OggWalk walk;
    unsigned int bytes = 0u;
    const unsigned int answer = ogg_begun(args, state, &walk, &bytes);
    if (answer != OGG_READ)
    {
        return answer;
    }
    const OggSpan span = ogg_span(args, state, walk);
    const unsigned long long cell = EMBED_SIZEOF(OggState) + EMBED_SIZEOF(VorbisWork) + state->setup.tables;
    if ((cell > OGG_READ_BYTES) || (span.count > 0xffffffffULL))
    {
        return OGG_LARGE;
    }
    // both numbers are under 2^32, as checked
    *args->sound_out = (OggSound){.rate = state->setup.rate,
                                  .channels = state->setup.channels,
                                  .count = (unsigned int)span.count,
                                  .cell = (unsigned int)cell};
    return OGG_READ;
}

// a sample of sound as 16 bits, a value past their range as the bound
static embed_i16 ogg_sample(float value)
{
    const float whole = value * 32768.0f;
    // a value that is no number fails both compares, and takes a bound
    const float low = (whole > -32768.0f) ? whole : -32768.0f;
    const float bound = (low < 32767.0f) ? low : 32767.0f;
    // the value lies inside 16 bits, and the cast cuts toward 0
    return (embed_i16)(bound + ((bound < 0.0f) ? -0.5f : 0.5f));
}

unsigned int ogg_read(const OggCfg *args)
{
    OggState *const state = (OggState *)args->cell;
    VorbisSetup *const setup = &state->setup;
    OggWalk walk;
    unsigned int bytes = 0u;
    const unsigned int answer = ogg_begun(args, state, &walk, &bytes);
    if (answer != OGG_READ)
    {
        return answer;
    }
    VorbisWork *const work = (VorbisWork *)(state + 1);
    if ((EMBED_SIZEOF(OggState) + EMBED_SIZEOF(VorbisWork) + setup->tables) > args->cell_bytes)
    {
        return OGG_LARGE;
    }
    if (vorbis_tables_made(state->packet, bytes, setup, work + 1) != OGG_READ)
    {
        return OGG_NOT;
    }
    vorbis_work_begun(setup, work);
    const unsigned long long before = ogg_span(args, state, walk).before;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->samples, .val = 0,
               .bytes = (embed_word)args->count * setup->channels * EMBED_SIZEOF(embed_i16));
    unsigned long long at = 0ULL;
    OggPacket packet;
    while (((at < before) || ((at - before) < args->count)) && ogg_packet_next(args, &walk, state, &packet))
    {
        VorbisBits bits = {.text = state->packet, .end = (unsigned long long)packet.bytes * 8ULL};
        VorbisHead head;
        if ((packet.bytes > VORBIS_PACKET) || !vorbis_head_read(setup, &bits, &head))
        {
            continue;
        }
        const unsigned int ended = vorbis_block_read(setup, work, &bits, &head);
        for (unsigned int channel = 0u; channel < setup->channels; channel += 1u)
        {
            for (unsigned int sample = 0u; sample < ended; sample += 1u)
            {
                const unsigned long long own = at + sample;
                if ((own >= before) && ((own - before) < args->count))
                {
                    args->samples[((own - before) * setup->channels) + channel] =
                        ogg_sample(work->lines[channel][sample]);
                }
            }
        }
        at += ended;
    }
    return OGG_READ;
}
