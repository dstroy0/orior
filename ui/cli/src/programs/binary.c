// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// binary.c: a Windows program's imports and delay-loaded imports, each looked for as Windows' loader looks for it. Also
// the libraries that those load in turn, and what a report tells. Last, the libraries found through a PATH copied
// beside the program
#include "binary.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

// the Visual C++ runtime's libraries, which its Redistributable installs, and their debug forms, which only Visual
// Studio installs
static const char *const s_redistributable[9] = {"vcruntime140.dll", "vcruntime140_1.dll", "msvcp140.dll",
                                                 "msvcp140_1.dll",   "msvcp140_2.dll",     "msvcp140_atomic_wait.dll",
                                                 "concrt140.dll",    "vccorlib140.dll",    "vcomp140.dll"};

static const char *const s_debug_runtime[7] = {"vcruntime140d.dll", "vcruntime140_1d.dll", "msvcp140d.dll",
                                               "msvcp140_1d.dll",   "msvcp140_2d.dll",     "ucrtbased.dll",
                                               "concrt140d.dll"};

// a library to look for, its name and the file that loads it. It is a record of the queue, which is a movable cell of
// the call that grows as the libraries' imports fill it
typedef struct
{
    char name[NAME_MAX_LEN];
    char by[NAME_MAX_LEN];
} CliQueued;

// a movable cell of the call and its bytes
typedef struct
{
    const CarcerMovableEntry *cell;
    unsigned long long bytes;
} CliBinaryCell;

// the queue's first size, in records
#define CLI_BINARY_QUEUE_FIRST (8ULL * EMBED_SIZEOF(CliQueued))

unsigned long long cli_binary_number(const CliBinaryBytesSizeCfg *args)
{
    if ((args->at + args->width) > args->size)
    {
        return 0ULL;
    }
    unsigned long long value = 0ULL;
    for (unsigned int byte = args->width; byte > 0u; byte -= 1u)
    {
        value = (value << 8u) | args->bytes[args->at + byte - 1u];
    }
    return value;
}

int cli_binary_text(const CliBinaryBytesCfg *args)
{
    const unsigned char *bytes = args->bytes;
    const unsigned char *const zero =
        (args->at < args->size)
            ? memor.chr(&(MemoriaCfg){.src = bytes + args->at, .val = 0, .bytes = args->size - args->at})
            : EMBED_NULL;
    const unsigned long long end = (zero != EMBED_NULL) ? (unsigned long long)(zero - bytes) : args->size;
    if (end >= args->size)
    {
        return 0;
    }
    VerbaLinea line = {args->out, args->capacity, 0ULL};
    // the bytes of a name read as the text they write
    mmgr_line_put_n(&line, (const char *)(bytes + args->at), end - args->at);
    return mmgr_line_finish(&line) != 0ULL;
}

typedef struct
{
    const char *name;
    char *out;
    const char *lower;
    const char *const *names;
    unsigned int count;
    const unsigned char *bytes;
    unsigned long long size;
    unsigned long long table;
    unsigned int sections;
    unsigned long long rva;
    unsigned long long *offset;
    unsigned int machine;
    char (*folders)[PATH_MAX_LEN];
    const char (*folders_callback)[PATH_MAX_LEN];
    const CarcerMovableEntry *folders_cell;
    char *at;
    const char *path;
    const CarcerMovableEntry *orior_path;
    unsigned int orior_count;
    CliBinaryReport *report;
    VerbaLinea *err_msg;
    CliBinaryCell *store;
    unsigned long long needed;
    unsigned int queued;
    const char *by;
} BinaryCtx;
// a name in lower case into `out`, sized for NAME_MAX_LEN
EMBED_INLINE void cli_lower(const BinaryCtx *args)
{
    char *out = args->out;
    (void)EMBED_CALL(text_out_capacity.lowered_into, TextOutCapacityCfg, .out_capacity = out, .capacity = NAME_MAX_LEN,
                     .text = args->name);
}

// the cell of `store` grown to `needed` bytes where it is less, doubled from its size. The call copies its records
// over, and gives the cell before back. 1, or 0 where the cells cannot meet it
EMBED_INLINE int toolchains_cell_grown(const BinaryCtx *args)
{
    CliBinaryCell *const store = args->store;
    if (args->needed <= store->bytes)
    {
        return 1;
    }
    const unsigned long long doubled = (store->bytes != 0ULL) ? (store->bytes * 2ULL) : CLI_BINARY_QUEUE_FIRST;
    // The queue asks one record more than it holds, and its cell holds a record at least. The doubled cell thus holds
    // the ask, and the coverage report drops the arm of an ask past it
    const unsigned long long bytes =
        (doubled < args->needed) ? args->needed : doubled; // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(bytes, g_programs_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    for (unsigned long long at = 0ULL; at < store->bytes; at += EMBED_SIZEOF(CliQueued))
    {
        CliQueued record;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = store->cell, .offset = (embed_word)at, .dst = &record, .bytes = EMBED_SIZEOF(record)});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = (embed_word)at, .src = &record, .bytes = EMBED_SIZEOF(record)});
    }
    if (store->cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(store->cell, g_programs_owner);
    }
    store->cell = cell;
    store->bytes = bytes;
    return 1;
}

// the library `name`, which `by` loads, written as the queue's record at `queued`, the queue grown to hold it first:
// 1, or 0 where the cells cannot hold it
EMBED_INLINE int cli_queued_put(const BinaryCtx *args)
{
    if (!EMBED_CALL(toolchains_cell_grown, BinaryCtx, .store = args->store,
                    .needed = ((unsigned long long)args->queued + 1ULL) * EMBED_SIZEOF(CliQueued)))
    {
        return 0;
    }
    CliQueued record;
    VerbaLinea name = {record.name, EMBED_SIZEOF(record.name), 0ULL};
    mmgr_line_put(&name, args->name);
    (void)mmgr_line_finish(&name);
    VerbaLinea by = {record.by, EMBED_SIZEOF(record.by), 0ULL};
    mmgr_line_put(&by, args->by);
    (void)mmgr_line_finish(&by);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = args->store->cell,
                            .offset = (embed_word)args->queued * EMBED_SIZEOF(CliQueued),
                            .src = &record,
                            .bytes = EMBED_SIZEOF(record)});
    return 1;
}

EMBED_INLINE int on_list(const BinaryCtx *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->lower, .other = args->names[at], .cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

// The place in the file of a virtual address of the program, by its sections: 1, or 0 where none contains it
EMBED_INLINE int cli_offset(const BinaryCtx *args)
{
    const unsigned char *bytes = args->bytes;
    unsigned long long size = args->size;
    unsigned long long *offset = args->offset;
    for (unsigned int index = 0u; index < args->sections; index += 1u)
    {
        const unsigned long long at = args->table + (index * 40ULL);
        const unsigned long long virtual_size = EMBED_CALL(cli_binary_bytes_size.number, CliBinaryBytesSizeCfg,
                                                           .bytes = bytes, .size = size, .at = at + 8u, .width = 4u);
        const unsigned long long raw_size = EMBED_CALL(cli_binary_bytes_size.number, CliBinaryBytesSizeCfg,
                                                       .bytes = bytes, .size = size, .at = at + 16u, .width = 4u);
        const unsigned long long length = (virtual_size > raw_size) ? virtual_size : raw_size;
        const unsigned long long start = EMBED_CALL(cli_binary_bytes_size.number, CliBinaryBytesSizeCfg, .bytes = bytes,
                                                    .size = size, .at = at + 12u, .width = 4u);
        const unsigned long long raw = EMBED_CALL(cli_binary_bytes_size.number, CliBinaryBytesSizeCfg, .bytes = bytes,
                                                  .size = size, .at = at + 20u, .width = 4u);
        if ((at + 24ULL) <= size && (args->rva >= start) && (args->rva < (start + length)))
        {
            *offset = args->rva - start + raw;
            return 1;
        }
    }
    return 0;
}

int cli_pe_imports(const CliBinaryErrMsgCfg *args)
{
    const unsigned char *bytes = args->bytes;
    unsigned long long size = args->size;
    unsigned int *machine = args->machine;
    int count = args->count_i32;
    unsigned int capacity = args->capacity_u32;
    if (size < 0x40ULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("binary.file-ends-inside-headers"));
        return -1;
    }
    const unsigned long long pe = EMBED_CALL(cli_binary_bytes_size.number, CliBinaryBytesSizeCfg, .bytes = bytes,
                                             .size = size, .at = 0x3cu, .width = 4u);
    if (((pe + 4ULL) > size) || (memor.cmp(&(MemoriaCfg){.src = bytes + pe, .other = "PE\0\0", .bytes = 4u}) != 0))
    {
        mmgr_line_put(args->err_msg, command_line_message("binary.file-not-windows-executable"));
        return -1;
    }
    // a machine and a count of sections are 16 bits
    *machine = (unsigned int)EMBED_CALL(cli_binary_bytes_size.number, CliBinaryBytesSizeCfg, .bytes = bytes,
                                        .size = size, .at = pe + 4u, .width = 2u);
    const unsigned int sections = (unsigned int)EMBED_CALL(cli_binary_bytes_size.number, CliBinaryBytesSizeCfg,
                                                           .bytes = bytes, .size = size, .at = pe + 6u, .width = 2u);
    const unsigned long long optional_size = EMBED_CALL(cli_binary_bytes_size.number, CliBinaryBytesSizeCfg,
                                                        .bytes = bytes, .size = size, .at = pe + 20u, .width = 2u);
    const unsigned long long optional = pe + 24ULL;
    const unsigned long long magic = EMBED_CALL(cli_binary_bytes_size.number, CliBinaryBytesSizeCfg, .bytes = bytes,
                                                .size = size, .at = optional, .width = 2u);
    if ((magic != 0x20bu) && (magic != 0x10bu))
    {
        mmgr_line_put(args->err_msg, command_line_message("binary.impero-does-not-support"));
        return -1;
    }
    const unsigned long long directories = optional + ((magic == 0x20bu) ? 112ULL : 96ULL);
    const unsigned long long table = optional + optional_size;
    // the import directory's entries are 20 bytes with the name at 12; the delay-load directory's 32 with the name at 4
    static const unsigned int s_reads[2][3] = {{1u, 20u, 12u}, {13u, 32u, 4u}};
    for (unsigned int each = 0u; each < 2u; each += 1u)
    {
        const unsigned long long rva =
            EMBED_CALL(cli_binary_bytes_size.number, CliBinaryBytesSizeCfg, .bytes = bytes, .size = size,
                       .at = directories + (s_reads[each][0] * 8ULL), .width = 4u);
        unsigned long long at = 0ULL;
        if ((rva == 0ULL) || !EMBED_CALL(cli_offset, BinaryCtx, .bytes = bytes, .size = size, .table = table,
                                         .sections = sections, .rva = rva, .offset = &at))
        {
            continue;
        }
        for (;;)
        {
            const unsigned long long step = s_reads[each][1];
            int zeros = (at + step) <= size;
            unsigned long long byte = 0ULL;
            while (zeros && (byte < step))
            {
                zeros = bytes[at + byte] == 0u;
                byte += 1ULL;
            }
            const unsigned long long name_rva =
                EMBED_CALL(cli_binary_bytes_size.number, CliBinaryBytesSizeCfg, .bytes = bytes, .size = size,
                           .at = at + s_reads[each][2], .width = 4u);
            if (((at + step) > size) || zeros || (name_rva == 0ULL))
            {
                break;
            }
            at += step;
            unsigned long long name_at = 0ULL;
            char name[NAME_MAX_LEN];
            if (!EMBED_CALL(cli_offset, BinaryCtx, .bytes = bytes, .size = size, .table = table, .sections = sections,
                            .rva = name_rva, .offset = &name_at) ||
                !EMBED_CALL(cli_binary_bytes.text, CliBinaryBytesCfg, .bytes = bytes, .size = size, .at = name_at,
                            .out = name, .capacity = EMBED_SIZEOF(name)))
            {
                continue;
            }
            char lower[NAME_MAX_LEN];
            EMBED_CALL(cli_lower, BinaryCtx, .name = name, .out = lower);
            int known = 0;
            int index = 0;
            while (!known && (index < count))
            {
                char other[NAME_MAX_LEN];
                EMBED_CALL(cli_lower, BinaryCtx, .name = args->names[index], .out = other);
                known = cellul.eq(&(CatenaFinitaCfg){.src = other, .other = lower, .cap = POOL_BYTES});
                index += 1;
            }
            if (!known && ((unsigned int)count < capacity))
            {
                memor.cpy(&(MemoriaCfg){.dst = args->names[count],
                                        .src = name,
                                        .bytes = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}) + 1u});
                count += 1;
            }
        }
    }
    return count;
}

// The folders that Windows itself loads a program's DLLs from. That is System32, or SysWOW64 for a 32-bit program on a
// 64-bit system. Also the old 16-bit System folder, and the Windows folder
EMBED_INLINE unsigned int cli_windows_folders(const BinaryCtx *args)
{
    char windows[PATH_MAX_LEN];
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "SystemRoot",
                    .value_out = windows, .capacity = EMBED_SIZEOF(windows)))
    {
        memor.cpy(&(MemoriaCfg){.dst = windows,
                                .src = "C:\\Windows",
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = "C:\\Windows", .cap = POOL_BYTES}) + 1u});
    }
    char wow[PATH_MAX_LEN];
    VerbaLinea line = {wow, EMBED_SIZEOF(wow), 0ULL};
    mmgr_line_put(&line, windows);
    mmgr_line_put(&line, "\\SysWOW64");
    mmgr_line_finish(&line);
    VerbaLinea system = {args->folders[0], PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&system, windows);
    mmgr_line_put(&system, ((args->machine == 0x14cu) &&
                            EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = wow))
                               ? "\\SysWOW64"
                               : "\\System32");
    mmgr_line_finish(&system);
    VerbaLinea old = {args->folders[1], PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&old, windows);
    mmgr_line_put(&old, "\\System");
    mmgr_line_finish(&old);
    memor.cpy(&(MemoriaCfg){.dst = args->folders[2],
                            .src = windows,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = windows, .cap = POOL_BYTES}) + 1u});
    return 3u;
}

// the library `name` in one of the folders, its path into `at`: 1, or 0
EMBED_INLINE int cli_in_folders(const BinaryCtx *args)
{
    for (unsigned int each = 0u; each < args->count; each += 1u)
    {
        VerbaLinea line = {args->at, PATH_MAX_LEN, 0ULL};
        mmgr_line_put(&line, args->folders_callback[each]);
        mmgr_line_ch(&line, '/');
        mmgr_line_put(&line, args->name);
        if ((mmgr_line_finish(&line) != 0ULL) &&
            EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = args->at))
        {
            return 1;
        }
    }
    return 0;
}

// the library `name` in one of the `count` folders of the cell, each PATH_MAX_LEN bytes from its place, its path
// into `at`: 1, or 0
EMBED_INLINE int cli_in_cell(const BinaryCtx *args)
{
    for (unsigned int each = 0u; each < args->count; each += 1u)
    {
        char folder[PATH_MAX_LEN];
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->folders_cell,
                                                                     .offset = (embed_word)each * PATH_MAX_LEN,
                                                                     .dst = folder,
                                                                     .bytes = PATH_MAX_LEN});
        VerbaLinea line = {args->at, PATH_MAX_LEN, 0ULL};
        mmgr_line_put(&line, folder);
        mmgr_line_ch(&line, '/');
        mmgr_line_put(&line, args->name);
        if ((mmgr_line_finish(&line) != 0ULL) &&
            EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = args->at))
        {
            return 1;
        }
    }
    return 0;
}

// A Windows program's libraries, read into the report, each looked for. The call reads those found beside it or on a
// PATH for their own in turn
EMBED_INLINE int cli_pe_read(const BinaryCtx *args)
{
    const unsigned char *bytes = args->bytes;
    unsigned long long size = args->size;
    const char *path = args->path;
    // the names one file imports, a cell of the temporary tier for the call, read again for each library found
    char (*const imported)[NAME_MAX_LEN] = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)CLI_BINARY_LIBRARIES * NAME_MAX_LEN, g_programs_owner);
    if (imported == EMBED_NULL)
    {
        return 0;
    }
    char folder[PATH_MAX_LEN];
    char windows[3][PATH_MAX_LEN];
    memor.cpy(&(MemoriaCfg){
        .dst = folder, .src = path, .bytes = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}) + 1u});
    char *cut = folder + cellul.len(&(CatenaFinitaCfg){.src = folder, .cap = POOL_BYTES});
    cut = folder + EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = folder,
                              .at = (unsigned long long)(cut - folder), .set = "/\\");
    const char *const program = path + (cut - folder);
    if (cut > folder)
    {
        cut[-1] = '\0';
    }
    else
    {
        memor.cpy(&(MemoriaCfg){
            .dst = folder, .src = ".", .bytes = cellul.len(&(CatenaFinitaCfg){.src = ".", .cap = POOL_BYTES}) + 1u});
    }
    const ToolchainsFolders system_folders = toolchains_system_folders();
    unsigned int machine = 0u;
    const int imports =
        EMBED_CALL(cli_binary_err_msg.pe_imports, CliBinaryErrMsgCfg, .bytes = bytes, .size = size, .machine = &machine,
                   .names = imported, .count_i32 = 0, .capacity_u32 = CLI_BINARY_LIBRARIES, .err_msg = args->err_msg);
    if (imports < 0)
    {
        g_platform_guard->buf_release(imported, g_programs_owner);
        return 0;
    }
    const unsigned int system = EMBED_CALL(cli_windows_folders, BinaryCtx, .machine = machine, .folders = windows);
    // the queue holds the program's imports, then each found library's in turn; a record the cells cannot hold ends
    // the queue there
    CliBinaryCell queue = {EMBED_NULL, 0ULL};
    unsigned int queued = 0u;
    int room = 1;
    for (int at = 0; room && (at < imports); at += 1)
    {
        room = EMBED_CALL(cli_queued_put, BinaryCtx, .store = &queue, .queued = queued, .name = imported[at],
                          .by = program);
        queued += room ? 1u : 0u;
    }
    unsigned int next = 0u;
    while (next < queued)
    {
        CliQueued one;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = queue.cell,
                                .offset = (embed_word)next * EMBED_SIZEOF(CliQueued),
                                .dst = &one,
                                .bytes = EMBED_SIZEOF(one)});
        char lower[NAME_MAX_LEN];
        EMBED_CALL(cli_lower, BinaryCtx, .name = one.name, .out = lower);
        int known = (cellul.starts(&(CatenaFinitaCfg){.src = lower, .other = "api-ms-", .cap = POOL_BYTES})) ||
                    (cellul.starts(&(CatenaFinitaCfg){.src = lower, .other = "ext-ms-", .cap = POOL_BYTES}));
        // the report knows a library, case aside
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = one.name, .cap = NAME_MAX_LEN});
        for (unsigned int at = 0u; !known && (at < args->report->libraries); at += 1u)
        {
            known = EMBED_CALL(text_size_one.same_folded, TextSizeOneCfg, .one = one.name, .size = length,
                               .other_pointer = args->report->library[at].name);
        }
        if (known || (args->report->libraries >= CLI_BINARY_LIBRARIES))
        {
            next += 1u;
            continue;
        }
        CliLibrary *const library = &args->report->library[args->report->libraries];
        args->report->libraries += 1u;
        memor.cpy(&(MemoriaCfg){.dst = library->name, .src = one.name, .bytes = length + 1ULL});
        memor.cpy(&(MemoriaCfg){.dst = library->by,
                                .src = one.by,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = one.by, .cap = NAME_MAX_LEN}) + 1u});
        char adjacent[1][PATH_MAX_LEN];
        memor.cpy(&(MemoriaCfg){.dst = adjacent[0],
                                .src = folder,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = folder, .cap = POOL_BYTES}) + 1u});
        library->has_at = 1;
        if (EMBED_CALL(cli_in_folders, BinaryCtx, .folders_callback = (const char (*)[PATH_MAX_LEN])adjacent,
                       .count = 1u, .name = one.name, .at = library->at))
        {
            library->found = CLI_FOUND_ADJACENT;
        }
        else if (EMBED_CALL(cli_in_folders, BinaryCtx, .folders_callback = (const char (*)[PATH_MAX_LEN])windows,
                            .count = system, .name = one.name, .at = library->at))
        {
            if (EMBED_CALL(on_list, BinaryCtx, .lower = lower, .names = s_debug_runtime, .count = 7u))
            {
                library->found = CLI_FOUND_DEBUG_RUNTIME;
            }
            else if (EMBED_CALL(on_list, BinaryCtx, .lower = lower, .names = s_redistributable, .count = 9u))
            {
                library->found = CLI_FOUND_REDISTRIBUTABLE;
            }
            else
            {
                library->found = CLI_FOUND_SYSTEM;
            }
        }
        else if (EMBED_CALL(cli_in_cell, BinaryCtx, .folders_cell = system_folders.cell, .count = system_folders.count,
                            .name = one.name, .at = library->at))
        {
            library->found = CLI_FOUND_SYSTEM_PATH;
        }
        else if (EMBED_CALL(cli_in_cell, BinaryCtx, .folders_cell = args->orior_path, .count = args->orior_count,
                            .name = one.name, .at = library->at))
        {
            library->found = CLI_FOUND_ORIOR_PATH;
        }
        else
        {
            library->found = EMBED_CALL(on_list, BinaryCtx, .lower = lower, .names = s_debug_runtime, .count = 7u)
                                 ? CLI_FOUND_DEBUG_RUNTIME
                                 : CLI_FOUND_MISSING;
            library->has_at = 0;
        }
        const int looked =
            library->has_at && ((library->found == CLI_FOUND_ADJACENT) || (library->found == CLI_FOUND_SYSTEM_PATH) ||
                                (library->found == CLI_FOUND_ORIOR_PATH));
        unsigned long long more_size = 0ULL;
        const unsigned char *const more =
            looked ? EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = library->at,
                                .size_pointer = &more_size, .owner = g_programs_owner)
                   : EMBED_NULL;
        if (more != EMBED_NULL)
        {
            char err_buf[PATH_MAX_LEN];
            VerbaLinea ignored = {err_buf, EMBED_SIZEOF(err_buf), 0ULL};
            unsigned int more_machine = 0u;
            const int found = EMBED_CALL(cli_binary_err_msg.pe_imports, CliBinaryErrMsgCfg, .bytes = more,
                                         .size = more_size, .machine = &more_machine, .names = imported, .count_i32 = 0,
                                         .capacity_u32 = CLI_BINARY_LIBRARIES, .err_msg = &ignored);
            for (int at = 0; room && (at < found); at += 1)
            {
                room = EMBED_CALL(cli_queued_put, BinaryCtx, .store = &queue, .queued = queued, .name = imported[at],
                                  .by = library->name);
                queued += room ? 1u : 0u;
            }
            g_platform_guard->buf_release((void *)(embed_word)more, g_programs_owner);
        }
        next += 1u;
    }
    if (queue.cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(queue.cell, g_programs_owner);
    }
    g_platform_guard->buf_release(imported, g_programs_owner);
    return 1;
}

int cli_binary_read(const CliBinaryPathOriorPathCfg *args)
{
    const char *path = args->path;
    const CarcerMovableEntry *const orior_path = args->orior_path;
    CliBinaryReport *report = args->report;
    VerbaLinea *err_msg = args->err_msg;
    report->libraries = 0u;
    report->build_paths = 0u;
    report->has_glibc = 0;
    report->glibc[0] = '\0';
    // the reader names the program, and the readers below take its folder in the room of a path
    if (cellul.len(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN}) == PATH_MAX_LEN)
    {
        command_line_message_put(&(MessageCfg){.id = "binary.path-too-long",
                                               .out = err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){path},
                                               .count = 1u});
        return 0;
    }
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                  .size_pointer = &size, .owner = g_programs_owner);
    if (bytes == EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "pages.cannot-read",
                                               .out = err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){path},
                                               .count = 1u});
        return 0;
    }
    int read = 0;
    if ((size >= 2u) && (bytes[0] == 'M') && (bytes[1] == 'Z'))
    {
        read = EMBED_CALL(cli_pe_read, BinaryCtx, .bytes = bytes, .size = size, .path = path, .orior_path = orior_path,
                          .orior_count = args->count, .report = report, .err_msg = err_msg);
    }
    else if ((size >= 4u) && (memor.cmp(&(MemoriaCfg){.src = bytes,
                                                      .other = "\x7f"
                                                               "ELF",
                                                      .bytes = 4u}) == 0))
    {
        read = EMBED_CALL(cli_binary_path_report.elf_read, CliBinaryPathReportCfg, .bytes = bytes, .size = size,
                          .path = path, .report = report, .err_msg = err_msg);
    }
    else if ((size >= 4u) && ((memor.cmp(&(MemoriaCfg){.src = bytes, .other = "\xcf\xfa\xed\xfe", .bytes = 4u}) == 0) ||
                              (memor.cmp(&(MemoriaCfg){.src = bytes, .other = "\xca\xfe\xba\xbe", .bytes = 4u}) == 0)))
    {
        mmgr_line_put(err_msg, command_line_message("binary.impero-reads-libraries-windows"));
    }
    else
    {
        command_line_message_put(&(MessageCfg){.id = "binary.not-executable-impero-supports",
                                               .out = err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){path},
                                               .count = 1u});
    }
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_programs_owner);
    return read;
}
