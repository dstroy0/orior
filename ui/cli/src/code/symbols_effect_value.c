// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_effect_value.c: the integer that the leaves of a condition give, as the roles of their grammar decide. A
// number takes the base that its leaves name, and an operator binds as tightly as its grammar says. `defined` and a
// name read as the value of the macro that they name. A macro call with arguments expands by the roles of the leaves of
// its value. Brackets and separators follow the roles of their grammar, and each operator does the operation that its
// grammar names. Only the grammar of a plugin tells this file about a language
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "symbols_internal.h"

// A condition that the file reads: the walk, its leaves, their count, the leaf at hand, and how many macros deep the
// read is
typedef struct
{
    CliEffect *effect;
    const CliEffectToken *token;
    unsigned int count;
    unsigned int at;
    unsigned int through;
} CliEffectReadState;
// The leaves that make the value of a call as the call expands, their count and the capacity. Also the texts of the
// joined leaves: a joined leaf reads its text from them once each leaf has its place. One cell holds all of it
typedef struct
{
    CliEffectToken *token;
    unsigned int count;
    unsigned int capacity;
    VerbaLinea joined;
    unsigned int *joined_at;
    int refused;
} CliEffectCalled;
// the max arguments that one call reads, the max leaves of the value of one call, and the bytes of its joined texts
#define CLI_EFFECT_ARGUMENTS 64u
#define CLI_EFFECT_CALLED_MAX 4096u
#define CLI_EFFECT_JOINED_CAPACITY (64ULL << 10u)

typedef struct
{
    CliEffectReadState *read_state;
    const CliEffectReadState *read_state_read;
    unsigned long long roles;
    const CliEffectToken *token;
    const CliEffect *effect;
    unsigned int first;
    unsigned int count;
    CliEffectCalled *called;
    unsigned int joined_at;
    unsigned int *first_pointer;
    unsigned int *end;
    const CliEffectMacro *macro;
    unsigned int macro_at;
    unsigned int min;
} SymbolsEffectValueCtx;
static long long cli_effect_condition(const SymbolsEffectValueCtx *args);

// whether the leaf at hand plays every role of `roles`, CLI_LEAF_ bits its grammar names
EMBED_INLINE int cli_effect_at(const SymbolsEffectValueCtx *args)
{
    unsigned long long roles = args->roles;
    return (args->read_state_read->at < args->read_state_read->count) &&
           ((args->read_state_read->token[args->read_state_read->at].is & roles) == roles);
}

// the number a leaf's digits write in the base its leaf names, a character that is no digit of that base passed over
EMBED_INLINE long long cli_effect_number(const SymbolsEffectValueCtx *args)
{
    unsigned long long value = 0ULL;
    for (unsigned long long at = 0ULL; at < args->token->length; at += 1ULL)
    {
        const char character = args->token->text[at];
        unsigned long long digit;
        // Explicit cast reads the byte as its code point
        if (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)character}))
        {
            digit = (unsigned long long)(character - '0');
        }
        // Explicit cast reads the byte as its code point
        else if (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_LOWER, .byte = (embed_u8)character}))
        {
            digit = (unsigned long long)(character - 'a' + 10);
        }
        // Explicit cast reads the byte as its code point
        else if (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_UPPER, .byte = (embed_u8)character}))
        {
            digit = (unsigned long long)(character - 'A' + 10);
        }
        else
        {
            digit = 64ULL;
        }
        if (digit < args->token->base)
        {
            value = (value * args->token->base) + digit;
        }
    }
    // the integer of a condition is the widest signed one, and its high bit is its sign
    return (long long)value;
}

// a cell of `count` leaves read from the walk's value leaves from `first`, their texts the walk's; EMBED_NULL where the
// cells cannot meet it
EMBED_INLINE CliEffectToken *cli_effect_tokens_get(const SymbolsEffectValueCtx *args)
{
    const CliEffect *effect = args->effect;
    CliEffectToken *const tokens = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)(args->count + 1u) * EMBED_SIZEOF(CliEffectToken), g_code_owner);
    for (unsigned int at = 0u; (tokens != EMBED_NULL) && (at < args->count); at += 1u)
    {
        const CliEffectValueLeaf *const leaf = &effect->value_leaf[args->first + at];
        tokens[at] = (CliEffectToken){
            EMBED_CALL(cli_symbols_internal.effect_text, CliSymbolsCtx, .effect_read = effect, .at_value = leaf->text),
            leaf->length,
            leaf->is,
            leaf->binds,
            leaf->base,
            leaf->does};
    }
    return tokens;
}

// `token` put after the call's leaves; `joined_at` its joined text's place, or 0xffffffff for a text of its own
EMBED_INLINE void cli_effect_called_append(const SymbolsEffectValueCtx *args)
{
    if (args->called->count >= args->called->capacity)
    {
        args->called->refused = 1;
        return;
    }
    args->called->token[args->called->count] = *args->token;
    args->called->joined_at[args->called->count] = args->joined_at;
    args->called->count += 1u;
}

// the leaf `token` joined to the call's last leaf: their texts one after the other made a text of its own, with the
// last leaf's role
EMBED_INLINE void cli_effect_called_join(const SymbolsEffectValueCtx *args)
{
    if (args->called->count == 0u)
    {
        EMBED_CALL(cli_effect_called_append, SymbolsEffectValueCtx, .called = args->called, .token = args->token,
                   .joined_at = 0xffffffffu);
        return;
    }
    CliEffectToken *const last = &args->called->token[args->called->count - 1u];
    const unsigned int was = args->called->joined_at[args->called->count - 1u];
    const char *const before = (was == 0xffffffffu) ? last->text : (args->called->joined.out + was);
    // a call's joined texts are far under 4 GiB
    const unsigned int at = (unsigned int)args->called->joined.at;
    const unsigned long long length = last->length;
    mmgr_line_put_n(&args->called->joined, before, length);
    mmgr_line_put_n(&args->called->joined, args->token->text, args->token->length);
    args->called->refused |= !mmgr_line_ok(&args->called->joined);
    last->length = length + args->token->length;
    args->called->joined_at[args->called->count - 1u] = at;
}

// the arguments of a call whose bracket is the leaf at hand. An argument is the leaves between separators at its depth,
// up to the bracket that closes the call. `first` and `end` hold the first leaf of each argument and the leaf after
// its last. The return is their count, and the read moves past the closing bracket. The return is
// CLI_EFFECT_ARGUMENTS + 1 where no bracket closes the call
EMBED_INLINE unsigned int cli_effect_arguments(const SymbolsEffectValueCtx *args)
{
    args->read_state->at += 1u;
    unsigned int arguments = 0u;
    unsigned int depth = 0u;
    unsigned int from = args->read_state->at;
    for (; args->read_state->at < args->read_state->count; args->read_state->at += 1u)
    {
        const int opens = EMBED_CALL(cli_effect_at, SymbolsEffectValueCtx, .read_state_read = args->read_state,
                                     .roles = CLI_LEAF_OPEN);
        const int closes = EMBED_CALL(cli_effect_at, SymbolsEffectValueCtx, .read_state_read = args->read_state,
                                      .roles = CLI_LEAF_CLOSE);
        if ((closes && (depth == 0u)) ||
            ((depth == 0u) && EMBED_CALL(cli_effect_at, SymbolsEffectValueCtx, .read_state_read = args->read_state,
                                         .roles = CLI_LEAF_SEPARATOR)))
        {
            if (arguments < CLI_EFFECT_ARGUMENTS)
            {
                args->first_pointer[arguments] = from;
                args->end[arguments] = args->read_state->at;
                arguments += 1u;
            }
            from = args->read_state->at + 1u;
            if (closes)
            {
                args->read_state->at += 1u;
                // a call with no leaf between its brackets has no argument
                return ((arguments == 1u) && (args->first_pointer[0] == args->end[0])) ? 0u : arguments;
            }
            continue;
        }
        if (opens)
        {
            depth = depth + 1u;
        }
        else if (closes)
        {
            depth = depth - 1u;
        }
    }
    return CLI_EFFECT_ARGUMENTS + 1u;
}

// the parameter of the macro `macro` whose name is `token`'s text: its place among the parameters, or
// CLI_EFFECT_ARGUMENTS where it names none
EMBED_INLINE unsigned int cli_effect_parameter(const SymbolsEffectValueCtx *args)
{
    const CliEffect *effect = args->effect;
    const char *name = EMBED_CALL(cli_symbols_internal.effect_text, CliSymbolsCtx, .effect_read = effect,
                                  .at_value = args->macro->params);
    for (unsigned int at = 0u; at < args->macro->param_count; at += 1u)
    {
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES});
        if ((length == args->token->length) && EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = name,
                                                          .other_pointer = args->token->text, .size = length))
        {
            return at;
        }
        name += length + 1u;
    }
    return CLI_EFFECT_ARGUMENTS;
}

// the value of a call of the macro `macro`, whose bracket is the leaf at hand. The value of the macro gives the leaves.
// Each name of a parameter becomes the leaves of the argument at its place. A leaf named `rest` becomes the arguments
// past the parameters, with the leaves between them. A leaf named `join` joins the leaves about it into one, and one
// named `quote` makes the leaf after it a string. The call reads the result as a condition, one macro deeper
EMBED_INLINE long long cli_effect_call(const SymbolsEffectValueCtx *args)
{
    CliEffect *const effect = args->read_state->effect;
    unsigned int first[CLI_EFFECT_ARGUMENTS];
    unsigned int end[CLI_EFFECT_ARGUMENTS];
    const unsigned int arguments = EMBED_CALL(cli_effect_arguments, SymbolsEffectValueCtx,
                                              .read_state = args->read_state, .first_pointer = first, .end = end);
    if (arguments > CLI_EFFECT_ARGUMENTS)
    {
        return 0LL;
    }
    const CliEffectMacro macro = effect->macro[args->macro_at];
    CliEffectToken *const value = EMBED_CALL(cli_effect_tokens_get, SymbolsEffectValueCtx, .effect = effect,
                                             .first = macro.first, .count = macro.count);
    // each leaf of the macro's value is for itself or for no more leaves than the arguments span
    const unsigned long long span = (arguments != 0u) ? (unsigned long long)(end[arguments - 1u] - first[0]) : 0ULL;
    const unsigned long long required = ((unsigned long long)macro.count * (span + 1ULL)) + 1ULL;
    const unsigned int capacity = (required < CLI_EFFECT_CALLED_MAX) ? (unsigned int)required : CLI_EFFECT_CALLED_MAX;
    const unsigned long long token_bytes = (unsigned long long)capacity * EMBED_SIZEOF(CliEffectToken);
    const unsigned long long position_bytes = (unsigned long long)capacity * EMBED_SIZEOF(unsigned int);
    char *const cell = (value != EMBED_NULL)
                           ? g_platform_guard->temporary_buf_alloc(
                                 token_bytes + position_bytes + CLI_EFFECT_JOINED_CAPACITY, g_code_owner)
                           : EMBED_NULL;
    if (cell == EMBED_NULL)
    {
        g_platform_guard->buf_release(value, g_code_owner);
        return 0LL;
    }
    CliEffectCalled called = {(CliEffectToken *)(void *)cell,
                              0u,
                              capacity,
                              {cell + token_bytes + position_bytes, CLI_EFFECT_JOINED_CAPACITY, 0ULL},
                              (unsigned int *)(void *)(cell + token_bytes),
                              0};
    int joining = 0;
    int quoting = 0;
    for (unsigned int at = 0u; !called.refused && (at < macro.count); at += 1u)
    {
        const CliEffectToken *const leaf = &value[at];
        if ((leaf->is & CLI_LEAF_JOIN) != 0u)
        {
            joining = 1;
            continue;
        }
        if ((leaf->is & CLI_LEAF_QUOTE) != 0u)
        {
            quoting = 1;
            continue;
        }
        const unsigned int param = ((leaf->is & CLI_LEAF_NAME) != 0u)
                                       ? EMBED_CALL(cli_effect_parameter, SymbolsEffectValueCtx, .effect = effect,
                                                    .macro = &macro, .token = leaf)
                                       : CLI_EFFECT_ARGUMENTS;
        const int rest = macro.rest && ((leaf->is & CLI_LEAF_REMAINDER) != 0u);
        // the leaves this one is for: the argument at the parameter's place, the arguments past them with the
        // commas between, or itself
        unsigned int from = 0u;
        unsigned int to = 1u;
        const CliEffectToken *source = leaf;
        if ((param < arguments) || (rest && (macro.param_count < arguments)))
        {
            source = args->read_state->token;
            from = first[rest ? macro.param_count : param];
            to = end[rest ? (arguments - 1u) : param];
        }
        else if ((param != CLI_EFFECT_ARGUMENTS) || rest)
        {
            // a parameter with no argument, or the arguments past the parameters where there are none, give no
            // leaf
            continue;
        }
        if (quoting)
        {
            // a quoted argument is a string, whose value in a condition is none
            const CliEffectToken string = {"", 0ULL, CLI_LEAF_STRING, 0u, 10u, 0u};
            EMBED_CALL(cli_effect_called_append, SymbolsEffectValueCtx, .called = &called, .token = &string,
                       .joined_at = 0xffffffffu);
            quoting = 0;
            joining = 0;
            continue;
        }
        for (unsigned int each = from; each < to; each += 1u)
        {
            if (joining && (each == from))
            {
                EMBED_CALL(cli_effect_called_join, SymbolsEffectValueCtx, .called = &called, .token = &source[each]);
                joining = 0;
                continue;
            }
            EMBED_CALL(cli_effect_called_append, SymbolsEffectValueCtx, .called = &called, .token = &source[each],
                       .joined_at = 0xffffffffu);
        }
    }
    // each joined leaf's text read from the line
    for (unsigned int at = 0u; at < called.count; at += 1u)
    {
        called.token[at].text =
            (called.joined_at[at] == 0xffffffffu) ? called.token[at].text : (called.joined.out + called.joined_at[at]);
    }
    const long long result = called.refused ? 0LL
                                            : EMBED_CALL(cli_symbols_effect_internal.effect_value, CliSymbolsEffectCtx,
                                                         .effect = effect, .token = called.token, .count = called.count,
                                                         .through = args->read_state->through + 1u);
    g_platform_guard->buf_release(cell, g_code_owner);
    g_platform_guard->buf_release(value, g_code_owner);
    return result;
}

// the value of the macro that the name at `token` names. The leaves of its value read as a condition, one macro deeper.
// A macro with arguments expands where a bracket follows it, and gives 0 where none does. The value is 0 for a name of
// no macro, and 0 where the read is CLI_EFFECT_THROUGH macros deep
EMBED_INLINE long long cli_effect_by_name(const SymbolsEffectValueCtx *args)
{
    const CliEffectToken *token = args->token;
    CliEffect *const effect = args->read_state->effect;
    const unsigned int macro = EMBED_CALL(cli_symbols_name_internal.effect_macro, CliSymbolsNameCtx,
                                          .effect_read = effect, .name = token->text, .length = token->length);
    if ((macro == JSON_NONE) || (args->read_state->through >= CLI_EFFECT_THROUGH))
    {
        return 0LL;
    }
    if (effect->macro[macro].called)
    {
        return EMBED_CALL(cli_effect_at, SymbolsEffectValueCtx, .read_state_read = args->read_state,
                          .roles = CLI_LEAF_OPEN)
                   ? EMBED_CALL(cli_effect_call, SymbolsEffectValueCtx, .read_state = args->read_state,
                                .macro_at = macro)
                   : 0LL;
    }
    CliEffectToken *const value = EMBED_CALL(cli_effect_tokens_get, SymbolsEffectValueCtx, .effect = effect,
                                             .first = effect->macro[macro].first, .count = effect->macro[macro].count);
    const long long result =
        (value != EMBED_NULL)
            ? EMBED_CALL(cli_symbols_effect_internal.effect_value, CliSymbolsEffectCtx, .effect = effect,
                         .token = value, .count = effect->macro[macro].count, .through = args->read_state->through + 1u)
            : 0LL;
    g_platform_guard->buf_release(value, g_code_owner);
    return result;
}

// one value and the operators before it: a bracketed condition, `defined` with a name or a bracketed name, a number,
// or a name. An operator before a value applies to it as its symbol writes
static long long cli_effect_unary(const SymbolsEffectValueCtx *args)
{
    while ((args->read_state->at < args->read_state->count) &&
           ((args->read_state->token[args->read_state->at].is & CLI_LEAF_PREFIX) != 0u))
    {
        args->read_state->at += 1u;
    }
    if (args->read_state->at >= args->read_state->count)
    {
        return 0LL;
    }
    const CliEffectToken *const token = &args->read_state->token[args->read_state->at];
    if (((token->is & CLI_LEAF_UNARY) != 0u) || (token->binds != 0u))
    {
        args->read_state->at += 1u;
        const long long value = cli_effect_unary(args);
        // before a value, an operator that subtracts negates it
        if (token->does == CLI_DOES_NOT)
        {
            return (long long)(value == 0LL);
        }
        if (token->does == CLI_DOES_COMPLEMENT)
        {
            return ~value;
        }
        if (token->does == CLI_DOES_SUBTRACT)
        {
            return -value;
        }
        return value;
    }
    if ((token->is & CLI_LEAF_OPEN) != 0u)
    {
        args->read_state->at += 1u;
        const long long value = cli_effect_condition(args);
        args->read_state->at += EMBED_CALL(cli_effect_at, SymbolsEffectValueCtx, .read_state_read = args->read_state,
                                           .roles = CLI_LEAF_CLOSE)
                                    ? 1u
                                    : 0u;
        return value;
    }
    args->read_state->at += 1u;
    if ((token->is & CLI_LEAF_DEFINED) != 0u)
    {
        const int bracketed = EMBED_CALL(cli_effect_at, SymbolsEffectValueCtx, .read_state_read = args->read_state,
                                         .roles = CLI_LEAF_OPEN);
        args->read_state->at += bracketed ? 1u : 0u;
        const CliEffectToken *const name = (args->read_state->at < args->read_state->count)
                                               ? &args->read_state->token[args->read_state->at]
                                               : EMBED_NULL;
        args->read_state->at += (name != EMBED_NULL) ? 1u : 0u;
        args->read_state->at += (bracketed && EMBED_CALL(cli_effect_at, SymbolsEffectValueCtx,
                                                         .read_state_read = args->read_state, .roles = CLI_LEAF_CLOSE))
                                    ? 1u
                                    : 0u;
        return (name != EMBED_NULL) && (EMBED_CALL(cli_symbols_name_internal.effect_macro, CliSymbolsNameCtx,
                                                   .effect_read = args->read_state->effect, .name = name->text,
                                                   .length = name->length) != JSON_NONE);
    }
    if ((token->is & CLI_LEAF_NUMBER) != 0u)
    {
        // a number's suffix is a leaf of its own after it
        while ((args->read_state->at < args->read_state->count) &&
               ((args->read_state->token[args->read_state->at].is & CLI_LEAF_NUMBER) != 0u))
        {
            args->read_state->at += 1u;
        }
        return EMBED_CALL(cli_effect_number, SymbolsEffectValueCtx, .token = token);
    }
    return ((token->is & (CLI_LEAF_NAME | CLI_LEAF_KEYWORD | CLI_LEAF_TYPE)) != 0u)
               ? EMBED_CALL(cli_effect_by_name, SymbolsEffectValueCtx, .read_state = args->read_state, .token = token)
               : 0LL;
}

// the values that the operators join, where each operator binds at least as tightly as `min`. The call reads those
// that bind more tightly first. Each operator does the operation that its grammar names, and gives 0 where it names
// none
static long long cli_effect_binary(const SymbolsEffectValueCtx *args)
{
    long long left = cli_effect_unary(args);
    while ((args->read_state->at < args->read_state->count) &&
           (args->read_state->token[args->read_state->at].binds >= args->min) &&
           (args->read_state->token[args->read_state->at].binds != 0u))
    {
        const CliEffectToken *const joined = &args->read_state->token[args->read_state->at];
        args->read_state->at += 1u;
        const long long right = EMBED_CALL(cli_effect_binary, SymbolsEffectValueCtx, .read_state = args->read_state,
                                           .min = joined->binds + 1u);
        // a shift past a long long's bits gives 0
        const int shifts = (right >= 0LL) && (right < 63LL);
        const unsigned char does = joined->does;
        switch (does)
        {
        case CLI_DOES_MULTIPLY: {
            left = left * right;
            break;
        }
        case CLI_DOES_DIVIDE: {
            if (right != 0LL)
            {
                left = left / right;
            }
            else
            {
                left = 0LL;
            }
            break;
        }
        case CLI_DOES_REMAINDER: {
            if (right != 0LL)
            {
                left = left % right;
            }
            else
            {
                left = 0LL;
            }
            break;
        }
        case CLI_DOES_ADD: {
            left = left + right;
            break;
        }
        case CLI_DOES_SUBTRACT: {
            left = left - right;
            break;
        }
        case CLI_DOES_SHIFTLEFT: {
            if (shifts)
            {
                left = left << right;
            }
            else
            {
                left = 0LL;
            }
            break;
        }
        case CLI_DOES_SHIFTRIGHT: {
            if (shifts)
            {
                left = left >> right;
            }
            else
            {
                left = 0LL;
            }
            break;
        }
        case CLI_DOES_LESS: {
            left = (long long)(left < right);
            break;
        }
        case CLI_DOES_ATMOST: {
            left = (long long)(left <= right);
            break;
        }
        case CLI_DOES_GREATER: {
            left = (long long)(left > right);
            break;
        }
        case CLI_DOES_ATLEAST: {
            left = (long long)(left >= right);
            break;
        }
        case CLI_DOES_EQUAL: {
            left = (long long)(left == right);
            break;
        }
        case CLI_DOES_UNEQUAL: {
            left = (long long)(left != right);
            break;
        }
        case CLI_DOES_AND: {
            left = (long long)((left != 0LL) && (right != 0LL));
            break;
        }
        case CLI_DOES_OR: {
            left = (long long)((left != 0LL) || (right != 0LL));
            break;
        }
        case CLI_DOES_BITAND: {
            left = left & right;
            break;
        }
        case CLI_DOES_BITXOR: {
            left = left ^ right;
            break;
        }
        case CLI_DOES_BITOR: {
            left = left | right;
            break;
        }
        default: {
            left = 0LL;
            break;
        }
        }
    }
    return left;
}

// a whole condition: the values and the operators. A leaf named `choice` after them chooses between the condition after
// it, up to the leaf named `otherwise`, and the condition after that one
static long long cli_effect_condition(const SymbolsEffectValueCtx *args)
{
    const long long chosen =
        EMBED_CALL(cli_effect_binary, SymbolsEffectValueCtx, .read_state = args->read_state, .min = 1u);
    const unsigned long long is =
        (args->read_state->at < args->read_state->count) ? args->read_state->token[args->read_state->at].is : 0ULL;
    if (((is & CLI_LEAF_CHOICE) == 0u) || ((is & CLI_LEAF_OTHERWISE) != 0u))
    {
        return chosen;
    }
    args->read_state->at += 1u;
    const long long then = cli_effect_condition(args);
    args->read_state->at += ((args->read_state->at < args->read_state->count) &&
                             ((args->read_state->token[args->read_state->at].is & CLI_LEAF_OTHERWISE) != 0u))
                                ? 1u
                                : 0u;
    const long long otherwise = cli_effect_condition(args);
    return (chosen != 0LL) ? then : otherwise;
}

long long cli_effect_value(const CliSymbolsEffectCtx *args)
{
    CliEffectReadState read_state = {args->effect, args->token, args->count, 0u, args->through};
    return EMBED_CALL(cli_effect_condition, SymbolsEffectValueCtx, .read_state = &read_state);
}
