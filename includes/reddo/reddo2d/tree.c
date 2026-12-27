// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tree.c: the rows of the tree of a skeleton. A counting sort puts the child bones and the slots of each bone in the
// order of the file, once. A walk with a stack then puts each bone, its slots and their attachments. The attachments
// of a `slot` in a skin are one run of the sorted attachments, which a binary search finds. A placeholder is the first
// attachment of its name in the skins after `default`, and a binary search of each skin before it finds that. A
// `placeholder` statement gives a placeholder too, and its record has no skin.
//
// The bones and the constraints of the active skin and of each opened skin show under it
#include "tree.h"

#include "constraint_order.h"
#include "tree_folder.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the titles of the groups, as Spine names them, and the words of the kinds
static const char *const s_groups[REDDO2D_TREE_GROUPS] = {"Skins",      "Constraints", "Events", "Animations",
                                                          "Draw Order", "Images",      "Audio"};
static const char *const s_kinds[REDDO2D_TREE_KINDS] = {
    "bone",      "slot",        "attachment", "group", "skin",  "constraint", "event",
    "animation", "placeholder", "attachment", "slot",  "image", "audio",      "folder"};

// The rows as the walk puts them: the skeleton, the rows and their room and count, and the deepest depth. The skin
// `default` and the active skin follow, REDDO2D_NONE for none, and the opened skins. Then come the child bones and the
// slots of each bone, each list from its first place, as the counting sort lays them
typedef struct
{
    const Reddo2dSkeleton *skeleton;
    Reddo2dTreeRow *rows;
    unsigned int room;
    unsigned int count;
    unsigned int deepest;
    unsigned int plain;
    unsigned int active;
    int every_skin;
    // the skins that show with `every_skin`, a bit for each
    unsigned long long listed;
    unsigned long long opened;
    const unsigned long long *bones_shown;
    const unsigned long long *constraints_shown;
    const unsigned int *order;
    int slot_folders;
    unsigned int child_first[REDDO2D_BONES + 1u];
    unsigned int child[REDDO2D_BONES];
    unsigned int slot_first[REDDO2D_BONES + 1u];
    unsigned int slot[REDDO2D_SLOTS];
} TreeWalk;

// 1 where the skin `skin` shows its bones and its constraints: the active skin, at the place `active` less 1, and each
// skin of a bit in `opened`. A skin is under REDDO2D_SKINS, and so the shift stays inside the word
static int tree_skin_open(unsigned int active, unsigned long long opened, unsigned int skin)
{
    return ((skin + 1u) == active) || (((opened >> (skin & 63u)) & 1ULL) != 0ULL);
}

// the count of the files of a node, 0 for a node with no list
static unsigned int tree_files(const Reddo2dMediaFiles *files)
{
    return (files != EMBED_NULL) ? files->count : 0u;
}

// the last link of the chain `chain`, the whole chain where it has no dot
static const char *tree_link_last(const char *chain)
{
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = chain, .cap = REDDO2D_CHAIN_BYTES, .byte = '.');
    return (dot != EMBED_NULL) ? (dot + 1) : chain;
}

// the name of the record `place` of the kind `kind`: a skin, a constraint, an event, an animation, or a `slot`
static const char *tree_record_name(const Reddo2dSkeleton *skeleton, unsigned int kind, unsigned int place)
{
    switch (kind)
    {
    case REDDO2D_TREE_SLOT:
    case REDDO2D_TREE_DRAWN:
        return tree_link_last(skeleton->slots[place].name);
    case REDDO2D_TREE_SKIN:
        return skeleton->skins[place].name;
    case REDDO2D_TREE_CONSTRAINT:
        return skeleton->constraints[place].name;
    case REDDO2D_TREE_EVENT:
        return skeleton->events[place].name;
    default:
        return skeleton->animations[place].name;
    }
}

// the count of the folders in the names of the `count` records of the kind `kind`, each folder once for each record
static unsigned int tree_folders_counted(const Reddo2dSkeleton *skeleton, unsigned int kind, unsigned int count)
{
    unsigned int folders = 0u;
    for (unsigned int place = 0u; place < count; place += 1u)
    {
        folders += EMBED_CALL(reddo2d_tree_folder.depth, Reddo2dTreeFolderCfg,
                              .name = tree_record_name(skeleton, kind, place));
    }
    return folders;
}

unsigned int reddo2d_tree_counted(const Reddo2dTreeCfg *args)
{
    const Reddo2dSkeletonCounts *const count = &args->skeleton_read->count;
    // An attachment can show twice, under its placeholder and as the first of the placeholder. The names of the active
    // skin and of each opened skin show under it too. Where every skin shows, the active skin has a row under each
    // placeholder at most
    unsigned int named = 0u;
    for (unsigned int skin = 0u; skin < count->skins; skin += 1u)
    {
        named += tree_skin_open(args->active, args->opened, skin) ? args->skeleton_read->skins[skin].links : 0u;
    }
    const unsigned int each = (args->every_skin != 0u) ? 3u : 2u;
    const unsigned int folders =
        (((args->slot_folders != 0u) ? 2u : 1u) *
         tree_folders_counted(args->skeleton_read, REDDO2D_TREE_DRAWN, count->slots)) +
        tree_folders_counted(args->skeleton_read, REDDO2D_TREE_SKIN, count->skins) +
        tree_folders_counted(args->skeleton_read, REDDO2D_TREE_CONSTRAINT, count->constraints) +
        tree_folders_counted(args->skeleton_read, REDDO2D_TREE_EVENT, count->events) +
        tree_folders_counted(args->skeleton_read, REDDO2D_TREE_ANIMATION, count->animations);
    return REDDO2D_TREE_GROUPS + folders + count->bones + (2u * count->slots) + (each * count->attachments) +
           count->skins + count->constraints + count->events + count->animations + named +
           tree_files(args->images_read) + tree_files(args->audio_read);
}

// a row put where the room holds it, at its depth or the deepest
static void tree_put(TreeWalk *walk, unsigned int kind, unsigned int place, unsigned int depth, unsigned int line)
{
    if (walk->count < walk->room)
    {
        walk->rows[walk->count] = (Reddo2dTreeRow){
            .kind = kind, .place = place, .depth = (depth < walk->deepest) ? depth : walk->deepest, .line = line};
        walk->count += 1u;
    }
}

// The rows of the folders over the record `place` of the kind `kind`, the first one at `depth`. The folders that it has
// in common with the record named `before` stand already. The answer is the depth of the record
static unsigned int tree_folders_put(TreeWalk *walk, unsigned int kind, unsigned int place, const char *before,
                                     unsigned int depth)
{
    const char *const name = tree_record_name(walk->skeleton, kind, place);
    const unsigned int shared =
        EMBED_CALL(reddo2d_tree_folder.shared, Reddo2dTreeFolderCfg, .name = name, .other = before);
    unsigned int at = depth;
    unsigned int end = EMBED_CALL(reddo2d_tree_folder.next, Reddo2dTreeFolderCfg, .name = name);
    while (end != 0u)
    {
        if ((end > shared) && (walk->count < walk->room))
        {
            tree_put(walk, REDDO2D_TREE_FOLDER, place, at, 0u);
            walk->rows[walk->count - 1u].records = kind;
            walk->rows[walk->count - 1u].path = end;
        }
        at += 1u;
        end = EMBED_CALL(reddo2d_tree_folder.next, Reddo2dTreeFolderCfg, .name = name, .from = end);
    }
    return at;
}

// The first place in the attachments at or past the skin `skin` and the `slot` `slot`, by a binary search over the
// order of skin and `slot`
static unsigned int tree_attachments_from(const Reddo2dSkeleton *skeleton, unsigned int skin, unsigned int slot)
{
    unsigned int low = 0u;
    unsigned int high = skeleton->count.attachments;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const Reddo2dAttachment *const one = &skeleton->attachments[middle];
        const int before = (one->skin < skin) || ((one->skin == skin) && (one->slot < slot));
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    return low;
}

// the attachment of the skin `skin` and the `slot` `slot` named `name`, REDDO2D_NONE where the skin has none
static unsigned int tree_attachment_found(const Reddo2dSkeleton *skeleton, unsigned int skin, unsigned int slot,
                                          const char *name)
{
    return EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .skin = skin,
                      .slot = slot, .name = name);
}

// 1 where a skin before `skin` but `default` gives the `slot` `slot` an attachment named `name`, else 0
static int tree_named_before(const TreeWalk *walk, unsigned int skin, unsigned int slot, const char *name)
{
    int named = 0;
    for (unsigned int prior = 0u; !named && (prior < skin); prior += 1u)
    {
        named = (prior != walk->plain) && (tree_attachment_found(walk->skeleton, prior, slot, name) != REDDO2D_NONE);
    }
    return named;
}

// The end of the run of the attachments of the skin `skin` and the `slot` `slot` that starts at `from`
static unsigned int tree_run_end(const Reddo2dSkeleton *skeleton, unsigned int skin, unsigned int slot,
                                 unsigned int from)
{
    const Reddo2dAttachment *const attachments = skeleton->attachments;
    unsigned int end = from;
    while ((end < skeleton->count.attachments) && (attachments[end].skin == skin) && (attachments[end].slot == slot))
    {
        end += 1u;
    }
    return end;
}

// The placeholder of the attachment `one` of the `slot` `slot` at `depth`. The attachment of the active skin with its
// name stands one deeper under it. Where the walk shows every skin, that of each skin but `default` stands there. The
// active skin then has a row there with no attachment too, as in Spine
static void tree_placeholder_put(TreeWalk *walk, unsigned int slot, unsigned int depth, unsigned int one)
{
    const Reddo2dSkeleton *const skeleton = walk->skeleton;
    const Reddo2dAttachment *const attachments = skeleton->attachments;
    tree_put(walk, REDDO2D_TREE_PLACEHOLDER, one, depth, attachments[one].line);
    // the skins to look in are each skin, or the active skin alone, or none
    const unsigned int skins = skeleton->count.skins;
    const unsigned int first = walk->every_skin ? 0u : ((walk->active != REDDO2D_NONE) ? walk->active : skins);
    const unsigned int end = walk->every_skin ? skins : ((first < skins) ? (first + 1u) : first);
    for (unsigned int skin = first; skin < end; skin += 1u)
    {
        // the skins are under REDDO2D_SKINS, and thus the shift stays inside the word
        const int listed = (skin == walk->active) || (((walk->listed >> (skin % 64u)) & 1ULL) != 0ULL);
        const unsigned int shown = (listed && (skin != walk->plain))
                                       ? tree_attachment_found(skeleton, skin, slot, attachments[one].name)
                                       : REDDO2D_NONE;
        if (shown != REDDO2D_NONE)
        {
            tree_put(walk, REDDO2D_TREE_ATTACHMENT, shown, depth + 1u, attachments[shown].line);
        }
        else if (walk->every_skin && (skin == walk->active) && (skin != walk->plain))
        {
            tree_put(walk, REDDO2D_TREE_VACANT, one, depth + 1u, attachments[one].line);
        }
    }
}

// The attachments of the `slot` `slot` at `depth`: those of the skin `default` first. Then come the placeholders of
// the `placeholder` statements, and last the placeholders of the names that only the other skins give
static void tree_slot_put(TreeWalk *walk, unsigned int slot, unsigned int depth)
{
    const Reddo2dSkeleton *const skeleton = walk->skeleton;
    const Reddo2dAttachment *const attachments = skeleton->attachments;
    const unsigned int plain_from =
        (walk->plain != REDDO2D_NONE) ? tree_attachments_from(skeleton, walk->plain, slot) : 0u;
    const unsigned int plain_end =
        (walk->plain != REDDO2D_NONE) ? tree_run_end(skeleton, walk->plain, slot, plain_from) : 0u;
    for (unsigned int one = plain_from; one < plain_end; one += 1u)
    {
        tree_put(walk, REDDO2D_TREE_ATTACHMENT, one, depth, attachments[one].line);
    }
    // a placeholder of a statement has no skin, and the sort puts it after the attachments of each skin
    const unsigned int stub_from = tree_attachments_from(skeleton, REDDO2D_NONE, slot);
    const unsigned int stub_end = tree_run_end(skeleton, REDDO2D_NONE, slot, stub_from);
    for (unsigned int one = stub_from; one < stub_end; one += 1u)
    {
        tree_placeholder_put(walk, slot, depth, one);
    }
    for (unsigned int skin = 0u; skin < skeleton->count.skins; skin += 1u)
    {
        const unsigned int from = tree_attachments_from(skeleton, skin, slot);
        const unsigned int end = (skin != walk->plain) ? tree_run_end(skeleton, skin, slot, from) : from;
        for (unsigned int one = from; one < end; one += 1u)
        {
            const int stubbed =
                tree_attachment_found(skeleton, REDDO2D_NONE, slot, attachments[one].name) != REDDO2D_NONE;
            if (!stubbed && !tree_named_before(walk, skin, slot, attachments[one].name))
            {
                tree_placeholder_put(walk, slot, depth, one);
            }
        }
    }
}

// The bone `bone` at `depth`, then each of its slots one deeper, and the attachments and the placeholders of each
// `slot` under it. In their folders, a folder stands at its first `slot` with all of its slots of the bone
static void tree_bone_put(TreeWalk *walk, unsigned int bone, unsigned int depth)
{
    const Reddo2dSkeleton *const skeleton = walk->skeleton;
    tree_put(walk, REDDO2D_TREE_BONE, bone, depth, skeleton->bones[bone].line);
    const unsigned int first = walk->slot_first[bone];
    const unsigned int count = walk->slot_first[bone + 1u] - first;
    unsigned int order[REDDO2D_SLOTS];
    const char *names[REDDO2D_SLOTS];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        order[at] = at;
        names[at] = tree_record_name(skeleton, REDDO2D_TREE_SLOT, walk->slot[first + at]);
    }
    if (walk->slot_folders && (count != 0u))
    {
        EMBED_CALL(reddo2d_tree_folder.grouped, Reddo2dTreeFolderCfg, .names_read = names, .count = count,
                   .order_out = order);
    }
    const char *before = "";
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int slot = walk->slot[first + order[at]]; // NOSONAR
        const unsigned int deeper =
            walk->slot_folders ? tree_folders_put(walk, REDDO2D_TREE_SLOT, slot, before, depth + 1u) : (depth + 1u);
        before = names[order[at]];
        tree_put(walk, REDDO2D_TREE_SLOT, slot, deeper, skeleton->slots[slot].line);
        tree_slot_put(walk, slot, deeper + 1u);
    }
}

// The child bones and the slots of each bone laid by a counting sort. Each list keeps the order of the file. A root
// bone has no parent and is in no list
static void tree_lists_laid(TreeWalk *walk)
{
    const Reddo2dSkeleton *const skeleton = walk->skeleton;
    const unsigned int bones = skeleton->count.bones;
    for (unsigned int at = 0u; at <= bones; at += 1u)
    {
        walk->child_first[at] = 0u;
        walk->slot_first[at] = 0u;
    }
    for (unsigned int at = 0u; at < bones; at += 1u)
    {
        const unsigned int parent = skeleton->bones[at].parent;
        if (parent < bones)
        {
            walk->child_first[parent + 1u] += 1u;
        }
    }
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        walk->slot_first[skeleton->slots[at].bone + 1u] += 1u;
    }
    for (unsigned int at = 0u; at < bones; at += 1u)
    {
        walk->child_first[at + 1u] += walk->child_first[at];
        walk->slot_first[at + 1u] += walk->slot_first[at];
    }
    // each list fills from its first place, and the fill moves each first place to the end of its list
    for (unsigned int at = 0u; at < bones; at += 1u)
    {
        const unsigned int parent = skeleton->bones[at].parent;
        if (parent < bones)
        {
            walk->child[walk->child_first[parent]] = at;
            walk->child_first[parent] += 1u;
        }
    }
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        const unsigned int bone = skeleton->slots[at].bone;
        walk->slot[walk->slot_first[bone]] = at;
        walk->slot_first[bone] += 1u;
    }
    // the first place of each list is the end of the list before it
    for (unsigned int at = bones; at > 0u; at -= 1u)
    {
        walk->child_first[at] = walk->child_first[at - 1u];
        walk->slot_first[at] = walk->slot_first[at - 1u];
    }
    walk->child_first[0] = 0u;
    walk->slot_first[0] = 0u;
}

// 1 where the bit of `place` in `bits` is on, or where `bits` is EMBED_NULL
static int tree_shown(const unsigned long long *bits, unsigned int place)
{
    return (bits == EMBED_NULL) || (((bits[place >> 6u] >> (place & 63u)) & 1ULL) != 0ULL);
}

// Each root bone and the bones under it, depth first, by a stack of each bone and the next of its children. A bone
// that is not shown leaves out the bones under it too
static void tree_bones_put(TreeWalk *walk)
{
    const Reddo2dSkeleton *const skeleton = walk->skeleton;
    unsigned int stack[REDDO2D_BONES];
    unsigned int next[REDDO2D_BONES];
    for (unsigned int root = 0u; root < skeleton->count.bones; root += 1u)
    {
        if ((skeleton->bones[root].parent < skeleton->count.bones) || !tree_shown(walk->bones_shown, root))
        {
            continue;
        }
        tree_bone_put(walk, root, 0u);
        stack[0] = root;
        next[0] = walk->child_first[root];
        unsigned int top = 1u;
        while (top > 0u)
        {
            const unsigned int bone = stack[top - 1u];
            if (next[top - 1u] >= walk->child_first[bone + 1u])
            {
                top -= 1u;
                continue;
            }
            const unsigned int child = walk->child[next[top - 1u]];
            next[top - 1u] += 1u;
            if (!tree_shown(walk->bones_shown, child))
            {
                continue;
            }
            tree_bone_put(walk, child, top);
            // A parent comes before its child. Thus the depth of a chain stays under the count of the bones
            stack[top] = child;
            next[top] = walk->child_first[child];
            top += 1u;
        }
    }
}

// the line of the record `place` of the kind `kind`, a skin, a constraint, an event or an animation
static unsigned int tree_record_line(const Reddo2dSkeleton *skeleton, unsigned int kind, unsigned int place)
{
    switch (kind)
    {
    case REDDO2D_TREE_SKIN:
        return skeleton->skins[place].line;
    case REDDO2D_TREE_CONSTRAINT:
        return skeleton->constraints[place].line;
    case REDDO2D_TREE_EVENT:
        return skeleton->events[place].line;
    default:
        return skeleton->animations[place].line;
    }
}

_Static_assert((REDDO2D_ANIMATIONS <= REDDO2D_TREE_FOLDER_NAMES) && (REDDO2D_SKINS <= REDDO2D_TREE_FOLDER_NAMES) &&
                   (REDDO2D_CONSTRAINTS <= REDDO2D_TREE_FOLDER_NAMES),
               "tree.c: the order of a group has room for each of its records");

// The order of the `count` records of the kind `kind` in their group into `order`. The constraints stand in the order
// in which they apply. The other records stand in the order of the file, each folder in one run
static void tree_order_read(const Reddo2dSkeleton *skeleton, unsigned int kind, unsigned int count, unsigned int *order)
{
    if (kind == REDDO2D_TREE_CONSTRAINT)
    {
        constraint_order_read(skeleton, order);
        return;
    }
    const char *names[REDDO2D_TREE_FOLDER_NAMES];
    for (unsigned int place = 0u; place < count; place += 1u)
    {
        names[place] = tree_record_name(skeleton, kind, place);
    }
    EMBED_CALL(reddo2d_tree_folder.grouped, Reddo2dTreeFolderCfg, .names_read = names, .count = count,
               .order_out = order);
}

// the group `group` with its `count` records of the kind `kind` under it, in their folders
static void tree_group_put(TreeWalk *walk, unsigned int group, unsigned int kind, unsigned int count)
{
    tree_put(walk, REDDO2D_TREE_GROUP, group, 0u, (count > 0u) ? tree_record_line(walk->skeleton, kind, 0u) : 0u);
    unsigned int order[REDDO2D_TREE_FOLDER_NAMES];
    tree_order_read(walk->skeleton, kind, count, order);
    const char *before = "";
    for (unsigned int place = 0u; place < count; place += 1u)
    {
        const unsigned int at = order[place];
        if ((kind != REDDO2D_TREE_CONSTRAINT) || tree_shown(walk->constraints_shown, at))
        {
            const unsigned int depth = tree_folders_put(walk, kind, at, before, 1u);
            tree_put(walk, kind, at, depth, tree_record_line(walk->skeleton, kind, at));
            before = tree_record_name(walk->skeleton, kind, at);
        }
    }
}

// The group Draw Order with each `slot` under it, in their folders. The last `slot` of the order draws in front, and
// it stands first
static void tree_order_put(TreeWalk *walk)
{
    const Reddo2dSkeleton *const skeleton = walk->skeleton;
    const unsigned int slots = skeleton->count.slots;
    tree_put(walk, REDDO2D_TREE_GROUP, REDDO2D_TREE_DRAW_ORDER, 0u,
             (slots > 0u) ? skeleton->slots[slots - 1u].line : 0u);
    const char *before = "";
    for (unsigned int at = slots; at > 0u; at -= 1u)
    {
        const unsigned int slot = (walk->order != EMBED_NULL) ? walk->order[at - 1u] : (at - 1u);
        const unsigned int depth = tree_folders_put(walk, REDDO2D_TREE_DRAWN, slot, before, 1u);
        tree_put(walk, REDDO2D_TREE_DRAWN, slot, depth, skeleton->slots[slot].line);
        before = tree_record_name(skeleton, REDDO2D_TREE_DRAWN, slot);
    }
}

// The group Skins with each skin under it. The bones and the constraints of the active skin and of each opened skin
// follow its row, one deeper, in the order of its keys. Each keeps the line of its own statement
static void tree_skins_put(TreeWalk *walk)
{
    const Reddo2dSkeleton *const skeleton = walk->skeleton;
    const unsigned int skins = skeleton->count.skins;
    tree_put(walk, REDDO2D_TREE_GROUP, REDDO2D_TREE_SKINS, 0u, (skins > 0u) ? skeleton->skins[0].line : 0u);
    unsigned int order[REDDO2D_TREE_FOLDER_NAMES];
    tree_order_read(skeleton, REDDO2D_TREE_SKIN, skins, order);
    const char *before = "";
    for (unsigned int place_at = 0u; place_at < skins; place_at += 1u)
    {
        const unsigned int skin = order[place_at];
        const Reddo2dSkin *const record = &skeleton->skins[skin];
        const unsigned int depth = tree_folders_put(walk, REDDO2D_TREE_SKIN, skin, before, 1u);
        before = record->name;
        tree_put(walk, REDDO2D_TREE_SKIN, skin, depth, record->line);
        const unsigned int links =
            tree_skin_open((walk->active != REDDO2D_NONE) ? (walk->active + 1u) : 0u, walk->opened, skin)
                ? record->links
                : 0u;
        for (unsigned int at = 0u; at < links; at += 1u)
        {
            const unsigned int place = skeleton->links[record->first_link + at];
            const unsigned int index = REDDO2D_SKELETON_INDEX(place);
            const int bone = REDDO2D_SKELETON_KIND(place) == REDDO2D_SKELETON_BONE;
            tree_put(walk, bone ? REDDO2D_TREE_BONE : REDDO2D_TREE_CONSTRAINT, index, depth + 1u,
                     bone ? skeleton->bones[index].line : skeleton->constraints[index].line);
        }
    }
}

// The group `group` of the files of a node with each file under it. No statement makes a file, and so each row has
// the line 0
static void tree_files_put(TreeWalk *walk, unsigned int group, unsigned int kind, const Reddo2dMediaFiles *files)
{
    tree_put(walk, REDDO2D_TREE_GROUP, group, 0u, 0u);
    for (unsigned int file = 0u; file < tree_files(files); file += 1u)
    {
        tree_put(walk, kind, file, 1u, 0u);
    }
}

unsigned int reddo2d_tree_rows(const Reddo2dTreeCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    TreeWalk walk;
    walk.skeleton = skeleton;
    walk.rows = args->rows_out;
    walk.room = args->room;
    walk.count = 0u;
    walk.deepest = args->deepest;
    const unsigned int plain = EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                          .name = "default", .scopes = REDDO2D_SCOPE_BIT(REDDO2D_SCOPE_SKIN));
    const int skin = (plain != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(plain) == REDDO2D_SKELETON_SKIN);
    walk.plain = skin ? REDDO2D_SKELETON_INDEX(plain) : REDDO2D_NONE;
    walk.active =
        ((args->active != 0u) && (args->active <= skeleton->count.skins)) ? (args->active - 1u) : REDDO2D_NONE;
    walk.every_skin = args->every_skin != 0u;
    walk.listed = (args->skins_read != EMBED_NULL) ? *args->skins_read : ~0ULL;
    walk.opened = args->opened;
    walk.bones_shown = args->bones_shown;
    walk.constraints_shown = args->constraints_shown;
    walk.order = args->order_read;
    walk.slot_folders = args->slot_folders != 0u;
    tree_lists_laid(&walk);
    tree_bones_put(&walk);
    tree_group_put(&walk, REDDO2D_TREE_CONSTRAINTS, REDDO2D_TREE_CONSTRAINT, skeleton->count.constraints);
    tree_order_put(&walk);
    tree_skins_put(&walk);
    tree_group_put(&walk, REDDO2D_TREE_EVENTS, REDDO2D_TREE_EVENT, skeleton->count.events);
    tree_group_put(&walk, REDDO2D_TREE_ANIMATIONS, REDDO2D_TREE_ANIMATION, skeleton->count.animations);
    tree_files_put(&walk, REDDO2D_TREE_IMAGES, REDDO2D_TREE_IMAGE, args->images_read);
    tree_files_put(&walk, REDDO2D_TREE_AUDIO, REDDO2D_TREE_SOUND, args->audio_read);
    return walk.count;
}

const char *reddo2d_tree_name(const Reddo2dTreeCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dTreeRow *const row = args->row;
    switch (row->kind)
    {
    case REDDO2D_TREE_BONE:
        return tree_link_last(skeleton->bones[row->place].name);
    case REDDO2D_TREE_SLOT:
    case REDDO2D_TREE_DRAWN:
        return tree_link_last(skeleton->slots[row->place].name);
    case REDDO2D_TREE_ATTACHMENT:
    case REDDO2D_TREE_PLACEHOLDER:
        return skeleton->attachments[row->place].name;
    case REDDO2D_TREE_VACANT:
        return "";
    case REDDO2D_TREE_GROUP:
        return s_groups[(row->place < REDDO2D_TREE_GROUPS) ? row->place : 0u];
    case REDDO2D_TREE_FOLDER:
        return tree_record_name(skeleton, row->records, row->place);
    case REDDO2D_TREE_IMAGE:
        return (row->place < tree_files(args->images_read)) ? args->images_read->names[row->place] : "";
    case REDDO2D_TREE_SOUND:
        return (row->place < tree_files(args->audio_read)) ? args->audio_read->names[row->place] : "";
    default:
        return tree_record_name(skeleton, row->kind, row->place);
    }
}

const char *reddo2d_tree_kind(const Reddo2dTreeCfg *args)
{
    return s_kinds[(args->row->kind < REDDO2D_TREE_KINDS) ? args->row->kind : REDDO2D_TREE_GROUP];
}
