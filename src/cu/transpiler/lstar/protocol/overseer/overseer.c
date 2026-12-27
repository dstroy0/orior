// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// overseer.c: what the overseer rules. That is a lesson stored, what the overseer stated, the conference convened and
// what it ruled, and the admission of a blocked encoding or reach. Then what the lessons admit and block, and the
// lessons read, passed and cleared
#include "overseer.h"
#include "../../../../../../includes/file_defs/table_text/table_text.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/text/parsers/line_read.h"
#include "../../../../../../includes/text/parsers/who.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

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

static unsigned int overseer_cause_read(const char *word);
static void overseer_trimmed(const char *from, const char *to, char *into, embed_word room);
static void overseer_accounts_read(OverseerTally *tally, const unsigned char *bytes, unsigned long long size,
                                   const unsigned char *before, unsigned long long before_size,
                                   unsigned long long conference);

// the room of a conference gathered, half a ring, as a record of the run fits half a ring
#define OVERSEER_CONFERENCE_BYTES (QRY_WRITER_RING_BYTES / 2ULL)

// The text of the conference `name` in s_conference, and its bytes in `*size`, where the round holds it (overseer.c).
// EMBED_NULL where the round does not hold it, and the caller then gathers it from the run into s_conference
static const unsigned char *overseer_round_conference(const char *name, unsigned long long *size);

// the account `account` of `length` bytes, which the run took into the conference `name`, added to that conference
// where the round holds it
static void overseer_round_appended(const char *name, const char *account, unsigned long long length);

// s_conference let go by the conferences that the round keeps, before a caller gathers a conference from the run into
// it
static void overseer_round_left(void);

static OverseerLesson s_lessons[OVERSEER_LESSONS_MAX];

static unsigned int s_lesson_count;

static OverseerTally s_conference_tally;

// the conference and the panic call, each every record of its name the run contains, gathered
static unsigned char s_conference[OVERSEER_CONFERENCE_BYTES];

// the count of the stored lessons that the run holds as its latest OVERSEER_LESSONS
static unsigned int s_lessons_in_run;

// the lesson of `cause` at `carrier` that applies `located`, stored once. The return is 1 where it is new
static int overseer_lesson_stored(unsigned int cause, const char *carrier, const char *located)
{
    for (unsigned int at = 0u; at < s_lesson_count; at += 1u)
    {
        if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_lessons[at].located, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = located, .ci = EMBED_FALSE)) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_lessons[at].carrier, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = carrier, .ci = EMBED_FALSE)))
        {
            return 0;
        }
    }
    if (s_lesson_count >= OVERSEER_LESSONS_MAX)
    {
        return 0;
    }
    s_lessons[s_lesson_count].cause = cause;
    (void)verba_finis.finish(&(VerbaFinisCfg){
        .out = s_lessons[s_lesson_count].carrier,
        .cap = OVERSEER_CARRIER_MAX_LEN,
        .at = verba_textus.put_clip(&(VerbaTextusCfg){
            .out = s_lessons[s_lesson_count].carrier, .cap = OVERSEER_CARRIER_MAX_LEN, .at = 0u, .text = carrier})});
    (void)verba_finis.finish(&(VerbaFinisCfg){
        .out = s_lessons[s_lesson_count].located,
        .cap = OVERSEER_STANDING_MAX_LEN,
        .at = verba_textus.put_clip(&(VerbaTextusCfg){
            .out = s_lessons[s_lesson_count].located, .cap = OVERSEER_STANDING_MAX_LEN, .at = 0u, .text = located})});
    s_lesson_count += 1u;
    return 1;
}

// `text` added to the end of the ruling's words, cut at their room
static void overseer_text_added(OverseerRuling *ruling, const char *text)
{
    const embed_word length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = ruling->text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    (void)verba_finis.finish(&(VerbaFinisCfg){
        .out = ruling->text + length,
        .cap = EMBED_SIZEOF(ruling->text) - length,
        .at = verba_textus.put_clip(&(VerbaTextusCfg){
            .out = ruling->text + length, .cap = EMBED_SIZEOF(ruling->text) - length, .at = 0u, .text = text})});
}

static unsigned char s_call[OVERSEER_CONFERENCE_BYTES];

int overseer_convened(const QryShared *run, const char *identity, int other_way_put, OverseerRuling *ruling)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = ruling, .bytes = EMBED_SIZEOF(*ruling), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_conference_tally, .bytes = EMBED_SIZEOF(s_conference_tally), .val = 0);
    OverseerTally *const tally = &s_conference_tally;
    char name[OVERSEER_NAME_MAX_LEN];
    overseer_conference_named(identity, name);
    const unsigned char *const conference = s_conference;
    overseer_round_left();
    const unsigned long long gathered = qry_member_gathered(name, s_conference, EMBED_SIZEOF(s_conference));
    const unsigned long long conference_size = (gathered == QRY_MEMBER_UNREAD) ? 0ULL : gathered;
    // a question that no party called a conference of, one answered as blocked or halted by the line, goes to no one
    if ((run == EMBED_NULL) || (conference_size == 0ULL))
    {
        return 0;
    }
    // the conference named in each row of it by the number of the question's identity
    const unsigned long long question = table_text(
        identity, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = identity, .cap = PLATFORM_TEXT_TO_TERMINATOR));
    overseer_accounts_read(tally, conference, conference_size, EMBED_NULL, 0ULL, question);
    // a panic on the line: every party's account of it received too, those the conference already contains received
    // once
    if (qry_member_panicked() != 0ULL)
    {
        const unsigned long long call_size = qry_member_gathered(QRY_PANIC_CALL, s_call, EMBED_SIZEOF(s_call));
        if (call_size != QRY_MEMBER_UNREAD)
        {
            overseer_accounts_read(tally, s_call, call_size, conference, conference_size, question);
        }
    }
    ruling->accounts = tally->accounts;
    if (tally->accounts == 0u)
    {
        return 0;
    }
    // the cause every expert that reads one agrees with: an exception agrees with each of the others
    unsigned int specific = OVERSEER_CAUSE_NONE;
    int agreed = (tally->vote_count != 0u);
    for (unsigned int at = 0u; at < tally->vote_count; at += 1u)
    {
        const unsigned int cause = tally->votes[at].cause;
        if (cause == OVERSEER_CAUSE_EXCEPTION)
        {
            continue;
        }
        agreed &= ((specific == OVERSEER_CAUSE_NONE) || (specific == cause)) ? 1 : 0;
        specific = (specific == OVERSEER_CAUSE_NONE) ? cause : specific;
    }
    ruling->agreed = agreed;
    ruling->cause = !agreed                             ? (unsigned int)OVERSEER_CAUSE_NONE
                    : (specific != OVERSEER_CAUSE_NONE) ? specific
                                                        : (unsigned int)OVERSEER_CAUSE_EXCEPTION;
    // every cause read the question's own: none reads a launch that did not return. In code_own, each cause is the
    // instruction, a named register or an exception, and one at least is not an exception
    int own = (tally->vote_count != 0u);
    int code_own = own;
    int code_read = 0;
    for (unsigned int at = 0u; at < tally->vote_count; at += 1u)
    {
        const unsigned int cause = tally->votes[at].cause;
        const int code =
            (cause == (unsigned int)OVERSEER_CAUSE_INSTRUCTION) || (cause == (unsigned int)OVERSEER_CAUSE_REGISTER);
        own = own && (cause != (unsigned int)OVERSEER_CAUSE_TIME) && (cause != (unsigned int)OVERSEER_CAUSE_NONE);
        code_own = code_own && (code || (cause == (unsigned int)OVERSEER_CAUSE_EXCEPTION));
        code_read = code_read || code;
    }
    ruling->own = own;
    ruling->code_own = code_own && code_read;
    char count[96];
    VerbaLinea count_line = {count, EMBED_SIZEOF(count), 0ULL};
    mmgr_line_decimal(&count_line, tally->accounts, 0u);
    mmgr_line_put(&count_line, " accounts received, from");
    mmgr_line_finish(&count_line);
    overseer_text_added(ruling, count);
    for (unsigned int at = 0u; at < tally->expert_count; at += 1u)
    {
        overseer_text_added(ruling, (at == 0u) ? " " : ", ");
        overseer_text_added(ruling, tally->experts[at]);
    }
    if (agreed)
    {
        overseer_text_added(ruling, "; the cause agreed: ");
        overseer_text_added(ruling, s_cause_words[ruling->cause]);
    }
    else if (own)
    {
        overseer_text_added(ruling, "; no consensus on the clause, every cause read the question's own:");
        for (unsigned int at = 0u; at < tally->vote_count; at += 1u)
        {
            overseer_text_added(ruling, (at == 0u) ? " " : ", ");
            overseer_text_added(ruling, tally->votes[at].expert);
            overseer_text_added(ruling, " reads ");
            overseer_text_added(ruling, s_cause_words[tally->votes[at].cause]);
        }
    }
    else if (tally->vote_count == 0u)
    {
        overseer_text_added(ruling, "; no expert reads a cause");
    }
    else
    {
        overseer_text_added(ruling, "; no consensus:");
        for (unsigned int at = 0u; at < tally->vote_count; at += 1u)
        {
            overseer_text_added(ruling, (at == 0u) ? " " : ", ");
            overseer_text_added(ruling, tally->votes[at].expert);
            overseer_text_added(ruling, " reads ");
            overseer_text_added(ruling, s_cause_words[tally->votes[at].cause]);
        }
    }
    // the side of the statement that the agreed cause names. It is the stand-in where its own encoding or scratch is
    // the cause, or it does what the cause names. Else it is the context of the link. A statement that no account
    // gives names neither
    const int stated = (tally->located[0] != '\0') && (tally->carrier[0] != '\0');
    const unsigned int cause = ruling->cause;
    const int are_in = (cause == OVERSEER_CAUSE_INSTRUCTION) ||
                       ((cause == OVERSEER_CAUSE_REGISTER) && tally->scratch) ||
                       ((cause == OVERSEER_CAUSE_ADDRESS) && tally->addresses) ||
                       ((cause == OVERSEER_CAUSE_TIME) && tally->controls) ||
                       ((cause == OVERSEER_CAUSE_EXCEPTION) && (tally->addresses || tally->controls));
    ruling->side = (!agreed || !stated) ? (unsigned int)OVERSEER_SIDE_UNKNOWN
                   : are_in             ? (unsigned int)OVERSEER_SIDE_STAND_IN
                                        : (unsigned int)OVERSEER_SIDE_CONTEXT;
    if (ruling->side == OVERSEER_SIDE_STAND_IN)
    {
        overseer_text_added(ruling, "; the stand-in brought it on");
    }
    else if (ruling->side == OVERSEER_SIDE_CONTEXT)
    {
        overseer_text_added(ruling, "; the link's context brought it on");
    }
    overseer_text_added(ruling, "; the learner was after: ");
    overseer_text_added(ruling, (tally->learning[0] != '\0') ? tally->learning : "nothing an account reads");
    if (tally->counterexample[0] != '\0')
    {
        overseer_text_added(ruling, "; the pair contains the counterexample ");
        overseer_text_added(ruling, tally->counterexample);
    }
    ruling->guidance = (ruling->side == OVERSEER_SIDE_STAND_IN)
                           ? (other_way_put ? (unsigned int)OVERSEER_WAITS : (unsigned int)OVERSEER_OTHER_WAY)
                       : (ruling->side == OVERSEER_SIDE_CONTEXT) ? (unsigned int)OVERSEER_ANOTHER_LINK
                                                                 : (unsigned int)OVERSEER_HANDS_OFF;
    static const char *const s_guidance_text[] = {
        "; guidance: passes off, the learner goes on as it would", "; guidance: put the stand-in at its next link",
        "; guidance: put the pair the other way round", "; guidance: the relation waits for a later pass"};
    overseer_text_added(ruling, s_guidance_text[ruling->guidance]);
    // the lesson, as narrow as the conference: at every carrier where the stand-in's encoding or scratch is the
    // cause, and at the statement's carrier otherwise
    if (ruling->side != OVERSEER_SIDE_UNKNOWN)
    {
        const int everywhere = (ruling->side == OVERSEER_SIDE_STAND_IN) &&
                               ((cause == OVERSEER_CAUSE_INSTRUCTION) || (cause == OVERSEER_CAUSE_REGISTER));
        const char *const carrier = everywhere ? "*" : tally->carrier;
        ruling->taught = overseer_lesson_stored(cause, carrier, tally->located);
        if (ruling->taught)
        {
            // the lesson a row of the run's table of lessons: its conference, its cause, its carrier, `*` at every
            // carrier, and the stand-in as written
            unsigned long long lesson[2u + 4] = {
                0ULL,
                0ULL,
                question,
                cause,
                table_text(carrier,
                           EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = carrier, .cap = PLATFORM_TEXT_TO_TERMINATOR)),
                table_text(tally->located, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = tally->located,
                                                      .cap = PLATFORM_TEXT_TO_TERMINATOR))};
            who_words(WHO_HERE, lesson);
            qry_member_append(OVERSEER_LESSONS_TABLE, lesson, EMBED_SIZEOF(lesson), QRY_ORDINARY);
        }
        overseer_text_added(ruling, "; lesson: the stand-in ");
        overseer_text_added(ruling, tally->located);
        overseer_text_added(ruling, " blocked from the part ");
        overseer_text_added(ruling, everywhere ? "at every carrier" : "at the carrier");
        if (!everywhere)
        {
            overseer_text_added(ruling, " ");
            overseer_text_added(ruling, tally->carrier);
        }
    }
    overseer_account(run, identity, "overseer", ruling->text);
    // the conference as a row of the table of conferences of the run. The row holds the `ruling`, its accounts
    // received, the lesson where the overseer taught one, and its words
    unsigned long long ruled[2u + 8] = {
        0ULL,
        0ULL,
        question,
        ruling->agreed ? 1ULL : 0ULL,
        ruling->cause,
        ruling->side,
        ruling->guidance,
        ruling->accounts,
        ruling->taught ? 1ULL : 0ULL,
        table_text(ruling->text,
                   EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = ruling->text, .cap = PLATFORM_TEXT_TO_TERMINATOR))};
    who_words(WHO_HERE, ruled);
    qry_member_append(OVERSEER_CONFERENCES_TABLE, ruled, EMBED_SIZEOF(ruled), QRY_ORDINARY);
    return 1;
}

// The admission of the question `identity` by its conference, of `cause` admitted or reach. On an admission, the lesson
// of `cause` for `located` at every carrier, and `what` and `rule` name it in the ruling's words. The return is 1
// where the conference admitted it
static int overseer_admitted(const QryShared *run, const char *identity, const char *located, unsigned int cause,
                             const char *what, const char *rule, OverseerRuling *ruling)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = ruling, .bytes = EMBED_SIZEOF(*ruling), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_conference_tally, .bytes = EMBED_SIZEOF(s_conference_tally), .val = 0);
    OverseerTally *const tally = &s_conference_tally;
    char name[OVERSEER_NAME_MAX_LEN];
    overseer_conference_named(identity, name);
    const unsigned char *const conference = s_conference;
    // the conference that the round holds, or else every record of it that the run contains
    unsigned long long kept_size = 0ULL;
    const unsigned long long gathered = (overseer_round_conference(name, &kept_size) != EMBED_NULL)
                                            ? kept_size
                                            : qry_member_gathered(name, s_conference, EMBED_SIZEOF(s_conference));
    const unsigned long long conference_size = (gathered == QRY_MEMBER_UNREAD) ? 0ULL : gathered;
    if ((run == EMBED_NULL) || (conference_size == 0ULL))
    {
        return 0;
    }
    const unsigned long long question = table_text(
        identity, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = identity, .cap = PLATFORM_TEXT_TO_TERMINATOR));
    overseer_accounts_read(tally, conference, conference_size, EMBED_NULL, 0ULL, question);
    ruling->accounts = tally->accounts;
    if (tally->accounts == 0u)
    {
        return 0;
    }
    // admitted by consensus the other way round: one party at least admits and none blocks
    const int admitted = (tally->admits != 0u) && (tally->blocks == 0u);
    ruling->agreed = admitted;
    ruling->cause = admitted ? cause : (unsigned int)OVERSEER_CAUSE_NONE;
    ruling->side = (unsigned int)OVERSEER_SIDE_UNKNOWN;
    ruling->guidance = admitted ? (unsigned int)OVERSEER_PUT : (unsigned int)OVERSEER_HANDS_OFF;
    char count[160];
    VerbaLinea count_line = {count, EMBED_SIZEOF(count), 0ULL};
    mmgr_line_decimal(&count_line, tally->accounts, 0u);
    mmgr_line_put(&count_line, " accounts received, ");
    mmgr_line_decimal(&count_line, tally->admits, 0u);
    mmgr_line_put(&count_line, " admit, ");
    mmgr_line_decimal(&count_line, tally->blocks, 0u);
    mmgr_line_put(&count_line, " block, from");
    mmgr_line_finish(&count_line);
    overseer_text_added(ruling, count);
    for (unsigned int at = 0u; at < tally->expert_count; at += 1u)
    {
        overseer_text_added(ruling, (at == 0u) ? " " : ", ");
        overseer_text_added(ruling, tally->experts[at]);
    }
    if (admitted)
    {
        // the lesson, as narrow as the conference: what it admitted, at every carrier
        ruling->taught = overseer_lesson_stored(cause, "*", located);
        if (ruling->taught)
        {
            unsigned long long lesson[2u + 4] = {
                0ULL,
                0ULL,
                question,
                cause,
                table_text("*", 1u),
                table_text(located, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = located,
                                               .cap = PLATFORM_TEXT_TO_TERMINATOR))};
            who_words(WHO_HERE, lesson);
            qry_member_append(OVERSEER_LESSONS_TABLE, lesson, EMBED_SIZEOF(lesson), QRY_ORDINARY);
        }
        overseer_text_added(ruling, "; admitted: ");
        overseer_text_added(ruling, what);
        overseer_text_added(ruling, located);
        overseer_text_added(ruling, rule);
    }
    else
    {
        overseer_text_added(ruling, (tally->admits == 0u) ? "; passes off: no party admits it"
                                                          : "; passes off: a party blocks it");
    }
    overseer_account(run, identity, "overseer", ruling->text);
    unsigned long long ruled[2u + 8] = {
        0ULL,
        0ULL,
        question,
        ruling->agreed ? 1ULL : 0ULL,
        ruling->cause,
        ruling->side,
        ruling->guidance,
        ruling->accounts,
        ruling->taught ? 1ULL : 0ULL,
        table_text(ruling->text,
                   EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = ruling->text, .cap = PLATFORM_TEXT_TO_TERMINATOR))};
    who_words(WHO_HERE, ruled);
    qry_member_append(OVERSEER_CONFERENCES_TABLE, ruled, EMBED_SIZEOF(ruled), QRY_ORDINARY);
    return admitted;
}

int overseer_admission(const QryShared *run, const char *identity, const char *encoding, OverseerRuling *ruling)
{
    return overseer_admitted(run, identity, encoding, (unsigned int)OVERSEER_CAUSE_ADMITTED, "the probe encoding ",
                             " put past the gate's key rule at every carrier", ruling);
}

int overseer_reach_admission(const QryShared *run, const char *identity, const char *reach, OverseerRuling *ruling)
{
    return overseer_admitted(run, identity, reach, (unsigned int)OVERSEER_CAUSE_REACH,
                             "the highest register and the count declared ",
                             " put past the gate's register rule at every carrier", ruling);
}

int overseer_admits(unsigned long long low, unsigned long long high)
{
    char encoding[48];
    VerbaLinea encoding_line = {encoding, EMBED_SIZEOF(encoding), 0ULL};
    mmgr_line_hex(&encoding_line, low, 16u);
    mmgr_line_ch(&encoding_line, ' ');
    mmgr_line_hex(&encoding_line, high, 16u);
    mmgr_line_finish(&encoding_line);
    for (unsigned int at = 0u; at < s_lesson_count; at += 1u)
    {
        if ((s_lessons[at].cause == (unsigned int)OVERSEER_CAUSE_ADMITTED) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_lessons[at].located, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = encoding, .ci = EMBED_FALSE)))
        {
            return 1;
        }
    }
    return 0;
}

int overseer_blocks(const char *located, const char *carrier, char *why, embed_word room)
{
    char joined[OVERSEER_STANDING_MAX_LEN];
    overseer_located_joined(located, joined);
    for (unsigned int at = 0u; at < s_lesson_count; at += 1u)
    {
        const OverseerLesson *const lesson = &s_lessons[at];
        // a lesson of an admission or of a reach admits, and blocks nothing
        if ((lesson->cause == (unsigned int)OVERSEER_CAUSE_ADMITTED) ||
            (lesson->cause == (unsigned int)OVERSEER_CAUSE_REACH))
        {
            continue;
        }
        if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lesson->located, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = joined, .ci = EMBED_FALSE)) &&
            ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lesson->carrier, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                         .other = "*", .ci = EMBED_FALSE)) ||
             (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lesson->carrier, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                         .other = carrier, .ci = EMBED_FALSE))))
        {
            VerbaLinea why_line = {why, room, 0ULL};
            mmgr_line_put(&why_line, "overseen: the conference blocked it, its cause ");
            mmgr_line_put(&why_line, s_cause_words[lesson->cause]);
            mmgr_line_finish(&why_line);
            return 1;
        }
    }
    return 0;
}

unsigned int overseer_lessons_read(const QryShared *run)
{
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    if ((run == EMBED_NULL) || !qry_member_blob(OVERSEER_LESSONS, &bytes, &size, EMBED_NULL))
    {
        return 0u;
    }
    unsigned int read = 0u;
    unsigned long long at = 0ULL;
    while (at < size)
    {
        const unsigned char *const line = bytes + at;
        const unsigned char *const found = (const unsigned char *)EMBED_CALL(
            memor.chr, MemoriaCfg, .src = line, .bytes = (embed_word)(size - at), .val = '\n');
        const embed_word length = (embed_word)(((found != EMBED_NULL) ? found : (bytes + size)) - line);
        at += (unsigned long long)length + 1ULL;
        char text[OVERSEER_STANDING_MAX_LEN + 128u];
        overseer_trimmed((const char *)line, (const char *)line + length, text, EMBED_SIZEOF(text));
        char cause[32];
        char carrier[OVERSEER_CARRIER_MAX_LEN];
        const char *located = text;
        int lesson = line_characters(&located, "lesson ") && line_word(&located, cause, EMBED_SIZEOF(cause)) &&
                     line_word(&located, carrier, EMBED_SIZEOF(carrier));
        while (lesson && ((*located == ' ') || (*located == '\t')))
        {
            located += 1;
        }
        if (lesson && (*located != '\0'))
        {
            read += (unsigned int)overseer_lesson_stored(overseer_cause_read(cause), carrier, located);
        }
    }
    s_lessons_in_run = s_lesson_count;
    return read;
}

int overseer_lessons_passed(const QryShared *run)
{
    if (run == EMBED_NULL)
    {
        return 0;
    }
    // the run holds every lesson up to s_lessons_in_run, and the store adds a lesson only after them
    if (s_lesson_count == s_lessons_in_run)
    {
        return 1;
    }
    // a line a lesson, each sized for its longest
    static char s_lessons_text[OVERSEER_LESSONS_MAX * (OVERSEER_STANDING_MAX_LEN + OVERSEER_CARRIER_MAX_LEN + 32u)];
    VerbaLinea text = {s_lessons_text, EMBED_SIZEOF(s_lessons_text), 0ULL};
    for (unsigned int at = 0u; at < s_lesson_count; at += 1u)
    {
        const OverseerLesson *const lesson = &s_lessons[at];
        mmgr_line_put(&text, "lesson ");
        mmgr_line_put(&text, s_cause_words[lesson->cause]);
        mmgr_line_ch(&text, ' ');
        mmgr_line_put(&text, lesson->carrier);
        mmgr_line_ch(&text, ' ');
        mmgr_line_put(&text, lesson->located);
        mmgr_line_ch(&text, '\n');
    }
    const int passed =
        mmgr_line_ok(&text) && (qry_member_append(OVERSEER_LESSONS, text.out, text.at, QRY_ORDINARY) != 0);
    if (passed)
    {
        s_lessons_in_run = s_lesson_count;
    }
    return passed;
}

void overseer_lessons_cleared(void)
{
    s_lesson_count = 0u;
    s_lessons_in_run = 0u;
}

// The accounts. They are a conference named, an account written to the run, a `located` clause joined, and
// a cause read. Also text trimmed, an expert named, a clause read, and an account and the accounts read back.

void overseer_conference_named(const char *identity, char *name)
{
    VerbaLinea line = {name, OVERSEER_NAME_MAX_LEN, 0ULL};
    mmgr_line_put(&line, QRY_CONFERENCE_CALL);
    mmgr_line_ch(&line, '_');
    mmgr_line_put_max(&line, identity, OVERSEER_NAME_MAX_LEN - EMBED_SIZEOF(QRY_CONFERENCE_CALL) - 1u);
    // the name cut to its room; each space of it an underscore
    const embed_word written = (embed_word)mmgr_line_finish(&line);
    for (embed_word at = 0u; at < written; at += 1u)
    {
        name[at] = (name[at] == ' ') ? '_' : name[at];
    }
}

int overseer_account(const QryShared *run, const char *identity, const char *expert, const char *text)
{
    char name[OVERSEER_NAME_MAX_LEN];
    char account[OVERSEER_ACCOUNT_MAX_LEN];
    overseer_conference_named(identity, name);
    VerbaLinea line = {account, EMBED_SIZEOF(account), 0ULL};
    mmgr_line_put_max(&line, expert, OVERSEER_EXPERT_MAX_LEN);
    mmgr_line_put(&line, ": ");
    // the call cuts an account longer than its room, and ends its line
    mmgr_line_put_max(&line, text, EMBED_SIZEOF(account) - line.at - 2u);
    mmgr_line_ch(&line, '\n');
    const embed_word line_length = (embed_word)mmgr_line_finish(&line);
    if (line_length == 0u)
    {
        return 0;
    }
    if ((run == EMBED_NULL) || (qry_member_append(name, account, (unsigned long long)line_length, QRY_ORDINARY) == 0))
    {
        return 0;
    }
    // the account goes to the conference that the round holds too, as the run holds it
    overseer_round_appended(name, account, (unsigned long long)line_length);
    return 1;
}

void overseer_located_joined(const char *located, char *joined)
{
    // the text cut to the room, then each line end, reached from the one before it, written as a space
    embed_word length =
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .src = located, .cap = OVERSEER_STANDING_MAX_LEN, .dst = joined);
    for (embed_word at = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = joined, .cap = length, .other = "\r\n");
         at < length;
         at += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &joined[at], .cap = length - at, .other = "\r\n"))
    {
        joined[at] = ' ';
    }
    while ((length != 0u) && (joined[length - 1u] == ' '))
    {
        length -= 1u;
    }
    joined[length] = '\0';
}

// the cause `word` reads, OVERSEER_CAUSE_NONE where it reads none
static unsigned int overseer_cause_read(const char *word)
{
    for (unsigned int at = 1u; at < (EMBED_SIZEOF(s_cause_words) / EMBED_SIZEOF(s_cause_words[0])); at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = s_cause_words[at], .ci = EMBED_FALSE))
        {
            return at;
        }
    }
    return OVERSEER_CAUSE_NONE;
}

// `text` from `from` to `to` copied into `into`, which has room for `room`, the spaces at both ends left out
static void overseer_trimmed(const char *from, const char *to, char *into, embed_word room)
{
    // Explicit cast takes the bytes of the stretch as a count, which never runs back
    from += (from < to)
                ? EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = from, .cap = (embed_word)(to - from), .other = " ")
                : 0u;
    while ((to > from) && ((to[-1] == ' ') || (to[-1] == '\n') || (to[-1] == '\r')))
    {
        to -= 1;
    }
    // the stretch is not negative, and the call cuts it to the room
    embed_word length = (embed_word)(to - from);
    length = (length < (room - 1u)) ? length : (room - 1u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into, .src = from, .bytes = length);
    into[length] = '\0';
}

// the expert `expert` named among those the conference received, once
static void overseer_expert_named(OverseerTally *tally, const char *expert)
{
    for (unsigned int at = 0u; at < tally->expert_count; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = tally->experts[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = expert, .ci = EMBED_FALSE))
        {
            return;
        }
    }
    if (tally->expert_count < OVERSEER_EXPERTS_MAX)
    {
        (void)verba_finis.finish(
            &(VerbaFinisCfg){.out = tally->experts[tally->expert_count],
                             .cap = OVERSEER_EXPERT_MAX_LEN,
                             .at = verba_textus.put_clip(&(VerbaTextusCfg){.out = tally->experts[tally->expert_count],
                                                                           .cap = OVERSEER_EXPERT_MAX_LEN,
                                                                           .at = 0u,
                                                                           .text = expert})});
        tally->expert_count += 1u;
    }
}

// one clause `clause` of `expert`'s account read into `received`; a vote of an admission conference is one word
static void overseer_clause_read(OverseerTally *tally, const char *expert, const char *clause)
{
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = clause, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "admit",
                   .ci = EMBED_FALSE))
    {
        tally->admits += 1u;
        return;
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = clause, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "block",
                   .ci = EMBED_FALSE))
    {
        tally->blocks += 1u;
        return;
    }
    const char *const space =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = clause, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ' ');
    if (space == EMBED_NULL)
    {
        return;
    }
    char word[32];
    char rest[OVERSEER_CLAUSE_MAX_LEN];
    overseer_trimmed(clause, space, word, EMBED_SIZEOF(word));
    overseer_trimmed(
        space + 1, clause + EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = clause, .cap = PLATFORM_TEXT_TO_TERMINATOR),
        rest, EMBED_SIZEOF(rest));
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "cause",
                   .ci = EMBED_FALSE))
    {
        const unsigned int cause = overseer_cause_read(rest);
        if ((cause != OVERSEER_CAUSE_NONE) && (tally->vote_count < OVERSEER_VOTES_MAX))
        {
            (void)verba_finis.finish(&(VerbaFinisCfg){
                .out = tally->votes[tally->vote_count].expert,
                .cap = OVERSEER_EXPERT_MAX_LEN,
                .at = verba_textus.put_clip(&(VerbaTextusCfg){.out = tally->votes[tally->vote_count].expert,
                                                              .cap = OVERSEER_EXPERT_MAX_LEN,
                                                              .at = 0u,
                                                              .text = expert})});
            tally->votes[tally->vote_count].cause = cause;
            tally->vote_count += 1u;
        }
    }
    else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "stand-in", .ci = EMBED_FALSE))
    {
        tally->addresses |= (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = rest, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                        .other = "addresses", .ci = EMBED_FALSE))
                                ? 1
                                : 0;
        tally->controls |= (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = rest, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                       .other = "controls", .ci = EMBED_FALSE))
                               ? 1
                               : 0;
        tally->scratch |= (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = rest, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                      .other = "scratch", .ci = EMBED_FALSE))
                              ? 1
                              : 0;
    }
    else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "carrier",
                        .ci = EMBED_FALSE))
    {
        // the name of a carrier is the number of its chain, far inside the room. The call cuts a longer one to it
        (void)verba_finis.finish(
            &(VerbaFinisCfg){.out = tally->carrier,
                             .cap = EMBED_SIZEOF(tally->carrier),
                             .at = verba_textus.put_clip(&(VerbaTextusCfg){
                                 .out = tally->carrier, .cap = EMBED_SIZEOF(tally->carrier), .at = 0u, .text = rest})});
    }
    else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "learning", .ci = EMBED_FALSE))
    {
        (void)verba_finis.finish(&(VerbaFinisCfg){
            .out = tally->learning,
            .cap = EMBED_SIZEOF(tally->learning),
            .at = verba_textus.put_clip(&(VerbaTextusCfg){
                .out = tally->learning, .cap = EMBED_SIZEOF(tally->learning), .at = 0u, .text = rest})});
    }
    else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "counterexample", .ci = EMBED_FALSE))
    {
        (void)verba_finis.finish(&(VerbaFinisCfg){
            .out = tally->counterexample,
            .cap = EMBED_SIZEOF(tally->counterexample),
            .at = verba_textus.put_clip(&(VerbaTextusCfg){
                .out = tally->counterexample, .cap = EMBED_SIZEOF(tally->counterexample), .at = 0u, .text = rest})});
    }
}

// One account, the line from `line` to `end`, read into `received`. It is its expert, then each clause after a `;`,
// with a `located` clause that takes the rest of the line. The account goes as a row of the table of accounts of the
// run. The row holds the conference, the number of the identity of the question, `conference`. Then the text of the
// expert, that of the account, and the cause that it reads, 0 where it reads none
static void overseer_account_read(OverseerTally *tally, const char *line, const char *end,
                                  unsigned long long conference)
{
    const char *const colon =
        (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = line, .bytes = (embed_word)(end - line), .val = ':');
    if ((colon == EMBED_NULL) || (colon == line) ||
        (EMBED_CALL(memor.chr, MemoriaCfg, .src = line, .bytes = (embed_word)(colon - line), .val = ' ') != EMBED_NULL))
    {
        return;
    }
    char expert[OVERSEER_EXPERT_MAX_LEN];
    overseer_trimmed(line, colon, expert, EMBED_SIZEOF(expert));
    overseer_expert_named(tally, expert);
    tally->accounts += 1u;
    char text[OVERSEER_ACCOUNT_MAX_LEN];
    overseer_trimmed(colon + 1, end, text, EMBED_SIZEOF(text));
    const unsigned long long account[3] = {
        conference,
        table_text(expert, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = expert, .cap = PLATFORM_TEXT_TO_TERMINATOR)),
        table_text(text, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR))};
    const unsigned int votes_before = tally->vote_count;
    // each mark reached through the text itself, which the call writes
    const char *const located_found =
        EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "; located ",
                   .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    char *const located = (located_found != EMBED_NULL) ? &text[located_found - text] : EMBED_NULL;
    if (located != EMBED_NULL)
    {
        char joined[OVERSEER_STANDING_MAX_LEN];
        overseer_trimmed(
            located + EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = "; located ", .cap = PLATFORM_TEXT_TO_TERMINATOR),
            text + EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR), joined,
            EMBED_SIZEOF(joined));
        overseer_located_joined(joined, tally->located);
        *located = '\0';
    }
    const char *clause =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ';');
    while (clause != EMBED_NULL)
    {
        const char *const next =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = clause + 1, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ';');
        char one[OVERSEER_CLAUSE_MAX_LEN];
        overseer_trimmed(clause + 1,
                         (next != EMBED_NULL) ? next
                                              : (text + EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text,
                                                                   .cap = PLATFORM_TEXT_TO_TERMINATOR)),
                         one, EMBED_SIZEOF(one));
        overseer_clause_read(tally, expert, one);
        clause = next;
    }
    // the cause the account reads, the last of its cause clauses where it gives one
    unsigned long long row[2u + 4] = {
        0ULL,       0ULL,
        account[0], account[1],
        account[2], (tally->vote_count != votes_before) ? tally->votes[tally->vote_count - 1u].cause : 0ULL};
    who_words(WHO_HERE, row);
    qry_member_append(OVERSEER_ACCOUNTS_TABLE, row, EMBED_SIZEOF(row), QRY_ORDINARY);
}

// every line of `bytes`, `size` of them, read as an account once, each a row of the table of accounts of the run for
// the conference `conference`. A line read before in this conference is the same account received twice. The account of
// the carrier comes twice in that way, in its answer and on the panic line
static void overseer_accounts_read(OverseerTally *tally, const unsigned char *bytes, unsigned long long size,
                                   const unsigned char *before, unsigned long long before_size,
                                   unsigned long long conference)
{
    unsigned long long at = 0ULL;
    while (at < size)
    {
        const unsigned char *const line = bytes + at;
        const unsigned char *const found = (const unsigned char *)EMBED_CALL(
            memor.chr, MemoriaCfg, .src = line, .bytes = (embed_word)(size - at), .val = '\n');
        const unsigned char *const end = (found != EMBED_NULL) ? found : (bytes + size);
        // the line's length, and where it ends, are within the bytes
        const embed_word length = (embed_word)(end - line);
        at += (unsigned long long)length + 1ULL;
        int seen_before = 0;
        unsigned long long seen = 0ULL;
        while (!seen_before && (seen < before_size))
        {
            const unsigned char *const other = before + seen;
            const unsigned char *const other_found = (const unsigned char *)EMBED_CALL(
                memor.chr, MemoriaCfg, .src = other, .bytes = (embed_word)(before_size - seen), .val = '\n');
            const embed_word other_length =
                (embed_word)(((other_found != EMBED_NULL) ? other_found : (before + before_size)) - other);
            seen_before = (other_length == length) &&
                          (EMBED_CALL(memor.cmp, MemoriaCfg, .src = other, .other = line, .bytes = length) == 0);
            seen += (unsigned long long)other_length + 1ULL;
        }
        if (!seen_before && (length != 0u))
        {
            overseer_account_read(tally, (const char *)line, (const char *)end, conference);
        }
    }
}

// The conferences of a round, gathered in one read of the run. Each admission of the round reads its
// conference from them and from the accounts of the round. It reads no record of the whole run. The round drops them
// before it ends

_Static_assert(OVERSEER_NAME_MAX_LEN <= (QRY_GATHERED_MAX_LEN + 1u),
               "a name of a conference must fit the name of a QryGathered");

// The conferences of the round, sorted by name, and their count. `at` of each is 1 while the round holds it, and 0
// where its admissions read the run. Then the bytes of each from the run before the round, at its offset
static QryGathered *s_round_table;
static unsigned int s_round_count;
static unsigned char *s_round_bytes;

// the conference whose text s_conference holds, s_round_count where it holds none, and the bytes of that text
static unsigned int s_round_current;
static unsigned long long s_round_size;

// the place of the conference `name` in s_round_table, s_round_count where the round does not hold it
static unsigned int overseer_round_found(const char *name)
{
    if (s_round_count == 0u)
    {
        return 0u;
    }
    QryGathered key;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = key.name, .bytes = EMBED_SIZEOF(key.name), .val = 0);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .src = name, .cap = EMBED_SIZEOF(key.name), .dst = key.name);
    unsigned int low = 0u;
    unsigned int high = s_round_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_round_table[middle].name, .other = key.name,
                       .bytes = EMBED_SIZEOF(key.name)) < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    const int found = (low < s_round_count) && (s_round_table[low].at != 0u) &&
                      (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_round_table[low].name, .other = key.name,
                                  .bytes = EMBED_SIZEOF(key.name)) == 0);
    return found ? low : s_round_count;
}

static void overseer_round_left(void)
{
    // the accounts of the round that s_conference holds are in no other place. Its admissions then read the run
    if ((s_round_current < s_round_count) && (s_round_size != s_round_table[s_round_current].size))
    {
        s_round_table[s_round_current].at = 0u;
    }
    s_round_current = s_round_count;
    s_round_size = 0ULL;
}

// the text of the conference at `place` of s_round_table, put into s_conference where it does not hold it
static void overseer_round_loaded(unsigned int place)
{
    if (s_round_current == place)
    {
        return;
    }
    overseer_round_left();
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_conference, .src = s_round_bytes + s_round_table[place].offset,
               .bytes = (embed_word)s_round_table[place].size);
    s_round_current = place;
    s_round_size = s_round_table[place].size;
}

static const unsigned char *overseer_round_conference(const char *name, unsigned long long *size)
{
    const unsigned int place = overseer_round_found(name);
    if (place == s_round_count)
    {
        overseer_round_left();
        return EMBED_NULL;
    }
    overseer_round_loaded(place);
    *size = s_round_size;
    return s_conference;
}

static void overseer_round_appended(const char *name, const char *account, unsigned long long length)
{
    const unsigned int place = overseer_round_found(name);
    if (place == s_round_count)
    {
        return;
    }
    overseer_round_loaded(place);
    // a conference past the room of s_conference is one that the run does not gather either
    if (length > (OVERSEER_CONFERENCE_BYTES - s_round_size))
    {
        s_round_table[place].at = 0u;
        s_round_current = s_round_count;
        s_round_size = 0ULL;
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_conference + s_round_size, .src = account, .bytes = (embed_word)length);
    s_round_size += length;
}

int overseer_conference_kept(const char *identity)
{
    char name[OVERSEER_NAME_MAX_LEN];
    overseer_conference_named(identity, name);
    return overseer_round_found(name) != s_round_count;
}

int overseer_conferences_gathered(const char *identities, embed_word stride, unsigned int count)
{
    overseer_conferences_dropped();
    unsigned int named = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        named += (identities[(embed_word)at * stride] != '\0') ? 1u : 0u;
    }
    if (named == 0u)
    {
        return 1;
    }
    // The table of the conferences and the room of its sort, both of the count of names. The round drops them before
    // it ends, and they go on the temporary tier
    QryGathered *const table = (QryGathered *)platform_cell_taken(
        2ULL * named * EMBED_SIZEOF(QryGathered), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (table == EMBED_NULL)
    {
        return 0;
    }
    unsigned int filled = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const char *const identity = &identities[(embed_word)at * stride];
        if (identity[0] == '\0')
        {
            continue;
        }
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &table[filled], .bytes = EMBED_SIZEOF(table[filled]), .val = 0);
        overseer_conference_named(identity, table[filled].name);
        filled += 1u;
    }
    unsigned long long to = 0ULL;
    const unsigned long long sum = qry_member_named_counted(table, table + named, named, &to);
    // the bytes of each conference from the run before the round, one cell at their sum. The round drops it before it
    // ends, and it goes on the temporary tier
    unsigned char *const bytes = (unsigned char *)platform_cell_taken(
        (sum != 0ULL) ? sum : 1ULL, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (bytes == EMBED_NULL)
    {
        platform_cell_released(table, platform_place_g_program_owner);
        return 0;
    }
    unsigned long long offset = 0ULL;
    for (unsigned int at = 0u; at < named; at += 1u)
    {
        table[at].offset = offset;
        offset += table[at].size;
    }
    qry_member_named_filled(table, named, to, bytes);
    for (unsigned int at = 0u; at < named; at += 1u)
    {
        // The round keeps no conference of a name twice in it, as the accounts of one question go to the conference of
        // the other.
        // Nor is a conference past the room of s_conference, which the run does not gather either
        const int twice =
            ((at > 0u) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = table[at - 1u].name, .other = table[at].name,
                                      .bytes = EMBED_SIZEOF(table[at].name)) == 0)) ||
            (((at + 1u) < named) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = table[at + 1u].name,
                                                .other = table[at].name, .bytes = EMBED_SIZEOF(table[at].name)) == 0));
        table[at].at =
            (!twice && (table[at].filled == table[at].size) && (table[at].size <= OVERSEER_CONFERENCE_BYTES)) ? 1u : 0u;
    }
    s_round_table = table;
    s_round_count = named;
    s_round_bytes = bytes;
    s_round_current = named;
    s_round_size = 0ULL;
    return 1;
}

void overseer_conferences_dropped(void)
{
    if (s_round_table != EMBED_NULL)
    {
        platform_cell_released(s_round_bytes, platform_place_g_program_owner);
        platform_cell_released(s_round_table, platform_place_g_program_owner);
    }
    s_round_table = EMBED_NULL;
    s_round_count = 0u;
    s_round_bytes = EMBED_NULL;
    s_round_current = 0u;
    s_round_size = 0ULL;
}
