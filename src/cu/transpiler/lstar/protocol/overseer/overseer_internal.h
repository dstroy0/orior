// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// overseer_internal.h: what the modules of the overseer share. They are its includes, the tables it writes, and the
// bounds of the lessons, carriers, experts, votes and clauses. Also the lessons stored, the causes' words, the votes
// and the answers that came in. Last, the functions one module reads from another (overseer.h).
#ifndef OVERSEER_INTERNAL_H
#define OVERSEER_INTERNAL_H

#include "overseer.h"
#include "verba_scribo/verba_linea.h"

// the tables of the run for the accounts that the overseer receives, the conferences that it calls, and the lessons
// that it teaches. Each row names its conference by the number of the identity of the question in the table of texts.
// See accounts.oracle.tsv, conferences.oracle.tsv and lessons.oracle.tsv
#define OVERSEER_ACCOUNTS_TABLE "accounts"

#define OVERSEER_CONFERENCES_TABLE "conferences"

#define OVERSEER_LESSONS_TABLE "lessons"

// the max lessons a run stores, the longest carrier name, the max experts a conference names, and the max causes it
// receives read
#define OVERSEER_LESSONS_MAX 16384u

#define OVERSEER_CARRIER_MAX_LEN 64u

#define OVERSEER_EXPERTS_MAX 32u

#define OVERSEER_EXPERT_MAX_LEN 32u

#define OVERSEER_VOTES_MAX 64u

#define OVERSEER_CLAUSE_MAX_LEN 512u

// one lesson: the cause that taught it, and the carrier that it applies at, with `*` at every carrier. Then the
// stand-in as written
typedef struct
{
    unsigned int cause;
    char carrier[OVERSEER_CARRIER_MAX_LEN];
    char located[OVERSEER_STANDING_MAX_LEN];
} OverseerLesson;

// each cause by the word an account reads it with, in the order of OverseerCause
static const char *const s_cause_words[] = {"none", "instruction", "address",  "register",
                                            "time", "exception",   "admitted", "reach"};

// one expert's reading of the cause
typedef struct
{
    char expert[OVERSEER_EXPERT_MAX_LEN];
    unsigned int cause;
} OverseerVote;

// what a conference's accounts report, read clause by clause; `admits` and `blocks` the votes of an admission
// conference
typedef struct
{
    char experts[OVERSEER_EXPERTS_MAX][OVERSEER_EXPERT_MAX_LEN];
    unsigned int expert_count;
    OverseerVote votes[OVERSEER_VOTES_MAX];
    unsigned int vote_count;
    int addresses;
    int controls;
    int scratch;
    char carrier[OVERSEER_CARRIER_MAX_LEN];
    char located[OVERSEER_STANDING_MAX_LEN];
    char learning[OVERSEER_CLAUSE_MAX_LEN];
    char counterexample[OVERSEER_CLAUSE_MAX_LEN];
    unsigned int accounts;
    unsigned int admits;
    unsigned int blocks;
} OverseerTally;

extern OverseerLesson s_lessons[OVERSEER_LESSONS_MAX];
extern unsigned int s_lesson_count;
extern OverseerTally s_conference_tally;

unsigned int overseer_cause_read(const char *word);
void overseer_trimmed(const char *from, const char *to, char *into, size_t room);
void overseer_accounts_read(OverseerTally *tally, const unsigned char *bytes, unsigned long long size,
                            const unsigned char *before, unsigned long long before_size, unsigned long long conference);

// the room of a conference gathered, half a ring, as a record of the run fits half a ring
#define OVERSEER_CONFERENCE_BYTES (QRY_WRITER_RING_BYTES / 2ULL)

// the text of the conference that the overseer reads, gathered from the run or from the conferences that the round
// keeps
extern unsigned char s_conference[OVERSEER_CONFERENCE_BYTES];

// The text of the conference `name` in s_conference, and its bytes in `*size`, where the round holds it (round.c). NULL
// where the round does not hold it, and the caller then gathers it from the run into s_conference
const unsigned char *overseer_round_conference(const char *name, unsigned long long *size);

// the account `account` of `length` bytes, which the run took into the conference `name`, added to that conference
// where the round holds it
void overseer_round_appended(const char *name, const char *account, unsigned long long length);

// s_conference let go by the conferences that the round keeps, before a caller gathers a conference from the run into
// it
void overseer_round_left(void);

#endif
