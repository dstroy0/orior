// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// interface_sass_probe_unprinted.c: bits that the disassembler does not print, probed on the part. A question is a few
// instructions put in place of the IADD3 of the kernel, one of them the instruction whose bits the probe turns. The
// probe assembles that instruction through the machine file, and writes every value of the field into its encoding in
// turn. It runs each encoding on the part over one case.
//
// The probe records what the part answers for each value, against the answer that the printed text gives. A value that
// answers as printed leaves the field with no effect on this question. A value that answers in another way, or does
// not run, shows that the part reads the field.
//
// The probe calls no disassembler. The pattern cubin, the text of the kernel and the runner come from an earlier run.
// The runner loads a cubin, and runs its kernel over one case of eight words.
//
//     interface_sass_probe_unprinted <runner> <pattern cubin> <kernel text> <machine file> <folder> <record>
//
// The text of the kernel opens with the label of its section, `.text.<kernel>:`, which names the kernel that the probe
// writes the cubin into. The kernel loads the first two words of the case into R0 and R7. It stores R7 as the first
// word of the answer.
#include "../../../../../../includes/error_frame/error_note.h"
#include "../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "interface_sass_probe_unprinted/unprinted_internal.h"

// the bytes of the record at max
#define UNPRINTED_RECORD_BYTES (1ULL << 26u)

// the record of the probe, a movable text that grows over every question
static PlatformText s_record;

// The record written as the file at `path` through the run's writer, and its text then let go. The result is 1, or 0
// with the reason noted
static int unprinted_record_filed(const char *path)
{
    const char *const bytes = platform_text_bytes(&s_record);
    const int filed = mmgr_line_ok(&s_record.line) && (bytes != NULL) &&
                      (qry_member_written(path, bytes, platform_text_size(&s_record)) != 0ULL);
    platform_text_ended(&s_record);
    if (!filed)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "the record ");
        mmgr_line_put(&engine_note.line, path);
        mmgr_line_put(&engine_note.line, " could not be written");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    return filed;
}

int program_main(int count, char **words)
{
    const int forms =
        (count == 8) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[7], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = "forms", .ci = EMBED_FALSE));
    if ((count != 7) && !forms)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "interface_sass_probe_unprinted <runner> <pattern cubin> <kernel text> "
                                             "<machine file> <folder> <record> [forms]");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    s_runner = words[1];
    s_folder = words[5];
    s_pattern_size = unprinted_file_read(words[2], s_pattern, sizeof(s_pattern));
    const unsigned long long kernel_text_size =
        unprinted_file_read(words[3], (unsigned char *)s_kernel_text, sizeof(s_kernel_text) - 1u);
    s_kernel_text[kernel_text_size] = '\0';
    if ((s_pattern_size == 0ULL) || (kernel_text_size == 0ULL) ||
        !unprinted_kernel(s_kernel_text, s_kernel, sizeof(s_kernel)))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "the pattern cubin ");
            mmgr_line_put(&engine_note.line, words[2]);
            mmgr_line_put(&engine_note.line, " or the kernel ");
            mmgr_line_put(&engine_note.line, words[3]);
            mmgr_line_put(&engine_note.line, " did not read");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    if (!sass_machine_read(&s_machine, words[4]))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "the machine file ");
            mmgr_line_put(&engine_note.line, words[4]);
            mmgr_line_put(&engine_note.line, " did not read");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    // the record grows over every question and goes whole to the run's writer at the end
    platform_text_begun(&s_record, UNPRINTED_RECORD_BYTES, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    VerbaLinea *const record = &s_record.line;
    if (forms)
    {
        unprinted_forms(record);
        return unprinted_record_filed(words[6]) ? 0 : 2;
    }
    const unsigned int questions = (unsigned int)(sizeof(s_questions) / sizeof(s_questions[0]));
    {
        mmgr_line_put(record,
                      "# Bits the disassembler does not print, probed on the part\n\nWritten by "
                      "`interface_sass_probe_unprinted` (`interface_sass_unprinted.sh`) whole on every run. Each row "
                      "is one value of the field written into the question's instruction and run on the part over the "
                      "case 0xb, 0x7. A value that answers as printed leaves the field without effect on that "
                      "question.\n\nEach question's lines, put in place of the kernel's `IADD3`:\n\n");
    }
    for (unsigned int number = 0u; number < questions; number += 1u)
    {
        {
            mmgr_line_decimal(record, number + 1u, 1u);
            mmgr_line_put(record, ". `");
        }
        // each line as it is, and "`; `" in place of each line end
        for (const char *walk = s_questions[number].lines; *walk != '\0';)
        {
            const size_t run = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = walk,
                                          .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "\n");
            (void)mmgr_line_put_n(record, walk, run);
            walk += run;
            if (*walk == '\n')
            {
                mmgr_line_put(record, "`; `");
                walk += 1;
            }
        }
        {
            mmgr_line_put(record, "`\n");
        }
    }
    {
        mmgr_line_put(
            record,
            "\n| question | instruction | bits | the form contains | value | answer |\n|---|---|---|---|---|---|\n");
    }
    unsigned int put = 0u;
    for (unsigned int number = 0u; number < questions; number += 1u)
    {
        put += (unprinted_query(&s_questions[number], number + 1u, record) >= 0) ? 1u : 0u;
    }
    if (!unprinted_record_filed(words[6]))
    {
        return 2;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "interface sass unprinted: ");
        mmgr_line_decimal(output_line, put, 1u);
        mmgr_line_put(output_line, " of ");
        mmgr_line_decimal(output_line, questions, 1u);
        mmgr_line_put(output_line, " questions put, the record written to ");
        mmgr_line_put(output_line, words[6]);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (put == questions) ? 0 : 1;
}
