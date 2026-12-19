// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// diff_view_open.c: the view, opened from its source. The code copies the sources into the view's own bytes with the
// bar's label and the sides sentence. Also the sentence for two texts that do not differ, and the clipboard's text into
// a movable cell. It reads each side's text. A file's comes from the open view on it, else from the file under a key of
// the view's own for the read alone. A commit's, the last commit's or a snapshot's text comes from git or the history
// into a cell of the read alone.
//
// The code lays each side as lines of units in a cell of the read alone. It compares the lines, with white space set
// aside where the option is on. It lays the changes that the diff passes into a cell of the read alone. It lays the
// rows from them into a cell of the read alone, with the changes' first rows after them. Then it writes the lines and
// the rows each once into a movable cell of the view
#include "../../../../includes/editor/document.h"
#include "../../../../includes/editor/view.h"
#include "../../../../includes/job_ring/job_ring.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/pool/pool.h"
#include "../editor/files.h"
#include "../editor/history.h"
#include "diff_view_internal.h"
#include "git.h"

// the max bytes that a text read from git or the history may take. Also the start of the key that a file goes under for
// the view alone. Also a commit's id as its bar shows it, and the max bytes of the bar's sentences
#define DIFF_VIEW_TEXT_MAX (1ULL << 20u)
#define DIFF_VIEW_KEY "diff:"
#define DIFF_VIEW_SHORT_ID 7ULL
#define DIFF_VIEW_SENTENCE_MAX ((4ULL * PATH_MAX_LEN) + (4ULL * NAME_MAX_LEN) + 256ULL)

// the max bytes of one side of the sides sentence: a short id, and the name of who made the commit
#define DIFF_VIEW_SIDE_MAX (NAME_MAX_LEN + 64u)

CliDiffView g_cli_diff_view;

// The jobs of the view, on a claim and job ring of their own. Only a job reads and writes the view
static JobRing s_diff_view_jobs = JOB_RING_INIT(s_diff_view_jobs);

void cli_diff_view_jobs_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_diff_view_jobs, run, context);
}

// A side as the code reads it: the key that its text is under, else `size` bytes of `text`, none where `absent`. Also
// whether the key is the view's own, let go once the code lays the side out. Also the cell of the read alone that its
// text is in
typedef struct
{
    const char *key;
    const char *text;
    unsigned long long size;
    int absent;
    int own;
    char *scratch;
    char keyed[PATH_MAX_LEN + sizeof(DIFF_VIEW_KEY)];
} DiffViewSide;

// The changes that the diff passes: four numbers each, the newer text's first line and the line after its last, then
// the older's. Also how many, and how many fit
typedef struct
{
    unsigned int *hunk;
    unsigned int hunks;
    unsigned int capacity;
} DiffViewHunks;

typedef struct
{
    const CliDiffViewSourceErrMsgCfg *source;
    DiffViewSide *side;
    const char *path;
    const char *id;
    const char *other;
    const char *root;
    const char *const *request;
    unsigned int count;
    VerbaLinea *out;
    VerbaLinea *err_msg;
    Lines *lines;
    const Lines *lines_read;
    unsigned char **cell_out;
    unsigned int file;
    int on;
    char *dst;
    unsigned long long capacity;
    CliDiffViewSide *side_out;
    unsigned long long *offset;
    const CarcerMovableEntry *cell;
} DiffViewCtx;

// the movable cell `cell` of the view released where one is
EMBED_INLINE void cell_released(const DiffViewCtx *args)
{
    if (args->cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(args->cell, g_diff_view_owner);
    }
}

// every cell of the open view released, none open
EMBED_INLINE void view_released(const DiffViewCtx *args)
{
    (void)args;
    EMBED_CALL(cell_released, DiffViewCtx, .cell = g_cli_diff_view.text_cell);
    EMBED_CALL(cell_released, DiffViewCtx, .cell = g_cli_diff_view.lines_cell);
    EMBED_CALL(cell_released, DiffViewCtx, .cell = g_cli_diff_view.rows_cell);
    const int space = g_cli_diff_view.space;
    const int structure = g_cli_diff_view.structure;
    const unsigned long long released = g_cli_diff_view.released;
    memor.set(&(MemoriaCfg){.dst = &g_cli_diff_view, .val = 0, .bytes = sizeof(g_cli_diff_view)});
    g_cli_diff_view.space = space;
    g_cli_diff_view.structure = structure;
    g_cli_diff_view.released = released + 1ULL;
}

// the bytes of `path`, none for NULL
EMBED_INLINE unsigned long long text_bytes(const DiffViewCtx *args)
{
    return (args->path != NULL) ? cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}) : 0ULL;
}

// the text `path` retained in `dst` of `capacity` bytes with its end, cut to fit, empty for NULL: its bytes retained
EMBED_INLINE unsigned long long text_retained(const DiffViewCtx *args)
{
    VerbaLinea line = {args->dst, args->capacity, 0ULL};
    if (args->path != NULL)
    {
        mmgr_line_put(&line, args->path);
    }
    if (!mmgr_line_ok(&line))
    {
        line.at = args->capacity - 1ULL;
    }
    args->dst[line.at] = '\0';
    return line.at;
}

// a commit `id` as the bar shows it after `out`: its short id, and who made it where git reads it
EMBED_INLINE void commit_by(const DiffViewCtx *args)
{
    const unsigned long long length = EMBED_CALL(text_bytes, DiffViewCtx, .path = args->id);
    char author[NAME_MAX_LEN];
    char subject[ERR_MSG_MAX_LEN];
    VerbaLinea author_line = {author, sizeof(author), 0ULL};
    VerbaLinea subject_line = {subject, sizeof(subject), 0ULL};
    const int by = EMBED_CALL(cli_git_root_id.new_by, CliGitRootIdCfg, .root = args->root, .id = args->id,
                              .name_verba_linea_pointer = &author_line, .subject = &subject_line) &&
                   mmgr_line_ok(&author_line) && (author_line.at != 0ULL);
    command_line_message_put(
        &(MessageCfg){.id = by ? "diff-view-open.commit-by" : "diff-view-open.commit",
                      .out = args->out,
                      .names = (const char *const[]){"commit", "author"},
                      .values = (const char *const[]){args->id, author},
                      .sizes = (const unsigned long long[]){(length < DIFF_VIEW_SHORT_ID) ? length : DIFF_VIEW_SHORT_ID,
                                                            by ? author_line.at : 0ULL},
                      .count = 2u});
}

// git run at `root` with the words of `request`, `count` of them, its words into `out`: 1, or 0 where git refuses
EMBED_INLINE int git_asked(const DiffViewCtx *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    return EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = args->root,
                      .out = args->out, .count = args->count, .err_msg = &err_msg, .request = args->request);
}

// the first parent of commit `id` as the bar shows it after `out`, its short id, or `nothing` where it has none
EMBED_INLINE void parent_put(const DiffViewCtx *args)
{
    char parent[NAME_MAX_LEN];
    VerbaLinea parent_line = {parent, sizeof(parent), 0ULL};
    mmgr_line_put(&parent_line, args->id);
    mmgr_line_ch(&parent_line, '^');
    char answer[NAME_MAX_LEN];
    VerbaLinea answer_line = {answer, sizeof(answer), 0ULL};
    const char *const request[3] = {"rev-parse", "--short=7", parent};
    const int found =
        (mmgr_line_finish(&parent_line) != 0ULL) &&
        EMBED_CALL(git_asked, DiffViewCtx, .root = args->root, .out = &answer_line, .request = request, .count = 3u) &&
        mmgr_line_ok(&answer_line);
    const unsigned long long answered = found ? answer_line.at : 0ULL;
    const unsigned long long length =
        answered - cellul.span_last(&(CatenaFinitaCfg){.src = answer, .cap = answered, .other = "\r\n"});
    if (length == 0ULL)
    {
        mmgr_line_put(args->out, command_line_message("diff-view-open.nothing"));
        return;
    }
    mmgr_line_put_n(args->out, answer, length);
}

// whether commit `id` is among the commits before commit `other`, which sets it on the left
EMBED_INLINE int commit_older(const DiffViewCtx *args)
{
    char answer[NAME_MAX_LEN];
    VerbaLinea answer_line = {answer, sizeof(answer), 0ULL};
    const char *const request[4] = {"merge-base", "--is-ancestor", args->id, args->other};
    return EMBED_CALL(git_asked, DiffViewCtx, .root = args->root, .out = &answer_line, .request = request, .count = 4u);
}

// a snapshot's moment `file`, its milliseconds read from `source`, after `out` as YYYY-MM-DD HH:MM in the machine's
// zone
EMBED_INLINE void stamp_put(const DiffViewCtx *args)
{
    Civil civil;
    // the milliseconds since 1970 of a snapshot are far inside what a long long counts in seconds
    EMBED_CALL(clock_civil, ClockCivilCtx, .seconds = (long long)(args->source->at_ms / 1000ULL), .civil_out = &civil);
    mmgr_line_decimal(args->out, civil.year, 4u);
    mmgr_line_ch(args->out, '-');
    mmgr_line_decimal(args->out, civil.month, 2u);
    mmgr_line_ch(args->out, '-');
    mmgr_line_decimal(args->out, civil.day, 2u);
    mmgr_line_ch(args->out, ' ');
    mmgr_line_decimal(args->out, civil.hour, 2u);
    mmgr_line_ch(args->out, ':');
    mmgr_line_decimal(args->out, civil.minute, 2u);
}

// the bar's label, the sides sentence and the sentence for texts that do not differ, written for `source` and `path`.
// Each ends with a 0, one after another, into `out`. Also whether commit `id` is the older of two, into `on`
EMBED_INLINE void sentences_written(const DiffViewCtx *args)
{
    const CliDiffViewSourceErrMsgCfg *const source = args->source;
    VerbaLinea *const out = args->out;
    mmgr_line_put(out, args->path);
    if (source->source == CLI_DIFF_VIEW_FILES)
    {
        mmgr_line_put(out, " \xc2\xb7 ");
        mmgr_line_put(out, source->other_path);
    }
    mmgr_line_ch(out, '\0');
    // the left side and the right side of the sides sentence, each a commit, a parent or a moment of a save
    char left[DIFF_VIEW_SIDE_MAX];
    char right[DIFF_VIEW_SIDE_MAX];
    VerbaLinea left_line = {left, sizeof(left), 0ULL};
    VerbaLinea right_line = {right, sizeof(right), 0ULL};
    const char *sides = NULL;
    const char *same = "diff-view-open.texts-same";
    switch (source->source)
    {
    case CLI_DIFF_VIEW_HEAD:
        sides = args->on ? "diff-view-open.last-commit-then-working" : "diff-view-open.not-in-last-commit";
        same = "diff-view-open.no-changes-since-commit";
        break;
    case CLI_DIFF_VIEW_COMMIT:
        EMBED_CALL(commit_by, DiffViewCtx, .out = &left_line, .root = source->root, .id = source->id);
        sides = "diff-view-open.commit-then-working";
        break;
    case CLI_DIFF_VIEW_COMMITS:
        EMBED_CALL(commit_by, DiffViewCtx, .out = &left_line, .root = source->root,
                   .id = args->on ? source->id : source->other_id);
        EMBED_CALL(commit_by, DiffViewCtx, .out = &right_line, .root = source->root,
                   .id = args->on ? source->other_id : source->id);
        sides = "diff-view-open.then";
        break;
    case CLI_DIFF_VIEW_PARENT:
        EMBED_CALL(parent_put, DiffViewCtx, .out = &left_line, .root = source->root, .id = source->id);
        EMBED_CALL(commit_by, DiffViewCtx, .out = &right_line, .root = source->root, .id = source->id);
        sides = "diff-view-open.then";
        break;
    case CLI_DIFF_VIEW_CLIPBOARD:
        sides = "diff-view-open.clipboard-then-file";
        break;
    case CLI_DIFF_VIEW_FILES:
        // the label names the two files in their order already, and the sides sentence is empty
        break;
    default:
        EMBED_CALL(stamp_put, DiffViewCtx, .out = &left_line, .source = source);
        sides = "diff-view-open.save-then-working";
        same = "diff-view-open.no-change-since-save";
        break;
    }
    (void)mmgr_line_finish(&left_line);
    (void)mmgr_line_finish(&right_line);
    if (sides != NULL)
    {
        command_line_message_put(&(MessageCfg){.id = sides,
                                               .out = out,
                                               .names = (const char *const[]){"left", "right"},
                                               .values = (const char *const[]){left, right},
                                               .count = 2u});
    }
    mmgr_line_ch(out, '\0');
    command_line_message_put(&(MessageCfg){.id = same,
                                           .out = out,
                                           .names = (const char *const[]){"left"},
                                           .values = (const char *const[]){left},
                                           .count = 1u});
    mmgr_line_ch(out, '\0');
}

// the sources of `source` with the file `path`, copied into the view's own bytes, with the sentences written into
// `out`, `out->at` bytes. Also the clipboard's text, in a movable cell of the view. Returns 1, or 0 where the cells
// cannot meet it
EMBED_INLINE int sources_copied(const DiffViewCtx *args)
{
    const CliDiffViewSourceErrMsgCfg *const source = args->source;
    // the view open before goes before the code copies its sources. A view laid out again passes copies of its own
    EMBED_CALL(view_released, DiffViewCtx, .on = 0);
    CliDiffView *const view = &g_cli_diff_view;
    if (source->size != 0ULL)
    {
        view->text_cell = g_platform_guard->movable_buf_alloc(source->size, g_diff_view_owner);
        if (view->text_cell == NULL)
        {
            return 0;
        }
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = view->text_cell, .offset = 0ULL, .src = source->text, .bytes = source->size});
    }
    view->source = source->source;
    view->size = source->size;
    view->at_ms = source->at_ms;
    (void)EMBED_CALL(text_retained, DiffViewCtx, .dst = view->root, .capacity = sizeof(view->root),
                     .path = source->root);
    (void)EMBED_CALL(text_retained, DiffViewCtx, .dst = view->path, .capacity = sizeof(view->path), .path = args->path);
    (void)EMBED_CALL(text_retained, DiffViewCtx, .dst = view->other_path, .capacity = sizeof(view->other_path),
                     .path = source->other_path);
    view->has_other_path = source->other_path != NULL;
    (void)EMBED_CALL(text_retained, DiffViewCtx, .dst = view->id, .capacity = sizeof(view->id), .path = source->id);
    view->has_id = source->id != NULL;
    (void)EMBED_CALL(text_retained, DiffViewCtx, .dst = view->other_id, .capacity = sizeof(view->other_id),
                     .path = source->other_id);
    view->has_other_id = source->other_id != NULL;
    const char *sentence = args->out->out;
    view->label_length =
        EMBED_CALL(text_retained, DiffViewCtx, .dst = view->label, .capacity = sizeof(view->label), .path = sentence);
    sentence += EMBED_CALL(text_bytes, DiffViewCtx, .path = sentence) + 1ULL;
    view->sides_length =
        EMBED_CALL(text_retained, DiffViewCtx, .dst = view->sides, .capacity = sizeof(view->sides), .path = sentence);
    sentence += EMBED_CALL(text_bytes, DiffViewCtx, .path = sentence) + 1ULL;
    view->same_length =
        EMBED_CALL(text_retained, DiffViewCtx, .dst = view->same, .capacity = sizeof(view->same), .path = sentence);
    return 1;
}

// the side of the file `path` as it is. That is the open view's text where one is open on it, else the file stored
// under a key of the view's own. Else an empty text where the code cannot read it
EMBED_INLINE void file_side(const DiffViewCtx *args)
{
    DiffViewSide *const side = args->side;
    const unsigned int views = editor_view_count();
    char open[PATH_MAX_LEN];
    for (unsigned int at = 0u; (side->key == NULL) && (at < views); at += 1u)
    {
        // the open view's key copied into the side's own buffer
        side->key = (view_path_at(&(ViewAtCfg){.at = at, .path_out = open}) &&
                     cellul.eq(&(CatenaFinitaCfg){.src = open, .other = args->path, .cap = PATH_MAX_LEN}) &&
                     editor_view_key(&(ViewAtCfg){.at = at, .key_out = side->keyed}))
                        ? side->keyed
                        : NULL;
    }
    if (side->key != NULL)
    {
        return;
    }
    VerbaLinea keyed = {side->keyed, sizeof(side->keyed), 0ULL};
    mmgr_line_put(&keyed, DIFF_VIEW_KEY);
    mmgr_line_put(&keyed, args->path);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (mmgr_line_finish(&keyed) &&
        (EMBED_CALL(cli_files_opening.open, CliFilesOpenCfg, .root = args->root, .file = args->path, .key = side->keyed,
                    .err_msg = &err_msg) == CLI_FILES_OPEN_WHOLE))
    {
        side->key = side->keyed;
        side->own = 1;
        return;
    }
    side->text = "";
    side->size = 0ULL;
}

// the side of a text that git or the history reads, with `file` the source that it reads it for. That is the file as
// the last commit has it, as commit `id` has it, or as its first parent has it. Else the open view's snapshot. It goes
// into a cell of the read alone. Returns 1 where the code read it, or 0 with the side absent and the reason in
// `err_msg`, which may be NULL
EMBED_INLINE int read_side(const DiffViewCtx *args)
{
    DiffViewSide *const side = args->side;
    side->absent = 1;
    side->scratch = g_platform_guard->temporary_buf_alloc(DIFF_VIEW_TEXT_MAX, g_diff_view_owner);
    if (side->scratch == NULL)
    {
        return 0;
    }
    VerbaLinea out = {side->scratch, DIFF_VIEW_TEXT_MAX, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea quiet = {why, sizeof(why), 0ULL};
    VerbaLinea *const err_msg = (args->err_msg != NULL) ? args->err_msg : &quiet;
    int read = 0;
    switch (args->file)
    {
    case CLI_DIFF_VIEW_HEAD:
        read = EMBED_CALL(cli_git_root_file_stage.head_text, CliGitRootFileStageCfg, .root = args->root,
                          .file = args->path, .out = &out);
        break;
    case CLI_DIFF_VIEW_PARENT:
        read = EMBED_CALL(cli_git_root_file.text_before, CliGitRootFileCfg, .root = args->root, .file = args->path,
                          .out = &out, .err_msg = err_msg, .id = args->id);
        break;
    case CLI_DIFF_VIEW_SNAPSHOT:
        read = EMBED_CALL(cli_history.read, CliHistoryCfg, .root = args->root, .path = args->path, .err_msg = err_msg,
                          .out = &out, .at = g_cli_diff_view.at_ms);
        break;
    default:
        read = EMBED_CALL(cli_git_root_file.text_at, CliGitRootFileCfg, .root = args->root, .file = args->path,
                          .out = &out, .err_msg = err_msg, .id = args->id);
        break;
    }
    if (!read || !mmgr_line_ok(&out))
    {
        return 0;
    }
    side->absent = 0;
    side->text = side->scratch;
    side->size = out.at;
    return 1;
}

// the clipboard's side: the view's text read out of its movable cell into a cell of the read alone
EMBED_INLINE void clipboard_side(const DiffViewCtx *args)
{
    DiffViewSide *const side = args->side;
    const CliDiffView *const view = &g_cli_diff_view;
    side->scratch = g_platform_guard->temporary_buf_alloc(view->size + 1ULL, g_diff_view_owner);
    if (side->scratch == NULL)
    {
        side->text = "";
        side->size = 0ULL;
        return;
    }
    if (view->size != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = view->text_cell, .offset = 0ULL, .dst = side->scratch, .bytes = view->size});
    }
    side->scratch[view->size] = '\0';
    side->text = side->scratch;
    side->size = view->size;
}

// the side laid as lines of units into a cell of the read alone, into `lines`, with the cell into `cell_out`. Returns
// 1, or 0 where the cells cannot meet it. An absent side has no line and no cell
EMBED_INLINE int side_positioned(const DiffViewCtx *args)
{
    const DiffViewSide *const side = args->side;
    Lines *const lines = args->lines;
    *lines = (Lines){0};
    *args->cell_out = NULL;
    if (side->absent)
    {
        return 1;
    }
    unsigned long long count = 1ULL;
    unsigned long long units = side->size;
    if (side->key != NULL)
    {
        EditorShape shape = {0ULL, 0ULL};
        if (!EMBED_CALL(document_text.shape, DocumentTextCfg, .key = side->key, .shape = &shape))
        {
            return 0;
        }
        count = shape.lines;
        units = shape.units;
    }
    else
    {
        for (unsigned long long at = 0ULL; at < side->size;)
        {
            const char *const newline =
                memor.chr(&(MemoriaCfg){.src = side->text + at, .val = '\n', .bytes = side->size - at});
            if (newline == NULL)
            {
                break;
            }
            count += 1ULL;
            // the newline found lies in the text, at or past `at`
            at = (unsigned long long)(newline - side->text) + 1ULL;
        }
    }
    unsigned char *const cell =
        g_platform_guard->temporary_buf_alloc((16ULL * count) + (2ULL * units) + 2ULL, g_diff_view_owner);
    if (cell == NULL)
    {
        return 0;
    }
    *args->cell_out = cell;
    lines->start = (unsigned long long *)(void *)cell;
    lines->length = lines->start + count;
    lines->unit = (unsigned short *)(void *)(lines->length + count);
    lines->units_max = units + 1ULL;
    // a text's lines are far fewer than an unsigned int counts, as the diff bounds them
    lines->lines_max = (unsigned int)count;
    if (side->key == NULL)
    {
        EMBED_CALL(document_text_size.lines_get, DocumentTextSizeCfg, .text = side->text, .size = side->size,
                   .lines_out = lines);
        return !lines->full;
    }
    for (unsigned int line = 0u; line < lines->lines_max; line += 1u)
    {
        // the line's units copied into the view's units after those used, where they fit
        unsigned long long length = 0ULL;
        (void)EMBED_CALL(document_line.line_units, DocumentLineUnitsCfg, .key = side->key, .line = line,
                         .count = &length, .dst = lines->unit + lines->used, .capacity = units - lines->used);
        const unsigned long long fits = (lines->used + length <= units) ? length : 0ULL;
        lines->start[line] = lines->used;
        lines->length[line] = fits;
        lines->used += fits;
        lines->lines += 1u;
    }
    return 1;
}

// the side's lines `lines_read`, written into the view's lines cell from `offset`: its starts and lengths, then its
// units. Their places go into `side_out`, and the place after them into `offset`
EMBED_INLINE void side_written(const DiffViewCtx *args)
{
    const Lines *const from = args->lines_read;
    CliDiffViewSide *const side = args->side_out;
    unsigned long long at = *args->offset;
    side->lines = from->lines;
    side->used = from->used;
    side->start_at = at;
    if (from->lines != 0u)
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = g_cli_diff_view.lines_cell, .offset = at, .src = from->start, .bytes = 8ULL * from->lines});
    }
    at += 8ULL * from->lines;
    side->length_at = at;
    if (from->lines != 0u)
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = g_cli_diff_view.lines_cell, .offset = at, .src = from->length, .bytes = 8ULL * from->lines});
    }
    at += 8ULL * from->lines;
    side->unit_at = at;
    if (from->used != 0ULL)
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = g_cli_diff_view.lines_cell, .offset = at, .src = from->unit, .bytes = 2ULL * from->used});
    }
    *args->offset = at + (((2ULL * from->used) + 7ULL) & ~7ULL);
}

// the two sides read for the view's source: the older into `side[0]` and the newer into `side[1]`. The field `on` says
// whether the last commit holds the file. 1, or 0 with why in `err_msg`
EMBED_INLINE int sides_read(const DiffViewCtx *args)
{
    const CliDiffView *const view = &g_cli_diff_view;
    DiffViewSide *const older = &args->side[0];
    DiffViewSide *const newer = &args->side[1];
    switch (view->source)
    {
    case CLI_DIFF_VIEW_HEAD:
        (void)EMBED_CALL(read_side, DiffViewCtx, .side = older, .root = view->root, .path = view->path,
                         .file = CLI_DIFF_VIEW_HEAD);
        EMBED_CALL(file_side, DiffViewCtx, .side = newer, .root = view->root, .path = view->path);
        return 1;
    case CLI_DIFF_VIEW_COMMIT:
        EMBED_CALL(file_side, DiffViewCtx, .side = newer, .root = view->root, .path = view->path);
        return EMBED_CALL(read_side, DiffViewCtx, .side = older, .root = view->root, .path = view->path, .id = view->id,
                          .file = CLI_DIFF_VIEW_COMMIT, .err_msg = args->err_msg);
    case CLI_DIFF_VIEW_COMMITS:
        return EMBED_CALL(read_side, DiffViewCtx, .side = older, .root = view->root, .path = view->path,
                          .id = args->on ? view->id : view->other_id, .file = CLI_DIFF_VIEW_COMMIT,
                          .err_msg = args->err_msg) &&
               EMBED_CALL(read_side, DiffViewCtx, .side = newer, .root = view->root, .path = view->path,
                          .id = args->on ? view->other_id : view->id, .file = CLI_DIFF_VIEW_COMMIT,
                          .err_msg = args->err_msg);
    case CLI_DIFF_VIEW_PARENT:
        (void)EMBED_CALL(read_side, DiffViewCtx, .side = older, .root = view->root, .path = view->path, .id = view->id,
                         .file = CLI_DIFF_VIEW_PARENT);
        if (!EMBED_CALL(read_side, DiffViewCtx, .side = newer, .root = view->root, .path = view->path, .id = view->id,
                        .file = CLI_DIFF_VIEW_COMMIT))
        {
            newer->absent = 0;
            newer->text = "";
            newer->size = 0ULL;
        }
        return 1;
    case CLI_DIFF_VIEW_CLIPBOARD:
        EMBED_CALL(clipboard_side, DiffViewCtx, .side = older);
        EMBED_CALL(file_side, DiffViewCtx, .side = newer, .root = view->root, .path = view->path);
        return 1;
    case CLI_DIFF_VIEW_FILES:
        EMBED_CALL(file_side, DiffViewCtx, .side = older, .root = view->root, .path = view->path);
        EMBED_CALL(file_side, DiffViewCtx, .side = newer, .root = view->root, .path = view->other_path);
        return 1;
    default:
        EMBED_CALL(file_side, DiffViewCtx, .side = newer, .root = view->root, .path = view->path);
        return EMBED_CALL(read_side, DiffViewCtx, .side = older, .root = view->root, .path = view->path,
                          .file = CLI_DIFF_VIEW_SNAPSHOT, .err_msg = args->err_msg);
    }
}

// the two sides' cells of the read alone released and the files stored for the view alone let go
EMBED_INLINE void sides_released(const DiffViewCtx *args)
{
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        DiffViewSide *const side = &args->side[at];
        g_platform_guard->buf_release(side->scratch, g_diff_view_owner);
        side->scratch = NULL;
        if (side->own)
        {
            EMBED_CALL(editor_document.release, DocumentCfg, .key = side->key);
            side->own = 0;
        }
    }
}

// the two sides read and laid as lines into two cells of the read alone. The older goes into `lines[0]` from
// `cell_out[0]`, and the newer into `lines[1]` from `cell_out[1]`. The code sets the counts of the view's sides. 1, or
// 0 with why in `err_msg`
EMBED_INLINE int lines_positioned(const DiffViewCtx *args)
{
    DiffViewSide sides[2];
    memor.set(&(MemoriaCfg){.dst = sides, .val = 0, .bytes = sizeof(sides)});
    const int read = EMBED_CALL(sides_read, DiffViewCtx, .side = sides, .err_msg = args->err_msg, .on = args->on);
    int fits = read;
    for (unsigned int at = 0u; fits && (at < 2u); at += 1u)
    {
        fits = EMBED_CALL(side_positioned, DiffViewCtx, .side = &sides[at], .lines = &args->lines[at],
                          .cell_out = &args->cell_out[at]);
    }
    EMBED_CALL(sides_released, DiffViewCtx, .side = sides);
    if (read && !fits)
    {
        command_line_message_put(&(MessageCfg){.id = "diff-view-open.not-enough-memory-two",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){g_cli_diff_view.path},
                                               .count = 1u});
    }
    g_cli_diff_view.left.lines = args->lines[0].lines;
    g_cli_diff_view.left.used = args->lines[0].used;
    g_cli_diff_view.right.lines = args->lines[1].lines;
    g_cli_diff_view.right.used = args->lines[1].used;
    return fits;
}

// the two sides' lines `lines`, the older then the newer, written once into the view's lines cell, sized to the two.
// That is each side's starts and lengths, then its units. 1, or 0 where the cells cannot meet it
EMBED_INLINE int lines_stored(const DiffViewCtx *args)
{
    const Lines *const positioned = args->lines;
    const unsigned long long bytes = (16ULL * ((unsigned long long)positioned[0].lines + positioned[1].lines)) +
                                     (((2ULL * positioned[0].used) + 7ULL) & ~7ULL) +
                                     (((2ULL * positioned[1].used) + 7ULL) & ~7ULL) + 8ULL;
    g_cli_diff_view.lines_cell = g_platform_guard->movable_buf_alloc(bytes, g_diff_view_owner);
    if (g_cli_diff_view.lines_cell == NULL)
    {
        return 0;
    }
    unsigned long long at = 0ULL;
    EMBED_CALL(side_written, DiffViewCtx, .lines_read = &positioned[0], .side_out = &g_cli_diff_view.left,
               .offset = &at);
    EMBED_CALL(side_written, DiffViewCtx, .lines_read = &positioned[1], .side_out = &g_cli_diff_view.right,
               .offset = &at);
    return 1;
}

// the lines `lines_read` with white space set aside, into `lines` from a cell of the read alone, into `cell_out`. Each
// run of white space becomes one space, and none stays at a line's ends. 1, or 0 where the cells cannot meet it
EMBED_INLINE int lines_loosened(const DiffViewCtx *args)
{
    const Lines *const from = args->lines_read;
    Lines *const to = args->lines;
    *to = (Lines){0};
    unsigned char *const cell =
        g_platform_guard->temporary_buf_alloc((16ULL * from->lines) + (2ULL * from->used) + 8ULL, g_diff_view_owner);
    *args->cell_out = cell;
    if (cell == NULL)
    {
        return 0;
    }
    to->start = (unsigned long long *)(void *)cell;
    to->length = to->start + from->lines;
    to->unit = (unsigned short *)(void *)(to->length + from->lines);
    to->lines = from->lines;
    to->lines_max = from->lines;
    for (unsigned int line = 0u; line < from->lines; line += 1u)
    {
        to->start[line] = to->used;
        const unsigned short *const units = from->unit + from->start[line];
        int spaced = 0;
        for (unsigned long long at = 0ULL; at < from->length[line]; at += 1ULL)
        {
            const unsigned short unit = units[at];
            const int white = (unit == 0x20u) || (unit == 0x09u) || (unit == 0x0bu) || (unit == 0x0cu) ||
                              (unit == 0x0du) || (unit == 0xa0u);
            if (white)
            {
                spaced = to->used > to->start[line];
                continue;
            }
            if (spaced)
            {
                to->unit[to->used] = 0x20u;
                to->used += 1ULL;
                spaced = 0;
            }
            to->unit[to->used] = unit;
            to->used += 1ULL;
        }
        to->length[line] = to->used - to->start[line];
    }
    to->units_max = to->used;
    return 1;
}

// a change passed by the diff put after the changes found
static void hunk_found(const EachHunkCfg *args)
{
    DiffViewHunks *const found = args->context;
    if (found->hunks >= found->capacity)
    {
        return;
    }
    unsigned int *const hunk = found->hunk + (4u * found->hunks);
    hunk[0] = args->now_from;
    hunk[1] = args->now_to;
    hunk[2] = args->then_from;
    hunk[3] = args->then_to;
    found->hunks += 1u;
}

// the rows laid from the changes that `found` passed. The lines that both sides share stay level, and each change's
// lines go in pairs. Its first row goes among the changes' first rows, in a cell of the read alone. Then the code
// writes them once into the view's rows cell, sized to them. 1, or 0 where the cells cannot meet it
EMBED_INLINE int rows_positioned(const DiffViewCtx *args)
{
    const DiffViewHunks *const found = (const DiffViewHunks *)(const void *)args->lines_read;
    CliDiffView *const view = &g_cli_diff_view;
    if (found->hunks == 0u)
    {
        return 1;
    }
    unsigned int rows = 0u;
    unsigned int right = 0u;
    for (unsigned int at = 0u; at < found->hunks; at += 1u)
    {
        const unsigned int *const hunk = found->hunk + (4u * at);
        const unsigned int gone = hunk[3] - hunk[2];
        const unsigned int come = hunk[1] - hunk[0];
        rows += (hunk[0] - right) + ((gone > come) ? gone : come);
        right = hunk[1];
    }
    rows += view->right.lines - right;
    const unsigned int *const last = found->hunk + (4u * (found->hunks - 1u));
    const unsigned int left_after = last[3] + (view->right.lines - last[1]);
    rows += (view->left.lines > left_after) ? view->left.lines - left_after : 0u;
    const unsigned long long bytes = CLI_DIFF_VIEW_ROW_AT(rows) + (4ULL * found->hunks);
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(bytes, g_diff_view_owner);
    if (cell == NULL)
    {
        return 0;
    }
    CliDiffViewLaid *const row = (CliDiffViewLaid *)(void *)cell;
    unsigned int *const change_row = (unsigned int *)(void *)(cell + CLI_DIFF_VIEW_ROW_AT(rows));
    unsigned int positioned = 0u;
    unsigned int left = 0u;
    right = 0u;
    for (unsigned int at = 0u; at <= found->hunks; at += 1u)
    {
        const unsigned int *const hunk = (at < found->hunks) ? found->hunk + (4u * at) : NULL;
        const unsigned int to = (hunk != NULL) ? hunk[0] : view->right.lines;
        while (right < to)
        {
            row[positioned] = (CliDiffViewLaid){left, right, CLI_SAME, right};
            positioned += 1u;
            left += 1u;
            right += 1u;
        }
        if (hunk == NULL)
        {
            break;
        }
        change_row[at] = positioned;
        const unsigned int gone = hunk[3] - hunk[2];
        const unsigned int come = hunk[1] - hunk[0];
        for (unsigned int line = 0u; line < ((gone > come) ? gone : come); line += 1u)
        {
            const unsigned int from = (line < gone) ? left + line : CLI_DIFF_VIEW_NONE;
            const unsigned int into = (line < come) ? right + line : CLI_DIFF_VIEW_NONE;
            const unsigned int type = ((from != CLI_DIFF_VIEW_NONE) && (into != CLI_DIFF_VIEW_NONE)) ? CLI_CHANGED
                                      : (from == CLI_DIFF_VIEW_NONE) ? CLI_DIFF_VIEW_ADDED
                                                                     : CLI_DIFF_VIEW_REMOVED;
            row[positioned] = (CliDiffViewLaid){from, into, type, right + ((line < come) ? line : come)};
            positioned += 1u;
        }
        left += gone;
        right += come;
    }
    while ((left < view->left.lines) && (positioned < rows))
    {
        row[positioned] = (CliDiffViewLaid){left, CLI_DIFF_VIEW_NONE, CLI_DIFF_VIEW_REMOVED, right};
        positioned += 1u;
        left += 1u;
    }
    view->rows_cell = g_platform_guard->movable_buf_alloc(bytes, g_diff_view_owner);
    if (view->rows_cell != NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = view->rows_cell, .offset = 0ULL, .src = cell, .bytes = bytes});
        view->change_row_at = CLI_DIFF_VIEW_ROW_AT(rows);
        view->changes = found->hunks;
        view->rows = positioned;
    }
    g_platform_guard->buf_release(cell, g_diff_view_owner);
    return view->rows_cell != NULL;
}

// the two sides' lines `lines` compared, with white space set aside where the option is on, and the rows laid from the
// changes. 1, or 0 where the cells cannot meet it. Texts too far apart lay no row, and mark the view refused
EMBED_INLINE int compared(const DiffViewCtx *args)
{
    CliDiffView *const view = &g_cli_diff_view;
    const Lines *const positioned_lines = args->lines;
    Lines loose[2];
    unsigned char *cells[2] = {NULL, NULL};
    const int space = view->space && !view->structure;
    int ready = 1;
    if (space)
    {
        ready = EMBED_CALL(lines_loosened, DiffViewCtx, .lines_read = &positioned_lines[0], .lines = &loose[0],
                           .cell_out = &cells[0]) &&
                EMBED_CALL(lines_loosened, DiffViewCtx, .lines_read = &positioned_lines[1], .lines = &loose[1],
                           .cell_out = &cells[1]);
    }
    const unsigned long long capacity = (unsigned long long)view->left.lines + view->right.lines + 1ULL;
    DiffViewHunks found = {NULL, 0u, 0u};
    found.hunk = ready ? g_platform_guard->temporary_buf_alloc(16ULL * capacity, g_diff_view_owner) : NULL;
    // the changes of two texts are fewer than their lines and one, far inside an unsigned int
    found.capacity = (unsigned int)capacity;
    int positioned = 0;
    if (found.hunk != NULL)
    {
        const int changed = EMBED_CALL(
            document_out_then.line_changes, DocumentOutThenCfg, .then = space ? &loose[0] : &positioned_lines[0],
            .now = space ? &loose[1] : &positioned_lines[1], .each = hunk_found, .context = &found);
        view->refused = !changed;
        positioned =
            !changed || EMBED_CALL(rows_positioned, DiffViewCtx, .lines_read = (const Lines *)(const void *)&found);
    }
    g_platform_guard->buf_release(found.hunk, g_diff_view_owner);
    g_platform_guard->buf_release(cells[0], g_diff_view_owner);
    g_platform_guard->buf_release(cells[1], g_diff_view_owner);
    return positioned;
}

static int cli_diff_view_open_run(const CliDiffViewSourceErrMsgCfg *args)
{
    // the file: the one asked for, else the displayed view's
    const int displayed = editor_view_displayed();
    // the view displayed is among the views. The code copies its path out of the views table
    char displayed_path[PATH_MAX_LEN];
    const int displayed_named = (args->path == NULL) && (displayed >= 0) &&
                                view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = displayed_path});
    const char *const path = (args->path != NULL) ? args->path : (displayed_named ? displayed_path : NULL);
    if ((args->root == NULL) || (path == NULL) ||
        ((args->source == CLI_DIFF_VIEW_FILES) && (args->other_path == NULL)) ||
        (((args->source == CLI_DIFF_VIEW_COMMIT) || (args->source == CLI_DIFF_VIEW_COMMITS) ||
          (args->source == CLI_DIFF_VIEW_PARENT)) &&
         (args->id == NULL)) ||
        ((args->source == CLI_DIFF_VIEW_COMMITS) && (args->other_id == NULL)))
    {
        mmgr_line_put(args->err_msg, command_line_message("diff-view-open.open-file-compare"));
        EMBED_CALL(view_released, DiffViewCtx, .on = 0);
        return 0;
    }
    // which of two commits is the older
    const int on = (args->source != CLI_DIFF_VIEW_COMMITS) ||
                   EMBED_CALL(commit_older, DiffViewCtx, .root = args->root, .id = args->id, .other = args->other_id);
    char *const scratch = g_platform_guard->temporary_buf_alloc(DIFF_VIEW_SENTENCE_MAX, g_diff_view_owner);
    if (scratch == NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("diff-view-open.not-enough-memory-sentences"));
        return 0;
    }
    VerbaLinea sentences = {scratch, DIFF_VIEW_SENTENCE_MAX, 0ULL};
    EMBED_CALL(sentences_written, DiffViewCtx, .source = args, .path = path, .out = &sentences, .on = on);
    const int copied = mmgr_line_ok(&sentences) &&
                       EMBED_CALL(sources_copied, DiffViewCtx, .source = args, .path = path, .out = &sentences);
    g_platform_guard->buf_release(scratch, g_diff_view_owner);
    // the two sides' lines in cells of this call, compared, then retained in the view's lines cell
    Lines positioned[2];
    memor.set(&(MemoriaCfg){.dst = positioned, .val = 0, .bytes = sizeof(positioned)});
    unsigned char *cells[2] = {NULL, NULL};
    const int opened = copied &&
                       EMBED_CALL(lines_positioned, DiffViewCtx, .err_msg = args->err_msg, .on = on,
                                  .lines = positioned, .cell_out = cells) &&
                       EMBED_CALL(compared, DiffViewCtx, .on = on, .lines = positioned) &&
                       EMBED_CALL(lines_stored, DiffViewCtx, .lines = positioned);
    g_platform_guard->buf_release(cells[0], g_diff_view_owner);
    g_platform_guard->buf_release(cells[1], g_diff_view_owner);
    if (!opened)
    {
        if (copied && (args->err_msg->at == 0ULL))
        {
            command_line_message_put(&(MessageCfg){.id = "diff-view-open.not-enough-memory-changes",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"path"},
                                                   .values = (const char *const[]){g_cli_diff_view.path},
                                                   .count = 1u});
        }
        EMBED_CALL(view_released, DiffViewCtx, .on = 0);
        return 0;
    }
    // a file the last commit does not contain has no line on the left, and the sides sentence for such a file
    if ((g_cli_diff_view.source == CLI_DIFF_VIEW_HEAD) && (g_cli_diff_view.left.lines == 0u))
    {
        g_cli_diff_view.sides_length = EMBED_CALL(text_retained, DiffViewCtx, .dst = g_cli_diff_view.sides,
                                                  .capacity = sizeof(g_cli_diff_view.sides),
                                                  .path = command_line_message("diff-view-open.not-in-last-commit"));
    }
    g_cli_diff_view.open = 1;
    g_cli_diff_view.change_at = 0u;
    cli_diff_view_where_written(&(CliDiffViewAtRowLengthCfg){.at = 0u});
    return 1;
}

// One cli_diff_view_open as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDiffViewSourceErrMsgCfg *args;
    int out;
} CliDiffViewOpenJob;

static void cli_diff_view_open_job(void *context)
{
    CliDiffViewOpenJob *const job = context;
    job->out = cli_diff_view_open_run(job->args);
}

int cli_diff_view_open(const CliDiffViewSourceErrMsgCfg *args)
{
    CliDiffViewOpenJob job = {args, 0};
    cli_diff_view_jobs_run(cli_diff_view_open_job, &job);
    return job.out;
}

static void cli_diff_view_close_run(const CliDiffViewSourceErrMsgCfg *args)
{
    (void)args;
    EMBED_CALL(view_released, DiffViewCtx, .on = 0);
}

// One cli_diff_view_close as a job: what the caller asks
typedef struct
{
    const CliDiffViewSourceErrMsgCfg *args;
} CliDiffViewCloseJob;

static void cli_diff_view_close_job(void *context)
{
    const CliDiffViewCloseJob *const job = context;
    cli_diff_view_close_run(job->args);
}

void cli_diff_view_close(const CliDiffViewSourceErrMsgCfg *args)
{
    CliDiffViewCloseJob job = {args};
    cli_diff_view_jobs_run(cli_diff_view_close_job, &job);
}
