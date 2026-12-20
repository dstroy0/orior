// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// chain_test.c: the check of the dot chains. A chain takes the longest front that names a thing, and its verb is the
// rest. A `*` of a row takes one link, and a `*` at the end of a row takes each link after it. The first word in the
// brackets can be a unit. A broken chain is a refusal that leaves the chain empty.
//
// A parent is the longest front of a name before a dot that names a thing. A link that names nothing passes to the
// front before it
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/chain.h"
#include "../../../ui/cli/cli_check.h"

// the codes of the verbs of the check
#define VERB_ATTACHMENT 1u
#define VERB_COLLISION 2u
#define VERB_DRAWORDER 3u
#define VERB_ROTATE 4u
#define VERB_ROTATE_AT 5u
#define VERB_TRANSLATE 6u

// the rows of the check, in the order of their bytes, and the names of the check
#define CHECK_VERBS 6u
#define CHECK_NAMES 4u
static const Reddo2dVerbRow s_verbs[CHECK_VERBS] = {
    {"attachment", VERB_ATTACHMENT}, {"collision.*", VERB_COLLISION}, {"draworder", VERB_DRAWORDER},
    {"rotate", VERB_ROTATE},         {"rotate.at.*", VERB_ROTATE_AT}, {"translate", VERB_TRANSLATE},
};
static Reddo2dNameKey s_names[CHECK_NAMES] = {
    {"hero.arm.left", 2u}, {"hero", 0u}, {"hero.arm.left.sleeve", 3u}, {"hero.arm", 1u}};

// the room of a chain that the check builds past the bytes of a chain
static char s_built[2u * REDDO2D_CHAIN_BYTES];

// The text `front`, then `links` links of one byte with a dot after each, then the text `back`, into s_built. The
// answer is s_built
static const char *chain_built(const char *front, unsigned int links, const char *back)
{
    const size_t front_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = front, .cap = REDDO2D_CHAIN_BYTES);
    const size_t back_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = back, .cap = REDDO2D_CHAIN_BYTES);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_built, .src = front, .bytes = front_length);
    size_t at = front_length;
    for (unsigned int link = 0u; link < links; link += 1u)
    {
        s_built[at] = 'a';
        s_built[at + 1u] = '.';
        at += 2u;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_built[at], .src = back, .bytes = back_length);
    s_built[at + back_length] = '\0';
    return s_built;
}

// the chain `text` read against the names and the rows of the check, into `chain`: the answer of the read
static unsigned int chain_of(const char *text, Reddo2dChain *chain)
{
    // a text of the check is below 2 * REDDO2D_CHAIN_BYTES bytes
    const unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = REDDO2D_STATEMENT);
    return EMBED_CALL(reddo2d_chain.read, Reddo2dChainCfg, .text = text, .length = length, .names = s_names,
                      .names_count = CHECK_NAMES, .verbs = s_verbs, .verbs_count = CHECK_VERBS, .chain_out = chain);
}

// whether the star of `chain` is `text`
static int star_is(const Reddo2dChain *chain, const char *text)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = chain->star, .other = text,
                      .cap = PLATFORM_TEXT_TO_TERMINATOR);
}

// the word `argument` of `chain` as a number from `low` to `high` into `value`: the answer of the read
static unsigned int number_of(const Reddo2dChain *chain, unsigned int argument, double low, double high,
                              double *value)
{
    return EMBED_CALL(reddo2d_chain.number, Reddo2dChainCfg, .chain_read = chain, .argument = argument, .low = low,
                      .high = high, .value_out = value);
}

// the chains that read, with their names, verbs, stars, units and words
static void chains_read_checked(void)
{
    Reddo2dChain chain;
    double value = 0.0;
    cli_check(chain_of("hero.arm.left.rotate(deg -20)", &chain) == REDDO2D_READ,
              "a chain with a unit and a number reads");
    cli_check((chain.name == 2u) && (chain.verb == VERB_ROTATE), "its name is the longest front that names a thing");
    cli_check((chain.unit == REDDO2D_UNIT_DEG) && (chain.arguments == 1u), "the unit leaves one word after it");
    cli_check((number_of(&chain, 0u, -360.0, 360.0, &value) == REDDO2D_READ) && (value == -20.0),
              "and the word is the number -20");
    cli_check(number_of(&chain, 0u, 0.0, 360.0, &value) == REDDO2D_RANGE, "a number below its range is a refusal");

    cli_check(chain_of("hero.arm.rotate.at.shoulder(rad 0.5)", &chain) == REDDO2D_READ,
              "a chain with a star for one link reads");
    cli_check((chain.name == 1u) && (chain.verb == VERB_ROTATE_AT) && star_is(&chain, "shoulder"),
              "the star is the anchor");
    cli_check((number_of(&chain, 0u, -7.0, 7.0, &value) == REDDO2D_READ) && (value == 0.5),
              "a number with a point reads");

    cli_check(chain_of("hero.collision.enemy.bat", &chain) == REDDO2D_READ,
              "a chain with a star at the end of its row reads");
    cli_check((chain.name == 0u) && (chain.verb == VERB_COLLISION) && star_is(&chain, "enemy.bat"),
              "the star at the end takes each link after it");

    cli_check((chain_of("translate(px 3 -2)", &chain) == REDDO2D_READ) && (chain.name == REDDO2D_NONE) &&
                  (chain.verb == VERB_TRANSLATE) && (chain.unit == REDDO2D_UNIT_PX) && (chain.arguments == 2u),
              "a verb alone has no name, and its two words follow the unit");
    cli_check((chain_of("hero.arm.left.sleeve.attachment(sleeve-up)", &chain) == REDDO2D_READ) &&
                  (chain.name == 3u) && (chain.verb == VERB_ATTACHMENT) && (chain.unit == REDDO2D_UNIT_NONE),
              "a chain whose name is a `slot` reads, with a word and no unit");
    cli_check(number_of(&chain, 0u, 0.0, 1.0, &value) == REDDO2D_NUMBER, "a name is no number");
    cli_check(number_of(&chain, 1u, 0.0, 1.0, &value) == REDDO2D_NUMBER, "a word past the words is no number");
}

// the chains that a read refuses, each with its reason
static void chains_refused_checked(void)
{
    Reddo2dChain chain;
    cli_check((chain_of("hero.arm.left.fly", &chain) == REDDO2D_UNKNOWN) && (chain.name == REDDO2D_NONE) &&
                  (chain.verb == REDDO2D_NONE),
              "a verb that no row holds is a refusal that leaves the chain empty");
    cli_check(chain_of("hero..arm.rotate", &chain) == REDDO2D_UNKNOWN, "an empty link is a refusal");
    cli_check(chain_of("", &chain) == REDDO2D_UNKNOWN, "an empty chain is a refusal");
    cli_check(chain_of("hero.rotate(deg 1", &chain) == REDDO2D_WORD_COUNT, "brackets that do not close are a refusal");
    cli_check(chain_of("hero.rotate(1 2 3 4 5 6 7 8 9)", &chain) == REDDO2D_WORD_COUNT,
              "more words than the bound are a refusal");
    cli_check(chain_of(chain_built("hero.", REDDO2D_CHAIN_LINKS - 3u, "rotate"), &chain) == REDDO2D_TEXT_LONG,
              "a chain past its bytes is a refusal");
    cli_check(chain_of(chain_built("", (REDDO2D_CHAIN_BYTES / 2u) - 1u, "a"), &chain) == REDDO2D_UNKNOWN,
              "a chain of the most links that its bytes hold reads to its end");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    Reddo2dNameKey scratch[CHECK_NAMES];
    cli_check(EMBED_CALL(reddo2d_chain.names_sorted, Reddo2dChainCfg, .keys = s_names, .names_count = CHECK_NAMES,
                         .scratch = scratch) == 0u,
              "four names sort with no name twice");
    cli_check(EMBED_CALL(reddo2d_chain.verbs_sorted, Reddo2dChainCfg, .verbs = s_verbs, .verbs_count = CHECK_VERBS),
              "the rows of the check are in order");
    chains_read_checked();
    chains_refused_checked();

    cli_check(EMBED_CALL(reddo2d_chain.parent, Reddo2dChainCfg, .names = s_names, .names_count = CHECK_NAMES,
                         .name = "hero.arm.left.sleeve.cuff.button") == 3u,
              "the parent passes over a link that names nothing to the front before it");
    cli_check(EMBED_CALL(reddo2d_chain.parent, Reddo2dChainCfg, .names = s_names, .names_count = CHECK_NAMES,
                         .name = "hero") == REDDO2D_NONE,
              "a name of one link has no parent");
    cli_check(EMBED_CALL(reddo2d_chain.found, Reddo2dChainCfg, .names = s_names, .names_count = CHECK_NAMES,
                         .name = "hero.arm") == 1u,
              "a name finds its own thing");

    Reddo2dNameKey twice[2] = {{"hero", 0u}, {"hero", 1u}};
    cli_check(EMBED_CALL(reddo2d_chain.names_sorted, Reddo2dChainCfg, .keys = twice, .names_count = 2u,
                         .scratch = scratch) == 1u,
              "a name twice is found by the sort");
    return cli_on_check();
}
