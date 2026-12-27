// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// round_related.h: the relations that a carried round answered, and the candidates that go again. A call takes the
// carried questions through a const pointer, and no call here asks a question or keeps state (round_related.c)
#ifndef CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_ROUND_RELATED_H
#define CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_ROUND_RELATED_H
#include "khw_learn_internal.h"

// The candidates of a round that go again, `count` of them, each at one place of every table:
//
//   - `plain_place`: the place of its plain read in the related forms, or the count of the round where it read none
//   - `low` and `high`: its encoding, with the predicates of its form in the machine file (khw_predicates_kept)
//   - `not_place`: the place of its not bit, KHW_NOT_NONE where its form has none
//   - `writes_predicate`: 1 where its key writes a predicate in the machine file (khw_answer_predicate_kept)
//
// `none` is how many of them answered no relation plain. `turned` holds the places of those that go a third time, with
// the not bit turned, `turned_count` of them
typedef struct
{
    unsigned int plain_place[SCHEDULER_ROUND_MAX];
    unsigned long long low[SCHEDULER_ROUND_MAX];
    unsigned long long high[SCHEDULER_ROUND_MAX];
    unsigned int not_place[SCHEDULER_ROUND_MAX];
    unsigned char writes_predicate[SCHEDULER_ROUND_MAX];
    unsigned int count;
    unsigned int none;
    unsigned int turned[SCHEDULER_ROUND_MAX];
    unsigned int turned_count;
} KhwAgain;

typedef struct KhwRoundCfg KhwRoundCfg;

// The forms of the plain round that answered a relation, into `related`, and the candidates that go again, into
// `again`. The return is the count related
unsigned int khw_round_plain_read(const KhwRoundCfg *args, KhwAnswered *related, KhwAgain *again);
// The guarded round of `again`, settled into `related`, which holds `*found` forms. A candidate can answer none there.
// Where its form has a not bit, it goes into the turned ones of `again`, and its encoding takes that bit turned.
// `count` is the count of the plain round. The return is the count that answered
unsigned int khw_round_guarded_read(const RunQuestion *pool, KhwAgain *again, unsigned int count, KhwAnswered *related,
                                    unsigned int *found);
// the guarded round of the turned ones of `again`, settled in the same way. The return is the count that answered
unsigned int khw_round_turned_read(const RunQuestion *pool, const KhwAgain *again, unsigned int count,
                                   KhwAnswered *related, unsigned int *found);
// The places in `related`, `count` forms, of the predicate forms that hold the free register (khw_form_free_held),
// into `places`, room for SCHEDULER_ROUND_MAX. The return is their count
unsigned int khw_related_free_held(const KhwAnswered *related, unsigned int count, unsigned int *places);
// The round of the forms at `places`, `count` of them, put with the free register loaded. A form that the part answers
// otherwise (khw_free_apart) keeps no relation, and its anchor is LADDER_ANCHOR_COUNT. The return is the count of those
unsigned int khw_related_freed(const RunQuestion *pool, KhwAnswered *related, const unsigned int *places,
                               unsigned int count);
// The forms of `related`, `found` of them, that keep a relation, in their order from the first place. The return is
// their count
unsigned int khw_related_kept(KhwAnswered *related, unsigned int found);
// The probe place, from the questions of `pool` between `first` and `pooled`. It is the place of the first question
// whose answer is `second_word`, from `place_of`, or `none` where no question answered so
unsigned int khw_probe_place_read(const RunQuestion *pool, unsigned int first, unsigned int pooled,
                                  const unsigned int *place_of, unsigned int second_word, unsigned int none);

// The plain round: the questions `pool`, `count` of them, each with the encoding that `lows` and `highs` give. Where
// `frame` is not EMBED_NULL, it marks each question of a frame candidate
struct KhwRoundCfg
{
    const RunQuestion *pool;
    const unsigned long long *lows;
    const unsigned long long *highs;
    const int *frame;
    unsigned int count;
};

#endif
