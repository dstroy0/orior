// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// state.h: what the window stores between runs, as files in orior's own folder, arranged as the README's "orior's own
// folder" describes (state.c, state_save.c):
//
// - `settings.json`, the reader's settings, those the settings list names, each under its key. Also the keys of a
//   settings file's own that settings.c reads, which the page does not get;
// - `themes/`, each theme of the reader's in a file of its own, named for the theme. The themes read back in the
//   order of their files' names;
// - `state.json`, what the window stores of itself: its panes, its sessions, the files opened last, the places left in
//   them, bookmarks, breakpoints and watches;
// - `backups/`, the text of each tab with changes not saved, a file each.
//
// The page stores each entry as text under a key that starts with `orior.`, and here the key goes without it. The code
// writes an entry whose text is JSON other than a string as JSON, and any other as a string. Each reads back as the
// text it was. A key that the reader takes out of a file no longer exists at the next start, and the window's default
// takes its place
#ifndef STATE_H
#define STATE_H
#include "../../text/json_tree/json_tree.h"
#include "embed_dispatch_layout.h"

typedef struct StateFolderCfg StateFolderCfg;
typedef struct StateJsonCfg StateJsonCfg;
typedef struct StateOutCfg StateOutCfg;
typedef struct StateCfg StateCfg;

// whether the entry `key`, without `orior.`, is a setting or the list of themes, those an import of another machine's
// settings changes
int state_is_synced(const StateCfg *args);
// an entry as the page stores it, from the value written: a string's text, else the value as compact JSON, after `out`
void state_read_back(const StateJsonCfg *args);
// every entry that `folder` stores, by its key without `orior.`, written into `out` as a JSON object of texts in the
// order of the keys. The call gives 1, or 0 where the window stored nothing there yet, which is while there is no
// `state.json`
int machine_state_read(const StateOutCfg *args);
// the changes in `folder` stored, `length` bytes of `changes`. They come as a JSON object of each key without `orior.`
// and its new text, or null where the key no longer exists. The code makes `state.json` where it is not there yet: 1,
// or 0 with why given (state_save.c)
int state_save(const StateFolderCfg *args);

// One entry of orior's folder: where its key without `orior.` and its text are in the entries' cell, each with a 0
// after it
typedef struct
{
    unsigned long long key_at;
    unsigned long long value_at;
} StateEntry;

// Every entry of orior's folder in one movable cell, which its reader reaches by the cell's token. That is how many,
// the entries at the cell's start, and their texts after them. The field `cell` is EMBED_NULL where the code read none
typedef struct
{
    const CarcerMovableEntry *cell;
    const CellOwner *owner;
    unsigned int count;
} StateEntries;

// where the entry `at_` is in the entries' cell
#define STATE_ENTRY_AT(at_) ((unsigned long long)(at_) * EMBED_SIZEOF(StateEntry))

// no entry
#define STATE_NONE (~0ULL)

// the entries' arguments: the `folder` that stores them, the `owner` of their cell, and the `entries`
typedef struct
{
    const char *folder;
    const CellOwner *owner;
    StateEntries *entries;
} StateEntriesCfg;
// the entries read: the entry with `key` or the one `at`, its text into `out` of `capacity` bytes
typedef struct
{
    const StateEntries *entries;
    const char *key;
    unsigned int at;
    char *out;
    unsigned long long capacity;
} StateEntryCfg;
// every entry stored in `folder`, read into a movable cell of `owner`, with the files' JSON decoded here at their edge.
// The call gives the entries, with their cell EMBED_NULL where the window stored nothing there yet or the cells cannot
// meet it
StateEntries state_entries_alloc(const StateEntriesCfg *args);
// the entries' cell given back
void state_entries_release(const StateEntriesCfg *args);
// the text of `key` among the entries, read into `out` of `capacity` bytes with a 0 after it. The call gives `out`, or
// EMBED_NULL where no entry has the key or its text does not fit
const char *state_entry_value(const StateEntryCfg *args);
// the bytes that the text of `key` takes without its 0, STATE_NONE where no entry has the key
unsigned long long state_entry_size(const StateEntryCfg *args);
// the key of the entry `at`, read into `out` as the text of `key` is
const char *state_entry_key(const StateEntryCfg *args);
// the text of the entry `at`, read into `out` as the text of `key` is
const char *state_entry_text(const StateEntryCfg *args);

// the text `value` stored under `key`, without `orior.`, in `folder`, written as the file's JSON here at its edge. A
// `value` of EMBED_NULL takes the entry out. 1, or 0 with why given
typedef struct
{
    const char *folder;
    const char *key;
    const char *value;
    VerbaLinea *err_msg;
} StateValueCfg;
int state_value_save(const StateValueCfg *args);

struct StateFolderCfg
{
    const char *folder;
    const char *changes;
    unsigned long long length;
    VerbaLinea *err_msg;
};

struct StateJsonCfg
{
    const Json *json;
    unsigned int value;
    VerbaLinea *out;
};

struct StateOutCfg
{
    VerbaLinea *out;
    const char *folder;
};

struct StateCfg
{
    const char *key;
};

typedef struct
{
    int (*is_synced)(const StateCfg *args);
} StateNs;
EMBED_TABLE_LAYOUT(StateNs, is_synced);
EMBED_TABLE_STORAGE StateNs state_table EMBED_UNUSED = {
    .is_synced = state_is_synced,
};

typedef struct
{
    void (*read_back)(const StateJsonCfg *args);
} StateJsonNs;
EMBED_TABLE_LAYOUT(StateJsonNs, read_back);
EMBED_TABLE_STORAGE StateJsonNs state_json EMBED_UNUSED = {
    .read_back = state_read_back,
};

typedef struct
{
    int (*read)(const StateOutCfg *args);
} StateOutNs;
EMBED_TABLE_LAYOUT(StateOutNs, read);
EMBED_TABLE_STORAGE StateOutNs machine_state_out EMBED_UNUSED = {
    .read = machine_state_read,
};

typedef struct
{
    int (*save)(const StateFolderCfg *args);
} StateFolderNs;
EMBED_TABLE_LAYOUT(StateFolderNs, save);
EMBED_TABLE_STORAGE StateFolderNs state_folder EMBED_UNUSED = {
    .save = state_save,
};

#endif
