// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// krep_shard_check.c: the rows of theory/noise_catalog/NoiseCatalog/Shard.lean on the C of krep_io.c. The Lean proves
// that the index of a shard gives each part back, and that a shard has one byte form alone. These rows hold its
// model to the C. The file is a run of bytes in memory, and each read notes its place. The check takes
// krep_io.c and krep_sections.c whole, with the calls of the disk through this file.
//
//     utils/test/includes/file_defs/krep/krep_shard_check.sh
#include "../../../../../includes/platform/platform.h"

#define CHECK_ROOM (1u << 20u)
#define CHECK_PARTS 24u
#define CHECK_READS 64u

static unsigned int s_passed;
static unsigned int s_failed;
static unsigned long long s_walk = 0xD1B54A32D192ED03ULL;
static unsigned char s_file[CHECK_ROOM];
static unsigned long long s_size;
static unsigned char s_kept[CHECK_ROOM];
static unsigned char s_part[CHECK_ROOM];
static unsigned char s_body[CHECK_ROOM];
// the reads of a call: the place and the count of each, and how many came
static unsigned long long s_from[CHECK_READS];
static unsigned long long s_asked[CHECK_READS];
static unsigned int s_reads;

static int check_file_size(const char *path, unsigned long long *bytes)
{
    (void)path;
    *bytes = s_size;
    return 1;
}

static int check_file_read_at(const char *path, unsigned long long from, void *out, unsigned long long count,
                              unsigned long long *got)
{
    (void)path;
    if (s_reads < CHECK_READS)
    {
        s_from[s_reads] = from;
        s_asked[s_reads] = count;
    }
    s_reads += 1u;
    const unsigned long long left = (from < s_size) ? (s_size - from) : 0ULL;
    *got = (count < left) ? count : left;
    for (unsigned long long at = 0ULL; at < *got; at += 1ULL)
    {
        ((unsigned char *)out)[at] = s_file[from + at];
    }
    return 1;
}

static int check_file_appended(const char *path, const void *data, unsigned long long count)
{
    (void)path;
    if (count > (CHECK_ROOM - s_size))
    {
        return 0;
    }
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        s_file[s_size + at] = ((const unsigned char *)data)[at];
    }
    s_size += count;
    return 1;
}

static int check_file_written(const char *path, const void *data, unsigned long long count)
{
    s_size = 0ULL;
    return check_file_appended(path, data, count);
}

#define platform_file_size check_file_size
#define platform_file_read_at check_file_read_at
#define platform_file_appended check_file_appended
#define platform_file_written check_file_written
#include "../../../../../includes/file_defs/krep/krep_io.c"
#include "../../../../../includes/file_defs/krep/krep_sections.c"
#include "../../../../../includes/file_defs/ksh/ksh.h"
#undef platform_file_size
#undef platform_file_read_at
#undef platform_file_appended
#undef platform_file_written

// the store of the check: a shard goes straight to its path, with no seal beside it
int krep_store_whole(void)
{
    return 0;
}

int krep_store_sealed(const char *path)
{
    (void)path;
    return 0;
}

int ksg_writing_put(void *context, const char *bytes, unsigned long long size)
{
    (void)context;
    (void)bytes;
    (void)size;
    return 0;
}

KsgWriting *ksg_writing_opened(const char *path)
{
    (void)path;
    return EMBED_NULL;
}

int ksg_writing_closed(KsgWriting *writing, int whole)
{
    (void)writing;
    (void)whole;
    return 0;
}

static void check_line(const char *name, const char *what, int passed)
{
    s_passed += passed ? 1u : 0u;
    s_failed += passed ? 0u : 1u;
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, passed ? "  pass  " : "  FAIL  ");
    mmgr_line_put(out, name);
    mmgr_line_put(out, ": ");
    mmgr_line_put(out, what);
    mmgr_line_ch(out, '\n');
    platform_line_out_ended();
}

static void check_count(const char *name, unsigned long long count)
{
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "        ");
    mmgr_line_put(out, name);
    mmgr_line_put(out, " ");
    mmgr_line_decimal(out, count, 1u);
    mmgr_line_ch(out, '\n');
    platform_line_out_ended();
}

// a fixed walk of 64-bit words (xorshift64), the same on every run
static unsigned long long check_next(void)
{
    s_walk ^= s_walk << 13u;
    s_walk ^= s_walk >> 7u;
    s_walk ^= s_walk << 17u;
    return s_walk;
}

static int check_same(const unsigned char *left, const unsigned char *right, unsigned long long count)
{
    int same = 1;
    for (unsigned long long at = 0ULL; same && (at < count); at += 1ULL)
    {
        same = (left[at] == right[at]);
    }
    return same;
}

static void check_moved(unsigned char *to, const unsigned char *from, unsigned long long count)
{
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        to[at] = from[at];
    }
}

// the index of the file in memory, into `parts` with room for CHECK_PARTS
static int check_indexed(unsigned int *parent, KrepShardPart parts[CHECK_PARTS], unsigned long long *count)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    s_reads = 0u;
    return krep_shard_indexed("shard", parent, parts, CHECK_PARTS, count, &error);
}

// A shard of `count` parts of drawn kinds. Each part's bytes come from `most` at most, and `parts` gets what the index
// must say
static int check_drawn(unsigned int parent, unsigned long long count, unsigned long long most,
                       KrepShardPart parts[CHECK_PARTS])
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    int ok = krep_shard_begun("shard", parent, &error);
    unsigned long long body = 0ULL;
    for (unsigned long long part = 0ULL; ok && (part < count); part += 1ULL)
    {
        const unsigned long long bytes = 1ULL + (check_next() % most);
        for (unsigned long long at = 0ULL; at < bytes; at += 1ULL)
        {
            // half the bytes are below 4, so that a body often looks like a tag
            const unsigned long long word = check_next();
            s_body[body + at] = (unsigned char)((word & 256ULL) ? (word & 3ULL) : word);
        }
        parts[part].kind = 1ULL + (check_next() & 1ULL);
        parts[part].bytes = &s_body[body];
        parts[part].count = bytes;
        parts[part].at = 0ULL;
        ok = krep_shard_appended("shard", &parts[part], &error);
        parts[part].at = s_size - bytes;
        body += bytes;
    }
    return ok && krep_shard_ended("shard", 1, &error);
}

// indexed_put, part_back and places_apart. `*reads_hold` says whether the index read the head and one window a tag
static int check_round_trips(unsigned int rounds, unsigned long long most, int *reads_hold)
{
    int holds = 1;
    for (unsigned int round = 0u; holds && (round < rounds); round += 1u)
    {
        const unsigned int parent = 1u + (unsigned int)(check_next() % (unsigned int)KREP_PARENT_LAST);
        const unsigned long long count = 1ULL + (check_next() % CHECK_PARTS);
        KrepShardPart put[CHECK_PARTS];
        KrepShardPart got[CHECK_PARTS];
        unsigned int named = 0u;
        unsigned long long indexed = 0ULL;
        holds = check_drawn(parent, count, most, put) && check_indexed(&named, got, &indexed) && (named == parent) &&
                (indexed == count);
        int reads = (s_reads == (count + 2ULL)) && (s_from[0] == 0ULL) && (s_asked[0] == 24ULL);
        unsigned long long end = 24ULL;
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        for (unsigned long long part = 0ULL; holds && (part <= count); part += 1ULL)
        {
            const unsigned long long left = s_size - end;
            reads = reads && (s_from[part + 1ULL] == end) && (s_asked[part + 1ULL] == ((left < 20ULL) ? left : 20ULL));
            if (part < count)
            {
                holds = (got[part].kind == put[part].kind) && (got[part].count == put[part].count) &&
                        (got[part].at == put[part].at) && (got[part].at >= (end + 2ULL));
                end = got[part].at + got[part].count;
                holds = holds && (end <= s_size);
            }
        }
        *reads_hold = *reads_hold && reads;
        for (unsigned long long part = 0ULL; holds && (part < count); part += 1ULL)
        {
            holds = krep_shard_part_read("shard", &got[part], s_part, &error) &&
                    check_same(s_part, put[part].bytes, put[part].count);
        }
        // the count alone needs no room, and a room of one entry less is an error
        unsigned long long alone = 0ULL;
        holds = holds && krep_shard_indexed("shard", EMBED_NULL, EMBED_NULL, 0ULL, &alone, &error) &&
                (alone == count) && !krep_shard_indexed("shard", EMBED_NULL, got, count - 1ULL, &alone, &error);
    }
    return holds;
}

// stopped_refused and longer_refused: each shorter form of a shard, and the shard with 1 to 20 bytes more
static int check_ends(unsigned int rounds, int *longer, unsigned long long *tested)
{
    int stopped = 1;
    for (unsigned int round = 0u; round < rounds; round += 1u)
    {
        KrepShardPart parts[CHECK_PARTS];
        unsigned long long count = 0ULL;
        stopped = stopped && check_drawn(10u, 1ULL + (check_next() % 6ULL), 40ULL, parts);
        const unsigned long long whole = s_size;
        for (unsigned long long size = 0ULL; size < whole; size += 1ULL)
        {
            s_size = size;
            stopped = stopped && !check_indexed(EMBED_NULL, parts, &count);
            *tested += 1ULL;
        }
        for (unsigned long long more = 1ULL; more <= 20ULL; more += 1ULL)
        {
            // drawn bytes, and in half the rounds an end tag again
            s_file[(whole + more) - 1ULL] = (round & 1u) ? 0u : (unsigned char)check_next();
            s_size = whole + more;
            *longer = *longer && !check_indexed(EMBED_NULL, parts, &count);
            *tested += 1ULL;
        }
    }
    return stopped;
}

// indexed_only: a changed file that has an index is the file that the writer puts from its parts. `taken` counts them
static int check_one_form(unsigned int rounds, unsigned int *taken)
{
    int holds = 1;
    for (unsigned int round = 0u; holds && (round < rounds); round += 1u)
    {
        KrepShardPart parts[CHECK_PARTS];
        holds = check_drawn(10u, 1ULL + (check_next() % 6ULL), 12ULL, parts);
        const unsigned long long changes = 1ULL + (check_next() % 3ULL);
        for (unsigned long long change = 0ULL; change < changes; change += 1ULL)
        {
            // small values and bytes with bit 7 make tags of other forms
            const unsigned long long word = check_next();
            s_file[16ULL + (check_next() % (s_size - 16ULL))] =
                (unsigned char)((word & 256ULL) ? (word & 7ULL) : ((word & 512ULL) ? (128ULL | (word & 7ULL)) : word));
        }
        unsigned int parent = 0u;
        unsigned long long count = 0ULL;
        if (holds && check_indexed(&parent, parts, &count))
        {
            *taken += 1u;
            const unsigned long long size = s_size;
            check_moved(s_kept, s_file, size);
            EngineError error;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
            holds = krep_shard_begun("shard", parent, &error);
            for (unsigned long long part = 0ULL; holds && (part < count); part += 1ULL)
            {
                parts[part].bytes = &s_kept[parts[part].at];
                holds = krep_shard_appended("shard", &parts[part], &error);
            }
            holds =
                holds && krep_shard_ended("shard", 1, &error) && (s_size == size) && check_same(s_file, s_kept, size);
        }
    }
    return holds;
}

// the file: the opening, the format word, the parent and these bytes
static void check_made(unsigned char format, unsigned char parent, const unsigned char *bytes, unsigned long long count)
{
    static const unsigned char opening[16] = {'K', 'R', 'E', 'P', 0u, 0u, 0u, 0u, 'K', 'S', 'H', 0u, 1u, 0u, 0u, 0u};
    const unsigned char limbs[8] = {format, 0u, 0u, 0u, parent, 0u, 0u, 0u};
    (void)check_file_written("shard", opening, EMBED_SIZEOF(opening));
    (void)check_file_appended("shard", limbs, EMBED_SIZEOF(limbs));
    (void)check_file_appended("shard", bytes, count);
}

static int check_refused(unsigned char format, unsigned char parent, const unsigned char *bytes,
                         unsigned long long count)
{
    KrepShardPart parts[CHECK_PARTS];
    unsigned long long indexed = 0ULL;
    check_made(format, parent, bytes, count);
    return check_indexed(EMBED_NULL, parts, &indexed) == 0;
}

// two_row and two_index
static int check_row(void)
{
    static const unsigned char row[10] = {1u, 3u, 7u, 8u, 9u, 2u, 1u, 5u, 0u, 0u};
    static const unsigned char first[3] = {7u, 8u, 9u};
    static const unsigned char second[1] = {5u};
    const KrepShardPart put[2] = {{KSH_PART_CRYSTAL, first, 3ULL, 0ULL}, {KSH_PART_CONSTRUCTION, second, 1ULL, 0ULL}};
    KrepShardPart got[CHECK_PARTS];
    unsigned int parent = 0u;
    unsigned long long count = 0ULL;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    check_made(6u, 10u, row, EMBED_SIZEOF(row));
    const unsigned long long size = s_size;
    check_moved(s_kept, s_file, size);
    const int written = krep_shard_begun("shard", 10u, &error) && krep_shard_appended("shard", &put[0], &error) &&
                        krep_shard_appended("shard", &put[1], &error) && krep_shard_ended("shard", 1, &error) &&
                        (s_size == size) && check_same(s_file, s_kept, size);
    return written && check_indexed(&parent, got, &count) && (parent == 10u) && (count == 2ULL) &&
           (got[0].kind == 1ULL) && (got[0].count == 3ULL) && (got[0].at == 26ULL) && (got[1].kind == 2ULL) &&
           (got[1].count == 1ULL) && (got[1].at == 31ULL);
}

// a head that the checks of a crystal take: drawn sides, bits that its lanes hold, and drawn free words
static void check_head_drawn(unsigned long long head[KREP_CRYSTAL_HEAD_WORDS])
{
    const unsigned long long word = check_next();
    head[KREP_HEAD_EXTENT] = 1ULL + (word & 1ULL);
    head[KREP_HEAD_EXTENT + 1] = 1ULL;
    head[KREP_HEAD_EXTENT + 2] = 1ULL + ((word >> 8u) & 1023ULL);
    head[KREP_HEAD_EXTENT + 3] = 32ULL + ((word >> 20u) & 1023ULL);
    head[KREP_HEAD_BITS] = 64ULL + ((word >> 32u) & 255ULL);
    head[KREP_HEAD_LANE_OFFSET] = (word & 2ULL) ? (check_next() >> 24u) : 0ULL;
    head[KREP_HEAD_LEAVES] = 0ULL;
    head[KREP_HEAD_PARENT] = KREP_PARENT_TIFF;
    head[KREP_HEAD_PARENT_ELEMENT] = KREP_PARENT_ELEMENT(4u, 2u);
    head[KREP_HEAD_PARENT_AXES] = 0x7879ULL;
    head[KREP_HEAD_PARENT_CHANNELS] = 1ULL;
    head[KREP_HEAD_PARENT_CHANNEL] = 0ULL;
    head[KREP_HEAD_BASIS] = 0ULL;
    head[KREP_HEAD_RANKS] = 0ULL;
    head[KREP_HEAD_RANK_BITS] = 0ULL;
}

// heads_back: the base and the head of each crystal from 160 bytes at most
static int check_heads(unsigned int rounds, int *reads_hold)
{
    int holds = 1;
    for (unsigned int round = 0u; holds && (round < rounds); round += 1u)
    {
        static unsigned long long heads[CHECK_PARTS][KREP_CRYSTAL_HEAD_WORDS];
        const unsigned long long count = 1ULL + (check_next() % (CHECK_PARTS - 1ULL));
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        holds = krep_shard_begun("shard", KREP_PARENT_TIFF, &error);
        for (unsigned long long part = 0ULL; holds && (part <= count); part += 1ULL)
        {
            // a crystal's head, then a body of 0 to 255 bytes. The construction set follows the last crystal
            VerbaLinea line = mmgr_line_over((char *)s_part, EMBED_SIZEOF(s_part));
            if (part < count)
            {
                check_head_drawn(heads[part]);
                holds = krep_head_put(&line, heads[part], (part == 0ULL) ? krep_no_base : heads[0]);
            }
            unsigned long long bytes = (unsigned long long)line.at;
            for (unsigned long long body = (check_next() & 255ULL) + ((part == count) ? 1ULL : 0ULL); body != 0ULL;
                 body -= 1ULL)
            {
                s_part[bytes] = (unsigned char)check_next();
                bytes += 1ULL;
            }
            const KrepShardPart put = {(part < count) ? KSH_PART_CRYSTAL : KSH_PART_CONSTRUCTION, s_part, bytes, 0ULL};
            holds = holds && krep_shard_appended("shard", &put, &error);
        }
        KrepShardPart got[CHECK_PARTS];
        unsigned long long indexed = 0ULL;
        unsigned long long base[KREP_CRYSTAL_HEAD_WORDS];
        holds = holds && krep_shard_ended("shard", 1, &error) && check_indexed(EMBED_NULL, got, &indexed) &&
                (indexed == (count + 1ULL));
        s_reads = 0u;
        holds = holds && krep_shard_base("shard", got, indexed, base, &error);
        *reads_hold = *reads_hold && (s_reads == 1u) && (s_asked[0] <= 160ULL);
        for (unsigned int word = 0u; holds && (word < KREP_CRYSTAL_HEAD_WORDS); word += 1u)
        {
            holds = (base[word] == heads[0][word]);
        }
        for (unsigned long long part = 0ULL; holds && (part < count); part += 1ULL)
        {
            EngineStream stream;
            unsigned long long words[KREP_CRYSTAL_HEAD_WORDS];
            s_reads = 0u;
            holds = krep_shard_part_head("shard", &got[part], (part == 0ULL) ? krep_no_base : base, &stream, &error);
            *reads_hold = *reads_hold && (s_reads == 1u) && (s_asked[0] <= 160ULL);
            krep_crystal_words(&stream, words);
            for (unsigned int word = 0u; holds && (word < KREP_CRYSTAL_HEAD_WORDS); word += 1u)
            {
                holds = (words[word] == heads[part][word]);
            }
        }
    }
    return holds;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    check_line("row", "a shard of two parts has the bytes and the places of the Lean", check_row());

    // refused_rows
    static const unsigned char none[2] = {0u, 0u};
    static const unsigned char counted_end[5] = {1u, 1u, 7u, 0u, 1u};
    static const unsigned char third_kind[5] = {3u, 1u, 7u, 0u, 0u};
    static const unsigned char empty[4] = {1u, 0u, 0u, 0u};
    static const unsigned char past[5] = {1u, 4u, 7u, 0u, 0u};
    static const unsigned char good[5] = {1u, 1u, 7u, 0u, 0u};
    static const unsigned char padded[6] = {1u, 129u, 0u, 7u, 0u, 0u};
    static const unsigned char wraps[14] = {1u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 1u, 7u, 0u, 0u};
    check_line("refused", "no part, an end tag with a count, a kind of 3, and a part of 0 bytes",
               check_refused(6u, 10u, none, 2ULL) && check_refused(6u, 10u, counted_end, 5ULL) &&
                   check_refused(6u, 10u, third_kind, 5ULL) && check_refused(6u, 10u, empty, 4ULL));
    check_line("refused", "a count past the file, and a count that would wrap",
               check_refused(6u, 10u, past, 5ULL) && check_refused(6u, 10u, wraps, 14ULL));
    check_line("refused", "a parent of 0, a parent of 11 and a format of 5, where the same parts read under 6 and 10",
               check_refused(6u, 0u, good, 5ULL) && check_refused(6u, 11u, good, 5ULL) &&
                   check_refused(5u, 10u, good, 5ULL) && !check_refused(6u, 10u, good, 5ULL));
    check_line("refused", "a count in 2 bytes where 1 is enough", check_refused(6u, 10u, padded, 6ULL));

    int reads = 1;
    check_line("index", "4,096 shards of 1 to 24 parts, 300 bytes at most, give each part back",
               check_round_trips(4096u, 300ULL, &reads));
    check_line("index", "64 shards of parts up to 40,000 bytes give each part back",
               check_round_trips(64u, 40000ULL, &reads));
    check_line("index", "it reads the 24 bytes of the head, and 20 bytes at most at each tag", reads);

    int longer = 1;
    unsigned long long tested = 0ULL;
    const int stopped = check_ends(512u, &longer, &tested);
    check_line("ends", "no shorter form of 512 shards has an index", stopped);
    check_line("ends", "no shard with 1 to 20 bytes more has an index", longer);

    unsigned int taken = 0u;
    const int one_form = check_one_form(262144u, &taken);
    check_line("form", "of 262,144 changed shards, each that has an index is the writer's own bytes",
               one_form && (taken != 0u) && (taken != 262144u));

    int head_reads = 1;
    check_line("heads", "in 4,096 shards the base and each crystal's head read back", check_heads(4096u, &head_reads));
    check_line("heads", "each of these takes one read, of 160 bytes at most", head_reads);

    check_count("shorter and longer forms tested:", tested);
    check_count("changed shards that have an index:", taken);
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  krep_shard_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
