// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_duplicate.c: Duplicate of Spine for the picked skin. A press on a skin in the tree picks it by its
// name, and Duplicate then shows under the tree. Duplicate opens a pane with the options that the skin has a use for.
//
// Linked meshes shows for a skin with a mesh, and Inherit deform shows while Linked meshes is on. Duplicate keys shows
// for a skin with deform keys. Rename attachments shows for a skin with an image. The options that are on stay on for
// the next skin. OK puts the new skin into the text as one step of undo (edit_duplicate.c), and Cancel closes the pane
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

// the bytes that a copied statement adds at most, past its own bytes: three names, a number and the words between them
#define DUPLICATE_ADDS ((3u * REDDO2D_CHAIN_BYTES) + 64u)

// the read of a duplicate: the run of the text that it changes, and the name of the new skin
typedef struct
{
    SkeletonEditorRun run;
    char name[REDDO2D_CHAIN_BYTES];
} DuplicateRead;

// the place of the picked skin in `skeleton`, REDDO2D_NONE where no skin has its name
static unsigned int duplicate_skin_found(const Reddo2dSkeleton *skeleton)
{
    const char *const name = g_skeleton_editor.skin_picked;
    const unsigned int found = (name[0] != '\0') ? EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg,
                                                              .skeleton_read = skeleton, .name = name)
                                                 : REDDO2D_NONE;
    return ((found != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(found) == REDDO2D_SKELETON_SKIN))
               ? REDDO2D_SKELETON_INDEX(found)
               : REDDO2D_NONE;
}

// the options that the picked skin of `skeleton` has a use for, into the bits at `context`
static void duplicate_offers_read(const Reddo2dSkeleton *skeleton, void *context)
{
    const unsigned int skin = duplicate_skin_found(skeleton);
    unsigned int offers = 0u;
    for (unsigned int at = 0u; (skin != REDDO2D_NONE) && (at < skeleton->count.attachments); at += 1u)
    {
        const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        const int mesh = attachment->type == REDDO2D_ATTACHMENT_MESH;
        const int imaged = mesh || (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH) ||
                           ((attachment->type == REDDO2D_ATTACHMENT_REGION) && (attachment->shapes == 0u));
        const int held = attachment->skin == skin;
        offers |= (held && mesh) ? (REDDO2D_DUPLICATE_LINKED | REDDO2D_DUPLICATE_INHERIT) : 0u;
        offers |= (held && imaged) ? REDDO2D_DUPLICATE_RENAME : 0u;
    }
    for (unsigned int at = 0u; (skin != REDDO2D_NONE) && (at < skeleton->count.keys); at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[at];
        offers |= ((key->timeline == REDDO2D_TIMELINE_DEFORM) && (key->skin == skin)) ? REDDO2D_DUPLICATE_KEYS : 0u;
    }
    *(unsigned int *)context = offers;
}

static void duplicate_offers_text(const EachTextLengthCfg *args)
{
    (void)skeleton_editor_read(&(SkeletonEditorRead){
        .text = args->text, .length = args->length, .use = duplicate_offers_read, .context = args->context});
}

unsigned int skeleton_editor_duplicate_offers(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const int linked = (editor->duplicate_options & REDDO2D_DUPLICATE_LINKED) != 0u;
    // Inherit deform is an option of Linked meshes
    return editor->duplicate_offers & (linked ? ~0u : ~REDDO2D_DUPLICATE_INHERIT);
}

int r2d_skeleton_duplicate_opened(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (editor->skin_picked[0] == '\0')
    {
        return 0;
    }
    editor->duplicate_offers = 0u;
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = duplicate_offers_text,
                     .context = &editor->duplicate_offers);
    editor->duplicate_open = 1;
    return 1;
}

void r2d_skeleton_duplicate_closed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    g_skeleton_editor.duplicate_open = 0;
}

void r2d_skeleton_duplicate_turned(const R2dSkeletonEditorCfg *args)
{
    // the options are the 4 bits of REDDO2D_DUPLICATE_*, and so the shift stays inside the word
    const unsigned int option = (args->at < R2D_SKELETON_DUPLICATE_OPTIONS) ? (1u << args->at) : 0u;
    g_skeleton_editor.duplicate_options ^= option & skeleton_editor_duplicate_offers();
}

// the place in the text of the run of the line `line` from 1, the end of the text for 0
static Position duplicate_place(const SkeletonEditorRun *run, unsigned int line)
{
    Position place = {(unsigned long long)line - 1ULL, 0ULL};
    if (line == 0u)
    {
        skeleton_editor_text_end(run->text, run->length, &place.line, &place.col);
    }
    return place;
}

void skeleton_editor_run_made(SkeletonEditorRun *run, const unsigned int *places, size_t bytes, unsigned int line)
{
    run->ends[0] = duplicate_place(run, places[0]);
    run->ends[1] = duplicate_place(run, places[1]);
    run->bytes = bytes;
    run->line = line;
}

unsigned int skeleton_editor_run_put(const char *key, SkeletonEditorRun *run)
{
    int taken = 0;
    if (run->line != 0u)
    {
        const ViewInput put = {.type = VIEW_REPLACE,
                               .text = run->cell,
                               .length = run->bytes,
                               .from = run->ends[0],
                               .to = run->ends[1],
                               .drag = VIEW_DRAG_NONE};
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
        taken = EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &put, .err_msg = &err_msg) != 0;
    }
    if (run->cell != NULL)
    {
        g_platform_guard->buf_release(run->cell, g_skeleton_owner);
        run->cell = NULL;
    }
    return taken ? run->line : 0u;
}

// The change of the duplicate of `skeleton` into a cell of the temporary tier. A copied statement is a statement of the
// text with new names. Thus the text twice, with the names of each copy, bounds the change
static void duplicate_made(const Reddo2dSkeleton *skeleton, void *context)
{
    DuplicateRead *const read = (DuplicateRead *)context;
    const unsigned int skin = duplicate_skin_found(skeleton);
    const unsigned int options = g_skeleton_editor.duplicate_options & skeleton_editor_duplicate_offers();
    if (skin == REDDO2D_NONE)
    {
        return;
    }
    const size_t keys = ((options & REDDO2D_DUPLICATE_KEYS) != 0u) ? skeleton->count.keys : 0u;
    // a text is under REDDO2D_FILE_BYTES, and so the bytes are far inside a size
    const size_t room =
        (2u * (size_t)read->run.length) + (((size_t)skeleton->count.attachments + keys + 2u) * DUPLICATE_ADDS);
    read->run.cell = g_platform_guard->temporary_buf_alloc(room, g_skeleton_owner);
    if (read->run.cell == NULL)
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(read->run.cell, room);
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    const int made = EMBED_CALL(reddo2d_edit.skin_duplicated, Reddo2dEditCfg, .skeleton_read = skeleton,
                                // a text under REDDO2D_FILE_BYTES fits an unsigned int
                                .text = read->run.text, .length = (unsigned int)read->run.length, .skin = skin,
                                .options = options, .out = &out, .places_out = places, .lines_out = &line,
                                .name_out = read->name, .owner = g_skeleton_owner);
    skeleton_editor_run_made(&read->run, places, out.at, made ? line : 0u);
}

static void duplicate_text_read(const EachTextLengthCfg *args)
{
    DuplicateRead *const read = (DuplicateRead *)args->context;
    read->run.text = args->text;
    read->run.length = args->length;
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = duplicate_made, .context = read});
}

unsigned int r2d_skeleton_duplicate_put(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (!editor->duplicate_open)
    {
        return 0u;
    }
    editor->duplicate_open = 0;
    DuplicateRead read = {.run = {.line = 0u}};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = duplicate_text_read,
                     .context = &read);
    const unsigned int line = skeleton_editor_run_put(args->key, &read.run);
    if (line != 0u)
    {
        // the new skin becomes the pick, and the next read of the tree finds its row
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->skin_picked, .src = read.name, .bytes = sizeof(read.name));
        editor->skin_row = REDDO2D_NONE;
    }
    return line;
}
