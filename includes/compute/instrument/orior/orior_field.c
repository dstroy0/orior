// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// orior_field.c: field classes and projections
#include "embed_types.h"
#include "orior_internal.h"

/**
 * @brief Numbers one population into classes and puts those classes in rarity order.
 *
 * @param[in]  same_in_field         Equality between two positions of the population [BORROWS].
 * @param[in]  field                 Passed to the oracle untouched [BORROWS].
 * @param[in]  length                Positions in the population.
 * @param[out] class_of_position     Which class each position fell in [BORROWS].
 * @param[out] members_in_class      How many positions each class contains [BORROWS].
 * @param[out] rarity_place_of_class Where each class sits in the rarity order [BORROWS].
 * @return                           The classes that stay after the merges.
 *
 * @note Static and positional, which is where a long parameter list can live, and the same shape
 *       that steer_descend uses for the same reason. The public entries take one const argument
 *       pointer each, and both call this.
 * @note THE POPULATION IS THE ARGUMENT. One call numbers one population. Every rank that it makes
 *       compares with every other rank that it made, and with none made in another call. The
 *       function orior_field_pair_project passes it a corpus and a needle together for that reason.
 */
static embed_word field_number_classes(OriorSameAt same_in_field, const void *field, embed_word length,
                                       embed_u32 *class_of_position, embed_u32 *members_in_class,
                                       embed_u32 *rarity_place_of_class)
{
    for (embed_word at = 0u; at < length; at += 1u)
    {
        class_of_position[at] = (embed_u32)at;
        members_in_class[at] = 0u;
        rarity_place_of_class[at] = 0u;
    }

    // EACH CLASS IS A CONNECTED COMPONENT AND NOT A FIRST MATCH. THIS KEEPS IT SOUND FOR A
    // PREDICATE THAT IS NOT TRANSITIVE. Soundness needs agreement to imply a shared rank. It does
    // NOT need a shared rank to imply agreement. The labels must be a superset of the relation, and
    // the smallest superset that is an equivalence is the transitive closure.
    //
    // ALL PAIRS, BECAUSE A REPRESENTATIVE IS NOT ENOUGH. A comparison of a position against one member of each
    // class is correct only where agreement is transitive. Over 0 1 2 3 4 at a tolerance of two,
    // position 3 agrees with 2 and not with 0. A comparison against the representative of class
    // zero opens a second class while 2 and 3 agree. Two positions that agree in different classes
    // break the necessary condition. The closure of a graph that only a pairwise probe can reach
    // needs the pairs.
    for (embed_word at = 0u; at < length; at += 1u)
    {
        for (embed_word before = 0u; before < at; before += 1u)
        {
            embed_word mine = at;
            embed_word theirs = before;

            while (class_of_position[mine] != mine)
            {
                mine = class_of_position[mine];
            }
            while (class_of_position[theirs] != theirs)
            {
                theirs = class_of_position[theirs];
            }

            // Already one class. The predicate can find nothing new about this pair. This is the
            // only gain that is available, and a real one on a chained field.
            if (mine == theirs)
            {
                continue;
            }
            if (same_in_field(field, at, before) == 0)
            {
                continue;
            }
            class_of_position[theirs] = (embed_u32)mine;
        }
    }

    // Resolve every position onto its class, then count the members of each.
    for (embed_word at = 0u; at < length; at += 1u)
    {
        embed_word root = at;

        while (class_of_position[root] != root)
        {
            root = class_of_position[root];
        }
        class_of_position[at] = (embed_u32)root;
        members_in_class[root] += 1u;
    }

    embed_word classes = 0u;
    for (embed_word which = 0u; which < length; which += 1u)
    {
        if (members_in_class[which] != 0u)
        {
            classes += 1u;
        }
    }

    // THE CLASS COUNT HAS NO BOUND, AND THE CLAMP TOUCHES ONLY THE OUTPUT RANK. These buffers exist for
    // that reason. The call puts the classes in rarity order across all of them, and applies the
    // clamp when it labels them again. A field of a thousand classes keeps its 255 rarest apart,
    // and merges the most common into rank 255.
    //
    // The rarest class is the best probe that the steer has.
    //
    // The place of a class is the number of classes strictly rarer than it. The class index breaks
    // ties, thus the order is total and does not depend on the arrangement. THE TIE BREAK IS WHY TWO
    // POPULATIONS CANNOT SHARE AN ORDER. Two singletons tie, and the index decides. The indices
    // come from where the positions sat in the field that the call numbered. Number the two
    // together, and there is one index space and one answer.
    for (embed_word which = 0u; which < length; which += 1u)
    {
        if (members_in_class[which] == 0u)
        {
            continue;
        }

        embed_word rarer = 0u;
        for (embed_word other = 0u; other < length; other += 1u)
        {
            if (members_in_class[other] == 0u)
            {
                continue;
            }
            if (members_in_class[other] < members_in_class[which])
            {
                rarer += 1u;
            }
            else if ((members_in_class[other] == members_in_class[which]) && (other < which))
            {
                rarer += 1u;
            }
        }
        rarity_place_of_class[which] = (embed_u32)rarer;
    }
    return classes;
}

/**
 * @brief Clamps the rarity place of one class into a byte rank.
 *
 * @param[in] place Where the class sits in the rarity order.
 * @return          The place, or 255 where it sits past the last rank that a byte can hold.
 *
 * @note A merge costs discrimination and never soundness. One class takes one place across the
 *       whole population. Symbol agreement still implies rank agreement after the clamp, and
 *       that is the direction that the filter needs. The full compare rejects the alignments
 *       that a merge admits.
 */
static embed_u8 field_rank_from_place(embed_u32 place)
{
    return (embed_u8)((place < 255u) ? place : 255u);
}

int orior_field_project(const OriorFieldProjection *args)
{
    if (args == EMBED_NULL)
    {
        return 0;
    }
    if ((args->same_in_field == EMBED_NULL) || (args->ranks == EMBED_NULL) || (args->length == 0u) ||
        (args->class_of_position == EMBED_NULL) || (args->members_in_class == EMBED_NULL) ||
        (args->rarity_place_of_class == EMBED_NULL))
    {
        return 0;
    }

    // The class labels are embed_u32 positions. A field wider than that would alias two positions
    // onto one label, and merge classes that the oracle never joined. It gives an error. The cast
    // widens a 32 bit constant into embed_word, which holds it on every target that this builds for.
    if (args->length > (embed_word)0xFFFFFFFFu)
    {
        return 0;
    }

    // FAILS CLOSED ON A SHORT BUFFER. Every position can be its own class. The three arrays have
    // to reach `length` or a field of singletons writes past their end.
    if (args->classes_length < args->length)
    {
        // WRITES NOTHING, AS EVERY OTHER ERROR HERE DOES. Fail closed means that a request that the
        // call cannot meet changes no state. A caller cannot tell a zero from an error from a
        // measured zero. No error touches `distinct`, and the return value is the only thing to
        // read.
        return 0;
    }

    const embed_word length = args->length;
    const embed_word classes = field_number_classes(args->same_in_field, args->field, length, args->class_of_position,
                                                    args->members_in_class, args->rarity_place_of_class);

    for (embed_word at = 0u; at < length; at += 1u)
    {
        args->ranks[at] = field_rank_from_place(args->rarity_place_of_class[args->class_of_position[at]]);
    }

    if (args->distinct != EMBED_NULL)
    {
        // CLASSES, NOT ALL THE ENTRIES THAT THE CALL OPENED. The count is the classes that stay
        // after the merges, and not the labels that the search opened. A chained field whose every
        // position carries one rank counts one, however many labels the search opened on the way. A
        // caller reads this to decide whether a projection is worth a run. A good number on a
        // collapsed field sends the caller to a projection that refutes nothing.
        *args->distinct = classes;
    }
    return 1;
}

int orior_field_pair_project(const OriorFieldPairProjection *args)
{
    if (args == EMBED_NULL)
    {
        return 0;
    }
    if ((args->same_in_field == EMBED_NULL) || (args->corpus_ranks == EMBED_NULL) ||
        (args->needle_ranks == EMBED_NULL) || (args->class_of_position == EMBED_NULL) ||
        (args->members_in_class == EMBED_NULL) || (args->rarity_place_of_class == EMBED_NULL) ||
        (args->corpus_length == 0u) || (args->needle_length == 0u) || (args->needle_length > args->corpus_length))
    {
        return 0;
    }

    // THE JOINT LENGTH IS A SUM. THE CALL CHECKS IT BEFORE IT ADDS. Past this point, the addition
    // would wrap to a small length and pass the buffer check below. It would then project a field
    // far shorter than the one that the caller described.
    if (args->corpus_length > ((~(embed_word)0) - args->needle_length))
    {
        return 0;
    }
    const embed_word length = args->corpus_length + args->needle_length;

    // The class labels are embed_u32 positions. A joint field wider than that would alias two
    // positions onto one label, and merge classes that the oracle never joined. It gives an error.
    // The cast widens a 32 bit constant into embed_word, which holds it on every target that this
    // builds for.
    if (length > (embed_word)0xFFFFFFFFu)
    {
        return 0;
    }
    if (args->classes_length < length)
    {
        return 0;
    }

    const embed_word classes = field_number_classes(args->same_in_field, args->field, length, args->class_of_position,
                                                    args->members_in_class, args->rarity_place_of_class);

    // ONE POPULATION READ TWO WAYS. Both loops look up the same rarity order. A class on both sides
    // takes one rank on both. A rank that differs between a corpus position and a needle position
    // proves that the two fell in different classes. Two separate projections cannot give that
    // necessary condition.
    for (embed_word at = 0u; at < args->corpus_length; at += 1u)
    {
        args->corpus_ranks[at] = field_rank_from_place(args->rarity_place_of_class[args->class_of_position[at]]);
    }
    for (embed_word at = 0u; at < args->needle_length; at += 1u)
    {
        const embed_word joint = args->corpus_length + at;

        args->needle_ranks[at] = field_rank_from_place(args->rarity_place_of_class[args->class_of_position[joint]]);
    }

    if (args->distinct != EMBED_NULL)
    {
        *args->distinct = classes;
    }
    return 1;
}
