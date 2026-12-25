// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// settings_internal.h: what settings.c and settings_layers.c share
#ifndef SETTINGS_INTERNAL_H
#define SETTINGS_INTERNAL_H
#include "../../base/callback_cfg/callback_cfg.h"
#include "embed_dispatch_layout.h"
#include "settings.h"

typedef struct MachineSettingsLayersCtx MachineSettingsLayersCtx;
typedef struct SettingsTextCtx SettingsTextCtx;
typedef struct SettingsKeyCtx SettingsKeyCtx;
typedef struct MachineSettingsPartsCtx MachineSettingsPartsCtx;
typedef struct SettingsTextLengthCtx SettingsTextLengthCtx;
typedef struct SettingsLayersProblemCtx SettingsLayersProblemCtx;
typedef struct MachineSettingsCtx MachineSettingsCtx;

// the type that a `[type]` key names, its characters from `*type`, `*length` of them. 1, or 0 where the key names none
int settings_type_get(const SettingsKeyCtx *args);
// whether a tree's file does not set `key`
int settings_tree_scope(const SettingsKeyCtx *args);
// the reader's home folder into `out`, sized for PATH_MAX_LEN, empty where there is none
void settings_home(const MachineSettingsCtx *args);
// `length` bytes of `text` after `out`, with each `${name}` that `look` reads put in its place. One that it does not
// read stays as it is
void settings_expand(const SettingsTextCtx *args);

// the max bytes of a setting's text, and the parts one file has at most: its own, its system's and its machine's
#define LAYER_VALUE (1u << 16u)

#define LAYER_FILE_PARTS 3u

// Where a part is: under the reader's own settings.json, as settings.json itself, or over it
enum
{
    RANK_UNDER,
    RANK_OWN,
    RANK_OVER
};

// A part of a file: the chain and the file that it is of, and the system that it is for, where it is one. Also the
// settings that it sets, `count` of the values from `first`, and where it is
typedef struct
{
    const MachineChain *chain;
    unsigned int file;
    const char *part;
    unsigned int first;
    unsigned int count;
    unsigned int rank;
} Part;

// A setting a part sets: its key and the node of its value
typedef struct
{
    const char *key;
    unsigned int value;
} PartValue;

// A type of file's settings: the chain and the file that sets them, the type's key, and the object of them
typedef struct
{
    const MachineChain *chain;
    unsigned int file;
    const char *key;
    unsigned int object;
} TypeSet;

// a text put in the layers' texts: its place (settings_layers.c)
unsigned int settings_text_store(const SettingsTextLengthCtx *args);
// a problem put after the layers', reported once
void settings_problem(const SettingsLayersProblemCtx *args);
// the members that the file `file` of `chain` sets, its own, its system's and its machine's. They bound its values and
// its types' settings
unsigned int settings_file_members(const MachineSettingsLayersCtx *args);
// the parts of the file put after the parts, its values after `*values` and its types' settings after `*types`. The
// parts' count after
unsigned int settings_file_parts(const MachineSettingsLayersCtx *args);

struct MachineSettingsLayersCtx
{
    Layers *layers;
    const MachineChain *chain;
    unsigned int file;
    int of_tree;
    int own;
    unsigned int parts_u32;
    unsigned int *values_u32s;
    unsigned int *types_u32s;
    const struct MachineSettingsPartsCtx *lists;
};

struct SettingsTextCtx
{
    const char *text;
    unsigned long long length;
    int (*look)(const EachNameLengthOutCfg *args);
    void *context;
    VerbaLinea *out_verba_linea_pointer;
};

struct SettingsKeyCtx
{
    const char *key;
    const char **type;
    unsigned long long *length_pointer;
};

struct MachineSettingsPartsCtx
{
    Part *parts;
    PartValue *values;
    TypeSet *types;
    unsigned int parts_capacity;
    unsigned int values_capacity;
    unsigned int types_capacity;
};

struct SettingsTextLengthCtx
{
    const char *text;
    unsigned long long length;
    Layers *layers;
};

struct SettingsLayersProblemCtx
{
    Layers *layers;
    const char *problem;
};

struct MachineSettingsCtx
{
    char *out;
};

typedef struct
{
    int (*type_get)(const SettingsKeyCtx *args);
    int (*tree_scope)(const SettingsKeyCtx *args);
} SettingsKeyNsTable;
EMBED_TABLE_LAYOUT(SettingsKeyNsTable, type_get, tree_scope);
EMBED_TABLE_STORAGE SettingsKeyNsTable settings_key_internal EMBED_UNUSED = {
    .type_get = settings_type_get,
    .tree_scope = settings_tree_scope,
};

typedef struct
{
    void (*home)(const MachineSettingsCtx *args);
} SettingsNsTable;
EMBED_TABLE_LAYOUT(SettingsNsTable, home);
EMBED_TABLE_STORAGE SettingsNsTable settings_internal EMBED_UNUSED = {
    .home = settings_home,
};

typedef struct
{
    void (*expand)(const SettingsTextCtx *args);
} SettingsTextNs;
EMBED_TABLE_LAYOUT(SettingsTextNs, expand);
EMBED_TABLE_STORAGE SettingsTextNs settings_text_internal EMBED_UNUSED = {
    .expand = settings_expand,
};

typedef struct
{
    unsigned int (*text_store)(const SettingsTextLengthCtx *args);
} SettingsTextLengthNs;
EMBED_TABLE_LAYOUT(SettingsTextLengthNs, text_store);
EMBED_TABLE_STORAGE SettingsTextLengthNs settings_text_length_internal EMBED_UNUSED = {
    .text_store = settings_text_store,
};

typedef struct
{
    void (*problem)(const SettingsLayersProblemCtx *args);
} SettingsLayersProblemNs;
EMBED_TABLE_LAYOUT(SettingsLayersProblemNs, problem);
EMBED_TABLE_STORAGE SettingsLayersProblemNs settings_layers_problem_internal EMBED_UNUSED = {
    .problem = settings_problem,
};

typedef struct
{
    unsigned int (*file_members)(const MachineSettingsLayersCtx *args);
    unsigned int (*file_parts)(const MachineSettingsLayersCtx *args);
} SettingsLayersNs;
EMBED_TABLE_LAYOUT(SettingsLayersNs, file_members, file_parts);
EMBED_TABLE_STORAGE SettingsLayersNs settings_layers_internal EMBED_UNUSED = {
    .file_members = settings_file_members,
    .file_parts = settings_file_parts,
};

#endif
