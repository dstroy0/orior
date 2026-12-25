// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// query_internal.h: what the modules of the query share. That is its includes, its bounds, the writer, the run, and the
// context that a loop runs under. Also the calls that the platforms give (query_calls.c, windows_query.c,
// posix_query.c), and the functions that one module reads from another
#ifndef QUERY_INTERNAL_H
#define QUERY_INTERNAL_H
#include "../../file_defs/qry/qry_read.h"
#include "../../file_defs/qry/writer/qry_member.h"
#include "../callback_cfg/callback_cfg.h"
#include "../pool/pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_dispatch_layout.h"
#include "memoria_operor/memoria_operor.h"
#include "query.h"
#include "query_calls.h"

// what the query's modules occupy in the cellblock, their own count, every cell the query takes and gives back counted

// the max files that a run reads or leaves, and the max settings that a context appends. Also the max words that a
// command takes, and the max runs of a folder that the query walks
#define QUERY_LEAVES_MAX 256u

// MMgr's line: the sources of its text writer and its calls of memory, with no platform under them. A device link takes
// their device pass beside a tool's .cu files, as exact_types_device_line compiles them. The hook of the vendor's
// tables (tables_intercept.c) also builds them, into a library that Linux loads before the C library
static const char *const query_mmgr_line[] = {"includes/mmgr/src/ascii_persona_bitorum/*.c",
                                              "includes/mmgr/src/verba_scribo/*.c",
                                              "includes/mmgr/src/cellularum_laboro/*.c",
                                              "includes/mmgr/src/clz/*.c",
                                              "includes/mmgr/src/fractio/*.c",
                                              "includes/mmgr/src/memoria_operor/*.c",
                                              "includes/mmgr/src/proximus_operor/*.c",
                                              "includes/mmgr/src/transformo/*.c",
                                              "includes/mmgr/src/verbum_scrutor/*.c",
                                              "includes/mmgr/src/impensa_ancorae_acus/impensa_ancorae_acus.c",
                                              "includes/mmgr/src/impensa_ancorae_acus/impensa_ancorae_acus_generic.c",
                                              NULL};
// MMgr's include folders and settings, which every compile of MMgr's sources gets
static const char *const query_mmgr_includes[] = {"includes/mmgr/include", "includes/mmgr/src",
                                                  "includes/embedded_types/include", "includes/mmgr/test/support",
                                                  NULL};
static const char *const query_mmgr_settings[] = {"-DMMGR_ENABLE_DMA=0", "-DMMGR_ENABLE_EXTRAM=0",
                                                  "-DMMGR_ALIGN_BYTES=32", "-DMMGR_CARCER_OWNERS=1024u",
#if defined(__linux__) && defined(__aarch64__)
                                                  // the atomics inline, as the build of the library writes them:
                                                  // the outline helpers need the C library
                                                  "-mno-outline-atomics",
#endif
                                                  NULL};

#define QUERY_RUNS_MAX 4096u

// how long the writer waits for its shared memory, in steps of ten milliseconds
#define QUERY_READY_STEPS 3000u

// how many runs of a folder the code keeps where nothing sets QRY_RETAINED
#define QUERY_RETAIN_MAX 64u

// the cell of `count` paths, taken in place of the list's cell. Returns 1, or 0 where the cells refuse it and the
// list has no capacity (tools/tools.c)
int query_paths_alloc(const QueryPathsCtx *args);

// where a started process's output and errors go: nowhere, or piped back to this process. Also where this process's own
// go, or its output alone piped back and its errors nowhere
#define QUERY_OUTPUT_NONE 0

#define QUERY_OUTPUT_PIPED 1

// `text` printed through the context's sink, and passed to the run this process is a member of as its console
void query_print(const QueryTextCtx *args);
// the path `under` the top of the tree written into `path`, sized for QUERY_PATH_MAX_LEN
void query_at(const QueryContextUnderCtx *args);

// the leaves decided (leaves.c, leaves_diff.c)
int query_leaves_settle(const QueryContextErrMsgCtx *args);
void query_leaf_show(const QueryPathTreeCtx *args);

// the tools built (tools.c)
int query_tool_build(const QueryNameCapacityCtx *args);
int query_tool_built_into(const QueryNameCapacityCtx *args);
void query_binary_name(const QueryNameCapacityCtx *args);

typedef struct
{
    int (*paths_alloc)(const QueryPathsCtx *args);
} QueryPathsNs;
EMBED_TABLE_LAYOUT(QueryPathsNs, paths_alloc);
EMBED_TABLE_STORAGE QueryPathsNs query_paths_internal EMBED_UNUSED = {
    .paths_alloc = query_paths_alloc,
};

typedef struct
{
    int (*environment_set)(const QueryNameCtx *args);
} QueryNameNsTable;
EMBED_TABLE_LAYOUT(QueryNameNsTable, environment_set);
EMBED_TABLE_STORAGE QueryNameNsTable query_name_internal EMBED_UNUSED = {
    .environment_set = query_environment_set,
};

typedef struct
{
    int (*environment_write)(const QueryNameOutCtx *args);
} QueryNameOutNs;
EMBED_TABLE_LAYOUT(QueryNameOutNs, environment_write);
EMBED_TABLE_STORAGE QueryNameOutNs query_name_out_internal EMBED_UNUSED = {
    .environment_write = query_environment_write,
};

typedef struct
{
    int (*modified_set)(const QueryPathSecondsTypeCtx *args);
} QueryPathSecondsTypeNs;
EMBED_TABLE_LAYOUT(QueryPathSecondsTypeNs, modified_set);
EMBED_TABLE_STORAGE QueryPathSecondsTypeNs query_path_seconds_type_internal EMBED_UNUSED = {
    .modified_set = query_modified_set,
};

typedef struct
{
    int (*path_full)(const QueryCapacityPathCtx *args);
} QueryCapacityPathNs;
EMBED_TABLE_LAYOUT(QueryCapacityPathNs, path_full);
EMBED_TABLE_STORAGE QueryCapacityPathNs query_capacity_path_internal EMBED_UNUSED = {
    .path_full = query_path_full,
};

typedef struct
{
    unsigned long long (*terminal_line_read)(const QueryCapacityLineCtx *args);
} QueryCapacityLineNs;
EMBED_TABLE_LAYOUT(QueryCapacityLineNs, terminal_line_read);
EMBED_TABLE_STORAGE QueryCapacityLineNs query_capacity_line_internal EMBED_UNUSED = {
    .terminal_line_read = query_terminal_line_read,
};

typedef struct
{
    void (*print)(const QueryTextCtx *args);
} QueryTextNsTable;
EMBED_TABLE_LAYOUT(QueryTextNsTable, print);
EMBED_TABLE_STORAGE QueryTextNsTable query_text_internal EMBED_UNUSED = {
    .print = query_print,
};

typedef struct
{
    void (*at)(const QueryContextUnderCtx *args);
} QueryContextUnderNs;
EMBED_TABLE_LAYOUT(QueryContextUnderNs, at);
EMBED_TABLE_STORAGE QueryContextUnderNs query_context_under_internal EMBED_UNUSED = {
    .at = query_at,
};

typedef struct
{
    int (*writer_start)(const QueryWriterCtx *args);
    int (*writer_init)(const QueryWriterCtx *args);
    int (*writer_runs)(const QueryWriterCtx *args);
} QueryWriterNs;
EMBED_TABLE_LAYOUT(QueryWriterNs, writer_start, writer_init, writer_runs);
EMBED_TABLE_STORAGE QueryWriterNs query_writer_internal EMBED_UNUSED = {
    .writer_start = query_writer_start,
    .writer_init = query_writer_init,
    .writer_runs = query_writer_runs,
};

typedef struct
{
    int (*writer_join)(const QueryErrMsgWriterCtx *args);
    void (*writer_part)(const QueryErrMsgWriterCtx *args);
    int (*writer_stop)(const QueryErrMsgWriterCtx *args);
} QueryErrMsgWriterNs;
EMBED_TABLE_LAYOUT(QueryErrMsgWriterNs, writer_join, writer_part, writer_stop);
EMBED_TABLE_STORAGE QueryErrMsgWriterNs query_err_msg_writer_internal EMBED_UNUSED = {
    .writer_join = query_writer_join,
    .writer_part = query_writer_part,
    .writer_stop = query_writer_stop,
};

typedef struct
{
    int (*writer_is_member)(const QueryCountNameCtx *args);
    int (*writer_latest)(const QueryCountNameCtx *args);
    int (*writer_records_import)(const QueryCountNameCtx *args);
    int (*writer_read)(const QueryCountNameCtx *args);
    char *(*writer_read_alloc)(const QueryCountNameCtx *args);
    int (*writer_current)(const QueryCountNameCtx *args);
} QueryCountNameNs;
EMBED_TABLE_LAYOUT(QueryCountNameNs, writer_is_member, writer_latest, writer_records_import, writer_read,
                   writer_read_alloc, writer_current);
EMBED_TABLE_STORAGE QueryCountNameNs query_count_name_internal EMBED_UNUSED = {
    .writer_is_member = query_writer_is_member,
    .writer_latest = query_writer_latest,
    .writer_records_import = query_writer_records_import,
    .writer_read = query_writer_read,
    .writer_read_alloc = query_writer_read_alloc,
    .writer_current = query_writer_current,
};

typedef struct
{
    int (*writer_append)(const QueryNameBytesCtx *args);
} QueryNameBytesNs;
EMBED_TABLE_LAYOUT(QueryNameBytesNs, writer_append);
EMBED_TABLE_STORAGE QueryNameBytesNs query_name_bytes_internal EMBED_UNUSED = {
    .writer_append = query_writer_append,
};

typedef struct
{
    int (*writer_records_import_list)(const QueryFromWriterCtx *args);
} QueryFromWriterNs;
EMBED_TABLE_LAYOUT(QueryFromWriterNs, writer_records_import_list);
EMBED_TABLE_STORAGE QueryFromWriterNs query_from_writer_internal EMBED_UNUSED = {
    .writer_records_import_list = query_writer_records_import_list,
};

typedef struct
{
    int (*writer_tee)(const QueryWordsNameCtx *args);
} QueryWordsNameNs;
EMBED_TABLE_LAYOUT(QueryWordsNameNs, writer_tee);
EMBED_TABLE_STORAGE QueryWordsNameNs query_words_name_internal EMBED_UNUSED = {
    .writer_tee = query_writer_tee,
};

typedef struct
{
    unsigned int (*runs_each)(const QueryFolderNumberCtx *args);
} QueryFolderNumberNs;
EMBED_TABLE_LAYOUT(QueryFolderNumberNs, runs_each);
EMBED_TABLE_STORAGE QueryFolderNumberNs query_folder_number_internal EMBED_UNUSED = {
    .runs_each = query_runs_each,
};

typedef struct
{
    unsigned int (*runs_count)(const QueryFolderMaxCtx *args);
    void (*runs_prune)(const QueryFolderMaxCtx *args);
} QueryFolderMaxNs;
EMBED_TABLE_LAYOUT(QueryFolderMaxNs, runs_count, runs_prune);
EMBED_TABLE_STORAGE QueryFolderMaxNs query_folder_max_internal EMBED_UNUSED = {
    .runs_count = query_runs_count,
    .runs_prune = query_runs_prune,
};

typedef struct
{
    int (*runs_alloc)(const QueryFolderRunsCtx *args);
} QueryFolderRunsNs;
EMBED_TABLE_LAYOUT(QueryFolderRunsNs, runs_alloc);
EMBED_TABLE_STORAGE QueryFolderRunsNs query_folder_runs_internal EMBED_UNUSED = {
    .runs_alloc = query_runs_alloc,
};

typedef struct
{
    void (*next_name)(const QueryFolderCapacityCtx *args);
} QueryFolderCapacityNs;
EMBED_TABLE_LAYOUT(QueryFolderCapacityNs, next_name);
EMBED_TABLE_STORAGE QueryFolderCapacityNs query_folder_capacity_internal EMBED_UNUSED = {
    .next_name = query_next_name,
};

typedef struct
{
    void (*by_name)(const QueryCapacityPathNameCtx *args);
} QueryCapacityPathNameNs;
EMBED_TABLE_LAYOUT(QueryCapacityPathNameNs, by_name);
EMBED_TABLE_STORAGE QueryCapacityPathNameNs query_capacity_path_name_internal EMBED_UNUSED = {
    .by_name = query_by_name,
};

typedef struct
{
    int (*open)(const QueryCapacityQryPathCtx *args);
} QueryCapacityQryPathNs;
EMBED_TABLE_LAYOUT(QueryCapacityQryPathNs, open);
EMBED_TABLE_STORAGE QueryCapacityQryPathNs query_capacity_qry_path_internal EMBED_UNUSED = {
    .open = query_open,
};

typedef struct
{
    int (*crystal)(const QueryCapacityRootCtx *args);
} QueryCapacityRootNs;
EMBED_TABLE_LAYOUT(QueryCapacityRootNs, crystal);
EMBED_TABLE_STORAGE QueryCapacityRootNs query_capacity_root_internal EMBED_UNUSED = {
    .crystal = query_crystal,
};

typedef struct
{
    int (*run_joining)(const QueryErrMsgRootCtx *args);
} QueryErrMsgRootNs;
EMBED_TABLE_LAYOUT(QueryErrMsgRootNs, run_joining);
EMBED_TABLE_STORAGE QueryErrMsgRootNs query_err_msg_root_internal EMBED_UNUSED = {
    .run_joining = query_run_joining,
};

typedef struct
{
    int (*run_output_relay)(const QueryCountFolderCtx *args);
} QueryCountFolderNs;
EMBED_TABLE_LAYOUT(QueryCountFolderNs, run_output_relay);
EMBED_TABLE_STORAGE QueryCountFolderNs query_count_folder_internal EMBED_UNUSED = {
    .run_output_relay = query_run_files_add,
};

typedef struct
{
    int (*run_read)(const QueryCountErrMsgCtx *args);
    void (*run_leave)(const QueryCountErrMsgCtx *args);
} QueryCountErrMsgNs;
EMBED_TABLE_LAYOUT(QueryCountErrMsgNs, run_read, run_leave);
EMBED_TABLE_STORAGE QueryCountErrMsgNs query_count_err_msg_internal EMBED_UNUSED = {
    .run_read = query_run_read,
    .run_leave = query_run_leave,
};

typedef struct
{
    int (*run_end)(const QueryContextErrMsgRunCtx *args);
    int (*run_stop)(const QueryContextErrMsgRunCtx *args);
} QueryContextErrMsgRunNs;
EMBED_TABLE_LAYOUT(QueryContextErrMsgRunNs, run_end, run_stop);
EMBED_TABLE_STORAGE QueryContextErrMsgRunNs query_context_err_msg_run_internal EMBED_UNUSED = {
    .run_end = query_run_end,
    .run_stop = query_run_stop,
};

typedef struct
{
    int (*leaves_settle)(const QueryContextErrMsgCtx *args);
} QueryContextErrMsgNs;
EMBED_TABLE_LAYOUT(QueryContextErrMsgNs, leaves_settle);
EMBED_TABLE_STORAGE QueryContextErrMsgNs query_context_err_msg_internal EMBED_UNUSED = {
    .leaves_settle = query_leaves_settle,
};

typedef struct
{
    void (*leaf_show)(const QueryPathTreeCtx *args);
} QueryPathTreeNs;
EMBED_TABLE_LAYOUT(QueryPathTreeNs, leaf_show);
EMBED_TABLE_STORAGE QueryPathTreeNs query_path_tree_internal EMBED_UNUSED = {
    .leaf_show = query_leaf_show,
};

typedef struct
{
    int (*tool_build)(const QueryNameCapacityCtx *args);
    int (*tool_built_into)(const QueryNameCapacityCtx *args);
    void (*binary_name)(const QueryNameCapacityCtx *args);
} QueryNameCapacityNs;
EMBED_TABLE_LAYOUT(QueryNameCapacityNs, tool_build, tool_built_into, binary_name);
EMBED_TABLE_STORAGE QueryNameCapacityNs query_name_capacity_internal EMBED_UNUSED = {
    .tool_build = query_tool_build,
    .tool_built_into = query_tool_built_into,
    .binary_name = query_binary_name,
};

#endif
