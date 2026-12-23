// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_query.c: the query's calls on Windows. They remove, copy, rename and write files and folders. They read a
// file's time, make a path full, and use the terminal. They also give the host compiler and the engine's objects of a
// link
#include "../../callback_cfg/callback_cfg.h"
#include "../../pool/pool.h"
#include "../../system_calls/query_calls.h"
#include "../../text/text.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>

#include "platform_windows.h"

// the hundreds of nanoseconds from 1601 to 1970, which the system's file times count from
#define QUERY_EPOCH_TICKS 116444736000000000ULL

#define QUERY_TICKS_A_SECOND 10000000ULL

typedef struct
{
#if (defined(_WIN32))
    FILETIME time;
#endif
} WindowsCtx;

// One listing of a folder in a removal. It holds the folder and whether each entry that is no folder went. It also
// holds the path of the first folder in it, which the removal goes into next
typedef struct
{
    const char *folder;
    int whole;
    int has_folder;
    char *child;
} QueryRemoval;

// whether `attributes` name a folder that the removal goes into: a folder that is no link. To the system, a junction or
// a link to a folder is a folder too. The removal never follows one out of the tree
EMBED_INLINE int query_walked(DWORD attributes)
{
    return ((attributes & FILE_ATTRIBUTE_DIRECTORY) != 0u) && ((attributes & FILE_ATTRIBUTE_REPARSE_POINT) == 0u);
}

// The file or the link at `wide`, of `attributes`, removed: 1 where it went. A link to a folder goes as a folder, which
// removes the link alone. A file the system has as read-only goes as any other, as git has its objects
static int query_unlinked(const wchar_t *wide, DWORD attributes)
{
    if ((attributes & FILE_ATTRIBUTE_DIRECTORY) != 0u)
    {
        return RemoveDirectoryW(wide) != 0;
    }
    if ((attributes & FILE_ATTRIBUTE_READONLY) != 0u)
    {
        (void)SetFileAttributesW(wide, attributes & ~(DWORD)FILE_ATTRIBUTE_READONLY);
    }
    return DeleteFileW(wide) != 0;
}

// An entry of the folder: a file or a link goes, and the walk keeps the first folder to go into. Once it keeps a
// folder, the listing passes over the others that it reads as folders, and a later listing reaches them
static void query_entry_remove(const EachNameIsFolderCfg *args)
{
    QueryRemoval *const removal = (QueryRemoval *)args->context;
    if (args->is_folder && removal->has_folder)
    {
        return;
    }
    char path[QUERY_PATH_MAX_LEN];
    VerbaLinea line = {path, sizeof(path), 0ULL};
    mmgr_line_put(&line, removal->folder);
    mmgr_line_ch(&line, '\\');
    mmgr_line_put(&line, args->name);
    wchar_t wide[PLATFORM_WIDE_PATH];
    if ((mmgr_line_finish(&line) == 0ULL) || !platform_wide(path, wide, PLATFORM_WIDE_PATH))
    {
        removal->whole = 0;
        return;
    }
    const DWORD attributes = GetFileAttributesW(wide);
    // an entry gone since the listing read it needs no removal
    if (attributes == INVALID_FILE_ATTRIBUTES)
    {
        return;
    }
    if (query_walked(attributes))
    {
        memor.cpy(&(MemoriaCfg){.dst = removal->child, .src = path, .bytes = line.at + 1u});
        removal->has_folder = 1;
        return;
    }
    removal->whole = query_unlinked(wide, attributes) && removal->whole;
}

// The removal walks the tree with one path, and thus it holds the same stack at any depth. A call for each level took
// some 23 KiB, which overran the 1 MiB of a Windows thread at some 45 levels. The removal goes into a folder's first
// folder until it reaches one with no folder in it. It removes that one and goes back up to its parent, which it lists
// again. It ends at the first entry that does not go, as the folder that holds it cannot go. The calls take the path as
// UTF-16 (platform_windows.h)
int query_remove(const QueryPathSecondsCtx *args)
{
    wchar_t wide[PLATFORM_WIDE_PATH];
    if (!platform_wide(args->path, wide, PLATFORM_WIDE_PATH))
    {
        return 0;
    }
    const DWORD attributes = GetFileAttributesW(wide);
    if (attributes == INVALID_FILE_ATTRIBUTES)
    {
        return 1;
    }
    if (!query_walked(attributes))
    {
        return query_unlinked(wide, attributes);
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
        if (!platform_wide(at, wide, PLATFORM_WIDE_PATH) || (RemoveDirectoryW(wide) == 0))
        {
            return 0;
        }
        if (length == top)
        {
            return 1;
        }
        // the parent: the path before the separator that the walk put before the folder's name
        while (at[length - 1u] != '\\')
        {
            length -= 1u;
        }
        length -= 1u;
        at[length] = '\0';
    }
}

int query_file_copy(const QueryFromCtx *args)
{
    wchar_t from[PLATFORM_WIDE_PATH];
    wchar_t to[PLATFORM_WIDE_PATH];
    return platform_wide(args->from, from, PLATFORM_WIDE_PATH) && platform_wide(args->to, to, PLATFORM_WIDE_PATH) &&
           (CopyFileW(from, to, FALSE) != 0);
}

int query_file_rename(const QueryFromCtx *args)
{
    wchar_t from[PLATFORM_WIDE_PATH];
    wchar_t to[PLATFORM_WIDE_PATH];
    return platform_wide(args->from, from, PLATFORM_WIDE_PATH) && platform_wide(args->to, to, PLATFORM_WIDE_PATH) &&
           (MoveFileExW(from, to, MOVEFILE_REPLACE_EXISTING) != 0);
}

int query_file_write(const QueryPathBytesSizeCtx *args)
{
    wchar_t wide[PLATFORM_WIDE_PATH];
    const HANDLE file = platform_wide(args->path, wide, PLATFORM_WIDE_PATH)
                            ? CreateFileW(wide, GENERIC_WRITE, 0u, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL)
                            : INVALID_HANDLE_VALUE;
    if (file == INVALID_HANDLE_VALUE)
    {
        return 0;
    }
    unsigned long long put = 0ULL;
    int whole = 1;
    while (whole && (put < args->size))
    {
        // a piece is at max a gibibyte, which a DWORD counts
        const DWORD piece = (DWORD)(((args->size - put) < (1ULL << 30u)) ? (args->size - put) : (1ULL << 30u));
        DWORD wrote = 0u;
        whole = WriteFile(file, (const unsigned char *)args->bytes + put, piece, &wrote, NULL) && (wrote == piece);
        put += wrote;
    }
    return CloseHandle(file) && whole;
}

int query_is_file(const QueryPathSecondsCtx *args)
{
    wchar_t wide[PLATFORM_WIDE_PATH];
    if (!platform_wide(args->path, wide, PLATFORM_WIDE_PATH))
    {
        return 0;
    }
    const DWORD attributes = GetFileAttributesW(wide);
    return (attributes != INVALID_FILE_ATTRIBUTES) && ((attributes & FILE_ATTRIBUTE_DIRECTORY) == 0u);
}

// a file time as seconds since 1970, 0 for one before it
EMBED_INLINE unsigned long long query_seconds_get(const WindowsCtx *args)
{
    const unsigned long long ticks = ((unsigned long long)args->time.dwHighDateTime << 32u) | args->time.dwLowDateTime;
    return (ticks > QUERY_EPOCH_TICKS) ? ((ticks - QUERY_EPOCH_TICKS) / QUERY_TICKS_A_SECOND) : 0ULL;
}

int query_modify(const QueryPathSecondsCtx *args)
{
    unsigned long long *seconds = args->seconds;
    WIN32_FILE_ATTRIBUTE_DATA data;
    wchar_t wide[PLATFORM_WIDE_PATH];
    if (!platform_wide(args->path, wide, PLATFORM_WIDE_PATH) ||
        !GetFileAttributesExW(wide, GetFileExInfoStandard, &data))
    {
        return 0;
    }
    *seconds = EMBED_CALL(query_seconds_get, WindowsCtx, .time = data.ftLastWriteTime);
    return 1;
}

int query_modified_set(const QueryPathSecondsTypeCtx *args)
{
    wchar_t wide[PLATFORM_WIDE_PATH];
    const HANDLE file = platform_wide(args->path, wide, PLATFORM_WIDE_PATH)
                            ? CreateFileW(wide, FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                                          OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL)
                            : INVALID_HANDLE_VALUE;
    if (file == INVALID_HANDLE_VALUE)
    {
        return 0;
    }
    const unsigned long long ticks = (args->seconds_value * QUERY_TICKS_A_SECOND) + QUERY_EPOCH_TICKS;
    FILETIME time;
    // a FILETIME is the ticks' two halves
    time.dwLowDateTime = (DWORD)(ticks & 0xffffffffULL);
    time.dwHighDateTime = (DWORD)(ticks >> 32u);
    const int set = SetFileTime(file, NULL, NULL, &time) != 0;
    CloseHandle(file);
    return set;
}

// The path made full as UTF-16, and written back as UTF-8 without the `\\?\` that a long path can carry. A path that
// does not fit leaves the caller's room as it was (platform_narrow)
int query_path_full(const QueryCapacityPathCtx *args)
{
    wchar_t wide[PLATFORM_WIDE_PATH];
    wchar_t full[PLATFORM_WIDE_PATH];
    if (!platform_wide(args->path, wide, PLATFORM_WIDE_PATH))
    {
        return 0;
    }
    const DWORD length = GetFullPathNameW(wide, PLATFORM_WIDE_PATH, full, NULL);
    if ((length == 0u) || (length >= PLATFORM_WIDE_PATH))
    {
        return 0;
    }
    const int prefixed =
        (length >= 4u) && (full[0] == L'\\') && (full[1] == L'\\') && (full[2] == L'?') && (full[3] == L'\\');
    // Explicit cast takes the caller's room, far below 2^32, as the count of the conversion
    const unsigned int room = (args->capacity < 0xFFFFFFFFULL) ? (unsigned int)args->capacity : 0xFFFFFFFFu;
    return platform_narrow(full + (prefixed ? 4 : 0), args->full, room);
}

int query_terminal_is(void)
{
    return !query_terminal_sinks() && GetFileType(GetStdHandle(STD_INPUT_HANDLE)) == FILE_TYPE_CHAR;
}

unsigned long long query_terminal_line_read(const QueryCapacityLineCtx *args)
{
    // a thread whose writes go into a sink reads no input, as a run that has no terminal
    if (query_terminal_sinks())
    {
        args->line[0] = '\0';
        return QRY_MEMBER_UNREAD;
    }
    const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    size_t length = 0u;
    unsigned long long whole = 0ULL;
    int read_any = 0;
    for (;;)
    {
        char character = '\0';
        DWORD got = 0u;
        if (!ReadFile(input, &character, 1u, &got, NULL) || (got == 0u))
        {
            if (!read_any)
            {
                return QRY_MEMBER_UNREAD;
            }
            break;
        }
        read_any = 1;
        if (character == '\n')
        {
            break;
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
    const HANDLE output = GetStdHandle(args->errors ? STD_ERROR_HANDLE : STD_OUTPUT_HANDLE);
    unsigned long long put = 0ULL;
    while (put < args->length)
    {
        // a piece is at max a gibibyte, which a DWORD counts
        const DWORD piece = (DWORD)(((args->length - put) < (1ULL << 30u)) ? (args->length - put) : (1ULL << 30u));
        DWORD wrote = 0u;
        if (!WriteFile(output, args->text + put, piece, &wrote, NULL) || (wrote == 0u))
        {
            return;
        }
        put += wrote;
    }
}

// the words every program's link ends with: the library the address wait is in
const char *const g_query_mmgr_link[] = {"-lsynchronization", NULL};

// the link words of a static program with threads. The list is empty, because the system gives the threads and has no
// POSIX threads library
const char *const g_query_threads_link[] = {NULL};

void query_nvcc_host(const QueryNvccCtx *args)
{
    char cl[QUERY_PATH_MAX_LEN];
    char ignored_text[QUERY_LINE_MAX_LEN];
    VerbaLinea ignored = {ignored_text, sizeof(ignored_text), 0ULL};
    if (!EMBED_CALL(args->programs->program, QueryEachRolePathCapacityErrMsgCfg, .context = args->programs->context,
                    .role = QUERY_ROLE_CL, .path = cl, .capacity = sizeof(cl), .err_msg = &ignored))
    {
        return;
    }
    // the folder cl is in, nvcc's host compiler. The byte found is in `cl`, which this call owns and writes
    char *const slash =
        (char *)EMBED_CALL(text_byte.last, TextByteCfg, .text = cl,
                           .length_value = cellul.len(&(CatenaFinitaCfg){.src = cl, .cap = POOL_BYTES}), .byte = '\\');
    if (slash == NULL)
    {
        return;
    }
    *slash = '\0';
    EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = args->words,
               .word_text = "-ccbin");
    EMBED_CALL(query_loops_words_words_text.words_text, QueryLoopsWordsWordsTextCfg, .words_words_pointer = args->words,
               .text = cl);
    if (args->msvc)
    {
        EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = args->words,
                   .word_text = "-Xcompiler");
        EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = args->words,
                   .word_text = "/std:c11 /O2 /Zc:preprocessor /D_CRT_SECURE_NO_WARNINGS");
    }
}

// the engine's objects, listed one a line in cell_tracking_engine.objects
unsigned int query_engine_objects(const QueryNvccCtx *args)
{
    unsigned int objects = 0u;
    char list_entries[QUERY_PATH_MAX_LEN];
    VerbaLinea listing_line = {list_entries, sizeof(list_entries), 0ULL};
    mmgr_line_put(&listing_line, args->engine);
    mmgr_line_put(&listing_line, "/cell_tracking_engine.objects");
    mmgr_line_finish(&listing_line);
    unsigned long long listed_size = 0ULL;
    const unsigned char *const list = platform_file_mapped(list_entries, &listed_size);
    // The words of the caller name the lines of the text until its next build: the persistent tier
    char *const text =
        (list != NULL) ? g_platform_guard->persistent_buf_alloc(listed_size + 1ULL, g_query_owner) : NULL;
    *args->text = text;
    if (text != NULL)
    {
        // a size_t counts a file that the system maps whole
        memor.cpy(&(MemoriaCfg){.dst = text, .src = list, .bytes = (size_t)listed_size});
        text[listed_size] = '\0';
        char *line = text;
        while ((*line != '\0') && (objects < QUERY_WORDS_MAX))
        {
            char *const end_of = line + EMBED_CALL(text_set_table.upto, TextSetCfg, .text = line, .set = "\r\n");
            const char saved_char = *end_of;
            *end_of = '\0';
            if (*line != '\0')
            {
                args->objects[objects] = line;
                objects += 1u;
            }
            line = end_of + ((saved_char != '\0') ? 1 : 0);
            line += EMBED_CALL(text_set_table.over, TextSetCfg, .text = line, .set = "\r\n");
        }
    }
    if (list != NULL)
    {
        platform_file_unmapped(list, listed_size);
    }
    return objects;
}

// the engine's objects linked in
void query_engine_link(const QueryNvccCtx *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = args->words,
                   .word_text = args->objects[at]);
    }
}

#endif
