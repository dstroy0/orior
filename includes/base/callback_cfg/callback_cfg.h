// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// callback_cfg.h: the Cfg of each callback signature whose members are the language's own types and the line writer's
// line. A function pointer of the signature and every function named as one take the same args. Thus any of them can
// take the place of any other.
#ifndef CALLBACK_CFG_H
#define CALLBACK_CFG_H

#include "../../../deps/mmgr/src/verba_scribo/verba_linea.h"
#include "embed_dispatch_layout.h"

typedef struct
{
    const char *path;
    const unsigned char *bytes;
    unsigned long long size;
    void *context;
} BenchEachCfg;

typedef struct
{
    unsigned int at;
} AtCfg;

typedef struct
{
    void *context;
    const char *name;
    const char *arguments;
    VerbaLinea *out;
    VerbaLinea *err_msg;
} CallCfg;

typedef struct
{
    void *context;
    const char *channel;
    const char *from;
    const char *body;
    unsigned long long size;
} CommsRecvCfg;

typedef struct
{
    const char *one;
    unsigned long long one_length;
    const char *other;
    unsigned long long other_length;
} CompareCfg;

typedef struct
{
    void *context;
    unsigned long long session;
    const char *event;
    const char *body;
    unsigned long long size;
} DebugEventCfg;

typedef struct
{
    const void *context;
    const char *path;
    VerbaLinea *out;
} DebugPathWrittenCfg;

typedef struct
{
    void *context;
    const char *name;
    unsigned long long length;
    const char *type;
    unsigned int line;
} DeclaredCfg;

typedef struct
{
    void *context;
    unsigned long long at;
} EachAtCfg;

typedef struct
{
    void *context;
    const char *batch;
    unsigned long long size;
} EachBatchSizeCfg;

typedef struct
{
    void *context;
    const char *bytes;
    unsigned long long size;
} EachBytesSizeCfg;

typedef struct
{
    void *context;
    const char *event;
    const char *json;
    unsigned long long size;
} EachEventJsonSizeCfg;

typedef struct
{
    void *context;
    const char *folder;
    unsigned int depth;
} EachFolderDepthCfg;

typedef struct
{
    void *context;
    const char *from;
    const char *dash;
    const char *to;
} EachFromDashToCfg;

typedef struct
{
    void *context;
    const char *group;
} EachGroupCfg;

typedef struct
{
    void *context;
    const char *id;
    const char *folder;
} EachIdFolderCfg;

typedef struct
{
    void *context;
    const char *item;
    unsigned long long size;
} EachItemSizeCfg;

typedef struct
{
    void *context;
    const char *json;
    unsigned long long size;
} EachJsonSizeCfg;

typedef struct
{
    const void *context;
    const char *type;
} EachTypeCfg;

typedef struct
{
    unsigned int character;
} EachLetterCfg;

typedef struct
{
    void *context;
    const char *line;
    int ended;
} EachLineEndedCfg;

typedef struct
{
    void *context;
    char *line;
    unsigned long long capacity;
} EachLineCapacityCfg;

typedef struct
{
    void *context;
    const char *line;
    unsigned long long size;
} EachLineSizeCfg;

typedef struct
{
    void *context;
    const char *module;
    unsigned long long module_length;
    const char *importers;
    unsigned long long importers_length;
} EachModuleImportersCfg;

typedef struct
{
    void *context;
    const char *name;
} EachNameCfg;

typedef struct
{
    void *context;
    const char *name;
    int is_folder;
} EachNameIsFolderCfg;

typedef struct
{
    void *context;
    const char *name;
    unsigned long long length;
    VerbaLinea *out;
} EachNameLengthOutCfg;

typedef struct
{
    void *context;
    const char *name;
    unsigned long long name_size;
    const char *message;
    unsigned long long message_size;
    const char *path;
    long long line;
} EachNameMessagePathLineCfg;

typedef struct
{
    void *context;
    const char *name;
    unsigned long long size;
} EachNameSizeCfg;

typedef struct
{
    void *context;
    const char *name;
    const char *value;
} EachNameValueCfg;

typedef struct
{
    void *context;
    const char *notice;
} EachNoticeCfg;

typedef struct
{
    void *context;
    const char *path;
} EachPathCfg;

typedef struct
{
    void *context;
    const char *path;
    unsigned int type;
} EachPathTypeCfg;

typedef struct
{
    void *context;
    const char *path;
    unsigned long long length;
} EachPathLengthCfg;

typedef struct
{
    void *context;
    const char *path;
    const char *text;
    unsigned long long length;
} EachPathTextLengthCfg;

typedef struct
{
    void *context;
    const char *text;
    unsigned long long length;
} EachTextLengthCfg;

typedef struct
{
    void *context;
    unsigned int pid;
    const char *name;
    const char *command;
} EachPidNameCommandCfg;

typedef struct
{
    unsigned int place;
} EachPositionCfg;

typedef struct
{
    void *context;
    const char *const *rows;
    unsigned int count;
} EachRowsCountCfg;

typedef struct
{
    void *context;
    const char *displayed;
} EachDisplayedCfg;

typedef struct
{
    void *context;
    unsigned int step;
    unsigned int line;
    const char *value;
} EachStepLineValueCfg;

typedef struct
{
    void *context;
    unsigned int target;
} EachTargetCfg;

typedef struct
{
    void *context;
    const char *word_text;
    unsigned long long size;
} EachWordSizeCfg;

typedef struct
{
    void *context;
    unsigned long long written;
} EachWrittenCfg;

typedef struct
{
    void *context;
    unsigned long long first;
    unsigned long long last;
    int displayed;
} FoldEachCfg;

typedef struct
{
    void *context;
    unsigned long long line;
    unsigned long long from;
    unsigned long long to;
} Found3Cfg;

typedef struct
{
    void *context;
    unsigned long long word_text;
    unsigned long long word_size;
    unsigned long long rest;
    unsigned long long remainder_end;
} GradleStatementCfg;

// One hint: its line and its column in UTF-16 units, and its text of `length` bytes. Then its type: 1 a type, 2 a
// parameter's name, and 0 any other. Last, whether a space comes before it and after it
typedef struct
{
    void *context;
    unsigned int line;
    unsigned int col;
    const char *name;
    unsigned long long length;
    unsigned int type;
    int before;
    int after;
} HintedCfg;

typedef struct
{
    void *context;
    unsigned long long line;
    unsigned long long col;
    const unsigned char *text;
    unsigned long long size;
} HitAppendCfg;

typedef struct
{
    const char *id;
    unsigned long long id_length;
    long long when;
    const char *made;
    unsigned long long created_length;
    void *context;
} IdWhenCreatedCfg;

typedef struct
{
    const void *items;
    unsigned int at;
} ItemsAtCfg;

typedef struct
{
    void *context;
    const char *message;
    unsigned long long size;
} KernelRecvCfg;

typedef struct
{
    void *context;
    const char *state;
    const char *detail;
} LinkStatedCfg;

typedef struct
{
    void *context;
    const char *method;
    const char *params;
    unsigned long long size;
    VerbaLinea *answer;
} LspRecvCfg;

typedef struct
{
    void *context;
    unsigned int place;
    const char *name;
} NameEachCfg;

typedef struct
{
    const char *name;
} NameCfg;

typedef struct
{
    void *context;
    const char *path;
    unsigned long long *size;
} OpenTextCfg;

typedef struct
{
    void *context;
    const char *source;
    const char *target;
    int folder;
    VerbaLinea *err_msg;
} PasteEachCfg;

typedef struct
{
    void *context;
    const char *path;
    unsigned long long done;
    unsigned long long size;
} ProgressCfg;

typedef struct
{
    void *context;
    const char *written;
    unsigned long long size;
    unsigned long long from;
    unsigned long long to;
} SconsScriptCfg;

typedef struct
{
    void *context;
    unsigned long long from;
    unsigned long long to;
    const struct SconsFile *file;
} SconsSpanCfg;

typedef struct
{
    const void *job;
    unsigned long long size;
} ServersJobCfg;

typedef struct
{
    void *sink;
    const void *bytes;
    unsigned long long size;
} SinkBytesSizeCfg;

typedef struct
{
    void *context;
    const char *path;
    unsigned int line;
    const char *text;
    unsigned long long length;
} SliceLineCfg;

typedef struct
{
    void *context;
    unsigned int first;
    unsigned int last;
    const unsigned int *opener;
    unsigned int openers;
} SliceWindowCfg;

typedef struct
{
    void *source;
    char *piece;
    unsigned long long capacity;
} SourcePieceCapacityCfg;

typedef struct
{
    void *context;
    const char *path;
    unsigned int line;
    unsigned int from;
    unsigned int to;
    const char *text;
    unsigned long long length;
} UsageCfg;

typedef struct
{
    void *context;
    int displayed;
} CallbackCfgEachDisplayedCfg;

typedef struct
{
    void *context;
    unsigned int width;
    unsigned int height;
    int scale;
    unsigned int frame_ms;
    // 1 while the system's drag of the window's edge goes on, and 0 where the size is the last of its resize
    int sizing;
} EachWidthHeightScaleCfg;

typedef struct
{
    void *context;
    unsigned long long ticket;
    const char *name;
    int ok;
    const char *text;
    unsigned long long size;
} InterfaceEachCfg;

typedef struct
{
    unsigned long long size;
} QuerySizeCfg;

#endif
