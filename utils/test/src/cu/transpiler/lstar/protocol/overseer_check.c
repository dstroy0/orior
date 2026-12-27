// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// overseer_check.c: the check holds the overseer to overseer.h on the accounts that a run gets. It also holds the
// teacher's conference on a carrier that reaches no part (overseer_carrier.c).
//
//   consensus   Two experts read one cause and agree. The overseer names the cause, the side that brought it on,
//               the guidance and the lesson. It gives them to the conference as its account.
//
//   dissent     Two experts read two causes, and the overseer rules nothing. The learner goes on as it would.
//
//   exception   An exception agrees with the cause that another expert reads.
//
//   context     Where the stand-in does not do a cause, the cause is the link's context's. The stand-in goes on to
//               its next link.
//
//   roster      An expert that the overseer names nowhere joins when it hands an account. The overseer counts its
//               cause.
//
//   waits       The stand-in brought it on, and the pair already stands the other way round. The relation waits.
//
//   silent      A conference where no expert reads a cause rules nothing. No one receives a question that no party
//               called a conference of.
//
//   lessons     A lesson blocks its stand-in as written at its carrier, or at every carrier where its encoding is the
//               cause. It blocks nothing else. The check reads back whole the lessons that the run gets.
//
//   teacher     A question that the carrier refuses calls a conference that holds the teacher's account and the
//               carrier's. A question whose carrier outlasts its time calls one that holds the teacher's.
//
//   airlock     A round reaches the carrier only once the cross read it and passed a gated list after it. Nothing
//               carries a round that the cross did not read, or one with no gated list after it. Nothing carries a
//               round of a channel that has no airlock, where the carrier gets no gated list. With the real carrier
//               and cross, a code that the vendor reads clean passes with nothing gated. The gate takes an instruction
//               that the vendor calls illegal by its encoding. Every reading goes through the run's streams
//               (run_channel.h, measuring_stick_query.c).
//
//   tables      A conference that the teacher convenes is a row of the run's conferences. Each account that it
//               received is a row of its accounts, and its lesson is a row of its lessons. Each row names the
//               conference by the number of the question's identity.
//
//   verdicts    With the real carrier, each question that its gate reads is a row of the run's table of verdicts,
//               keyed to its query. The row reads gated where a rule broke, and its reason is a text of the table of
//               texts. A query that the gate reads again is a second row of it.
//
//   check       Take a question that the cross refuses only for a register past the count that its kernel allots.
//               The teacher puts it again with the count that clears it, reads it again and carries it. A question
//               that the cross refuses for what no count clears retains its count. Each refusal and each count given
//               is a line of the teacher's trace.
//
//   admission   Take a question that the gate blocks for its key unknown, and that the cross reads clear. R holds it
//               censored under a rule of the gate's own. Its conference admits it, and the part never saw it.
//
//   recross     R holds a question censored where the vendor's reader called it illegal. R does not answer it. The
//               cross reads it again, here clear, and its conference admits it.
//
//     overseer_check <overseer_carrier> [<orior_cubin_run> <machine file> <layout> <cross> <nvdisasm>]
//
// The check runs in a run whose writer runs, and QRY names it (qry_run.sh). The teacher passes each round critical. A
// critical hand returns once the writer has it on disk
#if !defined(_WIN32)
// setenv and unsetenv are POSIX, outside strict C11
#endif
#include "../../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/transpiler/lstar/protocol/overseer/overseer.h"
#include "../../../../../../../src/cu/transpiler/lstar/protocol/teacher/run_channel.h"

#include "../../../../../../../src/cu/transpiler/lstar/protocol/table_text.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

static unsigned int s_checks = 0u;
static unsigned int s_failed = 0u;

static void check_that(int passed, const char *what)
{
    s_checks += 1u;
    if (passed == 0)
    {
        s_failed += 1u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  FAILED: ");
            mmgr_line_put(output_line, what);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

// the accounts of one conference, each `expert` and `text` in turn, ended by EMBED_NULL, passed to `run`
static void check_accounts(QryShared *run, const char *identity, const char *const *accounts)
{
    for (unsigned int at = 0u; accounts[at] != EMBED_NULL; at += 2u)
    {
        overseer_account(run, identity, accounts[at], accounts[at + 1u]);
    }
}

// every record of a name the run contains, gathered, and a NUL past them
static unsigned char s_gathered[(QRY_WRITER_RING_BYTES / 2ULL) + 1ULL];

// the records `name` of the run gathered into s_gathered: their bytes, 0 where there are none or they do not fit
static unsigned long long check_gathered(const char *name)
{
    const unsigned long long size = qry_member_gathered(name, s_gathered, EMBED_SIZEOF(s_gathered) - 1u);
    const unsigned long long gathered_size = (size == QRY_MEMBER_UNREAD) ? 0ULL : size;
    s_gathered[gathered_size] = 0u;
    return gathered_size;
}

// 1 where the records `name` of the run, gathered, contain `text`
static int check_joined_contains(QryShared *run, const char *name, const char *text)
{
    (void)run;
    return (check_gathered(name) != 0ULL) &&
           (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = (const char *)s_gathered,
                       .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = text, .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .ci = EMBED_FALSE) != EMBED_NULL);
}

// 1 where the conference of `identity` contains `text`
static int check_conference_contains(QryShared *run, const char *identity, const char *text)
{
    char name[OVERSEER_NAME_MAX_LEN];
    overseer_conference_named(identity, name);
    return check_joined_contains(run, name, text);
}

// 1 where the latest blob `name` of the run contains `text`
static int check_latest_contains(QryShared *run, const char *name, const char *text)
{
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    if (!qry_member_blob(name, &bytes, &size, EMBED_NULL))
    {
        return 0;
    }
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    for (unsigned long long at = 0ULL; (at + length) <= size; at += 1ULL)
    {
        if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = bytes + at, .other = text, .bytes = length) == 0)
        {
            return 1;
        }
    }
    return 0;
}

// The rows of the run's table `table`, each of `words` words, whose first column past the who's two words is
// `conference`. The return is their count. The call copies the last of them into `last`, which has room for `words`.
// `cause_reads` gets the count of those whose fourth column, an account's cause, is `cause`
static unsigned int check_rows_of(QryShared *run, const char *table, unsigned int words, unsigned long long conference,
                                  unsigned long long *last, unsigned long long cause, unsigned int *cause_reads)
{
    (void)run;
    const unsigned char *const bytes = s_gathered;
    const unsigned long long size = check_gathered(table);
    unsigned int count = 0u;
    *cause_reads = 0u;
    unsigned long long row[16];
    const embed_word row_size = (embed_word)words * EMBED_SIZEOF(unsigned long long);
    for (unsigned long long at = 0ULL; (words <= 16u) && ((at + row_size) <= size); at += row_size)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = row, .src = bytes + at, .bytes = row_size);
        if (row[2] == conference)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = last, .src = row, .bytes = row_size);
            count += 1u;
            *cause_reads += ((words > 5u) && (row[5] == cause)) ? 1u : 0u;
        }
    }
    return count;
}

// 1 where the run's table of texts contains a row of the number `number`
static int check_text_stored(QryShared *run, unsigned long long number)
{
    (void)run;
    const unsigned char *const bytes = s_gathered;
    const unsigned long long size = check_gathered("texts");
    int found = 0;
    // a text's row: two words of no who, its number, its length, then its bytes filled out to a whole word
    unsigned long long opening[4];
    for (unsigned long long at = 0ULL; !found && ((at + EMBED_SIZEOF(opening)) <= size);)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = opening, .src = bytes + at, .bytes = EMBED_SIZEOF(opening));
        found = (opening[2] == number);
        at += EMBED_SIZEOF(opening) + (((opening[3] + 7ULL) / 8ULL) * 8ULL);
    }
    return found;
}

// The rows of the run's table of verdicts of the query whose code is the latest blob question.bin, in their order. The
// call puts the rule, gated, carried and reason of each into `rule`, `gated`, `carried` and `reason`. Each has room for
// `room`. The return is their count
static unsigned int check_verdicts(QryShared *run, unsigned long long *rule, unsigned long long *gated,
                                   unsigned long long *carried, unsigned long long *reason, unsigned int room)
{
    const unsigned char *code = EMBED_NULL;
    unsigned long long code_size = 0ULL;
    unsigned long long query = 0ULL;
    unsigned int count = 0u;
    (void)run;
    if (!qry_member_blob("question.bin", &code, &code_size, &query))
    {
        return 0u;
    }
    const unsigned char *const bytes = s_gathered;
    const unsigned long long size = check_gathered("verdicts");
    // a verdict's row: the who's two words, then its query, rule, gated, the byte it gated at, its reason and carried
    unsigned long long row[8];
    for (unsigned long long at = 0ULL; ((at + EMBED_SIZEOF(row)) <= size) && (count < room); at += EMBED_SIZEOF(row))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = row, .src = bytes + at, .bytes = EMBED_SIZEOF(row));
        if (row[2] == query)
        {
            rule[count] = row[3];
            gated[count] = row[4];
            reason[count] = row[6];
            carried[count] = row[7];
            count += 1u;
        }
    }
    return count;
}

// 1 where the latest blob `name` of the run is there and contains no byte
static int check_latest_empty(QryShared *run, const char *name)
{
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 1ULL;
    return qry_member_blob(name, &bytes, &size, EMBED_NULL) && (size == 0ULL);
}

// a question's identity as R stores it (kqr.h), into `identity`, which has room for 96. The identity is the hash of its
// code, its registers, its shape and launches, its count of cases and the hash of its cases
static void check_identity(const RunQuestion *question, char *identity)
{
    unsigned long long code = 0xcbf29ce484222325ULL;
    for (unsigned long long at = 0ULL; at < question->code_size; at += 1ULL)
    {
        code = (code ^ question->code[at]) * 0x100000001b3ULL;
    }
    unsigned long long cases = 0xcbf29ce484222325ULL;
    const unsigned char *const words = (const unsigned char *)question->word;
    const embed_word bytes = (embed_word)question->cases * EMBED_SIZEOF(question->word[0]);
    for (embed_word at = 0u; at < bytes; at += 1u)
    {
        cases = (cases ^ words[at]) * 0x100000001b3ULL;
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(identity, 96u);
        mmgr_line_hex(&buffer_line, code, 16u);
        mmgr_line_put(&buffer_line, " ");
        mmgr_line_decimal(&buffer_line, question->registers, 1u);
        mmgr_line_put(&buffer_line, " ");
        mmgr_line_decimal(&buffer_line, question->threads, 1u);
        mmgr_line_put(&buffer_line, " ");
        mmgr_line_decimal(&buffer_line, question->blocks, 1u);
        mmgr_line_put(&buffer_line, " ");
        mmgr_line_decimal(&buffer_line, question->launches, 1u);
        mmgr_line_put(&buffer_line, " ");
        mmgr_line_decimal(&buffer_line, question->cases, 1u);
        mmgr_line_put(&buffer_line, " ");
        mmgr_line_hex(&buffer_line, cases, 16u);
        (void)mmgr_line_finish(&buffer_line);
    }
}

static RunQuestion s_question;
static unsigned char s_code[32];

// the questions of the round, the encodings that each one rules on, and the records of other names before them
#define CHECK_ROUND_QUESTIONS 64u
#define CHECK_ROUND_ENCODINGS 3u
#define CHECK_ROUND_FILLER 20000u

// what one admission rules, as the check compares it
typedef struct
{
    int admitted;
    int taught;
    unsigned int accounts;
    char text[OVERSEER_RULING_MAX_LEN];
} CheckRuled;

static CheckRuled s_plain_ruled[CHECK_ROUND_QUESTIONS][CHECK_ROUND_ENCODINGS];
// the identities of the round, the first of them named again in the last row
static char s_round_identity[CHECK_ROUND_QUESTIONS + 1u][32];

// The identity of the question `at` of the round, under the stem `stem`, into `identity`, which has room for 32
static void check_round_named(const char *stem, unsigned int at, char *identity)
{
    VerbaLinea line = mmgr_line_over(identity, 32u);
    mmgr_line_put(&line, stem);
    mmgr_line_decimal(&line, at, 1u);
    (void)mmgr_line_finish(&line);
}

// The accounts of a round before this one for the question `identity`, number `at`. A question of each five has none,
// and a question of each three has a block from the record
static void check_round_before(QryShared *run, const char *identity, unsigned int at)
{
    if ((at % 5u) == 0u)
    {
        return;
    }
    overseer_account(run, identity, "gate", "contains it, gated in a round before; gray");
    if ((at % 3u) == 0u)
    {
        overseer_account(run, identity, "record", "contains the part's answer to it; block");
    }
}

// The round of the question `identity`, number `at`: the cross's and the gate's accounts, then an admission for each
// encoding. The rulings go into `ruled`, which has room for CHECK_ROUND_ENCODINGS
static void check_round_round(QryShared *run, const char *identity, unsigned int at, CheckRuled *ruled)
{
    overseer_account(run, identity, "cross", "reads 1 instruction(s) of it clear; admit");
    overseer_account(run, identity, "gate", "contains it, gated; gray");
    for (unsigned int encoding = 0u; encoding < CHECK_ROUND_ENCODINGS; encoding += 1u)
    {
        char text[48];
        VerbaLinea text_line = mmgr_line_over(text, EMBED_SIZEOF(text));
        mmgr_line_hex(&text_line, (at * CHECK_ROUND_ENCODINGS) + encoding, 16u);
        mmgr_line_put(&text_line, " 000fc00000000000");
        (void)mmgr_line_finish(&text_line);
        OverseerRuling ruling;
        ruled[encoding].admitted = overseer_admission(run, identity, text, &ruling);
        ruled[encoding].taught = ruling.taught;
        ruled[encoding].accounts = ruling.accounts;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = ruled[encoding].text, .src = ruling.text,
                   .bytes = EMBED_SIZEOF(ruled[encoding].text));
    }
}

// round: the conferences of a round, gathered in one read of the run, rule as the records of the run rule. A question
// with accounts from a round before, one with none, and one named twice in the round each rule the same. The check
// times both ways over a run with CHECK_ROUND_FILLER records of other names
static void check_round(QryShared *run)
{
    overseer_lessons_cleared();
    static const char s_filler[64] = "a record of another name, which no conference reads";
    for (unsigned int at = 0u; at < CHECK_ROUND_FILLER; at += 1u)
    {
        qry_member_append("filler", s_filler, EMBED_SIZEOF(s_filler), QRY_ORDINARY);
    }
    for (unsigned int at = 0u; at < CHECK_ROUND_QUESTIONS; at += 1u)
    {
        char plain[32];
        check_round_named("plain-", at, plain);
        check_round_named("round-", at, s_round_identity[at]);
        check_round_before(run, plain, at);
        check_round_before(run, s_round_identity[at], at);
    }
    // the first question named twice in the round
    check_round_named("round-", 0u, s_round_identity[CHECK_ROUND_QUESTIONS]);
    const unsigned long long plain_began = platform_clock_ns();
    for (unsigned int at = 0u; at < CHECK_ROUND_QUESTIONS; at += 1u)
    {
        char plain[32];
        check_round_named("plain-", at, plain);
        check_round_round(run, plain, at, s_plain_ruled[at]);
    }
    const unsigned long long plain_ns = platform_clock_ns() - plain_began;
    overseer_lessons_cleared();
    const unsigned long long round_began = platform_clock_ns();
    check_that(overseer_conferences_gathered(s_round_identity[0], EMBED_SIZEOF(s_round_identity[0]),
                                             CHECK_ROUND_QUESTIONS + 1u) == 1,
               "round: the conferences of the round are gathered in one read of the run");
    int same = 1;
    int each_kept = 1;
    for (unsigned int at = 0u; at < CHECK_ROUND_QUESTIONS; at += 1u)
    {
        // a question named twice in the round has no conference that the round keeps, and its admissions gather the run
        // as before
        each_kept = each_kept && (overseer_conference_kept(s_round_identity[at]) == ((at == 0u) ? 0 : 1));
        CheckRuled ruled[CHECK_ROUND_ENCODINGS];
        check_round_round(run, s_round_identity[at], at, ruled);
        for (unsigned int encoding = 0u; encoding < CHECK_ROUND_ENCODINGS; encoding += 1u)
        {
            same =
                same && (ruled[encoding].admitted == s_plain_ruled[at][encoding].admitted) &&
                (ruled[encoding].taught == s_plain_ruled[at][encoding].taught) &&
                (ruled[encoding].accounts == s_plain_ruled[at][encoding].accounts) &&
                (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = ruled[encoding].text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = s_plain_ruled[at][encoding].text, .ci = EMBED_FALSE));
        }
    }
    overseer_conferences_dropped();
    const unsigned long long round_ns = platform_clock_ns() - round_began;
    check_that(each_kept,
               "round: the round keeps the conference of each question, but not of the one named twice is not");
    check_that(same, "round: each admission of a conference that the round keeps rules as the run's own records rule");
    check_that((s_plain_ruled[1][0].accounts == 3u) && (s_plain_ruled[1][1].accounts == 4u) &&
                   (s_plain_ruled[1][2].accounts == 5u),
               "round: an admission reads the overseer's accounts of the admissions before it");
    check_that(!s_plain_ruled[3][0].admitted && s_plain_ruled[1][0].admitted,
               "round: a block from a round before keeps the question blocked");
    overseer_lessons_cleared();
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  time: ");
    mmgr_line_decimal(output_line, CHECK_ROUND_QUESTIONS * CHECK_ROUND_ENCODINGS, 1u);
    mmgr_line_put(output_line, " admissions over ");
    mmgr_line_decimal(output_line, CHECK_ROUND_FILLER, 1u);
    mmgr_line_put(output_line, " records, gathered each time ");
    mmgr_line_decimal(output_line, plain_ns / 1000ULL, 1u);
    mmgr_line_put(output_line, " us, kept by the round ");
    mmgr_line_decimal(output_line, round_ns / 1000ULL, 1u);
    mmgr_line_put(output_line, " us\n");
    platform_line_out_ended();
}

int program_main(int count, char **words)
{
    if ((count != 2) && (count != 7))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(
                output_line,
                "overseer_check <overseer_carrier> [<orior_cubin_run> <machine file> <layout> <cross> <nvdisasm>]");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }
    QryShared *const run = qry_member_run();
    check_that(run != EMBED_NULL, "the check runs in a run whose writer runs");
    if (run == EMBED_NULL)
    {
        return 1;
    }
    overseer_lessons_cleared();
    OverseerRuling ruling;

    // consensus: the proctor and the listener read one address, and the stand-in addresses memory
    static const char *const s_consensus[] = {
        "teacher",
        "the question of 32 bytes of code, 16 registers, over 1 cases, the part refused it; the line is quiet",
        "proctor",
        "the launch was refused, the part left whole: CUDA_ERROR_ILLEGAL_ADDRESS (700); cause address",
        "listener",
        "the part stamped 1 Xid critical errors against the launch, Xid 31; cause address",
        "gate",
        "the code read safe, its register fields bound by 16; the gated list loaded; the code contains no probe",
        "learner",
        "the pair a b, b put in place of a at 12:0040; carrier 12; stand-in addresses; located LDG.E R0, [R2.64]",
        "coherence",
        "the pair a b; learning equality_coherence unknown_coherence",
        "counterexample",
        "the pair contains no case apart yet",
        EMBED_NULL};
    check_accounts(run, "check-consensus", s_consensus);
    check_that(overseer_convened(run, "check-consensus", 0, &ruling) == 1, "consensus: the conference is convened");
    check_that(ruling.accounts == 7u, "consensus: every account is received once");
    check_that(ruling.agreed && (ruling.cause == OVERSEER_CAUSE_ADDRESS), "consensus: the cause agreed is an address");
    check_that(ruling.side == OVERSEER_SIDE_STAND_IN, "consensus: the stand-in that addresses memory brought it on");
    check_that(ruling.guidance == OVERSEER_OTHER_WAY, "consensus: the pair is put the other way round");
    check_that(ruling.taught == 1, "consensus: a lesson is taught");
    check_that(EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = ruling.text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                          .other = "equality_coherence", .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                          .ci = EMBED_FALSE) != EMBED_NULL,
               "consensus: the ruling states what the learner was after");
    check_that(check_conference_contains(run, "check-consensus", "overseer: 7 accounts received"),
               "consensus: the ruling is passed to the conference as the overseer's account");

    // tables: the conference is a row of the run's conferences. Each account that it received is a row of its accounts,
    // and its lesson is a row of its lessons. Each row names the conference by the number of the question's identity
    const unsigned long long consensus =
        table_text("check-consensus", EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = "check-consensus",
                                                 .cap = PLATFORM_TEXT_TO_TERMINATOR));
    unsigned long long last[10];
    unsigned int reads = 0u;
    check_that((check_rows_of(run, "conferences", 10u, consensus, last, 0ULL, &reads) == 1u) && (last[3] == 1ULL) &&
                   (last[4] == OVERSEER_CAUSE_ADDRESS) && (last[5] == OVERSEER_SIDE_STAND_IN) &&
                   (last[6] == OVERSEER_OTHER_WAY) && (last[7] == 7ULL) && (last[8] == 1ULL) &&
                   check_text_stored(run, last[9]),
               "tables: the conference is a row of the run's conferences, its ruling, its seven accounts, its lesson "
               "and its words");
    check_that((check_rows_of(run, "accounts", 6u, consensus, last, OVERSEER_CAUSE_ADDRESS, &reads) == 7u) &&
                   (reads == 2u),
               "tables: each of its seven accounts is a row of the run's accounts, two of them reading an address");
    check_that((check_rows_of(run, "lessons", 6u, consensus, last, 0ULL, &reads) == 1u) &&
                   (last[3] == OVERSEER_CAUSE_ADDRESS) && check_text_stored(run, last[5]),
               "tables: its lesson is a row of the run's lessons, its cause and the stand-in as written");

    // dissent: two causes, and the overseer rules nothing
    static const char *const s_dissent[] = {
        "proctor", "CUDA_ERROR_ILLEGAL_INSTRUCTION (715); cause instruction", "listener", "Xid 31; cause address",
        "learner", "the pair a c; carrier 12; located IADD3 R0, R1, R2, RZ",  EMBED_NULL};
    check_accounts(run, "check-dissent", s_dissent);
    check_that(overseer_convened(run, "check-dissent", 0, &ruling) == 1, "dissent: the conference is convened");
    check_that(!ruling.agreed && (ruling.guidance == OVERSEER_HANDS_OFF) && !ruling.taught,
               "dissent: two causes rule nothing, the learner left to go on as it would");
    check_that(
        EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = ruling.text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                   .other = "every cause read the question's own: proctor reads instruction, listener reads address",
                   .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL,
        "dissent: the ruling records the dissent, every cause the question's own");

    // exception: an exception agrees with an instruction, and the lesson blocks an encoding at every carrier
    static const char *const s_exception[] = {
        "proctor", "CUDA_ERROR_LAUNCH_FAILED (719); cause exception",        "listener", "Xid 13; cause instruction",
        "learner", "the pair d e; carrier 7; located IMAD.X R1, R2, R3, R4", EMBED_NULL};
    check_accounts(run, "check-exception", s_exception);
    check_that(overseer_convened(run, "check-exception", 0, &ruling) == 1, "exception: the conference is convened");
    check_that(ruling.agreed && (ruling.cause == OVERSEER_CAUSE_INSTRUCTION) && (ruling.side == OVERSEER_SIDE_STAND_IN),
               "exception: an exception agrees with an instruction, the stand-in's encoding");

    // context: an address the stand-in does not reach is the link's context's
    static const char *const s_context[] = {
        "proctor", "CUDA_ERROR_ILLEGAL_ADDRESS (700); cause address",       "listener", "Xid 31; cause address",
        "learner", "the pair f g; carrier 5; located IADD3 R0, R1, R2, RZ", EMBED_NULL};
    check_accounts(run, "check-context", s_context);
    check_that(overseer_convened(run, "check-context", 0, &ruling) == 1, "context: the conference is convened");
    check_that((ruling.side == OVERSEER_SIDE_CONTEXT) && (ruling.guidance == OVERSEER_ANOTHER_LINK),
               "context: the stand-in goes on to its next link");

    // roster and waits: an expert named nowhere joins, and a stand-in that controls, put both ways, waits
    static const char *const s_roster[] = {"survivors", "the gate's survivors contained none of it; cause time",
                                           "proctor",   "CUDA_ERROR_LAUNCH_TIMEOUT (702); cause time",
                                           "learner",   "the pair h i; carrier 3; stand-in controls; located BRA 0x40",
                                           EMBED_NULL};
    check_accounts(run, "check-roster", s_roster);
    check_that(overseer_convened(run, "check-roster", 1, &ruling) == 1, "roster: the conference is convened");
    check_that(EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = ruling.text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                          .other = "survivors", .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                          .ci = EMBED_FALSE) != EMBED_NULL,
               "roster: an expert named nowhere is included");
    check_that(ruling.agreed && (ruling.cause == OVERSEER_CAUSE_TIME) && (ruling.side == OVERSEER_SIDE_STAND_IN),
               "roster: its cause is counted, and the stand-in that controls brought it on");
    check_that(ruling.guidance == OVERSEER_WAITS, "waits: put the other way round already, the relation waits");

    // silent: no cause, and no conference
    static const char *const s_silent[] = {"teacher", "the carrier was ended, out of time, code 0; the line is quiet",
                                           EMBED_NULL};
    check_accounts(run, "check-silent", s_silent);
    check_that(overseer_convened(run, "check-silent", 0, &ruling) == 1, "silent: the conference is convened");
    check_that(!ruling.agreed && (ruling.guidance == OVERSEER_HANDS_OFF) &&
                   (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = ruling.text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "no expert reads a cause", .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .ci = EMBED_FALSE) != EMBED_NULL),
               "silent: no cause read, nothing ruled");
    check_that(overseer_convened(run, "check-never", 0, &ruling) == 0,
               "silent: a question with no conference is received by no one");

    // lessons: as narrow as their conferences, and read back whole from the run
    char why[160];
    check_that(overseer_blocks("LDG.E R0, [R2.64]", "12", why, EMBED_SIZEOF(why)),
               "lessons: an address is blocked at its carrier");
    check_that(!overseer_blocks("LDG.E R0, [R2.64]", "13", why, EMBED_SIZEOF(why)), "lessons: and at no other");
    check_that(overseer_blocks("IMAD.X R1, R2, R3, R4", "99", why, EMBED_SIZEOF(why)),
               "lessons: an encoding is blocked at every carrier");
    check_that(overseer_blocks("IADD3 R0, R1, R2, RZ", "5", why, EMBED_SIZEOF(why)) &&
                   !overseer_blocks("IADD3 R0, R1, R2, RZ", "6", why, EMBED_SIZEOF(why)) &&
                   !overseer_blocks("IADD3 R0, R1, R2, RZ", "12", why, EMBED_SIZEOF(why)),
               "lessons: a context is blocked at its carrier, and a dissent teaches nothing");
    check_that(!overseer_blocks("IADD3 R0, R1, R2, R3", "5", why, EMBED_SIZEOF(why)),
               "lessons: another writing of the form is not blocked");
    const unsigned char *lessons_text = EMBED_NULL;
    unsigned long long lessons_size = 0ULL;
    qry_member_settled();
    check_that(!qry_member_blob(OVERSEER_LESSONS, &lessons_text, &lessons_size, EMBED_NULL),
               "lessons: a ruling that teaches one passes no lessons to the run");
    check_that(overseer_lessons_passed(run) == 1, "lessons: passed to the run");
    unsigned long long lessons_passed_at = 0ULL;
    unsigned long long lessons_again_at = 0ULL;
    qry_member_settled();
    const int lessons_found = qry_member_blob(OVERSEER_LESSONS, &lessons_text, &lessons_size, &lessons_passed_at);
    check_that(overseer_lessons_passed(run) == 1, "lessons: passed again with none new");
    qry_member_settled();
    check_that(lessons_found && qry_member_blob(OVERSEER_LESSONS, &lessons_text, &lessons_size, &lessons_again_at) &&
                   (lessons_again_at == lessons_passed_at),
               "lessons: a pass with none new puts nothing in the run");
    overseer_lessons_cleared();
    check_that(!overseer_blocks("BRA 0x40", "3", why, EMBED_SIZEOF(why)), "lessons: let go, none blocks");
    check_that(overseer_lessons_read(run) == 4u, "lessons: the four taught read back from the run");
    check_that(overseer_blocks("BRA 0x40", "3", why, EMBED_SIZEOF(why)) &&
                   overseer_blocks("IMAD.X R1, R2, R3, R4", "1", why, EMBED_SIZEOF(why)),
               "lessons: read back, each blocks as it did");

    // teacher: a question the carrier refuses, through an airlock whose cross reads the round, calls a conference of
    // the teacher's account and the carrier's
    const char *const refusing[] = {words[1], "refuse",  "--gated", "gated.txt", "--pop",     words[1],
                                    "pop",    "--cross", words[1],  "cross",     "gated.txt", EMBED_NULL};
    check_that(run_channel_open(refusing, 10000000ULL) == 1, "teacher: the channel opens on the refusing carrier");
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_code); at += 1u)
    {
        s_code[at] = (unsigned char)(at * 7u);
    }
    static unsigned int s_question_word[1][RUN_IN_WORDS];
    static unsigned long long s_question_answered[1];
    s_question.word = s_question_word;
    s_question.answered = s_question_answered;
    s_question.code = s_code;
    s_question.code_size = EMBED_SIZEOF(s_code);
    s_question.registers = 16u;
    s_question.place = RUN_PLACE_NONE;
    s_question.cases = 1u;
    run_channel_put(&s_question);
    check_that(s_question.outcome == RUN_ILLEGAL, "teacher: the refusal comes back illegal");
    char identity[96];
    check_identity(&s_question, identity);
    check_that(check_conference_contains(run, identity, "teacher: the question of 32 bytes of code"),
               "teacher: the refusal's conference contains the teacher's account");
    check_that(check_conference_contains(run, identity, "proctor: the launch of question.bin") &&
                   check_conference_contains(run, identity, "listener: the part stamped 1 Xid"),
               "teacher: and the carrier's accounts, as the carrier reported them");
    overseer_account(
        run, identity, "learner",
        "the pair j k, k put in place of j at 9:0010; carrier 9; stand-in addresses; located ST.E [R4.64], R0");
    check_that(overseer_convened(run, identity, 0, &ruling) == 1 && ruling.agreed &&
                   (ruling.cause == OVERSEER_CAUSE_ADDRESS) && (ruling.guidance == OVERSEER_OTHER_WAY),
               "teacher: the conference rules on the carrier's and the learner's accounts");
    check_that(check_latest_contains(run, "airlock.txt", " airlock_answers.txt "),
               "airlock: the round's list is passed with its answers renamed for the pop");
    char line[256];
    {
        VerbaLinea buffer_line = mmgr_line_over(line, EMBED_SIZEOF(line));
        mmgr_line_put(&buffer_line, "teacher: ");
        mmgr_line_put(&buffer_line, identity);
        mmgr_line_put(&buffer_line, " carried: illegal, refused CUDA_ERROR_ILLEGAL_ADDRESS");
        (void)mmgr_line_finish(&buffer_line);
    }
    check_that(check_latest_contains(run, "trace", line),
               "trace: the teacher's line for the refused question is in the run");
    run_channel_close();

    // airlock: nothing carries a round that the cross does not read, or reads and passes no gated list after
    static const char *const s_crossings[] = {"unread", "silent"};
    for (unsigned int crossing = 0u; crossing < 2u; crossing += 1u)
    {
        const char *const unread[] = {words[1], "refuse",  "--gated", "gated.txt",           "--pop",     words[1],
                                      "pop",    "--cross", words[1],  s_crossings[crossing], "gated.txt", EMBED_NULL};
        check_that(run_channel_open(unread, 10000000ULL) == 1, "airlock: the channel opens");
        s_code[1] = (unsigned char)(0xa0u + crossing);
        run_channel_put(&s_question);
        check_identity(&s_question, identity);
        check_that((s_question.outcome == RUN_NO_CHANNEL) &&
                       (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = s_question.refused,
                                   .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "the airlock",
                                   .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL) &&
                       !check_conference_contains(run, identity, "proctor:"),
                   (crossing == 0u) ? "airlock: a round the cross did not read never reaches the carrier"
                                    : "airlock: a round with no gated list passed after it never reaches the carrier");
        run_channel_close();
    }

    // airlock: a live channel with none, and a carrier passed no gated list, carries nothing. An airlock whose carrier
    // reads no gated list does not open
    const char *const open_air[] = {words[1], "refuse", EMBED_NULL};
    check_that(run_channel_open(open_air, 10000000ULL) == 1, "airlock: a channel with none opens");
    s_code[1] = 0xb0u;
    run_channel_put(&s_question);
    check_that((s_question.outcome == RUN_NO_CHANNEL) &&
                   (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = s_question.refused,
                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "has none",
                               .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL),
               "airlock: and carries nothing");
    run_channel_close();
    const char *const ungated_words[] = {words[1],  "refuse", "--pop", words[1],    "pop",
                                         "--cross", words[1], "cross", "gated.txt", EMBED_NULL};
    check_that(run_channel_open(ungated_words, 10000000ULL) == 0,
               "airlock: one whose carrier reads no gated list does not open");

    // the part's reach at 41 registers: a container that declares 41 names up to R40. A refusal goes again with the
    // least answered count that reaches the register it names. The check reads the reach off a .ksc that it writes
    // beside the carrier
    char past_path[1024];
    // the carrier's folder: its path through the last separator of either kind. Explicit cast reads the found byte as
    // an offset into the path
    const char *const slash =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = words[1], .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '/');
    const char *const back =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = words[1], .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\\');
    const char *const separator = ((back != EMBED_NULL) && ((slash == EMBED_NULL) || (back > slash))) ? back : slash;
    const embed_word folder = (separator != EMBED_NULL) ? ((embed_word)(separator - words[1]) + 1u) : 0u;
    {
        VerbaLinea buffer_line = mmgr_line_over(past_path, EMBED_SIZEOF(past_path));
        mmgr_line_put_max(&buffer_line, words[1], (embed_word)((int)folder));
        mmgr_line_put(&buffer_line, "overseer_registers.ksc");
        (void)mmgr_line_finish(&buffer_line);
    }
    PlatformFile *const past = platform_file_open(past_path, "w");
    check_that(past != EMBED_NULL, "check: the .ksc naming the registers past is written beside the carrier");
    if (past != EMBED_NULL)
    {
        platform_file_text_put("ksc part\nrun answers 00000001 register past 41\n", past);
        platform_file_close(past);
    }
    check_that(run_channel_registers_past(past_path) == 1, "check: the channel reads the registers past off it");

    // check: take a question that the cross refuses only for a register past its count. The teacher puts it again with
    // the count that clears it and reads it again. A question that the cross refuses for what no count clears stays
    // refused. Each refusal and each count is a line of the teacher's trace
    const char *const counted[] = {words[1], "refuse",  "--gated", "gated.txt", "--pop",     words[1],
                                   "pop",    "--cross", words[1],  "registers", "gated.txt", EMBED_NULL};
    check_that(run_channel_open(counted, 10000000ULL) == 1,
               "check: the channel opens on a cross that refuses registers");
    s_code[1] = 0xc0u;
    s_question.registers = 16u;
    check_identity(&s_question, identity);
    run_channel_put(&s_question);
    check_that(s_question.registers == 41u,
               "check: a question refused only for registers is put again with the count that clears it");
    check_that(check_latest_contains(run, "questions.txt", "question.bin 41 cases.txt") &&
                   (s_question.outcome == RUN_ILLEGAL),
               "check: read again, it passes and is carried with that count");
    {
        VerbaLinea buffer_line = mmgr_line_over(line, EMBED_SIZEOF(line));
        mmgr_line_put(&buffer_line, "teacher: ");
        mmgr_line_put(&buffer_line, identity);
        mmgr_line_put(&buffer_line, " checked: gated, the stand-in reads R40, past the 16 registers");
        (void)mmgr_line_finish(&buffer_line);
    }
    check_that(check_joined_contains(run, "trace", line), "check: its refusal is a line of the teacher's trace");
    {
        VerbaLinea buffer_line = mmgr_line_over(line, EMBED_SIZEOF(line));
        mmgr_line_put(&buffer_line, "teacher: ");
        mmgr_line_put(&buffer_line, identity);
        mmgr_line_put(&buffer_line, " checked: put again with 41 registers in place of 16");
        (void)mmgr_line_finish(&buffer_line);
    }
    check_that(check_joined_contains(run, "trace", line), "check: and so is the count it was given");
    run_channel_close();
    const char *const illegal[] = {words[1], "refuse",  "--gated", "gated.txt", "--pop",     words[1],
                                   "pop",    "--cross", words[1],  "illegal",   "gated.txt", EMBED_NULL};
    check_that(run_channel_open(illegal, 10000000ULL) == 1,
               "check: the channel opens on a cross that refuses encodings");
    s_code[1] = 0xc1u;
    s_question.registers = 16u;
    check_identity(&s_question, identity);
    run_channel_put(&s_question);
    {
        VerbaLinea buffer_line = mmgr_line_over(line, EMBED_SIZEOF(line));
        mmgr_line_put(&buffer_line, "teacher: ");
        mmgr_line_put(&buffer_line, identity);
        mmgr_line_put(&buffer_line, " checked: still refused: no count of registers clears it");
        (void)mmgr_line_finish(&buffer_line);
    }
    check_that((s_question.registers == 16u) && check_joined_contains(run, "trace", line),
               "check: a question refused for what no count clears retains its count, and is traced still refused");
    run_channel_close();
    s_question.registers = 16u;

    // admission: R holds the question censored under a rule of the gate's own. The part never saw it, and thus the
    // record admits it. The gate blocks its key unknown, the cross reads it clear, and the conference admits it
    const char *const keyed[] = {words[1], "refuse",  "--gated", "gated.txt", "--pop",     words[1],
                                 "keyed",  "--cross", words[1],  "clear",     "gated.txt", EMBED_NULL};
    check_that(run_channel_open(keyed, 10000000ULL) == 1,
               "admission: the channel opens on a pop that blocks by the key rule and a cross that reads clear");
    s_code[1] = 0xc2u;
    check_identity(&s_question, identity);
    char record_path[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(record_path, EMBED_SIZEOF(record_path));
        mmgr_line_put_max(&buffer_line, words[1], (embed_word)((int)folder));
        mmgr_line_put(&buffer_line, "overseer_record.kqr");
        (void)mmgr_line_finish(&buffer_line);
    }
    char record_text[512];
    VerbaLinea record_line = mmgr_line_over(record_text, EMBED_SIZEOF(record_text));
    mmgr_line_put(&record_line, "kqr part\ncycle 1 queue\nquery ");
    mmgr_line_put(&record_line, identity);
    mmgr_line_put(&record_line, " censored skipped 2 an instruction no form holds at byte 0\n");
    check_that(mmgr_line_ok(&record_line) && (qry_member_filed(record_path, record_text, record_line.at) != 0ULL) &&
                   (run_channel_record(record_path, "part", "check") == 1),
               "admission: R holds the question censored under the gate's rule 2");
    run_channel_put(&s_question);
    {
        VerbaLinea buffer_line = mmgr_line_over(line, EMBED_SIZEOF(line));
        mmgr_line_put(&buffer_line, "teacher: ");
        mmgr_line_put(&buffer_line, identity);
        mmgr_line_put(&buffer_line, " checked: admitted by its conference");
        (void)mmgr_line_finish(&buffer_line);
    }
    check_that(check_joined_contains(run, "trace", line) &&
                   check_conference_contains(run, identity, "record: contains it censored"),
               "admission: a refusal of the gate's own in R does not block, and the conference admits the question");
    run_channel_close();
    overseer_lessons_cleared();

    // recross: R holds the question censored where the vendor's reader called it illegal. R does not answer it. The
    // cross reads it again and reads it clear, and the conference admits it
    check_that(run_channel_open(keyed, 10000000ULL) == 1,
               "recross: the channel opens on a pop that blocks by the key rule and a cross that reads clear");
    s_code[1] = 0xc3u;
    check_identity(&s_question, identity);
    record_line = mmgr_line_over(record_text, EMBED_SIZEOF(record_text));
    mmgr_line_put(&record_line, "kqr part\ncycle 1 queue\nquery ");
    mmgr_line_put(&record_line, identity);
    mmgr_line_put(&record_line, " censored skipped 12 an encoding the vendor blocked from the part at byte 0\n");
    check_that(mmgr_line_ok(&record_line) && (qry_member_filed(record_path, record_text, record_line.at) != 0ULL) &&
                   (run_channel_record(record_path, "part", "check") == 1),
               "recross: R holds the question censored under the vendor's rule 12");
    run_channel_put(&s_question);
    {
        VerbaLinea buffer_line = mmgr_line_over(line, EMBED_SIZEOF(line));
        mmgr_line_put(&buffer_line, "teacher: ");
        mmgr_line_put(&buffer_line, identity);
        mmgr_line_put(&buffer_line, " checked: admitted by its conference");
        (void)mmgr_line_finish(&buffer_line);
    }
    check_that(
        check_joined_contains(run, "trace", line) &&
            check_conference_contains(run, identity, "record: contains it censored"),
        "recross: a vendor's block in R does not answer, the cross reads it again, and the conference admits it");
    run_channel_close();
    overseer_lessons_cleared();

    // reach: the gate blocks a question of the reach under rule 6, because the part did not answer how far a
    // container's code reaches. The learner, the cross and the record admit it, and the conference admits the reach.
    // The lesson admits that reach alone. It blocks nothing and admits no encoding, and the run reads it back
    static const char *const s_reach_accounts[] = {
        "learner", "asks how far a container's code reaches: names R5, declaring 6; admit",
        "cross",   "reads 2 instruction(s) of it clear, each legal, no register past the count it declares; admit",
        "gate",    "contains it,skipped 11 a register the kernel did not allot at byte 0; gray",
        "record",  "contains no answer of it; admit",
        EMBED_NULL};
    check_accounts(run, "check-reach", s_reach_accounts);
    OverseerRuling reach_ruling;
    check_that(overseer_reach_admission(run, "check-reach", "0000000000000005 0000000000000006", &reach_ruling) &&
                   reach_ruling.taught && (reach_ruling.cause == OVERSEER_CAUSE_REACH) &&
                   (reach_ruling.guidance == OVERSEER_PUT),
               "reach: the conference admits the reach, and teaches it");
    check_that(!overseer_admits(0x0000000000000005ULL, 0x0000000000000006ULL) &&
                   !overseer_blocks("0000000000000005 0000000000000006", "1", why, EMBED_SIZEOF(why)),
               "reach: its lesson admits no encoding and blocks nothing");
    check_that(overseer_lessons_passed(run) == 1, "reach: its lesson is passed to the run");
    check_that(check_latest_contains(run, OVERSEER_LESSONS, "lesson reach * 0000000000000005 0000000000000006"),
               "reach: the lesson names the highest register and the count declared");
    overseer_lessons_cleared();
    check_that(overseer_lessons_read(run) == 1u, "reach: the run reads it back");
    overseer_lessons_cleared();
    static const char *const s_reach_blocked[] = {
        "learner", "asks how far a container's code reaches: names R5, declaring 6; admit", "record",
        "contains the part's answer to it; block", EMBED_NULL};
    check_accounts(run, "check-reach-blocked", s_reach_blocked);
    check_that(
        !overseer_reach_admission(run, "check-reach-blocked", "0000000000000005 0000000000000006", &reach_ruling) &&
            !reach_ruling.taught,
        "reach: a block from the record keeps the reach blocked");

    // reach, through the channel: the pop blocks the question under rule 6, and the cross reads it clear. The teacher
    // calls the conference with the learner's account, and the conference admits it
    const char *const reached[] = {words[1],  "refuse",  "--gated", "gated.txt", "--pop",     words[1],
                                   "reached", "--cross", words[1],  "clear",     "gated.txt", EMBED_NULL};
    check_that(run_channel_open(reached, 10000000ULL) == 1,
               "reach: the channel opens on a pop that blocks under rule 6 and a cross that reads clear");
    s_code[1] = 0xc4u;
    s_question.registers = 6u;
    s_question.reach = 6u;
    check_identity(&s_question, identity);
    run_channel_put(&s_question);
    {
        VerbaLinea buffer_line = mmgr_line_over(line, EMBED_SIZEOF(line));
        mmgr_line_put(&buffer_line, "teacher: ");
        mmgr_line_put(&buffer_line, identity);
        mmgr_line_put(&buffer_line, " checked: admitted by its conference: 1 reach");
        (void)mmgr_line_finish(&buffer_line);
    }
    check_that(check_joined_contains(run, "trace", line) &&
                   check_conference_contains(run, identity, "learner: asks how far a container's code reaches"),
               "reach: the conference hears the learner, and admits the question");
    run_channel_close();
    s_code[1] = 0xc5u;
    s_question.registers = 6u;
    s_question.reach = 0u;
    check_identity(&s_question, identity);
    check_that(run_channel_open(reached, 10000000ULL) == 1, "reach: the channel opens again");
    run_channel_put(&s_question);
    check_that(!check_conference_contains(run, identity, "learner:"),
               "reach: a question that does not ask the reach calls no conference of the reach");
    run_channel_close();
    s_question.registers = 16u;
    overseer_lessons_cleared();

    // airlock, with the real tools where the words give them. The carrier's dry pop and the vendor's cross read the
    // round through the run's streams. A clean code passes with nothing gated. The gate takes an illegal instruction by
    // its encoding
    if (count == 7)
    {
        const char *const real[] = {words[1],  "refuse", "--gated",    "gated.txt",
                                    "--pop",   words[2], "--dry",      "--diff-output-against-vendor",
                                    words[3],  words[4], "--cross",    words[5],
                                    words[6],  "SM86",   "airlock.md", "gated.txt",
                                    EMBED_NULL};
        check_that(run_channel_open(real, 60000000ULL) == 1, "airlock: the channel opens on the real pop and cross");
        // EXIT, then a NOP: what the vendor reads clean
        static const unsigned char s_clean[32] = {0x4du, 0x79u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u,
                                                  0x00u, 0x00u, 0x80u, 0x03u, 0x00u, 0xeau, 0x0fu, 0x00u,
                                                  0x18u, 0x79u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u,
                                                  0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0xc0u, 0x0fu, 0x00u};
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_code, .src = s_clean, .bytes = EMBED_SIZEOF(s_clean));
        run_channel_put(&s_question);
        check_that(s_question.outcome == RUN_ILLEGAL, "airlock: a clean code passes the real airlock to the carrier");
        check_that(check_latest_contains(run, "airlock_cross.txt", "questions read: 1") &&
                       check_latest_empty(run, "gated.txt"),
                   "airlock: the vendor read it and gates nothing");
        const unsigned char *handed = EMBED_NULL;
        unsigned long long handed_size = 0ULL;
        check_that(qry_member_blob("airlock_answers.code", &handed, &handed_size, EMBED_NULL) &&
                       (handed_size == EMBED_SIZEOF(s_clean)) &&
                       (EMBED_CALL(memor.cmp, MemoriaCfg, .src = handed,
                                   .other = "\x7f"
                                            "ELF",
                                   .bytes = 4u) != 0),
                   "airlock: the pop hands the cross the code alone, and no container");
        check_that(!qry_member_blob("dry.txt", &handed, &handed_size, EMBED_NULL),
                   "airlock: the pop writes no dry record of the question");
        unsigned long long rule[4];
        unsigned long long gated_counts[4];
        unsigned long long carried[4];
        unsigned long long reason[4];
        check_that(
            (check_verdicts(run, rule, gated_counts, carried, reason, 4u) == 1u) &&
                (gated_counts[0] == ((rule[0] != 0ULL) ? 1ULL : 0ULL)) && (carried[0] == 0ULL) &&
                check_text_stored(run, reason[0]),
            "verdicts: the pop's gate reads the query once, a row keyed to it, gated where a rule broke, the part "
            "taken out, its reason a text of the table of texts");
        // MOV R40, c[0x0][0x28], then EXIT: a register the vendor reads past the 16 the question's kernel allots
        static const unsigned char s_past[32] = {0x02u, 0x7au, 0x28u, 0x00u, 0x00u, 0x0au, 0x00u, 0x00u,
                                                 0x00u, 0x0fu, 0x00u, 0x00u, 0x00u, 0xe4u, 0x0fu, 0x00u,
                                                 0x4du, 0x79u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u,
                                                 0x00u, 0x00u, 0x80u, 0x03u, 0x00u, 0xeau, 0x0fu, 0x00u};
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_code, .src = s_past, .bytes = EMBED_SIZEOF(s_past));
        s_question.registers = 16u;
        check_identity(&s_question, identity);
        run_channel_put(&s_question);
        {
            VerbaLinea buffer_line = mmgr_line_over(line, EMBED_SIZEOF(line));
            mmgr_line_put(&buffer_line, "teacher: ");
            mmgr_line_put(&buffer_line, identity);
            mmgr_line_put(&buffer_line, " checked: gated, the vendor reads R40 at byte ");
            (void)mmgr_line_finish(&buffer_line);
        }
        check_that((s_question.registers == 41u) && check_joined_contains(run, "trace", line),
                   "check: a register the vendor reads past the count is put again with the count that clears it");
        check_that((s_question.outcome == RUN_ILLEGAL) && check_latest_empty(run, "gated.txt"),
                   "check: read again with that count, the vendor gates nothing and it is carried");
        check_that(check_verdicts(run, rule, gated_counts, carried, reason, 4u) == 2u,
                   "verdicts: the query read again with the count that clears it is a second row of one query");
        s_question.registers = 16u;
        // all ones after the EXIT: an instruction the vendor calls illegal
        EMBED_CALL(memor.set, MemoriaCfg, .dst = s_code + 16, .bytes = 16u, .val = 0xff);
        run_channel_put(&s_question);
        check_that(check_latest_contains(run, "gated.txt", "ffffffffffffffff ffffffffffffffff"),
                   "airlock: the instruction the vendor calls illegal is gated by its encoding");
        run_channel_close();
    }

    check_round(run);

    // teacher, last: a carrier that outlasts its time calls a conference too. Its end opens the panic line, and the
    // teacher puts no question in the run after it
    const char *const hanging[] = {words[1], "hang",    "--gated", "gated.txt", "--pop",     words[1],
                                   "pop",    "--cross", words[1],  "cross",     "gated.txt", EMBED_NULL};
    check_that(run_channel_open(hanging, 1000000ULL) == 1, "teacher: the channel opens on the hanging carrier");
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_code, .bytes = EMBED_SIZEOF(s_code), .val = 0);
    s_code[0] = 0xffu;
    run_channel_put(&s_question);
    check_that(s_question.outcome == RUN_NOTHING, "teacher: the carrier ended out of its time answers nothing");
    check_identity(&s_question, identity);
    check_that(check_conference_contains(run, identity, "teacher: the question of 32 bytes of code"),
               "teacher: the ended carrier's question calls a conference");
    run_channel_close();

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  overseer: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
