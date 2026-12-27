// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// krep_construction_check.c: the rows of theory/noise_catalog/NoiseCatalog/Construction.lean on the C of krep_io.c.
// The Lean proves that a construction set reads back, and that no shorter or longer form of it reads. These rows
// hold its model to the C, through kcr's own byte coder. Some functions are static there, and so this file takes
// krep_io.c whole.
//
//     utils/test/includes/file_defs/krep/krep_construction_check.sh
#include "../../../../../includes/file_defs/krep/krep_io.c"

#define CHECK_ROOM (1u << 18u)
#define CHECK_LEAVES 40u

static unsigned int s_passed;
static unsigned int s_failed;
static unsigned long long s_walk = 0x8CB92BA72F3D8DD7ULL;
static unsigned char s_file[CHECK_ROOM];
static unsigned char s_kept[CHECK_ROOM];
static unsigned long long s_words[6][CHECK_LEAVES + 1u];
static char s_names[CHECK_ROOM];
static unsigned char s_bytes[CHECK_ROOM];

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

// a side over the static tables, with `leaves` members and no start set
static EngineSideBytes check_side(unsigned long long leaves)
{
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = EMBED_SIZEOF(side), .val = 0);
    side.leaves = leaves;
    side.pixel_at = s_words[0];
    side.pixel_stored = s_words[1];
    side.byte_start = s_words[2];
    side.name_start = s_words[3];
    side.member_crc = s_words[4];
    side.member_bytes = s_words[5];
    side.names = s_names;
    side.bytes = s_bytes;
    return side;
}

// A set of drawn words, names and side bytes. The starts are the sums of the lengths (startsOf of the Lean)
static EngineSideBytes check_drawn(unsigned long long leaves, unsigned long long most)
{
    EngineSideBytes side = check_side(leaves);
    unsigned long long names = 0ULL;
    unsigned long long bytes = 0ULL;
    for (unsigned long long leaf = 0ULL; leaf < leaves; leaf += 1ULL)
    {
        side.pixel_at[leaf] = check_next() >> (check_next() & 63ULL);
        side.pixel_stored[leaf] = check_next() >> (check_next() & 63ULL);
        side.member_crc[leaf] = check_next() & 0xFFFFFFFFULL;
        side.member_bytes[leaf] = check_next() >> (check_next() & 63ULL);
        side.name_start[leaf] = names;
        side.byte_start[leaf] = bytes;
        names += check_next() % 24ULL;
        bytes += check_next() % most;
    }
    side.name_start[leaves] = names;
    side.byte_start[leaves] = bytes;
    for (unsigned long long at = 0ULL; at < names; at += 1ULL)
    {
        side.names[at] = (char)('a' + (char)(check_next() % 26ULL));
    }
    for (unsigned long long at = 0ULL; at < bytes; at += 1ULL)
    {
        // half the bytes are below 4, and so the coder finds matches
        const unsigned long long word = check_next();
        side.bytes[at] = (unsigned char)((word & 256ULL) ? (word & 3ULL) : word);
    }
    return side;
}

static int check_words_same(const unsigned long long *left, const unsigned long long *right, unsigned long long count)
{
    int same = 1;
    for (unsigned long long at = 0ULL; same && (at < count); at += 1ULL)
    {
        same = (left[at] == right[at]);
    }
    return same;
}

static int check_bytes_same(const unsigned char *left, const unsigned char *right, unsigned long long count)
{
    int same = 1;
    for (unsigned long long at = 0ULL; same && (at < count); at += 1ULL)
    {
        same = (left[at] == right[at]);
    }
    return same;
}

static int check_side_same(const EngineSideBytes *left, const EngineSideBytes *right)
{
    const unsigned long long leaves = left->leaves;
    return (right->leaves == leaves) && check_words_same(left->pixel_at, right->pixel_at, leaves) &&
           check_words_same(left->pixel_stored, right->pixel_stored, leaves) &&
           check_words_same(left->byte_start, right->byte_start, leaves + 1ULL) &&
           check_words_same(left->name_start, right->name_start, leaves + 1ULL) &&
           check_words_same(left->member_crc, right->member_crc, leaves) &&
           check_words_same(left->member_bytes, right->member_bytes, leaves) &&
           check_bytes_same((const unsigned char *)left->names, (const unsigned char *)right->names,
                            left->name_start[leaves]) &&
           check_bytes_same(left->bytes, right->bytes, left->byte_start[leaves]);
}

// the set of `side` in s_file. The result is its count of bytes, or 0 where the put fails
static unsigned long long check_put(const EngineSideBytes *side)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    VerbaLinea line = mmgr_line_over((char *)s_file, EMBED_SIZEOF(s_file));
    return (krep_construction_put(&line, side, &error) && mmgr_line_ok(&line)) ? (unsigned long long)line.at : 0ULL;
}

// The first `size` bytes of s_file as a set of `leaves` members, into `got` where it reads. Give `got` back after
static int check_parsed(unsigned long long size, unsigned long long leaves, EngineSideBytes *got)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    KrepFileRead read = {s_file, size, 0ULL, 0};
    return krep_construction_parse(&read, leaves, got, &error);
}

static int check_refused(unsigned long long size, unsigned long long leaves)
{
    EngineSideBytes got;
    const int taken = check_parsed(size, leaves, &got);
    if (taken)
    {
        krep_side_release(&got);
    }
    return taken == 0;
}

// set_back: each drawn set reads back, in the count of bytes that krep_construction_bytes names
static int check_round_trips(unsigned int rounds, unsigned long long most)
{
    int holds = 1;
    for (unsigned int round = 0u; holds && (round < rounds); round += 1u)
    {
        const EngineSideBytes side = check_drawn(1ULL + (check_next() % CHECK_LEAVES), most);
        const unsigned long long size = check_put(&side);
        EngineSideBytes got;
        holds = (size != 0ULL) && (size == krep_construction_bytes(&side)) && check_parsed(size, side.leaves, &got);
        if (holds)
        {
            EngineError error;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
            const KrepFileRead read = {s_file, size, 0ULL, 0};
            unsigned long long counted = 0ULL;
            holds = check_side_same(&side, &got) && krep_construction_counted(&read, &counted, &error) &&
                    (counted == side.leaves) && check_refused(size, side.leaves + 1ULL);
            krep_side_release(&got);
        }
    }
    return holds;
}

// stopped_refused and longer_refused: each shorter form of a set, and the set with 1 to 20 bytes more
static int check_ends(unsigned int rounds, int *longer, unsigned long long *tested)
{
    int stopped = 1;
    for (unsigned int round = 0u; round < rounds; round += 1u)
    {
        const EngineSideBytes side = check_drawn(1ULL + (check_next() % 3ULL), 12ULL);
        const unsigned long long whole = check_put(&side);
        stopped = stopped && (whole != 0ULL);
        for (unsigned long long size = 0ULL; size < whole; size += 1ULL)
        {
            stopped = stopped && check_refused(size, side.leaves);
            *tested += 1ULL;
        }
        for (unsigned long long more = 1ULL; more <= 20ULL; more += 1ULL)
        {
            s_file[(whole + more) - 1ULL] = (unsigned char)((round & 1u) ? 0ULL : check_next());
            *longer = *longer && check_refused(whole + more, side.leaves);
            *tested += 1ULL;
        }
    }
    return stopped;
}

// set_only: a changed set that reads has the writer's head and run (Shape). `*taken` counts these sets, and `*fell`
// counts those whose starts do not rise
static int check_changed(unsigned int rounds, unsigned int *taken, unsigned int *fell)
{
    int holds = 1;
    for (unsigned int round = 0u; holds && (round < rounds); round += 1u)
    {
        const EngineSideBytes side = check_drawn(1ULL + (check_next() % 6ULL), 24ULL);
        const unsigned long long size = check_put(&side);
        holds = (size != 0ULL);
        s_file[check_next() % size] = (unsigned char)check_next();
        EngineSideBytes got;
        if (holds && check_parsed(size, side.leaves, &got))
        {
            *taken += 1u;
            const unsigned long long leaves = got.leaves;
            const unsigned long long names = got.name_start[leaves];
            const unsigned long long bytes = got.byte_start[leaves];
            int rises = 1;
            for (unsigned long long leaf = 0ULL; leaf < leaves; leaf += 1ULL)
            {
                rises = rises && (got.name_start[leaf] <= got.name_start[leaf + 1ULL]) &&
                        (got.byte_start[leaf] <= got.byte_start[leaf + 1ULL]);
            }
            *fell += rises ? 0u : 1u;
            // the run that the code gives is the run that the writer lays from the tables
            KrepFileRead read = {s_file, size, KREP_HEAD_BYTES, 0};
            unsigned long long head[KREP_CONSTRUCTION_HEAD_WORDS];
            unsigned long long length = 0ULL;
            const unsigned long long raw = (8ULL * ((6ULL * leaves) + 2ULL)) + names + bytes;
            EngineError error;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
            VerbaLinea line = mmgr_line_over((char *)s_bytes, EMBED_SIZEOF(s_bytes));
            holds = (leaves == side.leaves) && krep_numbers_read(&read, head, KREP_CONSTRUCTION_HEAD_WORDS) &&
                    (head[0] == 2ULL) && (head[1] == leaves) && (head[2] == bytes) && (head[3] == names) &&
                    krep_number_read(&read, &length) && ((read.at + length) == size) &&
                    kcr_bytes_decode(&s_file[read.at], length, s_kept, raw) && krep_members_put(&line, &got, &error) &&
                    ((unsigned long long)line.at == raw) && check_bytes_same(s_kept, s_bytes, raw);
            krep_side_release(&got);
        }
    }
    return holds;
}

// fair of the Lean, with the second start of the side bytes at `second`
static EngineSideBytes check_fair(unsigned long long second)
{
    static const unsigned long long words[6][3] = {{0ULL, 1ULL, 0ULL}, {4ULL, 5ULL, 0ULL}, {0ULL, 2ULL, 3ULL},
                                                   {0ULL, 1ULL, 3ULL}, {6ULL, 7ULL, 0ULL}, {8ULL, 9ULL, 0ULL}};
    EngineSideBytes side = check_side(2ULL);
    for (unsigned int table = 0u; table < 6u; table += 1u)
    {
        for (unsigned int word = 0u; word < 3u; word += 1u)
        {
            s_words[table][word] = words[table][word];
        }
    }
    s_words[2][1] = second;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        s_names[at] = (char)('a' + (char)at);
        s_bytes[at] = (unsigned char)(10u + at);
    }
    return side;
}

// fair_row: the run is 118 bytes, each word low byte first, then the names and the side bytes
static int check_fair_row(void)
{
    const EngineSideBytes side = check_fair(2ULL);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    VerbaLinea line = mmgr_line_over((char *)s_kept, EMBED_SIZEOF(s_kept));
    int holds = krep_members_put(&line, &side, &error) && (line.at == 118u) && (krep_members_raw(&side) == 118ULL);
    static const unsigned char words[14] = {0u, 1u, 4u, 5u, 0u, 2u, 3u, 0u, 1u, 3u, 6u, 7u, 8u, 9u};
    static const unsigned char tail[6] = {97u, 98u, 99u, 10u, 11u, 12u};
    for (unsigned int at = 0u; holds && (at < 118u); at += 1u)
    {
        const unsigned char want = (at >= 112u) ? tail[at - 112u] : (((at & 7u) == 0u) ? words[at >> 3u] : 0u);
        holds = (s_kept[at] == want);
    }
    EngineSideBytes got;
    const unsigned long long size = check_put(&side);
    holds = holds && check_parsed(size, 2ULL, &got);
    if (holds)
    {
        holds = check_side_same(&side, &got);
        krep_side_release(&got);
    }
    return holds;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    check_line("row", "a set of two members has the run of the Lean, and reads back", check_fair_row());

    check_line("back", "1,024 sets of 1 to 40 members read back, in the count of bytes that the writer names",
               check_round_trips(1024u, 200ULL));
    check_line("back", "32 sets of members up to 4,000 bytes read back", check_round_trips(32u, 4000ULL));

    int longer = 1;
    unsigned long long tested = 0ULL;
    const int stopped = check_ends(64u, &longer, &tested);
    check_line("ends", "no shorter form of 64 sets reads", stopped);
    check_line("ends", "no set with 1 to 20 bytes more reads", longer);

    unsigned int taken = 0u;
    unsigned int fell = 0u;
    const int changed = check_changed(8192u, &taken, &fell);
    check_line("changed", "of 8,192 sets with one byte changed, each that reads has the writer's head and run",
               changed && (taken != 0u) && (taken != 8192u) && (fell == 0u));

    // crooked_refused, then the same of the names, and two starts that are equal
    const EngineSideBytes crooked = check_fair(1000ULL);
    const unsigned long long crooked_size = check_put(&crooked);
    const int bytes_refused = (crooked_size != 0ULL) && check_refused(crooked_size, 2ULL);
    const EngineSideBytes named = check_fair(2ULL);
    named.name_start[1] = 1000ULL;
    const unsigned long long named_size = check_put(&named);
    const int names_refused = (named_size != 0ULL) && check_refused(named_size, 2ULL);
    const EngineSideBytes empty = check_fair(3ULL);
    const unsigned long long empty_size = check_put(&empty);
    check_line("starts", "the reader refuses a start past the bytes or the names, and takes a member of no bytes",
               bytes_refused && names_refused && (empty_size != 0ULL) && !check_refused(empty_size, 2ULL));

    check_count("shorter and longer forms tested:", tested);
    check_count("changed sets that read:", taken);
    check_count("of these, sets whose starts do not rise:", fell);
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  krep_construction_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
