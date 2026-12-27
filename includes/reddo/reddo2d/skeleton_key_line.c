// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_key_line.c: the start of the statement of a key, `<name>.<timeline>(`. A name with a blank or a bracket
// stands in double quotes. The kind of a constraint can stand before its name, and it does where two constraints of
// different kinds have one name (skeleton_format.md)
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_internal.h"

// the kinds of a constraint, in the order of their codes
static const char *const s_kinds[REDDO2D_CONSTRAINT_KINDS] = {"ik", "transform", "path", "physics", "slider"};

const char *skeleton_constraint_word(unsigned int kind)
{
    return s_kinds[kind];
}

unsigned int skeleton_constraint_kind(StatementWord word)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int kind = 0u; kind < REDDO2D_CONSTRAINT_KINDS; kind += 1u)
    {
        found = statement_word_is(word, s_kinds[kind]) ? kind : found;
    }
    return found;
}

unsigned int skeleton_scope(const Reddo2dSkeleton *skeleton, unsigned int place)
{
    const unsigned int kind = REDDO2D_SKELETON_KIND(place);
    if (kind == REDDO2D_SKELETON_CONSTRAINT)
    {
        return REDDO2D_SCOPE_CONSTRAINT(skeleton->constraints[REDDO2D_SKELETON_INDEX(place)].kind);
    }
    return (kind <= REDDO2D_SKELETON_SLOT) ? REDDO2D_SCOPE_CHAIN
                                           : (REDDO2D_SCOPE_EVENT + (kind - REDDO2D_SKELETON_EVENT));
}

unsigned int skeleton_key_line(const char *text, unsigned int length, SkeletonKeyLine *line)
{
    static const char s_blanks[] = " \t";
    EMBED_CALL(memor.set, MemoriaCfg, .dst = line, .val = 0, .bytes = EMBED_SIZEOF(*line));
    // a span is no longer than the statement, which is below REDDO2D_STATEMENT bytes
    const unsigned int first =
        (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text, .cap = length, .other = s_blanks);
    line->kind =
        (first < length) ? skeleton_constraint_kind((StatementWord){.text = text, .length = first}) : REDDO2D_NONE;
    unsigned int at = 0u;
    if (line->kind != REDDO2D_NONE)
    {
        at = first + (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + first, .cap = length - first,
                                              .other = s_blanks);
    }
    line->from = text + at;
    if ((at < length) && (text[at] == '"'))
    {
        const char *const close =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text + at + 1u, .cap = length - at - 1u, .byte = '"');
        // the quote and the dot after it lie inside the statement
        if ((close == EMBED_NULL) || ((close + 1) >= (text + length)) || (close[1] != '.'))
        {
            return REDDO2D_UNKNOWN;
        }
        line->end = close + 1;
        line->verb = close + 2;
        line->rest = (unsigned int)((text + length) - line->verb);
        return statement_name_set(
            line->name, (StatementWord){.text = text + at + 1u, .length = (unsigned int)(close - text) - at - 1u});
    }
    const char *const open = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text + at, .cap = length - at, .byte = '(');
    // the bracket, where found, lies inside the statement
    const unsigned int links = (open != EMBED_NULL) ? (unsigned int)(open - (text + at)) : (length - at);
    const char *const dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = text + at, .cap = links, .byte = '.');
    const unsigned int named = (dot != EMBED_NULL) ? (unsigned int)(dot - (text + at)) : 0u;
    line->end = text + at + named;
    line->verb = (dot != EMBED_NULL) ? (dot + 1) : (text + at);
    line->rest = (unsigned int)((text + length) - line->verb);
    if (EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + at, .cap = links, .other = s_blanks) != links)
    {
        return REDDO2D_UNKNOWN;
    }
    return statement_name_set(line->name, (StatementWord){.text = text + at, .length = named});
}

const char *skeleton_key_bracket(StatementLine line)
{
    SkeletonKeyLine own;
    return (skeleton_key_line(line.text, line.length, &own) == REDDO2D_READ)
               ? EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = own.verb, .cap = own.rest, .byte = '(')
               : EMBED_NULL;
}

int skeleton_constraint_shared(const Reddo2dSkeleton *skeleton, unsigned int constraint)
{
    const Reddo2dConstraint *const own = &skeleton->constraints[constraint];
    int shared = 0;
    for (unsigned int kind = 0u; kind < REDDO2D_CONSTRAINT_KINDS; kind += 1u)
    {
        shared = shared ||
                 ((kind != own->kind) &&
                  (EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = own->name,
                              .scopes = REDDO2D_SCOPE_BIT(REDDO2D_SCOPE_CONSTRAINT(kind))) != REDDO2D_NONE));
    }
    return shared;
}

void skeleton_constraint_put(VerbaLinea *out, const Reddo2dSkeleton *skeleton, unsigned int constraint)
{
    const Reddo2dConstraint *const own = &skeleton->constraints[constraint];
    const int shared = skeleton_constraint_shared(skeleton, constraint);
    mmgr_line_put(out, shared ? s_kinds[own->kind] : "");
    mmgr_line_put(out, shared ? " " : "");
    statement_name_put(out, own->name);
}
