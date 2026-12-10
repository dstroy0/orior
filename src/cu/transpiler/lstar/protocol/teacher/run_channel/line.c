// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// line.c: the line. It holds a gate block on an unknown operation key read, and the conference that a fault or refusal
// calls. Also the line that a panic opens, ruled on and closed, the halt, and what the teacher reported.
#include "../../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "run_channel_internal.h"

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
static inline int line_text_order(const char *left, const char *right, size_t cap)
{
    const size_t left_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = left, .cap = cap);
    const size_t right_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = right, .cap = cap);
    const size_t shorter = (left_length < right_length) ? left_length : right_length;
    const size_t reach = (shorter < cap) ? (shorter + 1u) : cap;
    const size_t differs =
        EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = left, .cap = reach, .other = right, .ci = EMBED_FALSE);
    if (differs >= reach)
    {
        return 0;
    }
    // a byte of a text read as unsigned, and its order as a signed count
    return (int)(unsigned char)left[differs] - (int)(unsigned char)right[differs];
}

int run_channel_key_gated(const char *refused)
{
    return line_text_order(refused, RUN_GATE_KEY_RULE, (size_t)(sizeof(RUN_GATE_KEY_RULE) - 1u)) == 0;
}

int run_channel_vendor_gated(const char *refused)
{
    return line_text_order(refused, RUN_GATE_VENDOR_RULE, (size_t)(sizeof(RUN_GATE_VENDOR_RULE) - 1u)) == 0;
}

RunChannel s_channel;
unsigned int s_registers_past = RUN_REGISTERS_UNANSWERED;
char s_answer_line[RUN_ANSWER_MAX_LEN];
char s_carrier_output[RUN_CARRIER_OUTPUT];
char s_channel_list[RUN_LIST_ROOM];
unsigned char s_faulted[RUN_QUESTIONS_MAX];
char s_carrier_text[RUN_CARRIER_ENDING + RUN_CARRIER_OUTPUT];
char s_cases_text[RUN_CASES_TEXT];

// `message`, passed to the trace of the run. Where there is no run, the call reports it to none
void run_channel_trace_line(const char *message)
{
    qry_member_append("trace", message,
                      EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = message, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                      QRY_ORDINARY);
}

// `message` written as the refusal of `question`, cut at the room the refusal has
void run_channel_refused(RunQuestion *question, const char *message)
{
    VerbaLinea refused = {question->refused, sizeof(question->refused), 0ULL};
    mmgr_line_put_max(&refused, message, sizeof(question->refused) - 1u);
    mmgr_line_finish(&refused);
}

// `the carrier <its first word> was not started`, the word cut at 96 bytes, written as the refusal of `question`
void run_channel_started_refused(RunQuestion *question)
{
    VerbaLinea refused = {question->refused, sizeof(question->refused), 0ULL};
    mmgr_line_put(&refused, "the carrier ");
    mmgr_line_put_max(&refused, s_channel.word[0], 96ULL);
    mmgr_line_put(&refused, " was not started");
    mmgr_line_finish(&refused);
}

// how the carrier ended and its code, `the carrier <ending>, code <hex>`, written as the refusal of `question`
void run_channel_ending_refused(RunQuestion *question, const InterfaceAnswer *answer)
{
    VerbaLinea refused = {question->refused, sizeof(question->refused), 0ULL};
    mmgr_line_put(&refused, "the carrier ");
    mmgr_line_put(&refused, interface_ending_name(answer->ending));
    mmgr_line_put(&refused, ", code ");
    mmgr_line_hex(&refused, answer->code, 0u);
    mmgr_line_finish(&refused);
}

// `count` in decimal written into `text`, which has room for `room`
void run_channel_counted(char *text, size_t room, unsigned long long count)
{
    VerbaLinea counted = {text, room, 0ULL};
    mmgr_line_decimal(&counted, count, 0u);
    mmgr_line_finish(&counted);
}

// the panic the teacher passed its account of: it reports once for each
static unsigned long long s_panic_answered = 0ULL;

// the sequence of the panic whose decision (OverseerRuling) stopped the run, or 0 while no panic has a decision
static unsigned long long s_stopped_on = 0ULL;

int run_channel_panic_ruled(void)
{
    return s_stopped_on != 0ULL;
}

// The conference that a question that the part refused calls (QRY_CONFERENCE_CALL, overseer.h). It has the account of
// the teacher: the question as the program put it, and how it came back. It tells whether a panic is on the line. Then
// it has every account that the carrier reported after the refusal in its answer, `output` of `output_size` bytes, as
// the carrier reported it
void run_channel_conference_called(const RunQuestion *question, const char *how, const unsigned char *output,
                                   unsigned long long output_size)
{
    KqrIdentity numbered;
    char identity[96];
    char name[160];
    run_channel_identity(question, &numbered);
    kqr_identity_text(&numbered, identity, sizeof(identity));
    VerbaLinea name_line = {name, sizeof(name), 0ULL};
    mmgr_line_put(&name_line, QRY_CONFERENCE_CALL);
    mmgr_line_ch(&name_line, '_');
    mmgr_line_put(&name_line, identity);
    mmgr_line_finish(&name_line);
    // a blob's name takes no space: each space of the identity an underscore
    for (char *space =
             EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ' ');
         space != NULL;
         space = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = space, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ' '))
    {
        *space = '_';
    }
    const unsigned long long panic = qry_member_panicked();
    // the account and what the carrier reported after it, a record at max half a ring, what the carrier reported cut
    // to it
    static char s_conference[QRY_WRITER_RING_BYTES / 2ULL];
    VerbaLinea whole = {s_conference, sizeof(s_conference), 0ULL};
    mmgr_line_put(&whole, "teacher: the question of ");
    mmgr_line_decimal(&whole, question->code_size, 0u);
    mmgr_line_put(&whole, " bytes of code, ");
    mmgr_line_decimal(&whole, question->registers, 0u);
    mmgr_line_put(&whole, " registers, ");
    mmgr_line_decimal(&whole, question->threads, 0u);
    mmgr_line_put(&whole, " threads in ");
    mmgr_line_decimal(&whole, question->blocks, 0u);
    mmgr_line_put(&whole, " blocks, ");
    mmgr_line_decimal(&whole, question->launches, 0u);
    mmgr_line_put(&whole, " launches, over ");
    mmgr_line_decimal(&whole, question->cases, 0u);
    mmgr_line_put(&whole, " cases, ");
    mmgr_line_put_max(&whole, how, 256ULL);
    mmgr_line_put(&whole, "; ");
    mmgr_line_put(&whole, (panic != 0ULL) ? "a panic is on the line" : "the line is quiet");
    mmgr_line_ch(&whole, '\n');
    if (output_size != 0ULL)
    {
        const unsigned long long room = mmgr_line_ok(&whole) ? (whole.capacity - whole.at - 1ULL) : 0ULL;
        mmgr_line_put_n(&whole, (const char *)output, (output_size < room) ? output_size : room);
    }
    qry_member_append(name, whole.out, whole.at, QRY_ORDINARY);
}

// The sequence of the panic on the line, or 0 while it is quiet. After a panic opens it, the run halts. The teacher
// puts no question until the decision of a conference closes it (qry_member.h, run_channel_line_ruled)
unsigned long long run_channel_on_line(void)
{
    return qry_member_panicked();
}

// The conference that a refusal calls, convened at once where the refusal put a panic on the line (overseer_convened).
// The line closes where every cause that the parties read is the own cause of the question. That is its instruction,
// an address that it reached, or a register that it named, whichever clause each names. R then blocks the question
// from the part for good. A launch that did not return, as any party reads it, or no cause read at all, leaves the
// line open.
//
// A clean refusal stops nothing, and the round goes on past it. In a clean refusal, the carrier ended clean. The cause
// that the conference decided is the own instruction of the question, an encoding that the part refused as P9 reads it.
// The call then sets the mark that the process lost its context (run_channel_carried_many). Every other
// decision stops the run, and the program carries no question after its panic (run_channel_panic_ruled). The call
// traces the decision
void run_channel_line_ruled(const RunQuestion *question)
{
    const unsigned long long panic = run_channel_on_line();
    if (panic == 0ULL)
    {
        return;
    }
    KqrIdentity numbered;
    char identity[96];
    run_channel_identity(question, &numbered);
    kqr_identity_text(&numbered, identity, sizeof(identity));
    OverseerRuling ruling;
    char message[OVERSEER_RULING_MAX_LEN + 128u];
    VerbaLinea message_line = {message, sizeof(message), 0ULL};
    const int convened = overseer_convened(s_channel.buffer, identity, 0, &ruling);
    const int clean_refusal = convened && ruling.own && (ruling.cause == (unsigned int)OVERSEER_CAUSE_INSTRUCTION) &&
                              (s_channel.carrier_clean != 0);
    if (!clean_refusal)
    {
        s_stopped_on = panic;
    }
    if (!convened)
    {
        mmgr_line_put(&message_line, "the line stays open, and the run stops: the conference received no account");
    }
    else if (clean_refusal)
    {
        qry_member_line_closed(panic);
        s_channel.context_lost = 1;
        mmgr_line_put(&message_line, "the line closed on the ruling, a clean refusal, and the round goes on: ");
        mmgr_line_put(&message_line, ruling.text);
    }
    else if (ruling.own)
    {
        qry_member_line_closed(panic);
        mmgr_line_put(&message_line, "the line closed on the ruling, and the run stops: ");
        mmgr_line_put(&message_line, ruling.text);
    }
    else
    {
        mmgr_line_put(&message_line, "the line stays open on the ruling, and the run stops: ");
        mmgr_line_put(&message_line, ruling.text);
    }
    mmgr_line_finish(&message_line);
    run_channel_check_traced(question, message);
}

// the questions of `questions` from `first` to `count`, answered as blocked by the line. The program puts no question
// after a panic, while the line is open and after the decision on its panic
void run_channel_halted(RunQuestion *const *questions, unsigned int first, unsigned int count)
{
    const unsigned long long on_line = run_channel_on_line();
    for (unsigned int at = first; at < count; at += 1u)
    {
        questions[at]->outcome = RUN_NO_CHANNEL;
        VerbaLinea refused = {questions[at]->refused, sizeof(questions[at]->refused), 0ULL};
        if (s_stopped_on != 0ULL)
        {
            mmgr_line_put(&refused, "the run stopped: the panic at sequence ");
            mmgr_line_decimal(&refused, s_stopped_on, 0u);
            mmgr_line_put(&refused, " was ruled on, and no question is carried after it");
        }
        else
        {
            mmgr_line_put(&refused, "the run is halted: a panic is on the line at sequence ");
            mmgr_line_decimal(&refused, on_line, 0u);
        }
        mmgr_line_finish(&refused);
    }
}

// The account of the teacher on the line, passed as a panic of the call once for each panic. It has the round that it
// passed the carrier, with its count of questions and its sequence. It has how the carrier ended, how many it answered
// before it, and the line of the question that it carried. It also says that the program puts no question after this
void run_channel_panic_written(unsigned int questions, unsigned long long round, const InterfaceAnswer *answer,
                               unsigned int answered, const char *carrying)
{
    const unsigned long long panic = run_channel_on_line();
    if ((panic == 0ULL) || (panic == s_panic_answered))
    {
        return;
    }
    s_panic_answered = panic;
    char message[RUN_CARRIER_ENDING + RUN_LINE_MAX_LEN + 256u];
    VerbaLinea line = {message, sizeof(message), 0ULL};
    mmgr_line_put(&line, "teacher: the round questions.txt of ");
    mmgr_line_decimal(&line, questions, 0u);
    mmgr_line_put(&line, " questions, passed at sequence ");
    mmgr_line_decimal(&line, round, 0u);
    mmgr_line_put(&line, "; the carrier ");
    mmgr_line_put(&line, interface_ending_name(answer->ending));
    mmgr_line_put(&line, ", code ");
    mmgr_line_hex(&line, answer->code, 0u);
    mmgr_line_put(&line, "; ");
    mmgr_line_decimal(&line, answered, 0u);
    mmgr_line_put(&line, " answered before it ended; the question it was carrying: ");
    mmgr_line_put_max(&line, carrying, RUN_LINE_MAX_LEN);
    if ((carrying[0] == '\0') ||
        (carrying[EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = carrying, .cap = PLATFORM_TEXT_TO_TERMINATOR) - 1u] !=
         '\n'))
    {
        mmgr_line_ch(&line, '\n');
    }
    mmgr_line_put(&line, "no question is put until a conference rules\n");
    if (mmgr_line_ok(&line))
    {
        qry_member_append(QRY_PANIC_CALL, message, line.at, QRY_PANIC);
    }
}
