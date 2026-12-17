// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ruling.c: what the overseer rules. That is a lesson stored, what the overseer stated, the conference convened and
// what it ruled, and the admission of a blocked encoding or reach. Then what the lessons admit and block, and the
// lessons read, passed and cleared
#include "../../../../../../includes/parsers/line_read.h"
#include "../../../../../../includes/parsers/who.h"
#include "../../../../../../includes/platform/platform.h"
#include "../table_text.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "overseer_internal.h"
#include "verba_scribo/verba_scribo.h"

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
    const size_t length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = ruling->text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    (void)verba_finis.finish(&(VerbaFinisCfg){
        .out = ruling->text + length,
        .cap = sizeof(ruling->text) - length,
        .at = verba_textus.put_clip(&(VerbaTextusCfg){
            .out = ruling->text + length, .cap = sizeof(ruling->text) - length, .at = 0u, .text = text})});
}

// the conference and the panic call, each every record of its name the run contains, gathered
unsigned char s_conference[OVERSEER_CONFERENCE_BYTES];
static unsigned char s_call[OVERSEER_CONFERENCE_BYTES];

int overseer_convened(const QryShared *run, const char *identity, int other_way_put, OverseerRuling *ruling)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = ruling, .bytes = sizeof(*ruling), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_conference_tally, .bytes = sizeof(s_conference_tally), .val = 0);
    OverseerTally *const tally = &s_conference_tally;
    char name[OVERSEER_NAME_MAX_LEN];
    overseer_conference_named(identity, name);
    const unsigned char *const conference = s_conference;
    overseer_round_left();
    const unsigned long long gathered = qry_member_gathered(name, s_conference, sizeof(s_conference));
    const unsigned long long conference_size = (gathered == QRY_MEMBER_UNREAD) ? 0ULL : gathered;
    // a question that no party called a conference of, one answered as blocked or halted by the line, goes to no one
    if ((run == NULL) || (conference_size == 0ULL))
    {
        return 0;
    }
    // the conference named in each row of it by the number of the question's identity
    const unsigned long long question = table_text(
        identity, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = identity, .cap = PLATFORM_TEXT_TO_TERMINATOR));
    overseer_accounts_read(tally, conference, conference_size, NULL, 0ULL, question);
    // a panic on the line: every party's account of it received too, those the conference already contains received
    // once
    if (qry_member_panicked() != 0ULL)
    {
        const unsigned long long call_size = qry_member_gathered(QRY_PANIC_CALL, s_call, sizeof(s_call));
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
    VerbaLinea count_line = {count, sizeof(count), 0ULL};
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
            qry_member_append(OVERSEER_LESSONS_TABLE, lesson, sizeof(lesson), QRY_ORDINARY);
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
    qry_member_append(OVERSEER_CONFERENCES_TABLE, ruled, sizeof(ruled), QRY_ORDINARY);
    return 1;
}

// The admission of the question `identity` by its conference, of `cause` admitted or reach. On an admission, the lesson
// of `cause` for `located` at every carrier, and `what` and `rule` name it in the ruling's words. The return is 1
// where the conference admitted it
static int overseer_admitted(const QryShared *run, const char *identity, const char *located, unsigned int cause,
                             const char *what, const char *rule, OverseerRuling *ruling)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = ruling, .bytes = sizeof(*ruling), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_conference_tally, .bytes = sizeof(s_conference_tally), .val = 0);
    OverseerTally *const tally = &s_conference_tally;
    char name[OVERSEER_NAME_MAX_LEN];
    overseer_conference_named(identity, name);
    const unsigned char *const conference = s_conference;
    // the conference that the round holds, or else every record of it that the run contains
    unsigned long long kept_size = 0ULL;
    const unsigned long long gathered = (overseer_round_conference(name, &kept_size) != NULL)
                                            ? kept_size
                                            : qry_member_gathered(name, s_conference, sizeof(s_conference));
    const unsigned long long conference_size = (gathered == QRY_MEMBER_UNREAD) ? 0ULL : gathered;
    if ((run == NULL) || (conference_size == 0ULL))
    {
        return 0;
    }
    const unsigned long long question = table_text(
        identity, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = identity, .cap = PLATFORM_TEXT_TO_TERMINATOR));
    overseer_accounts_read(tally, conference, conference_size, NULL, 0ULL, question);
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
    VerbaLinea count_line = {count, sizeof(count), 0ULL};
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
            qry_member_append(OVERSEER_LESSONS_TABLE, lesson, sizeof(lesson), QRY_ORDINARY);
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
    qry_member_append(OVERSEER_CONFERENCES_TABLE, ruled, sizeof(ruled), QRY_ORDINARY);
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
    VerbaLinea encoding_line = {encoding, sizeof(encoding), 0ULL};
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

int overseer_blocks(const char *located, const char *carrier, char *why, size_t room)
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
    const unsigned char *bytes = NULL;
    unsigned long long size = 0ULL;
    if ((run == NULL) || !qry_member_blob(OVERSEER_LESSONS, &bytes, &size, NULL))
    {
        return 0u;
    }
    unsigned int read = 0u;
    unsigned long long at = 0ULL;
    while (at < size)
    {
        const unsigned char *const line = bytes + at;
        const unsigned char *const found = (const unsigned char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = line,
                                                                             .bytes = (size_t)(size - at), .val = '\n');
        const size_t length = (size_t)(((found != NULL) ? found : (bytes + size)) - line);
        at += (unsigned long long)length + 1ULL;
        char text[OVERSEER_STANDING_MAX_LEN + 128u];
        overseer_trimmed((const char *)line, (const char *)line + length, text, sizeof(text));
        char cause[32];
        char carrier[OVERSEER_CARRIER_MAX_LEN];
        const char *located = text;
        int lesson = line_characters(&located, "lesson ") && line_word(&located, cause, sizeof(cause)) &&
                     line_word(&located, carrier, sizeof(carrier));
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
    if (run == NULL)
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
    VerbaLinea text = {s_lessons_text, sizeof(s_lessons_text), 0ULL};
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
