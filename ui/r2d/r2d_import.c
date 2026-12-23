// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_import.c: Import Spine Skeleton, the command `import-spine <json|skel>...` of r2d. Each word is the path of the
// JSON or the binary of a skeleton of Spine, from the top of the tree. The files import in the order of the words
// (r2d_import_file.c). Then r2d starts on the first skeleton that went, as tab starts it (ui/gui/src/window_r2d.c).
//
// A person who chooses the command with no path chooses the file in the picker of the system. The picker is on a thread
// of its own, as the picker of tab is (ui/gui/src/window_runs.c), and the window answers while it is open.
//
// Here too is the open of a file from the tree, in an r2d of its own or in the window of tab
#include "../../includes/servers/servers_internal.h"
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

// 1 where the path `path` ends in `end`, after a name of its own
static int r2d_path_ends(const char *path, const char *end)
{
    const unsigned long long length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PATH_MAX_LEN);
    const unsigned long long tail = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = end, .cap = LABEL_MAX_LEN);
    return (length > tail) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = path + (length - tail), .other = end, .cap = LABEL_MAX_LEN);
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
// command itself. 1, or 0 with the reason shown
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

// the picker of the system opened: 1, or 0 with the reason shown where one is open or none starts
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
    if (args->count == 0u)
    {
        EMBED_CALL(r2d_said, R2dCfg, .text = command_line_message("r2d.import-spine-usage"));
        EMBED_CALL(r2d_said, R2dCfg, .text = "\n");
        return 0;
    }
    return EMBED_CALL(r2d_import_files, R2dCfg, .r2d = r2d, .words = args->words, .count = args->count);
}
