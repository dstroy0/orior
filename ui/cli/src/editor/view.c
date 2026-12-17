// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view.c: the editor's view of a stored text. One cell holds the views, which only a job of the views reads and
// writes. This file holds the views' records, and opens, closes and lists the views. The other view_*.c files
// hold the rest of the view, and view_internal.h holds what they share.
//
// A view reads the text's lines in jobs of the documents, and edits it through cli_document_edit, one edit a time.
// Each edit goes into a step with the text it took out. Thus an undo of the step writes that text back over what
// it put in.
#include "view_internal.h"

// The views table: CLI_VIEWS records in one movable cell, taken once as the first view opens. A read copies a record
// by value into a copy that carries its place. The work goes through a pointer, and a write puts the copy back where
// the work changes it. A copy goes back before a call that reaches the table under the same key, and reads again
// after it
const CarcerMovableEntry *g_views;

// The jobs of the views, on a claim and job ring of their own
static CliJobRing s_view_jobs = CLI_JOB_RING_INIT(s_view_jobs);

// `run` with `context` run as one job of the views
void cli_view_run(void (*run)(void *context), void *context)
{
    cli_job_ring_run(&s_view_jobs, run, context);
}
// the place of the view displayed, of the one displayed before it and of the one in the second split, each -1 for none
static int s_displayed = -1;
static int s_last = -1;
static int s_beside = -1;
// whether the frames carry sticky rows
int g_view_sticky = 1;
// whether the cursor goes past its line's end
int g_view_past_ends = 0;
// whether a line of a comment alone leaves the view
int g_view_comments_hidden = 0;
// whether a line wider than the view takes more than one row
int g_view_word_wrap = 0;
// what watches the views, NULL for none
const CliViewWatcher *g_view_watcher;

// A view's lists live in movable cells, which the mover sorts down. A read copies a record by value, and a write puts
// it back. `count` records of `size` bytes copied from `cell` into a temporary cell, NULL where there are none or no
// cell is there. The caller gives the copy back
void *view_cell_copy(const ViewCtx *args)
{
    if ((args->entry == NULL) || (args->count == 0ULL))
    {
        return NULL;
    }
    void *const copy = g_platform_guard->temporary_buf_alloc(args->count * args->size, g_cli_views_owner);
    if (copy != NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->entry, .dst = copy, .bytes = args->count * args->size});
    }
    return copy;
}

// a list's cell taken once at its max, `bytes`, where none is: 1, or 0 where no cell is there to take
int view_cell_taken(const CarcerMovableEntry **cell, unsigned long long bytes)
{
    if (*cell == NULL)
    {
        *cell = g_platform_guard->movable_buf_alloc(bytes, g_cli_views_owner);
    }
    return *cell != NULL;
}

// whether the record at `at` holds an open view
int view_record_used(const ViewCtx *args)
{
    int used = 0;
    if ((g_views != NULL) && (args->at_u32 < CLI_VIEWS))
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = g_views,
            .offset = ((unsigned long long)args->at_u32 * sizeof(CliView)) + offsetof(CliView, used),
            .dst = &used,
            .bytes = sizeof(used)});
    }
    return used;
}

// how many records hold an open view: the view fills the records from the first with no gap
static unsigned int view_records_count(void)
{
    unsigned int count = 0u;
    while ((count < CLI_VIEWS) && EMBED_CALL(view_record_used, ViewCtx, .at_u32 = count))
    {
        count += 1u;
    }
    return count;
}

// whether the record at `at` holds a view with a file's path, one of the window's tabs. A view opened with no path is
// a pane's own, a terminal tab's or a notebook cell's, and is among no tabs
static int view_record_tab(const ViewCtx *args)
{
    char first = 0;
    if (!EMBED_CALL(view_record_used, ViewCtx, .at_u32 = args->at_u32))
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_views,
                            .offset = ((unsigned long long)args->at_u32 * sizeof(CliView)) + offsetof(CliView, path),
                            .dst = &first,
                            .bytes = sizeof(first)});
    return first != 0;
}

// the place of the tab at `tab` among the tabs in the order their views opened, CLI_VIEWS past them
static unsigned int view_tab_place(const ViewCtx *args)
{
    unsigned int passed = 0u;
    for (unsigned int at = 0u; at < CLI_VIEWS; at += 1u)
    {
        if (EMBED_CALL(view_record_tab, ViewCtx, .at_u32 = at))
        {
            if (passed == args->tab)
            {
                return at;
            }
            passed += 1u;
        }
    }
    return CLI_VIEWS;
}

// the tab the record at `place` is as, -1 for no place or a record no tab is as
static int view_tab_at(const ViewCtx *args)
{
    if ((args->index < 0) || !EMBED_CALL(view_record_tab, ViewCtx, .at_u32 = (unsigned int)args->index))
    {
        return -1;
    }
    int tab = 0;
    for (unsigned int at = 0u; at < (unsigned int)args->index; at += 1u)
    {
        tab += EMBED_CALL(view_record_tab, ViewCtx, .at_u32 = at) ? 1 : 0;
    }
    return tab;
}

// the key of the view at `at` into `key_out`, sized for CLI_NAME_MAX_LEN: 1, or 0 where no view is there
static int view_record_key(const ViewCtx *args)
{
    if (!EMBED_CALL(view_record_used, ViewCtx, .at_u32 = args->at_u32))
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_views,
                            .offset = ((unsigned long long)args->at_u32 * sizeof(CliView)) + offsetof(CliView, key),
                            .dst = args->key_out,
                            .bytes = CLI_NAME_MAX_LEN});
    return 1;
}

// A kept edit's text put in, where `put` is 1, else the text it took out, copied with its zero into a temporary cell.
// Returns the cell, or NULL where no cell is there to take. The caller gives it back
char *view_edit_text_copy(const ViewCtx *args)
{
    const unsigned long long length = args->put ? args->retained->append_length : args->retained->consumed_length;
    const unsigned long long offset =
        sizeof(*args->retained) + (args->put ? 0ULL : args->retained->append_length + 1ULL);
    char *const copy = g_platform_guard->temporary_buf_alloc(length + 1ULL, g_cli_views_owner);
    if (copy != NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->entry, .offset = offset, .dst = copy, .bytes = length + 1ULL});
    }
    return copy;
}

// the edits of the step at `at` given back, their cells released from the first to the last; a save point among them
// goes
void view_step_edits_released(const ViewCtx *args)
{
    CliViewStep step = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = args->view->step,
                            .offset = (unsigned long long)args->at_u32 * sizeof(step),
                            .dst = &step,
                            .bytes = sizeof(step)});
    for (const CarcerMovableEntry *edit = step.first; edit != NULL;)
    {
        CliViewEditRetained retained = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = edit, .offset = 0ULL, .dst = &retained, .bytes = sizeof(retained)});
        args->view->save_point_lost = args->view->save_point_lost || (edit == args->view->save_point);
        (void)g_platform_guard->movable_buf_release(edit, g_cli_views_owner);
        edit = retained.after;
    }
    (void)g_platform_guard->movable_buf_release(step.cursors, g_cli_views_owner);
}

// a view's cells given back as it closes or opens anew: its steps, folds, query, replace text and matches, and its line
// cell
static void view_cells_released(const ViewCtx *args)
{
    (void)g_platform_guard->movable_buf_release(args->view->step, g_cli_views_owner);
    (void)g_platform_guard->movable_buf_release(args->view->fold, g_cli_views_owner);
    (void)g_platform_guard->movable_buf_release(args->view->find_query, g_cli_views_owner);
    (void)g_platform_guard->movable_buf_release(args->view->replace_text, g_cli_views_owner);
    (void)g_platform_guard->movable_buf_release(args->view->match, g_cli_views_owner);
    (void)g_platform_guard->movable_buf_release(args->view->line_units, g_cli_views_owner);
    (void)g_platform_guard->movable_buf_release(args->view->column_width, g_cli_views_owner);
    (void)g_platform_guard->movable_buf_release(args->view->column_set, g_cli_views_owner);
    (void)g_platform_guard->movable_buf_release(args->view->frame, g_cli_views_owner);
    (void)g_platform_guard->movable_buf_release(args->view->others, g_cli_views_owner);
    args->view->others = NULL;
    args->view->others_count = 0u;
    args->view->frame = NULL;
    args->view->frame_bytes = 0ULL;
    args->view->frame_capacity = 0ULL;
}

// The units of the line read last copied into a temporary cell with a zero unit after them, NULL where no cell is
// there. The caller gives the copy back
unsigned short *view_units_copy(const ViewCtx *args)
{
    unsigned short *const copy =
        g_platform_guard->temporary_buf_alloc((args->view_read->line_length + 1ULL) * sizeof(*copy), g_cli_views_owner);
    if (copy == NULL)
    {
        return NULL;
    }
    if (args->view_read->line_length != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = args->view_read->line_units, .dst = copy, .bytes = args->view_read->line_length * sizeof(*copy)});
    }
    copy[args->view_read->line_length] = 0u;
    return copy;
}

// the place of the view open under `key`, or CLI_VIEWS where none is
EMBED_INLINE unsigned int view_place_of(const ViewCtx *args)
{
    char key[CLI_NAME_MAX_LEN];
    for (unsigned int at = 0u; (g_views != NULL) && (args->key != NULL) && (at < CLI_VIEWS); at += 1u)
    {
        if (EMBED_CALL(view_record_key, ViewCtx, .at_u32 = at, .key_out = key) &&
            cellul.eq(&(CatenaFinitaCfg){.src = key, .other = args->key, .cap = CLI_NAME_MAX_LEN}))
        {
            return at;
        }
    }
    return CLI_VIEWS;
}

// the view open under `key` read into `copy`: the copy, or NULL where none is open under it
CliView *view_get(const ViewCtx *args)
{
    const unsigned int at = EMBED_CALL(view_place_of, ViewCtx, .key = args->key);
    if (at == CLI_VIEWS)
    {
        return NULL;
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_views,
                                                                 .offset = (unsigned long long)at * sizeof(CliView),
                                                                 .dst = args->copy,
                                                                 .bytes = sizeof(CliView)});
    args->copy->place = at;
    return args->copy;
}

// whether a key's own name is `required`
int view_by_name(const ViewCtx *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = args->required, .cap = 64ULL});
}

void view_steps_cut(const ViewCtx *args)
{
    for (unsigned int at = args->from_u32; at < args->view->steps; at += 1u)
    {
        EMBED_CALL(view_step_edits_released, ViewCtx, .view = args->view, .at_u32 = at);
    }
    args->view->steps = (args->from_u32 < args->view->steps) ? args->from_u32 : args->view->steps;
    args->view->done = (args->view->done < args->view->steps) ? args->view->done : args->view->steps;
}

// A language's plugin sought among the plugins: its id, and the view that gets its pairs, quotes and pattern
typedef struct
{
    const char *id;
    CliView *view;
} CliViewPluginNeedle;

// the first character of the string node `node` as a unit, 0 where the node is no string or it is empty
EMBED_INLINE unsigned int view_character_get(const ViewCtx *args)
{
    const CliJson *json = args->json;
    unsigned int node = args->node;
    unsigned long long length = 0ULL;
    const char *const text = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                        .json_read = json, .node = node, .length_pointer = &length);
    unsigned long long consumed = 0ULL;
    return ((text != NULL) && (length != 0ULL)) ? EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = text,
                                                             .size = length, .at = 0ULL, .length = &consumed)
                                                : 0u;
}

// a comment's mark read off the string at `node` of the plugin's tree into `mark`, sized for `capacity`, empty where
// none
EMBED_INLINE void view_comment_read(const ViewCtx *args)
{
    const CliJson *json = args->json;
    unsigned int node = args->node;
    unsigned long long length = 0ULL;
    const char *const text = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                        .json_read = json, .node = node, .length_pointer = &length);
    VerbaLinea line = {args->mark, args->capacity, 0ULL};
    mmgr_line_put_n(&line, (text != NULL) ? text : "", (text != NULL) ? length : 0ULL);
    if (mmgr_line_finish(&line) == 0ULL)
    {
        args->mark[0] = '\0';
    }
}

// The brackets a language pairs, the array at `node` of the plugin's `json`, each two characters, an opener and its
// closer. They go among the view's, and the round, square and curly brackets go where the plugin gives none
EMBED_INLINE void view_pairs_read(const ViewCtx *args)
{
    CliView *const view = args->view;
    const CliJson *const json = args->json;
    view->pairs = 0u;
    if (!EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json, .node = args->node,
                    .type = CFG_JSON_ARRAY))
    {
        view->pair_open[0] = '(';
        view->pair_close[0] = ')';
        view->pair_open[1] = '[';
        view->pair_close[1] = ']';
        view->pair_open[2] = '{';
        view->pair_close[2] = '}';
        view->pairs = 3u;
        return;
    }
    for (unsigned int at = 0u; (at < json->node[args->node].count) && (view->pairs < CLI_VIEW_PAIRS); at += 1u)
    {
        unsigned long long length = 0ULL;
        const char *const text =
            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                          .json_read = json, .array = args->node, .index = at),
                       .length_pointer = &length);
        unsigned long long consumed = 0ULL;
        const unsigned int open = ((text != NULL) && (length != 0ULL))
                                      ? EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = text, .size = length,
                                                   .at = 0ULL, .length = &consumed)
                                      : 0u;
        const unsigned int close = ((open != 0u) && (consumed < length))
                                       ? EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = text, .size = length,
                                                    .at = consumed, .length = &consumed)
                                       : 0u;
        if ((open != 0u) && (close != 0u))
        {
            view->pair_open[view->pairs] = open;
            view->pair_close[view->pairs] = close;
            view->pairs += 1u;
        }
    }
}

// The table's characters read from the plugin's `delimiters`, the object at `node` of its `json`. They come from the
// member the view's file extension names in lower case. The first character separates a line into fields, and the
// second encloses a field. Both are 0 where the object has no member for the extension
EMBED_INLINE void view_table_read(const ViewCtx *args)
{
    CliView *const view = args->view;
    view->table = 0u;
    view->table_quote = 0u;
    const char *const path = view->path;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_PATH_MAX_LEN});
    const unsigned long long name = EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = path,
                                               .at = length, .set = "/\\");
    const unsigned long long dot =
        EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = path, .at = length, .set = ".");
    if ((dot <= name) || (dot >= length))
    {
        return;
    }
    char extension[CLI_NAME_MAX_LEN];
    (void)EMBED_CALL(cli_text_out_capacity.lowered_into, CliTextOutCapacityCfg, .text = path + dot,
                     .out_capacity = extension, .capacity = sizeof(extension));
    const unsigned int member = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                           .json_read = args->json, .object = args->node, .name = extension);
    unsigned long long characters = 0ULL;
    const char *const text = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                        .json_read = args->json, .node = member, .length_pointer = &characters);
    if ((text == NULL) || (characters == 0ULL))
    {
        return;
    }
    unsigned long long consumed = 0ULL;
    view->table = EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = text, .size = characters, .at = 0ULL,
                             .length = &consumed);
    view->table_quote = (consumed < characters) ? EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = text,
                                                             .size = characters, .at = consumed, .length = &consumed)
                                                : 0u;
}

// the node of the view's plugin's tree that the dotted key `key` reaches, CLI_JSON_NONE where it reaches none
EMBED_INLINE unsigned int view_setting(const CliPlugin *plugin, const char *key)
{
    return EMBED_CALL(cli_plugins_setting_table.setting, CliPluginsSettingCfg, .json = plugin->json,
                      .node = plugin->root, .key = key);
}

// The pairs, quotes and pattern of the plugin read into the view, from the settings the plugins module keeps for it.
// Where the plugin names none, the defaults apply: the brackets, the two quotes, and the pattern of an opener at a
// line's end
static void view_plugin_read(const CliEachPluginCfg *args)
{
    CliViewPluginNeedle *const needle = args->context;
    CliView *const view = needle->view;
    const CliPlugin *const plugin = args->plugin;
    if (plugin->json == NULL)
    {
        return;
    }
    const CliJson *const json = plugin->json;
    const unsigned int pairs = view_setting(plugin, "pairs");
    const unsigned int quotes = view_setting(plugin, "quotes");
    const unsigned int after = view_setting(plugin, "indentAfter");
    EMBED_CALL(view_comment_read, ViewCtx, .mark = view->comment_line, .capacity = sizeof(view->comment_line),
               .json = json, .node = view_setting(plugin, "comments.line"));
    EMBED_CALL(view_comment_read, ViewCtx, .mark = view->comment_open, .capacity = sizeof(view->comment_open),
               .json = json, .node = view_setting(plugin, "comments.block.0"));
    EMBED_CALL(view_comment_read, ViewCtx, .mark = view->comment_close, .capacity = sizeof(view->comment_close),
               .json = json, .node = view_setting(plugin, "comments.block.1"));
    view->quotes = 0u;
    EMBED_CALL(view_pairs_read, ViewCtx, .view = view, .json = json, .node = pairs);
    EMBED_CALL(view_table_read, ViewCtx, .view = view, .json = json, .node = view_setting(plugin, "delimiters"));
    if (EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json, .node = quotes,
                   .type = CFG_JSON_ARRAY))
    {
        for (unsigned int at = 0u; (at < json->node[quotes].count) && (view->quotes < CLI_VIEW_QUOTES); at += 1u)
        {
            const unsigned int quote =
                EMBED_CALL(view_character_get, ViewCtx, .json = json,
                           .node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                              .json_read = json, .array = quotes, .index = at));
            if (quote != 0u)
            {
                view->quote[view->quotes] = quote;
                view->quotes += 1u;
            }
        }
    }
    else
    {
        view->quote[0] = '"';
        view->quote[1] = '\'';
        view->quotes = 2u;
    }
    VerbaLinea pattern = {view->indent_after, sizeof(view->indent_after), 0ULL};
    unsigned long long length = 0ULL;
    const char *const text = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                        .json_read = json, .node = after, .length_pointer = &length);
    if (text != NULL)
    {
        mmgr_line_put_n(&pattern, text, length);
    }
    else
    {
        mmgr_line_put(&pattern, "[{[(]\\s*$");
    }
    if (mmgr_line_finish(&pattern) == 0ULL)
    {
        view->indent_after[0] = '\0';
    }
}

// the view's language read off the plugin the file at its path opens as; none where no plugin does
EMBED_INLINE void view_language_read(const ViewCtx *args)
{
    char id[CLI_NAME_MAX_LEN];
    const int named = EMBED_CALL(cli_plugins_languages_path.language_for, CliPluginsLanguagesPathCfg,
                                 .path = args->view->path, .id_out = id);
    if (named)
    {
        CliViewPluginNeedle needle = {id, args->view};
        (void)EMBED_CALL(cli_plugins_settings_of_table.of, CliPluginsSettingsOfCfg, .id = id, .each = view_plugin_read,
                         .context = &needle);
    }
}

static int cli_view_open_run(const CliViewCfg *args)
{
    const char *key = args->key;
    const char *path = args->path;
    CliDocumentMarks marks;
    if (!cli_document_marks(key, &marks))
    {
        return 0;
    }
    const int paged = marks.paged;
    // the table taken once at its max as the first view opens, each record zero
    if (g_views == NULL)
    {
        CliView zero;
        memor.set(&(MemoriaCfg){.dst = &zero, .val = 0, .bytes = sizeof(zero)});
        if (!view_cell_taken(&g_views, CLI_VIEWS * sizeof(zero)))
        {
            return 0;
        }
        for (unsigned int at = 0u; at < CLI_VIEWS; at += 1u)
        {
            zero.place = at;
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = g_views,
                                    .offset = (unsigned long long)(&zero)->place * sizeof(CliView),
                                    .src = &zero,
                                    .bytes = sizeof(CliView)});
        }
    }
    CliView copy;
    CliView *view = EMBED_CALL(view_get, ViewCtx, .key = key, .copy = &copy);
    unsigned int place = CLI_VIEWS;
    if (view != NULL)
    {
        EMBED_CALL(view_steps_cut, ViewCtx, .view = view, .from_u32 = 0u);
        EMBED_CALL(view_cells_released, ViewCtx, .view = view);
        place = view->place;
    }
    else
    {
        for (unsigned int at = 0u; (place == CLI_VIEWS) && (at < CLI_VIEWS); at += 1u)
        {
            place = EMBED_CALL(view_record_used, ViewCtx, .at_u32 = at) ? CLI_VIEWS : at;
        }
    }
    if (place == CLI_VIEWS)
    {
        return 0;
    }
    view = &copy;
    memor.set(&(MemoriaCfg){.dst = view, .val = 0, .bytes = sizeof(*view)});
    view->place = place;
    view->used = 1;
    VerbaLinea named = {view->key, sizeof(view->key), 0ULL};
    mmgr_line_put(&named, key);
    (void)mmgr_line_finish(&named);
    VerbaLinea pathed = {view->path, sizeof(view->path), 0ULL};
    mmgr_line_put(&pathed, path);
    (void)mmgr_line_finish(&pathed);
    view->rows = 1u;
    view->paged = paged;
    EMBED_CALL(cli_editorconfig.indent, CliEditorconfigCfg, .path = path, .indent = &view->indent);
    EMBED_CALL(view_language_read, ViewCtx, .view = view);
    EMBED_CALL(view_column_measure_all, ViewCtx, .view = view);
    // the record is in the table before the watcher reads the views
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = g_views,
                            .offset = (unsigned long long)view->place * sizeof(CliView),
                            .src = view,
                            .bytes = sizeof(CliView)});
    if ((g_view_watcher != NULL) && (g_view_watcher->opened != NULL))
    {
        g_view_watcher->opened(view->key, view->path);
    }
    return 1;
}

// One call of cli_view_open as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewCfg *args;
    int result;
} CliViewsJobViewOpen;

// the job of cli_view_open, run by the thread that holds the claim of the views
static void cli_view_open_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewOpen *const call = (CliViewsJobViewOpen *)context;
    call->result = cli_view_open_run(call->args);
}

int cli_view_open(const CliViewCfg *args)
{
    CliViewsJobViewOpen call = {args, 0};
    cli_view_run(cli_view_open_job, &call);
    return call.result;
}

void cli_view_watch(const CliViewAtCfg *args)
{
    g_view_watcher = args->watcher;
}

// On the view thread: every answer the pair workers pushed popped and its cell given back (view_pair_answers_taken)

static void cli_view_close_run(const CliViewCfg *args)
{
    // An answer of a pair ask that landed before the close holds a cell of the views' owner until a take of it. A
    // closed document leaves none behind
    view_pair_answers_taken();
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if ((view != NULL) && (g_view_watcher != NULL) && (g_view_watcher->closing != NULL))
    {
        g_view_watcher->closing(view->key);
    }
    if (view != NULL)
    {
        EMBED_CALL(cli_vim_view.close, CliVimCfg, .key = view->key);
        EMBED_CALL(view_steps_cut, ViewCtx, .view = view, .from_u32 = 0u);
        EMBED_CALL(view_cells_released, ViewCtx, .view = view);
        // The views after it move up a place, and the table stays in the order the views opened. A view's place is far
        // inside what an int counts
        const int closed = (int)view->place;
        const unsigned int count = view_records_count();
        for (unsigned int at = (unsigned int)closed + 1u; at < count; at += 1u)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = g_views,
                                    .offset = (unsigned long long)at * sizeof(CliView),
                                    .dst = &copy,
                                    .bytes = sizeof(CliView)});
            (&copy)->place = at;
            copy.place = at - 1u;
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = g_views,
                                    .offset = (unsigned long long)(&copy)->place * sizeof(CliView),
                                    .src = &copy,
                                    .bytes = sizeof(CliView)});
        }
        memor.set(&(MemoriaCfg){.dst = &copy, .val = 0, .bytes = sizeof(copy)});
        copy.place = count - 1u;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = g_views,
                                .offset = (unsigned long long)(&copy)->place * sizeof(CliView),
                                .src = &copy,
                                .bytes = sizeof(CliView)});
        s_last = (s_last == closed) ? -1 : (s_last - ((s_last > closed) ? 1 : 0));
        s_beside = (s_beside == closed) ? -1 : (s_beside - ((s_beside > closed) ? 1 : 0));
        if ((s_displayed == closed) && (s_beside >= 0))
        {
            // the view of the second split takes the keys, and the split shuts
            s_displayed = s_beside;
            s_beside = -1;
        }
        else if (s_displayed == closed)
        {
            // the view beside it displayed, the one after it where there is one
            s_displayed = (closed < (int)count - 1) ? closed : (closed - 1);
        }
        else
        {
            s_displayed -= (s_displayed > closed) ? 1 : 0;
        }
    }
}

// One call of cli_view_close as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewCfg *args;
} CliViewsJobViewClose;

// the job of cli_view_close, run by the thread that holds the claim of the views
static void cli_view_close_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliViewsJobViewClose *const call = (const CliViewsJobViewClose *)context;
    cli_view_close_run(call->args);
}

void cli_view_close(const CliViewCfg *args)
{
    CliViewsJobViewClose call = {args};
    cli_view_run(cli_view_close_job, &call);
}

static unsigned int cli_view_count_run(void)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < CLI_VIEWS; at += 1u)
    {
        count += EMBED_CALL(view_record_tab, ViewCtx, .at_u32 = at) ? 1u : 0u;
    }
    return count;
}

// One call of cli_view_count as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    unsigned int result;
} CliViewsJobViewCount;

// the job of cli_view_count, run by the thread that holds the claim of the views
static void cli_view_count_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewCount *const call = (CliViewsJobViewCount *)context;
    call->result = cli_view_count_run();
}

unsigned int cli_view_count(void)
{
    CliViewsJobViewCount call = {0};
    cli_view_run(cli_view_count_job, &call);
    return call.result;
}

static int cli_view_key_run(const CliViewAtCfg *args)
{
    return EMBED_CALL(view_record_key, ViewCtx, .at_u32 = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->at),
                      .key_out = args->key_out);
}

// One call of cli_view_key as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewAtCfg *args;
    int result;
} CliViewsJobViewKey;

// the job of cli_view_key, run by the thread that holds the claim of the views
static void cli_view_key_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewKey *const call = (CliViewsJobViewKey *)context;
    call->result = cli_view_key_run(call->args);
}

int cli_view_key(const CliViewAtCfg *args)
{
    CliViewsJobViewKey call = {args, 0};
    cli_view_run(cli_view_key_job, &call);
    return call.result;
}

int cli_view_path_at(const CliViewAtCfg *args)
{
    const unsigned int place = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->at);
    if (place == CLI_VIEWS)
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_views,
                            .offset = ((unsigned long long)place * sizeof(CliView)) + offsetof(CliView, path),
                            .dst = args->path_out,
                            .bytes = CLI_PATH_MAX_LEN});
    return 1;
}

static const char *cli_view_name_at_run(const CliViewAtCfg *args)
{
    if (!cli_view_path_at(&(CliViewAtCfg){.at = args->at, .path_out = args->path_out}))
    {
        return NULL;
    }
    return args->path_out +
           EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = args->path_out,
                      .at = cellul.len(&(CatenaFinitaCfg){.src = args->path_out, .cap = CLI_PATH_MAX_LEN}),
                      .set = "/\\");
}

// One call of cli_view_name_at as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewAtCfg *args;
    const char *result;
} CliViewsJobViewNameAt;

// the job of cli_view_name_at, run by the thread that holds the claim of the views
static void cli_view_name_at_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewNameAt *const call = (CliViewsJobViewNameAt *)context;
    call->result = cli_view_name_at_run(call->args);
}

const char *cli_view_name_at(const CliViewAtCfg *args)
{
    CliViewsJobViewNameAt call = {args, NULL};
    cli_view_run(cli_view_name_at_job, &call);
    return call.result;
}

static int cli_view_displayed_run(void)
{
    return EMBED_CALL(view_tab_at, ViewCtx, .index = s_displayed);
}

// One call of cli_view_displayed as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    int result;
} CliViewsJobViewDisplayed;

// the job of cli_view_displayed, run by the thread that holds the claim of the views
static void cli_view_displayed_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewDisplayed *const call = (CliViewsJobViewDisplayed *)context;
    call->result = cli_view_displayed_run();
}

int cli_view_displayed(void)
{
    CliViewsJobViewDisplayed call = {-1};
    cli_view_run(cli_view_displayed_job, &call);
    return call.result;
}

static int cli_view_last_run(void)
{
    return EMBED_CALL(view_tab_at, ViewCtx, .index = s_last);
}

// One call of cli_view_last as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    int result;
} CliViewsJobViewLast;

// the job of cli_view_last, run by the thread that holds the claim of the views
static void cli_view_last_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewLast *const call = (CliViewsJobViewLast *)context;
    call->result = cli_view_last_run();
}

int cli_view_last(void)
{
    CliViewsJobViewLast call = {-1};
    cli_view_run(cli_view_last_job, &call);
    return call.result;
}

static void cli_view_show_run(const CliViewAtCfg *args)
{
    const unsigned int place = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->at);
    if (place != CLI_VIEWS)
    {
        // A view's place is far inside what an int counts. The view of the second split, shown, trades places with
        // the one on display, and the keys go to its split
        s_last = ((s_displayed >= 0) && (s_displayed != (int)place)) ? s_displayed : s_last;
        s_beside = ((s_beside == (int)place) && (s_displayed >= 0)) ? s_displayed : s_beside;
        s_displayed = (int)place;
    }
}

// One call of cli_view_show as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewAtCfg *args;
} CliViewsJobViewShow;

// the job of cli_view_show, run by the thread that holds the claim of the views
static void cli_view_show_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliViewsJobViewShow *const call = (const CliViewsJobViewShow *)context;
    cli_view_show_run(call->args);
}

void cli_view_show(const CliViewAtCfg *args)
{
    CliViewsJobViewShow call = {args};
    cli_view_run(cli_view_show_job, &call);
}

static int cli_view_beside_run(void)
{
    return EMBED_CALL(view_tab_at, ViewCtx, .index = s_beside);
}

// the job of cli_view_beside, run by the thread that holds the claim of the views
static void cli_view_beside_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs. It is the result, as for cli_view_displayed
    CliViewsJobViewDisplayed *const call = (CliViewsJobViewDisplayed *)context;
    call->result = cli_view_beside_run();
}

int cli_view_beside(void)
{
    CliViewsJobViewDisplayed call = {-1};
    cli_view_run(cli_view_beside_job, &call);
    return call.result;
}

static void cli_view_beside_show_run(const CliViewAtCfg *args)
{
    const unsigned int place = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->at);
    // a view's place is far inside what an int counts
    s_beside = (place != CLI_VIEWS) ? (int)place : s_beside;
}

// the job of cli_view_beside_show, run by the thread that holds the claim of the views
static void cli_view_beside_show_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs, of the arguments of cli_view_show
    const CliViewsJobViewShow *const call = (const CliViewsJobViewShow *)context;
    cli_view_beside_show_run(call->args);
}

void cli_view_beside_show(const CliViewAtCfg *args)
{
    CliViewsJobViewShow call = {args};
    cli_view_run(cli_view_beside_show_job, &call);
}

// the job of cli_view_beside_close, run by the thread that holds the claim of the views
static void cli_view_beside_close_job(void *context)
{
    (void)context;
    s_beside = -1;
}

void cli_view_beside_close(void)
{
    cli_view_run(cli_view_beside_close_job, NULL);
}

// the job of cli_view_beside_swap, run by the thread that holds the claim of the views. The trade needs a view in
// each split
static void cli_view_beside_swap_job(void *context)
{
    (void)context;
    if ((s_beside >= 0) && (s_displayed >= 0))
    {
        const int displayed = s_displayed;
        s_last = (s_beside != displayed) ? displayed : s_last;
        s_displayed = s_beside;
        s_beside = displayed;
    }
}

void cli_view_beside_swap(void)
{
    cli_view_run(cli_view_beside_swap_job, NULL);
}

static int cli_view_closing_run(const CliViewAtCfg *args)
{
    const unsigned int place = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->at);
    int closing = 0;
    if (place != CLI_VIEWS)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_views,
                                .offset = ((unsigned long long)place * sizeof(CliView)) + offsetof(CliView, closing),
                                .dst = &closing,
                                .bytes = sizeof(closing)});
    }
    return closing;
}

// One call of cli_view_closing as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewAtCfg *args;
    int result;
} CliViewsJobViewClosing;

// the job of cli_view_closing, run by the thread that holds the claim of the views
static void cli_view_closing_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewClosing *const call = (CliViewsJobViewClosing *)context;
    call->result = cli_view_closing_run(call->args);
}

int cli_view_closing(const CliViewAtCfg *args)
{
    CliViewsJobViewClosing call = {args, 0};
    cli_view_run(cli_view_closing_job, &call);
    return call.result;
}

static void cli_view_closing_set_run(const CliViewAtCfg *args)
{
    const unsigned int place = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->at);
    if (place != CLI_VIEWS)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = g_views,
                                .offset = ((unsigned long long)place * sizeof(CliView)) + offsetof(CliView, closing),
                                .src = &args->closing,
                                .bytes = sizeof(args->closing)});
    }
}

// One call of cli_view_closing_set as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewAtCfg *args;
} CliViewsJobViewClosingSet;

// the job of cli_view_closing_set, run by the thread that holds the claim of the views
static void cli_view_closing_set_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliViewsJobViewClosingSet *const call = (const CliViewsJobViewClosingSet *)context;
    cli_view_closing_set_run(call->args);
}

void cli_view_closing_set(const CliViewAtCfg *args)
{
    CliViewsJobViewClosingSet call = {args};
    cli_view_run(cli_view_closing_set_job, &call);
}

int cli_view_sticky(void)
{
    return g_view_sticky;
}

void cli_view_sticky_set(const CliViewAtCfg *args)
{
    g_view_sticky = args->on ? 1 : 0;
}

int cli_view_past_ends(void)
{
    return g_view_past_ends;
}

void cli_view_past_ends_set(const CliViewAtCfg *args)
{
    g_view_past_ends = args->on ? 1 : 0;
}

int cli_view_comments_hidden(void)
{
    return g_view_comments_hidden;
}

void cli_view_comments_hidden_set(const CliViewAtCfg *args)
{
    g_view_comments_hidden = args->on ? 1 : 0;
}

int cli_view_word_wrap(void)
{
    return g_view_word_wrap;
}

void cli_view_word_wrap_set(const CliViewAtCfg *args)
{
    g_view_word_wrap = args->on ? 1 : 0;
}

// the width Fill Paragraph fills to, in cells; 0 for the view's own columns
unsigned long long g_view_fill_columns;

unsigned long long cli_view_fill(void)
{
    return g_view_fill_columns;
}

void cli_view_fill_set(const CliViewAtCfg *args)
{
    g_view_fill_columns = args->columns;
}

static int cli_view_group_at_run(const CliViewAtCfg *args)
{
    const unsigned int place = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->at);
    args->group_out[0] = '\0';
    if (place == CLI_VIEWS)
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_views,
                            .offset = ((unsigned long long)place * sizeof(CliView)) + offsetof(CliView, group),
                            .dst = args->group_out,
                            .bytes = CLI_VIEW_GROUP});
    return 1;
}

// One call of cli_view_group_at as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewAtCfg *args;
    int result;
} CliViewsJobViewGroupAt;

// the job of cli_view_group_at, run by the thread that holds the claim of the views
static void cli_view_group_at_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewGroupAt *const call = (CliViewsJobViewGroupAt *)context;
    call->result = cli_view_group_at_run(call->args);
}

int cli_view_group_at(const CliViewAtCfg *args)
{
    CliViewsJobViewGroupAt call = {args, 0};
    cli_view_run(cli_view_group_at_job, &call);
    return call.result;
}

static int cli_view_folded_run(const CliViewAtCfg *args)
{
    const unsigned int place = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->at);
    int folded = 0;
    if (place != CLI_VIEWS)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_views,
                                .offset = ((unsigned long long)place * sizeof(CliView)) + offsetof(CliView, folded),
                                .dst = &folded,
                                .bytes = sizeof(folded)});
    }
    return folded;
}

// One call of cli_view_folded as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewAtCfg *args;
    int result;
} CliViewsJobViewFolded;

// the job of cli_view_folded, run by the thread that holds the claim of the views
static void cli_view_folded_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewFolded *const call = (CliViewsJobViewFolded *)context;
    call->result = cli_view_folded_run(call->args);
}

int cli_view_folded(const CliViewAtCfg *args)
{
    CliViewsJobViewFolded call = {args, 0};
    cli_view_run(cli_view_folded_job, &call);
    return call.result;
}

static void cli_view_group_set_run(const CliViewAtCfg *args)
{
    const unsigned int place = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->at);
    if (place == CLI_VIEWS)
    {
        return;
    }
    // the group whole in its bound, and the record's bytes of it after its end zero
    char group[CLI_VIEW_GROUP];
    memor.set(&(MemoriaCfg){.dst = group, .val = 0, .bytes = sizeof(group)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = group, .src = args->group, .cap = sizeof(group)});
    const int folded = (group[0] != '\0') && args->on;
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = g_views,
                            .offset = ((unsigned long long)place * sizeof(CliView)) + offsetof(CliView, group),
                            .src = group,
                            .bytes = sizeof(group)});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = g_views,
                            .offset = ((unsigned long long)place * sizeof(CliView)) + offsetof(CliView, folded),
                            .src = &folded,
                            .bytes = sizeof(folded)});
}

// One call of cli_view_group_set as a job of the views: its arguments
typedef struct
{
    const CliViewAtCfg *args;
} CliViewsJobViewGroupSet;

// the job of cli_view_group_set, run by the thread that holds the claim of the views
static void cli_view_group_set_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliViewsJobViewGroupSet *const call = (const CliViewsJobViewGroupSet *)context;
    cli_view_group_set_run(call->args);
}

void cli_view_group_set(const CliViewAtCfg *args)
{
    CliViewsJobViewGroupSet call = {args};
    cli_view_run(cli_view_group_set_job, &call);
}

// a record's place `at`, and the move of the record at `from` to `to`
typedef struct
{
    int at;
    int from;
    int to;
} ViewPlaceMoveCtx;

// The place `at` kept on the same record as the record at `from` moves to `to`, the records between one place. -1
// stays -1
EMBED_INLINE int view_place_moved(const ViewPlaceMoveCtx *args)
{
    const int at = args->at;
    const int from = args->from;
    const int to = args->to;
    if ((at < 0) || (from == to))
    {
        return at;
    }
    if (at == from)
    {
        return to;
    }
    if ((from < to) && (at > from) && (at <= to))
    {
        return at - 1;
    }
    if ((from > to) && (at >= to) && (at < from))
    {
        return at + 1;
    }
    return at;
}

static void cli_view_move_run(const CliViewAtCfg *args)
{
    const unsigned int from = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->at);
    const unsigned int to = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->to);
    if ((from == CLI_VIEWS) || (to == CLI_VIEWS) || (from == to))
    {
        return;
    }
    CliView moved;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = g_views, .offset = (unsigned long long)from * sizeof(CliView), .dst = &moved, .bytes = sizeof(moved)});
    // each record between moves one place toward `from`, and the moved record goes into the place left at `to`
    CliView copy;
    unsigned int at = from;
    while (at != to)
    {
        const unsigned int next = (from < to) ? (at + 1u) : (at - 1u);
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_views,
                                .offset = (unsigned long long)next * sizeof(CliView),
                                .dst = &copy,
                                .bytes = sizeof(copy)});
        copy.place = at;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = g_views, .offset = (unsigned long long)at * sizeof(CliView), .src = &copy, .bytes = sizeof(copy)});
        at = next;
    }
    moved.place = to;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = g_views, .offset = (unsigned long long)to * sizeof(CliView), .src = &moved, .bytes = sizeof(moved)});
    // the places are less than CLI_VIEWS, far inside what an int counts
    s_displayed = EMBED_CALL(view_place_moved, ViewPlaceMoveCtx, .at = s_displayed, .from = (int)from, .to = (int)to);
    s_last = EMBED_CALL(view_place_moved, ViewPlaceMoveCtx, .at = s_last, .from = (int)from, .to = (int)to);
    s_beside = EMBED_CALL(view_place_moved, ViewPlaceMoveCtx, .at = s_beside, .from = (int)from, .to = (int)to);
}

// One call of cli_view_move as a job of the views: its arguments
typedef struct
{
    const CliViewAtCfg *args;
} CliViewsJobViewMove;

// the job of cli_view_move, run by the thread that holds the claim of the views
static void cli_view_move_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliViewsJobViewMove *const call = (const CliViewsJobViewMove *)context;
    cli_view_move_run(call->args);
}

void cli_view_move(const CliViewAtCfg *args)
{
    CliViewsJobViewMove call = {args};
    cli_view_run(cli_view_move_job, &call);
}
