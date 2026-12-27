// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// interface_sass_probe_query_cubin.c: the container, checked safe and run. Also its answers first and whole and by the
// toolchain, and the clock. Last, a query's text and name, and the loop or the time preferred.
#include "../../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../lstar/protocol/teacher/run_channel.h"
#include "../../cubin_write.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "probe_query_internal.h"

// A question of preference instead of membership. Every question above tests whether the part CAN do a thing;
// this tests which of two codings of one thing the part prefers. Both must answer the same, or they are not
// two codings of one thing and the reading is void. The part's preference is not what a listing shows and not what
// the encoding shows: it is the part's own answer, in its own clock.
typedef struct
{
    const char *what;
    const char *one;
    const char *other;
    unsigned int answer;
} SassPrefer;

static unsigned char s_safe_image[SASS_SAFE_CUBIN];

// how many times the carrier launches a cubin again after its answer, 0 for no time, and the time of one of those
// launches in nanoseconds
static unsigned int s_launches;
static double s_nanoseconds;

// the cubin at `path` read into s_safe_image, where the run holds it as a stream, or from the disk
// (qry_member_tool_path). The return is its size, 0 where it did not read
static embed_word sass_cubin_image(const char *path)
{
    char resolved[1024];
    PlatformFile *const file =
        qry_member_tool_path(path, resolved, EMBED_SIZEOF(resolved)) ? platform_file_open(resolved, "rb") : EMBED_NULL;
    const embed_word size =
        (file != EMBED_NULL) ? platform_file_read_items(s_safe_image, 1u, EMBED_SIZEOF(s_safe_image), file) : 0u;
    if (file != EMBED_NULL)
    {
        platform_file_close(file);
    }
    return size;
}

int sass_cubin_safe(const SassProbe *probe, const char *path)
{
    const embed_word size = sass_cubin_image(path);
    unsigned long long at = 0ULL;
    const unsigned int verdict =
        ((probe->machine == EMBED_NULL) || (size == 0u) || (size == EMBED_SIZEOF(s_safe_image)))
            ? CUBIN_SAFE_SIZE
            : cubin_safe_image(probe->machine, s_safe_image, size, 0u, &at);
    if (verdict != CUBIN_SAFE)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  cubin: ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " blocked from the part: ");
            mmgr_line_put(output_line, cubin_safe_name(verdict));
            mmgr_line_put(output_line, " at byte ");
            mmgr_line_decimal(output_line, at, 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    return 1;
}

// 0, with the reason that the cubin at `path` did not run printed
static int sass_cubin_unrun(const char *path, const char *reason)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  cubin: ");
    mmgr_line_put(output_line, path);
    mmgr_line_put(output_line, " did not run: ");
    mmgr_line_put(output_line, reason);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
    return 0;
}

// The code of the cubin at `path` put to the part through the run channel (run_channel.h), over one case whose first
// word is `first`. The vendor reads the code first, and the carrier bounds the launch and reads the fault telemetry.
// The two words of the answer go into `answered`. The return is 1, or 0 with the reason printed.
//
// The carrier puts the code of one kernel in its container. A cubin with a second code section does not go
static int sass_cubin_run(const char *path, unsigned int first, char *answered, embed_word room)
{
    static RunQuestion s_question;
    // one case of eight words, none of the other seven zero, so that no question divides by zero
    static unsigned int s_case[1][RUN_IN_WORDS] = {{0u, 7u, 3u, 5u, 2u, 9u, 1u, 4u}};
    static unsigned long long s_answer[1];
    const embed_word size = sass_cubin_image(path);
    if ((size == 0u) || (size == EMBED_SIZEOF(s_safe_image)))
    {
        return sass_cubin_unrun(path, "it did not read");
    }
    unsigned long long offset[2];
    unsigned long long length[2];
    if (cubin_code_sections(s_safe_image, size, offset, length, 2u) != 1u)
    {
        return sass_cubin_unrun(path, "it does not hold the code of one kernel alone");
    }
    s_case[0][0] = first;
    s_answer[0] = 0ULL;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_question, .bytes = EMBED_SIZEOF(s_question), .val = 0);
    s_question.code = &s_safe_image[offset[0]];
    s_question.code_size = length[0];
    s_question.registers = cubin_registers_read(s_safe_image, size, "interface_probe");
    s_question.place = RUN_PLACE_NONE;
    s_question.word = s_case;
    s_question.cases = 1u;
    s_question.launches = s_launches;
    s_question.threads = SASS_RELATION_THREADS;
    s_question.blocks = 1u;
    s_question.answered = s_answer;
    s_nanoseconds = 0.0;
    if (s_question.registers == 0u)
    {
        return sass_cubin_unrun(path, "it gives no count of registers");
    }
    if (!run_channel_put(&s_question))
    {
        return sass_cubin_unrun(path, s_question.refused);
    }
    s_nanoseconds = (s_launches != 0u) ? ((double)s_question.nanoseconds / (double)s_launches) : 0.0;
    VerbaLinea line = mmgr_line_over(answered, room);
    mmgr_line_put(&line, "answered ");
    mmgr_line_hex(&line, s_answer[0] & 0xffffffffULL, 8u);
    mmgr_line_ch(&line, ' ');
    mmgr_line_hex(&line, s_answer[0] >> 32u, 8u);
    (void)mmgr_line_finish(&line);
    return 1;
}

void sass_cubin_launches(unsigned int launches)
{
    s_launches = launches;
}

double sass_cubin_nanoseconds(void)
{
    return s_nanoseconds;
}

// the cubin at `path`, which our assembler wrote, checked against cubin_safe and run as sass_cubin_run runs one
int sass_cubin_answer_first(const SassProbe *probe, const char *path, unsigned int first, char *answered,
                            embed_word room)
{
    return sass_cubin_safe(probe, path) && sass_cubin_run(path, first, answered, room);
}

int sass_cubin_answer(const SassProbe *probe, const char *path, char *answered, embed_word room)
{
    return sass_cubin_answer_first(probe, path, 0x0000000bu, answered, room);
}

int sass_cubin_answer_toolchain(const SassProbe *probe, const char *path, char *answered, embed_word room)
{
    (void)probe;
    return sass_cubin_run(path, 0x0000000bu, answered, room);
}

// form_0's text with the line that begins `IADD3 ` replaced by `instruction`, into `text`: 1, or 0 where the text
// contains no such line
int sass_query_text(const char *was, const char *instruction, char *text, embed_word room)
{
    embed_word at = 0u;
    int put = 0;
    const char *walk = was;
    while ((*walk != '\0') && (at < (room - 1u)))
    {
        const embed_word length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = walk,
                                             .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "\n");
        const char *const chosen =
            (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = walk, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "IADD3 ", .ci = EMBED_FALSE))
                ? instruction
                : walk;
        const embed_word copied = (chosen == instruction) ? EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = instruction,
                                                                       .cap = PLATFORM_TEXT_TO_TERMINATOR)
                                                          : length;
        put = put || (chosen == instruction);
        if ((at + copied + 1u) < room)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &text[at], .src = chosen, .bytes = copied);
            at += copied;
            text[at] = '\n';
            at += 1u;
        }
        walk += length + ((walk[length] == '\n') ? 1u : 0u);
    }
    text[at] = '\0';
    return put;
}

// a question of more than one instruction, named in one line. Its instructions go joined by a semicolon, cut short with
// an ellipsis where the line cannot hold them
void sass_query_named(const char *instruction, char *named, embed_word room)
{
    embed_word at = 0u;
    for (const char *walk = instruction; (*walk != '\0') && (at < (room - 1u)); walk += 1)
    {
        named[at] = (*walk == '\n') ? ';' : *walk;
        at += 1u;
    }
    named[at] = '\0';
    // 52 is the column that the answers line up in, and the call names a question past it by its opening
    if (at > 52u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &named[49], .src = "...", .bytes = 4u);
    }
}

// `coding` wrapped in a loop of SASS_PREFER_TURNS turns, the count in R9, which the kernel leaves free. The loop's
// own four instructions are under both codings alike and cancel out of the difference
static int sass_prefer_loop(const char *coding, char *text, embed_word room)
{
    VerbaLinea formed_line_1 = mmgr_line_over(text, room);
    mmgr_line_put(&formed_line_1, "IMAD.MOV.U32 R6, RZ, RZ, ");
    mmgr_line_decimal(&formed_line_1, SASS_PREFER_TURNS, 1u);
    mmgr_line_put(&formed_line_1, "\n.L_turn:\n");
    mmgr_line_put(&formed_line_1, coding);
    mmgr_line_put(&formed_line_1,
                  "\nIADD3 R6, P6, R6, -0x1, RZ\nISETP.NE.U32.AND P1, PT, R6, RZ, PT\n@P1 BRA `(.L_turn)");
    (void)mmgr_line_finish(&formed_line_1);
    return (int)formed_line_1.at < (int)room;
}

// one coding written into a cubin, run, and timed; its answer through `answered` and its nanoseconds returned, 0
// where it did not assemble or did not run
static double sass_prefer_time(const SassProbe *probe, const SassMachine *machine, const char *was, const char *coding,
                               char *answered, embed_word room)
{
    static char s_looped[8192];
    static char s_query_text[65536];
    char path[1024];
    // the answer, emptied first. The call reads a coding that the assembler refuses as refused, and not as the word of
    // the last one
    {
        VerbaLinea buffer_line = mmgr_line_over(answered, room);
        mmgr_line_put(&buffer_line, "refused");
        (void)mmgr_line_finish(&buffer_line);
    }
    if (!sass_prefer_loop(coding, s_looped, EMBED_SIZEOF(s_looped)) ||
        !sass_query_text(was, s_looped, s_query_text, EMBED_SIZEOF(s_query_text)) ||
        !sass_cubin_from_text(machine, probe->folder, "form_0", s_query_text, "queried"))
    {
        return 0.0;
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, probe->folder);
        mmgr_line_put(&buffer_line, "/queried.cubin");
        (void)mmgr_line_finish(&buffer_line);
    }
    sass_cubin_launches(SASS_PREFER_RUNS);
    const int ran = sass_cubin_answer(probe, path, answered, room);
    const double nanoseconds = ran ? sass_cubin_nanoseconds() : 0.0;
    sass_cubin_launches(0u);
    return nanoseconds;
}

// Which of two codings of one thing the part prefers, queried of the part in its own clock. The call runs both, and
// both must answer what the question specifies, or they are not two codings of one thing. Then the call times both,
// and the preference of the part is the difference. The return is how many the call queried, and how many gave a
// reading
unsigned int sass_cubin_prefers(const SassProbe *probe, const SassMachine *machine, unsigned int *queried)
{
    static const SassPrefer s_prefers[] = {
        // A move has two codings on this part, one on each pipe. The compiler writes that of the FMA pipe where the
        // integer pipe carries more (the pipe lines of sass.ksc), and neither is free. R0 holds the first word of the
        // case
        {"a move", "MOV R7, R0", "IMAD.MOV.U32 R7, RZ, RZ, R0", 0x0000000bu},
        // A long operation, which is where this goes: the high word of a 64-bit add. The file sass.krs writes
        // wide_add as IADD3 then IADD3.X. The other coding takes the carry with IMAD.X and adds the high word after,
        // three instructions against two. Both read R0, which the loop never writes. A turn leaves the next one what
        // it found. A body that carries its own answer forward measures a chain 400000 long, and not the coding
        {"a wide add's high word", "IADD3 R8, P6, R0, R0, RZ\nIADD3.X R9, R0, R0, RZ, P6, !PT\nMOV R7, R9",
         "IADD3 R8, P6, R0, R0, RZ\nIMAD.X R9, RZ, RZ, R0, P6\nIADD3 R9, R9, R0, RZ\nMOV R7, R9", 0x00000016u},
        // a word doubled: added to itself, against a shift left by one. SHF.L.U32 takes its count in a register on
        // this part, and no listing gave it an immediate. Thus the shift pays a move for the 1 that it shifts by
        {"doubled", "IADD3 R7, R0, R0, RZ", "IMAD.MOV.U32 R8, RZ, RZ, 0x1\nSHF.L.U32 R7, R0, R8, RZ", 0x00000016u},
    };
    static char s_was[65536];
    if (sass_cubin_text(probe->folder, "form_0", s_was, EMBED_SIZEOF(s_was)) == 0u)
    {
        return 0u;
    }
    unsigned int read = 0u;
    for (unsigned int number = 0u; number < (EMBED_SIZEOF(s_prefers) / EMBED_SIZEOF(s_prefers[0])); number += 1u)
    {
        const SassPrefer *const prefer = &s_prefers[number];
        *queried += 1u;
        double least[2] = {0.0, 0.0};
        double spread = 0.0;
        int written_ok = 1;
        for (unsigned int side = 0u; written_ok && (side < 2u); side += 1u)
        {
            const char *const coding = (side == 0u) ? prefer->one : prefer->other;
            double max = 0.0;
            for (unsigned int take = 0u; written_ok && (take < SASS_PREFER_TAKES); take += 1u)
            {
                char answer[256];
                const double taken = sass_prefer_time(probe, machine, s_was, coding, answer, EMBED_SIZEOF(answer));
                // the answer reads "answered <word> ..." where it ran, and "refused" where it did not assemble
                const unsigned int word =
                    (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = answer, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                .other = "answered ", .ci = EMBED_FALSE))
                        ? (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = answer + 9,
                                                   .end = EMBED_NULL, .base = 16)
                        : 0u;
                if ((taken == 0.0) ||
                    (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = answer, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                 .other = "answered ", .ci = EMBED_FALSE)) ||
                    (word != prefer->answer))
                {
                    {
                        VerbaLinea *const output_line = platform_line_out();
                        mmgr_line_put(output_line, "  prefer ");
                        mmgr_line_put_columns(output_line, prefer->what, 24u);
                        mmgr_line_put(output_line, " no reading: the ");
                        mmgr_line_put(output_line, (side == 0u) ? "first" : "second");
                        mmgr_line_put(output_line, " coding ");
                        mmgr_line_put(output_line, (taken == 0.0) ? "did not assemble"
                                                                  : "answers what the question does not specify");
                        mmgr_line_ch(output_line, '\n');
                        platform_line_out_ended();
                    }
                    written_ok = 0;
                    continue;
                }
                least[side] = ((least[side] == 0.0) || (taken < least[side])) ? taken : least[side];
                max = (taken > max) ? taken : max;
            }
            spread = ((max - least[side]) > spread) ? (max - least[side]) : spread;
        }
        if (written_ok == 0)
        {
            // one of the two codings would not run, or answered something the question does not specify: there is
            // no pair left to weigh
            sass_class_take(SASS_CHANNEL_CLOCK, SASS_CLASS_ILLEGAL, prefer->what, 0u);
            continue;
        }
        read += 1u;
        const double apart = (least[0] > least[1]) ? (least[0] - least[1]) : (least[1] - least[0]);
        const double each = apart / (double)SASS_PREFER_TURNS;
        // A reading that the part gave, or a pair that it ran and told nothing apart on. The two were closer together
        // than the same coding was to itself across its own runs: a question queried with no answer in it.
        //
        // The word stored is 0, and never the time. How long a coding took is a cost, and belongs in the .kdm. What
        // belongs here is whether the question got an answer at all. A write of the time would also put a number that
        // moves a nanosecond between runs into the file. A reader compares that file against the last one. Every run
        // would then differ from the copy of the tree for no reason that the part could name
        sass_class_take(SASS_CHANNEL_CLOCK, (apart <= spread) ? SASS_CLASS_NOTHING : SASS_CLASS_ANSWERS, prefer->what,
                        0u);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  prefer ");
            mmgr_line_put_columns(output_line, prefer->what, 24u);
            mmgr_line_put(output_line, " first ");
            mmgr_line_fixed(output_line, (double)(least[0]), 0u, 9u, EMBED_FALSE);
            mmgr_line_put(output_line, " ns, second ");
            mmgr_line_fixed(output_line, (double)(least[1]), 0u, 9u, EMBED_FALSE);
            mmgr_line_put(output_line, " ns, ");
            mmgr_line_fixed(output_line, (double)(apart), 0u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, " ns apart against a spread of ");
            mmgr_line_fixed(output_line, (double)(spread), 0u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, ": ");
            mmgr_line_put(output_line, (apart <= spread) ? "no preference above the floor"
                                                         : ((least[0] < least[1]) ? "the first" : "the second"));
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        if (apart > spread)
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    ");
            mmgr_line_fixed(output_line, (double)(each), 4u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, " ns a turn, ");
            mmgr_line_fixed(output_line, (double)(each / SASS_PREFER_TICK), 2u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, " of the part's ticks");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    return read;
}
