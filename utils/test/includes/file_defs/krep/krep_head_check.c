// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// krep_head_check.c: the rows of theory/noise_catalog/NoiseCatalog/Head.lean on the C of krep_io.c. The Lean proves
// that a crystal's head reads back against any base, and that it has one byte form alone. These rows hold its
// model to the C. They cover the numbers, the mask, the product of the extent and the checks of the ranks and the
// basis. The functions are static there, and so this file takes krep_io.c whole.
//
//     utils/test/includes/file_defs/krep/krep_head_check.sh
#include "../../../../../includes/file_defs/krep/krep_io.c"

#define CHECK_ROUNDS 65536u
#define CHECK_ROOM 256u

static unsigned int s_passed;
static unsigned int s_failed;
static unsigned long long s_walk = 0x9E3779B97F4A7C15ULL;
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

// a fixed walk of 64-bit words (xorshift64), the same on every run
static unsigned long long check_next(void)
{
    s_walk ^= s_walk << 13u;
    s_walk ^= s_walk >> 7u;
    s_walk ^= s_walk << 17u;
    return s_walk;
}

// a word of any width from 0 bits to 64, each width as likely
static unsigned long long check_word(void)
{
    const unsigned int bits = (unsigned int)(check_next() % 65ULL);
    return (bits == 0u) ? 0ULL : (check_next() >> (64u - bits));
}

static KrepFileRead check_read(const unsigned char *bytes, unsigned long long size)
{
    const KrepFileRead read = {.bytes = bytes, .size = size, .at = 0ULL, .mapped = 0};
    return read;
}

// whether the number at `bytes` reads as `value` and takes all `size` bytes
static int check_number(const unsigned char *bytes, unsigned long long size, unsigned long long value)
{
    KrepFileRead read = check_read(bytes, size);
    unsigned long long got = 0ULL;
    return krep_number_read(&read, &got) && (got == value) && (read.at == size);
}

// whether `head` against `base` puts the `size` bytes at `bytes`
static int check_put(const unsigned long long *head, const unsigned long long *base, const unsigned char *bytes,
                     unsigned long long size)
{
    VerbaLinea line = mmgr_line_over((char *)s_bytes, EMBED_SIZEOF(s_bytes));
    int same = krep_head_put(&line, head, base) && (krep_head_bytes(head, base) == size);
    for (unsigned long long at = 0ULL; same && (at < size); at += 1ULL)
    {
        same = (s_bytes[at] == bytes[at]);
    }
    return same;
}

// whether the bytes read as `head` against `base`
static int check_parsed(const unsigned char *bytes, unsigned long long size, const unsigned long long *base,
                        const unsigned long long *head)
{
    KrepFileRead read = check_read(bytes, size);
    unsigned long long got[KREP_CRYSTAL_HEAD_WORDS] = {0ULL};
    int same = krep_head_parsed(&read, base, got);
    for (unsigned int word = 0u; same && (word < KREP_CRYSTAL_HEAD_WORDS); word += 1u)
    {
        same = (got[word] == head[word]);
    }
    return same && (read.at == size);
}

// each number of the walk reads back from its bytes, and krep_length_bytes counts them
static int check_numbers(void)
{
    int holds = 1;
    for (unsigned int round = 0u; holds && (round < CHECK_ROUNDS); round += 1u)
    {
        const unsigned long long value = (round == 0u) ? ~0ULL : check_word();
        VerbaLinea line = mmgr_line_over((char *)s_bytes, EMBED_SIZEOF(s_bytes));
        const unsigned long long size = krep_length_bytes(value);
        holds = krep_length_put(&line, value) && (size <= KREP_LENGTH_BYTES) && check_number(s_bytes, size, value);
    }
    return holds;
}

// heads of the walk against bases that share about half their words
static int check_heads(void)
{
    int holds = 1;
    for (unsigned int round = 0u; holds && (round < CHECK_ROUNDS); round += 1u)
    {
        unsigned long long head[KREP_CRYSTAL_HEAD_WORDS];
        unsigned long long base[KREP_CRYSTAL_HEAD_WORDS];
        const unsigned long long shared = check_next();
        for (unsigned int word = 0u; word < KREP_CRYSTAL_HEAD_WORDS; word += 1u)
        {
            head[word] = check_word();
            base[word] = ((shared >> word) & 1ULL) ? head[word] : check_word();
        }
        VerbaLinea line = mmgr_line_over((char *)s_bytes, EMBED_SIZEOF(s_bytes));
        const unsigned long long size = krep_head_bytes(head, base);
        holds = (size <= KREP_CRYSTAL_HEAD_BYTES_MAX) && krep_head_put(&line, head, base) &&
                check_parsed(s_bytes, size, base, head);
    }
    return holds;
}

// Whether each head that went against a base of all 0 reads against that base, and not against its own words
// (own_base_refused). A shard's first crystal goes so. Each head names a word past its bits, as each extent does
static int check_own_base(void)
{
    int holds = 1;
    for (unsigned int round = 0u; holds && (round < CHECK_ROUNDS); round += 1u)
    {
        unsigned long long head[KREP_CRYSTAL_HEAD_WORDS];
        for (unsigned int word = 0u; word < KREP_CRYSTAL_HEAD_WORDS; word += 1u)
        {
            head[word] = (check_next() & 1ULL) ? check_word() : 0ULL;
        }
        head[KREP_HEAD_EXTENT] |= 1ULL;
        VerbaLinea line = mmgr_line_over((char *)s_bytes, EMBED_SIZEOF(s_bytes));
        holds = krep_head_put(&line, head, krep_no_base) &&
                check_parsed(s_bytes, krep_head_bytes(head, krep_no_base), krep_no_base, head) &&
                !check_parsed(s_bytes, krep_head_bytes(head, krep_no_base), head, head);
    }
    return holds;
}

// Whether the mask and the words of each head that reads from changed bytes put those bytes again (parsed_only). Each
// round changes one byte of a head that the writer put. `taken` counts the heads that still read
static int check_one_form(unsigned int *taken)
{
    int holds = 1;
    *taken = 0u;
    for (unsigned int round = 0u; holds && (round < CHECK_ROUNDS); round += 1u)
    {
        unsigned long long head[KREP_CRYSTAL_HEAD_WORDS];
        unsigned long long base[KREP_CRYSTAL_HEAD_WORDS];
        for (unsigned int word = 0u; word < KREP_CRYSTAL_HEAD_WORDS; word += 1u)
        {
            head[word] = check_word();
            base[word] = (check_next() & 1ULL) ? head[word] : check_word();
        }
        VerbaLinea line = mmgr_line_over((char *)s_bytes, EMBED_SIZEOF(s_bytes));
        const unsigned long long size = krep_head_bytes(head, base);
        holds = krep_head_put(&line, head, base);
        unsigned char changed[KREP_CRYSTAL_HEAD_BYTES_MAX];
        for (unsigned long long at = 0ULL; at < size; at += 1ULL)
        {
            changed[at] = s_bytes[at];
        }
        const unsigned long long place = check_next() % size;
        // half the rounds clear the byte, as a number padded with 0 needs one
        changed[place] = (check_next() & 1ULL) ? (unsigned char)(changed[place] & 0x80u) : (unsigned char)check_next();
        KrepFileRead read = check_read(changed, size);
        unsigned long long got[KREP_CRYSTAL_HEAD_WORDS] = {0ULL};
        if (holds && krep_head_parsed(&read, base, got))
        {
            *taken += 1u;
            KrepFileRead again = check_read(changed, size);
            unsigned long long mask = 0ULL;
            VerbaLinea formed = mmgr_line_over((char *)s_bytes, EMBED_SIZEOF(s_bytes));
            holds = krep_number_read(&again, &mask) && (mask == krep_head_mask(got, base)) &&
                    krep_length_put(&formed, mask);
            for (unsigned int word = 0u; holds && (word < KREP_CRYSTAL_HEAD_WORDS); word += 1u)
            {
                holds = ((mask >> word) & 1ULL) ? krep_length_put(&formed, got[word]) : 1;
            }
            holds = holds && ((unsigned long long)formed.at == read.at);
            for (unsigned long long at = 0ULL; holds && (at < read.at); at += 1ULL)
            {
                holds = (s_bytes[at] == changed[at]);
            }
        }
    }
    return holds;
}

// Whether the reader takes a head of 1,024 lanes of 4-byte floats from a TIFF, with these bits, ranks and basis. The
// head goes through its own bytes, as the head of a shard's first crystal does
static int check_taken(unsigned long long bits, unsigned long long ranks, unsigned long long rank_bits,
                       unsigned long long basis)
{
    const unsigned long long head[KREP_CRYSTAL_HEAD_WORDS] = {
        2ULL,      1ULL, 32ULL, 16ULL, bits,  0ULL,     0ULL, KREP_PARENT_TIFF, KREP_PARENT_ELEMENT(4u, 2u),
        0x7879ULL, 1ULL, 0ULL,  basis, ranks, rank_bits};
    VerbaLinea line = mmgr_line_over((char *)s_bytes, EMBED_SIZEOF(s_bytes));
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineStream stream;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &stream, .bytes = EMBED_SIZEOF(stream), .val = 0);
    unsigned long long got[KREP_CRYSTAL_HEAD_WORDS];
    if (krep_head_put(&line, head, krep_no_base) == 0)
    {
        return -1;
    }
    KrepFileRead read = check_read(s_bytes, krep_head_bytes(head, krep_no_base));
    return krep_crystal_head_from(&read, &read, krep_no_base, &stream, got, &error);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    check_line("number", "65,536 words of 0 to 64 bits read back, and their bytes count", check_numbers());

    // padded_refused and high_bits_refused
    const unsigned char five[1] = {5u};
    const unsigned char padded[2] = {133u, 0u};
    const unsigned char zero[1] = {0u};
    check_line("number", "the reader refuses a byte of 0 after a number, and takes a number of 0",
               check_number(five, 1ULL, 5ULL) && !check_number(padded, 2ULL, 5ULL) && check_number(zero, 1ULL, 0ULL));
    unsigned char ten[11] = {128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 1u, 0u};
    const int top = check_number(ten, 10ULL, 1ULL << 63u);
    ten[9] = 2u;
    KrepFileRead ten_read = check_read(ten, 10ULL);
    unsigned long long dropped = 0ULL;
    check_line("number", "the tenth byte gives bit 63, and the reader refuses the bits above it",
               top && (krep_number_read(&ten_read, &dropped) == 0));
    ten[9] = 128u;
    check_line("number", "the reader refuses a number of 11 bytes", check_number(ten, 11ULL, 0ULL) == 0);

    // head_row, same_row, idle_word_refused and refused_rows
    const unsigned long long row[KREP_CRYSTAL_HEAD_WORDS] = {1ULL, 1ULL,     512ULL, 640ULL, 300ULL, 0ULL, 0ULL, 2ULL,
                                                             2ULL, 31097ULL, 1ULL,   0ULL,   0ULL,   0ULL, 0ULL};
    const unsigned char row_bytes[16] = {159u, 15u, 1u, 1u, 128u, 4u, 128u, 5u, 172u, 2u, 2u, 2u, 249u, 242u, 1u, 1u};
    check_line("head", "the row's bytes are the Lean's, and read back",
               check_put(row, krep_no_base, row_bytes, 16ULL) && check_parsed(row_bytes, 16ULL, krep_no_base, row));
    const unsigned char same_bytes[3] = {16u, 172u, 2u};
    check_line("head", "against itself the row takes its mask and its bits alone",
               check_put(row, row, same_bytes, 3ULL) && check_parsed(same_bytes, 3ULL, row, row));
    const unsigned char idle[4] = {17u, 1u, 172u, 2u};
    check_line("head", "the reader refuses a mask that names a word equal to its base's",
               !check_parsed(idle, 4ULL, row, row));
    check_line("head", "65,536 heads put against a base of all 0 read against it, and not against their own words",
               check_own_base());
    const unsigned char bitless[2] = {1u, 1u};
    const unsigned char beyond[4] = {144u, 128u, 2u, 1u};
    const unsigned char ended[2] = {16u, 172u};
    unsigned long long got[KREP_CRYSTAL_HEAD_WORDS];
    KrepFileRead bitless_read = check_read(bitless, 2ULL);
    KrepFileRead beyond_read = check_read(beyond, 4ULL);
    KrepFileRead ended_read = check_read(ended, 2ULL);
    check_line("head", "the reader refuses a mask with no bits word, one past the head, and bytes that end early",
               (krep_head_parsed(&bitless_read, krep_no_base, got) == 0) &&
                   (krep_head_parsed(&beyond_read, krep_no_base, got) == 0) &&
                   (krep_head_parsed(&ended_read, krep_no_base, got) == 0));
    check_line("head", "65,536 heads against bases that share words read back, 160 bytes at most", check_heads());

    unsigned int taken = 0u;
    const int one_form = check_one_form(&taken);
    check_line("head", "of 65,536 heads with one byte changed, each that reads puts the same bytes again",
               one_form && (taken != 0u) && (taken != CHECK_ROUNDS));

    // lanes_rows
    const unsigned long long cap[4] = {1024ULL, 1024ULL, 1024ULL, 1024ULL};
    const unsigned long long past[4] = {2ULL, 1024ULL, 1048576ULL, 1024ULL};
    const unsigned long long empty[4] = {1ULL, 0ULL, 5ULL, 5ULL};
    const unsigned long long wrap[4] = {1ULL << 32u, 1ULL << 32u, 1ULL, 1ULL};
    check_line("lanes", "the product holds at 2^40, and is 0 past it, at a side of 0, and where it would wrap",
               (krep_lanes(cap) == (1ULL << 40u)) && (krep_lanes(past) == 0ULL) && (krep_lanes(empty) == 0ULL) &&
                   (krep_lanes(wrap) == 0ULL));

    // Ranked: 1,024 lanes hold 65,536 bits at most, and the table starts at the limb after the ranks
    check_line("ranked", "the checks take 65,536 bits over 1,024 lanes, and refuse one more",
               (check_taken(65536ULL, 0ULL, 0ULL, 0ULL) == 1) && (check_taken(65537ULL, 0ULL, 0ULL, 0ULL) == 0));
    check_line("ranked", "the checks refuse bits that would wrap the count of chunks",
               check_taken(~0ULL, 0ULL, 0ULL, 0ULL) == 0);
    check_line("ranked", "the checks take ranks whose table has a bit, and refuse a table of none",
               (check_taken(65ULL, 7ULL, 33ULL, 0ULL) == 1) && (check_taken(64ULL, 7ULL, 33ULL, 0ULL) == 0));
    check_line("ranked", "the checks refuse rank bits with no ranks, and rank bits that would wrap",
               (check_taken(65ULL, 0ULL, 33ULL, 0ULL) == 0) && (check_taken(65ULL, 7ULL, ~0ULL, 0ULL) == 0));

    // Based: the rule, the form, the bits that name nothing, and the crystal
    check_line("based", "the checks take each form of no rule, and refuse a form past the last",
               (check_taken(65ULL, 0ULL, 0ULL, 0x100ULL) == 1) && (check_taken(65ULL, 0ULL, 0ULL, 0x300ULL) == 1) &&
                   (check_taken(65ULL, 0ULL, 0ULL, 0x400ULL) == 0));
    check_line("based", "the checks refuse a rule with a form, a bit of no name, and a crystal with no rule",
               (check_taken(65ULL, 0ULL, 0ULL, 0x101ULL) == 0) && (check_taken(65ULL, 0ULL, 0ULL, 0x10000ULL) == 0) &&
                   (check_taken(65ULL, 0ULL, 0ULL, 1ULL << 32u) == 0));
    check_line("based", "the checks take a rule that names a crystal",
               check_taken(65ULL, 0ULL, 0ULL, (1ULL << 32u) | 1ULL) == 1);

    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  krep_head_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
