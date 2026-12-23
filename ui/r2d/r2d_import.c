// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_import.c: Import Spine Skeleton, the command `import-spine <json|skel>` of r2d. It takes the JSON or the
// binary of a skeleton of Spine, at its path from the top of the tree. The import writes the text of a skeleton
// (spine.h) beside that file, with .skeleton in place of the end of its name. The atlases beside the file cut into the
// folder of the art. They cut before the write, as a skeleton with no folder of images gets the name of that folder.
//
// A person who chooses the command with no path chooses the file in the picker of the system. The picker is on a thread
// of its own, as the picker of tab is (ui/gui/src/window_runs.c), and the window answers while it is open.
//
// A refusal names the file, the line and the reason. A refusal of a binary names no line. A note of the import goes to
// the standard error and to the Console in the same form, as the import then goes on. A binary of a version after 4.3
// that does not read gives its place to the JSON of its name beside it. Where the file has no place or no size for the
// head, the box of the setup pose gives both. Then r2d starts on the skeleton, as tab starts it
// (ui/gui/src/window_r2d.c)
#include "../../includes/reddo/reddo2d/answer.h"
#include "../../includes/reddo/reddo2d/art.h"
#include "../../includes/reddo/reddo2d/spine.h"
#include "../../includes/servers/servers_internal.h"
#include "../cli/src/editor/files.h"
#include "console.h"
#include "r2d.h"

// the command of Import Spine Skeleton in the menus
#define R2D_COMMAND_IMPORT "import-spine"

// The ends of the names of a binary and of a JSON of Spine, and the bytes of each
static const char s_binary_end[] = ".skel";
static const char s_json_end[] = ".json";
#define R2D_SPINE_END_BYTES 5u
_Static_assert(((sizeof(s_binary_end) - 1u) == R2D_SPINE_END_BYTES) && (sizeof(s_json_end) == sizeof(s_binary_end)),
               "the ends of a binary and of a JSON of Spine must have as many bytes");

// The bytes of a note at most, but its path and its line
#define R2D_NOTE_BYTES (ERR_MSG_MAX_LEN - PATH_MAX_LEN - 64u)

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

// An import of one file. It holds the text of the skeleton, the notes, and the images that the skeleton names
// (spine.h). Each of the three grows across many writes, and so each takes the movable tier, as a text of a run does.
// Then come the folder of the art and the line of a refusal. Last are whether the version is after 4.3, and whether the
// head has its place and its size
typedef struct
{
    PlatformText text;
    PlatformText notes;
    PlatformText parts;
    char images[REDDO2D_CHAIN_BYTES];
    unsigned int line;
    unsigned int late;
    unsigned int boxed;
} R2dImport;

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

// 1 where the path `path` ends in `end`, after a name of its own
static int r2d_path_ends(const char *path, const char *end)
{
    const unsigned long long length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PATH_MAX_LEN);
    const unsigned long long tail = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = end, .cap = LABEL_MAX_LEN);
    return (length > tail) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = path + (length - tail), .other = end, .cap = LABEL_MAX_LEN);
}

// The note `text` of `length` bytes on the file `path` at the line of the `line_length` digits at `line` said, and put
// into the Console as a log. A line of 0 names no line. A note past R2D_NOTE_BYTES ends with three dots
static void r2d_import_note_said(const char *path, const char *line, size_t line_length, const char *text,
                                 size_t length)
{
    char said[ERR_MSG_MAX_LEN];
    VerbaLinea out = mmgr_line_over(said, sizeof(said));
    const embed_bool lined = (line_length != 1u) || (line[0] != '0');
    const embed_bool whole = length <= R2D_NOTE_BYTES;
    mmgr_line_put(&out, path);
    mmgr_line_put(&out, lined ? ":" : "");
    (void)mmgr_line_put_n(&out, line, lined ? line_length : 0u);
    mmgr_line_put(&out, ": note: ");
    (void)mmgr_line_put_n(&out, text, whole ? length : R2D_NOTE_BYTES);
    mmgr_line_put(&out, whole ? "\n" : "...\n");
    const size_t said_length = mmgr_line_finish(&out);
    EMBED_CALL(r2d_said, R2dCfg, .text = said);
    EMBED_CALL(r2d_console.put, R2dConsoleCfg, .text = said, .length = said_length, .type = R2D_CONSOLE_LOG);
}

// Each note of the import on the text `notes` said for the file `path`, and the text emptied. A note is a line
// `<line>: <text>` (spine.h)
static void r2d_import_notes_said(const char *path, PlatformText *notes)
{
    // the notes come from the pool, and with no room for their copy they stay unsaid but for this one refusal
    const char *const bytes = platform_text_bytes(notes);
    if (bytes == NULL)
    {
        const char *const reason = EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = REDDO2D_NO_CELL);
        r2d_import_note_said(path, "0", 1u, reason,
                             EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = reason, .cap = ERR_MSG_MAX_LEN));
        platform_text_reset(notes);
        return;
    }
    // the notes are below REDDO2D_FILE_BYTES, which a size holds
    const size_t size = (size_t)platform_text_size(notes);
    size_t at = 0u;
    while (at < size)
    {
        const char *const note = bytes + at;
        const char *const end = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = note, .cap = size - at, .byte = '\n');
        // the end lies inside the text, at or after the start of the note
        const size_t length = (end != NULL) ? (size_t)(end - note) : (size - at);
        const size_t digits =
            EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = note, .cap = length, .other = "0123456789");
        // each note has a colon and a blank after its line
        const size_t start = ((digits + 2u) < length) ? (digits + 2u) : length;
        r2d_import_note_said(path, note, digits, note + start, length - start);
        at += length + 1u;
    }
    platform_text_reset(notes);
}

// The file at the whole path `json`, a JSON or a binary, imported into `import` as the skeleton `name`. The file goes
// once into a temporary cell at its size, as the bake reads a file (r2d_bake.c). The answer is that of the import, or
// REDDO2D_UNREAD, REDDO2D_TOO_LARGE or REDDO2D_NO_CELL where the file does not read
static unsigned int r2d_import_read(const char *json, const char *name, R2dImport *import)
{
    import->late = 0u;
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
                            .name = name, .text_out = &import->text, .owner = g_skeleton_owner,
                            .line_out = &import->line, .images_out = import->images, .notes_out = &import->notes,
                            .parts = &import->parts, .late_out = &import->late, .boxed_out = &import->boxed);
    }
    if (bytes != NULL)
    {
        g_platform_guard->buf_release(bytes, g_r2d_owner);
    }
    return answer;
}

// The file `path` of the tree, whose whole path is `json`, imported as r2d_import_read gives it, and its notes said. A
// binary of a version after 4.3 that does not read takes the JSON of its name beside it, where that file is there. A
// note then names the reason and the JSON. `path` and `json` become the paths of that JSON
static unsigned int r2d_import_found(char *path, char *json, const char *name, R2dImport *import)
{
    unsigned int answer = r2d_import_read(json, name, import);
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PATH_MAX_LEN);
    const size_t whole = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = json, .cap = PATH_MAX_LEN);
    if ((answer != REDDO2D_READ) && (import->late != 0u) && r2d_path_ends(path, s_binary_end))
    {
        char binary[PATH_MAX_LEN];
        unsigned long long size = 0ULL;
        // each path ends in the 5 bytes of a binary, and a JSON has as many in their place
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = binary, .src = path, .bytes = length + 1u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = json + whole - R2D_SPINE_END_BYTES, .src = s_json_end,
                   .bytes = R2D_SPINE_END_BYTES);
        if (platform_file_size(json, &size))
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path + length - R2D_SPINE_END_BYTES, .src = s_json_end,
                       .bytes = R2D_SPINE_END_BYTES);
            char instead[ERR_MSG_MAX_LEN];
            VerbaLinea line = mmgr_line_over(instead, sizeof(instead));
            mmgr_line_put(&line, EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = answer));
            mmgr_line_put(&line, ", and the import takes ");
            mmgr_line_put(&line, path);
            r2d_import_note_said(binary, "0", 1u, instead, mmgr_line_finish(&line));
            platform_text_cut(&import->notes, 0ULL);
            answer = r2d_import_read(json, name, import);
        }
    }
    r2d_import_notes_said(path, &import->notes);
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
        R2dImport import = {.images = {'\0'}};
        PlatformText *const texts[3u] = {&import.text, &import.notes, &import.parts};
        for (unsigned int at = 0u; at < 3u; at += 1u)
        {
            platform_text_begun(texts[at], REDDO2D_FILE_BYTES, platform_place_g_skeleton_owner, PLATFORM_TIER_MOVABLE);
        }
        char source[PATH_MAX_LEN];
        VerbaLinea source_line = mmgr_line_over(source, sizeof(source));
        // the path fits, as the path of the skeleton is longer
        mmgr_line_put(&source_line, path);
        (void)mmgr_line_finish(&source_line);
        const unsigned int answer = r2d_import_found(source, json, name, &import);
        const embed_bool whole_import = answer == REDDO2D_READ;
        // a text that the box refuses still goes out, and the refusal names its line
        unsigned int box_line = 0u;
        const unsigned int box_answer = (whole_import && (import.boxed == 0u))
                                            ? EMBED_CALL(reddo2d_spine.boxed, Reddo2dSpineCfg, .text_out = &import.text,
                                                         .owner = g_skeleton_owner, .line_out = &box_line)
                                            : REDDO2D_READ;
        char refused[REDDO2D_ART_PATH] = {'\0'};
        unsigned int cut_line = 0u;
        const unsigned int cut_answer =
            whole_import ? EMBED_CALL(reddo2d_spine.cut, Reddo2dSpineCfg, .path = json, .images = import.images,
                                      .text_out = &import.text, .notes_out = &import.notes, .parts = &import.parts,
                                      .owner = g_skeleton_owner, .line_out = &cut_line, .path_out = refused)
                         : REDDO2D_READ;
        r2d_import_notes_said(source, &import.notes);
        const char *const bytes = whole_import ? platform_text_bytes(&import.text) : NULL;
        written = (bytes != NULL) && platform_file_written(whole, bytes, platform_text_size(&import.text));
        cut = written && (cut_answer == REDDO2D_READ) && (box_answer == REDDO2D_READ);
        if (!whole_import)
        {
            r2d_import_refusal_put(&why_line, source, import.line, answer);
        }
        else if (!written)
        {
            r2d_import_unwritten_put(&why_line, whole);
        }
        else if (!cut)
        {
            const embed_bool boxed = cut_answer == REDDO2D_READ;
            r2d_import_refusal_put(&why_line, boxed ? relative : refused, boxed ? box_line : cut_line,
                                   boxed ? box_answer : cut_answer);
        }
        for (unsigned int at = 3u; at > 0u; at -= 1u)
        {
            platform_text_ended(texts[at - 1u]);
        }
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
