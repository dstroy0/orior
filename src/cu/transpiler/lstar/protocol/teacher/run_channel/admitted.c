// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// admitted.c: the admission: a gated question's conference of cross, gate and record, the round checked, the carrier's
// output passed, one question traced and queried
#include "../../../../../../../includes/parsers/line_read.h"
#include "../../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "run_channel_internal.h"

// One question of the round as its admission reads it. That is the stem of its answers, the gate's verdict, and 1 in
// `gated` where the gate blocked it for its key unknown. It is 1 in `reached` where the gate blocked a question of the
// reach under rule 6. Then the count of its instructions that the cross read clear, and its identity, which is empty
// where no party calls its conference
typedef struct
{
    char stem[RUN_NAME_MAX_LEN + sizeof(RUN_AIRLOCK_ANSWERS)];
    char verdict[160];
    char identity[96];
    KqrIdentity numbered;
    unsigned int clear;
    int gated;
    int reached;
} RunAdmission;

// The question `at` of `questions` read into `admission`, against the read list `read` of `size` bytes. The call reads
// the pop's answer and the clear readings of the cross. It writes the identity where the gate calls its conference
static void run_channel_admission_read(RunQuestion *const *questions, unsigned int at, int alone,
                                       const unsigned char *read, unsigned long long size, RunAdmission *admission)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = admission, .bytes = sizeof(*admission), .val = 0);
    char code_name[RUN_NAME_MAX_LEN];
    char cases_name[RUN_NAME_MAX_LEN];
    char answers_name[RUN_NAME_MAX_LEN];
    run_channel_named(at, alone, code_name, cases_name, answers_name);
    VerbaLinea stem_line = {admission->stem, sizeof(admission->stem), 0ULL};
    mmgr_line_put(&stem_line, RUN_AIRLOCK_ANSWERS);
    mmgr_line_put_max(&stem_line, answers_name,
                      EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = answers_name,
                                 .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "."));
    mmgr_line_finish(&stem_line);
    // the pop's answer, the gate's verdict with the part taken out: its first line
    const QryRecord *const popped = s_round_records[at];
    if (popped == NULL)
    {
        return;
    }
    const unsigned char *const answer = QRY_RECORD_BLOB(popped);
    const unsigned long long answer_size = popped->blob_length;
    char *const verdict = admission->verdict;
    VerbaLinea verdict_line = {verdict, sizeof(admission->verdict), 0ULL};
    mmgr_line_put_max(&verdict_line, (const char *)answer, (answer_size < 159ULL) ? answer_size : 159ULL);
    mmgr_line_finish(&verdict_line);
    verdict[EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = verdict, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "\r\n")] = '\0';
    admission->gated = run_channel_key_gated(verdict);
    admission->reached = (questions[at]->reach != 0u) &&
                         EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = verdict, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = RUN_GATE_REGISTER_RULE, .ci = EMBED_FALSE);
    if (!admission->gated && !admission->reached)
    {
        return;
    }
    // the clear readings of the question by the cross, the lines of the read list that start with its stem. They are
    // of its probe place, or of every instruction of a question read whole, each `<operation> <low> <high>`
    const size_t stem_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = admission->stem, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    for (unsigned long long walk = s_spans_from[at]; walk < s_spans_to[at];)
    {
        const char *const line = (const char *)(read + walk);
        const char *const end =
            (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = line, .bytes = (size_t)(size - walk), .val = '\n');
        const size_t length = (end != NULL) ? (size_t)(end - line) : (size_t)(size - walk);
        walk += (unsigned long long)length + 1ULL;
        admission->clear +=
            ((length > stem_length) &&
             (EMBED_CALL(memor.cmp, MemoriaCfg, .src = line, .other = admission->stem, .bytes = stem_length) == 0) &&
             (line[stem_length] == ' '))
                ? 1u
                : 0u;
    }
    if (admission->clear != 0u)
    {
        run_channel_identity(questions[at], &admission->numbered);
        kqr_identity_text(&admission->numbered, admission->identity, sizeof(admission->identity));
    }
}

// The conference of the question `at` convened for each encoding that the cross read clear, the lines of the read list
// `read` of `size` bytes that start with `stem`. The call counts each lesson taught that the run did not block in
// `taught`. The verdict of the last conference goes in `ruling`. The return is the count of encodings admitted
static unsigned int run_channel_encodings_ruled(const unsigned char *read, unsigned long long size, unsigned int at,
                                                const char *stem, const char *identity, OverseerRuling *ruling,
                                                unsigned int *taught)
{
    const size_t stem_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = stem, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    unsigned int ruled = 0u;
    for (unsigned long long walk = s_spans_from[at]; walk < s_spans_to[at];)
    {
        const char *const line = (const char *)(read + walk);
        const char *const end =
            (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = line, .bytes = (size_t)(size - walk), .val = '\n');
        const size_t length = (end != NULL) ? (size_t)(end - line) : (size_t)(size - walk);
        walk += (unsigned long long)length + 1ULL;
        if ((length <= stem_length) ||
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = line, .other = stem, .bytes = stem_length) != 0) ||
            (line[stem_length] != ' '))
        {
            continue;
        }
        char operation[64];
        unsigned long long low = 0ULL;
        unsigned long long high = 0ULL;
        char text[400];
        VerbaLinea text_line = {text, sizeof(text), 0ULL};
        mmgr_line_put_max(&text_line, line + stem_length + 1u, length - stem_length - 1u);
        mmgr_line_finish(&text_line);
        const char *cursor = text;
        if (!line_word(&cursor, operation, sizeof(operation)) || !line_number(&cursor, 1, &low) ||
            !line_number(&cursor, 1, &high))
        {
            continue;
        }
        char encoding[48];
        VerbaLinea encoding_line = {encoding, sizeof(encoding), 0ULL};
        mmgr_line_hex(&encoding_line, low, 16u);
        mmgr_line_ch(&encoding_line, ' ');
        mmgr_line_hex(&encoding_line, high, 16u);
        mmgr_line_finish(&encoding_line);
        ruled += overseer_admission(s_channel.buffer, identity, encoding, ruling) ? 1u : 0u;
        *taught += ruling->taught ? 1u : 0u;
    }
    return ruled;
}

// The conference of the question `question` of the reach, blocked under rule 6, convened once. The learner passes its
// account first: the highest register that the question names, and the count that it declares. The call counts a
// lesson taught that the run did not block in `taught`, and the verdict goes in `ruling`. The return is 1 where the
// conference admitted it
static unsigned int run_channel_reach_ruled(const RunQuestion *question, const char *identity, OverseerRuling *ruling,
                                            unsigned int *taught)
{
    char account[160];
    VerbaLinea account_line = {account, sizeof(account), 0ULL};
    mmgr_line_put(&account_line, "asks how far a container's code reaches: names R");
    mmgr_line_decimal(&account_line, question->reach - 1u, 0u);
    mmgr_line_put(&account_line, ", declaring ");
    mmgr_line_decimal(&account_line, question->registers, 0u);
    mmgr_line_put(&account_line, "; admit");
    mmgr_line_finish(&account_line);
    overseer_account(s_channel.buffer, identity, "learner", account);
    char reach[48];
    VerbaLinea reach_line = {reach, sizeof(reach), 0ULL};
    mmgr_line_hex(&reach_line, question->reach - 1u, 16u);
    mmgr_line_ch(&reach_line, ' ');
    mmgr_line_hex(&reach_line, question->registers, 16u);
    mmgr_line_finish(&reach_line);
    const unsigned int ruled = overseer_reach_admission(s_channel.buffer, identity, reach, ruling) ? 1u : 0u;
    *taught += ruling->taught ? 1u : 0u;
    return ruled;
}

// The conferences that the gate calls for the round that the airlock read last. Each is for a question of `questions`,
// from `first` to `count`, where the pop gave a block under the key rule (RUN_GATE_KEY_RULE) as its answer. It is also
// for a question of the reach that the pop blocked under rule 6 (RUN_GATE_REGISTER_RULE). The call reads it against
// what the cross read clear (RUN_AIRLOCK_READ), by the stem of its answers. That is its probe place, or every
// instruction of a question read whole.
//
// Where the cross read any of it clear, the call passes the accounts: of the cross, of the gate and of the record. It
// convenes the conference for each encoding (overseer_admission). For a question of the reach, the learner passes its
// account too, and the conference convenes once (overseer_reach_admission).
//
// Each admission is a lesson that the carrier loads (--lessons), and the question goes in as the round goes to the
// carrier. Every other stays blocked. The call traces each. The return is the count of lessons taught that the run did
// not block.
//
// The conferences of the round come from one read of the run before the first account
static unsigned int run_channel_admitted(RunQuestion *const *questions, unsigned int first, unsigned int count,
                                         int alone)
{
    const unsigned char *read = NULL;
    unsigned long long size = 0ULL;
    unsigned long long sequence = 0ULL;
    if ((count <= first) || !qry_member_blob(RUN_AIRLOCK_READ, &read, &size, &sequence) ||
        (sequence < s_channel.airlock_began))
    {
        return 0u;
    }
    // the pop's answers of the round, each passed after the airlock began, from one walk of the run. Then the lines of
    // each question on the read list, from one walk of the list
    run_channel_round_read(first, count, alone, RUN_AIRLOCK_ANSWERS, s_channel.airlock_began);
    run_channel_spans(read, size, first, count, alone);
    // Each question of the round read once, in one cell at the count of the round. The call gives the cell back before
    // it returns, and it goes on the temporary tier
    RunAdmission *const admissions =
        (RunAdmission *)platform_cell_taken((unsigned long long)(count - first) * sizeof(RunAdmission),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (admissions == NULL)
    {
        return 0u;
    }
    for (unsigned int at = first; at < count; at += 1u)
    {
        run_channel_admission_read(questions, at, alone, read, size, &admissions[at - first]);
    }
    (void)overseer_conferences_gathered(admissions[0].identity, sizeof(RunAdmission), count - first);
    unsigned int admitted = 0u;
    for (unsigned int at = first; at < count; at += 1u)
    {
        const RunAdmission *const admission = &admissions[at - first];
        if (!admission->gated && !admission->reached)
        {
            continue;
        }
        if (admission->clear == 0u)
        {
            run_channel_check_traced(questions[at],
                                     admission->reached
                                         ? "still blocked: the gate blocks its registers where the part did not "
                                           "answer the reach, and the cross read nothing of it clear"
                                         : "still blocked: the gate blocks its key unknown, and the cross read "
                                           "nothing of it clear");
            continue;
        }
        const char *const verdict = admission->verdict;
        const char *const identity = admission->identity;
        const KqrIdentity numbered = admission->numbered;
        const unsigned int clear = admission->clear;
        // the accounts: the cross's reading, the gate's block, and what the record contains of the identity. The record
        // blocks an answer of the part. It admits a censored query, as the part never saw it, and the cross read it
        // clear now (run_channel_recorded)
        char account[512];
        VerbaLinea account_line = {account, sizeof(account), 0ULL};
        mmgr_line_put(&account_line, "reads ");
        mmgr_line_decimal(&account_line, clear, 0u);
        mmgr_line_put(&account_line, admission->reached
                                         ? " instruction(s) of it clear, each legal, no register past the count it "
                                           "declares; admit"
                                         : " instruction(s) of it clear, each legal, no control transfer, wait, memory "
                                           "access or register past the count; admit");
        mmgr_line_finish(&account_line);
        overseer_account(s_channel.buffer, identity, "cross", account);
        account_line.at = 0ULL;
        mmgr_line_put(&account_line, "contains it,");
        mmgr_line_put(&account_line, verdict);
        mmgr_line_put(&account_line, "; gray");
        mmgr_line_finish(&account_line);
        overseer_account(s_channel.buffer, identity, "gate", account);
        static KqrQuery s_recorded;
        account_line.at = 0ULL;
        if (!s_record.open || !kqr_find(&s_record, &numbered, &s_recorded))
        {
            mmgr_line_put(&account_line, "contains no answer of it; admit");
        }
        else if (s_recorded.answer == KQR_CENSORED)
        {
            // R gives a censored query as open, as run_channel_recorded reads it
            mmgr_line_put(&account_line, "contains it censored, the part never saw it: ");
            mmgr_line_put(&account_line, s_recorded.refusal);
            mmgr_line_put(&account_line, "; admit");
        }
        else if (s_recorded.answer == KQR_ANSWERS)
        {
            mmgr_line_put(&account_line, "contains the part's answer to it; block");
        }
        else
        {
            mmgr_line_put(&account_line, "contains it ");
            mmgr_line_put(&account_line, kqr_answer_name(s_recorded.answer));
            mmgr_line_put(&account_line, ": ");
            mmgr_line_put(&account_line, s_recorded.refusal);
            mmgr_line_put(&account_line, "; block");
        }
        mmgr_line_finish(&account_line);
        overseer_account(s_channel.buffer, identity, "record", account);
        // The conference convened once for a question of the reach. Else it convenes for each encoding read clear. The
        // overseer teaches a lesson for each admission that the run did not block
        unsigned int taught = 0u;
        OverseerRuling ruling;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &ruling, .bytes = sizeof(ruling), .val = 0);
        const unsigned int ruled =
            admission->reached
                ? run_channel_reach_ruled(questions[at], identity, &ruling, &taught)
                : run_channel_encodings_ruled(read, size, at, admission->stem, identity, &ruling, &taught);
        admitted += taught;
        char message[OVERSEER_RULING_MAX_LEN + 128u];
        VerbaLinea message_line = {message, sizeof(message), 0ULL};
        if (ruled != 0u)
        {
            mmgr_line_put(&message_line, "admitted by its conference: ");
            mmgr_line_decimal(&message_line, ruled, 0u);
            mmgr_line_put(&message_line, admission->reached ? " reach, " : " encoding(s), ");
            mmgr_line_decimal(&message_line, taught, 0u);
            mmgr_line_put(&message_line, " lesson(s) new; ");
            mmgr_line_put(&message_line, ruling.text);
        }
        else
        {
            mmgr_line_put(&message_line, "still blocked: ");
            mmgr_line_put(&message_line, (ruling.accounts != 0u) ? ruling.text : "no account of it was received");
        }
        mmgr_line_finish(&message_line);
        run_channel_check_traced(questions[at], message);
    }
    overseer_conferences_dropped();
    platform_cell_released(admissions, platform_place_g_program_owner);
    return admitted;
}

// The round on the list of the channel, the questions of `questions` from `first` to `count`. The call checks it
// before the part, and fixes it where a count of registers fixes it. First it goes through the airlock. Then each
// question that its cross refuses only for registers past the count that its kernel allots gets the count that clears
// it. The call lists the round again and reads it again, until no question gets a count. It traces every refusal and
// every count given (run_channel_raised).
//
// The reads again end, because a count only rises, and at max to what a kernel allots a thread. The return is 1 where
// the round can go to the carrier. It is 0 with the reason in `refused`, which has room for `room`
int run_channel_checked(RunQuestion *const *questions, unsigned int first, unsigned int count, int alone, char *refused,
                        size_t room)
{
    for (;;)
    {
        if (!run_channel_airlocked(count - first, refused, room))
        {
            return 0;
        }
        // The conferences that the gate calls, before the registers of the round rise. The conference admits each
        // question that the gate blocks for an unknown key or a reach, where the cross read it clear. Else it stays
        // blocked. The call reads a round that taught a lesson again, so that the pop puts what the carrier will
        const unsigned int taught =
            (s_channel.pop_words != 0u) ? run_channel_admitted(questions, first, count, alone) : 0u;
        if ((s_channel.pop_words == 0u) ||
            ((run_channel_raised(questions, first, count, alone) == 0u) && (taught == 0u)))
        {
            return 1;
        }
        if (!run_channel_relisted(questions, first, count, alone))
        {
            VerbaLinea refused_line = {refused, room, 0ULL};
            mmgr_line_put(&refused_line, "the round could not be listed again after the check, and it is not carried");
            mmgr_line_finish(&refused_line);
            return 0;
        }
    }
}

// How the carrier ended and what it wrote, passed as carrier.txt: a line that names its ending, then its output. It is
// a panic where the carrier did not end clean, because the carrier lost its mind. Its ending is the record of it
void run_channel_output_passed(const InterfaceAnswer *answer)
{
    const int clean = (answer->ending == INTERFACE_ENDING_EXITED) && (answer->code == 0ULL);
    const unsigned long long copied = (answer->output_bytes < (sizeof(s_carrier_output) - 1u))
                                          ? answer->output_bytes
                                          : (sizeof(s_carrier_output) - 1u);
    VerbaLinea ending_line = {s_carrier_text, RUN_CARRIER_ENDING, 0ULL};
    mmgr_line_put(&ending_line, "the carrier ");
    mmgr_line_put(&ending_line, interface_ending_name(answer->ending));
    mmgr_line_put(&ending_line, ", code ");
    mmgr_line_hex(&ending_line, answer->code, 0u);
    mmgr_line_put(&ending_line, ", ");
    mmgr_line_decimal(&ending_line, answer->output_bytes, 0u);
    mmgr_line_put(&ending_line, " bytes of output");
    mmgr_line_put(&ending_line, (copied < answer->output_bytes) ? ", the first of them retained" : "");
    mmgr_line_ch(&ending_line, '\n');
    // the line fits RUN_CARRIER_ENDING, and the output retained fits the rest
    const unsigned long long line = mmgr_line_finish(&ending_line);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_carrier_text + line, .src = s_carrier_output, .bytes = copied);
    qry_member_append("carrier.txt", s_carrier_text, line + copied, clean ? QRY_ORDINARY : QRY_PANIC);
}

// The trace of the teacher, the path `teacher` (qry_member.h): a line for each question of `questions`, `count` of
// them, passed to the trace of the run. Each line has its identity, `how` the program answered it, and what came of it.
// Where the program did not answer it, the line has the reason. Where a panic is on the line, the lines belong to a
// panic, and always reach the run
void run_channel_traced(RunQuestion *const *questions, unsigned int count, const char *how)
{
    static const char *const s_outcomes[] = {"answered", "nothing", "illegal", "no channel", "gated"};
    const unsigned int priority = (run_channel_on_line() != 0ULL) ? QRY_PANIC : QRY_ORDINARY;
    if ((s_channel.buffer == NULL) || (count == 0u))
    {
        return;
    }
    // a line is at max its identity, `how`, an outcome and a refusal. The call passes the trace when the room that
    // remains could not take one more
    const unsigned long long line_max = 96ULL + 64ULL + sizeof(questions[0]->refused) + 256ULL;
    static char s_trace_bytes[RUN_TRACE_ROOM];
    VerbaLinea text = {s_trace_bytes, sizeof(s_trace_bytes), 0ULL};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if ((text.capacity - text.at) <= line_max)
        {
            qry_member_append("trace", text.out, text.at, priority);
            text.at = 0ULL;
        }
        KqrIdentity numbered;
        char identity[96];
        run_channel_identity(questions[at], &numbered);
        kqr_identity_text(&numbered, identity, sizeof(identity));
        const unsigned int outcome = questions[at]->outcome;
        mmgr_line_put(&text, "teacher: ");
        mmgr_line_put(&text, identity);
        mmgr_line_ch(&text, ' ');
        mmgr_line_put_max(&text, how, 64ULL);
        mmgr_line_put(&text, ": ");
        mmgr_line_put(&text, (outcome < (sizeof(s_outcomes) / sizeof(s_outcomes[0]))) ? s_outcomes[outcome] : "?");
        if (questions[at]->refused[0] != '\0')
        {
            mmgr_line_put(&text, ", ");
            mmgr_line_put_max(&text, questions[at]->refused, sizeof(questions[at]->refused));
        }
        mmgr_line_ch(&text, '\n');
    }
    qry_member_append("trace", text.out, text.at, priority);
}

int run_channel_put(RunQuestion *question)
{
    question->refused[0] = '\0';
    RunQuestion *const one[1] = {question};
    // a run whose panic a conference decided carries nothing, and answers nothing from R
    if (run_channel_panic_ruled())
    {
        run_channel_halted(one, 0u, 1u);
        return 0;
    }
    if (run_channel_recorded(question))
    {
        run_channel_traced(one, 1u, "from R");
        return question->outcome == RUN_ANSWERED;
    }
    const int answered = run_channel_carried(question);
    if (!s_channel.dry && !s_channel.stopped)
    {
        run_channel_stored(question);
    }
    run_channel_traced(one, 1u, s_channel.dry ? "written dry" : "carried");
    return answered;
}
