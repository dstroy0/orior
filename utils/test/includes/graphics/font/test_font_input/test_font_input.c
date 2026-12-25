// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_font_input.c: the inputs of a font program. The read takes input blocks and refuses a broken one. A kana input
// commits each sign when it is whole, and a Hangul input composes syllables
#include "includes/graphics/font/font_input.h"
#include "includes/platform/owners.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static FontProgram s_program;
static FontInputState s_state;

// a program with two inputs: kana by romaji, and Hangul by the jamo of its keys
static const char s_inputs[] = "font inputs\n"
                               "input kana ja-JP\n"
                               "key ka U+304B\n"
                               "key a U+3042\n"
                               "key ki U+304D\n"
                               "key n U+3093\n"
                               "key na U+306A\n"
                               "end\n"
                               "input hangul ko-KR\n"
                               "compose hangul\n"
                               "key r U+3131\n"
                               "key k U+314F\n"
                               "key s U+3134\n"
                               "key h U+3157\n"
                               "key t U+3145\n"
                               "pair U+3157 U+314F U+3158\n"
                               "pair U+3131 U+3145 U+3133\n"
                               "end\n";

static unsigned int read_text(const char *text, unsigned int *line)
{
    const unsigned long long size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 1u << 16u);
    return EMBED_CALL(font_program.read, FontProgramCfg, .text = text, .size = size, .owner = g_checks_owner,
                      .program_out = &s_program, .line_out = line);
}

// the input `input` of the program begun
static void begun(unsigned int input)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text(s_inputs, &line));
    EMBED_CALL(font_input.begin, FontInputCfg, .state = &s_state, .program = &s_program, .input = input);
}

// the answer of a key of the kind `kind`, with the byte `byte` for a typed key
static unsigned int keyed(unsigned int kind, char byte)
{
    return EMBED_CALL(font_input.key, FontInputCfg, .state = &s_state, .kind = kind, .byte = byte);
}

// each byte of `text` typed, with the bits of every answer joined
static unsigned int typed(const char *text)
{
    unsigned int changed = 0u;
    for (const char *at = text; *at != '\0'; at += 1)
    {
        changed |= keyed(FONT_INPUT_TYPED, *at);
    }
    return changed;
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
    EMBED_CALL(font_program.release, FontProgramCfg, .program = &s_program);
}

void test_the_read_takes_inputs_with_their_keys_sorted(void)
{
    unsigned int line = 99u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text(s_inputs, &line));
    TEST_ASSERT_EQUAL_UINT(2u, s_program.inputs);
    TEST_ASSERT_EQUAL_UINT(10u, s_program.keys);
    TEST_ASSERT_EQUAL_UINT(2u, s_program.pairs);
    const FontInput *const kana = &s_program.input[0];
    TEST_ASSERT_EQUAL_STRING("kana", kana->name);
    TEST_ASSERT_EQUAL_STRING("ja-JP", kana->tag);
    TEST_ASSERT_EQUAL_UINT(5u, kana->keys);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("a", s_program.key[kana->key_first].keys, "the keys of an input go in order");
    TEST_ASSERT_EQUAL_STRING("na", s_program.key[kana->key_first + 4u].keys);
    TEST_ASSERT_TRUE(s_program.input[1].hangul);
    TEST_ASSERT_EQUAL_UINT(0x3133u, s_program.pair[s_program.input[1].pair_first].joined);
}

void test_the_read_refuses_a_broken_input(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_TWICE, read_text("font f\ninput a\nkey k U+41\nkey k U+42\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_UNKNOWN, read_text("font f\ninput a\ndictionary x\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(3u, line);
    TEST_ASSERT_EQUAL_UINT(FONT_TEXT_LONG, read_text("font f\ninput a\nkey abcdefgh U+41\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_TWICE, read_text("font f\ninput a\nend\ninput a\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_UNKNOWN, read_text("font f\ninput A\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_BLOCK, read_text("font f\ninput a\nkey k U+41\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_UNKNOWN, read_text("font f\ninput a\nline 0 0 1 1\nend\n", &line));
}

void test_a_kana_input_commits_each_sign_when_it_is_whole(void)
{
    begun(0u);
    unsigned int changed = typed("k");
    TEST_ASSERT_EQUAL_UINT(FONT_INPUT_TAKEN | FONT_INPUT_COMPOSED, changed);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("k", s_state.compose, "a key that begins a longer key waits");
    changed = typed("a");
    TEST_ASSERT_TRUE(changed & FONT_INPUT_COMMITTED);
    TEST_ASSERT_EQUAL_STRING("\xe3\x81\x8b", s_state.commit);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_state.compose_length);
    (void)typed("n");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("n", s_state.compose, "n waits, as na begins with it");
    changed = typed("k");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("\xe3\x82\x93", s_state.commit, "n before k is a sign of its own");
    TEST_ASSERT_EQUAL_STRING("k", s_state.compose);
    changed = keyed(FONT_INPUT_ESCAPE, 0);
    TEST_ASSERT_TRUE(changed & FONT_INPUT_CANCELLED);
    TEST_ASSERT_EQUAL_UINT_MESSAGE(0u, keyed(FONT_INPUT_BACK, 0), "with no composition the view takes Back");
    TEST_ASSERT_EQUAL_UINT_MESSAGE(0u, keyed(FONT_INPUT_TYPED, '3'), "a byte that no key begins goes to the view");
}

void test_a_hangul_input_composes_syllables(void)
{
    begun(1u);
    (void)typed("rks");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("\xea\xb0\x84", s_state.compose, "r k s compose one syllable");
    const unsigned int changed = typed("k");
    TEST_ASSERT_TRUE(changed & FONT_INPUT_COMMITTED);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("\xea\xb0\x80", s_state.commit, "a vowel takes the last consonant forward");
    TEST_ASSERT_EQUAL_STRING("\xeb\x82\x98", s_state.compose);
    (void)keyed(FONT_INPUT_ESCAPE, 0);
    (void)typed("rhk");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("\xea\xb3\xbc", s_state.compose, "two vowels of a pair join");
    (void)keyed(FONT_INPUT_ESCAPE, 0);
    (void)typed("rkrt");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("\xea\xb0\x83", s_state.compose, "two last consonants of a pair join");
    (void)typed("k");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("\xea\xb0\x81", s_state.commit, "the second consonant of a pair goes forward");
    TEST_ASSERT_EQUAL_STRING("\xec\x82\xac", s_state.compose);
    (void)keyed(FONT_INPUT_BACK, 0);
    TEST_ASSERT_EQUAL_STRING("\xe3\x85\x85", s_state.compose);
    const unsigned int entered = keyed(FONT_INPUT_ENTER, 0);
    TEST_ASSERT_EQUAL_UINT(FONT_INPUT_TAKEN, entered & FONT_INPUT_TAKEN);
    TEST_ASSERT_EQUAL_STRING("\xe3\x85\x85", s_state.commit);
}
