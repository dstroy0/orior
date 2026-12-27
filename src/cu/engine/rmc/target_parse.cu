// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// target_parse.cu: the folder that holds the rulesets. The reader of ruleset_core.h then reads their lines
#include "../../../../includes/platform/platform.h"
#include "../../../../includes/text/parsers/tree_folder.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "target_internal.h"

// The rulesets of the lanes, one a language. A process reads each once from its .krs file in
// src/cu/transpiler/lstar/protocol/table, or in the folder that $CYCLE_RULESETS names. The format is the comment that
// the files of the rulesets open with.
//
// The code generator of each language names each bank of registers that it takes from. It names each register that it
// passes to a form by name, and each form that it writes, with the parameters of each. This is in the schema that its
// class gives the base.
//
// A ruleset that lacks one of them, holds one that they do not name, or gives a form other parameters fails whole. The
// record machine then sends its programs on to another language or the interpreter.
//
// The code stores a form cut at its parameters. A write of one appends its pieces with each argument between them

// the folder of the rulesets. It is $CYCLE_RULESETS where set. Otherwise it is src/cu/transpiler/lstar/protocol/table
// two folders above the folder of this file, in the tree of its build
int ruleset_folder(char *folder, embed_word bytes)
{
    char named[PLATFORM_ENVIRONMENT_BYTES];
    if ((platform_environment("CYCLE_RULESETS", named, EMBED_SIZEOF(named)) != 0ULL) && (named[0] != '\0'))
    {
        const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = named, .cap = EMBED_SIZEOF(named));
        return (length < bytes) &&
               (EMBED_CALL(cellul.copy, CatenaFinitaCfg, .src = named, .cap = bytes, .dst = folder) == length);
    }
    return tree_folder_from(__FILE__, 4u, "src/cu/transpiler/lstar/protocol/table", folder, bytes);
}

unsigned int ruleset_find(const RulesetName *names, unsigned int count, const char *word)
{
    return ruleset_find_span(names, count, word,
                             EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = word, .cap = PLATFORM_TEXT_TO_TERMINATOR));
}

unsigned int ruleset_find_span(const RulesetName *names, unsigned int count, const char *word, embed_word length)
{
    unsigned int found = count;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int same =
            (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = names[at].text, .cap = PLATFORM_TEXT_TO_TERMINATOR) ==
             length) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = names[at].text, .other = word, .bytes = length) == 0);
        found = same ? at : found;
    }
    return found;
}
