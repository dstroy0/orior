// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// keyed.h: texts stored by a key, each with a second text beside it. The servers keep each file's diagnostics, its
// findings and its text this way, by the file's key and its URI.
//
// The store keeps each entry whole in one movable cell that it owns. The cell holds its key, its second text and its
// text one after another, each with a 0 at its end. An entry put again gives its old cell back. The call refuses and
// reports a put that the cellblock or the entries cannot fit, with the store's name.
//
// A reader gets the entry: its cell, the token that the movable reads, writes and compares take, and where its three
// texts start in it. This file guards nothing of a store's own. The owner of each store reads and writes it in jobs
// of a ring of its own (keyed.c).
#ifndef KEYED_H
#define KEYED_H
#include "../command_line/cli_internal.h"
#include "../../../../includes/pool/pool.h"
#include "embed_dispatch_layout.h"

typedef struct CliKeyedKeyAdjacentCfg CliKeyedKeyAdjacentCfg;
typedef struct CliKeyedKeyCfg CliKeyedKeyCfg;
typedef struct CliKeyedNameCfg CliKeyedNameCfg;
typedef struct CliKeyedEachCfg CliKeyedEachCfg;
typedef struct CliKeyedCfg CliKeyedCfg;

// An entry: whether it contains one, the hash of its key, its cell and the cell's size. Also its key's size, with the
// key at 0 in the cell, and its second text's size, with that text at `key_size` + 1. Last, its text's size, with the
// text at `text_at`
typedef struct
{
    int used;
    unsigned int hash;
    const CarcerMovableEntry *cell;
    unsigned long long size;
    unsigned int key_size;
    unsigned int adjacent_size;
    unsigned long long text_at;
    unsigned long long text_size;
} CliKeyedEntry;

// what `each` gets for each entry of a store: the caller's context and the entry
typedef struct
{
    void *context;
    CliKeyedEntry entry;
} CliEachKeyedEntryCfg;

// the entries a page of a store's contains, the max pages a store takes, and no place
#define CLI_KEYED_PAGE 256u
#define CLI_KEYED_PAGES 256u
#define CLI_KEYED_NONE 0xffffffffu

// Texts stored by a key: the store's name, which the report of a refused put names. Also the entries in pages of
// CLI_KEYED_PAGE. Each page is a movable cell, taken when the store takes its first place, and given back as the store
// empties. Then how many places the store ever took, and the max there are, at max CLI_KEYED_PAGE pages of them.
//
// The order is a movable cell of `ordered` records, one for each entry in use, sorted by the hash and the size of its
// key. Each change to the entries sorts it again, and a binary search of it finds a key
typedef struct
{
    const char *name;
    const CarcerMovableEntry *page[CLI_KEYED_PAGES];
    unsigned int entries;
    unsigned int entries_max;
    const CarcerMovableEntry *order;
    unsigned int ordered;
} CliKeyed;

// the bytes of every key and the text beside it, each ended by a 0; and the entry at `at` taken out
unsigned long long cli_keyed_listing_size(const CliKeyedCfg *args);
void cli_keyed_remove_at(const CliKeyedCfg *args);
// the texts made empty, at max `entries_max` of them
void cli_keyed_begin(const CliKeyedNameCfg *args);
// `size` bytes of `text`, or of `text_cell` from `text_at` where the caller gives that, stored under `key` with
// `adjacent`. They take the place of what it contained. 1, or 0 with a report where they do not fit
int cli_keyed_append(const CliKeyedKeyAdjacentCfg *args);
// the place of the entry stored under `key`, CLI_KEYED_NONE where none is
unsigned int cli_keyed_find(const CliKeyedKeyAdjacentCfg *args);
// the hash that finds a key, for a key that the caller looks up more than once
unsigned int cli_keyed_hash(const CliKeyedKeyAdjacentCfg *args);
// the same find as cli_keyed_find, with that hash
unsigned int cli_keyed_find_hash(const CliKeyedKeyCfg *args);
// the text under `key` taken out
void cli_keyed_remove(const CliKeyedKeyAdjacentCfg *args);
// every text taken out
void cli_keyed_clear(const CliKeyedNameCfg *args);
// each entry that contains one passed to `each`
void cli_keyed_each(const CliKeyedEachCfg *args);

struct CliKeyedKeyAdjacentCfg
{
    const CliKeyed *keyed;
    CliKeyed *keyed_out;
    const char *key;
    const char *adjacent_value;
    const char *text;
    const CarcerMovableEntry *text_cell;
    unsigned long long text_at;
    unsigned long long size_value;
};

struct CliKeyedKeyCfg
{
    const CliKeyed *keyed;
    const char *key;
    unsigned int hash;
};

struct CliKeyedNameCfg
{
    CliKeyed *keyed_out;
    const char *name;
    unsigned int entries_max;
};

struct CliKeyedEachCfg
{
    const CliKeyed *keyed;
    void (*each)(const CliEachKeyedEntryCfg *args);
    void *context;
};

struct CliKeyedCfg
{
    const CliKeyed *keyed;
    CliKeyed *keyed_out;
    unsigned int at;
};

typedef struct
{
    unsigned long long (*listed_size)(const CliKeyedCfg *args);
    void (*remove_at)(const CliKeyedCfg *args);
} CliKeyedNs;
EMBED_TABLE_LAYOUT(CliKeyedNs, listed_size, remove_at);
EMBED_TABLE_STORAGE CliKeyedNs cli_keyed_table EMBED_UNUSED = {
    .listed_size = cli_keyed_listing_size,
    .remove_at = cli_keyed_remove_at,
};

typedef struct
{
    void (*begin)(const CliKeyedNameCfg *args);
    void (*clear)(const CliKeyedNameCfg *args);
} CliKeyedNameNs;
EMBED_TABLE_LAYOUT(CliKeyedNameNs, begin, clear);
EMBED_TABLE_STORAGE CliKeyedNameNs cli_keyed_name EMBED_UNUSED = {
    .begin = cli_keyed_begin,
    .clear = cli_keyed_clear,
};

typedef struct
{
    int (*put)(const CliKeyedKeyAdjacentCfg *args);
    unsigned int (*find)(const CliKeyedKeyAdjacentCfg *args);
    unsigned int (*hash)(const CliKeyedKeyAdjacentCfg *args);
    void (*remove)(const CliKeyedKeyAdjacentCfg *args);
} CliKeyedKeyAdjacentNs;
EMBED_TABLE_LAYOUT(CliKeyedKeyAdjacentNs, put, find, hash, remove);
EMBED_TABLE_STORAGE CliKeyedKeyAdjacentNs cli_keyed_key_adjacent EMBED_UNUSED = {
    .put = cli_keyed_append,
    .find = cli_keyed_find,
    .hash = cli_keyed_hash,
    .remove = cli_keyed_remove,
};

typedef struct
{
    unsigned int (*find_hash)(const CliKeyedKeyCfg *args);
} CliKeyedKeyNs;
EMBED_TABLE_LAYOUT(CliKeyedKeyNs, find_hash);
EMBED_TABLE_STORAGE CliKeyedKeyNs cli_keyed_key EMBED_UNUSED = {
    .find_hash = cli_keyed_find_hash,
};

typedef struct
{
    void (*each)(const CliKeyedEachCfg *args);
} CliKeyedEachNs;
EMBED_TABLE_LAYOUT(CliKeyedEachNs, each);
EMBED_TABLE_STORAGE CliKeyedEachNs cli_keyed_each_table EMBED_UNUSED = {
    .each = cli_keyed_each,
};

#endif
