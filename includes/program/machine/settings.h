// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// settings.h: settings by file, each part of a file in force over the parts before it (settings.c, settings_layers.c).
// That is the files that the reader's settings.json takes, settings.json itself, the files that a tree's
// `.orior/settings.json` takes, and that file. A settings file is JSON, with comments, and with a comma after the last
// item, as VS Code's files write them. Each key is a setting as settings.json stores it (state.c), and these keys are
// its own:
//
// - `takes`: the path of another settings file, from the file's own folder, whose settings this one takes, its own
//   in force over them;
// - `windows`, `linux` and `macos`: settings for that system alone, in force over the file's others;
// - `machine`, in the reader's own settings.json: settings for this machine alone, in force over the file's others
//   and its system's, and never carried to another machine;
// - `[type]`, as `[markdown]`: the theme of each scheme, `theme.dark` and `theme.light`, the editor shows the files of
//   the language `type` in.
//
// Text in a value names another setting's value with `${setting:name}`, and a variable of the system's environment with
// `${env:NAME}`. It names the reader's home folder with `${home}`, the tree's folder with `${tree}`, and the system
// with `${system}`. A tree's file does not set the settings that are the reader's alone
#ifndef SETTINGS_H
#define SETTINGS_H
#include "../../base/pool/pool.h"
#include "../../text/json_tree/json_tree.h"
#include "embed_dispatch_layout.h"

typedef struct SettingsRootCfg SettingsRootCfg;
typedef struct SettingsPathCfg SettingsPathCfg;
typedef struct SettingsKeyCfg SettingsKeyCfg;
typedef struct SettingsCfg SettingsCfg;
typedef struct SettingsOutCfg SettingsOutCfg;

// the tree's settings file, from its top folder; the max files one chain of `takes` reads; and the max settings one
// `${setting:name}` reads through
#define SETTINGS_TREE ".orior/settings.json"

#define SETTINGS_DEEPEST 16u

#define SETTINGS_NAMES_DEEP 8u

// the max bytes of the layers' texts, and the max problems a chain or the layers report
#define SETTINGS_TEXT (1u << 21u)

#define SETTINGS_PROBLEMS 64u

// The files of one chain, the first taken by the second and so on to the last. The code reads them into one tree in a
// cell of their tokens and bytes. For each, the path that the chain shows it by, and the object of every key it
// contains. Also what the code could not read
typedef struct
{
    Json json;
    char file[SETTINGS_DEEPEST][PATH_MAX_LEN];
    unsigned int values[SETTINGS_DEEPEST];
    unsigned int files;
    char problem[SETTINGS_PROBLEMS][PATH_MAX_LEN * 2u];
    unsigned int problems;
} MachineChain;

// the max keys the layers set, and the max parts of files that set them
#define LAYERS_KEYS 4096u

#define LAYERS_SOURCES 8192u

// A key's text in force, both places in the layers' texts
typedef struct
{
    unsigned int key;
    unsigned int text;
} LayerText;

// A part of a file that sets a setting: the key it sets, and the file. Also the system that the part is for, where it
// is for one, and the text it sets the setting to
typedef struct
{
    unsigned int key;
    unsigned int file;
    unsigned int part;
    int has_part;
    unsigned int text;
} LayerSource;

// A setting of a type of file: the type, its key and its text
typedef struct
{
    unsigned int type;
    unsigned int key;
    unsigned int text;
} TypeText;

// The settings in force, as the page reads them over its own entries, each by its key without `orior.`. The field
// `over` holds the text of each setting by which a file is over the reader's own settings.json. It also holds the text
// of each that settings.json sets through a variable, those in `own`. The field `under` holds the text of each that
// only the files that settings.json takes set. The field `from` holds each part of a file that sets a setting, the one
// in force first, with a type's settings under `[type] key`. The field `types` holds the settings of each type of file.
//
// The field `own_file` holds the reader's own settings.json as `from` names it, where it is there. Also the files read,
// the problems met and the system
typedef struct
{
    char own_file[PATH_MAX_LEN];
    int has_own_file;
    LayerText over[LAYERS_KEYS];
    unsigned int overs;
    LayerText under[LAYERS_KEYS];
    unsigned int unders;
    unsigned int own[LAYERS_KEYS];
    unsigned int owner;
    LayerSource from[LAYERS_SOURCES];
    unsigned int froms;
    TypeText type[LAYERS_KEYS];
    unsigned int types;
    unsigned int file[SETTINGS_DEEPEST * 2u];
    unsigned int files;
    unsigned int problem[SETTINGS_PROBLEMS * 2u];
    unsigned int problems;
    const char *system;
    char *text;
    unsigned long long used;
    unsigned long long capacity;
    PlatformText grown;
} Layers;

// the system that the program runs on, as a settings file names it
const char *settings_system(void);
// whether `key` is one of a settings file's own keys and no setting: `takes`, a system's, `machine` or a type's
int settings_is_file_key(const SettingsKeyCfg *args);
// the file at `path` and each file it takes, the one taken first, into `chain`, which contains nothing before. Each
// shows by its path from `root` where it is under it, else as it is. A file not there gives none. A file taken that is
// not there, or that a chain takes twice, is a problem. The chain's tree goes back through buf_release
// (settings.c)
void settings_chain(const SettingsPathCfg *args);
// the tree's settings, its file and each file it takes, shown from the tree's top folder, into `chain` as
// settings_chain puts them (settings.c)
void settings_tree(const SettingsPathCfg *args);
// the reader's settings, settings.json in orior's own folder and each file it takes, into `chain` as settings_chain
// puts them (settings.c)
void settings_reader(const SettingsPathCfg *args);
// the settings in force from the reader's chain and the tree's, for the tree at `root`, into `layers`, which contain
// nothing before. Their texts go in a cell at their max (settings_layers.c)
void settings_layers(const SettingsRootCfg *args);
// the text of `key` that the layers set over the reader's own, or under it, EMBED_NULL where they set none
// (settings_written.c)
const char *settings_layer(const SettingsKeyCfg *args);

struct SettingsRootCfg
{
    const char *root;
    const MachineChain *reader;
    const MachineChain *tree;
    Layers *layers;
};

struct SettingsPathCfg
{
    const char *path;
    const char *root;
    MachineChain *chain;
};

struct SettingsKeyCfg
{
    const char *key;
    const Layers *layers_read;
    int over;
};

struct SettingsCfg
{
    const MachineChain *chain_read;
    VerbaLinea *out;
};

struct SettingsOutCfg
{
    VerbaLinea *out;
    const Layers *layers_read;
};

typedef struct
{
    int (*is_file_key)(const SettingsKeyCfg *args);
    const char *(*layer)(const SettingsKeyCfg *args);
} SettingsKeyNs;
EMBED_TABLE_LAYOUT(SettingsKeyNs, is_file_key, layer);
EMBED_TABLE_STORAGE SettingsKeyNs settings_key EMBED_UNUSED = {
    .is_file_key = settings_is_file_key,
    .layer = settings_layer,
};

typedef struct
{
    void (*chain)(const SettingsPathCfg *args);
    void (*tree)(const SettingsPathCfg *args);
    void (*reader)(const SettingsPathCfg *args);
} SettingsPathNs;
EMBED_TABLE_LAYOUT(SettingsPathNs, chain, tree, reader);
EMBED_TABLE_STORAGE SettingsPathNs settings_path_table EMBED_UNUSED = {
    .chain = settings_chain,
    .tree = settings_tree,
    .reader = settings_reader,
};

typedef struct
{
    void (*layers)(const SettingsRootCfg *args);
} SettingsRootNs;
EMBED_TABLE_LAYOUT(SettingsRootNs, layers);
EMBED_TABLE_STORAGE SettingsRootNs settings_root EMBED_UNUSED = {
    .layers = settings_layers,
};

#endif
