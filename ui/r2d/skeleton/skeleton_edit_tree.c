// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_edit_tree.c: the edits of the panes of the tree
#include "skeleton_edit.h"

int skeleton_edit_row_called(const SkeletonEditCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    if (args->args_read->page == SKELETON_EDITOR_PREVIEW_PAGE)
    {
        return skeleton_work_preview_row(&(SkeletonWorkCfg){.state = args->state, .args_read = args->args_read});
    }
    if (args->args_read->page == SKELETON_EDITOR_PICTURE_PAGE)
    {
        return skeleton_work_picture_row(&(SkeletonWorkCfg){.state = args->state, .args_read = args->args_read});
    }
    if (args->args_read->page == SKELETON_EDITOR_GHOST_PAGE)
    {
        return skeleton_work_ghosts_row(&(SkeletonWorkCfg){.state = args->state, .args_read = args->args_read});
    }
    if (args->args_read->page == SKELETON_EDITOR_HIGHLIGHT_PAGE)
    {
        return skeleton_work_highlight_row(&(SkeletonWorkCfg){.state = args->state, .args_read = args->args_read});
    }
    if ((args->args_read->page != SKELETON_EDITOR_POSED_PAGE) && (args->args_read->page != SKELETON_EDITOR_SHARP_PAGE))
    {
        return EMBED_CALL(r2d_sheets.row, CliServersSheetsCfg, .path = editor->path, .puts = editor->head.puts,
                          .page = args->args_read->page, .x = args->args_read->x, .y = args->args_read->y,
                          .width = args->args_read->width, .row_out = args->args_read->out);
    }
    // the caller of the sharp frame reads it right after its draw, and the pose bake is then open
    const int sharp = args->args_read->page == SKELETON_EDITOR_SHARP_PAGE;
    const Reddo2dSheet *const sheet = &args->state->viewport->pose_sheet;
    const Raster *const frame = sharp ? &sheet->view_bake.frame : &sheet->pose_bake.frame;
    const int drawn =
        sharp ? (args->state->sharp->drawn && (sheet->view_bake.cell != EMBED_NULL)) : args->state->viewport->posed;
    const int inside = drawn && (args->args_read->y < frame->height) && (args->args_read->x <= frame->width) &&
                       (args->args_read->width <= (frame->width - args->args_read->x));
    if (inside)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->args_read->out,
                   .src = frame->pixels + ((embed_word)args->args_read->y * frame->width) + args->args_read->x,
                   .bytes = (embed_word)args->args_read->width * EMBED_SIZEOF(Color));
    }
    return inside;
}

unsigned int skeleton_edit_choose_offered(const SkeletonEditCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    if (!skeleton_read_new_offered(&(SkeletonReadCfg){.state = args->state}) ||
        (args->state->picked->slot_picked != REDDO2D_NONE) ||
        (skeleton_read_bone_lead(&(SkeletonReadCfg){.state = args->state}) == REDDO2D_NONE))
    {
        return 0u;
    }
    unsigned int count = 0u;
    for (unsigned int bone = 0u; bone < editor->head.bones; bone += 1u)
    {
        count += (unsigned int)skeleton_edit_bone_picked(
            &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .bone = bone});
    }
    // An ik takes two bones at most, and each bone gets a physics constraint of its own. The bone on show stands for no
    // selection
    return (1u << REDDO2D_CONSTRAINT_TRANSFORM) | (1u << REDDO2D_CONSTRAINT_PATH) | (1u << REDDO2D_CONSTRAINT_PHYSICS) |
           ((count <= 2u) ? (1u << REDDO2D_CONSTRAINT_IK) : 0u);
}

void skeleton_edit_choose_selection_read(const SkeletonEditCfg *args)
{
    (void)args->context;
    const unsigned int lead = skeleton_read_bone_lead(&(SkeletonReadCfg){.state = args->state});
    const int held = skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state});
    for (unsigned int bone = 0u; bone < args->skeleton->count.bones; bone += 1u)
    {
        if (held ? skeleton_edit_bone_picked(&(SkeletonEditCfg){.state = args->state, .owns = args->owns, .bone = bone})
                 : (bone == lead))
        {
            EMBED_CALL(cellul.copy, CatenaFinitaCfg,
                       .dst = args->owns->choose->list.names[args->owns->choose->list.count],
                       .src = args->skeleton->bones[bone].name, .cap = REDDO2D_CHAIN_BYTES);
            args->owns->choose->list.count += 1u;
        }
    }
}

void skeleton_edit_choose_selection_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonEditCfg own = *(const SkeletonEditCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_edit_choose_selection_read(&own);
}

int skeleton_edit_duplicate_opened_called(const SkeletonEditCfg *args)
{
    if (args->owns->picked->skin_picked[0] == '\0')
    {
        return 0;
    }
    args->owns->picked->merge_into[0] = '\0';
    R2dSkeletonSkinCopy copy = {.skin = args->owns->picked->skin_picked};
    skeleton_text_used(
        &(SkeletonTextCfg){.key = args->args->key, .use = r2d_skeleton_skin_copy.offered, .context = &copy});
    args->owns->picked->duplicate_offers = copy.options;
    args->owns->picked->duplicate_open = 1;
    return 1;
}

unsigned int skeleton_edit_duplicate_put_called(const SkeletonEditCfg *args)
{
    if (!args->owns->picked->duplicate_open)
    {
        return 0u;
    }
    args->owns->picked->duplicate_open = 0;
    R2dSkeletonSkinCopy read = {.skin = args->owns->picked->skin_picked,
                                .options = args->owns->picked->duplicate_options &
                                           skeleton_read_duplicate_offers(&(SkeletonReadCfg){.state = args->state})};
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->args->key, .use = r2d_skeleton_skin_copy.made, .context = &read, .run = &read.run, .lined = 1});
    const unsigned int line =
        skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->args->key, .run = &read.run});
    if (line != 0u)
    {
        // the new skin becomes the pick, and the next read of the tree finds its row
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->picked->skin_picked, .src = read.name,
                   .bytes = EMBED_SIZEOF(read.name));
        args->owns->picked->skin_row = REDDO2D_NONE;
    }
    return line;
}

void skeleton_edit_tree_edit_closed(const SkeletonEditCfg *args)
{
    args->owns->field->field_open =
        args->owns->field->field_open && (args->owns->field->field != R2D_SKELETON_FIELD_RENAME);
    args->owns->tree_edit->action = R2D_SKELETON_TREE_NONE;
}

void skeleton_edit_fold_seen_listed(const SkeletonEditCfg *args)
{
    const unsigned int bits = skeleton_read_tree_filter_bits(&(SkeletonReadCfg){.state = args->state});
    EMBED_CALL(r2d_skeleton_tree_fold.filtered, R2dSkeletonTreeFoldCfg, .rows_out = args->owns->tree->tree,
               .count = args->owns->tree->rows, .places_read = args->owns->tree->tree_places, .bits = bits,
               .matching = skeleton_read_tree_search_filters(&(SkeletonReadCfg){.state = args->state}));
    args->owns->tree->seen =
        EMBED_CALL(r2d_skeleton_tree_fold.listed, R2dSkeletonTreeFoldCfg, .rows_read = args->owns->tree->tree,
                   .count = args->owns->tree->rows, .places_read = args->owns->tree->tree_places, .bits = bits,
                   .seen_out = args->owns->tree->tree_seen);
}

void skeleton_edit_tree_searched(const SkeletonEditCfg *args)
{
    const embed_word room = ((embed_word)args->owns->tree->rows + 1u) * EMBED_SIZEOF(unsigned int);
    unsigned int *const matched = g_platform_guard->temporary_buf_alloc(room, g_skeleton_owner);
    // a pool with no room gives no match
    const int reads =
        (matched == EMBED_NULL) ||
        EMBED_CALL(r2d_skeleton_tree_search.matched, R2dSkeletonTreeSearchCfg, .rows_read = args->owns->tree->tree,
                   .rows = args->owns->tree->rows, .text = args->owns->tree->search_text,
                   .length = args->owns->tree->search_length, .matched_out = matched, .owner = g_skeleton_owner);
    args->owns->tree->search_wrong = !reads;
    for (unsigned int at = 0u; at < args->owns->tree->rows; at += 1u)
    {
        args->owns->tree->tree[at].matched = (matched != EMBED_NULL) ? matched[at] : 0u;
    }
    if (matched != EMBED_NULL)
    {
        g_platform_guard->buf_release(matched, g_skeleton_owner);
    }
}

void skeleton_edit_tree_search_typed(const SkeletonEditCfg *args)
{
    if (args->state->field->field != R2D_SKELETON_FIELD_SEARCH)
    {
        return;
    }
    // the text of a field is shorter than its room
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->tree->search_text, .src = args->state->field->field_text,
               .bytes = args->state->field->field_length);
    args->owns->tree->search_text[args->state->field->field_length] = '\0';
    args->owns->tree->search_length = args->state->field->field_length;
    skeleton_edit_tree_searched(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
    skeleton_read_tree_matches_opened(&(SkeletonReadCfg){.state = args->state});
    skeleton_edit_fold_seen_listed(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
}

unsigned int skeleton_edit_fold_revealed_called(const SkeletonEditCfg *args)
{
    const unsigned int row = skeleton_call_tree_row_lined(&(SkeletonCallCfg){
        .state = args->state, .kinds = R2D_SKELETON_TREE_KINDS_RECORDS, .line_u64 = args->args->line});
    if (row >= args->owns->tree->rows)
    {
        return REDDO2D_NONE;
    }
    EMBED_CALL(r2d_skeleton_tree_fold.revealed, R2dSkeletonTreeFoldCfg, .rows_out = args->owns->tree->tree, .at = row);
    skeleton_edit_fold_seen_listed(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
    return (args->owns->tree->tree[row].out == 0u)
               ? skeleton_read_fold_place(&(SkeletonReadCfg){.state = args->state, .row = row})
               : REDDO2D_NONE;
}

unsigned int skeleton_edit_parent_moved(const SkeletonEditCfg *args)
{
    ParentRead read = {.line = args->state->tree->tree[args->owns->picked->attachment_row].line, .row = args->row};
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->key,
        .use = skeleton_text_use,
        .context = &(SkeletonTextUse){skeleton_call_parent_made_used, &(SkeletonCallCfg){.state = args->state}, &read},
        .run = &read.run,
        .lined = 1});
    const unsigned int line =
        skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->key, .run = &read.run});
    if (line != 0u)
    {
        args->owns->picked->parenting = 0;
        args->owns->picked->attachment_row = REDDO2D_NONE;
    }
    return line;
}

void skeleton_edit_files_row_lit(const SkeletonEditCfg *args)
{
    EMBED_CALL(r2d_skeleton_media.lit, R2dSkeletonMediaCfg,
               .kind = skeleton_read_files_row_kind(&(SkeletonReadCfg){.state = args->state, .row = args->row}),
               .place = args->owns->tree->tree_places[args->row], .on = args->on);
    args->owns->tree->tree[args->row].media_lit = args->on ? 1u : 0u;
}

void skeleton_edit_files_alone(const SkeletonEditCfg *args)
{
    EMBED_CALL(r2d_skeleton_media.unlit, R2dSkeletonMediaCfg, .kind = 0u);
    for (unsigned int at = 0u; at < args->owns->tree->rows; at += 1u)
    {
        args->owns->tree->tree[at].media_lit = 0u;
    }
    if (skeleton_read_files_row_kind(&(SkeletonReadCfg){.state = args->state, .row = args->row}) != REDDO2D_MEDIA_KINDS)
    {
        skeleton_edit_files_row_lit(
            &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .row = args->row, .on = 1});
    }
}

unsigned long long *skeleton_edit_picks_word(const SkeletonEditCfg *args)
{
    return &args->owns->picks->bone_picks[(args->bone / 64u) % R2D_SKELETON_PICK_WORDS];
}

void skeleton_edit_picks_first_kept(const SkeletonEditCfg *args)
{
    const R2dSkeletonBitsCfg slots = {.bits_read = args->owns->picks->slot_picks, .words = R2D_SKELETON_SLOT_WORDS};
    args->owns->picks->slot_first =
        r2d_skeleton_bits.single(&slots) ? r2d_skeleton_bits.lowest(&slots) : args->owns->picks->slot_first;
}

unsigned long long *skeleton_edit_picks_row(const SkeletonEditCfg *args)
{
    const unsigned int kind = args->state->tree->tree[args->row].kind;
    const unsigned int place = args->state->tree->tree_places[args->row];
    if ((kind == REDDO2D_TREE_BONE) && (place < REDDO2D_BONES))
    {
        *args->bit = 1ULL << (place % 64u);
        return skeleton_edit_picks_word(&(SkeletonEditCfg){.state = args->state, .owns = args->owns, .bone = place});
    }
    const unsigned int slot =
        (kind == REDDO2D_TREE_ATTACHMENT)
            ? skeleton_work_attachment_slot(&(SkeletonWorkCfg){.state = args->state, .attachment = place})
            : REDDO2D_NONE;
    if (slot >= REDDO2D_SLOTS)
    {
        return EMBED_NULL;
    }
    *args->bit = 1ULL << (slot % 64u);
    return &args->owns->picks->slot_picks[slot / 64u];
}

unsigned long long *skeleton_edit_picks_line(const SkeletonEditCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    for (unsigned int at = 0u; at < editor->head.bones; at += 1u)
    {
        if ((unsigned long long)editor->head.bone_lines[at] == args->line_u64)
        {
            *args->bit = 1ULL << (at % 64u);
            return skeleton_edit_picks_word(&(SkeletonEditCfg){.state = args->state, .owns = args->owns, .bone = at});
        }
    }
    unsigned long long *word = EMBED_NULL;
    for (unsigned int row = 0u; (word == EMBED_NULL) && (row < args->state->tree->rows); row += 1u)
    {
        word = ((unsigned long long)args->state->tree->tree[row].line == args->line_u64)
                   ? skeleton_edit_picks_row(
                         &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .row = row, .bit = args->bit})
                   : EMBED_NULL;
    }
    return word;
}

void skeleton_edit_rows_emptied(const SkeletonEditCfg *args)
{
    for (unsigned int row = 0u; row < args->owns->tree->rows; row += 1u)
    {
        args->owns->tree->tree[row].taken = 0u;
    }
}

int skeleton_edit_row_held(const SkeletonEditCfg *args)
{
    unsigned long long bit = 0ULL;
    const unsigned long long *const word = skeleton_edit_picks_row(
        &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .row = args->row, .bit = &bit});
    if (word != EMBED_NULL)
    {
        return (*word & bit) != 0ULL;
    }
    return skeleton_read_row_constrains(&(SkeletonReadCfg){.state = args->state, .row = args->row})
               ? (((args->state->constraint_picks->picks >> args->state->tree->tree_places[args->row]) & 1ULL) != 0ULL)
               : (args->state->tree->tree[args->row].taken != 0u);
}

unsigned int skeleton_edit_rows_first_held(const SkeletonEditCfg *args)
{
    unsigned int row = 0u;
    while ((row < args->state->tree->rows) &&
           ((skeleton_read_tree_row_node(&(SkeletonReadCfg){.state = args->state, .row = row}) == REDDO2D_NONE) ||
            !skeleton_edit_row_held(&(SkeletonEditCfg){.state = args->state, .owns = args->owns, .row = row})))
    {
        row += 1u;
    }
    return ((row < args->state->tree->rows) &&
            skeleton_read_row_constrains(&(SkeletonReadCfg){.state = args->state, .row = row}))
               ? skeleton_read_tree_row_placed(&(SkeletonReadCfg){.state = args->state,
                                                                  .kind = REDDO2D_TREE_CONSTRAINT,
                                                                  .place = args->state->tree->tree_places[row]})
               : row;
}

void skeleton_edit_resize_followed(const SkeletonEditCfg *args)
{
    args->owns->picked->resize_line = 0u;
    for (unsigned int at = 0u; (args->owns->picked->resize_line == 0u) && (at < args->skeleton->count.attachments);
         at += 1u)
    {
        const Reddo2dAttachment *const attachment = &args->skeleton->attachments[at];
        if (skeleton_read_resize_larger(&(SkeletonReadCfg){
                .state = args->state, .attachment = attachment, .size_out = args->owns->picked->resize_size}))
        {
            args->owns->picked->resize_line = attachment->line;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->picked->resize_name, .src = attachment->name,
                       .bytes = EMBED_SIZEOF(args->owns->picked->resize_name));
        }
    }
}

int skeleton_edit_tree_room_taken(const SkeletonEditCfg *args)
{
    if (args->count <= args->owns->tree->tree_room)
    {
        return 1;
    }
    SkeletonTree *const tree = args->owns->tree;
    const embed_word row_bytes = EMBED_SIZEOF(R2dSkeletonTreeRow) + (3u * EMBED_SIZEOF(unsigned int));
    // the rows are R2D_SKELETON_EDITOR_TREE_ROWS at most, far below the range of an unsigned int
    const unsigned int room = args->count + (args->count / 2u);
    // the next read of the rows fills the new cell, and no row stays for it
    tree->rows = 0u;
    tree->seen = 0u;
    char *const cell = skeleton_work_cell_grown(tree->tree, (embed_word)room * row_bytes);
    tree->tree_room = (cell != EMBED_NULL) ? room : 0u;
    // The rows come first, then the shapes, the places and the rows on show. Each part is at the alignment of an
    // unsigned int
    tree->tree = (R2dSkeletonTreeRow *)(void *)cell;
    tree->tree_shapes = (cell != EMBED_NULL)
                            ? (unsigned int *)(void *)(cell + ((embed_word)room * EMBED_SIZEOF(R2dSkeletonTreeRow)))
                            : EMBED_NULL;
    tree->tree_places = (cell != EMBED_NULL) ? (tree->tree_shapes + room) : EMBED_NULL;
    tree->tree_seen = (cell != EMBED_NULL) ? (tree->tree_places + room) : EMBED_NULL;
    return cell != EMBED_NULL;
}

void skeleton_edit_tree_picks_found(const SkeletonEditCfg *args)
{
    args->owns->picked->group_row = skeleton_read_tree_row_kept(&(SkeletonReadCfg){
        .state = args->state,
        .row = skeleton_read_tree_row_placed(&(SkeletonReadCfg){
            .state = args->state, .kind = REDDO2D_TREE_GROUP, .place = args->owns->picked->group_picked})});
    args->owns->picked->slot_row = skeleton_read_tree_row_kept(
        &(SkeletonReadCfg){.state = args->state,
                           .row = skeleton_read_tree_row_placed(&(SkeletonReadCfg){
                               .state = args->state,
                               .kind = args->owns->picked->slot_drawn ? REDDO2D_TREE_DRAWN : REDDO2D_TREE_SLOT,
                               .place = args->owns->picked->slot_picked})});
    args->owns->picked->event_row = skeleton_read_tree_row_kept(&(SkeletonReadCfg){
        .state = args->state,
        .row = SKELETON_READ_FOUND(r2d_skeleton_tree_find.named, .skeleton_read = args->skeleton,
                                   .kind = REDDO2D_TREE_EVENT, .name = args->owns->picked->event_name)});
    args->owns->picked->event_picked = (args->owns->picked->event_row != REDDO2D_NONE)
                                           ? args->state->tree->tree_places[args->owns->picked->event_row]
                                           : REDDO2D_NONE;
    const unsigned int constraint =
        SKELETON_READ_FOUND(r2d_skeleton_tree_find.named, .skeleton_read = args->skeleton,
                            .kind = REDDO2D_TREE_CONSTRAINT, .name = args->owns->picked->constraint_name);
    // Two constraints of different kinds can have one name. The one at the same place comes first
    const unsigned int kept = args->owns->picked->constraint_picked;
    const int stays = (kept < args->skeleton->count.constraints) &&
                      EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->skeleton->constraints[kept].name,
                                 .other = args->owns->picked->constraint_name, .cap = REDDO2D_CHAIN_BYTES);
    const unsigned int found =
        (constraint < args->state->tree->rows) ? args->state->tree->tree_places[constraint] : REDDO2D_NONE;
    args->owns->picked->constraint_picked = stays ? kept : found;
    args->owns->picked->skin_row = skeleton_read_tree_row_kept(&(SkeletonReadCfg){
        .state = args->state,
        .row = SKELETON_READ_FOUND(r2d_skeleton_tree_find.named, .skeleton_read = args->skeleton,
                                   .kind = REDDO2D_TREE_SKIN, .name = args->owns->picked->skin_picked)});
}
