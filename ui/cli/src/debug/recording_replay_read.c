// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// recording_replay_read.c: the calls of recording_replay_read.h, with the steps that only they take
#include "recording_replay_read.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../tests/test_runs.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "recording.h"

EMBED_INLINE unsigned int read_digits(const RecordingReadCtx *args);
EMBED_INLINE void read_on_count(const RecordingReadCtx *args);
EMBED_INLINE void *read_part(const RecordingReadCtx *args);

// a path of the tree as the replay compares it: whole, with one type of slash, and without case on Windows, into `key`
void cli_replay_key(const CliRecordingPathCtx *args)
{
    VerbaLinea out = {args->key, PATH_MAX_LEN, 0ULL};
    (void)EMBED_CALL(command_line_text_from.append_swap, TextFromCfg, .out = &out, .text = args->path, .from = '\\',
                     .to = '/');
    if (system_facts()->case_folded)
    {
        EMBED_CALL(text_size_from.lower, TextSizeFromCfg, .text_out = args->key, .size = out.at);
    }
    mmgr_line_finish(&out);
}

// whether node `id` of `json` is a whole number at least 0 and below 2^63, and it into `value`
int cli_replay_integer(const CliRecordingJsonCtx *args)
{
    unsigned long long *value = args->value;
    const char *const text = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json,
                                        .node = args->id, .type = CFG_JSON_NUMBER)
                                 ? args->json->text + args->json->node[args->id].text
                                 : EMBED_NULL;
    const unsigned long long length = (text != EMBED_NULL) ? args->json->node[args->id].length : 0ULL;
    int whole = (length > 0ULL) && (length <= 19ULL);
    *value = 0ULL;
    unsigned long long at = 0ULL;
    while (whole && (at < length))
    {
        // Explicit cast reads the byte as its code point
        whole = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)text[at]});
        *value = (*value * 10ULL) + (unsigned long long)(text[at] - '0');
        at += 1ULL;
    }
    return whole && (*value <= 9223372036854775807ULL);
}

// the whole number written at `at` of `size` bytes of `text`, read up to its first character that is no digit. Returns
// the number, or all ones where the text holds none or it passes an unsigned int
EMBED_INLINE unsigned int read_digits(const RecordingReadCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned long long at = args->at;
    unsigned long long value = 0ULL;
    unsigned long long digits = 0ULL;
    unsigned long long end = at;
    value = EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = text, .at = at, .size = size, .end = &end);
    digits = end - at;
    return ((digits == 0ULL) || (value > 0xffffffffULL)) ? 0xffffffffu : (unsigned int)value;
}

// the counts of `size` bytes of `text`: each line's type is the word its array opens with, and the number after it
// where the type takes one
EMBED_INLINE void read_on_count(const RecordingReadCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    ReadCounts *counts = args->counts;
    static const char *const s_types[5] = {"[\"line\",", "[\"call\",", "[\"file\",", "[\"thread\",", "[\"raise\","};
    *counts = (ReadCounts){0u, 0u, 0u, 0u, 0u};
    for (unsigned long long at = 0ULL; at < size;)
    {
        const unsigned long long end =
            EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = text, .at = at, .size = size).stop;
        for (unsigned int type = 0u; type < 5u; type += 1u)
        {
            const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = s_types[type], .cap = POOL_BYTES});
            if ((end - at < length) ||
                (memor.cmp(&(MemoriaCfg){.src = text + at, .other = s_types[type], .bytes = (embed_word)length}) != 0))
            {
                continue;
            }
            const unsigned int number =
                EMBED_CALL(read_digits, RecordingReadCtx, .text = text, .size = end, .at = at + length);
            const unsigned int named = (number == 0xffffffffu) ? 0u : (number + 1u);
            counts->steps += (type == 0u) ? 1u : 0u;
            counts->frames = ((type <= 1u) && (named > counts->frames)) ? named : counts->frames;
            counts->files = ((type == 2u) && (named > counts->files)) ? named : counts->files;
            counts->threads += (type == 3u) ? 1u : 0u;
            counts->raises += (type == 4u) ? 1u : 0u;
            break;
        }
        at = end + 1ULL;
    }
}

// the next part of the work cell, `bytes` long, taken from `*at`, with its start on a word's boundary. Its place from
// the cell's start goes into `*part_at`. Returns its start
EMBED_INLINE void *read_part(const RecordingReadCtx *args)
{
    unsigned char **at = args->at_u8s;
    void *const part = *at;
    *args->part_at = (unsigned long long)(*at - args->work->cell);
    *at += (args->bytes + 7ULL) & ~7ULL;
    return part;
}

// the work cell taken for the counts of its `size` bytes of `text`, with its parts set into it. The frames and files
// are zero, and the names are one empty name. The code keeps each part's place on the recorded run. Returns 1, or 0
// with no tables in the read
int replay_read_work_alloc(const RecordingReadCtx *args)
{
    CliRecording *const recording = args->recording;
    ReadCounts counts;
    EMBED_CALL(read_on_count, RecordingReadCtx, .text = args->text, .size = args->size, .counts = &counts);
    const unsigned long long bytes =
        ((unsigned long long)counts.steps * (EMBED_SIZEOF(CliRecordedStep) + EMBED_SIZEOF(unsigned int))) +
        ((unsigned long long)counts.frames * EMBED_SIZEOF(CliRecordedFrame)) +
        ((unsigned long long)counts.files * EMBED_SIZEOF(unsigned int)) +
        ((unsigned long long)counts.threads * (EMBED_SIZEOF(unsigned long long) + EMBED_SIZEOF(unsigned int))) +
        ((unsigned long long)counts.raises * EMBED_SIZEOF(CliRecordedRaise)) + args->size + 1ULL + (8ULL * 8ULL);
    // the tables last the read alone, which writes them into the recording's cell as it ends
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(bytes, g_debug_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    unsigned char *at = cell;
    args->work->cell = cell;
    args->work->bytes = bytes;
    args->work->steps =
        EMBED_CALL(read_part, RecordingReadCtx, .work = args->work, .at_u8s = &at, .part_at = &recording->steps_at,
                   .bytes = (unsigned long long)counts.steps * EMBED_SIZEOF(CliRecordedStep));
    recording->step_max = counts.steps;
    args->work->by_frame =
        EMBED_CALL(read_part, RecordingReadCtx, .work = args->work, .at_u8s = &at, .part_at = &recording->by_frame_at,
                   .bytes = (unsigned long long)counts.steps * EMBED_SIZEOF(unsigned int));
    args->work->frames =
        EMBED_CALL(read_part, RecordingReadCtx, .work = args->work, .at_u8s = &at, .part_at = &recording->frames_at,
                   .bytes = (unsigned long long)counts.frames * EMBED_SIZEOF(CliRecordedFrame));
    recording->frame_max = counts.frames;
    args->work->files =
        EMBED_CALL(read_part, RecordingReadCtx, .work = args->work, .at_u8s = &at, .part_at = &recording->files_at,
                   .bytes = (unsigned long long)counts.files * EMBED_SIZEOF(unsigned int));
    recording->file_max = counts.files;
    args->work->thread_ids =
        EMBED_CALL(read_part, RecordingReadCtx, .work = args->work, .at_u8s = &at, .part_at = &recording->thread_ids_at,
                   .bytes = (unsigned long long)counts.threads * EMBED_SIZEOF(unsigned long long));
    args->work->thread_names = EMBED_CALL(read_part, RecordingReadCtx, .work = args->work, .at_u8s = &at,
                                          .part_at = &recording->thread_names_at,
                                          .bytes = (unsigned long long)counts.threads * EMBED_SIZEOF(unsigned int));
    recording->thread_max = counts.threads;
    args->work->raised =
        EMBED_CALL(read_part, RecordingReadCtx, .work = args->work, .at_u8s = &at, .part_at = &recording->raised_at,
                   .bytes = (unsigned long long)counts.raises * EMBED_SIZEOF(CliRecordedRaise));
    recording->raised_max = counts.raises;
    args->work->names = EMBED_CALL(read_part, RecordingReadCtx, .work = args->work, .at_u8s = &at,
                                   .part_at = &recording->names_at, .bytes = args->size + 1ULL);
    recording->names_max = args->size + 1ULL;
    memor.set(&(MemoriaCfg){
        .dst = args->work->frames, .val = 0, .bytes = (embed_word)counts.frames * EMBED_SIZEOF(CliRecordedFrame)});
    memor.set(&(MemoriaCfg){
        .dst = args->work->files, .val = 0, .bytes = (embed_word)counts.files * EMBED_SIZEOF(unsigned int)});
    args->work->names[0] = '\0';
    recording->used = 1u;
    return 1;
}

// the `size` bytes of `text`, one line of the recorded run, read into `json`, a tree sized to it. Returns its array, or
// JSON_NONE where the line is none or passes the max that a line holds
unsigned int replay_record_read(const RecordingReadCtx *args)
{
    Json *const json = args->json;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea unread = {why, EMBED_SIZEOF(why), 0ULL};
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    const unsigned int root = (args->size <= CLI_RECORDING_LINE_TEXT)
                                  ? EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg,
                                               .json = json, .text = args->text, .size = args->size, .nodes_more = 0u,
                                               .text_more = 0ULL, .err_msg = &unread, .owner = g_debug_owner)
                                  : JSON_NONE;
    return EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = root,
                      .type = CFG_JSON_ARRAY)
               ? root
               : JSON_NONE;
}

// the whole number at place `at` of a record, 0 where it contains none
unsigned long long replay_read_number(const RecordingReadCtx *args)
{
    const Json *const json = args->json;
    const unsigned int node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                         .array = args->record, .index = args->at_u32);
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = node,
                    .type = CFG_JSON_NUMBER))
    {
        return 0ULL;
    }
    const char *const text = json->text + json->node[node].text;
    unsigned long long value = 0ULL;
    for (unsigned long long character = 0ULL; character < json->node[node].length; character += 1ULL)
    {
        const unsigned long long digit = (unsigned long long)(text[character] - '0');
        // Explicit cast reads the byte as its code point
        if (!(ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)text[character]})) ||
            (value > (~0ULL - digit) / 10ULL))
        {
            return 0ULL;
        }
        value = (value * 10ULL) + digit;
    }
    return value;
}

// whether the text at place `at` of a record is `word`
int replay_read_type(const RecordingReadCtx *args)
{
    const char *const text =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                   .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = args->json,
                                      .array = args->record, .index = 0u),
                   .length_pointer = EMBED_NULL);
    return (text != EMBED_NULL) &&
           (cellul.eq(&(CatenaFinitaCfg){.src = text, .other = args->word_text, .cap = POOL_BYTES}));
}

// the read's cells given back
void replay_read_work_released(const RecordingReadCtx *args)
{
    g_platform_guard->buf_release(args->work->cell, g_debug_owner);
    g_platform_guard->buf_release(args->work->text, g_debug_owner);
    memor.set(&(MemoriaCfg){.dst = args->work, .val = 0, .bytes = EMBED_SIZEOF(*args->work)});
}

// the tables and the text, written into one movable cell of the recorded run's, with the text after the tables. Returns
// 1, or 0 where the code cannot take the cell
int replay_read_stored(const RecordingReadCtx *args)
{
    CliRecording *const recording = args->recording;
    const CarcerMovableEntry *const cell =
        g_platform_guard->movable_buf_alloc(args->work->bytes + args->work->size + 1ULL, g_debug_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = args->work->cell, .bytes = args->work->bytes});
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = cell, .offset = args->work->bytes, .src = args->work->text, .bytes = args->work->size + 1ULL});
    recording->cell = cell;
    recording->text_at = args->work->bytes;
    recording->size = args->work->size;
    return 1;
}

// a change applied to the values stored: the name's value taken out, and its new one put after the rest where it has
// one
void replay_read_value_append(const EachNameValueCfg *args)
{
    CliRecordedValues *const recorded = (CliRecordedValues *)args->context;
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < recorded->count; at += 1u)
    {
        if (!cellul.eq(&(CatenaFinitaCfg){.src = recorded->values[at].name, .other = args->name, .cap = POOL_BYTES}))
        {
            recorded->values[count] = recorded->values[at];
            count += 1u;
        }
    }
    recorded->count = count;
    // A name cut short would name another variable. The read keeps no value for a change whose name passes its room. A
    // value is for display alone, and one past its room shows cut to it
    const int named = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = EMBED_SIZEOF(recorded->values[0].name)}) <
                      EMBED_SIZEOF(recorded->values[0].name);
    if ((args->value != EMBED_NULL) && named && (recorded->count < recorded->capacity))
    {
        CliRecordedValue *const put = &recorded->values[recorded->count];
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = put->name, .src = args->name, .cap = EMBED_SIZEOF(put->name)});
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = put->value, .src = args->value, .cap = EMBED_SIZEOF(put->value)});
        put->has = 1;
        recorded->count += 1u;
    }
}

void replay_read_on_find(const EachNameValueCfg *args)
{
    CliRecordedNeedle *const needle = (CliRecordedNeedle *)args->context;
    if (!needle->found && (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = needle->name, .cap = POOL_BYTES})))
    {
        needle->found = 1;
        needle->has = (args->value != EMBED_NULL);
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = needle->value,
                                             .src = (args->value != EMBED_NULL) ? args->value : "",
                                             .cap = EMBED_SIZEOF(needle->value)});
    }
}

// a string member of the arguments, its text and length, "" where it is none
const char *replay_answer_text(const RecordingAnswerCtx *args)
{
    const Json *json = args->json;
    const char *name = args->name;
    unsigned long long *length = args->length;
    const unsigned int node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                         .object = args->arguments, .name = name);
    const char *const text = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                        .node = node, .type = CFG_JSON_STRING)
                                 ? EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                              .json_read = json, .node = node, .length_pointer = length)
                                 : EMBED_NULL;
    if (text == EMBED_NULL)
    {
        *length = 0ULL;
        return "";
    }
    return text;
}
