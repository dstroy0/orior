// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// warning.c: the warnings of a skeleton, by the rules of Spine for skins, for two-bone IK, for physics constraints and
// for Chain Scale. Each set of records is a set of bits. One walk of the skins gives the sets of all of them, and the
// list of the problems reads those sets
#include "warning.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the place of the word `chainScale` among the rotate modes of a path constraint
#define WARNING_CHAIN_SCALE 2.0

_Static_assert(REDDO2D_CONSTRAINTS <= 64u, "warning.c: a word has a bit for each constraint");
_Static_assert(REDDO2D_SKINS <= 64u, "warning.c: a word has a bit for each skin");

// The list that a walk fills: the problems, their room, and the count of all of them
typedef struct
{
    Reddo2dProblem *problems;
    unsigned int room;
    unsigned int count;
} WarningList;

// 1 where the set `set` has the bone `bone`
static unsigned long long warning_has(const unsigned long long *set, unsigned int bone)
{
    return (set[(bone / 64u) % REDDO2D_WARNING_WORDS] >> (bone % 64u)) & 1ULL;
}

static void warning_put(unsigned long long *set, unsigned int bone, unsigned long long bit)
{
    set[(bone / 64u) % REDDO2D_WARNING_WORDS] |= bit << (bone % 64u);
}

// The skin bones that the skin `skin` names into the set `bones`. A named bone with `skin false` is active with each
// skin, and is not in the set. The answer has a bit for each constraint that the skin names
static unsigned long long warning_skin_read(const Reddo2dSkeleton *skeleton, unsigned int skin,
                                            unsigned long long *bones)
{
    unsigned long long constraints = 0ULL;
    const Reddo2dSkin *const record = &skeleton->skins[skin];
    for (unsigned int at = 0u; at < record->links; at += 1u)
    {
        const unsigned int place = skeleton->links[record->first_link + at];
        const unsigned int index = REDDO2D_SKELETON_INDEX(place);
        const unsigned long long bone = REDDO2D_SKELETON_KIND(place) == REDDO2D_SKELETON_BONE;
        const int own = (bone != 0ULL) && (skeleton->bones[index].value[REDDO2D_BONE_SKIN] != 0.0);
        warning_put(bones, index % REDDO2D_BONES, (unsigned long long)own);
        constraints |= (bone ^ 1ULL) << (index % 64u);
    }
    return constraints;
}

// the count of the bones that `constraint` moves by its links. The bone of a slider is one that it reads
static unsigned int warning_links(const Reddo2dConstraint *constraint)
{
    return (constraint->kind == REDDO2D_CONSTRAINT_SLIDER) ? 0u : constraint->links;
}

// The bone of the target of `constraint`, or the bone that a slider reads. REDDO2D_NONE for a physics constraint, and
// for a slider with no bone
static unsigned int warning_target(const Reddo2dSkeleton *skeleton, const Reddo2dConstraint *constraint)
{
    const unsigned int target = REDDO2D_SKELETON_INDEX(constraint->target);
    if (constraint->kind == REDDO2D_CONSTRAINT_PHYSICS)
    {
        return REDDO2D_NONE;
    }
    if (constraint->kind == REDDO2D_CONSTRAINT_SLIDER)
    {
        return (constraint->links != 0u) ? REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link])
                                         : REDDO2D_NONE;
    }
    return (constraint->kind == REDDO2D_CONSTRAINT_PATH) ? skeleton->slots[target].bone : target;
}

// 1 where Chain Scale of the path constraint `constraint` can be wrong. Its bones then have different parents, and one
// of them has a scale other than 1
static int warning_chained(const Reddo2dSkeleton *skeleton, const Reddo2dConstraint *constraint)
{
    const unsigned int first = REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link]);
    int beside = 1;
    int under = 1;
    int scaled = 0;
    for (unsigned int at = 0u; at < constraint->links; at += 1u)
    {
        const unsigned int bone = REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link + at]);
        const Reddo2dBone *const record = &skeleton->bones[bone];
        beside = beside && (record->parent == skeleton->bones[first].parent);
        under = under && ((at == 0u) || (record->parent == first));
        scaled = scaled || (record->value[REDDO2D_BONE_SCALE_X] != 1.0) || (record->value[REDDO2D_BONE_SCALE_Y] != 1.0);
    }
    return !beside && !under && scaled;
}

// the kind of the problem that the values of `constraint` give it, REDDO2D_PROBLEM_KINDS for none
static unsigned int warning_valued(const Reddo2dSkeleton *skeleton, const Reddo2dConstraint *constraint)
{
    const double *const value = constraint->value;
    if (constraint->links == 0u)
    {
        return REDDO2D_PROBLEM_KINDS;
    }
    const Reddo2dBone *const first = &skeleton->bones[REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link])];
    if (constraint->kind == REDDO2D_CONSTRAINT_PHYSICS)
    {
        const int turns = (value[REDDO2D_PHYSICS_ROTATE] > 0.0) || (value[REDDO2D_PHYSICS_SCALE_X] > 0.0) ||
                          (value[REDDO2D_PHYSICS_SHEAR_X] > 0.0);
        const int moves = turns || (value[REDDO2D_PHYSICS_X] > 0.0) || (value[REDDO2D_PHYSICS_Y] > 0.0);
        const int short_bone = turns && (first->value[REDDO2D_BONE_LENGTH] == 0.0);
        return !moves ? REDDO2D_PROBLEM_PHYSICS_IDLE
                      : (short_bone ? REDDO2D_PROBLEM_PHYSICS_LENGTH : REDDO2D_PROBLEM_KINDS);
    }
    if ((constraint->kind == REDDO2D_CONSTRAINT_IK) && (constraint->links == 2u))
    {
        const Reddo2dBone *const second =
            &skeleton->bones[REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link + 1u])];
        // the code of the normal `inherit` is 0
        const int normal = (first->value[REDDO2D_BONE_INHERIT] == 0.0) && (second->value[REDDO2D_BONE_INHERIT] == 0.0);
        return normal ? REDDO2D_PROBLEM_KINDS : REDDO2D_PROBLEM_IK_INHERIT;
    }
    const int chains =
        (constraint->kind == REDDO2D_CONSTRAINT_PATH) && (value[REDDO2D_PATH_ROTATE_MODE] == WARNING_CHAIN_SCALE);
    return (chains && warning_chained(skeleton, constraint)) ? REDDO2D_PROBLEM_CHAIN_SCALE : REDDO2D_PROBLEM_KINDS;
}

// 1 where the attachment `attachment` is in a skin. One of the skin `default` is in no skin of Spine
static int warning_skin_has(const Reddo2dSkeleton *skeleton, const Reddo2dAttachment *attachment)
{
    return (attachment->skin < skeleton->count.skins) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = skeleton->skins[attachment->skin].name, .other = "default",
                       .cap = REDDO2D_CHAIN_BYTES);
}

// The skin bones that the attachment `at` has weights for and its skin does not have, into the set `out`. 1 where there
// is one
static int warning_weighed(const Reddo2dSkeleton *skeleton, const Reddo2dWarnings *warnings, unsigned int at,
                           unsigned long long *out)
{
    const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
    const Reddo2dAttachment *weights = attachment;
    // a linked mesh has the weights of its parent
    for (unsigned int step = 0u;
         (weights->type == REDDO2D_ATTACHMENT_LINKEDMESH) && (weights->parent < skeleton->count.attachments) &&
         (step < skeleton->count.attachments);
         step += 1u)
    {
        weights = &skeleton->attachments[weights->parent];
    }
    for (unsigned int link = 0u; link < weights->links; link += 1u)
    {
        warning_put(out, REDDO2D_SKELETON_INDEX(skeleton->links[weights->first_link + link]) % REDDO2D_BONES, 1ULL);
    }
    const int in_skin = warning_skin_has(skeleton, attachment);
    unsigned long long any = 0ULL;
    for (unsigned int word = 0u; word < REDDO2D_WARNING_WORDS; word += 1u)
    {
        const unsigned long long own = in_skin ? warnings->skin_bones[attachment->skin % REDDO2D_SKINS][word] : 0ULL;
        out[word] &= warnings->skinned[word] & ~own;
        any |= out[word];
    }
    return any != 0ULL;
}

void reddo2d_warning_read(const Reddo2dWarningCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    Reddo2dWarnings *const warnings = args->warnings_out;
    *warnings = (Reddo2dWarnings){0};
    // the constraints that a skin names with one of their bones, and the skins that name a bone of each constraint
    unsigned long long joined = 0ULL;
    unsigned long long near[REDDO2D_CONSTRAINTS] = {0ULL};
    // the skin bones that a skin names. A bone with `skin true` that no skin names is never active
    unsigned long long held[REDDO2D_WARNING_WORDS] = {0ULL};
    for (unsigned int bone = 0u; bone < skeleton->count.bones; bone += 1u)
    {
        warning_put(warnings->skinned, bone,
                    (unsigned long long)(skeleton->bones[bone].value[REDDO2D_BONE_SKIN] != 0.0));
    }
    for (unsigned int skin = 0u; skin < skeleton->count.skins; skin += 1u)
    {
        unsigned long long *const own = warnings->skin_bones[skin % REDDO2D_SKINS];
        const unsigned long long named = warning_skin_read(skeleton, skin, own);
        for (unsigned int word = 0u; word < REDDO2D_WARNING_WORDS; word += 1u)
        {
            held[word] |= own[word];
        }
        for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
        {
            const Reddo2dConstraint *const constraint = &skeleton->constraints[at];
            const unsigned long long has = (named >> at) & 1ULL;
            const unsigned int target = warning_target(skeleton, constraint);
            const unsigned long long aimed = (target != REDDO2D_NONE) ? warning_has(own, target) : 0ULL;
            unsigned long long moved = 0ULL;
            for (unsigned int link = 0u; link < warning_links(constraint); link += 1u)
            {
                moved |= warning_has(own, REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link + link]));
            }
            const unsigned long long apart = aimed & (has ^ 1ULL);
            warnings->kinds[REDDO2D_PROBLEM_TARGET_SKIN] |= apart << at;
            warnings->absent[at] |= apart << (skin % 64u);
            near[at] |= moved << (skin % 64u);
            joined |= (moved & has) << at;
        }
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const Reddo2dConstraint *const constraint = &skeleton->constraints[at];
        unsigned long long every = (unsigned long long)(warning_links(constraint) != 0u);
        for (unsigned int link = 0u; link < warning_links(constraint); link += 1u)
        {
            every &= warning_has(held, REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link + link]));
        }
        // the skins of the target come first, as a skin of theirs can take this problem away too
        const unsigned long long apart =
            every & (((joined >> at) & 1ULL) ^ 1ULL) & (unsigned long long)(warnings->absent[at] == 0ULL);
        warnings->kinds[REDDO2D_PROBLEM_BONES_SKIN] |= apart << at;
        warnings->absent[at] |= (apart != 0ULL) ? near[at] : 0ULL;
        const unsigned int kind = warning_valued(skeleton, constraint);
        if (kind < REDDO2D_PROBLEM_CONSTRAINTS)
        {
            warnings->kinds[kind] |= 1ULL << at;
        }
    }
    for (unsigned int kind = 0u; kind < REDDO2D_PROBLEM_CONSTRAINTS; kind += 1u)
    {
        warnings->constraints |= warnings->kinds[kind];
    }
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        unsigned long long bones[REDDO2D_WARNING_WORDS] = {0ULL};
        const unsigned long long warned = warning_weighed(skeleton, warnings, at, bones) ? (1ULL << (at % 64u)) : 0ULL;
        warnings->attachments[(at / 64u) % REDDO2D_WARNING_ATTACHMENT_WORDS] |= warned;
    }
}

// the problem `problem` at the end of `list`, or its count alone where the list has no room
static void warning_listed_put(WarningList *list, Reddo2dProblem problem)
{
    if (list->count < list->room)
    {
        list->problems[list->count] = problem;
    }
    list->count += 1u;
}

// the problems of the constraint `at` onto `list`
static void warning_constraint_listed(const Reddo2dWarnings *warnings, unsigned int at, WarningList *list)
{
    const unsigned long long absent = warnings->absent[at];
    // Only a constraint that one skin can take has a fix. The place of the bit is that skin
    const unsigned int only = ((absent != 0ULL) && ((absent & (absent - 1ULL)) == 0ULL))
                                  ? (unsigned int)__builtin_ctzll(absent)
                                  : REDDO2D_NONE;
    for (unsigned int kind = 0u; kind < REDDO2D_PROBLEM_CONSTRAINTS; kind += 1u)
    {
        if (((warnings->kinds[kind] >> at) & 1ULL) == 0ULL)
        {
            continue;
        }
        const int skins = (kind == REDDO2D_PROBLEM_TARGET_SKIN) || (kind == REDDO2D_PROBLEM_BONES_SKIN);
        const int edits = (kind == REDDO2D_PROBLEM_IK_INHERIT) || (kind == REDDO2D_PROBLEM_CHAIN_SCALE);
        warning_listed_put(list, (Reddo2dProblem){.kind = kind,
                                                  .row = REDDO2D_TREE_CONSTRAINT,
                                                  .place = at,
                                                  .bone = REDDO2D_NONE,
                                                  .skin = skins ? only : REDDO2D_NONE,
                                                  .fixes = (edits || (skins && (only != REDDO2D_NONE))) ? 1u : 0u});
    }
}

// the most bones of a vertex of `attachment`, 0 for one with no weights of its own
static unsigned int warning_influences(const Reddo2dSkeleton *skeleton, const Reddo2dAttachment *attachment)
{
    unsigned int most = 0u;
    unsigned int read = 0u;
    for (unsigned int vertex = 0u;
         (attachment->weighted != 0u) && (vertex < attachment->vertices) && (read < attachment->numbers); vertex += 1u)
    {
        // the count of the bones of a vertex is a small whole number, which the read holds
        const unsigned int bones = (unsigned int)skeleton->numbers[attachment->first_number + read];
        most = (bones > most) ? bones : most;
        read += 1u + (3u * bones);
    }
    return most;
}

// the problems of the attachment `at` onto `list`, one for each bone that its skin does not have
static void warning_attachment_listed(const Reddo2dWarningCfg *args, unsigned int at, WarningList *list)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
    const Reddo2dProblem plain = {
        .row = REDDO2D_TREE_ATTACHMENT, .place = at, .bone = REDDO2D_NONE, .skin = REDDO2D_NONE};
    unsigned long long bones[REDDO2D_WARNING_WORDS] = {0ULL};
    const unsigned long long warned =
        (args->warnings_read->attachments[(at / 64u) % REDDO2D_WARNING_ATTACHMENT_WORDS] >> (at % 64u)) & 1ULL;
    if (warned != 0ULL)
    {
        (void)warning_weighed(skeleton, args->warnings_read, at, bones);
    }
    const int in_skin = warning_skin_has(skeleton, attachment);
    for (unsigned int word = 0u; word < REDDO2D_WARNING_WORDS; word += 1u)
    {
        for (unsigned long long left = bones[word]; left != 0ULL; left &= left - 1ULL)
        {
            Reddo2dProblem weight = plain;
            weight.kind = in_skin ? REDDO2D_PROBLEM_WEIGHT_SKIN : REDDO2D_PROBLEM_WEIGHT_BONE;
            weight.bone = (word * 64u) + (unsigned int)__builtin_ctzll(left);
            weight.skin = in_skin ? attachment->skin : REDDO2D_NONE;
            weight.fixes = in_skin ? 1u : 0u;
            warning_listed_put(list, weight);
        }
    }
    const unsigned int influences = (args->limit != 0u) ? warning_influences(skeleton, attachment) : 0u;
    if (influences > args->limit)
    {
        Reddo2dProblem most = plain;
        most.kind = REDDO2D_PROBLEM_INFLUENCES;
        most.influences = influences;
        most.fixes = 1u;
        warning_listed_put(list, most);
    }
    if ((args->images_read != EMBED_NULL) && (((args->images_read[at / 64u] >> (at % 64u)) & 1ULL) != 0ULL))
    {
        Reddo2dProblem image = plain;
        image.kind = REDDO2D_PROBLEM_IMAGE;
        warning_listed_put(list, image);
    }
}

unsigned int reddo2d_warning_listed(const Reddo2dWarningCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dProblem folder = {.place = REDDO2D_NONE, .bone = REDDO2D_NONE, .skin = REDDO2D_NONE};
    WarningList list = {.problems = args->problems_out, .room = args->room};
    for (unsigned long long left = args->warnings_read->constraints; left != 0ULL; left &= left - 1ULL)
    {
        warning_constraint_listed(args->warnings_read, (unsigned int)__builtin_ctzll(left), &list);
    }
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        warning_attachment_listed(args, at, &list);
    }
    for (unsigned int at = 0u; (args->sounds_read != EMBED_NULL) && (at < skeleton->count.events); at += 1u)
    {
        if (((args->sounds_read[at / 64u] >> (at % 64u)) & 1ULL) != 0ULL)
        {
            Reddo2dProblem sound = folder;
            sound.kind = REDDO2D_PROBLEM_SOUND;
            sound.row = REDDO2D_TREE_EVENT;
            sound.place = at;
            warning_listed_put(&list, sound);
        }
    }
    const unsigned int limited[2] = {args->images_limited, args->audio_limited};
    for (unsigned int kind = 0u; kind < 2u; kind += 1u)
    {
        if (limited[kind] != 0u)
        {
            Reddo2dProblem more = folder;
            more.kind = REDDO2D_PROBLEM_IMAGES_LIMITED + kind;
            more.row = REDDO2D_TREE_GROUP;
            more.place = (kind == 0u) ? REDDO2D_TREE_IMAGES : REDDO2D_TREE_AUDIO;
            warning_listed_put(&list, more);
        }
    }
    for (unsigned long long left = args->psds_missing; left != 0ULL; left &= left - 1ULL)
    {
        Reddo2dProblem file = folder;
        file.kind = REDDO2D_PROBLEM_PSD;
        file.row = REDDO2D_TREE_GROUP;
        file.place = REDDO2D_TREE_IMAGES;
        file.psd = (unsigned int)__builtin_ctzll(left);
        warning_listed_put(&list, file);
    }
    return list.count;
}
