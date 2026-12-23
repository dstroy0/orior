// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_import.c: Import Spine Skeleton, the command `import-spine <json|skel>` of r2d. It takes the JSON or the
// binary of a skeleton of Spine, at its path from the top of the tree. The import writes the text of a skeleton
// (spine.h) beside that file, with .skeleton in place of the end of its name. The atlas beside the file then cuts into
// the folder of the art.
//
// A person who chooses the command with no path chooses the file in the picker of the system. The picker is on a thread
// of its own, as the picker of tab is (ui/gui/src/window_runs.c), and the window answers while it is open.
//
// A refusal names the file, the line and the reason. A refusal of a binary names no line. Then r2d starts on the
// skeleton, as tab starts it (ui/gui/src/window_r2d.c)
#include "../../includes/reddo/reddo2d/answer.h"
#include "../../includes/reddo/reddo2d/art.h"
#include "../../includes/reddo/reddo2d/spine.h"
#include "../../includes/servers/servers_internal.h"
#include "../cli/src/editor/files.h"
#include "r2d.h"

// the command of Import Spine Skeleton in the menus
#define R2D_COMMAND_IMPORT "import-spine"

// The state of the picker of the system. It is not open, or it is open. Or the person ended it, and the window did not
// take the end yet
#define R2D_PICK_IDLE 0u
#define R2D_PICK_OPEN 1u
#define R2D_PICK_ENDED 2u

// The one picker of the program: the path that the person chose, whether the person chose one, its thread, and its
// state, one of R2D_PICK_*. The thread writes the path and the choice before the state, and the window reads them after
typedef struct
{
    char path[PATH_MAX_LEN];
    int chosen;
    Thread thread;
    embed_atomic_word state;
} R2dPick;

static R2dPick s_pick;

// The refusal `answer` of the file `path` at `line` put on `text`, as a checker writes it: the path, the line where it
// is not 0, and the reason
static void r2d_import_refusal_put(VerbaLinea *text, const char *path, unsigned int line, unsigned int answer)
{
    mmgr_line_put(text, path);
    if (line != 0u)
    {
        mmgr_line_ch(text, ':');
        mmgr_line_decimal(text, line, 1u);
    }
    mmgr_line_put(text, ": ");
    mmgr_line_put(text, EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = answer));
}

// The message command-line-files.cannot-write of the file `path` put on `text`
static void r2d_import_unwritten_put(VerbaLinea *text, const char *path)
{
    command_line_message_put(&(MessageCfg){.id = "command-line-files.cannot-write",
                                           .out = text,
                                           .names = (const char *const[]){"file"},
                                           .values = (const char *const[]){path},
                                           .count = 1u});
}

// The JSON at the whole path `json` imported into the text `text` as the skeleton `name`. The JSON goes once into a
// temporary cell at its size, as the bake reads a file (r2d_bake.c). The line of a refusal goes into `line_out`, and
// the folder of the art into `images`. The answer is that of the import, or REDDO2D_UNREAD, REDDO2D_TOO_LARGE or
// REDDO2D_NO_CELL where the JSON does not read
static unsigned int r2d_import_read(const char *json, const char *name, PlatformText *text, unsigned int *line_out,
                                    char *images)
{
    unsigned long long size = 0ULL;
    unsigned long long got = 0ULL;
    unsigned int answer = !platform_file_size(json, &size) ? REDDO2D_UNREAD
                          : (size >= REDDO2D_FILE_BYTES)   ? REDDO2D_TOO_LARGE
                                                           : REDDO2D_READ;
    // a file below REDDO2D_FILE_BYTES has a size that a size_t holds
    char *const bytes =
        (answer == REDDO2D_READ) ? g_platform_guard->temporary_buf_alloc((size_t)size + 1u, g_r2d_owner) : NULL;
    answer = ((answer == REDDO2D_READ) && (bytes == NULL)) ? REDDO2D_NO_CELL : answer;
    answer = ((answer == REDDO2D_READ) && !platform_file_read(json, bytes, size, &got)) ? REDDO2D_UNREAD : answer;
    if (answer == REDDO2D_READ)
    {
        // the text is below REDDO2D_FILE_BYTES, which an unsigned int holds
        answer = EMBED_CALL(reddo2d_spine.imported, Reddo2dSpineCfg, .text = bytes, .length = (unsigned int)got,
                            .name = name, .text_out = text, .owner = g_skeleton_owner, .line_out = line_out,
                            .images_out = images);
    }
    if (bytes != NULL)
    {
        g_platform_guard->buf_release(bytes, g_r2d_owner);
    }
    return answer;
}

// R2d started on the file `relative` of the tree `root`, beside this r2d, and let go. 1, or 0 where it does not
// start
static int r2d_import_started(const char *root, const char *relative)
{
    char program[PATH_MAX_LEN];
    const PlatformSetting settings[1u] = {{R2D_SETTING_ROOT, root}};
    const char *const words[3u] = {program, relative, NULL};
    unsigned int id = 0u;
    // the new r2d starts outside the job of this r2d, which ends each process in it, and so it runs on alone
    return EMBED_CALL(path_capacity_internal.program_own, PathCapacityCtx, .path_out = program,
                      .capacity_bytes = PATH_MAX_LEN) &&
           EMBED_CALL(words_id_internal.started_outside, WordsIdCtx, .words = words, .id = &id, .settings = settings,
                      .count = 1u);
}

// 1 where the path `path` ends in `end`, after a name of its own
static int r2d_path_ends(const char *path, const char *end)
{
    const unsigned long long length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PATH_MAX_LEN);
    const unsigned long long tail = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = end, .cap = LABEL_MAX_LEN);
    return (length > tail) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = path + (length - tail), .other = end, .cap = LABEL_MAX_LEN);
}

// Tab, the program beside this r2d, started on the tree `root` with the command `command` of its File menu on the path
// `path`, and let go. 1, or 0 where it does not start
static int r2d_tab_started(const char *root, const char *command, const char *path)
{
    char program[PATH_MAX_LEN];
    if (!EMBED_CALL(path_capacity_internal.program_own, PathCapacityCtx, .path_out = program,
                    .capacity_bytes = PATH_MAX_LEN))
    {
        return 0;
    }
    VerbaLinea line = mmgr_line_over(program, sizeof(program));
    line.at = EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = program,
                         .at = cellul.len(&(CatenaFinitaCfg){.src = program, .cap = sizeof(program)}), .set = "/\\");
    mmgr_line_put(&line, "tab");
    mmgr_line_put(&line, g_system_facts.program_end);
    // the start takes out a setting with no value, and thus tab does not get a file or a workspace that r2d started
    // with
    const PlatformSetting settings[3u] = {{R2D_SETTING_ROOT, root}, {"ORIOR_FILE", NULL}, {"ORIOR_WORKSPACE", NULL}};
    const char *const words[5u] = {program, "file", command, path, NULL};
    unsigned int id = 0u;
    // tab starts outside the job of this r2d, which ends each process in it, and so it runs on alone
    return (mmgr_line_finish(&line) != 0ULL) &&
           EMBED_CALL(words_id_internal.started_outside, WordsIdCtx, .words = words, .id = &id, .settings = settings,
                      .count = 3u);
}

// The command `command` of the File menu of tab run on the path `path`. The request goes to the other windows of the
// tree, as this thread answers the door of r2d. Where no window of tab is open on the tree, tab starts and runs the
// command itself. 1, or 0 with the reason said
static int r2d_tab_asked(R2d *r2d, const char *command, const char *path)
{
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
    ReachAnswer answer = {0, {'\0'}, 0};
    const char *const words[1u] = {path};
    const int asked = EMBED_CALL(reach_menu.request, ReachMenuCfg, .root = r2d->root, .err_msg = &why, .menu = "file",
                                 .command = command, .request = words, .count = 1u, .answer = &answer, .others = 1);
    (void)mmgr_line_finish(&why);
    const int closed = (asked < 0) || answer.other;
    if (((asked == 1) && (answer.done != 0)) || (closed && r2d_tab_started(r2d->root, command, path)))
    {
        return 1;
    }
    // where tab did not start, the reason is that of this program, and no window gave one
    const char *const cause = closed ? "" : (answer.text[0] != '\0') ? answer.text : reason;
    (void)EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d,
                     .text = (cause[0] != '\0') ? cause : command_line_message("window-notice.cannot-open-file"));
    return 0;
}

int r2d_file_opened(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    if (r2d_path_ends(args->text, ".game") || r2d_path_ends(args->text, ".skeleton"))
    {
        return r2d_import_started(r2d->root, args->text) ||
               (EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d,
                           .text = command_line_message("window-notice.cannot-open-file")) == 0);
    }
    return r2d_tab_asked(r2d, "open-file", args->text);
}

int r2d_mount_opened(const R2dCfg *args)
{
    return r2d_tab_asked(args->r2d, "add-file", args->text);
}

// The picker on its own thread, which wakes the window at its end. No wake comes where r2d ends first
static void r2d_import_picked(void *context)
{
    // Explicit cast reads the context as the picker that the start gave
    R2dPick *const pick = (R2dPick *)context;
    pick->chosen = EMBED_CALL(path_capacity_internal.file_pick, PathCapacityCtx, .path_out = pick->path,
                              .capacity_bytes = sizeof(pick->path), .type = PICK_FILE);
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &pick->state, .value = R2D_PICK_ENDED);
    if (EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &g_r2d.paced) != R2D_PACER_ENDED)
    {
        EMBED_CALL(system_table.wake, SystemCfg, .system = g_r2d.system);
    }
}

// the picker of the system opened: 1, or 0 with the reason said where one is open or none starts
static int r2d_import_asked(R2d *r2d)
{
    if (EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_pick.state) != R2D_PICK_IDLE)
    {
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d,
                          .text = command_line_message("window-runs.system-s-picker-open")) == 0;
    }
    s_pick.thread = (Thread){r2d_import_picked, &s_pick};
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &s_pick.state, .value = R2D_PICK_OPEN);
    if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_pick.thread))
    {
        EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &s_pick.state,
                   .value = R2D_PICK_IDLE);
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = command_line_message("dialog.picker-failed")) == 0;
    }
    return 1;
}

void r2d_import_ticked(const R2dCfg *args)
{
    if (EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_pick.state) != R2D_PICK_ENDED)
    {
        return;
    }
    char relative[PATH_MAX_LEN];
    char whole[PATH_MAX_LEN];
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea relative_line = mmgr_line_over(relative, sizeof(relative));
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
    const int chosen = s_pick.chosen;
    if (chosen)
    {
        EMBED_CALL(servers_path_err_msg_internal.tree_path, ServersPathErrMsgCtx, .tree = args->r2d->root,
                   .path = s_pick.path, .out = &relative_line);
    }
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &s_pick.state, .value = R2D_PICK_IDLE);
    if (!chosen)
    {
        return;
    }
    const int fits = mmgr_line_finish(&relative_line) != 0ULL;
    if (!fits || !EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = args->r2d->root, .relative = relative,
                             .joined = whole, .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        (void)EMBED_CALL(r2d_refused, R2dCfg, .r2d = args->r2d, .text = reason);
        return;
    }
    const char *const words[1u] = {relative};
    (void)EMBED_CALL(r2d_import_run, R2dCfg, .r2d = args->r2d, .text = R2D_COMMAND_IMPORT, .words = words, .count = 1u);
}

int r2d_import_run(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->text, .other = R2D_COMMAND_IMPORT, .cap = LABEL_MAX_LEN))
    {
        return REACH_NONE;
    }
    if ((args->count == 0u) && args->asking)
    {
        return r2d_import_asked(r2d);
    }
    if (args->count != 1u)
    {
        EMBED_CALL(r2d_said, R2dCfg, .text = command_line_message("r2d.import-spine-usage"));
        EMBED_CALL(r2d_said, R2dCfg, .text = "\n");
        return 0;
    }
    const char *const path = args->words[0];
    // the file's ending starts at the last dot after the last slash, and a name with no dot keeps all of it
    const char *const slash = cellul.chr_last(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN, .byte = '/'});
    const char *const dot = cellul.chr_last(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN, .byte = '.'});
    const char *const start = (slash != NULL) ? (slash + 1u) : path;
    const char *const end = ((dot != NULL) && (dot > start))
                                ? dot
                                : (path + cellul.len(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN}));
    char name[REDDO2D_CHAIN_BYTES];
    VerbaLinea name_line = {name, sizeof(name), 0ULL};
    // the name of the skeleton starts at or before the ending of the file, inside the path
    (void)mmgr_line_put_n(&name_line, start, (size_t)(end - start));
    char relative[PATH_MAX_LEN];
    VerbaLinea relative_line = {relative, sizeof(relative), 0ULL};
    // the ending of the file is inside the path, at or after its start
    (void)mmgr_line_put_n(&relative_line, path, (size_t)(end - path));
    mmgr_line_put(&relative_line, ".skeleton");
    char json[PATH_MAX_LEN];
    char whole[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea why_line = {why, sizeof(why), 0ULL};
    const int named = (mmgr_line_finish(&name_line) != 0ULL) && (mmgr_line_finish(&relative_line) != 0ULL);
    if (named)
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = r2d->root, .relative = path, .joined = json);
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = r2d->root, .relative = relative, .joined = whole);
    }
    int written = 0;
    int cut = 0;
    if (!named)
    {
        r2d_import_unwritten_put(&why_line, path);
    }
    else
    {
        // the text of the import grows across many writes, and so it takes the movable tier, as a text of a run does
        PlatformText text;
        platform_text_begun(&text, REDDO2D_FILE_BYTES, platform_place_g_skeleton_owner, PLATFORM_TIER_MOVABLE);
        unsigned int line = 0u;
        char images[REDDO2D_CHAIN_BYTES] = {'\0'};
        const unsigned int answer = r2d_import_read(json, name, &text, &line, images);
        const char *const bytes = (answer == REDDO2D_READ) ? platform_text_bytes(&text) : NULL;
        written = (bytes != NULL) && platform_file_written(whole, bytes, platform_text_size(&text));
        if (answer != REDDO2D_READ)
        {
            r2d_import_refusal_put(&why_line, path, line, answer);
        }
        else if (!written)
        {
            r2d_import_unwritten_put(&why_line, whole);
        }
        else
        {
            char refused[REDDO2D_ART_PATH];
            unsigned int cut_line = 0u;
            const unsigned int cut_answer =
                EMBED_CALL(reddo2d_spine.cut, Reddo2dSpineCfg, .path = json, .images = images,
                           .owner = g_skeleton_owner, .line_out = &cut_line, .path_out = refused);
            cut = cut_answer == REDDO2D_READ;
            if (!cut)
            {
                r2d_import_refusal_put(&why_line, refused, cut_line, cut_answer);
            }
        }
        platform_text_ended(&text);
    }
    // a skeleton that went opens, where its atlas did not cut too
    const int started = written && r2d_import_started(r2d->root, relative);
    if (written && !started)
    {
        mmgr_line_put(&why_line, cut ? "" : " ");
        mmgr_line_put(&why_line, command_line_message("window-notice.cannot-open-file"));
    }
    cli_files_explorer_refresh();
    if (!cut || !started)
    {
        (void)mmgr_line_finish(&why_line);
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = why) == 0;
    }
    return 1;
}
