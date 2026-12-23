// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_bone_keys.c: the properties of the selected bones, as Spine gives them: Inherit, Length, Name and
// Select. The panel shows those of the bone of the cursor, or of the first selected bone. A change goes to each
// selected bone, as one step of undo. A property at its default has no key in the text.
//
// The three checks of Inherit are Rotation, Scale and Reflection. The bones of an IK constraint need the rotation and
// the scale of their parents, and thus Inherit takes no press for them.
//
// With Name on, the viewport always shows the name of the bone. With Select off, a press or a box in the viewport
// passes over the bone, and the tree still selects it. Length is a value of the setup pose, and so animate mode locks
// it. Inherit takes keys there (skeleton_editor_inherit.c)
#include "skeleton_editor_internal.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/platform/platform.h"

// the bytes that a key and its value add to a statement at most
#define BONE_KEYS_ADDS 64u
// the places after the point of a length, as a factor
#define BONE_KEYS_PLACES 100.0

// The properties of a bone as the text gives them. `bound` is 1 for a bone of an IK constraint
typedef struct
{
    unsigned int inherit;
    int bound;
    int named;
    int selects;
    int rooted;
    float length;
} BoneKeysRead;

// the write of a key: its word, and the word of the value for each bone, NULL for the default
typedef struct
{
    const char *key_word;
    const char *words[REDDO2D_BONES];
    unsigned long long picks[REDDO2D_POSE_BONE_WORDS];
    unsigned int line;
    SkeletonEditorRun run;
} BoneKeysWrite;

static BoneKeysRead s_bone_keys[REDDO2D_BONES];
static unsigned int s_bone_keys_count;
static R2dSkeletonBoneLook s_bone_looks[REDDO2D_BONES];
// the length on show, and the new length of each bone of a write
static char s_bone_length[R2D_SKELETON_FIELD_BYTES];
static char s_bone_lengths[REDDO2D_BONES][R2D_SKELETON_FIELD_BYTES];

void skeleton_editor_bone_keys_read(const Reddo2dSkeleton *skeleton)
{
    s_bone_keys_count = skeleton->count.bones;
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        const double *const value = skeleton->bones[at].value;
        s_bone_keys[at] = (BoneKeysRead){// a code of REDDO2D_INHERIT_* is a small whole number
                                         .inherit = (unsigned int)value[REDDO2D_BONE_INHERIT],
                                         .named = value[REDDO2D_BONE_NAME] != 0.0,
                                         .selects = value[REDDO2D_BONE_SELECT] != 0.0,
                                         .rooted = skeleton->bones[at].parent == REDDO2D_NONE,
                                         // a length of a few thousand pixels fits a float
                                         .length = (float)value[REDDO2D_BONE_LENGTH]};
    }
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        // a color of eight digits fits an unsigned int
        s_bone_looks[at].color = (unsigned int)skeleton->bones[at].value[REDDO2D_BONE_COLOR];
        s_bone_looks[at].constrained = 0u;
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_bone_looks[at].icon, .src = skeleton->bones[at].icon,
                   .cap = REDDO2D_CHAIN_BYTES);
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const Reddo2dConstraint *const constraint = &skeleton->constraints[at];
        const int chained = constraint->kind == REDDO2D_CONSTRAINT_IK;
        for (unsigned int link = 0u; link < constraint->links; link += 1u)
        {
            const unsigned int bone = REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link + link]);
            if (bone < skeleton->count.bones)
            {
                s_bone_keys[bone].bound |= chained;
                s_bone_looks[bone].constrained = 1u;
            }
        }
    }
}

int skeleton_editor_bone_named(unsigned int bone)
{
    return (bone < s_bone_keys_count) && s_bone_keys[bone].named;
}

int skeleton_editor_bone_selects(unsigned int bone)
{
    return (bone >= s_bone_keys_count) || s_bone_keys[bone].selects;
}

float skeleton_editor_bone_length(unsigned int bone)
{
    return (bone < s_bone_keys_count) ? s_bone_keys[bone].length : 0.0f;
}

int skeleton_editor_bone_rooted(unsigned int bone)
{
    return (bone >= s_bone_keys_count) || s_bone_keys[bone].rooted;
}

unsigned int skeleton_editor_bone_count(void)
{
    return s_bone_keys_count;
}

unsigned int skeleton_editor_bone_lead(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned long long line = skeleton_editor_cursor_line();
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; (line != 0ULL) && (at < editor->head.bones); at += 1u)
    {
        found = ((unsigned long long)editor->head.bone_lines[at] == line) ? at : found;
    }
    found = (found != REDDO2D_NONE) ? found : skeleton_editor_bone_first();
    return (found < s_bone_keys_count) ? found : REDDO2D_NONE;
}

// the bones of a change into `write`: the bone `lead` and each selected bone, without those that Inherit locks
static void bone_keys_picked(BoneKeysWrite *write, unsigned int lead, int inherits)
{
    write->line = g_skeleton_editor.head.bone_lines[lead];
    for (unsigned int at = 0u; at < s_bone_keys_count; at += 1u)
    {
        const int takes = ((at == lead) || skeleton_editor_bone_picked(at)) && !(inherits && s_bone_keys[at].bound);
        // a truth is 1 or 0
        write->picks[at / 64u] |= (unsigned long long)takes << (at % 64u);
    }
}

// the statements of the bones of the write in `skeleton` as one run
static void bone_keys_made(const Reddo2dSkeleton *skeleton, void *context)
{
    BoneKeysWrite *const write = (BoneKeysWrite *)context;
    const size_t room = (size_t)write->run.length + ((size_t)skeleton->count.bones * BONE_KEYS_ADDS);
    write->run.cell = g_platform_guard->temporary_buf_alloc(room, g_skeleton_owner);
    // a text that changed since the last read of the bones takes no write
    if ((write->run.cell == NULL) || (skeleton->count.bones != s_bone_keys_count))
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(write->run.cell, room);
    unsigned int places[2] = {0u, 0u};
    const int made =
        EMBED_CALL(reddo2d_edit_bone.keyed, Reddo2dEditCfg, .skeleton_read = skeleton, .text = write->run.text,
                   // a text under REDDO2D_FILE_BYTES fits an unsigned int
                   .length = (unsigned int)write->run.length, .vertex_picks = write->picks, .key_word = write->key_word,
                   .words_read = write->words, .out = &out, .places_out = places);
    skeleton_editor_run_made(&write->run, places, out.at, made ? write->line : 0u);
}

static void bone_keys_text_read(const EachTextLengthCfg *args)
{
    BoneKeysWrite *const write = (BoneKeysWrite *)args->context;
    write->run.text = args->text;
    write->run.length = args->length;
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = bone_keys_made, .context = write});
}

// The write put into the text of the view, with the cursor still on the statement of the bone on show. The rows of the
// tree and the properties follow the text before the next bake. 1 where the text changed
static int bone_keys_put(BoneKeysWrite *write)
{
    const char *const key = g_skeleton_editor.key;
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = bone_keys_text_read, .context = write);
    const unsigned int line = skeleton_editor_run_put(key, &write->run);
    if (line != 0u)
    {
        skeleton_editor_cursor_placed(key, line);
        skeleton_editor_tree_read();
    }
    return line != 0u;
}

int skeleton_editor_bone_key_put(const char *key_word, const char *word, unsigned int drag)
{
    const unsigned int lead = skeleton_editor_bone_lead();
    if (lead == REDDO2D_NONE)
    {
        return 0;
    }
    BoneKeysWrite write = {.key_word = key_word, .run = {.drag = drag}};
    bone_keys_picked(&write, lead, 0);
    for (unsigned int at = 0u; at < s_bone_keys_count; at += 1u)
    {
        write.words[at] = word;
    }
    return bone_keys_put(&write);
}

unsigned int skeleton_editor_bone_looks(const R2dSkeletonBoneLook **looks_out)
{
    *looks_out = s_bone_looks;
    return s_bone_keys_count;
}

int r2d_skeleton_bone_keys_turned(const R2dSkeletonEditorCfg *args)
{
    static const unsigned int s_checks[R2D_SKELETON_BONE_CHECKS] = {REDDO2D_EDIT_ROTATION, REDDO2D_EDIT_SCALE,
                                                                    REDDO2D_EDIT_REFLECTION};
    const unsigned int lead = skeleton_editor_bone_lead();
    R2dSkeletonBoneShown shown;
    skeleton_editor_bone_keys_shown(&shown);
    if ((lead == REDDO2D_NONE) || (args->at >= R2D_SKELETON_BONE_TURNS) || (((shown.locked >> args->at) & 1u) != 0u))
    {
        return 0;
    }
    const int on = ((shown.on >> args->at) & 1u) == 0u;
    const int inherits = args->at < R2D_SKELETON_BONE_CHECKS;
    if (!inherits)
    {
        // Name is off and Select is on by default
        const int name = args->at == R2D_SKELETON_BONE_NAME;
        const char *const word = name ? (on ? "true" : NULL) : (on ? NULL : "false");
        return skeleton_editor_bone_key_put(name ? "name" : "select", word, VIEW_DRAG_NONE);
    }
    BoneKeysWrite write = {.key_word = "inherit"};
    bone_keys_picked(&write, lead, inherits);
    const unsigned int check = s_checks[args->at];
    unsigned int codes[REDDO2D_BONES] = {0u};
    for (unsigned int at = 0u; at < s_bone_keys_count; at += 1u)
    {
        const unsigned int own = EMBED_CALL(reddo2d_edit_bone.checks, Reddo2dEditCfg,
                                            .options = skeleton_editor_inherit_shown(at, s_bone_keys[at].inherit));
        const unsigned int next = on ? (own | check) : (own & ~check);
        write.words[at] = EMBED_CALL(reddo2d_edit_bone.inherited, Reddo2dEditCfg, .options = next);
        codes[at] = EMBED_CALL(reddo2d_edit_bone.coded, Reddo2dEditCfg, .options = next);
    }
    return (g_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE)
               ? skeleton_editor_inherit_changed(write.picks, codes, 0)
               : bone_keys_put(&write);
}

int r2d_skeleton_bone_keys_keyed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const unsigned int lead = skeleton_editor_bone_lead();
    if (lead == REDDO2D_NONE)
    {
        return 0;
    }
    BoneKeysWrite write = {.key_word = NULL};
    bone_keys_picked(&write, lead, 1);
    unsigned int codes[REDDO2D_BONES] = {0u};
    for (unsigned int at = 0u; at < s_bone_keys_count; at += 1u)
    {
        codes[at] = skeleton_editor_inherit_shown(at, s_bone_keys[at].inherit);
    }
    return skeleton_editor_inherit_changed(write.picks, codes, 1);
}

const char *skeleton_editor_bone_length_text(void)
{
    const unsigned int lead = skeleton_editor_bone_lead();
    if ((lead == REDDO2D_NONE) || (g_skeleton_editor.mode != R2D_SKELETON_EDITOR_SETUP))
    {
        return NULL;
    }
    skeleton_editor_number_put(s_bone_keys[lead].length, BONE_KEYS_PLACES, s_bone_length);
    return s_bone_length;
}

// The length of each selected bone after the act `act` with the number `operand`. No length is below 0
static int bone_length_put(char act, float operand)
{
    const unsigned int lead = skeleton_editor_bone_lead();
    if ((lead == REDDO2D_NONE) || (g_skeleton_editor.mode != R2D_SKELETON_EDITOR_SETUP))
    {
        return 0;
    }
    BoneKeysWrite write = {.key_word = "length"};
    bone_keys_picked(&write, lead, 0);
    for (unsigned int at = 0u; at < s_bone_keys_count; at += 1u)
    {
        const float length = arith_max_f32(skeleton_editor_number_acted(act, s_bone_keys[at].length, operand), 0.0f);
        skeleton_editor_number_put(length, BONE_KEYS_PLACES, s_bone_lengths[at]);
        // a length that rounds to 0 is the default, and its text is a `0` alone
        const int none = (s_bone_lengths[at][0] == '0') && (s_bone_lengths[at][1] == '\0');
        write.words[at] = none ? NULL : s_bone_lengths[at];
    }
    return bone_keys_put(&write);
}

int skeleton_editor_bone_length_typed(const char *text, unsigned long long length)
{
    char act = '=';
    float number = 0.0f;
    return skeleton_editor_number_read(text, length, &act, &number) && bone_length_put(act, number);
}

int skeleton_editor_bone_length_stepped(float steps)
{
    return bone_length_put('+', steps);
}

void skeleton_editor_bone_keys_shown(R2dSkeletonBoneShown *shown_out)
{
    const unsigned int lead = skeleton_editor_bone_lead();
    *shown_out = (R2dSkeletonBoneShown){.length = NULL};
    // a picked `slot` shows its own properties
    if ((lead == REDDO2D_NONE) || (g_skeleton_editor.slot_picked != REDDO2D_NONE))
    {
        return;
    }
    const BoneKeysRead *const read = &s_bone_keys[lead];
    const unsigned int checks = EMBED_CALL(reddo2d_edit_bone.checks, Reddo2dEditCfg,
                                           .options = skeleton_editor_inherit_shown(lead, read->inherit));
    const int setup = g_skeleton_editor.mode == R2D_SKELETON_EDITOR_SETUP;
    const int inherited = (setup || skeleton_editor_inherit_animates()) && !read->bound;
    const unsigned int inherits = (1u << R2D_SKELETON_BONE_CHECKS) - 1u;
    const int reflects = (checks & (REDDO2D_EDIT_ROTATION | REDDO2D_EDIT_SCALE)) == REDDO2D_EDIT_ROTATION;
    shown_out->offered = 1;
    // the bits of the checks of Inherit are the first bits of the properties, in the same order
    shown_out->on = checks | (read->named ? (1u << R2D_SKELETON_BONE_NAME) : 0u) |
                    (read->selects ? (1u << R2D_SKELETON_BONE_SELECT) : 0u);
    shown_out->separating = skeleton_editor_inherit_animates();
    shown_out->separate = skeleton_editor_separate_tools(lead);
    shown_out->inherit_state = read->bound ? R2D_SKELETON_EDITOR_KEY_OFF : skeleton_editor_inherit_state(lead);
    shown_out->locked = inherited ? (reflects ? 0u : (1u << R2D_SKELETON_BONE_REFLECTION)) : inherits;
    skeleton_editor_number_put(read->length, BONE_KEYS_PLACES, s_bone_length);
    shown_out->length = s_bone_length;
    shown_out->length_locked = !setup;
    shown_out->color = s_bone_looks[lead].color;
    shown_out->icon = s_bone_looks[lead].icon;
}
_Static_assert((REDDO2D_EDIT_ROTATION == (1u << R2D_SKELETON_BONE_ROTATION)) &&
                   (REDDO2D_EDIT_SCALE == (1u << R2D_SKELETON_BONE_SCALE)) &&
                   (REDDO2D_EDIT_REFLECTION == (1u << R2D_SKELETON_BONE_REFLECTION)),
               "skeleton_editor_bone_keys.c: the bits of Inherit are the bits of its properties");
