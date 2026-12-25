// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// settings_sync.h: the reader's settings synced to another machine. They are settings.json, without its part for this
// machine alone and the settings that name this machine's own. Also the themes, the reader's plugins and each plugin's
// own settings, and the menus and toolbar, menus.json. Last, the stylesheet, user.css, and the reader's language files.
//
// They go as one file: a JSON object of each file's text by its place in orior's own folder. Or they go into a folder
// of the reader's, set out as orior's own folder sets them out. Where that folder is a repository, the call commits and
// pushes it, and pulls it before the read.
//
// An import writes nothing until the reader saw the differences and chose what to take. The reader chooses each file,
// and in settings.json each setting, and the settings of this machine alone stay as they are. The call saves each file
// that an import writes over, as it was, in `synced/`, a folder for each import. An undo of the import writes them
// back, and takes out the files it made (settings_sync.c, settings_sync_export.c, settings_sync_import.c,
// settings_sync_undo.c).
#ifndef CARRY_H
#define CARRY_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliSettingsSyncHomeCfg CliSettingsSyncHomeCfg;
typedef struct CliSettingsSyncHomeToCfg CliSettingsSyncHomeToCfg;
typedef struct CliSettingsSyncHomeOutCfg CliSettingsSyncHomeOutCfg;
typedef struct CliSettingsSyncCfg CliSettingsSyncCfg;
typedef struct CliSettingsSyncFromCfg CliSettingsSyncFromCfg;

// the key in orior's own folder of this machine's place for the sync, a file or a folder. An export or an import with
// no file or folder takes it
#define CLI_SYNC_PLACE_KEY "sync.place"

// the max files synced, and the max bytes of one's text
#define CLI_TRANSFERRED_MAX 4096u
#define CLI_TRANSFERRED_TEXT (1u << 25u)

// Files synced, by place in order: each place and its text, or its path, each a cell of its own with a 0 at its end.
// The call gives a cell back as a put of its place comes again, and as the call clears the files
typedef struct
{
    char *place[CLI_TRANSFERRED_MAX];
    char *value[CLI_TRANSFERRED_MAX];
    unsigned long long size[CLI_TRANSFERRED_MAX];
    unsigned int count;
} CliTransferred;

// what travels from orior's own folder `home` into `packed`: each file's text by its place, with settings.json without
// the settings of this machine alone. 1, or 0 with why
int cli_settings_sync_pack(const CliSettingsSyncCfg *args);
// what travels from `home`, written to `to`: as one file where `to` is not a folder, or set out in the folder `to`. The
// call takes out of it the files that it no longer syncs. Where it is a repository, the call commits and pushes it. 1
// with what it did reported into `out`, or 0 with why
int cli_settings_sync_send(const CliSettingsSyncHomeToCfg *args);

// what the file or the folder `from` syncs into `there`, by place, a repository with a remote pulled first: 1, or 0
// with why given (settings_sync.c)
int cli_settings_sync_read(const CliSettingsSyncFromCfg *args);

// how what `there` syncs differs from orior's own folder `home`, with the files alike left out. The call writes it as
// `[{"place", "how", "settings": [{"key", "here", "there"}]}]`
void cli_settings_sync_differences(const CliSettingsSyncHomeCfg *args);
// what `there`, read from `from`, syncs, taken in: each of `positions`, `count` of them, and of settings.json only the
// settings of `keys`, `key_count` of them, as there.
//
// A setting that there does not set goes out here, and the settings of this machine alone stay. The call first saves in
// `synced/` each file that it writes over. It writes the import as `{"id", "at", "from", "files": [[place, was]]}`. 1,
// or 0 with why, as where `from` passes the room of a path
int cli_settings_sync_alloc(const CliSettingsSyncHomeCfg *args);
// every saved import, the last first, written as a JSON array of them
void cli_settings_sync_allocations(const CliSettingsSyncHomeToCfg *args);
// the import `id` undone: each file that it wrote over goes back as it was, and each that it made goes out. The call
// forgets the import, and writes it. 1, or 0 with why (settings_sync_import.c)
int cli_settings_sync_undo(const CliSettingsSyncHomeOutCfg *args);

struct CliSettingsSyncHomeCfg
{
    const char *home;
    VerbaLinea *err_msg;
    VerbaLinea *out;
    const char *from;
    const CliTransferred *there;
    const char *const *positions;
    unsigned int count;
    const char *const *keys;
    unsigned int key_count;
};

struct CliSettingsSyncHomeToCfg
{
    const char *home;
    VerbaLinea *err_msg;
    const char *to;
    VerbaLinea *out;
};

struct CliSettingsSyncHomeOutCfg
{
    const char *home;
    VerbaLinea *err_msg;
    VerbaLinea *out;
    const char *id;
};

struct CliSettingsSyncCfg
{
    const char *home;
    CliTransferred *packed;
    VerbaLinea *err_msg;
};

struct CliSettingsSyncFromCfg
{
    VerbaLinea *err_msg;
    const char *from;
    CliTransferred *there_out;
};

typedef struct
{
    int (*pack)(const CliSettingsSyncCfg *args);
} CliSettingsSyncNs;
EMBED_TABLE_LAYOUT(CliSettingsSyncNs, pack);
EMBED_TABLE_STORAGE CliSettingsSyncNs cli_settings_sync EMBED_UNUSED = {
    .pack = cli_settings_sync_pack,
};

typedef struct
{
    int (*send)(const CliSettingsSyncHomeToCfg *args);
    void (*allocations)(const CliSettingsSyncHomeToCfg *args);
} CliSettingsSyncHomeToNs;
EMBED_TABLE_LAYOUT(CliSettingsSyncHomeToNs, send, allocations);
EMBED_TABLE_STORAGE CliSettingsSyncHomeToNs cli_settings_sync_home_to EMBED_UNUSED = {
    .send = cli_settings_sync_send,
    .allocations = cli_settings_sync_allocations,
};

typedef struct
{
    int (*read)(const CliSettingsSyncFromCfg *args);
} CliSettingsSyncFromNs;
EMBED_TABLE_LAYOUT(CliSettingsSyncFromNs, read);
EMBED_TABLE_STORAGE CliSettingsSyncFromNs cli_settings_sync_from EMBED_UNUSED = {
    .read = cli_settings_sync_read,
};

typedef struct
{
    void (*differences)(const CliSettingsSyncHomeCfg *args);
    int (*take)(const CliSettingsSyncHomeCfg *args);
} CliSettingsSyncHomeNs;
EMBED_TABLE_LAYOUT(CliSettingsSyncHomeNs, differences, take);
EMBED_TABLE_STORAGE CliSettingsSyncHomeNs cli_settings_sync_home EMBED_UNUSED = {
    .differences = cli_settings_sync_differences,
    .take = cli_settings_sync_alloc,
};

typedef struct
{
    int (*undo)(const CliSettingsSyncHomeOutCfg *args);
} CliSettingsSyncHomeOutNs;
EMBED_TABLE_LAYOUT(CliSettingsSyncHomeOutNs, undo);
EMBED_TABLE_STORAGE CliSettingsSyncHomeOutNs cli_settings_sync_home_out EMBED_UNUSED = {
    .undo = cli_settings_sync_undo,
};

#endif
