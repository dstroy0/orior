// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_tree.c: the read of the text of a view into a skeleton, and the tree of the editor. The read counts
// the tables of the text first, then takes one temporary cell at that count, and gives it back after the use.
//
// The tree reads the text of the view on show at each new sheet. Its rows go first into a temporary cell at their
// count. Then each row goes into the table of the editor with the name that it shows, and the cell goes back. The
// table is a cell of the persistent tier, and a count past its room takes a larger cell
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/document.h"
#include "../../../includes/reddo/reddo2d/warning.h"
#include "cellularum_laboro/cellularum_laboro.h"

int skeleton_editor_read(const SkeletonEditorRead *args)
{
    Reddo2dSkeletonCounts counts;
    if ((args->length >= REDDO2D_FILE_BYTES) ||
        // a text under REDDO2D_FILE_BYTES fits an unsigned int
        (EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = args->text,
                    .length = (unsigned int)args->length, .counts_out = &counts) != REDDO2D_READ))
    {
        return 0;
    }
    // the tables of a text under REDDO2D_FILE_BYTES fit a size_t
    const size_t bytes = (size_t)EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts);
    void *const cell = g_platform_guard->temporary_buf_alloc(bytes, g_skeleton_owner);
    if (cell == NULL)
    {
        return 0;
    }
    Reddo2dSkeleton skeleton;
    unsigned int line = 0u;
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = cell, .skeleton = &skeleton);
    // a text under REDDO2D_FILE_BYTES fits an unsigned int
    const int read =
        EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = args->text, .length = (unsigned int)args->length,
                   .skeleton = &skeleton, .owner = g_skeleton_owner, .line_out = &line) == REDDO2D_READ;
    if (read)
    {
        args->use(&skeleton, args->context);
    }
    g_platform_guard->buf_release(cell, g_skeleton_owner);
    return read;
}

// 1 where the row `row` of `skeleton` is a bone or a constraint with `skin true`, which shows the skin icon of Spine
static int tree_skinned(const Reddo2dSkeleton *skeleton, const Reddo2dTreeRow *row)
{
    const int bone = (row->kind == REDDO2D_TREE_BONE) && (row->place < skeleton->count.bones);
    const int constraint = (row->kind == REDDO2D_TREE_CONSTRAINT) && (row->place < skeleton->count.constraints);
    return (bone && (skeleton->bones[row->place].value[REDDO2D_BONE_SKIN] != 0.0)) ||
           (constraint && (skeleton->constraints[row->place].value[REDDO2D_CONSTRAINT_SKIN] != 0.0));
}

// The bytes at the start of `name` that Hide skin names leaves out: the name `skin` of the active skin and a slash. 0
// where the name does not start with them
static unsigned int tree_name_hidden(const char *name, const char *skin)
{
    const unsigned long long length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = skin, .cap = REDDO2D_CHAIN_BYTES);
    const int starts = (length != 0ULL) && EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = name,
                                                      .cap = REDDO2D_CHAIN_BYTES, .other = skin);
    // a length under REDDO2D_CHAIN_BYTES fits an unsigned int
    return (starts && (name[length] == '/')) ? ((unsigned int)length + 1u) : 0u;
}

// The name that the row `row` shows. An attachment under a placeholder has a name of its own as in Spine, and `path`
// holds it for a region or a mesh. `plain` is the place of the skin `default`
static const char *tree_name_shown(const Reddo2dSkeleton *skeleton, const Reddo2dTreeRow *row, unsigned int plain)
{
    const Reddo2dAttachment *const attachment =
        ((row->kind == REDDO2D_TREE_ATTACHMENT) && (row->place < skeleton->count.attachments))
            ? &skeleton->attachments[row->place]
            : NULL;
    const int own = (attachment != NULL) && (attachment->skin != plain) &&
                    ((attachment->type == REDDO2D_ATTACHMENT_REGION) || (attachment->type == REDDO2D_ATTACHMENT_MESH) ||
                     (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH));
    return own ? attachment->path
               : EMBED_CALL(reddo2d_tree.name, Reddo2dTreeCfg, .skeleton_read = skeleton, .row = row);
}

// Mesh of the attachment, one of R2D_SKELETON_MESH_*. A region of shapes has no image, and so no Mesh
static unsigned int tree_meshed(const Reddo2dAttachment *attachment)
{
    const int region = (attachment->type == REDDO2D_ATTACHMENT_REGION) && (attachment->shapes == 0u);
    const unsigned int plain = region ? R2D_SKELETON_MESH_OFF : R2D_SKELETON_MESH_NONE;
    const unsigned int linked = (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH) ? R2D_SKELETON_MESH_LINKED : plain;
    return (attachment->type == REDDO2D_ATTACHMENT_MESH) ? R2D_SKELETON_MESH_ON : linked;
}

// 1 where a deform key takes an attachment of the type `type`
static int tree_deformed(unsigned int type)
{
    return (type == REDDO2D_ATTACHMENT_MESH) || (type == REDDO2D_ATTACHMENT_LINKEDMESH) ||
           (type == REDDO2D_ATTACHMENT_PATH) || (type == REDDO2D_ATTACHMENT_BOUNDINGBOX) ||
           (type == REDDO2D_ATTACHMENT_CLIPPING);
}

// Room in the table of the editor for `count` rows. 1, or 0 where the pool gives no larger cell and the table keeps its
// old rows
static int tree_room_taken(unsigned int count)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (count <= editor->tree_room)
    {
        return 1;
    }
    const size_t row_bytes = sizeof(R2dSkeletonTreeRow) + (3u * sizeof(unsigned int));
    char *const cell = g_platform_guard->persistent_buf_alloc((size_t)count * row_bytes, g_skeleton_owner);
    if (cell == NULL)
    {
        return 0;
    }
    if (editor->tree != NULL)
    {
        g_platform_guard->buf_release(editor->tree, g_skeleton_owner);
    }
    // The rows come first, then the shapes, the places and the rows on show. Each part is at the alignment of an
    // unsigned int
    editor->tree = (R2dSkeletonTreeRow *)(void *)cell;
    editor->tree_shapes = (unsigned int *)(void *)(cell + ((size_t)count * sizeof(R2dSkeletonTreeRow)));
    editor->tree_places = editor->tree_shapes + count;
    editor->tree_seen = editor->tree_places + count;
    editor->tree_room = count;
    return 1;
}

// The annotations of the row `from` into `row`: one for each constraint that moves its bone, or that has its bone or
// its `slot` as the target. A row under a skin has none
static void tree_noted(const Reddo2dSkeleton *skeleton, const Reddo2dTreeRow *from, int in_skin,
                       R2dSkeletonTreeRow *row)
{
    row->note_count = 0u;
    const int bone = from->kind == REDDO2D_TREE_BONE;
    if (in_skin || (!bone && (from->kind != REDDO2D_TREE_SLOT)))
    {
        return;
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const Reddo2dConstraint *const constraint = &skeleton->constraints[at];
        const int pathed = constraint->kind == REDDO2D_CONSTRAINT_PATH;
        const int targets = (constraint->kind != REDDO2D_CONSTRAINT_PHYSICS) && (pathed != bone) &&
                            (REDDO2D_SKELETON_INDEX(constraint->target) == from->place);
        int moves = 0;
        for (unsigned int link = 0u; bone && (link < constraint->links); link += 1u)
        {
            moves |= REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link + link]) == from->place;
        }
        if ((moves || targets) && (row->note_count < R2D_SKELETON_NOTES))
        {
            row->notes[row->note_count] = at | (moves ? 0u : R2D_SKELETON_NOTE_TARGET);
            row->note_count += 1u;
        }
    }
}

// the warning of the row `from`, and the kind and the color of the icon of a constraint, into `row`
static void tree_warned(const Reddo2dSkeleton *skeleton, const Reddo2dWarnings *warnings, const Reddo2dTreeRow *from,
                        R2dSkeletonTreeRow *row)
{
    const unsigned int place = from->place;
    row->warned = 0u;
    row->constraint = REDDO2D_NONE;
    row->constraint_bone = REDDO2D_NONE;
    if ((from->kind == REDDO2D_TREE_BONE) && (place < REDDO2D_BONES))
    {
        // one bit of a word, 0 or 1
        row->warned = (unsigned int)((warnings->bones[place / 64u] >> (place % 64u)) & 1ULL);
    }
    else if ((from->kind == REDDO2D_TREE_ATTACHMENT) && (place < skeleton->count.attachments))
    {
        row->warned = (unsigned int)EMBED_CALL(reddo2d_warning.attached, Reddo2dWarningCfg, .skeleton_read = skeleton,
                                               .warnings_read = warnings, .attachment = place);
    }
    else if ((from->kind == REDDO2D_TREE_CONSTRAINT) && (place < skeleton->count.constraints))
    {
        const Reddo2dConstraint *const constraint = &skeleton->constraints[place];
        const int colored = (constraint->kind == REDDO2D_CONSTRAINT_PATH) && (constraint->links != 0u);
        // one bit of a word, 0 or 1
        row->warned = (unsigned int)((warnings->constraints >> (place % 64u)) & 1ULL);
        row->constraint = constraint->kind;
        row->constraint_bone = colored ? REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link]) : REDDO2D_NONE;
    }
}

// The rows of the tree of `skeleton` into a temporary cell at their count. The attachments of the active skin stand
// under their placeholders, and its bones and constraints under it. Each row goes into the table of the editor with
// the name that it shows, and the cell goes back
static void tree_rows_made(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    SkeletonEditor *const editor = &g_skeleton_editor;
    // the tree takes the place of the active skin plus 1, and 0 for none
    const unsigned int skin = skeleton_editor_skin_of(skeleton);
    const unsigned int active = (skin != REDDO2D_NONE) ? (skin + 1u) : 0u;
    EMBED_CALL(reddo2d_pose.active, Reddo2dPoseCfg, .skeleton_read = skeleton, .skin = skin,
               .every_bone = !skeleton_editor_setting_on(R2D_SKELETON_SETTING_VIEWPORT_SKIN),
               .bones_out = editor->bones_shown, .constraints_out = editor->constraints_shown);
    const int hidden = skeleton_editor_setting_on(R2D_SKELETON_SETTING_TREE_SKIN);
    int skinned = 0;
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        skinned = skinned || (skeleton->bones[at].value[REDDO2D_BONE_SKIN] != 0.0);
    }
    editor->bones_skinned = skinned;
    skeleton_editor_bone_keys_read(skeleton);
    const unsigned int plain =
        EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = "default");
    const int defaulted = (plain != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(plain) == REDDO2D_SKELETON_SKIN);
    editor->skin_plain = defaulted ? REDDO2D_SKELETON_INDEX(plain) : REDDO2D_NONE;
    const int every_skin = skeleton_editor_setting_on(R2D_SKELETON_SETTING_SKIN_ATTACHMENTS);
    const unsigned int count =
        EMBED_CALL(reddo2d_tree.counted, Reddo2dTreeCfg, .skeleton_read = skeleton, .active = active,
                   .opened = editor->skins_opened, .every_skin = (unsigned int)(every_skin != 0));
    // the rows of the last read have the state of each arrow, and the room can take their cell away. The picked
    // attachment keeps its pick by its identity, as a new order of the slots moves its row
    const unsigned long long attachment =
        (editor->attachment_row < editor->rows) ? editor->tree[editor->attachment_row].id : 0ULL;
    const SkeletonFolds folds = skeleton_editor_folds_taken(0u);
    const SkeletonFolds hidden_folds = skeleton_editor_folds_taken(1u);
    if ((count > R2D_SKELETON_EDITOR_TREE_ROWS) || !tree_room_taken(count))
    {
        skeleton_editor_folds_ended(&hidden_folds);
        skeleton_editor_folds_ended(&folds);
        return;
    }
    Reddo2dTreeRow *const rows =
        g_platform_guard->temporary_buf_alloc((size_t)count * sizeof(Reddo2dTreeRow), g_skeleton_owner);
    if (rows == NULL)
    {
        // a larger cell holds no row yet
        editor->rows = 0u;
        editor->seen = 0u;
        skeleton_editor_folds_ended(&hidden_folds);
        skeleton_editor_folds_ended(&folds);
        return;
    }
    editor->rows = EMBED_CALL(reddo2d_tree.rows, Reddo2dTreeCfg, .skeleton_read = skeleton, .rows_out = rows,
                              .room = count, .deepest = R2D_SKELETON_EDITOR_TREE_DEEPEST, .active = active,
                              .opened = editor->skins_opened, .bones_shown = hidden ? editor->bones_shown : NULL,
                              .constraints_shown = hidden ? editor->constraints_shown : NULL,
                              .every_skin = (unsigned int)(every_skin != 0));
    skeleton_editor_drawn_followed(skeleton);
    skeleton_editor_constraint_picks_followed(skeleton);
    editor->group_row = REDDO2D_NONE;
    // the picked event keeps its pick by its name, and an edit of the text can move its place
    editor->event_picked = REDDO2D_NONE;
    editor->event_row = REDDO2D_NONE;
    editor->constraint_picked = REDDO2D_NONE;
    editor->slot_row = REDDO2D_NONE;
    editor->skin_row = REDDO2D_NONE;
    editor->link_row = REDDO2D_NONE;
    const char *const hidden_skin =
        (skeleton_editor_setting_on(R2D_SKELETON_SETTING_SKIN_NAMES) && (skin != REDDO2D_NONE))
            ? skeleton->skins[skin].name
            : "";
    // the rows under a skin follow its row, deeper than it
    int in_skin = 0;
    Reddo2dWarnings warnings;
    EMBED_CALL(reddo2d_warning.read, Reddo2dWarningCfg, .skeleton_read = skeleton, .warnings_out = &warnings);
    for (unsigned int at = 0u; at < editor->rows; at += 1u)
    {
        in_skin = (rows[at].kind == REDDO2D_TREE_SKIN) || (in_skin && (rows[at].depth > 1u));
        R2dSkeletonTreeRow *const row = &editor->tree[at];
        row->kind = rows[at].kind;
        row->depth = rows[at].depth;
        row->bone = (rows[at].kind == REDDO2D_TREE_BONE) ? rows[at].place : REDDO2D_NONE;
        row->line = rows[at].line;
        row->key_state = R2D_SKELETON_EDITOR_KEY_OFF;
        row->clip = R2D_SKELETON_TREE_CLIP_NONE;
        row->dot =
            (!in_skin && tree_skinned(skeleton, &rows[at])) ? R2D_SKELETON_TREE_DOT_SKIN : R2D_SKELETON_TREE_DOT_NONE;
        row->picked = 0u;
        editor->tree_places[at] = rows[at].place;
        editor->group_row = ((rows[at].kind == REDDO2D_TREE_GROUP) && (rows[at].place == editor->group_picked))
                                ? at
                                : editor->group_row;
        editor->slot_row = ((rows[at].kind == (editor->slot_drawn ? REDDO2D_TREE_DRAWN : REDDO2D_TREE_SLOT)) &&
                            (rows[at].place == editor->slot_picked))
                               ? at
                               : editor->slot_row;
        const int evented = (rows[at].kind == REDDO2D_TREE_EVENT) && (rows[at].place < skeleton->count.events) &&
                            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = skeleton->events[rows[at].place].name,
                                       .other = editor->event_name, .cap = REDDO2D_CHAIN_BYTES);
        editor->event_picked = evented ? rows[at].place : editor->event_picked;
        editor->event_row = evented ? at : editor->event_row;
        const int constrains = (rows[at].kind == REDDO2D_TREE_CONSTRAINT) &&
                               (rows[at].place < skeleton->count.constraints) &&
                               EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = skeleton->constraints[rows[at].place].name,
                                          .other = editor->constraint_name, .cap = REDDO2D_CHAIN_BYTES);
        editor->constraint_picked = constrains ? rows[at].place : editor->constraint_picked;
        // the picked skin keeps its pick by its name, and an edit of the text can move its place
        const int skinned = (rows[at].kind == REDDO2D_TREE_SKIN) && (rows[at].place < skeleton->count.skins) &&
                            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = skeleton->skins[rows[at].place].name,
                                       .other = editor->skin_picked, .cap = REDDO2D_CHAIN_BYTES);
        editor->skin_row = skinned ? at : editor->skin_row;
        const int attached =
            (rows[at].kind == REDDO2D_TREE_ATTACHMENT) && (rows[at].place < skeleton->count.attachments);
        row->mesh = attached ? tree_meshed(&skeleton->attachments[rows[at].place]) : R2D_SKELETON_MESH_NONE;
        row->wireframe =
            (attached && (skeleton->attachments[rows[at].place].value[REDDO2D_ATTACHMENT_WIREFRAME] != 0.0)) ? 1u : 0u;
        row->inherits = ((row->mesh == R2D_SKELETON_MESH_LINKED) &&
                         (skeleton->attachments[rows[at].place].value[REDDO2D_ATTACHMENT_TIMELINES] != 0.0))
                            ? 1u
                            : 0u;
        // the active skin has a row with no attachment under a placeholder that it does not fill
        const unsigned int vacant = (rows[at].kind == REDDO2D_TREE_VACANT) ? skin : REDDO2D_NONE;
        const unsigned int owner = attached ? skeleton->attachments[rows[at].place].skin : vacant;
        // the viewport shows an attachment of the skin `default` or of the active skin, and a deform takes such a one
        // alone
        const int deforms = attached && ((owner == editor->skin_plain) || (owner == skin)) &&
                            tree_deformed(skeleton->attachments[rows[at].place].type);
        const int owned = every_skin && (owner < skeleton->count.skins) && (owner != editor->skin_plain);
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = row->skin, .src = owned ? skeleton->skins[owner].name : "",
                   .cap = REDDO2D_CHAIN_BYTES);
        editor->tree_shapes[at] = deforms ? skeleton_editor_keyer(skeleton, rows[at].place) : REDDO2D_NONE;
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = row->name,
                   .src = tree_name_shown(skeleton, &rows[at], editor->skin_plain), .cap = REDDO2D_CHAIN_BYTES);
        row->hidden = tree_name_hidden(row->name, hidden_skin);
        skeleton_editor_link_found(at);
        tree_noted(skeleton, &rows[at], in_skin, row);
        tree_warned(skeleton, &warnings, &rows[at], row);
    }
    g_platform_guard->buf_release(rows, g_skeleton_owner);
    skeleton_editor_folds_put(&folds, &hidden_folds);
    for (unsigned int at = 0u; (attachment != 0ULL) && (at < editor->rows); at += 1u)
    {
        editor->attachment_row = (editor->tree[at].id == attachment) ? at : editor->attachment_row;
    }
    skeleton_editor_folds_ended(&hidden_folds);
    skeleton_editor_folds_ended(&folds);
    skeleton_editor_drawn_rows();
    skeleton_editor_hidden_read();
    skeleton_editor_visible_setup(skeleton);
    skeleton_editor_shape_followed(skeleton);
}

static void tree_text_read(const EachTextLengthCfg *args)
{
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = tree_rows_made, .context = NULL});
}

// the serial of the text that the rows come from
static unsigned long long s_tree_serial;

void skeleton_editor_tree_read(void)
{
    DocumentMarks marks;
    s_tree_serial = document_marks(g_skeleton_editor.key, &marks) ? marks.serial : 0ULL;
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = g_skeleton_editor.key, .each = tree_text_read,
                     .context = NULL);
}

int skeleton_editor_tree_followed(void)
{
    DocumentMarks marks;
    // the first bake of a file gives its first rows
    if ((g_skeleton_editor.rows == 0u) || !document_marks(g_skeleton_editor.key, &marks) ||
        (marks.serial == s_tree_serial))
    {
        return 0;
    }
    skeleton_editor_tree_read();
    return 1;
}

int skeleton_editor_bone_shown(unsigned int bone)
{
    const unsigned long long *const bits = g_skeleton_editor.bones_shown;
    // a place past the bones has no bit, and so shows
    return (bone >= REDDO2D_BONES) || (((bits[bone >> 6u] >> (bone & 63u)) & 1ULL) != 0ULL);
}

int skeleton_editor_active_kept(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key)
{
    if (REDDO2D_SKELETON_KIND(key->target) == REDDO2D_SKELETON_BONE)
    {
        return skeleton_editor_bone_shown(REDDO2D_SKELETON_INDEX(key->target));
    }
    return !REDDO2D_TIMELINE_ATTACHED(key->timeline) ||
           skeleton_editor_setting_on(R2D_SKELETON_SETTING_SKIN_ATTACHMENTS) ||
           (key->skin == g_skeleton_editor.skin_plain) || (key->skin == skeleton_editor_skin_of(skeleton));
}
