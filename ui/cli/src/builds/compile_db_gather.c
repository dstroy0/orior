// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compile_db_gather.c: the database gathered from the tree's builds. That is each CMake build's entries from its file
// API reply, and each Meson build's compile_commands.json. The code writes them together where they changed, and reads
// them for the compilers that they name
#include "../../../../includes/pool/pool.h"
#include "../text/sift.h"
#include "../../../../includes/text/text.h"
#include "compile_db_internal.h"
#include "../../../../includes/command_line/cli_internal_calls.h"

// the bytes of the tree's own database that the code reads and sifts at once. Also the bytes that each piece reads on
// past its own. Thus the code reads a key near its end whole
#define CLI_COMPILER_PIECE (1ULL << 20u)
#define CLI_COMPILER_OVERLAP (4ULL * CLI_PATH_MAX_LEN)

// the gathering's entries tree and flags taken. 1, or 0 where the cells cannot meet them
static int gather_cells_alloc(CliGathering *gather)
{
    const int entries = EMBED_CALL(cli_json_tree_nodes_max.json_reserve, CliJsonTreeNodesMaxCfg, .json = &gather->json,
                                   .nodes_max = CLI_GATHER_NODES_CAPACITY, .text_max = CLI_GATHER_TEXT_CAPACITY,
                                   .owner = g_cli_build_owner);
    platform_text_begun(&gather->flags_text, CLI_GATHER_FLAGS_CAPACITY, platform_place_g_cli_build_owner,
                        PLATFORM_TIER_TEMPORARY);
    const int reserved = entries && (gather->flags_text.cell != NULL);
    if (!reserved)
    {
        g_platform_guard->buf_release(gather->json.node, mmgr_owner_of_buf(platform_pool_series(), gather->json.node));
        EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&gather->json),
                   .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
        platform_text_ended(&gather->flags_text);
    }
    return reserved;
}

typedef struct
{
    const char *folder;
    unsigned int entries;
    CliDatabase *database;
    const char *project;
    unsigned long long time;
    const char *path;
    const char *root;
    const CliInputs *inputs;
    char *compiler;
    CliGathering *gather;
} CompileDbGatherCtx;
// the compiler `compiler`, its backslashes made slashes, put among the database's in order where it is not there yet
// and the list has room. The code marks the database as one that names cl where it is
static void cli_compiler_note(const CompileDbGatherCtx *args)
{
    EMBED_CALL(cli_text_size_from.swap, CliTextSizeFromCfg, .text_out = args->compiler,
               .size = cellul.len(&(CatenaFinitaCfg){.src = args->compiler, .cap = CLI_POOL_BYTES}), .from = '\\',
               .to = '/');
    unsigned int place = 0u;
    while ((place < args->database->compilers) &&
           (EMBED_CALL(cli_text_size_one.order, CliTextSizeOneCfg, .one = args->database->compiler[place],
                       .other_pointer = args->compiler) < 0))
    {
        place += 1u;
    }
    if (((place < args->database->compilers) &&
         (cellul.eq(&(CatenaFinitaCfg){
             .src = args->database->compiler[place], .other = args->compiler, .cap = CLI_POOL_BYTES}))) ||
        (args->database->compilers >= CLI_COMPILERS))
    {
        return;
    }
    for (unsigned int move = args->database->compilers; move > place; move -= 1u)
    {
        memor.cpy(&(MemoriaCfg){
            .dst = args->database->compiler[move],
            .src = args->database->compiler[move - 1u],
            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->database->compiler[move - 1u], .cap = CLI_POOL_BYTES}) +
                     1u});
    }
    memor.cpy(
        &(MemoriaCfg){.dst = args->database->compiler[place],
                      .src = args->compiler,
                      .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->compiler, .cap = CLI_POOL_BYTES}) + 1u});
    args->database->compilers += 1u;
    args->database->msvc =
        args->database->msvc || EMBED_CALL(cli_compile_db_table.is_cl, CliCompileDbCfg, .compiler = args->compiler);
}

// a database of the entries `entries`, given to clangd from `folder` where the caller gives one, with the compilers
// that they name
static void cli_of_entries(const CompileDbGatherCtx *args)
{
    const CliJson *const json = &args->gather->json;
    args->database->has_folder = args->folder != NULL;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->database->folder,
                                         .src = (args->folder != NULL) ? args->folder : "",
                                         .cap = sizeof(args->database->folder)});
    args->database->compilers = 0u;
    args->database->msvc = 0;
    for (unsigned int at = 0u; EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                          .json_read = json, .array = args->entries, .index = at) != CLI_JSON_NONE;
         at += 1u)
    {
        const unsigned int entry = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                              .json_read = json, .array = args->entries, .index = at);
        char compiler[CLI_PATH_MAX_LEN];
        const unsigned int arguments = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                  .json_read = json, .object = entry, .name = "arguments");
        const char *const first =
            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                          .json_read = json, .array = arguments, .index = 0u),
                       .length_pointer = NULL);
        unsigned long long size = 0ULL;
        const char *const command =
            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                          .object = entry, .name = "command"),
                       .length_pointer = &size);
        int found = 0;
        if (EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json, .node = arguments,
                       .type = CFG_JSON_ARRAY))
        {
            // a compiler past its room names another file, and so it counts as none, as a first word does
            found = (first != NULL) &&
                    (cellul.len(&(CatenaFinitaCfg){.src = first, .cap = sizeof(compiler)}) < sizeof(compiler));
            (void)cellul.copy(&(CatenaFinitaCfg){.dst = compiler, .src = found ? first : "", .cap = sizeof(compiler)});
        }
        else if (command != NULL)
        {
            found = EMBED_CALL(cli_compile_db_text_length_internal.compile_first_word, CliCompileDbTextLengthCtx,
                               .text = command, .length = size, .first = compiler);
        }
        if (found)
        {
            EMBED_CALL(cli_compiler_note, CompileDbGatherCtx, .database = args->database, .compiler = compiler);
        }
    }
}

// The tree's own database sifted for its compilers: the database, the read piece of the file, and its bytes. Also the
// place past which a hit is too near the piece's end for its value to be whole
typedef struct
{
    CliDatabase *database;
    const unsigned char *piece;
    unsigned long long piece_size;
    unsigned long long whole_before;
} CliCompilerSift;

// one place that the sift found an entry's key at. The code notes the compiler that its value names. That is the first
// string of an arguments array, or the first word of a command's string, its escapes read
static void cli_compiler_found(const CliEachAtCfg *args)
{
    const CliCompilerSift *const sift = (const CliCompilerSift *)args->context;
    if (args->at >= sift->whole_before)
    {
        return;
    }
    // Explicit cast reads the piece's bytes as the text the scans take, the same bytes
    const char *const piece = (const char *)sift->piece;
    const unsigned long long size = sift->piece_size;
    // the key's closing quote, then the colon, then the value's opening bracket or quote, each found a word at a time
    unsigned long long at = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = piece,
                                       .at = args->at, .size = size, .set = ":");
    at = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = piece, .at = at, .size = size,
                    .set = "[\"");
    const int arguments = (at < size) && (piece[at] == '[');
    at = arguments ? EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = piece, .at = at,
                                .size = size, .set = "\"")
                   : at;
    char value[CLI_PATH_MAX_LEN];
    unsigned long long length = 0ULL;
    at += 1ULL;
    // the value's bytes copied a run at a time to its closing quote, an escaped byte the byte after its backslash
    while ((at < size) && (length < (sizeof(value) - 1u)))
    {
        const unsigned long long stop = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                   .text = piece, .at = at, .size = size, .set = "\"\\");
        const unsigned long long room = (sizeof(value) - 1u) - length;
        const unsigned long long run = ((stop - at) < room) ? (stop - at) : room;
        memor.cpy(&(MemoriaCfg){.dst = value + length, .src = piece + at, .bytes = (embed_word)run});
        length += run;
        at += run;
        if ((at >= size) || (piece[at] == '"') || (length >= (sizeof(value) - 1u)))
        {
            break;
        }
        at += 1ULL;
        value[length] = (at < size) ? piece[at] : '\0';
        length += 1ULL;
        at += 1ULL;
    }
    value[length] = '\0';
    // the value filled its room before its closing quote: the copy cut it
    const int cut = (length >= (sizeof(value) - 1u)) && (at < size) && (piece[at] != '"');
    char compiler[CLI_PATH_MAX_LEN];
    int found = 0;
    if (arguments)
    {
        // a compiler cut short names another file, and so it counts as none
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = compiler, .src = value, .cap = sizeof(compiler)});
        found = (length != 0ULL) && !cut;
    }
    else
    {
        // a command's first word is whole where a word follows it within the value, and cut where it runs to the cut
        found = EMBED_CALL(cli_compile_db_text_length_internal.compile_first_word, CliCompileDbTextLengthCtx,
                           .text = value, .length = length, .first = compiler) &&
                !(cut && (cellul.len(&(CatenaFinitaCfg){.src = compiler, .cap = sizeof(compiler)}) == length));
    }
    if (found)
    {
        EMBED_CALL(cli_compiler_note, CompileDbGatherCtx, .database = sift->database, .compiler = compiler);
    }
}

// the tree's own database at `path`, read a piece at a time and sifted for the keys that hold a compiler. The code
// builds no tree of it. Its compilers go into `database`, which clangd gets from no folder
static void cli_of_file(const CompileDbGatherCtx *args)
{
    args->database->has_folder = 0;
    args->database->folder[0] = '\0';
    args->database->compilers = 0u;
    args->database->msvc = 0;
    unsigned long long size = 0ULL;
    unsigned char *const piece =
        g_platform_guard->temporary_buf_alloc(CLI_COMPILER_PIECE + CLI_COMPILER_OVERLAP, g_cli_compile_owner);
    if ((piece == NULL) ||
        !EMBED_CALL(cli_path_size_internal.file_size, CliPathSizeCtx, .path = args->path, .size_pointer = &size))
    {
        g_platform_guard->buf_release(piece, g_cli_compile_owner);
        return;
    }
    static const char *const s_keys[] = {"\"arguments\"", "\"command\""};
    // each piece reads on past its own bytes by the overlap, and a hit inside the overlap is the next piece's
    for (unsigned long long from = 0ULL; from < size; from += CLI_COMPILER_PIECE)
    {
        unsigned long long got = 0ULL;
        if (!EMBED_CALL(cli_path_from_internal.file_read_at, CliPathFromCtx, .path = args->path, .from = from,
                        .bytes_bytes = piece, .count_u64 = CLI_COMPILER_PIECE + CLI_COMPILER_OVERLAP, .got = &got))
        {
            break;
        }
        const int last = (from + got) >= size;
        CliCompilerSift sift = {args->database, piece, got, last ? got : CLI_COMPILER_PIECE};
        for (unsigned int key = 0u; key < (sizeof(s_keys) / sizeof(s_keys[0])); key += 1u)
        {
            (void)EMBED_CALL(cli_sift_length.find_all, CliSiftLengthCfg, .text = piece, .length = got,
                             .needle = (const unsigned char *)s_keys[key],
                             .needle_length = cellul.len(&(CatenaFinitaCfg){.src = s_keys[key], .cap = 16u}), .fold = 0,
                             .found = cli_compiler_found, .context = &sift);
        }
    }
    g_platform_guard->buf_release(piece, g_cli_compile_owner);
}

// a project's entries stored where it has none yet, or where the build configured these later
EMBED_INLINE void cli_project_append(const CompileDbGatherCtx *args)
{
    unsigned long long time = args->time;
    unsigned int entries = args->entries;
    unsigned int at = 0u;
    while ((at < args->gather->projects) &&
           (!cellul.eq(&(CatenaFinitaCfg){
               .src = args->gather->project[at].project, .other = args->project, .cap = CLI_POOL_BYTES})))
    {
        at += 1u;
    }
    if ((at == args->gather->projects) && (args->gather->projects < CLI_GATHER_PROJECTS))
    {
        memor.cpy(
            &(MemoriaCfg){.dst = args->gather->project[at].project,
                          .src = args->project,
                          .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->project, .cap = CLI_POOL_BYTES}) + 1u});
        args->gather->project[at].time = time;
        args->gather->project[at].entries = entries;
        args->gather->projects += 1u;
    }
    else if ((at < args->gather->projects) && (args->gather->project[at].time < time))
    {
        args->gather->project[at].time = time;
        args->gather->project[at].entries = entries;
    }
}

// the entries written, in a line given back after, where they differ from the file there
EMBED_INLINE void cli_write(const CompileDbGatherCtx *args)
{
    const char *path = args->path;
    const unsigned long long out_capacity =
        EMBED_CALL(cli_json_tree_node_out.json_pretty_capacity, CliJsonTreeNodeOutCfg, .json_read = &args->gather->json,
                   .indent = 2u);
    char *const out_cell = g_platform_guard->temporary_buf_alloc(out_capacity, g_cli_build_owner);
    VerbaLinea out = mmgr_line_over(out_cell, out_capacity);
    if (out.out == NULL)
    {
        return;
    }
    EMBED_CALL(cli_json_tree_node_out.json_write, CliJsonTreeNodeOutCfg, .json_read = &args->gather->json,
               .node = args->entries, .out = &out, .indent = 2u, .sorted = 0);
    if (mmgr_line_ok(&out))
    {
        unsigned long long size = 0ULL;
        const unsigned char *const there = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = path,
                                                      .size_pointer = &size, .owner = g_cli_build_owner);
        const int same = (there != NULL) && (size == out.at) &&
                         (memor.cmp(&(MemoriaCfg){.src = there, .other = out.out, .bytes = size}) == 0);
        g_platform_guard->buf_release((void *)(embed_word)there, g_cli_build_owner);
        char folder[CLI_PATH_MAX_LEN];
        if (!same && EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = path, .out = folder))
        {
            EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder);
            EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = out.out,
                       .size = out.at);
        }
    }
    g_platform_guard->buf_release(out.out, g_cli_build_owner);
}

// the gather itself, its cells taken: the database's compilers and folder
EMBED_INLINE void gather_reserve(const CompileDbGatherCtx *args);

void cli_compile_gather(const CliCompileDbRootCtx *args)
{
    // the code sifts the tree's own database for its compilers, and builds no tree of it
    if (args->inputs_read->own)
    {
        EMBED_CALL(cli_of_file, CompileDbGatherCtx, .path = args->inputs_read->file[0].path,
                   .database = args->database);
        return;
    }
    // the cell of this gather starts zero
    CliGathering *const gather = g_platform_guard->temporary_buf_alloc(sizeof(*gather), g_cli_build_owner);
    if (gather != NULL)
    {
        memor.set(&(MemoriaCfg){.dst = gather, .val = 0, .bytes = sizeof(*gather)});
    }
    if ((gather != NULL) && gather_cells_alloc(gather))
    {
        EMBED_CALL(gather_reserve, CompileDbGatherCtx, .gather = gather, .root = args->root,
                   .inputs = args->inputs_read, .database = args->database);
        g_platform_guard->buf_release(gather->json.node, mmgr_owner_of_buf(platform_pool_series(), gather->json.node));
        EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&gather->json),
                   .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
        platform_text_ended(&gather->flags_text);
    }
    else
    {
        args->database->has_folder = 0;
        args->database->folder[0] = '\0';
        args->database->compilers = 0u;
        args->database->msvc = 0;
    }
    g_platform_guard->buf_release(gather, g_cli_build_owner);
}

EMBED_INLINE void gather_reserve(const CompileDbGatherCtx *args)
{
    const char *root = args->root;
    CliJson *const json = &args->gather->json;
    // each CMake project's newest configuration, by the project's own folder, and each Meson build's
    args->gather->projects = 0u;
    for (unsigned int index = 0u; index < args->inputs->count; index += 1u)
    {
        const CliStamped *const file = &args->inputs->file[index];
        const char *name = file->path;
        const unsigned long long name_end =
            EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = file->path,
                       .at = cellul.len(&(CatenaFinitaCfg){.src = file->path, .cap = CLI_POOL_BYTES}), .set = "/\\");
        name = (name_end != 0ULL) ? (file->path + name_end) : name;
        char project[CLI_PATH_MAX_LEN] = "";
        unsigned int entries = CLI_JSON_NONE;
        if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "compile_commands.json", .cap = CLI_POOL_BYTES}))
        {
            char folder[CLI_PATH_MAX_LEN];
            entries = EMBED_CALL(cli_compile_db_path_internal.compile_json_read, CliCompileDbPathCtx, .json = json,
                                 .path = file->path);
            entries = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                 .node = entries, .type = CFG_JSON_ARRAY)
                          ? entries
                          : EMBED_CALL(cli_json_tree_type.json_init, CliJsonTreeTypeCfg, .json = json,
                                       .type = CFG_JSON_ARRAY);
            if (!EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = file->path,
                            .out = folder) ||
                !EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = folder, .out = project))
            {
                project[0] = '\0';
            }
        }
        else
        {
            entries = EMBED_CALL(cli_compile_db_index_internal.compile_cmake_entries, CliCompileDbIndexCtx,
                                 .gather = args->gather, .index_read = file->path, .source = project);
        }
        if (entries != CLI_JSON_NONE)
        {
            EMBED_CALL(cli_project_append, CompileDbGatherCtx, .gather = args->gather, .project = project,
                       .time = file->time, .entries = entries);
        }
    }
    // the projects by their folders, their entries one after another
    for (unsigned int at = 1u; at < args->gather->projects; at += 1u)
    {
        const CliProject entry = args->gather->project[at];
        unsigned int place = at;
        while ((place > 0u) &&
               (EMBED_CALL(cli_text_size_one.order, CliTextSizeOneCfg, .one = args->gather->project[place - 1u].project,
                           .other_pointer = entry.project) > 0))
        {
            args->gather->project[place] = args->gather->project[place - 1u];
            place -= 1u;
        }
        args->gather->project[place] = entry;
    }
    const unsigned int all =
        EMBED_CALL(cli_json_tree_type.json_init, CliJsonTreeTypeCfg, .json = json, .type = CFG_JSON_ARRAY);
    for (unsigned int at = 0u; at < args->gather->projects; at += 1u)
    {
        const unsigned int entries = args->gather->project[at].entries;
        for (unsigned int item = 0u; EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                                .json_read = json, .array = entries, .index = item) != CLI_JSON_NONE;
             item += 1u)
        {
            EMBED_CALL(cli_json_tree_array.json_append, CliJsonTreeArrayCfg, .json = json, .array = all,
                       .value =
                           EMBED_CALL(cli_json_tree.json_copy, CliJsonTreeCfg, .json = json,
                                      .node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                                         .json_read = json, .array = entries, .index = item)));
        }
    }
    if (EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg, .json_read = json, .array = all,
                   .index = 0u) == CLI_JSON_NONE)
    {
        args->database->has_folder = 0;
        args->database->folder[0] = '\0';
        args->database->compilers = 0u;
        args->database->msvc = 0;
        return;
    }
    char path[CLI_PATH_MAX_LEN];
    char folder[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = CLI_COMPILE_WRITTEN, .joined = path);
    EMBED_CALL(cli_write, CompileDbGatherCtx, .gather = args->gather, .path = path, .entries = all);
    EMBED_CALL(cli_of_entries, CompileDbGatherCtx, .gather = args->gather,
               .folder =
                   EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = path, .out = folder)
                       ? folder
                       : NULL,
               .entries = all, .database = args->database);
}
