// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// reply.h: a JSON reply, a build tool's or a kernel's, read off its bytes in one pass with no tree made. That is a
// member found by its key in an object, an array's items taken in turn, a string decoded, and a number read. The call
// passes over every value that the caller did not request, by its brackets. CMake's file API and Meson's introspection
// write a known shape. Thus a reader walks it by key, and the reply's bytes are the only capacity that it takes
// (reply.c)
#ifndef REPLY_H
#define REPLY_H
#include "../program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct ReplyAtOutCfg ReplyAtOutCfg;
typedef struct ReplyArrayCfg ReplyArrayCfg;
typedef struct ReplyObjectCfg ReplyObjectCfg;
typedef struct ReplyAtCfg ReplyAtCfg;
typedef struct ReplyCfg ReplyCfg;
typedef struct ReplyPathCfg ReplyPathCfg;

// A reply: its bytes and their count, a file mapped or a program's output as it came. Also no value: a member that an
// object does not contain, an item past an array's last, or a reply with nothing in it
typedef struct
{
    const char *text;
    unsigned long long size;
} Reply;
#define REPLY_NONE 0xffffffffffffffffULL

// the reply file at `path` mapped into `reply`. 1, or 0 with the reply empty where the call cannot read it
int text_reply_read(const ReplyPathCfg *args);
// a reply mapped that way, let go
void reply_let_go(const ReplyPathCfg *args);
// the reply's value at its start
unsigned long long reply_root(const ReplyCfg *args);
// the value of member `key` of the object at `object`
unsigned long long reply_member(const ReplyObjectCfg *args);
// the first item of the array at `array`
unsigned long long reply_first(const ReplyArrayCfg *args);
// the item after `item`
unsigned long long reply_next(const ReplyCfg *args);
// the item at `index` of the array at `array`
unsigned long long reply_item(const ReplyArrayCfg *args);
// the place past the value at `at`
unsigned long long reply_value_end(const ReplyAtCfg *args);
// the bytes that a string at `at` takes, a bound on its decoded characters
unsigned long long reply_string_span(const ReplyAtCfg *args);
// the string at `at`, decoded into `out`, which has room for `capacity`. 1, or 0 where it is no string or does not fit
int reply_string(const ReplyAtOutCfg *args);
// the whole number at `at`, all ones where none is
unsigned long long reply_integer(const ReplyAtCfg *args);
// whether the value at `at` is `true`
int text_reply_true(const ReplyAtCfg *args);
// whether the string at `at` is `word`
int reply_string_is(const ReplyAtCfg *args);

struct ReplyAtOutCfg
{
    const Reply *reply;
    unsigned long long at;
    char *out;
    unsigned long long capacity;
};

struct ReplyArrayCfg
{
    const Reply *reply;
    unsigned long long array;
    unsigned long long index;
};

struct ReplyObjectCfg
{
    const Reply *reply;
    unsigned long long object;
    const char *key;
};

struct ReplyAtCfg
{
    const Reply *reply;
    unsigned long long at;
    const char *word_text;
};

struct ReplyCfg
{
    const Reply *reply;
    unsigned long long item;
};

struct ReplyPathCfg
{
    const char *path;
    Reply *reply_out;
};

typedef struct
{
    int (*read)(const ReplyPathCfg *args);
    void (*let_go)(const ReplyPathCfg *args);
} ReplyPathNs;
EMBED_TABLE_LAYOUT(ReplyPathNs, read, let_go);
EMBED_TABLE_STORAGE ReplyPathNs reply_path EMBED_UNUSED = {
    .read = text_reply_read,
    .let_go = reply_let_go,
};

typedef struct
{
    unsigned long long (*root)(const ReplyCfg *args);
    unsigned long long (*next)(const ReplyCfg *args);
} ReplyNs;
EMBED_TABLE_LAYOUT(ReplyNs, root, next);
EMBED_TABLE_STORAGE ReplyNs executables_reply EMBED_UNUSED = {
    .root = reply_root,
    .next = reply_next,
};

typedef struct
{
    unsigned long long (*member)(const ReplyObjectCfg *args);
} ReplyObjectNs;
EMBED_TABLE_LAYOUT(ReplyObjectNs, member);
EMBED_TABLE_STORAGE ReplyObjectNs reply_object EMBED_UNUSED = {
    .member = reply_member,
};

typedef struct
{
    unsigned long long (*first)(const ReplyArrayCfg *args);
    unsigned long long (*item)(const ReplyArrayCfg *args);
} ReplyArrayNs;
EMBED_TABLE_LAYOUT(ReplyArrayNs, first, item);
EMBED_TABLE_STORAGE ReplyArrayNs reply_array EMBED_UNUSED = {
    .first = reply_first,
    .item = reply_item,
};

typedef struct
{
    unsigned long long (*value_end)(const ReplyAtCfg *args);
    unsigned long long (*string_span)(const ReplyAtCfg *args);
    unsigned long long (*whole)(const ReplyAtCfg *args);
    int (*reply_true)(const ReplyAtCfg *args);
    int (*string_is)(const ReplyAtCfg *args);
} ReplyAtNs;
EMBED_TABLE_LAYOUT(ReplyAtNs, value_end, string_span, whole, reply_true, string_is);
EMBED_TABLE_STORAGE ReplyAtNs reply_at EMBED_UNUSED = {
    .value_end = reply_value_end,
    .string_span = reply_string_span,
    .whole = reply_integer,
    .reply_true = text_reply_true,
    .string_is = reply_string_is,
};

typedef struct
{
    int (*string)(const ReplyAtOutCfg *args);
} ReplyAtOutNs;
EMBED_TABLE_LAYOUT(ReplyAtOutNs, string);
EMBED_TABLE_STORAGE ReplyAtOutNs reply_at_out EMBED_UNUSED = {
    .string = reply_string,
};

#endif
