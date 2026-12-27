// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// macro.h: door macros, the sequences of door commands that one window records and the windows of other hosts replay
// through the sessions (macro.c). A record takes every command that the door runs on this window, with the menu that
// the catalog gives it, until it stops. A send replays a named macro on every joined host as often as the call asks.
// Each step goes through the sessions as one request, and the next goes as every host answers the one before.
//
// The sender's name is the hand that each pointer step drives. Where a pointer step has no `--as <sender>` before its
// words, the code puts one there. Thus the far window moves a hand of the sender's name and never its own pointer
#ifndef MACRO_H
#define MACRO_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliDoorMacroCfg CliDoorMacroCfg;

// the max macros kept, the max steps of one macro, and the max bytes of one macro's steps. Also the max bytes of a
// macro's name, and of the name of its sender. A sender is a machine by default, and a host name of POSIX has 255
// bytes at most
#define CLI_DOOR_MACROS 8u
#define CLI_DOOR_MACRO_STEPS 64u
#define CLI_DOOR_MACRO_BYTES 8192u
#define CLI_DOOR_MACRO_NAME 64u
#define CLI_DOOR_SENDER_NAME 256u

// the macro `name` set to record, with an older macro of that name emptied first. The call gives 1, or 0 with why given
// where a macro records already, the name does not fit or no record is free
int cli_door_macro_record(const CliDoorMacroCfg *args);
// the macro that records stopped, with its name and its steps on `out`: 1, or 0 with why given where none records
int cli_door_macro_stop(const CliDoorMacroCfg *args);
// whether a macro records
int cli_door_macro_recording(void);
// the command `command` with `count` `request` words put after the macro's steps as a step, with the menu that the
// catalog gives the command as its menu. The call gives 1, or 0 where none records, the catalog has no menu for the
// command or the macro is full
int cli_door_macro_recorded(const CliDoorMacroCfg *args);
// every macro's name and its steps on a line of `out`, `no macros` where there is none
void cli_door_macro_list(const CliDoorMacroCfg *args);
// the macro `name` forgotten: 1, or 0 with why given where there is none
int cli_door_macro_forget(const CliDoorMacroCfg *args);
// The macro `name` sent to every joined host `times` times over, or 1 time where `times` is 0. Each pointer step goes
// on the hand that `sender` names, or on this machine's name where `sender` is EMBED_NULL. The call gives 1 with the
// first step sent, or 0 with why given where there is no such macro or it has no steps. It also gives 0 where a send is
// on already or the sessions take no request. The replay goes on as the window steps
int cli_door_macro_send(const CliDoorMacroCfg *args);
// whether a send or a list waits for an answer
int cli_door_macro_pending(void);
// the answer once the replay is over, into `out`, with `done` 1 where every host ran every step. Each host's refusal
// goes on a line after the count: 1, or 0 where nothing waits or steps remain to send
int cli_door_macro_step(const CliDoorMacroCfg *args);
// an answer put to wait: the text of `out`, `ok` 1 where the command ran, for a record, stop or forget the window
// holds until it steps
void cli_door_macro_answered(const CliDoorMacroCfg *args);
// every macro forgotten and the cell given back
void cli_door_macro_close(void);

struct CliDoorMacroCfg
{
    const char *name;
    const char *menu;
    const char *command;
    const char *const *request;
    unsigned int count;
    unsigned long long times;
    const char *sender;
    VerbaLinea *out;
    VerbaLinea *err_msg;
    int *done;
    int ok;
};

typedef struct
{
    int (*record)(const CliDoorMacroCfg *args);
    int (*stop)(const CliDoorMacroCfg *args);
    int (*recorded)(const CliDoorMacroCfg *args);
    void (*list)(const CliDoorMacroCfg *args);
    int (*forget)(const CliDoorMacroCfg *args);
    int (*send)(const CliDoorMacroCfg *args);
    int (*step)(const CliDoorMacroCfg *args);
    void (*answered)(const CliDoorMacroCfg *args);
} CliDoorMacroNs;
EMBED_TABLE_LAYOUT(CliDoorMacroNs, record, stop, recorded, list, forget, send, step, answered);
EMBED_TABLE_STORAGE CliDoorMacroNs cli_door_macro EMBED_UNUSED = {
    .record = cli_door_macro_record,
    .stop = cli_door_macro_stop,
    .recorded = cli_door_macro_recorded,
    .list = cli_door_macro_list,
    .forget = cli_door_macro_forget,
    .send = cli_door_macro_send,
    .step = cli_door_macro_step,
    .answered = cli_door_macro_answered,
};
#endif
