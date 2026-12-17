// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_query.c: the query's calls on POSIX. They remove, copy, rename and write files and folders. They read a file's
// time, make a path full, and use the terminal. They also give the engine's library of a link
#include "../../../ui/cli/src/command_line/callback_cfg.h"
#include "../../../ui/query/src/query_internal.h"
#include "../../../ui/query/src/query_loops.h"
#include "../../../ui/query/src/tools/tools_internal.h"

#if !defined(_WIN32)
#include "../../../ui/cli/src/text/text.h"
#include "posix_kernel.h"

// One listing of a folder in a removal. It holds the folder and whether each entry that is no folder went. It also
// holds the path of the first folder in it, which the removal goes into next
typedef struct
{
    const char *folder;
    int whole;
    int has_folder;
    char *child;
} QueryRemoval;

// An entry of the folder: a file or a link goes, and the walk keeps the first folder to go into. The call never follows
// a link, and thus a removal never reaches outside the tree. Once it keeps a folder, the listing passes over the others
// that it reads as folders, and a later listing reaches them
static void query_entry_remove(const CliEachNameIsFolderCfg *args)
{
    QueryRemoval *const removal = (QueryRemoval *)args->context;
    if (args->is_folder && removal->has_folder)
    {
        return;
    }
    char path[QUERY_PATH_MAX_LEN];
    VerbaLinea line = {path, sizeof(path), 0ULL};
    mmgr_line_put(&line, removal->folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->name);
    KernelFacts st;
    if (mmgr_line_finish(&line) == 0ULL)
    {
        removal->whole = 0;
        return;
    }
    // An entry gone since the listing read it needs no removal. One that the call cannot look at, in a folder that it
    // reads but cannot search, stays, and its folder then cannot go
    if (kernel_lstat(path, &st) != 0)
    {
        return;
    }
    if (KERNEL_S_ISDIR(st.st_mode))
    {
        memor.cpy(&(MemoriaCfg){.dst = removal->child, .src = path, .bytes = line.at + 1u});
        removal->has_folder = 1;
        return;
    }
    removal->whole = (kernel_unlink(path) == 0) && removal->whole;
}

// The removal walks the tree with one path, and so it holds the same stack at any depth. It goes into a folder's first
// folder until it reaches one with no folder in it. It removes that one and goes back up to its parent, which it lists
// again. It ends at the first entry that does not go, as the folder that holds it cannot go
int query_remove(const QueryPathSecondsCtx *args)
{
    KernelFacts st;
    if (kernel_lstat(args->path, &st) != 0)
    {
        return 1;
    }
    if (!KERNEL_S_ISDIR(st.st_mode))
    {
        return kernel_unlink(args->path) == 0;
    }
    char at[QUERY_PATH_MAX_LEN];
    char child[QUERY_PATH_MAX_LEN];
    const unsigned long long top = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = sizeof(at)});
    if (top == sizeof(at))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = at, .src = args->path, .bytes = top + 1u});
    unsigned long long length = top;
    for (;;)
    {
        QueryRemoval removal = {at, 1, 0, child};
        const int listed = EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = at,
                                      .each = query_entry_remove, .context_bytess = &removal);
        if (!listed || !removal.whole)
        {
            return 0;
        }
        if (removal.has_folder)
        {
            length = cellul.len(&(CatenaFinitaCfg){.src = child, .cap = sizeof(child)});
            memor.cpy(&(MemoriaCfg){.dst = at, .src = child, .bytes = length + 1u});
            continue;
        }
        if (kernel_rmdir(at) != 0)
        {
            return 0;
        }
        if (length == top)
        {
            return 1;
        }
        // the parent: the path before the separator that the walk put before the folder's name
        while (at[length - 1u] != '/')
        {
            length -= 1u;
        }
        length -= 1u;
        at[length] = '\0';
    }
}

int query_file_copy(const QueryFromCtx *args)
{
    const int source = kernel_open(args->from, KERNEL_O_RDONLY, 0u);
    if (source < 0)
    {
        return 0;
    }
    const int target = kernel_open(args->to, KERNEL_O_WRONLY | KERNEL_O_CREAT | KERNEL_O_TRUNC, 0640);
    int whole = target >= 0;
    char piece[65536];
    kernel_ssize got = whole ? kernel_read(source, piece, sizeof(piece)) : 0;
    while (whole && (got > 0))
    {
        // a read that gave bytes gave a positive count, which a write puts whole or fails. They are the bytes of a
        // file, and the call makes no path of them
        whole = kernel_write(target, piece, (size_t)got) == got; // NOSONAR
        got = kernel_read(source, piece, sizeof(piece));
    }
    kernel_close(source);
    if (target >= 0)
    {
        kernel_close(target);
    }
    return whole && (got == 0);
}

int query_file_rename(const QueryFromCtx *args)
{
    // One rename of the kernel, as MoveFileExW with MOVEFILE_REPLACE_EXISTING moves on Windows. It moves a file or a
    // folder, and it replaces a file there in one step. A link of the name moves no folder
    return kernel_rename(args->from, args->to) == 0;
}

int query_file_write(const QueryPathBytesSizeCtx *args)
{
    const int file = kernel_open(args->path, KERNEL_O_WRONLY | KERNEL_O_CREAT | KERNEL_O_TRUNC, 0640);
    if (file < 0)
    {
        return 0;
    }
    unsigned long long put = 0ULL;
    int whole = 1;
    while (whole && (put < args->size))
    {
        const kernel_ssize wrote =
            kernel_write(file, (const unsigned char *)args->bytes + put, (size_t)(args->size - put));
        whole = wrote > 0;
        // a write that put bytes put a positive count
        put += whole ? (unsigned long long)wrote : 0ULL;
    }
    return (kernel_close(file) == 0) && whole;
}

int query_is_file(const QueryPathSecondsCtx *args)
{
    KernelFacts st;
    return (kernel_stat(args->path, &st) == 0) && KERNEL_S_ISREG(st.st_mode);
}

int query_modify(const QueryPathSecondsCtx *args)
{
    unsigned long long *seconds = args->seconds;
    KernelFacts st;
    if (kernel_stat(args->path, &st) != 0)
    {
        return 0;
    }
    // a time a file changed is after 1970 here
    *seconds = (st.st_mtim.tv_sec > 0) ? (unsigned long long)st.st_mtim.tv_sec : 0ULL;
    return 1;
}

int query_modified_set(const QueryPathSecondsTypeCtx *args)
{
    KernelTime times[2];
    times[0].tv_sec = 0;
    times[0].tv_nsec = KERNEL_UTIME_OMIT;
    // a time after 1970 that a kernel_time represents
    times[1].tv_sec = (kernel_time)args->seconds_value;
    times[1].tv_nsec = 0;
    return kernel_utimensat(KERNEL_AT_FDCWD, args->path, times, 0) == 0;
}

int query_path_full(const QueryCapacityPathCtx *args)
{
    char resolved[KERNEL_PATH_BYTES];
    // the kernel's path holds more than a caller's room, and a path past that room gives 0, as on Windows
    if (kernel_realpath(args->path, resolved, sizeof(resolved)) != NULL)
    {
        const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = resolved, .cap = sizeof(resolved)});
        if (length >= args->capacity)
        {
            return 0;
        }
        memor.cpy(&(MemoriaCfg){.dst = args->full, .src = resolved, .bytes = length + 1u});
        return args->full[0] != '\0';
    }
    // the call makes a path that is not there yet full against the folder that this process is in
    if (args->path[0] == '/')
    {
        const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = args->capacity});
        if (length >= args->capacity)
        {
            return 0;
        }
        memor.cpy(&(MemoriaCfg){.dst = args->full, .src = args->path, .bytes = length + 1u});
        return args->full[0] != '\0';
    }
    char here[KERNEL_PATH_BYTES];
    if (kernel_getcwd(here, sizeof(here)) == NULL)
    {
        return 0;
    }
    VerbaLinea line = {args->full, args->capacity, 0ULL};
    mmgr_line_put(&line, here);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->path);
    return mmgr_line_finish(&line) != 0ULL;
}

int query_terminal_is(void)
{
    return !query_terminal_sinks() && kernel_isatty(0);
}

unsigned long long query_terminal_line_read(const QueryCapacityLineCtx *args)
{
    // a thread whose writes go into a sink reads no input, as a run that has no terminal
    if (query_terminal_sinks())
    {
        args->line[0] = '\0';
        return QRY_MEMBER_UNREAD;
    }
    size_t length = 0u;
    unsigned long long whole = 0ULL;
    int read_any = 0;
    int going = 1;
    while (going)
    {
        char character = '\0';
        if (kernel_read(0, &character, 1u) != 1)
        {
            if (!read_any)
            {
                return QRY_MEMBER_UNREAD;
            }
            going = 0;
            continue;
        }
        read_any = 1;
        if (character == '\n')
        {
            going = 0;
            continue;
        }
        if (character != '\r')
        {
            whole += 1ULL;
            if ((length + 1u) < args->capacity)
            {
                args->line[length] = character;
                length += 1u;
            }
        }
    }
    args->line[length] = '\0';
    return whole;
}

void query_terminal_write(const QueryErrorsCtx *args)
{
    if (query_terminal_sunk(args))
    {
        return;
    }
    unsigned long long put = 0ULL;
    while (put < args->length)
    {
        const kernel_ssize wrote = kernel_write(args->errors ? 2 : 1, args->text + put, (size_t)(args->length - put));
        if (wrote <= 0)
        {
            return;
        }
        // a write that put bytes put a positive count
        put += (unsigned long long)wrote;
    }
}

#if defined(__linux__)
// the words every program's link ends with: a static image with no C library, as ui/cli/build.sh links it
const char *const g_query_mmgr_link[] = {"-nostdlib", "-static", NULL};
#else
// the words every program's link ends with: the threads and the loader, which the platform calls
const char *const g_query_mmgr_link[] = {"-lpthread", "-ldl", NULL};
#endif

// the link words of a static program with threads: the image is static, and the POSIX threads library links in
const char *const g_query_threads_link[] = {"-static", "-lpthread", NULL};

void query_nvcc_host(const QueryNvccCtx *args)
{
    // nvcc takes the system's own host compiler
    (void)args;
}

unsigned int query_engine_objects(const QueryNvccCtx *args)
{
    // the engine is a library, and its link names no object of its own
    *args->text = NULL;
    return 0u;
}

// the engine's library linked in, which the program finds at run time in the engine's folder
void query_engine_link(const QueryNvccCtx *args)
{
    char library[QUERY_PATH_MAX_LEN + 2u];
    VerbaLinea library_line = {library, sizeof(library), 0ULL};
    mmgr_line_put(&library_line, "-L");
    mmgr_line_put(&library_line, args->engine);
    mmgr_line_finish(&library_line);
    static const char *const s_after[5] = {"-lcell_tracking_engine", "-Xlinker", "-rpath", "-Xlinker", NULL};
    EMBED_CALL(query_loops_words_words_text.words_text, QueryLoopsWordsWordsTextCfg, .words_words_pointer = args->words,
               .text = library);
    for (unsigned int at = 0u; s_after[at] != NULL; at += 1u)
    {
        EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = args->words,
                   .word_text = s_after[at]);
    }
    EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = args->words,
               .word_text = args->engine);
}

#endif
