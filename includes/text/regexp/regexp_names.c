// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// regexp_names.c: the names of the groups of a pattern. A group with a name captures by its number, as each other group
// does. A backreference to a name can come before its group. Thus its node keeps the place of the name, and the end of
// the read gives it the number of the group
#include "regexp_match_internal.h"
#include "regexp_read_internal.h"

// 1 where a name can hold `character`: a letter, a number, `_`, `$`, or a character past ASCII
EMBED_INLINE int name_holds(unsigned int character)
{
    return (character == '$') || (character >= 128u) ||
           EMBED_CALL(regexp_match_internal.regexp_word, RegexpMatchCtx, .character = character);
}

// the names `one` and `other` of the pattern compared: 1 where they are the same
EMBED_INLINE int name_same(const RegexpReader *reader, const RegexpName *one, const RegexpName *other)
{
    return (one->length == other->length) &&
           (memor.cmp(&(MemoriaCfg){.src = &reader->characters[one->from],
                                    .other = &reader->characters[other->from],
                                    .bytes = one->length * EMBED_SIZEOF(reader->characters[0])}) == 0);
}

int regexp_name_read(const RegexpReadNameCtx *args)
{
    RegexpReader *const reader = args->reader;
    // a place in a pattern is below REGEXP_CHARACTERS
    const unsigned int from = (unsigned int)reader->at;
    unsigned int character = 0u;
    while (EMBED_CALL(regexp_read_character_type_internal.peek, RegexpReadLetterTypeCtx, .reader_read = reader,
                      .character = &character) &&
           name_holds(character))
    {
        reader->at += 1ULL;
    }
    // the same bound holds for the end of the name
    const unsigned int length = (unsigned int)reader->at - from;
    const unsigned int first = (length != 0u) ? reader->characters[from] : '0';
    const int number = (first >= '0') && (first <= '9');
    if (number || !EMBED_CALL(regexp_read_internal.eat, RegexpReadCtx, .reader = reader, .required = args->closes))
    {
        EMBED_CALL(regexp_read_error_internal.fail, RegexpReadErrorCtx, .reader = reader,
                   .why = "a group with a wrong name");
        return 0;
    }
    *args->name = (RegexpName){.from = from, .length = length, .group = REGEXP_NONE};
    return 1;
}

int regexp_name_put(const RegexpReadNameCtx *args)
{
    RegexpReader *const reader = args->reader;
    for (unsigned int at = 0u; at < reader->names; at += 1u)
    {
        if (name_same(reader, &reader->name[at], args->name))
        {
            EMBED_CALL(regexp_read_error_internal.fail, RegexpReadErrorCtx, .reader = reader,
                       .why = "two groups of one name");
            return 0;
        }
    }
    // a pattern has fewer names than groups, and the table has room for each group
    reader->name[reader->names] = *args->name;
    reader->names += 1u;
    return 1;
}

unsigned int regexp_name_back(const RegexpReadNameCtx *args)
{
    RegexpName name;
    if (!EMBED_CALL(regexp_read_name_internal.read, RegexpReadNameCtx, .reader = args->reader, .closes = args->closes,
                    .name = &name))
    {
        return REGEXP_FAILED;
    }
    const unsigned int made =
        EMBED_CALL(regexp_read_type_internal.node, RegexpReadTypeCtx, .reader = args->reader, .type = REGEXP_BACK);
    if (made != REGEXP_FAILED)
    {
        // the node has no group until the end of the read. It keeps the name in the fields that its type does not use
        args->reader->regexp->node[made].first = name.from;
        args->reader->regexp->node[made].count = name.length;
    }
    return made;
}

int regexp_names_given(const RegexpReadNameCtx *args)
{
    RegexpReader *const reader = args->reader;
    for (unsigned int index = 0u; index < reader->regexp->nodes; index += 1u)
    {
        RegexpNode *const node = &reader->regexp->node[index];
        const RegexpName wanted = {.from = node->first, .length = node->count, .group = REGEXP_NONE};
        const int open = (node->type == REGEXP_BACK) && (node->group == REGEXP_NONE);
        for (unsigned int at = 0u; open && (node->group == REGEXP_NONE) && (at < reader->names); at += 1u)
        {
            node->group = name_same(reader, &reader->name[at], &wanted) ? reader->name[at].group : REGEXP_NONE;
        }
        if (open && (node->group == REGEXP_NONE))
        {
            EMBED_CALL(regexp_read_error_internal.fail, RegexpReadErrorCtx, .reader = reader,
                       .why = "a backreference to a name of no group");
            return 0;
        }
        node->first = open ? 0u : node->first;
        node->count = open ? 0u : node->count;
    }
    return 1;
}
