// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// install_calls.h: the part of install.h and install_internal.h that the platform and the shared headers under
// includes/ use. The module of the command line includes it too
#ifndef INSTALL_CALLS_H
#define INSTALL_CALLS_H
#include "../../base/system_calls/system_calls.h"
#include "embed_dispatch_layout.h"

typedef struct InstallCfg InstallCfg;

// The most programs that an install places. Then the record that the install leaves in its folder, the folder of the
// shims on Windows, and that of the links elsewhere
#define INSTALL_PROGRAMS_MOST 8u
#define INSTALL_RECORD "install.tsv"
#define INSTALL_SHIMS "bin"
#define INSTALL_LINKS ".local/bin"

// A program that an install places, from the caller. First its name, with no end of the system. Then the ID of the
// message for a folder without it, EMBED_NULL to say nothing. Then whether an install without it is a refusal, and
// whether its name goes on the PATH. The word `--no-<name>` leaves a name off the PATH
typedef struct
{
    const char *name;
    const char *absent;
    int required;
    int on_path;
} InstallProgram;

// what the install's or the uninstall's words asked for: the install folder, "" for the default, and the license
// accepted on the command line. Also every question answered yes, shell aliases in place of links, and each program
// left out. Then the Linux host that the window's checks run on, "" for none. Last, the reader's files removed by the
// uninstall
typedef struct
{
    char folder[PATH_MAX_LEN];
    int accepted;
    int yes;
    int aliases;
    int skipped[INSTALL_PROGRAMS_MOST];
    char checks_host[PATH_MAX_LEN];
    int files;
} InstallOptions;

// The words after `install` or `uninstall` read into `options`, for the `program_count` programs at `programs`: 1, or 0
// with why written to `err_msg`
int install_options(const InstallCfg *args);
// the default install folder into `folder_out`: Programs/orior under `local_app_data` on Windows, .local/orior under
// `home` elsewhere; 1, or 0 where the base is empty
int install_default_folder(const InstallCfg *args);
// whether `name` already names a program in one of the `folder_count` PATH folders at `folders`, other than `own` and
// `into`. That folder's index plus one, or 0 where no folder answers to the name
unsigned int install_collision(const InstallCfg *args);
// the install run with `options`, each line of its account passed to `say` and each question to `asked`: 1 where it
// ended whole, or 0 with why written to `err_msg`
int install_install_run(const InstallCfg *args);
// the uninstall run with `options`, read from the record beside the program or in the default folder: 1, or 0 with why
int uninstall_run(const InstallCfg *args);

struct InstallCfg
{
    const char *const *words;
    unsigned int count;
    const InstallProgram *programs;
    unsigned int program_count;
    InstallOptions *options;
    VerbaLinea *err_msg;
    const char *name;
    const char (*folders)[PATH_MAX_LEN];
    unsigned int folder_count;
    const char *own;
    const char *into;
    char *folder_out;
    const char *home;
    const char *local_app_data;
    void (*say)(void *context, const char *text);
    int (*asked)(void *context, const char *question);
    void *context;
};

typedef struct InstallCtx InstallCtx;

// What an install's step works on. First the install's words and its account. Then the ID of the message to say, with
// the names of its places and their values. Then two texts, the folder the programs come from, the folder they go into,
// a name and a path. Then the line to write, the record, a program's place among the names, each program found, and
// whether a name reached the PATH
struct InstallCtx
{
    const InstallCfg *cfg;
    const char *message;
    const char *const *names;
    const char *const *values;
    unsigned int count;
    const char *text;
    const char *other;
    const char *folder;
    const char *into;
    const char *name;
    const char *path;
    VerbaLinea *line;
    VerbaLinea *record;
    unsigned int at;
    int present[INSTALL_PROGRAMS_MOST];
    int placed;
};

// A line of the account passed to the caller, the message `message` with its values in their places. Then
// `folder`/`name` written into `line`, with its length. Then a line of the record, its type `text`, a tab and its value
// `other`. Then whether `folder` and `other` name one folder, each compared by its key (install.c)
void install_install_said(const InstallCtx *args);
unsigned long long install_install_joined(const InstallCtx *args);
void install_install_recorded(const InstallCtx *args);
int install_install_same_folder(const InstallCtx *args);

// The default install folder into `folder_out` of `cfg`, its base read from the system's environment: 1, or 0 where
// the base is empty. Then the program at `path` made runnable by its owner alone after its copy: 1, or 0 where the
// system refused (windows_install.c, posix_install.c)
int install_default_found(const InstallCfg *args);
int install_runnable(const InstallCtx *args);

// The name `name` put on the PATH for the program in `into`, the place recorded and said: 1, or 0 with why. Then the
// folder that the names answer from, written into `line`. Then the reader's home folder written into `line`, empty
// where the system puts no link under it (windows_install.c, posix_install.c)
int install_place(InstallCtx *args);
void install_answers(const InstallCtx *args);
void install_home(const InstallCtx *args);

// The install folder `into` removed after this program ends, where the program runs from it as `folder` names it.
// The result is 1 where the system removes it later, and 0 where the caller removes it now. It is -1, with why, where
// the later removal could not begin (windows_install.c, posix_install.c)
int install_removed_later(const InstallCtx *args);

typedef struct
{
    void (*said)(const InstallCtx *args);
    unsigned long long (*joined)(const InstallCtx *args);
    void (*recorded)(const InstallCtx *args);
    int (*same_folder)(const InstallCtx *args);
} InstallSharedNs;
EMBED_TABLE_LAYOUT(InstallSharedNs, said, joined, recorded, same_folder);
EMBED_TABLE_STORAGE InstallSharedNs install_shared EMBED_UNUSED = {
    .said = install_install_said,
    .joined = install_install_joined,
    .recorded = install_install_recorded,
    .same_folder = install_install_same_folder,
};

#endif
