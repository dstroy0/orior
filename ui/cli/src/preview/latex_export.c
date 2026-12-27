// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_export.c: the command export-as-pdf. It finds the file, the folder that its \input files come from, its
// language plugin and the path of its PDF. The text comes from the open view of the file, else from the disk, and
// latex_pdf.c writes it
#include "latex_export.h"

#include "latex_pdf.h"
#include "preview.h"

#include "../../../../includes/base/system_calls/query_internal.h"
#include "../../../../includes/base/system_calls/system_calls.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

// the command, as the menus name it
#define EXPORT_COMMAND "export-as-pdf"

// `path` whole into `whole`, sized for PATH_MAX_LEN, with / between its folders. It is under `root` where the path is
// not whole and `root` is not EMBED_NULL. 1, or 0 where it does not fit
static int export_whole(const char *root, const char *path, char *whole)
{
    char joined[PATH_MAX_LEN];
    VerbaLinea line = {joined, EMBED_SIZEOF(joined), 0ULL};
    if ((root != EMBED_NULL) && (EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = path) == 0ULL))
    {
        mmgr_line_put(&line, root);
        mmgr_line_ch(&line, '/');
    }
    mmgr_line_put(&line, path);
    if ((mmgr_line_finish(&line) == 0ULL) || !EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx,
                                                         .path = joined, .full = whole, .capacity = PATH_MAX_LEN))
    {
        return 0;
    }
    // Windows gives \ between the folders
    EMBED_CALL(text_size_from.swap, TextSizeFromCfg, .text_out = whole,
               .size = cellul.len(&(CatenaFinitaCfg){.src = whole, .cap = PATH_MAX_LEN}), .from = '\\', .to = '/');
    return 1;
}

// the key of the view that holds the file at the whole path `whole` into `key`, sized for NAME_MAX_LEN. 1, or 0 where
// no view holds it
static int export_view_key(const char *root, const char *whole, char *key)
{
    const unsigned int views = editor_view_count();
    for (unsigned int at = 0u; at < views; at += 1u)
    {
        char path[PATH_MAX_LEN];
        char full[PATH_MAX_LEN];
        if (view_path_at(&(ViewAtCfg){.at = at, .path_out = path}) && export_whole(root, path, full) &&
            cellul.eq(&(CatenaFinitaCfg){.src = full, .other = whole, .cap = PATH_MAX_LEN}))
        {
            return editor_view_key(&(ViewAtCfg){.at = at, .key_out = key});
        }
    }
    return 0;
}

// the message `id` with `value` in its place `name`, into the line of the caller
static void export_refused(const CliLatexExportCfg *args, const char *id, const char *name, const char *value)
{
    command_line_message_put(&(MessageCfg){.id = id,
                                           .out = args->err_msg,
                                           .names = (const char *const[]){name},
                                           .values = (const char *const[]){value},
                                           .count = 1u});
}

// the text of the file at the whole path of `pdf`'s title read from the disk and written as `pdf` asks. 1, or 0 with
// why given
static int export_from_disk(const CliLatexExportCfg *args, const char *whole, const CliLatexPdfCfg *pdf)
{
    unsigned long long size = 0ULL;
    char *const text = platform_file_size(whole, &size)
                           ? g_platform_guard->temporary_buf_alloc(size + 1ULL, g_preview_owner)
                           : EMBED_NULL;
    unsigned long long got = 0ULL;
    int written = 0;
    if ((text == EMBED_NULL) || !platform_file_read(whole, text, size + 1ULL, &got))
    {
        export_refused(args, "command-line-files.cannot-read", "file", pdf->title);
    }
    else
    {
        written =
            EMBED_CALL(cli_latex_pdf.written, CliLatexPdfCfg, .text = text, .length = got, .path = pdf->path,
                       .folder = pdf->folder, .plugin = pdf->plugin, .title = pdf->title, .err_msg = args->err_msg);
    }
    g_platform_guard->buf_release(text, g_preview_owner);
    return written;
}

int cli_latex_export_file(const CliLatexExportCfg *args)
{
    char displayed_path[PATH_MAX_LEN];
    const char *file = args->file;
    if (file == EMBED_NULL)
    {
        const int displayed = editor_view_displayed();
        // the view on display is among the views where it is not negative
        if ((displayed < 0) || !view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = displayed_path}) ||
            (displayed_path[0] == '\0'))
        {
            command_line_message_put(&(MessageCfg){.id = "editor.no-file", .out = args->err_msg});
            return 0;
        }
        file = displayed_path;
    }
    if (EMBED_CALL(cli_preview.type, CliPreviewCfg, .path = file) != CLI_PREVIEW_LATEX)
    {
        command_line_message_put(&(MessageCfg){.id = "at-terminal.takes",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"command", "what"},
                                               .values = (const char *const[]){EXPORT_COMMAND, ".tex"},
                                               .count = 2u});
        return 0;
    }
    char whole[PATH_MAX_LEN];
    if (!export_whole(args->root, file, whole))
    {
        export_refused(args, "command-line-files.cannot-read", "file", file);
        return 0;
    }
    // the type of the file comes from its ending, thus its name has a dot
    const char *const slash =
        cellul.chr_last(&(CatenaFinitaCfg){.src = whole, .cap = EMBED_SIZEOF(whole), .byte = '/'});
    const char *const dot = cellul.chr_last(&(CatenaFinitaCfg){.src = whole, .cap = EMBED_SIZEOF(whole), .byte = '.'});
    char folder[PATH_MAX_LEN];
    VerbaLinea folder_line = {folder, EMBED_SIZEOF(folder), 0ULL};
    VerbaLinea pdf_line = {args->pdf_out, PATH_MAX_LEN, 0ULL};
    if ((slash != EMBED_NULL) && (dot != EMBED_NULL))
    {
        (void)mmgr_line_put_n(&folder_line, whole, (embed_word)(slash - whole));
        (void)mmgr_line_put_n(&pdf_line, whole, (embed_word)(dot - whole));
        mmgr_line_put(&pdf_line, ".pdf");
    }
    if ((mmgr_line_finish(&folder_line) == 0ULL) || (mmgr_line_finish(&pdf_line) == 0ULL))
    {
        export_refused(args, "command-line-files.cannot-write", "file", file);
        return 0;
    }
    // the rules of LaTeX come from the language plugin of the file
    char plugin[NAME_MAX_LEN];
    const int named =
        EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = file, .id_out = plugin);
    char key[NAME_MAX_LEN];
    const CliLatexPdfCfg pdf = {.key = key,
                                .path = args->pdf_out,
                                .folder = folder,
                                .plugin = named ? plugin : EMBED_NULL,
                                .title = file,
                                .err_msg = args->err_msg};
    return export_view_key(args->root, whole, key) ? cli_latex_pdf_exported(&pdf) : export_from_disk(args, whole, &pdf);
}

int cli_latex_export_command(const CliLatexExportCfg *args)
{
    if (!cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = EXPORT_COMMAND, .cap = EMBED_SIZEOF(EXPORT_COMMAND)}))
    {
        return 0;
    }
    char pdf[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int written =
        cli_latex_export_file(&(CliLatexExportCfg){.root = args->root,
                                                   .file = (args->count != 0u) ? args->words[0] : EMBED_NULL,
                                                   .pdf_out = pdf,
                                                   .err_msg = &err_msg});
    (void)mmgr_line_finish(&err_msg);
    notice_post(&(NoticesCfg){.text = written ? pdf : why, .failed = !written});
    *args->ran_out = written;
    return 1;
}
