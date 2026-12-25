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
#include "../base/pool/pool.h"
#include "../program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct KeyedKeyAdjacentCfg KeyedKeyAdjacentCfg;
typedef struct KeyedKeyCfg KeyedKeyCfg;
typedef struct KeyedNameCfg KeyedNameCfg;
typedef struct KeyedEachCfg KeyedEachCfg;
typedef struct KeyedCfg KeyedCfg;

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
} KeyedEntry;

// what `each` gets for each entry of a store: the caller's context and the entry
typedef struct
{
    void *context;
    KeyedEntry entry;
} EachKeyedEntryCfg;

// the entries a page of a store's contains, the max pages a store takes, and no place
#define KEYED_PAGE 256u
#define KEYED_PAGES 256u
#define KEYED_NONE 0xffffffffu

// Texts stored by a key: the store's name, which the report of a refused put names. Also the entries in pages of
// KEYED_PAGE. Each page is a movable cell, taken when the store takes its first place, and given back as the store
// empties. Then how many places the store ever took, and the max there are, at max KEYED_PAGE pages of them.
//
// The order is a movable cell of `ordered` records, one for each entry in use, sorted by the hash and the size of its
// key. Each change to the entries sorts it again, and a binary search of it finds a key
typedef struct
{
    const char *name;
    const CarcerMovableEntry *page[KEYED_PAGES];
    unsigned int entries;
    unsigned int entries_max;
    const CarcerMovableEntry *order;
    unsigned int ordered;
} Keyed;

// the bytes of every key and the text beside it, each ended by a 0; and the entry at `at` taken out
unsigned long long keyed_listing_size(const KeyedCfg *args);
void keyed_remove_at(const KeyedCfg *args);
// the texts made empty, at max `entries_max` of them
void keyed_begin(const KeyedNameCfg *args);
// `size` bytes of `text`, or of `text_cell` from `text_at` where the caller gives that, stored under `key` with
// `adjacent`. They take the place of what it contained. 1, or 0 with a report where they do not fit
int keyed_append(const KeyedKeyAdjacentCfg *args);
// the place of the entry stored under `key`, KEYED_NONE where none is
unsigned int text_keyed_find(const KeyedKeyAdjacentCfg *args);
// the hash that finds a key, for a key that the caller looks up more than once
unsigned int keyed_hash(const KeyedKeyAdjacentCfg *args);
// the same find as text_keyed_find, with that hash
unsigned int keyed_find_hash(const KeyedKeyCfg *args);
// the text under `key` taken out
void keyed_remove(const KeyedKeyAdjacentCfg *args);
// every text taken out
void keyed_clear(const KeyedNameCfg *args);
// each entry that contains one passed to `each`
void keyed_each(const KeyedEachCfg *args);

struct KeyedKeyAdjacentCfg
{
    const Keyed *keyed;
    Keyed *keyed_out;
    const char *key;
    const char *adjacent_value;
    const char *text;
    const CarcerMovableEntry *text_cell;
    unsigned long long text_at;
    unsigned long long size_value;
};

struct KeyedKeyCfg
{
    const Keyed *keyed;
    const char *key;
    unsigned int hash;
};

struct KeyedNameCfg
{
    Keyed *keyed_out;
    const char *name;
    unsigned int entries_max;
};

struct KeyedEachCfg
{
    const Keyed *keyed;
    void (*each)(const EachKeyedEntryCfg *args);
    void *context;
};

struct KeyedCfg
{
    const Keyed *keyed;
    Keyed *keyed_out;
    unsigned int at;
};

typedef struct
{
    unsigned long long (*listed_size)(const KeyedCfg *args);
    void (*remove_at)(const KeyedCfg *args);
} KeyedNs;
EMBED_TABLE_LAYOUT(KeyedNs, listed_size, remove_at);
EMBED_TABLE_STORAGE KeyedNs keyed_table EMBED_UNUSED = {
    .listed_size = keyed_listing_size,
    .remove_at = keyed_remove_at,
};

typedef struct
{
    void (*begin)(const KeyedNameCfg *args);
    void (*clear)(const KeyedNameCfg *args);
} KeyedNameNs;
EMBED_TABLE_LAYOUT(KeyedNameNs, begin, clear);
EMBED_TABLE_STORAGE KeyedNameNs keyed_name EMBED_UNUSED = {
    .begin = keyed_begin,
    .clear = keyed_clear,
};

typedef struct
{
    int (*put)(const KeyedKeyAdjacentCfg *args);
    unsigned int (*find)(const KeyedKeyAdjacentCfg *args);
    unsigned int (*hash)(const KeyedKeyAdjacentCfg *args);
    void (*remove)(const KeyedKeyAdjacentCfg *args);
} KeyedKeyAdjacentNs;
EMBED_TABLE_LAYOUT(KeyedKeyAdjacentNs, put, find, hash, remove);
EMBED_TABLE_STORAGE KeyedKeyAdjacentNs keyed_key_adjacent EMBED_UNUSED = {
    .put = keyed_append,
    .find = text_keyed_find,
    .hash = keyed_hash,
    .remove = keyed_remove,
};

typedef struct
{
    unsigned int (*find_hash)(const KeyedKeyCfg *args);
} KeyedKeyNs;
EMBED_TABLE_LAYOUT(KeyedKeyNs, find_hash);
EMBED_TABLE_STORAGE KeyedKeyNs keyed_key EMBED_UNUSED = {
    .find_hash = keyed_find_hash,
};

typedef struct
{
    void (*each)(const KeyedEachCfg *args);
} KeyedEachNs;
EMBED_TABLE_LAYOUT(KeyedEachNs, each);
EMBED_TABLE_STORAGE KeyedEachNs keyed_each_table EMBED_UNUSED = {
    .each = keyed_each,
};

#endif
