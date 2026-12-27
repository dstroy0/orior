// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// run_channel_lines.c: the calls of run_channel_lines.h, with the steps that only they take
#include "run_channel_lines.h"
#include "../../../../../../../includes/file_defs/kqr/kqr_record.h"
#include "../../../../../../../includes/file_defs/ksc/ksc.h"
#include "../../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../includes/text/parsers/line_read.h"
#include "../../../../vendor_bin_layouts/nvidia/cubin_safe.h"
#include "../../../../vendor_bin_layouts/nvidia/sass_machine.h"
#include "../../../interface/interface.h"
#include "../../overseer/overseer.h"
#include "../run_channel.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "run_channel_internal.h"
#include "verba_scribo/verba_linea.h"

static inline int line_text_order(const char *left, const char *right, embed_word cap);
static int run_channel_probe_late(const RunQuestion *question);

unsigned long long run_channel_now(void)
{
    // the nanoseconds of the calendar, at the step of its microseconds
    return platform_epoch_microseconds() * 1000ULL;
}

// 1 where the name of `record` is `name`
int run_channel_record_named(const QryRecord *record, const char *name)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    return (record->name_length == length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = QRY_RECORD_NAME(record), .other = name, .bytes = length) == 0);
}

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
static inline int line_text_order(const char *left, const char *right, embed_word cap)
{
    const embed_word left_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = left, .cap = cap);
    const embed_word right_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = right, .cap = cap);
    const embed_word shorter = (left_length < right_length) ? left_length : right_length;
    const embed_word reach = (shorter < cap) ? (shorter + 1u) : cap;
    const embed_word differs =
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
    return line_text_order(refused, RUN_GATE_KEY_RULE, (embed_word)(EMBED_SIZEOF(RUN_GATE_KEY_RULE) - 1u)) == 0;
}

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
    VerbaLinea refused = {question->refused, EMBED_SIZEOF(question->refused), 0ULL};
    mmgr_line_put_max(&refused, message, EMBED_SIZEOF(question->refused) - 1u);
    mmgr_line_finish(&refused);
}

// how the carrier ended and its code, `the carrier <ending>, code <hex>`, written as the refusal of `question`
void run_channel_ending_refused(RunQuestion *question, const InterfaceAnswer *answer)
{
    VerbaLinea refused = {question->refused, EMBED_SIZEOF(question->refused), 0ULL};
    mmgr_line_put(&refused, "the carrier ");
    mmgr_line_put(&refused, interface_ending_name(answer->ending));
    mmgr_line_put(&refused, ", code ");
    mmgr_line_hex(&refused, answer->code, 0u);
    mmgr_line_finish(&refused);
}

// `count` in decimal written into `text`, which has room for `room`
void run_channel_counted(char *text, embed_word room, unsigned long long count)
{
    VerbaLinea counted = {text, room, 0ULL};
    mmgr_line_decimal(&counted, count, 0u);
    mmgr_line_finish(&counted);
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
    kqr_identity_text(&numbered, identity, EMBED_SIZEOF(identity));
    VerbaLinea name_line = {name, EMBED_SIZEOF(name), 0ULL};
    mmgr_line_put(&name_line, QRY_CONFERENCE_CALL);
    mmgr_line_ch(&name_line, '_');
    mmgr_line_put(&name_line, identity);
    mmgr_line_finish(&name_line);
    // a blob's name takes no space: each space of the identity an underscore
    for (const char *space =
             EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ' ');
         space != EMBED_NULL;
         space = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = space, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ' '))
    {
        name[space - name] = '_';
    }
    const unsigned long long panic = qry_member_panicked();
    // the account and what the carrier reported after it, a record at max half a ring, what the carrier reported cut
    // to it
    static char s_conference[QRY_WRITER_RING_BYTES / 2ULL];
    VerbaLinea whole = {s_conference, EMBED_SIZEOF(s_conference), 0ULL};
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

// 1 where the probe of `question` is a late operation. The carrier then gives it write barrier 0 (cubin_run_safe_word).
// The vendor's tables name the operation, as the carrier reads them. Without the tables, no probe is late
static int run_channel_probe_late(const RunQuestion *question)
{
    if ((question->place == RUN_PLACE_NONE) ||
        ((((unsigned long long)question->place * 16ULL) + 16ULL) > question->code_size))
    {
        return 0;
    }
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &low, .src = question->code + ((embed_word)question->place * 16u),
               .bytes = EMBED_SIZEOF(low));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &high, .src = question->code + ((embed_word)question->place * 16u) + 8u,
               .bytes = EMBED_SIZEOF(high));
    const char *const operation = cubin_safe_mnemonic(low, high);
    return (operation != EMBED_NULL) && (sass_operation_schedule_named(operation) == SASS_SCHEDULE_LATE);
}

// the identity of a question as R stores it: the hash of its code, its registers, and its shape and launches. Then its
// count of cases and the hash of its cases, into `identity`.
//
// The hash goes on over the write barrier of a late probe, as the carrier sets it. R then holds no answer that the part
// gave to a late probe with no barrier. The code of every other question hashes as the protocol sends it
void run_channel_identity(const RunQuestion *question, KqrIdentity *identity)
{
    unsigned long long code = 0xcbf29ce484222325ULL;
    for (unsigned long long at = 0ULL; at < question->code_size; at += 1ULL)
    {
        code = (code ^ question->code[at]) * 0x100000001b3ULL;
    }
    if (run_channel_probe_late(question))
    {
        code = (code ^ 0ULL) * 0x100000001b3ULL;
    }
    unsigned long long cases = 0xcbf29ce484222325ULL;
    const unsigned char *const words = (const unsigned char *)question->word;
    const embed_word bytes = (embed_word)question->cases * EMBED_SIZEOF(question->word[0]);
    for (embed_word at = 0u; at < bytes; at += 1u)
    {
        cases = (cases ^ words[at]) * 0x100000001b3ULL;
    }
    identity->code = code;
    identity->registers = question->registers;
    identity->threads = question->threads;
    identity->blocks = question->blocks;
    identity->launches = question->launches;
    identity->cases = question->cases;
    identity->cases_hash = cases;
}

// the names of the blobs of the question at `at` of a round. Where `alone` is 1, they are the names of a question
// carried alone. Each goes into its own room of RUN_NAME_MAX_LEN
void run_channel_named(unsigned int at, int alone, char *code_name, char *cases_name, char *answers_name)
{
    static const char *const s_stems[3] = {"question", "cases", "answers"};
    static const char *const s_endings[3] = {".bin", ".txt", ".txt"};
    char *const names[3] = {code_name, cases_name, answers_name};
    for (unsigned int name = 0u; name < 3u; name += 1u)
    {
        VerbaLinea line = {names[name], RUN_NAME_MAX_LEN, 0ULL};
        mmgr_line_put(&line, s_stems[name]);
        if (!alone)
        {
            mmgr_line_decimal(&line, at, 0u);
        }
        mmgr_line_put(&line, s_endings[name]);
        mmgr_line_finish(&line);
    }
}

// The line of the question `question` on the channel's list, `<code> <registers> <cases> <answers> <probe> <launches>
// <case bytes> <record bytes> <shared bytes> <threads> <blocks> <composed places>`, written into `line`, which has room
// for `room`: its length, or 0 where it did not fit. The carrier reads no word past the launches. The cross reads the
// rest
embed_word run_channel_list_line_written(char *line, embed_word room, const char *code_name, const char *cases_name,
                                         const char *answers_name, const RunQuestion *question)
{
    VerbaLinea written = {line, room, 0ULL};
    mmgr_line_put(&written, code_name);
    mmgr_line_ch(&written, ' ');
    mmgr_line_decimal(&written, question->registers, 0u);
    mmgr_line_ch(&written, ' ');
    mmgr_line_put(&written, cases_name);
    mmgr_line_ch(&written, ' ');
    mmgr_line_put(&written, answers_name);
    mmgr_line_ch(&written, ' ');
    mmgr_line_decimal(&written, question->place, 0u);
    mmgr_line_ch(&written, ' ');
    mmgr_line_decimal(&written, question->launches, 0u);
    mmgr_line_ch(&written, ' ');
    mmgr_line_decimal(&written, RUN_CASE_BYTES, 0u);
    mmgr_line_ch(&written, ' ');
    mmgr_line_decimal(&written, RUN_RECORD_BYTES, 0u);
    mmgr_line_ch(&written, ' ');
    mmgr_line_decimal(&written, question->shared_bytes, 0u);
    mmgr_line_ch(&written, ' ');
    mmgr_line_decimal(&written, question->threads, 0u);
    mmgr_line_ch(&written, ' ');
    mmgr_line_decimal(&written, question->blocks, 0u);
    mmgr_line_ch(&written, ' ');
    mmgr_line_decimal(&written, question->composed_places, 0u);
    mmgr_line_ch(&written, '\n');
    return (embed_word)mmgr_line_finish(&written);
}
