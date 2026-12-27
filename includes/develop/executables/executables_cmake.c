// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// executables_cmake.c: the file that a CMake build made, as the reply of CMake's file API names it. Also the file that
// a Meson build made, as `meson introspect` names it. The call walks each reply by key off its bytes
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../text/messages/messages.h"
#include "../../text/reply.h"
#include "../../text/text.h"
#include "executables_internal.h"

// The reply's index files: the last of them by name
typedef struct
{
    char last[NAME_MAX_LEN];
    int has;
} Index;

static void index_each(const EachNameIsFolderCfg *args)
{
    Index *const index = (Index *)args->context;
    // a name past the room of the last goes unread, as the walks of the other folders take none past it
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = NAME_MAX_LEN});
    if (!args->is_folder && (length < NAME_MAX_LEN) &&
        (cellul.starts(&(CatenaFinitaCfg){.src = args->name, .other = "index-", .cap = POOL_BYTES})) &&
        (!index->has ||
         (EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = args->name, .other_pointer = index->last) > 0)))
    {
        memor.cpy(&(MemoriaCfg){.dst = index->last, .src = args->name, .bytes = length + 1u});
        index->has = 1;
    }
}

typedef struct
{
    const char *folder;
    const char *name;
    char *out;
    const char *path;
    Reply *reply;
    VerbaLinea *err_msg;
    const char *one;
    const char *other;
    const Reply *reply_read;
    unsigned long long array;
    const char *match;
    const char *required;
    const char *key;
    const Reply *target;
    const Reply *model;
    const char *config;
} ExecutablesCmakeCtx;
// `name` joined to `folder` into `out`, sized for PATH_MAX_LEN
EMBED_INLINE void executables_in(const ExecutablesCmakeCtx *args)
{
    VerbaLinea line = {args->out, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->name);
    mmgr_line_finish(&line);
}

// the reply file at `path` read into `reply`: 1, or 0 with why given
EMBED_INLINE int executables_reply_file(const ExecutablesCmakeCtx *args)
{
    const char *path = args->path;
    Reply *reply = args->reply;
    if (EMBED_CALL(reply_path.read, ReplyPathCfg, .path = path, .reply_out = reply))
    {
        return 1;
    }
    command_line_message_put(&(MessageCfg){.id = "pages.cannot-read",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"path"},
                                           .values = (const char *const[]){path},
                                           .count = 1u});
    return 0;
}

// whether two texts are the same, ASCII's case aside
EMBED_INLINE int same_case_aside(const ExecutablesCmakeCtx *args)
{
    const char *other = args->other;
    return cellul.eq(&(CatenaFinitaCfg){.src = args->one, .other = other, .cap = POOL_BYTES, .ci = 1});
}

// the member `key` of the first item of the array at `array` whose member `match` is `required`, decoded into `out`. It
// has room for PATH_MAX_LEN. 1, or 0 where none is
EMBED_INLINE int executables_found_in(const ExecutablesCmakeCtx *args)
{
    const Reply *reply = args->reply_read;
    unsigned long long array = args->array;
    const char *key = args->key;
    char *out = args->out;
    for (unsigned long long item = EMBED_CALL(reply_array.first, ReplyArrayCfg, .reply = reply, .array = array);
         item != REPLY_NONE; item = EMBED_CALL(executables_reply.next, ReplyCfg, .reply = reply, .item = item))
    {
        if (EMBED_CALL(reply_at.string_is, ReplyAtCfg, .reply = reply,
                       .at = EMBED_CALL(reply_object.member, ReplyObjectCfg, .reply = reply, .object = item,
                                        .key = args->match),
                       .word_text = args->required))
        {
            return EMBED_CALL(
                reply_at_out.string, ReplyAtOutCfg, .reply = reply,
                .at = EMBED_CALL(reply_object.member, ReplyObjectCfg, .reply = reply, .object = item, .key = key),
                .out = out, .capacity = PATH_MAX_LEN);
        }
    }
    return 0;
}

// the first path of a target's artifacts that is no debug database or import library into `out`: 1, or 0
EMBED_INLINE int executables_artifact(const ExecutablesCmakeCtx *args)
{
    char *out = args->out;
    static const char *const s_passed[4] = {".pdb", ".lib", ".exp", ".ilk"};
    const unsigned long long artifacts =
        EMBED_CALL(reply_object.member, ReplyObjectCfg, .reply = args->target,
                   .object = EMBED_CALL(executables_reply.root, ReplyCfg, .reply = args->target), .key = "artifacts");
    for (unsigned long long item =
             EMBED_CALL(reply_array.first, ReplyArrayCfg, .reply = args->target, .array = artifacts);
         item != REPLY_NONE; item = EMBED_CALL(executables_reply.next, ReplyCfg, .reply = args->target, .item = item))
    {
        if (!EMBED_CALL(reply_at_out.string, ReplyAtOutCfg, .reply = args->target,
                        .at = EMBED_CALL(reply_object.member, ReplyObjectCfg, .reply = args->target, .object = item,
                                         .key = "path"),
                        .out = out, .capacity = PATH_MAX_LEN))
        {
            continue;
        }
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = out, .cap = POOL_BYTES});
        int passed = 0;
        {
            unsigned int at = 0u;
            while (!passed && (at < 4u))
            {
                passed = (length >= 4ULL) && EMBED_CALL(same_case_aside, ExecutablesCmakeCtx,
                                                        .one = out + length - 4ULL, .other = s_passed[at]);
                at += 1u;
            }
        }
        if (!passed)
        {
            return 1;
        }
    }
    return 0;
}

// the configuration of the code model named `config`, its case aside, else the first: its object, REPLY_NONE
// where the model contains none
EMBED_INLINE unsigned long long executables_configuration(const ExecutablesCmakeCtx *args)
{
    const unsigned long long configs = EMBED_CALL(
        reply_object.member, ReplyObjectCfg, .reply = args->model,
        .object = EMBED_CALL(executables_reply.root, ReplyCfg, .reply = args->model), .key = "configurations");
    const unsigned long long first =
        EMBED_CALL(reply_array.first, ReplyArrayCfg, .reply = args->model, .array = configs);
    for (unsigned long long item = first; item != REPLY_NONE;
         item = EMBED_CALL(executables_reply.next, ReplyCfg, .reply = args->model, .item = item))
    {
        char named[NAME_MAX_LEN];
        if (EMBED_CALL(reply_at_out.string, ReplyAtOutCfg, .reply = args->model,
                       .at = EMBED_CALL(reply_object.member, ReplyObjectCfg, .reply = args->model, .object = item,
                                        .key = "name"),
                       .out = named, .capacity = EMBED_SIZEOF(named)) &&
            EMBED_CALL(same_case_aside, ExecutablesCmakeCtx, .one = named, .other = args->config))
        {
            return item;
        }
    }
    return first;
}

int executables_cmake_artifact(const ExecutablesNameOutCtx *args)
{
    char reply_folder[PATH_MAX_LEN];
    EMBED_CALL(executables_in, ExecutablesCmakeCtx, .folder = args->build, .name = ".cmake/api/v1/reply",
               .out = reply_folder);
    Index index = {"", 0};
    if (!EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = reply_folder,
                    .each = index_each, .context_bytess = &index))
    {
        command_line_message_put(&(MessageCfg){.id = "executables-cmake.cannot-read",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"reply_folder"},
                                               .values = (const char *const[]){reply_folder},
                                               .count = 1u});
        return 0;
    }
    if (!index.has)
    {
        command_line_message_put(&(MessageCfg){.id = "executables-cmake.cmake-wrote-no-reply",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"reply_folder"},
                                               .values = (const char *const[]){reply_folder},
                                               .count = 1u});
        return 0;
    }
    char path[PATH_MAX_LEN];
    char file[PATH_MAX_LEN];
    EMBED_CALL(executables_in, ExecutablesCmakeCtx, .folder = reply_folder, .name = index.last, .out = path);
    Reply reply = {EMBED_NULL, 0ULL};
    if (!EMBED_CALL(executables_reply_file, ExecutablesCmakeCtx, .path = path, .reply = &reply,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    const int modelled = EMBED_CALL(
        executables_found_in, ExecutablesCmakeCtx, .reply_read = &reply,
        .array = EMBED_CALL(reply_object.member, ReplyObjectCfg, .reply = &reply,
                            .object = EMBED_CALL(executables_reply.root, ReplyCfg, .reply = &reply), .key = "objects"),
        .match = "type", .required = "codemodel", .key = "jsonFile", .out = file);
    EMBED_CALL(reply_path.let_go, ReplyPathCfg, .reply_out = &reply);
    if (!modelled)
    {
        mmgr_line_put(args->err_msg, command_line_message("executables-cmake.cmake-s-reply-contains"));
        return 0;
    }
    EMBED_CALL(executables_in, ExecutablesCmakeCtx, .folder = reply_folder, .name = file, .out = path);
    Reply model = {EMBED_NULL, 0ULL};
    if (!EMBED_CALL(executables_reply_file, ExecutablesCmakeCtx, .path = path, .reply = &model,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    const unsigned long long chosen =
        EMBED_CALL(executables_configuration, ExecutablesCmakeCtx, .model = &model, .config = args->config);
    int targeted = 0;
    if (chosen == REPLY_NONE)
    {
        mmgr_line_put(args->err_msg, command_line_message("executables-cmake.cmake-s-code-model"));
    }
    else
    {
        targeted = EMBED_CALL(executables_found_in, ExecutablesCmakeCtx, .reply_read = &model,
                              .array = EMBED_CALL(reply_object.member, ReplyObjectCfg, .reply = &model,
                                                  .object = chosen, .key = "targets"),
                              .match = "name", .required = args->name, .key = "jsonFile", .out = file);
        if (!targeted)
        {
            command_line_message_put(&(MessageCfg){.id = "executables-cmake.cmake-s-code-model-2",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"name"},
                                                   .values = (const char *const[]){args->name},
                                                   .count = 1u});
        }
    }
    EMBED_CALL(reply_path.let_go, ReplyPathCfg, .reply_out = &model);
    if (!targeted)
    {
        return 0;
    }
    EMBED_CALL(executables_in, ExecutablesCmakeCtx, .folder = reply_folder, .name = file, .out = path);
    Reply target = {EMBED_NULL, 0ULL};
    if (!EMBED_CALL(executables_reply_file, ExecutablesCmakeCtx, .path = path, .reply = &target,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    char artifact[PATH_MAX_LEN];
    const int found = EMBED_CALL(executables_artifact, ExecutablesCmakeCtx, .target = &target, .out = artifact);
    EMBED_CALL(reply_path.let_go, ReplyPathCfg, .reply_out = &target);
    if (!found)
    {
        command_line_message_put(&(MessageCfg){.id = "executables-cmake.cmake-no-file",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){args->name},
                                               .count = 1u});
        return 0;
    }
    const int absolute = EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = artifact) != 0ULL;
    if (absolute)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->out,
                                .src = artifact,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = artifact, .cap = POOL_BYTES}) + 1u});
    }
    else
    {
        EMBED_CALL(executables_in, ExecutablesCmakeCtx, .folder = args->build, .name = artifact, .out = args->out);
    }
    return 1;
}

int executables_meson_artifact(const ExecutablesNameOutCtx *args)
{
    const char *const arguments[3] = {"introspect", "--targets", args->build};
    RunResult *const run_result = run_result_alloc();
    if (!EMBED_CALL(executables_name_internal.output, ExecutablesNameCtx, .tool = "meson", .name = "meson",
                    .request = arguments, .count = 3u, .folder = EMBED_NULL, .run_result = run_result,
                    .err_msg = args->err_msg))
    {
        EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
        return 0;
    }
    // the program's output read where it is
    const Reply reply = {run_result->out, run_result->out_size};
    const unsigned long long targets = EMBED_CALL(executables_reply.root, ReplyCfg, .reply = &reply);
    int found = 0;
    for (unsigned long long item = EMBED_CALL(reply_array.first, ReplyArrayCfg, .reply = &reply, .array = targets);
         !found && (item != REPLY_NONE);
         item = EMBED_CALL(executables_reply.next, ReplyCfg, .reply = &reply, .item = item))
    {
        if (!EMBED_CALL(
                reply_at.string_is, ReplyAtCfg, .reply = &reply,
                .at = EMBED_CALL(reply_object.member, ReplyObjectCfg, .reply = &reply, .object = item, .key = "name"),
                .word_text = args->name) ||
            !EMBED_CALL(
                reply_at.string_is, ReplyAtCfg, .reply = &reply,
                .at = EMBED_CALL(reply_object.member, ReplyObjectCfg, .reply = &reply, .object = item, .key = "type"),
                .word_text = "executable"))
        {
            continue;
        }
        // the first target named so ends the search, also where it names no file
        found = EMBED_CALL(reply_at_out.string, ReplyAtOutCfg, .reply = &reply,
                           .at = EMBED_CALL(reply_array.item, ReplyArrayCfg, .reply = &reply,
                                            .array = EMBED_CALL(reply_object.member, ReplyObjectCfg, .reply = &reply,
                                                                .object = item, .key = "filename"),
                                            .index = 0ULL),
                           .out = args->out, .capacity = PATH_MAX_LEN)
                    ? 1
                    : -1;
    }
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    if (found != 1)
    {
        command_line_message_put(&(MessageCfg){.id = "executables-cmake.meson-no-executable",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){args->name},
                                               .count = 1u});
        return 0;
    }
    return 1;
}
