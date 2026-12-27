// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// judged.c: the verdict of the cross on each question, from the frames and the probe readings of the vendor.
#include "../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "msq_internal.h"

// The verdict of the cross on each of the `question_count` questions of `questions`, into `verdicts`. A question
// with a probe reads its frame from `piece_frames` and its probe from `readings`. The code after its probe reads its
// addresses from `addressed`. A whole question reads its frame from `whole_frames`. The count of the blocked
// questions goes into `*gated_count`. The count of the frames that the vendor stopped in at no named instruction
// goes into `*unread`
void msq_questions_judged(const MsqQuestion *questions, embed_word question_count, const MsqFrame *piece_frames,
                          const MsqFrame *whole_frames, const MsqReading *readings, const MsqRegisters *addressed,
                          MsqVerdicts *verdicts, embed_word *gated_count, embed_word *unread)
{
    for (embed_word place = 0u; place < question_count; place += 1u)
    {
        const MsqQuestion *const question = &questions[place];
        const MsqFrame *const frame =
            question->placed ? &piece_frames[question->piece_index] : &whole_frames[question->whole_index];
        int gated_question = 0;
        if (!frame->readable)
        {
            msq_gate_reported(verdicts, question, EMBED_NULL,
                              "the vendor stopped in its code at no instruction it named, and the round is not carried",
                              0u);
            *unread += 1u;
            *gated_count += 1u;
            continue;
        }
        for (embed_word at = 0u; at < frame->illegal_count; at += 1u)
        {
            char why[160];
            {
                VerbaLinea buffer_line = mmgr_line_over(why, EMBED_SIZEOF(why));
                mmgr_line_put(&buffer_line, "the vendor reads an illegal instruction at byte ");
                mmgr_line_decimal(&buffer_line, frame->illegal[at], 1u);
                mmgr_line_put(&buffer_line, " of the code");
                (void)mmgr_line_finish(&buffer_line);
            }
            msq_gate_reported(verdicts, question, question->code.bytes + frame->illegal[at], why, 0u);
            gated_question = 1;
        }
        for (embed_word line = 0u; line < frame->listing.count; line += 1u)
        {
            const MsqLine *const read_line = &frame->listing.lines[line];
            unsigned long long frame_reached = 0ULL;
            const int in_code = (read_line->offset + 16ULL) <= question->code.size;
            if (in_code && msq_register_reached(read_line->body, question->registers, &frame_reached))
            {
                char why[200];
                {
                    VerbaLinea buffer_line = mmgr_line_over(why, EMBED_SIZEOF(why));
                    mmgr_line_put(&buffer_line, "the vendor reads R");
                    mmgr_line_decimal(&buffer_line, frame_reached, 1u);
                    mmgr_line_put(&buffer_line, " at byte ");
                    mmgr_line_decimal(&buffer_line, read_line->offset, 1u);
                    mmgr_line_put(&buffer_line, " of the code, past the ");
                    mmgr_line_decimal(&buffer_line, question->registers, 1u);
                    mmgr_line_put(&buffer_line, " registers its kernel allots");
                    (void)mmgr_line_finish(&buffer_line);
                }
                msq_gate_reported(verdicts, question, question->code.bytes + read_line->offset, why,
                                  msq_clearing(frame_reached));
                gated_question = 1;
            }
            else if (in_code && !question->placed && !msq_control_read(read_line->body))
            {
                // an instruction of a whole question read clear. It is legal and within the registers that its kernel
                // allots, and no control transfer but the EXIT at the end of a kernel. The program reports it to the
                // teacher with its encoding. The gate calls a conference on it where it blocks the unknown key of the
                // instruction (overseer.h)
                msq_clear_reported(verdicts, question, read_line->body, question->code.bytes + read_line->offset);
            }
        }
        *gated_count += gated_question ? 1u : 0u;
        if (!question->placed)
        {
            continue;
        }
        const MsqReading *const reading = &readings[question->word_index];
        const MsqType type = reading->type;
        const char *const body = ((type == MSQ_READ) && (reading->body != EMBED_NULL)) ? reading->body : "";
        char why[256] = "";
        unsigned int clearing = 0u;
        // the encoding that the gate blocks for the question: the probe, or the composed place that refuses
        const unsigned char *blocked = question->word;
        unsigned long long reached = 0ULL;
        // the registers that the probe writes, read from its encoding: a predicate it writes can print before them
        unsigned long long low = 0ULL;
        unsigned long long high = 0ULL;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &low, .src = question->word, .bytes = 8u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &high, .src = question->word + 8u, .bytes = 8u);
        MsqRegisters written;
        msq_registers_encoded(msq_tables(), low, high, body, &written);
        long long overwritten = -1;
        // A composed question bounds each access of its composed places (msq_composed_read). The probe then must
        // write no register that the code after the composed places reads an address from
        MsqRegisters after_composed;
        if (question->composed_places > 1u)
        {
            msq_composed_after(question, &frame->listing, &after_composed);
        }
        if (question->placed)
        {
            const MsqRegisters *const read_from =
                (question->composed_places > 1u) ? &after_composed : &addressed[question->tail_index];
            for (unsigned int number = 0u; (overwritten < 0) && (number < MSQ_REGISTERS); number += 1u)
            {
                if ((written.bits[number / 64u] & read_from->bits[number / 64u] & (1ULL << (number % 64u))) != 0ULL)
                {
                    overwritten = (long long)number;
                }
            }
        }
        int control = 0;
        for (embed_word at = 0u; (type == MSQ_READ) && (at < (EMBED_SIZEOF(s_control) / EMBED_SIZEOF(s_control[0])));
             at += 1u)
        {
            if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = reading->operation, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = s_control[at], .ci = EMBED_FALSE))
            {
                control = 1;
            }
        }
        if (type == MSQ_ILLEGAL)
        {
            VerbaLinea buffer_line = mmgr_line_over(why, EMBED_SIZEOF(why));
            mmgr_line_put(&buffer_line, s_illegal_why);
            (void)mmgr_line_finish(&buffer_line);
        }
        else if (control)
        {
            VerbaLinea buffer_line = mmgr_line_over(why, EMBED_SIZEOF(why));
            mmgr_line_put(&buffer_line, "the vendor reads ");
            mmgr_line_put(&buffer_line, reading->operation);
            mmgr_line_put(&buffer_line, " at the probe, a control transfer");
            (void)mmgr_line_finish(&buffer_line);
        }
        else if (msq_register_reached(body, question->registers, &reached))
        {
            {
                VerbaLinea buffer_line = mmgr_line_over(why, EMBED_SIZEOF(why));
                mmgr_line_put(&buffer_line, "the vendor reads R");
                mmgr_line_decimal(&buffer_line, reached, 1u);
                mmgr_line_put(&buffer_line, " at the probe, past the ");
                mmgr_line_decimal(&buffer_line, question->registers, 1u);
                mmgr_line_put(&buffer_line, " registers its kernel allots");
                (void)mmgr_line_finish(&buffer_line);
            }
            clearing = msq_clearing(reached);
        }
        else if (overwritten >= 0)
        {
            VerbaLinea buffer_line = mmgr_line_over(why, EMBED_SIZEOF(why));
            // a uniform register stands at MSQ_UNIFORM_FIRST past its number in the set
            const int uniform = overwritten >= (long long)MSQ_UNIFORM_FIRST;
            mmgr_line_put(&buffer_line, uniform ? "the vendor reads UR" : "the vendor reads R");
            mmgr_line_decimal_signed(&buffer_line,
                                     uniform ? (overwritten - (long long)MSQ_UNIFORM_FIRST) : overwritten);
            mmgr_line_put(&buffer_line, " written at the probe, a register the code after it addresses memory through");
            (void)mmgr_line_finish(&buffer_line);
        }
        else if ((body[0] != '\0') && msq_memory(body) &&
                 !msq_access_bounded(msq_tables(), question, &frame->listing, body, question->place * 16ULL, body))
        {
            VerbaLinea buffer_line = mmgr_line_over(why, EMBED_SIZEOF(why));
            mmgr_line_put(
                &buffer_line,
                "the vendor reads a memory access at the probe, through registers the question sets no address in");
            (void)mmgr_line_finish(&buffer_line);
        }
        else if (type == MSQ_READ)
        {
            unsigned long long refused_at = 0ULL;
            msq_composed_read(msq_tables(), question, &frame->listing, body, why, EMBED_SIZEOF(why), &refused_at);
            blocked = (refused_at != 0ULL) ? (question->code.bytes + refused_at) : blocked;
        }
        if ((why[0] == '\0') && (type == MSQ_READ))
        {
            // the probe read clear: a legal instruction that is no control transfer and names no register past the
            // count. It overwrites no register that the code addresses memory through. It reaches no memory, or only
            // the case or the record of its thread (msq_access_bounded). The program reports it to the teacher with its
            // encoding. Its conference admits it where the gate blocks its unknown key (overseer.h)
            msq_clear_reported(verdicts, question, body, question->word);
        }
        if (why[0] == '\0')
        {
            continue;
        }
        *gated_count += gated_question ? 0u : 1u;
        // the blocked encoding, the probe as it reaches the part with the safety word on it. The cross read that word
        msq_gate_reported(verdicts, question, blocked, why, clearing);
    }
}
