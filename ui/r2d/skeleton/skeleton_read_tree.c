// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_read_tree.c: what the tree and the picks in it show
#include "skeleton_read.h"

unsigned int skeleton_read_tree_row_placed(const SkeletonReadCfg *args)
{
    return SKELETON_READ_FOUND(r2d_skeleton_tree_find.placed, .kind = args->kind, .place = args->place);
}

unsigned int skeleton_read_tree_row_node(const SkeletonReadCfg *args)
{
    return SKELETON_READ_FOUND(r2d_skeleton_tree_find.node, .at = args->row);
}

unsigned int skeleton_read_tree_row_kept(const SkeletonReadCfg *args)
{
    return (args->row < args->state->tree->rows) ? args->row : REDDO2D_NONE;
}

unsigned int skeleton_read_choose_kind(const SkeletonReadCfg *args)
{
    return args->state->choose->kind;
}

unsigned int skeleton_read_files_kind(const SkeletonReadCfg *args)
{
    const unsigned int group = args->state->picked->group_picked;
    const unsigned int other = (group == REDDO2D_TREE_AUDIO) ? REDDO2D_MEDIA_AUDIO : REDDO2D_MEDIA_KINDS;
    return (group == REDDO2D_TREE_IMAGES) ? REDDO2D_MEDIA_IMAGES : other;
}

int skeleton_read_files_offered(const SkeletonReadCfg *args)
{
    return skeleton_read_files_kind(args) != REDDO2D_MEDIA_KINDS;
}

const char *skeleton_read_files_text(const SkeletonReadCfg *args)
{
    R2dSkeletonMediaShown media;
    EMBED_CALL(r2d_skeleton_media.shown, R2dSkeletonMediaCfg, .shown_out = &media);
    return (args->at == FILES_PATH) ? media.paths[skeleton_read_files_kind(args)] : EMBED_NULL;
}

void skeleton_read_files_shown(const SkeletonReadCfg *args)
{
    R2dSkeletonMediaShown media;
    EMBED_CALL(r2d_skeleton_media.shown, R2dSkeletonMediaCfg, .shown_out = &media);
    const unsigned int kind = skeleton_read_files_kind(args);
    *args->shown_out = (R2dSkeletonConstraintShown){.rows = FILES_ROWS};
    args->shown_out->row[FILES_LIMIT] = (R2dSkeletonConstraintRow){.label = "Limit scanning",
                                                                   .type = R2D_SKELETON_CONSTRAINT_CHECK,
                                                                   .text = "",
                                                                   .lit = media.limited[kind],
                                                                   .state = R2D_SKELETON_EDITOR_KEY_OFF};
    args->shown_out->row[FILES_PATH] = (R2dSkeletonConstraintRow){.label = "Path",
                                                                  .type = R2D_SKELETON_CONSTRAINT_NUMBER,
                                                                  .text = media.paths[kind],
                                                                  .state = R2D_SKELETON_EDITOR_KEY_OFF};
    const unsigned int psds = (kind == REDDO2D_MEDIA_IMAGES) ? media.psds_count : 0u;
    for (unsigned int at = 0u; at < psds; at += 1u)
    {
        R2dSkeletonConstraintRow *const rows = &args->shown_out->row[args->shown_out->rows];
        rows[0] = (R2dSkeletonConstraintRow){
            .label = "Sync", .type = R2D_SKELETON_CONSTRAINT_ACT, .text = "", .state = R2D_SKELETON_EDITOR_KEY_OFF};
        rows[1] = (R2dSkeletonConstraintRow){.label = "",
                                             .type = R2D_SKELETON_CONSTRAINT_NAME,
                                             .text = media.psds[at].path,
                                             .state = R2D_SKELETON_EDITOR_KEY_OFF,
                                             .beside = 1,
                                             // one bit of a word, 0 or 1
                                             .missing = (unsigned int)((media.psds_missing >> at) & 1ULL)};
        args->shown_out->rows += FILES_PSD_ROWS;
    }
}

unsigned int skeleton_read_duplicate_offers(const SkeletonReadCfg *args)
{
    const int linked = (args->state->picked->duplicate_options & REDDO2D_DUPLICATE_LINKED) != 0u;
    // Inherit deform is an option of Linked meshes
    return args->state->picked->duplicate_offers & (linked ? ~0u : ~REDDO2D_DUPLICATE_INHERIT);
}

int skeleton_read_tree_rows_among(const SkeletonReadCfg *args)
{
    const unsigned int picked = skeleton_read_picked_row(args);
    return (picked >= args->state->tree->rows) || (args->state->tree->tree[picked].selected != 0u);
}

int skeleton_read_folder_picked(const SkeletonReadCfg *args)
{
    return args->state->picked->folder_row < args->state->tree->rows;
}

unsigned int skeleton_read_folder_nodes(const SkeletonReadCfg *args)
{
    if (!skeleton_read_folder_picked(args))
    {
        return 0u;
    }
    char path[REDDO2D_CHAIN_BYTES];
    skeleton_read_folder_path(
        &(SkeletonReadCfg){.state = args->state, .row = args->state->picked->folder_row, .path_out = path});
    // Draw Order has a row for each `slot`, also where the row of its bone is not on show
    const unsigned int own = args->state->tree->tree[args->state->picked->folder_row].records;
    const unsigned int records = (own == REDDO2D_TREE_SLOT) ? REDDO2D_TREE_DRAWN : own;
    unsigned int count = 0u;
    for (unsigned int row = 0u; row < args->state->tree->rows; row += 1u)
    {
        const int inside = (args->state->tree->tree[row].kind == records) &&
                           EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = args->state->tree->tree[row].name,
                                      .other = path, .cap = REDDO2D_CHAIN_BYTES);
        if (inside)
        {
            args->nodes_out[count] = skeleton_read_tree_row_node(&(SkeletonReadCfg){.state = args->state, .row = row});
            count += 1u;
        }
    }
    return count;
}

const char *skeleton_read_tree_name_text(const SkeletonReadCfg *args)
{
    return (args->state->tree_edit->action == R2D_SKELETON_TREE_RENAME) ? args->state->tree_edit->typed : EMBED_NULL;
}

void skeleton_read_folder_path(const SkeletonReadCfg *args)
{
    VerbaLinea line = mmgr_line_over(args->path_out, REDDO2D_CHAIN_BYTES);
    mmgr_line_put(&line, args->state->tree->tree[args->row].name);
    mmgr_line_ch(&line, '/');
    (void)mmgr_line_finish(&line);
}

void skeleton_read_folder_gap_read(const SkeletonReadCfg *args)
{
    const unsigned int place =
        skeleton_read_fold_place(&(SkeletonReadCfg){.state = args->state, .row = args->args->to});
    EMBED_CALL(r2d_skeleton_folder.dropped, R2dSkeletonFolderCfg, .rows_read = args->state->tree->tree,
               .count = args->state->tree->rows,
               .above = (place != 0u) ? args->state->tree->tree_seen[place - 1u] : args->state->tree->rows,
               .to = args->args->to, .level = args->args->part, .path_out = args->path_out);
}

unsigned int skeleton_read_tree_filter_bits(const SkeletonReadCfg *args)
{
    return args->state->tree->tree_filtering ? args->state->tree->tree_filter_out : 0u;
}

int skeleton_read_tree_search_filters(const SkeletonReadCfg *args)
{
    return args->state->tree->tree_filtering && args->state->tree->search_filters &&
           (args->state->tree->search_length != 0ULL) && !args->state->tree->search_wrong;
}

unsigned int skeleton_read_fold_place(const SkeletonReadCfg *args)
{
    return EMBED_CALL(r2d_skeleton_tree_fold.place, R2dSkeletonTreeFoldCfg, .seen_read = args->state->tree->tree_seen,
                      .seen = args->state->tree->seen, .at = args->row);
}

void skeleton_read_tree_matches_opened(const SkeletonReadCfg *args)
{
    if (skeleton_read_tree_search_filters(args))
    {
        EMBED_CALL(r2d_skeleton_tree_fold.matched, R2dSkeletonTreeFoldCfg, .rows_out = args->state->tree->tree,
                   .count = args->state->tree->rows);
    }
}

unsigned int skeleton_read_link_row_nodes(const SkeletonReadCfg *args)
{
    const int folder = args->state->tree->tree[args->row].kind == REDDO2D_TREE_FOLDER;
    args->nodes_out[0] = skeleton_read_tree_row_node(&(SkeletonReadCfg){.state = args->state, .row = args->row});
    unsigned int count = (args->nodes_out[0] != REDDO2D_NONE) ? 1u : 0u;
    for (unsigned int at = args->row + 1u;
         folder && (at < args->state->tree->rows) &&
         (args->state->tree->tree[at].depth > args->state->tree->tree[args->row].depth);
         at += 1u)
    {
        args->nodes_out[count] = skeleton_read_tree_row_node(&(SkeletonReadCfg){.state = args->state, .row = at});
        count += (args->state->tree->tree[at].kind == REDDO2D_TREE_CONSTRAINT) ? 1u : 0u;
    }
    return count;
}

int skeleton_read_attachment_held(const SkeletonReadCfg *args)
{
    const unsigned int row = args->state->picked->attachment_row;
    return (row < args->state->tree->rows) && (args->state->tree->tree[row].kind == REDDO2D_TREE_ATTACHMENT) &&
           (skeleton_read_cursor_line(args) == (unsigned long long)args->state->tree->tree[row].line);
}

int skeleton_read_parent_shown(const SkeletonReadCfg *args)
{
    return skeleton_read_skinned(args) && skeleton_read_attachment_held(args);
}

int skeleton_read_attachment_parents(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    return (editor->mode == R2D_SKELETON_EDITOR_SETUP) && !args->state->picked->skin_adding &&
           !skeleton_read_skinned(args) && skeleton_read_attachment_held(args);
}

int skeleton_read_image_parents(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    return (editor->mode == R2D_SKELETON_EDITOR_SETUP) && (args->state->picked->file_row < args->state->tree->rows) &&
           (args->state->tree->tree[args->state->picked->file_row].kind == REDDO2D_TREE_IMAGE);
}

int skeleton_read_image_parenting(const SkeletonReadCfg *args)
{
    return args->state->picked->parenting && skeleton_read_image_parents(args);
}

unsigned int skeleton_read_files_row_kind(const SkeletonReadCfg *args)
{
    if ((args->row >= args->state->tree->rows) || (args->state->tree->tree[args->row].media == 0u))
    {
        return REDDO2D_MEDIA_KINDS;
    }
    return (args->state->tree->tree[args->row].kind == REDDO2D_TREE_IMAGE) ? REDDO2D_MEDIA_IMAGES : REDDO2D_MEDIA_AUDIO;
}

int skeleton_read_files_row_skinned(const SkeletonReadCfg *args)
{
    const unsigned int kind = args->state->tree->tree[args->row].kind;
    unsigned int above = args->row;
    while ((above > 0u) && ((args->state->tree->tree[above].kind == REDDO2D_TREE_ATTACHMENT) ||
                            (args->state->tree->tree[above].kind == REDDO2D_TREE_VACANT)))
    {
        above -= 1u;
    }
    return (kind == REDDO2D_TREE_PLACEHOLDER) || (kind == REDDO2D_TREE_VACANT) ||
           ((kind == REDDO2D_TREE_ATTACHMENT) && (args->state->tree->tree[above].kind == REDDO2D_TREE_PLACEHOLDER));
}

unsigned long long skeleton_read_picks_cursor(const SkeletonReadCfg *args)
{
    const unsigned long long line = skeleton_read_cursor_line(args);
    return (line != 0ULL) ? (line - 1ULL) : (unsigned long long)REDDO2D_NONE;
}

int skeleton_read_picks_held(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    return (args->state->picks->pick_bones == editor->head.bones) &&
           (skeleton_read_picks_cursor(args) == args->state->picks->pick_cursor);
}

int skeleton_read_picks_several(const SkeletonReadCfg *args)
{
    const R2dSkeletonBitsCfg slots = {.bits_read = args->state->picks->slot_picks, .words = R2D_SKELETON_SLOT_WORDS};
    const R2dSkeletonBitsCfg bones = {.bits_read = args->state->picks->bone_picks, .words = R2D_SKELETON_PICK_WORDS};
    return skeleton_read_picks_held(args) && r2d_skeleton_bits.any(&slots) &&
           (!r2d_skeleton_bits.single(&slots) || r2d_skeleton_bits.any(&bones));
}

int skeleton_read_rows_taken(const SkeletonReadCfg *args)
{
    unsigned int taken = 0u;
    for (unsigned int row = 0u; row < args->state->tree->rows; row += 1u)
    {
        taken |= args->state->tree->tree[row].taken;
    }
    return taken != 0u;
}

int skeleton_read_row_constrains(const SkeletonReadCfg *args)
{
    return (args->state->tree->tree[args->row].kind == REDDO2D_TREE_CONSTRAINT) &&
           (args->state->tree->tree_places[args->row] < REDDO2D_CONSTRAINTS);
}

R2dSkeletonReplaceShown skeleton_read_replace_shown(const SkeletonReadCfg *args)
{
    return (R2dSkeletonReplaceShown){.open = args->state->replace->open,
                                     .find = args->state->replace->settings.find,
                                     .with = args->state->replace->settings.with,
                                     .options = args->state->replace->settings.options,
                                     .scope = args->state->replace->settings.scope,
                                     .paths = args->state->replace->settings.paths,
                                     .types = args->state->replace->settings.types,
                                     .wrong = args->state->replace->matches.wrong,
                                     .count = args->state->replace->matches.count,
                                     .checked = args->state->replace->matches.checked,
                                     .first = args->state->replace->matches.first,
                                     .rows = args->state->replace->matches.rows,
                                     .row = args->state->replace->matches.row};
}

const char *skeleton_read_replace_text(const SkeletonReadCfg *args)
{
    return args->state->replace->open ? ((args->field == R2D_SKELETON_FIELD_FIND) ? args->state->replace->settings.find
                                                                                  : args->state->replace->settings.with)
                                      : EMBED_NULL;
}

int skeleton_read_replace_fielded(const SkeletonReadCfg *args)
{
    const R2dSkeletonFieldCfg read =
        skeleton_read_field_read(&(SkeletonReadCfg){.state = args->state, .field = args->state->field->field});
    return r2d_skeleton_field_rule.owner(&read).owner == R2D_SKELETON_FIELD_OF_REPLACE;
}

unsigned int skeleton_read_image_found(const SkeletonReadCfg *args)
{
    // with the selection of images off, a press finds none
    const int selects = skeleton_read_option_on(&(SkeletonReadCfg){
        .state = args->state, .kind = R2D_SKELETON_OPTION_IMAGES, .column = R2D_SKELETON_OPTION_SELECT});
    return EMBED_CALL(r2d_skeleton_frame_outline.front, R2dSkeletonFrameOutlineCfg, .skeleton_read = args->skeleton,
                      .outlines_read = args->state->viewport->outlines,
                      .count = selects ? args->state->viewport->outline_count : 0u,
                      .places_read = args->state->viewport->outline_places, .foreign_read = args->state->skins->foreign,
                      .order_read = args->pose->order, .x = args->x, .y = args->y);
}

int skeleton_read_resize_larger(const SkeletonReadCfg *args)
{
    const unsigned int sides = (1u << REDDO2D_ATTACHMENT_WIDTH) | (1u << REDDO2D_ATTACHMENT_HEIGHT);
    if ((args->attachment->type != REDDO2D_ATTACHMENT_MESH) || ((args->attachment->given & sides) != sides))
    {
        return 0;
    }
    skeleton_read_mesh_image_read(
        &(SkeletonReadCfg){.state = args->state, .attachment = args->attachment, .size_out = args->size_out});
    // a float widens to a double with no loss
    const double wider = (double)args->size_out[0] - args->attachment->value[REDDO2D_ATTACHMENT_WIDTH];
    const double taller = (double)args->size_out[1] - args->attachment->value[REDDO2D_ATTACHMENT_HEIGHT];
    // an image that the store does not have is 0 by 0
    return (args->size_out[0] > 0.0f) && (args->size_out[1] > 0.0f) &&
           ((wider >= RESIZE_LEAST) || (taller >= RESIZE_LEAST));
}

const char *skeleton_read_resize_shown(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const int open = (args->state->picked->resize_line != 0u) && (editor->mode == R2D_SKELETON_EDITOR_SETUP) &&
                     !args->state->picked->duplicate_open && (skeleton_read_mesh_editing(args) == 0u);
    return open ? args->state->picked->resize_name : EMBED_NULL;
}

void skeleton_read_selects_moved(const SkeletonReadCfg *args)
{
    EMBED_CALL(r2d_skeleton_bits.moved, R2dSkeletonBitsCfg, .bits = args->select_out->slot_picks,
               .words = R2D_SKELETON_SLOT_WORDS, .places_read = args->places, .count = args->count);
    args->select_out->first =
        (args->select_out->first < args->count) ? args->places[args->select_out->first] : args->select_out->first;
}

unsigned int skeleton_read_selects_row(const SkeletonReadCfg *args)
{
    return skeleton_read_tree_row_kept(&(SkeletonReadCfg){
        .state = args->state, .row = SKELETON_READ_FOUND(r2d_skeleton_tree_find.identified, .id = args->select->id)});
}

int skeleton_read_selects_same(const SkeletonReadCfg *args)
{
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = args->left, .other = args->right,
                      .bytes = EMBED_SIZEOF(*args->left)) == 0;
}

unsigned int skeleton_read_skin_of(const SkeletonReadCfg *args)
{
    const unsigned int skin = args->state->editor->skin;
    return (skin < args->skeleton->count.skins) ? skin : REDDO2D_NONE;
}

int skeleton_read_link_held(const SkeletonReadCfg *args)
{
    return (args->state->picked->link_row < args->state->tree->rows) &&
           (skeleton_read_cursor_line(args) ==
            (unsigned long long)args->state->tree->tree[args->state->picked->link_row].line);
}

unsigned int skeleton_read_picked_row(const SkeletonReadCfg *args)
{
    if (args->state->picked->group_picked != REDDO2D_NONE)
    {
        return args->state->picked->group_row;
    }
    if (args->state->picked->folder_row != REDDO2D_NONE)
    {
        return args->state->picked->folder_row;
    }
    if (args->state->picked->file_row != REDDO2D_NONE)
    {
        return args->state->picked->file_row;
    }
    if (args->state->picked->event_picked != REDDO2D_NONE)
    {
        return args->state->picked->event_row;
    }
    if (args->state->picked->slot_picked != REDDO2D_NONE)
    {
        return args->state->picked->slot_row;
    }
    if (args->state->picked->skin_row != REDDO2D_NONE)
    {
        return args->state->picked->skin_row;
    }
    // a bone or a constraint under a skin lights its own row, and not the row of the record
    return (args->state->picked->link_under && skeleton_read_link_held(args)) ? args->state->picked->link_row
                                                                              : REDDO2D_NONE;
}

R2dSkeletonListsShown skeleton_read_lists_shown(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    R2dSkeletonListsShown shown = {.held = args->state->skins->held};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shown.first, .src = args->state->skins->first,
               .bytes = EMBED_SIZEOF(shown.first));
    // the Export pane has the names in its fields Animation and Skin
    const int open = args->state->panes->pane[R2D_SKELETON_PANE_ANIMATIONS].open ||
                     args->state->panes->pane[R2D_SKELETON_PANE_SKINS].open ||
                     args->state->panes->pane[R2D_SKELETON_PANE_EXPORT].open;
    EMBED_CALL(r2d_skeleton_list.read, R2dSkeletonListCfg, .rows_read = args->state->tree->tree,
               .places_read = args->state->tree->tree_places, .count = open ? args->state->tree->rows : 0u,
               .skin = editor->skin,
               .animation = (args->state->play->span.frames != 0u) ? args->state->play->span.name : EMBED_NULL,
               .pins_read = args->state->skins->pins.places, .pins = args->state->skins->pins.count,
               .shown_out = &shown);
    return shown;
}

void skeleton_read_folder(const SkeletonReadCfg *args)
{
    if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = args->state->editor->path,
                    .out = args->folder))
    {
        args->folder[0] = '.';
        args->folder[1] = '\0';
    }
}

R2dSkeletonSkinCopy skeleton_read_merge_copy(const SkeletonReadCfg *args)
{
    const SkeletonPicked *const picked = args->state->picked;
    return (R2dSkeletonSkinCopy){.skin = picked->merge_from,
                                 .options = picked->duplicate_options & skeleton_read_duplicate_offers(args),
                                 .into = picked->merge_into,
                                 .slot = picked->merge_slot,
                                 .attachment = picked->merge_name};
}

int skeleton_read_skin_listed(const SkeletonReadCfg *args)
{
    const R2dSkeletonPins *const pins = &args->state->skins->pins;
    int listed = EMBED_CALL(r2d_skeleton_size.value, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZE_PINNED) == 0u;
    for (unsigned int at = 0u; !listed && (at < pins->count); at += 1u)
    {
        listed = pins->places[at] == args->at;
    }
    return listed && skeleton_read_setting_on(
                         &(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_SKIN_ATTACHMENTS});
}
