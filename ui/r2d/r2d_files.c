// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_files.c: New Project, Open Project, Save As and Package Project of the menu File. Each takes the path of a file.
// A person who chooses the command gives the path in the picker of the system (r2d_import.c), and the door gives it as
// a word.
//
// A project opens in an r2d of its own. A file of the tree opens on the top of the tree. A file outside the tree opens
// with its folder as the top
#include "../../includes/reddo/reddo2d/answer.h"
#include "r2d_parts.h"
#include "r2d_started.h"

// the commands of this file in the menus
#define R2D_COMMAND_NEW "new-project"
#define R2D_COMMAND_OPEN "open-project"
#define R2D_COMMAND_SAVE_AS "save-as"

// the ends of the two kinds of project
#define FILES_SKELETON ".skeleton"
#define FILES_GAME ".game"
// the end of a package of a project (r2d_package.c)
#define FILES_PACKAGE ".zip"

// The whole path of the file `path`, a whole path or one from the top of the tree, into `full`. A path that does not
// end in `end` takes it, and EMBED_NULL adds nothing. 1, or 0 where the path does not fit
static int files_full(const R2d *r2d, const char *path, const char *end, char *full)
{
    char joined[PATH_MAX_LEN];
    char named[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = r2d->root, .relative = path, .joined = joined);
    VerbaLinea line = mmgr_line_over(named, EMBED_SIZEOF(named));
    mmgr_line_put(&line, joined);
    mmgr_line_put(&line, ((end != EMBED_NULL) && !r2d_path_ends(joined, end)) ? end : "");
    return (joined[0] != '\0') && (mmgr_line_finish(&line) != 0ULL) &&
           EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = named, .full = full,
                      .capacity = PATH_MAX_LEN);
}

// The refusal `id` with the path `path` said. The answer is 0
static int files_refused(R2d *r2d, const char *id, const char *path)
{
    char text[PATH_MAX_LEN + ERR_MSG_MAX_LEN];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    command_line_message_put(&(MessageCfg){.id = id,
                                           .out = &line,
                                           .names = (const char *const[]){"path"},
                                           .values = (const char *const[]){path},
                                           .count = 1u});
    (void)mmgr_line_finish(&line);
    return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = text) == 0;
}

// R2d started on the project at the whole path `full`. 1, or 0 with the reason said
static int files_started(R2d *r2d, const char *full)
{
    char top[PATH_MAX_LEN];
    char relative[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    char joined[PATH_MAX_LEN];
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, EMBED_SIZEOF(reason));
    const int topped = EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = r2d->root,
                                  .full = top, .capacity = EMBED_SIZEOF(top));
    EMBED_CALL(path_root_internal.relative, PathRootCtx, .root = topped ? top : r2d->root, .path = full,
               .relative_out = relative);
    // a path of a mount begins with its mark, and a path outside the tree is whole or climbs out
    const int inside = (relative[0] != '\0') && (relative[0] != '@') &&
                       EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = r2d->root, .relative = relative,
                                  .joined = joined, .err_msg = &why);
    if (!inside && !EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = full, .out = folder))
    {
        return files_refused(r2d, "window-notice.cannot-open-file", full);
    }
    const embed_word size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = full, .cap = PATH_MAX_LEN);
    const char *const name = full + EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = full,
                                               .at = size, .size = size, .set = "/\\");
    return r2d_import_started(inside ? r2d->root : folder, inside ? relative : name) ||
           files_refused(r2d, "window-notice.cannot-open-file", full);
}

// 1 where a file can go to the whole path `full`. The picker of the system asks a person before it goes over a file. A
// word of the door never goes over one
static int files_free(const R2dCfg *args, const char *full)
{
    unsigned long long size = 0ULL;
    return args->asking || !platform_file_size(full, &size) || files_refused(args->r2d, "files-write.already", full);
}

// A new skeleton as Spine makes one, with the name `skeleton` and a root bone. Its frames a second are those of Default
// timeline FPS
static int files_made(const R2dCfg *args)
{
    char full[PATH_MAX_LEN];
    if (!files_full(args->r2d, args->words[0], FILES_SKELETON, full) || !files_free(args, full))
    {
        return 0;
    }
    char text[LABEL_MAX_LEN];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, "skeleton skeleton\nx -256\ny -256\nsize 512 512\nfps ");
    mmgr_line_decimal(&line, EMBED_CALL(r2d_skeleton_size.value, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZE_FPS), 1u);
    mmgr_line_put(&line, "\nbone root\nskin default\nend\n");
    const unsigned long long length = mmgr_line_finish(&line);
    return ((length != 0ULL) && platform_file_written(full, text, length))
               ? files_started(args->r2d, full)
               : files_refused(args->r2d, "r2d.file-not-written", full);
}

// the write of the text of the view: the path of its new file, and whether the write went
typedef struct
{
    const char *path;
    int written;
} FilesWrite;

static void files_text_put(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write that Save As gave
    FilesWrite *const write = (FilesWrite *)args->context;
    write->written = platform_file_written(write->path, args->text, args->length);
}

// The text of the view, with its unsaved changes, written to another file. R2d starts on that file, and this window
// closes with no question, as the changes are in the new file. The old file stays as its last save left it. The path of
// the view itself is a save of the view
static int files_saved_as(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    char full[PATH_MAX_LEN];
    char own[PATH_MAX_LEN];
    if (!files_full(r2d, args->words[0], r2d->game ? FILES_GAME : FILES_SKELETON, full))
    {
        return 0;
    }
    if (files_full(r2d, r2d->path, EMBED_NULL, own) &&
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = own, .other = full, .cap = PATH_MAX_LEN))
    {
        return EMBED_CALL(r2d_command_run, R2dCfg, .r2d = r2d, .text = R2D_COMMAND_SAVE);
    }
    if (!files_free(args, full))
    {
        return 0;
    }
    FilesWrite write = {.path = full};
    (void)EMBED_CALL(r2d_text.whole, R2dTextCfg, .key = r2d->view_key, .each = files_text_put, .context = &write);
    if (!write.written)
    {
        return files_refused(r2d, "r2d.file-not-written", full);
    }
    if (!files_started(r2d, full))
    {
        return 0;
    }
    if (r2d->system != EMBED_NULL)
    {
        EMBED_CALL(system_table.close, SystemCfg, .system = r2d->system);
    }
    return 1;
}

static int files_opened(const R2dCfg *args)
{
    char full[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    const int there = files_full(args->r2d, args->words[0], EMBED_NULL, full) && platform_file_size(full, &size) &&
                      (r2d_path_ends(full, FILES_SKELETON) || r2d_path_ends(full, FILES_GAME));
    return there ? files_started(args->r2d, full)
                 : files_refused(args->r2d, "window-notice.cannot-open-file", args->words[0]);
}

// The skeleton of the view, with its unsaved changes, its images and its sounds written into a ZIP file. The view stays
// as it is. 1, or 0 with the reason said
static int files_packaged(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    char full[PATH_MAX_LEN];
    if (r2d->game)
    {
        return files_refused(r2d, "r2d.package-skeleton", r2d->path);
    }
    if (!files_full(r2d, args->words[0], FILES_PACKAGE, full) || !files_free(args, full))
    {
        return 0;
    }
    char own[PATH_MAX_LEN];
    if (!files_full(r2d, r2d->path, EMBED_NULL, own))
    {
        return files_refused(r2d, "r2d.file-not-written", full);
    }
    R2dPackage package = {.skeleton = own, .path = full, .answer = REDDO2D_UNREAD};
    (void)EMBED_CALL(r2d_text.whole, R2dTextCfg, .key = r2d->view_key, .each = r2d_package_made, .context = &package);
    const int made = package.answer == REDDO2D_READ;
    const int rooted = package.answer == REDDO2D_RANGE;
    char text[(2u * PATH_MAX_LEN) + ERR_MSG_MAX_LEN];
    char count[LABEL_MAX_LEN];
    VerbaLinea counted = mmgr_line_over(count, EMBED_SIZEOF(count));
    mmgr_line_decimal(&counted, package.count, 1u);
    (void)mmgr_line_finish(&counted);
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    const char *const reason = EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = package.answer);
    command_line_message_put(
        &(MessageCfg){.id = made ? "r2d.packaged" : (rooted ? "r2d.package-rooted" : "r2d.package-refused"),
                      .out = &line,
                      .names = (const char *const[]){"path", made ? "count" : "reason"},
                      .values = (const char *const[]){made ? full : package.file, made ? count : reason},
                      .count = 2u});
    mmgr_line_put(&line, made ? "\n" : "");
    (void)mmgr_line_finish(&line);
    if (!made)
    {
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = text) == 0;
    }
    EMBED_CALL(r2d_said, R2dCfg, .text = text);
    EMBED_CALL(r2d_console.put, R2dConsoleCfg, .text = text,
               .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = EMBED_SIZEOF(text)),
               .type = R2D_CONSOLE_LOG);
    return 1;
}

// a command of this file: its name, what the picker picks for it, and its call
typedef struct
{
    const char *command;
    unsigned int type;
    int (*ran)(const R2dCfg *args);
} FilesCommand;

static const FilesCommand s_files_commands[] = {{R2D_COMMAND_NEW, PICK_SAVE, files_made},
                                                {R2D_COMMAND_OPEN, PICK_FILE, files_opened},
                                                {R2D_COMMAND_SAVE_AS, PICK_SAVE, files_saved_as},
                                                {R2D_COMMAND_PACKAGE, PICK_SAVE, files_packaged}};
#define FILES_COMMANDS (EMBED_SIZEOF(s_files_commands) / EMBED_SIZEOF(s_files_commands[0]))

int r2d_files_run(const R2dCfg *args)
{
    unsigned int at = 0u;
    while ((at < FILES_COMMANDS) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->text,
                                                .other = s_files_commands[at].command, .cap = LABEL_MAX_LEN))
    {
        at += 1u;
    }
    if (at == FILES_COMMANDS)
    {
        return REACH_NONE;
    }
    if (args->count != 0u)
    {
        return s_files_commands[at].ran(args);
    }
    if (args->asking)
    {
        return r2d_pick_asked(args->r2d, s_files_commands[at].command, s_files_commands[at].type);
    }
    EMBED_CALL(r2d_said, R2dCfg, .text = command_line_message("r2d.files-usage"));
    EMBED_CALL(r2d_said, R2dCfg, .text = "\n");
    return 0;
}
