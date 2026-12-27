// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// files_read.c: a file read for the editor: its text where it is text, and its first bytes where it is not. Also a
// larger text, read a window of whole lines at a time
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/editor/document.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../preview/latex_pictures.h"
#include "../preview/preview.h"
#include "../remote/remote_views.h"
#include "archive.h"
#include "files.h"
#include "pages.h"

// the size past which a text file opens as a window, and the max bytes of a shown file that is not text. Also the bytes
// that the call looks through for a 0 that marks a file as no text
#define CLI_WINDOW_FROM (1024ULL * 1024ULL)
#define CLI_DISPLAYED_BYTES (64ULL * 1024ULL)
#define CLI_SLICE_SLACK (1ULL << 20u)
#define CLI_PROBE_BYTES 8192ULL

typedef struct
{
    const unsigned char *rest;
    unsigned long long size;
    const unsigned char *bytes;
    int cut;
    VerbaLinea *out;
    const char *path_read;
    const unsigned char *text;
    unsigned long long length;
    int windowed;
    const char *root;
    const char *file;
    VerbaLinea *err_msg;
    char *path;
    unsigned long long *size_pointer;
    unsigned long long from;
    unsigned long long count;
    unsigned long long *got;
    unsigned long long *whole;
    unsigned long long at;
    unsigned long long to;
    unsigned long long base;
    unsigned long long start;
    unsigned long long end;
    unsigned long long line;
    unsigned long long lines;
} FilesReadCtx;
// whether a character that the end of `size` bytes cuts short starts at them. That is a lead byte and as many of the
// bytes after it as there are, each as UTF-8 takes it, too few
EMBED_INLINE int cli_cut_short(const FilesReadCtx *args)
{
    const unsigned char lead = args->rest[0];
    unsigned long long need;
    if ((lead >= 0xc2u) && (lead <= 0xdfu))
    {
        need = 2ULL;
    }
    else if ((lead >= 0xe0u) && (lead <= 0xefu))
    {
        need = 3ULL;
    }
    else if ((lead >= 0xf0u) && (lead <= 0xf4u))
    {
        need = 4ULL;
    }
    else
    {
        need = 0ULL;
    }
    if ((need == 0ULL) || (args->size >= need))
    {
        return 0;
    }
    for (unsigned long long at = 1ULL; at < args->size; at += 1ULL)
    {
        if ((args->rest[at] & 0xc0u) != 0x80u)
        {
            return 0;
        }
    }
    const unsigned char second = (args->size > 1ULL) ? args->rest[1] : 0x80u;
    return !((lead == 0xe0u) && (second < 0xa0u)) && !((lead == 0xedu) && (second >= 0xa0u)) &&
           !((lead == 0xf0u) && (second < 0x90u)) && !((lead == 0xf4u) && (second >= 0x90u));
}

// whether `size` bytes are UTF-8 whole, or where `cut` is 1, UTF-8 but for a character their end cuts short
EMBED_INLINE int cli_utf8(const FilesReadCtx *args)
{
    unsigned long long at = 0ULL;
    while (at < args->size)
    {
        unsigned int character = 0u;
        const unsigned long long step =
            EMBED_CALL(json_tree_length.lossy_character, JsonTreeLengthCfg, .text_bytes = args->bytes,
                       .length = args->size, .at = at, .character = &character);
        if ((step == 1ULL) && (args->bytes[at] >= 0x80u))
        {
            return args->cut &&
                   EMBED_CALL(cli_cut_short, FilesReadCtx, .rest = args->bytes + at, .size = args->size - at);
        }
        at += step;
    }
    return 1;
}

// whether the first bytes contain a 0
EMBED_INLINE int cli_probe_zero(const FilesReadCtx *args)
{
    const unsigned char *bytes = args->bytes;
    const unsigned long long look = (args->size < CLI_PROBE_BYTES) ? args->size : CLI_PROBE_BYTES;
    return (look != 0ULL) && (memor.chr(&(MemoriaCfg){.src = bytes, .val = 0, .bytes = look}) != EMBED_NULL);
}

// that the call could not read a file, reported
EMBED_INLINE void cli_unread(const FilesReadCtx *args)
{
    command_line_message_put(&(MessageCfg){.id = "devcontainer-plan.cannot-read",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"file"},
                                           .values = (const char *const[]){args->file},
                                           .count = 1u});
}

// the file at `file` inside the tree mapped whole, its full path into `path`: its bytes, or EMBED_NULL with why given
EMBED_INLINE const unsigned char *cli_map(const FilesReadCtx *args)
{
    const char *root = args->root;
    char *path = args->path;
    unsigned long long *size = args->size_pointer;
    VerbaLinea *err_msg = args->err_msg;
    if (!EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = root, .relative = args->file, .joined = path,
                    .err_msg = err_msg))
    {
        return EMBED_NULL;
    }
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                  .size_pointer = size, .owner = g_editor_owner);
    if (bytes == EMBED_NULL)
    {
        EMBED_CALL(cli_unread, FilesReadCtx, .file = args->file, .err_msg = err_msg);
    }
    return bytes;
}

// `count` bytes of the file `file` of `root` from `from`, stored in a cell, with the file's whole size into `whole`.
// The bytes, `got` of them, or EMBED_NULL with why given. The call never stores whole a file larger than the window
// pages. It reads its shape off its first bytes, and a slice off the bytes about it, each at its offset
EMBED_INLINE const unsigned char *cli_piece(const FilesReadCtx *args)
{
    const char *root = args->root;
    char *path = args->path;
    unsigned long long from = args->from;
    unsigned long long count = args->count;
    VerbaLinea *err_msg = args->err_msg;
    if (!EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = root, .relative = args->file, .joined = path,
                    .err_msg = err_msg))
    {
        return EMBED_NULL;
    }
    if (!EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = path, .size_pointer = args->whole))
    {
        EMBED_CALL(cli_unread, FilesReadCtx, .file = args->file, .err_msg = err_msg);
        return EMBED_NULL;
    }
    const unsigned long long capacity = (from < *args->whole) ? *args->whole - from : 0ULL;
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_piece_alloc, CommandLinePathCtx, .path = path,
                                                  .from = from, .count_u64 = (count < capacity) ? count : capacity,
                                                  .size_pointer = args->got, .owner = g_editor_owner);
    if (bytes == EMBED_NULL)
    {
        EMBED_CALL(cli_unread, FilesReadCtx, .file = args->file, .err_msg = err_msg);
    }
    return bytes;
}

// What a file's bytes leave once read: the key that the text goes under, and whether the bytes are text. Also whether
// the call stores the text
typedef struct
{
    const char *key;
    int text;
    int stored;
} FilesStored;

// the bytes passed checked for text, and the text stored under the context's key where they are
static void files_bytes_stored(const EachBytesSizeCfg *args)
{
    FilesStored *const retained = args->context;
    const unsigned char *const bytes = (const unsigned char *)args->bytes;
    retained->text = !EMBED_CALL(cli_probe_zero, FilesReadCtx, .bytes = bytes, .size = args->size) &&
                     EMBED_CALL(cli_utf8, FilesReadCtx, .bytes = bytes, .size = args->size, .cut = 0);
    EditorShape shape;
    retained->stored = retained->text && EMBED_CALL(document_text.store, DocumentTextCfg, .key = retained->key,
                                                    .text = args->bytes, .size = args->size, .shape = &shape);
}

// The bytes in the archive's cell read into a buffer of this call, checked and stored as the bytes of a file on disk
// are. The buffer goes back before the call returns
static void files_archived_stored(const CliArchiveEachCfg *args)
{
    char *const bytes = g_platform_guard->temporary_buf_alloc(args->size + 1ULL, g_editor_owner);
    if ((bytes == EMBED_NULL) || !g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                                     .cell = args->cell, .offset = 0ULL, .dst = bytes, .bytes = args->size + 1ULL}))
    {
        g_platform_guard->buf_release(bytes, g_editor_owner);
        return;
    }
    files_bytes_stored(&(EachBytesSizeCfg){.context = args->context, .bytes = bytes, .size = args->size});
    g_platform_guard->buf_release(bytes, g_editor_owner);
}

// the text of a far file stored under the key of `context`
static void files_remote_stored(void *context, const char *bytes, unsigned long long size)
{
    files_bytes_stored(&(EachBytesSizeCfg){.context = context, .bytes = bytes, .size = size});
}

unsigned int cli_files_open(const CliFilesOpenCfg *args)
{
    // In the remote mode the far imp sends the file's text. The first open asks for it. An open after it came stores
    // it as the call stores the text of a file on this machine
    if (command_line_remote())
    {
        FilesStored far = {args->key, 0, 0};
        const int answer = cli_remote_view_text(args->file, files_remote_stored, &far, args->err_msg);
        if (answer != CLI_REMOTE_VIEW_CAME)
        {
            return (answer == CLI_REMOTE_VIEW_WAITS) ? CLI_FILES_OPEN_WAITS : CLI_FILES_OPEN_REFUSED;
        }
        return !far.text ? CLI_FILES_OPEN_NOT_TEXT : (far.stored ? CLI_FILES_OPEN_WHOLE : CLI_FILES_OPEN_REFUSED);
    }
    char archive[PATH_MAX_LEN];
    char inner[PATH_MAX_LEN];
    const int archived = EMBED_CALL(cli_archive_root.split, CliArchiveRootCfg, .root = args->root, .path = args->file,
                                    .file = archive, .inner = inner) &&
                         (inner[0] != '\0');
    char path[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    if (!archived)
    {
        if (!EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = args->root, .relative = args->file,
                        .joined = path, .err_msg = args->err_msg))
        {
            return CLI_FILES_OPEN_REFUSED;
        }
        if (!EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = path, .size_pointer = &size))
        {
            EMBED_CALL(cli_unread, FilesReadCtx, .file = args->file, .err_msg = args->err_msg);
            return CLI_FILES_OPEN_REFUSED;
        }
        PdfHead head = {0};
        if ((EMBED_CALL(cli_preview.type, CliPreviewCfg, .path = args->file) == CLI_PREVIEW_PDF) &&
            latex_picture_page(path, 0u, &head))
        {
            FilesStored empty = {args->key, 0, 0};
            files_bytes_stored(&(EachBytesSizeCfg){.context = &empty, .bytes = "", .size = 0ULL});
            return empty.stored ? CLI_FILES_OPEN_PAGES : CLI_FILES_OPEN_REFUSED;
        }
        if (size > CLI_WINDOW_FROM)
        {
            // a file the window pages: its first bytes alone tell whether it is text
            unsigned long long got = 0ULL;
            const unsigned char *const first =
                EMBED_CALL(cli_piece, FilesReadCtx, .root = args->root, .file = args->file, .path = path, .from = 0ULL,
                           .count = CLI_DISPLAYED_BYTES, .got = &got, .whole = &size, .err_msg = args->err_msg);
            if (first == EMBED_NULL)
            {
                return CLI_FILES_OPEN_REFUSED;
            }
            const unsigned long long probe = (got < CLI_PROBE_BYTES) ? got : CLI_PROBE_BYTES;
            const int paged_text = !EMBED_CALL(cli_probe_zero, FilesReadCtx, .bytes = first, .size = got) &&
                                   EMBED_CALL(cli_utf8, FilesReadCtx, .bytes = first, .size = probe, .cut = 1);
            g_platform_guard->buf_release((void *)(embed_word)first, g_editor_owner);
            if (!paged_text)
            {
                return CLI_FILES_OPEN_NOT_TEXT;
            }
            return EMBED_CALL(cli_pages_path.open, CliPagesPathCfg, .key = args->key, .path = path, .shared = 1,
                              .out = EMBED_NULL, .err_msg = args->err_msg)
                       ? CLI_FILES_OPEN_PAGED
                       : CLI_FILES_OPEN_REFUSED;
        }
    }
    FilesStored retained = {args->key, 0, 0};
    if (archived)
    {
        // the archive passes a movable cell of its own with the file's bytes, which it gives back as the call returns
        if (!EMBED_CALL(cli_archive_err_msg.each, CliArchiveErrMsgCfg, .root = args->root, .path = args->file,
                        .each = files_archived_stored, .context = &retained, .err_msg = args->err_msg))
        {
            return CLI_FILES_OPEN_REFUSED;
        }
    }
    else
    {
        const unsigned char *const bytes = EMBED_CALL(cli_map, FilesReadCtx, .root = args->root, .file = args->file,
                                                      .path = path, .size_pointer = &size, .err_msg = args->err_msg);
        if (bytes == EMBED_NULL)
        {
            return CLI_FILES_OPEN_REFUSED;
        }
        files_bytes_stored(&(EachBytesSizeCfg){.context = &retained, .bytes = (const char *)bytes, .size = size});
        g_platform_guard->buf_release((void *)(embed_word)bytes, g_editor_owner);
    }
    const int text = retained.text;
    const int stored = retained.stored;
    if (text && !stored)
    {
        command_line_message_put(&(MessageCfg){.id = "files-read.not-enough-memory-text",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"file"},
                                               .values = (const char *const[]){args->file},
                                               .count = 1u});
    }
    if (!text)
    {
        return CLI_FILES_OPEN_NOT_TEXT;
    }
    if (stored)
    {
        return CLI_FILES_OPEN_WHOLE;
    }
    return CLI_FILES_OPEN_REFUSED;
}
