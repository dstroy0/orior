// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// chain.c: the read of a dot chain. The read finds the name first, from the whole chain down to its first link. It
// finds each front by a binary search in the keys of the grammar. The rest of the chain is the verb. The read finds
// the verb as it is, then with a `*` in place of one link, from the last link to the first. Then it finds the verb
// with a `*` in place of the links from one link to the end.
//
// Each search is a binary search in the rows of the grammar. The shape of the search is the search of the parent of a
// category in font_program.c
#include "chain.h"
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// A link holds one byte at least, and a dot follows each link but the last. Thus a chain holds no more links than the
// bound
_Static_assert((REDDO2D_CHAIN_LINKS * 2u) >= REDDO2D_CHAIN_BYTES, "REDDO2D_CHAIN_LINKS must hold each link of a chain");

// the bytes between two words in the brackets, the bytes that no link holds, and the bytes of a number
static const char s_between[] = " \t\r,";
static const char s_not_link[] = " \t\r()";
static const char s_number[] = "+-.0123456789";
static const char s_digits[] = "0123456789";

// the words of the units, in the order of their codes. The code 0 has no word
#define CHAIN_UNITS 7u
static const char *const s_units[CHAIN_UNITS] = {"", "deg", "rad", "px", "s", "ms", "percent"};

typedef struct
{
    const Reddo2dNameKey *names;
    unsigned int names_count;
    const Reddo2dVerbRow *verbs;
    unsigned int verbs_count;
    const char *text;
    unsigned int length;
    char *dst;
    unsigned int capacity;
    const Reddo2dNameKey *sought;
    const Reddo2dVerbRow *row;
    Reddo2dChain *chain;
} ChainCtx;

// the order of two keys by their names and then by their scopes, and of two rows by their verbs
static int chain_name_order(const void *left, const void *right)
{
    const Reddo2dNameKey *const one = (const Reddo2dNameKey *)left;
    const Reddo2dNameKey *const other = (const Reddo2dNameKey *)right;
    const int names =
        (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->name, .other = other->name, .bytes = REDDO2D_CHAIN_BYTES);
    return (names != 0) ? names : ((one->scope < other->scope) ? -1 : ((one->scope > other->scope) ? 1 : 0));
}

static int chain_verb_order(const void *left, const void *right)
{
    return (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = ((const Reddo2dVerbRow *)left)->verb,
                           .other = ((const Reddo2dVerbRow *)right)->verb, .bytes = REDDO2D_CHAIN_BYTES);
}

// `length` bytes at `text` copied into `dst`, which holds `capacity` bytes, with 0 in each byte after them. The answer
// is REDDO2D_READ, or REDDO2D_TEXT_LONG where the bytes and their end do not fit
EMBED_INLINE unsigned int chain_copied(const ChainCtx *args)
{
    if (args->length >= args->capacity)
    {
        return REDDO2D_TEXT_LONG;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->dst, .val = 0, .bytes = args->capacity);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->dst, .src = args->text, .bytes = args->length);
    return REDDO2D_READ;
}

// the place of the key whose name is the name of `sought`, by a binary search, REDDO2D_NONE where no key has it
EMBED_INLINE unsigned int chain_key_found(const ChainCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = args->names_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = chain_name_order(&args->names[middle], args->sought);
        if (order == 0)
        {
            return args->names[middle].place;
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return REDDO2D_NONE;
}

// the code of the row whose verb is the verb of `row`, by a binary search, REDDO2D_NONE where no row has it
EMBED_INLINE unsigned int chain_row_found(const ChainCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = args->verbs_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = chain_verb_order(&args->verbs[middle], args->row);
        if (order == 0)
        {
            return args->verbs[middle].code;
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return REDDO2D_NONE;
}

// The check that the `length` bytes at `text` are links with one dot between two links. Each link holds a byte, and no
// byte is a blank or a bracket. The answer is REDDO2D_READ, or REDDO2D_UNKNOWN
EMBED_INLINE unsigned int chain_links_checked(const ChainCtx *args)
{
    const embed_word whole =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = args->text, .cap = args->length, .other = s_not_link);
    if ((args->length == 0u) || (whole != args->length) || (args->text[0] == '.') ||
        (args->text[args->length - 1u] == '.') ||
        (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = args->text, .cap = args->length, .other = "..",
                    .other_len = 2u) != EMBED_NULL))
    {
        return REDDO2D_UNKNOWN;
    }
    return REDDO2D_READ;
}

// The row of the verb of `length` bytes at `text`, with a `*` in place of the links from `from` to `to`. The links
// from `from` to `to` go into the star of the chain. The answer is the code of the row, REDDO2D_NONE where none
typedef struct
{
    const ChainCtx *search;
    unsigned int from;
    unsigned int to;
} ChainStarCtx;
EMBED_INLINE unsigned int chain_star_found(const ChainStarCtx *args)
{
    const ChainCtx *const search = args->search;
    Reddo2dVerbRow row;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &row, .val = 0, .bytes = EMBED_SIZEOF(row));
    // the front, the `*` and the back are the verb less its star and one byte, inside the row
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = row.verb, .src = search->text, .bytes = args->from);
    row.verb[args->from] = '*';
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = row.verb + args->from + 1u, .src = search->text + args->to,
               .bytes = search->length - args->to);
    const unsigned int code =
        EMBED_CALL(chain_row_found, ChainCtx, .verbs = search->verbs, .verbs_count = search->verbs_count, .row = &row);
    if (code != REDDO2D_NONE)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = search->chain->star, .src = search->text + args->from,
                   .bytes = args->to - args->from);
    }
    return code;
}

// The row of the verb of `length` bytes at `text`. The search takes the verb as it is first. Then it takes a `*` for
// one link, from the last link to the first. Then it takes a `*` for the links from one link to the end. The answer is
// the code of the row, REDDO2D_NONE where none
EMBED_INLINE unsigned int chain_verb_found(const ChainCtx *args)
{
    Reddo2dVerbRow row;
    if (EMBED_CALL(chain_copied, ChainCtx, .text = args->text, .length = args->length, .dst = row.verb,
                   .capacity = REDDO2D_CHAIN_BYTES) != REDDO2D_READ)
    {
        return REDDO2D_NONE;
    }
    unsigned int code =
        EMBED_CALL(chain_row_found, ChainCtx, .verbs = args->verbs, .verbs_count = args->verbs_count, .row = &row);
    // the start of each link of the verb, and the start past the last link
    unsigned int start[REDDO2D_CHAIN_LINKS + 1u];
    unsigned int links = 0u;
    for (unsigned int at = 0u; at <= args->length;)
    {
        start[links] = at;
        links += 1u;
        const char *const dot =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = args->text + at, .cap = args->length - at, .byte = '.');
        // the dot, where found, lies inside the verb
        at = ((dot != EMBED_NULL) && (dot < args->text + args->length)) ? (unsigned int)(dot - args->text) + 1u
                                                                        : args->length + 1u;
    }
    start[links] = args->length + 1u;
    for (unsigned int link = links; (code == REDDO2D_NONE) && (link > 0u); link -= 1u)
    {
        code = EMBED_CALL(chain_star_found, ChainStarCtx, .search = args, .from = start[link - 1u],
                          .to = start[link] - 1u);
    }
    // the `*` at the end takes the last two links first, and the whole verb last
    for (unsigned int link = links - 1u; (code == REDDO2D_NONE) && (link > 0u); link -= 1u)
    {
        code = EMBED_CALL(chain_star_found, ChainStarCtx, .search = args, .from = start[link - 1u], .to = args->length);
    }
    return code;
}

// The words of `length` bytes at `text` into the arguments of the chain, and the unit of the first where it names one.
// A word in double quotes holds its blanks and commas. The answer is REDDO2D_READ, REDDO2D_WORD_COUNT past
// REDDO2D_ARGUMENTS, REDDO2D_TEXT_LONG, or REDDO2D_UNKNOWN for a quote that does not close
EMBED_INLINE unsigned int chain_arguments_read(const ChainCtx *args)
{
    Reddo2dChain *const chain = args->chain;
    unsigned int at = 0u;
    while (at < args->length)
    {
        // a span is no longer than the words, which are below REDDO2D_STATEMENT bytes
        at += (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = args->text + at, .cap = args->length - at,
                                       .other = s_between);
        if (at >= args->length)
        {
            break;
        }
        if (chain->arguments >= REDDO2D_ARGUMENTS)
        {
            return REDDO2D_WORD_COUNT;
        }
        const int quoted = args->text[at] == '"';
        // the byte after the quote is at the end of the words at most
        at += quoted ? 1u : 0u;
        // a word is no longer than the words, which are below REDDO2D_STATEMENT bytes
        const unsigned int word =
            (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = args->text + at, .cap = args->length - at,
                                     .other = quoted ? "\"" : s_between);
        if (quoted && ((at + word) >= args->length))
        {
            return REDDO2D_UNKNOWN;
        }
        if (EMBED_CALL(chain_copied, ChainCtx, .text = args->text + at, .length = word,
                       .dst = chain->argument[chain->arguments], .capacity = REDDO2D_CHAIN_BYTES) != REDDO2D_READ)
        {
            return REDDO2D_TEXT_LONG;
        }
        chain->arguments += 1u;
        at += word + (quoted ? 1u : 0u);
    }
    for (unsigned int unit = 1u; (chain->arguments != 0u) && (unit < CHAIN_UNITS); unit += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = chain->argument[0], .other = s_units[unit],
                       .cap = PLATFORM_TEXT_TO_TERMINATOR))
        {
            chain->unit = unit;
            // each word after the unit moves one place to the front
            for (unsigned int word = 1u; word < chain->arguments; word += 1u)
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = chain->argument[word - 1u], .src = chain->argument[word],
                           .bytes = REDDO2D_CHAIN_BYTES);
            }
            chain->arguments -= 1u;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = chain->argument[chain->arguments], .val = 0,
                       .bytes = REDDO2D_CHAIN_BYTES);
            break;
        }
    }
    return REDDO2D_READ;
}

// The chain of `length` bytes at `text` with its name found, longest front first, and its verb and star after it. The
// answer is REDDO2D_READ, or why not
EMBED_INLINE unsigned int chain_named(const ChainCtx *args)
{
    Reddo2dChain *const chain = args->chain;
    Reddo2dNameKey front;
    if (EMBED_CALL(chain_copied, ChainCtx, .text = args->text, .length = args->length, .dst = front.name,
                   .capacity = REDDO2D_CHAIN_BYTES) != REDDO2D_READ)
    {
        return REDDO2D_TEXT_LONG;
    }
    front.scope = 0u;
    unsigned int verb_at = 0u;
    const char *dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = front.name, .cap = args->length, .byte = '.');
    while (dot != EMBED_NULL)
    {
        // the dot lies inside the name, and the bytes from it to the end become 0
        const unsigned int cut = (unsigned int)(dot - front.name);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = front.name + cut, .val = 0, .bytes = REDDO2D_CHAIN_BYTES - cut);
        chain->name = EMBED_CALL(chain_key_found, ChainCtx, .names = args->names, .names_count = args->names_count,
                                 .sought = &front);
        if (chain->name != REDDO2D_NONE)
        {
            verb_at = cut + 1u;
            break;
        }
        dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = front.name, .cap = cut, .byte = '.');
    }
    chain->verb = EMBED_CALL(chain_verb_found, ChainCtx, .verbs = args->verbs, .verbs_count = args->verbs_count,
                             .text = args->text + verb_at, .length = args->length - verb_at, .chain = chain);
    return (chain->verb != REDDO2D_NONE) ? REDDO2D_READ : REDDO2D_UNKNOWN;
}

unsigned int reddo2d_chain_read(const Reddo2dChainCfg *args)
{
    Reddo2dChain *const chain = args->chain_out;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = chain, .val = 0, .bytes = EMBED_SIZEOF(*chain));
    chain->name = REDDO2D_NONE;
    chain->verb = REDDO2D_NONE;
    const char *const open =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = args->text, .cap = args->length, .byte = '(');
    // the bracket, where found, lies inside the text
    const unsigned int links =
        ((open != EMBED_NULL) && (open < args->text + args->length)) ? (unsigned int)(open - args->text) : args->length;
    unsigned int answer = (args->length == 0u) ? REDDO2D_UNKNOWN : REDDO2D_READ;
    if ((answer == REDDO2D_READ) && (links != args->length) && (args->text[args->length - 1u] != ')'))
    {
        answer = REDDO2D_WORD_COUNT;
    }
    answer = (answer == REDDO2D_READ) ? EMBED_CALL(chain_links_checked, ChainCtx, .text = args->text, .length = links)
                                      : answer;
    answer = (answer == REDDO2D_READ)
                 ? EMBED_CALL(chain_named, ChainCtx, .names = args->names, .names_count = args->names_count,
                              .verbs = args->verbs, .verbs_count = args->verbs_count, .text = args->text,
                              .length = links, .chain = chain)
                 : answer;
    if ((answer == REDDO2D_READ) && (links != args->length))
    {
        answer = EMBED_CALL(chain_arguments_read, ChainCtx, .text = args->text + links + 1u,
                            .length = args->length - links - 2u, .chain = chain);
    }
    if (answer != REDDO2D_READ)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = chain, .val = 0, .bytes = EMBED_SIZEOF(*chain));
        chain->name = REDDO2D_NONE;
        chain->verb = REDDO2D_NONE;
    }
    return answer;
}

unsigned int reddo2d_chain_found(const Reddo2dChainCfg *args)
{
    Reddo2dNameKey sought;
    // a name is far below 2^32 bytes, which REDDO2D_CHAIN_BYTES bounds
    const unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->name, .cap = REDDO2D_CHAIN_BYTES);
    if (EMBED_CALL(chain_copied, ChainCtx, .text = args->name, .length = length, .dst = sought.name,
                   .capacity = REDDO2D_CHAIN_BYTES) != REDDO2D_READ)
    {
        return REDDO2D_NONE;
    }
    sought.scope = args->scope;
    return EMBED_CALL(chain_key_found, ChainCtx, .names = args->names, .names_count = args->names_count,
                      .sought = &sought);
}

unsigned int reddo2d_chain_parent(const Reddo2dChainCfg *args)
{
    Reddo2dNameKey front;
    // a name is far below 2^32 bytes, which REDDO2D_CHAIN_BYTES bounds
    const unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->name, .cap = REDDO2D_CHAIN_BYTES);
    if (EMBED_CALL(chain_copied, ChainCtx, .text = args->name, .length = length, .dst = front.name,
                   .capacity = REDDO2D_CHAIN_BYTES) != REDDO2D_READ)
    {
        return REDDO2D_NONE;
    }
    front.scope = args->scope;
    const char *dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = front.name, .cap = length, .byte = '.');
    while (dot != EMBED_NULL)
    {
        // the dot lies inside the name, and the bytes from it to the end become 0
        const unsigned int cut = (unsigned int)(dot - front.name);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = front.name + cut, .val = 0, .bytes = REDDO2D_CHAIN_BYTES - cut);
        const unsigned int found = EMBED_CALL(chain_key_found, ChainCtx, .names = args->names,
                                              .names_count = args->names_count, .sought = &front);
        if (found != REDDO2D_NONE)
        {
            return found;
        }
        dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = front.name, .cap = cut, .byte = '.');
    }
    return REDDO2D_NONE;
}

unsigned int reddo2d_chain_number(const Reddo2dChainCfg *args)
{
    if (args->argument >= args->chain_read->arguments)
    {
        return REDDO2D_NUMBER;
    }
    const char *const word = args->chain_read->argument[args->argument];
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = word, .cap = REDDO2D_CHAIN_BYTES);
    const embed_word digits_at = ((word[0] == '-') || (word[0] == '+')) ? 1u : 0u;
    if ((length == digits_at) ||
        (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = word, .cap = length, .other = s_number) != length) ||
        (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = word + digits_at, .cap = length - digits_at,
                    .other = s_digits) == 0u))
    {
        return REDDO2D_NUMBER;
    }
    const char *end = EMBED_NULL;
    const double value = EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = word, .end = &end);
    if (end != word + length)
    {
        return REDDO2D_NUMBER;
    }
    if ((value < args->low) || (value > args->high))
    {
        return REDDO2D_RANGE;
    }
    *args->value_out = value;
    return REDDO2D_READ;
}

unsigned int reddo2d_chain_names_sorted(const Reddo2dChainCfg *args)
{
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = args->keys, .scratch = args->scratch,
                     .bytes = EMBED_SIZEOF(Reddo2dNameKey), .count = args->names_count, .order = chain_name_order);
    for (unsigned int at = 1u; at < args->names_count; at += 1u)
    {
        if (chain_name_order(&args->keys[at - 1u], &args->keys[at]) == 0)
        {
            return at;
        }
    }
    return 0u;
}

int reddo2d_chain_verbs_sorted(const Reddo2dChainCfg *args)
{
    for (unsigned int at = 1u; at < args->verbs_count; at += 1u)
    {
        if (chain_verb_order(&args->verbs[at - 1u], &args->verbs[at]) >= 0)
        {
            return 0;
        }
    }
    return 1;
}
