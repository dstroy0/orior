// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// chain.h: the dot chains of the two grammars of reddo2d. A chain is links with a dot between two links, and the
// words in brackets after it, such as `hero.arm.left.rotate(deg -20)`. A chain with no words has no brackets.
//
// The name of a chain is the longest front of it that names a thing of the file. A category of a font program finds
// its parent in the same way. The verb of a chain is the rest of it, a row of the table of verbs of the grammar. A link
// of a row that is `*` takes any one link, and a `*` at the end of a row takes each link after it. The links that a
// `*` takes are the star of the chain. A chain with no name is a verb alone.
//
// The first word in the brackets can be a unit.
//
// Each grammar gives its own table of names and its own table of verbs, and the two grammars share no row (chain.c)
#ifndef REDDO2D_CHAIN_H
#define REDDO2D_CHAIN_H
#include "embed_dispatch_layout.h"
#include "reddo2d.h"

typedef struct Reddo2dChainCfg Reddo2dChainCfg;

// The units of the first word in the brackets: none, degrees, radians, pixels, seconds, milliseconds, and percent
#define REDDO2D_UNIT_NONE 0u
#define REDDO2D_UNIT_DEG 1u
#define REDDO2D_UNIT_RAD 2u
#define REDDO2D_UNIT_PX 3u
#define REDDO2D_UNIT_S 4u
#define REDDO2D_UNIT_MS 5u
#define REDDO2D_UNIT_PERCENT 6u

// A name that a file declares, the place of its record, and its scope. Two names of one scope differ, and two of
// different scopes can be the same. A grammar with one scope has 0 for each name. The name fills REDDO2D_CHAIN_BYTES
// bytes, 0 after its end
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int place;
    unsigned int scope;
} Reddo2dNameKey;

// A row of the table of verbs of a grammar: the verb, 0 after its end, and the code that the grammar gives it. A table
// of rows goes in the order of the verbs' bytes, which reddo2d_chain_verbs_sorted checks
typedef struct
{
    char verb[REDDO2D_CHAIN_BYTES];
    unsigned int code;
} Reddo2dVerbRow;

// A chain as the read gives it. The place of its name, REDDO2D_NONE for a verb alone, and the code of its verb. Then
// the links that a `*` of the row took, empty where the row has none. Then the unit of the words, and the words in the
// brackets after the unit
typedef struct
{
    unsigned int name;
    unsigned int verb;
    char star[REDDO2D_CHAIN_BYTES];
    unsigned int unit;
    unsigned int arguments;
    char argument[REDDO2D_ARGUMENTS][REDDO2D_CHAIN_BYTES];
} Reddo2dChain;

// The chain of `length` bytes at `text` read into `chain_out`. It finds its name among `names`, `names_count` keys in
// the order of their names, and its verb among `verbs`, `verbs_count` rows in order. The answer is REDDO2D_READ, or:
// - REDDO2D_TEXT_LONG for a chain or a word past REDDO2D_CHAIN_BYTES.
// - REDDO2D_WORD_COUNT for more than REDDO2D_ARGUMENTS words, or brackets that do not close at the end.
// - REDDO2D_UNKNOWN for an empty link, or a verb that no row holds.
//
// A refusal leaves the chain empty
unsigned int reddo2d_chain_read(const Reddo2dChainCfg *args);
// The place of the thing that `name` names among the keys of the scope `scope`, REDDO2D_NONE where none. Then the place
// of the parent of `name`: the thing of the longest front of it before a dot, REDDO2D_NONE where no front names a thing
unsigned int reddo2d_chain_found(const Reddo2dChainCfg *args);
unsigned int reddo2d_chain_parent(const Reddo2dChainCfg *args);
// The word `argument` of `chain_read` as a number from `low` to `high` into `value_out`. The answer is REDDO2D_READ,
// REDDO2D_NUMBER for a word that is no number, or REDDO2D_RANGE for a number past its range
unsigned int reddo2d_chain_number(const Reddo2dChainCfg *args);
// `names_count` keys at `keys` put in the order of their names and their scopes, through the room at `scratch`, which
// holds as many. The answer is the place after the first of two keys with one name and one scope, 0 where no two share
// one. Then whether the rows of `verbs` are in order with no row twice: 1, or 0
unsigned int reddo2d_chain_names_sorted(const Reddo2dChainCfg *args);
int reddo2d_chain_verbs_sorted(const Reddo2dChainCfg *args);

struct Reddo2dChainCfg
{
    const char *text;
    unsigned int length;
    const Reddo2dNameKey *names;
    unsigned int names_count;
    const Reddo2dVerbRow *verbs;
    unsigned int verbs_count;
    Reddo2dChain *chain_out;
    const Reddo2dChain *chain_read;
    const char *name;
    unsigned int scope;
    unsigned int argument;
    double low;
    double high;
    double *value_out;
    Reddo2dNameKey *keys;
    void *scratch;
};

typedef struct
{
    unsigned int (*read)(const Reddo2dChainCfg *args);
    unsigned int (*found)(const Reddo2dChainCfg *args);
    unsigned int (*parent)(const Reddo2dChainCfg *args);
    unsigned int (*number)(const Reddo2dChainCfg *args);
    unsigned int (*names_sorted)(const Reddo2dChainCfg *args);
    int (*verbs_sorted)(const Reddo2dChainCfg *args);
} Reddo2dChainNs;
EMBED_TABLE_LAYOUT(Reddo2dChainNs, read, found, parent, number, names_sorted, verbs_sorted);
EMBED_TABLE_STORAGE Reddo2dChainNs reddo2d_chain EMBED_UNUSED = {
    .read = reddo2d_chain_read,
    .found = reddo2d_chain_found,
    .parent = reddo2d_chain_parent,
    .number = reddo2d_chain_number,
    .names_sorted = reddo2d_chain_names_sorted,
    .verbs_sorted = reddo2d_chain_verbs_sorted,
};

#endif
