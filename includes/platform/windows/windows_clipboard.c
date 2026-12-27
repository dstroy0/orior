// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_clipboard.c: the clipboard of the system on Windows. Its text, read and put as the system's own Unicode
// text. Also files on it as the file manager puts them: a list of their whole paths. A cut marks itself in its
// Preferred DropEffect, as the file manager's own cut does. Then a paste of files that the file manager cut moves them.
//
// What goes on the clipboard goes in memory that the clipboard takes and owns from then on, because the clipboard takes
// nothing else. While the clipboard is open, the system keeps another program out, but not another thread of this one.
// Thus one thread at a time opens it here, from its open to its close
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/pool/pool.h"
#include "../../base/system_calls/system_calls.h"

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>

#include <shellapi.h>
#include <shlobj.h>

// how many times the call asks for the clipboard while another program holds it, and the milliseconds between asks
#define CLIPBOARD_TRIES 10u
#define CLIPBOARD_APART 5u
// the largest size the system's text calls count, an int
#define CLIPBOARD_INT_MAX 0x7FFFFFFFULL

// the drop effects a file manager reads: a copy, a move, and a link to the file
#define CLIPBOARD_COPY 1u
#define CLIPBOARD_MOVE 2u
#define CLIPBOARD_LINK 4u

// the units of the clipboard's text made UTF-8 at once
#define CLIPBOARD_PIECE 4096u

// the lock a thread takes as it opens the clipboard and gives back as it closes it

// the clipboard opened for this thread, with the lock taken first. The call asks again while another program holds
// it. The return is 1, or 0 with the lock given back where the clipboard stays locked
static int clipboard_open(void)
{
    for (unsigned int requested = 0u; requested < CLIPBOARD_TRIES; requested += 1u)
    {
        if (OpenClipboard(EMBED_NULL))
        {
            return 1;
        }
        platform_paused(CLIPBOARD_APART);
    }
    return 0;
}

// the clipboard this thread opened closed, and the lock given back
static void clipboard_close(void)
{
    CloseClipboard();
}

// the format a file manager says a cut or a copy in
static UINT clipboard_effect_format(void)
{
    return RegisterClipboardFormatW(L"Preferred DropEffect");
}

int command_line_clipboard_text_read(const Ctx *args)
{
    if (!clipboard_open())
    {
        return 0;
    }
    const HANDLE clipboard_data = GetClipboardData(CF_UNICODETEXT);
    const wchar_t *const pixel_width =
        (clipboard_data != EMBED_NULL) ? (const wchar_t *)GlobalLock(clipboard_data) : EMBED_NULL;
    if (pixel_width != EMBED_NULL)
    {
        const SIZE_T units_max = GlobalSize(clipboard_data) / EMBED_SIZEOF(wchar_t);
        SIZE_T units = 0u;
        while ((units < units_max) && (pixel_width[units] != L'\0'))
        {
            units += 1u;
        }
        char piece[CLIPBOARD_PIECE * 3u];
        for (SIZE_T at = 0u; at < units;)
        {
            SIZE_T count = ((units - at) < CLIPBOARD_PIECE) ? (units - at) : CLIPBOARD_PIECE;
            // the call does not cut a character of two units between pieces
            const wchar_t last = pixel_width[at + count - 1u];
            count -= ((at + count < units) && (last >= 0xd800u) && (last <= 0xdbffu)) ? 1u : 0u;
            // a piece is at max CLIPBOARD_PIECE units, which an int counts
            const int bytes = WideCharToMultiByte(CP_UTF8, 0u, pixel_width + at, (int)count, piece,
                                                  (int)EMBED_SIZEOF(piece), EMBED_NULL, EMBED_NULL);
            mmgr_line_put_n(args->text_verba_linea_pointer, piece, (bytes > 0) ? (unsigned long long)bytes : 0ULL);
            at += count;
        }
        GlobalUnlock(clipboard_data);
    }
    clipboard_close();
    return 1;
}

typedef struct
{
#if (defined(_WIN32))
    UINT format;
    HGLOBAL memory;
    UINT more_format;
    HGLOBAL more;
#endif
} WindowsClipboardCtx;
// `memory` put on the clipboard as `format`, and `more` as `more_format` where it is not EMBED_NULL, after the call
// empties the clipboard. The return is 1, or 0 with each memory that the clipboard did not take given back
EMBED_INLINE int clipboard_append(const WindowsClipboardCtx *args)
{
    if (!clipboard_open())
    {
        GlobalFree(args->memory);
        GlobalFree(args->more);
        return 0;
    }
    EmptyClipboard();
    const int reserved = SetClipboardData(args->format, args->memory) != EMBED_NULL;
    const int more_allocated =
        reserved && ((args->more == EMBED_NULL) || (SetClipboardData(args->more_format, args->more) != EMBED_NULL));
    clipboard_close();
    if (!reserved)
    {
        GlobalFree(args->memory);
    }
    if (!more_allocated)
    {
        GlobalFree(args->more);
    }
    return reserved && more_allocated;
}

int command_line_clipboard_text_write(const SizeTextCtx *args)
{
    if (args->size > CLIPBOARD_INT_MAX)
    {
        return 0;
    }
    // the size is at max what an int counts, as checked above
    const int units =
        (args->size > 0ULL) ? MultiByteToWideChar(CP_UTF8, 0u, args->text, (int)args->size, EMBED_NULL, 0) : 0;
    const HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, ((SIZE_T)units + 1u) * EMBED_SIZEOF(wchar_t));
    wchar_t *const pixel_width = (memory != EMBED_NULL) ? (wchar_t *)GlobalLock(memory) : EMBED_NULL;
    if (pixel_width == EMBED_NULL)
    {
        GlobalFree(memory);
        return 0;
    }
    if (units > 0)
    {
        // the size is at max what an int counts, as checked above
        (void)MultiByteToWideChar(CP_UTF8, 0u, args->text, (int)args->size, pixel_width, units);
    }
    pixel_width[units] = L'\0';
    GlobalUnlock(memory);
    return EMBED_CALL(clipboard_append, WindowsClipboardCtx, .format = CF_UNICODETEXT, .memory = memory,
                      .more_format = 0u, .more = EMBED_NULL);
}

// A line end on the system's clipboard: a carriage return and a newline
#define CLIPBOARD_BREAK_UNITS 2u

// The memory that units_take takes and units_put hands to the system, EMBED_NULL where none is out. It holds its units
// locked, how many it holds, and how many the writer wrote. The data that units_open locks, EMBED_NULL where nothing
// has a lock. One thread at a time uses each
static HGLOBAL s_units_memory;
static wchar_t *s_units;
static unsigned long long s_units_capacity;
static unsigned long long s_units_at;
static HANDLE s_units_held;

int clipboard_units_take(const ClipboardUnitsCtx *args)
{
    if (s_units_memory != EMBED_NULL)
    {
        GlobalUnlock(s_units_memory);
        GlobalFree(s_units_memory);
    }
    s_units_capacity = args->count + (args->breaks * CLIPBOARD_BREAK_UNITS);
    s_units_at = 0ULL;
    s_units_memory = GlobalAlloc(GMEM_MOVEABLE, ((SIZE_T)s_units_capacity + 1u) * EMBED_SIZEOF(wchar_t));
    s_units = (s_units_memory != EMBED_NULL) ? (wchar_t *)GlobalLock(s_units_memory) : EMBED_NULL;
    if (s_units == EMBED_NULL)
    {
        GlobalFree(s_units_memory);
        s_units_memory = EMBED_NULL;
        return 0;
    }
    return 1;
}

int clipboard_units_append(const CarcerMovableCfg *args)
{
    const unsigned long long count = args->bytes / EMBED_SIZEOF(*s_units);
    if ((s_units == EMBED_NULL) || (count > (s_units_capacity - s_units_at)))
    {
        return 0;
    }
    const int read = g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->cell,
                                                                            .offset = args->offset,
                                                                            .dst = s_units + s_units_at,
                                                                            .bytes = count * EMBED_SIZEOF(*s_units)});
    s_units_at += read ? count : 0ULL;
    return read;
}

int clipboard_units_append_text(const SizeTextCtx *args)
{
    const unsigned long long room = s_units_capacity - s_units_at;
    if ((s_units == EMBED_NULL) || (args->size > CLIPBOARD_INT_MAX) || (room > CLIPBOARD_INT_MAX))
    {
        return 0;
    }
    if (args->size == 0ULL)
    {
        return 1;
    }
    // the size and the room are at max what an int counts, as checked above
    const int units = MultiByteToWideChar(CP_UTF8, 0u, args->text, (int)args->size, s_units + s_units_at, (int)room);
    s_units_at += (units > 0) ? (unsigned long long)units : 0ULL;
    return units > 0;
}

int clipboard_units_break(const ClipboardUnitsCtx *args)
{
    (void)args;
    if ((s_units == EMBED_NULL) || ((s_units_capacity - s_units_at) < CLIPBOARD_BREAK_UNITS))
    {
        return 0;
    }
    s_units[s_units_at] = L'\r';
    s_units[s_units_at + 1ULL] = L'\n';
    s_units_at += CLIPBOARD_BREAK_UNITS;
    return 1;
}

int clipboard_units_put(const ClipboardUnitsCtx *args)
{
    (void)args;
    const HGLOBAL memory = s_units_memory;
    if (s_units == EMBED_NULL)
    {
        return 0;
    }
    s_units[s_units_at] = L'\0';
    GlobalUnlock(memory);
    s_units_memory = EMBED_NULL;
    s_units = EMBED_NULL;
    return EMBED_CALL(clipboard_append, WindowsClipboardCtx, .format = CF_UNICODETEXT, .memory = memory,
                      .more_format = 0u, .more = EMBED_NULL);
}

const unsigned short *clipboard_units_open(const ClipboardUnitsCtx *args)
{
    *args->count_out = 0ULL;
    if (!clipboard_open())
    {
        return EMBED_NULL;
    }
    s_units_held = GetClipboardData(CF_UNICODETEXT);
    const wchar_t *const units = (s_units_held != EMBED_NULL) ? (const wchar_t *)GlobalLock(s_units_held) : EMBED_NULL;
    if (units == EMBED_NULL)
    {
        s_units_held = EMBED_NULL;
        clipboard_close();
        return EMBED_NULL;
    }
    const SIZE_T units_max = GlobalSize(s_units_held) / EMBED_SIZEOF(wchar_t);
    SIZE_T count = 0u;
    while ((count < units_max) && (units[count] != L'\0'))
    {
        count += 1u;
    }
    *args->count_out = (unsigned long long)count;
    // the system's text units are UTF-16 units, as the editor's are
    return (const unsigned short *)units;
}

void clipboard_units_close(const ClipboardUnitsCtx *args)
{
    (void)args;
    if (s_units_held != EMBED_NULL)
    {
        GlobalUnlock(s_units_held);
        s_units_held = EMBED_NULL;
        clipboard_close();
    }
}

int command_line_clipboard_files_append(const CountCtx *args)
{
    // the list's head, then each path in UTF-16 with a 0 after it, and one 0 more at the end
    SIZE_T units = 1u;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const int path_units = MultiByteToWideChar(CP_UTF8, 0u, args->paths[at], -1, EMBED_NULL, 0);
        if (path_units <= 0)
        {
            return 0;
        }
        // a count the system gave is positive here
        units += (SIZE_T)path_units;
    }
    const HGLOBAL memory =
        GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, EMBED_SIZEOF(DROPFILES) + (units * EMBED_SIZEOF(wchar_t)));
    DROPFILES *const files = (memory != EMBED_NULL) ? (DROPFILES *)GlobalLock(memory) : EMBED_NULL;
    const HGLOBAL effect = GlobalAlloc(GMEM_MOVEABLE, EMBED_SIZEOF(DWORD));
    DWORD *const effect_value = (effect != EMBED_NULL) ? (DWORD *)GlobalLock(effect) : EMBED_NULL;
    if ((files == EMBED_NULL) || (effect_value == EMBED_NULL))
    {
        GlobalFree(memory);
        GlobalFree(effect);
        return 0;
    }
    files->pFiles = EMBED_SIZEOF(DROPFILES);
    files->fWide = TRUE;
    wchar_t *at = (wchar_t *)(void *)((unsigned char *)files + EMBED_SIZEOF(DROPFILES));
    SIZE_T left = units;
    for (unsigned int path = 0u; path < args->count; path += 1u)
    {
        // the units that remain are at max the units counted above, which an int counts
        const int written = MultiByteToWideChar(CP_UTF8, 0u, args->paths[path], -1, at, (int)left);
        // a count the system gave is positive here
        at += (written > 0) ? (SIZE_T)written : 0u;
        left -= (written > 0) ? (SIZE_T)written : 0u;
    }
    *at = L'\0';
    GlobalUnlock(memory);
    *effect_value = args->cut ? CLIPBOARD_MOVE : (CLIPBOARD_COPY | CLIPBOARD_LINK);
    GlobalUnlock(effect);
    return EMBED_CALL(clipboard_append, WindowsClipboardCtx, .format = CF_HDROP, .memory = memory,
                      .more_format = clipboard_effect_format(), .more = effect);
}

unsigned int command_line_clipboard_files_read(const EachCtx *args)
{
    int *cut = args->cut_pointer;
    *cut = -1;
    if (!clipboard_open())
    {
        return 0u;
    }
    const HDROP clipboard_data = (HDROP)GetClipboardData(CF_HDROP);
    unsigned int count = 0u;
    const UINT files =
        (clipboard_data != EMBED_NULL) ? DragQueryFileW(clipboard_data, 0xffffffffu, EMBED_NULL, 0u) : 0u;
    for (UINT at = 0u; at < files; at += 1u)
    {
        wchar_t pixel_width[PATH_MAX_LEN];
        char path[PATH_MAX_LEN];
        const int converted = (DragQueryFileW(clipboard_data, at, pixel_width, PATH_MAX_LEN) != 0u) &&
                              (WideCharToMultiByte(CP_UTF8, 0u, pixel_width, -1, path, (int)EMBED_SIZEOF(path),
                                                   EMBED_NULL, EMBED_NULL) > 0);
        if (converted)
        {
            EMBED_CALL(args->each, EachPathCfg, .context = args->context, .path = path);
            count += 1u;
        }
    }
    const HANDLE effect = (count > 0u) ? GetClipboardData(clipboard_effect_format()) : EMBED_NULL;
    const DWORD *const effect_value = (effect != EMBED_NULL) ? (const DWORD *)GlobalLock(effect) : EMBED_NULL;
    if (effect_value != EMBED_NULL)
    {
        *cut = ((*effect_value & CLIPBOARD_MOVE) != 0u) && ((*effect_value & CLIPBOARD_COPY) == 0u);
        GlobalUnlock(effect);
    }
    clipboard_close();
    return count;
}

void clipboard_clear(void)
{
    if (clipboard_open())
    {
        EmptyClipboard();
        clipboard_close();
    }
}
#endif
