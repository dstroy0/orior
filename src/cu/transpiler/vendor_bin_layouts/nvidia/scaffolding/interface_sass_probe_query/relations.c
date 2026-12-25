// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// relations.c: the queries of the machine file of the tree, each written in the relations that the part answered. It
// holds a line of a question read, the form that writes it, and the question as text. It holds the places that no form
// names, the kernel of a listing written into a cubin, and the relations queried.
//
// The machine file names each form by the relation that the part answered for it (sass_machine.h). A line of a question
// holds a relation and then a word for each place of its tuple: `ladder.add R0 R7 R7` adds R0 and R7 into R7. A
// relation that reads its words as signed has `.signed` after its name, as frame_forms.tsv writes it. A guard goes
// before the relation.
//
// The text of a form comes from the machine file (sass_text_placed), and no name of an operation is here. A form that
// the part answers later goes to the part with no change here.
#include "../../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"
#include "probe_query_internal.h"

// the bytes of an instruction, and the max bytes of the code of a kernel
#define RELATION_INSTRUCTION 16u
#define RELATION_CODE (RELATION_INSTRUCTION * SASS_LISTING_LIMIT)

// what a place of the kernel has for a name where no form names it: the prefix of its encoding in hex
#define RELATION_UNNAMED "0x"

// the ending of a relation that reads its words as signed
#define RELATION_SIGNED ".signed"

// a question in the relations of the machine file, and the word that the device must answer for the case of
// sass_cubin_answer. The case is 0x0000000b, 0x00000007, 3, 5, 2, 9, 1 and 4
typedef struct
{
    const char *lines;
    unsigned int answer;
} SassRelated;

// one line of a question in its parts
typedef struct
{
    char guard[SASS_MACHINE_TOKEN];
    char relation[SASS_MACHINE_TOKEN];
    int signed_read;
    unsigned int places;
    char place[SASS_MACHINE_OPERANDS][SASS_MACHINE_TOKEN];
} SassRelationLine;

// The questions. The kernel of form_0 holds the first word of the case in R0 and the second in R7. R2 is the address of
// the case, R4 is the address of the answer, and the kernel stores R7 after the question. R2, R3 and R6 are free
// after the loads
static const SassRelated s_related[] = {
    {"ladder.add R0 R7 R7", 0x00000012u},
    {"ladder.take R0 R7 R7", 0x00000004u},
    {"ladder.take R7 R0 R7", 0xfffffffcu},
    {"ladder.take RZ R0 R7", 0xfffffff5u},
    {"ladder.product R0 R7 R7", 0x0000004du},
    {"ladder.up R0 R7 R7", 0x00000580u},
    {"ladder.down R7 R0 R7", 0x00000000u},
    // the shift down puts zeros in at the top, whatever the sign bit is
    {"ladder.take RZ R0 R6\nframe.number 0x2 R2\nladder.down R6 R2 R7", 0x3ffffffdu},
    // Each comparison goes once where it must hold and once where it must not. The answer is 0xb where the predicate
    // was true and 0 where it was not
    {"ladder.same R7 R7 P0\n@P0 frame.number 0xb R7\n@!P0 frame.number 0x0 R7", 0x0000000bu},
    {"ladder.same R7 R0 P0\n@P0 frame.number 0xb R7\n@!P0 frame.number 0x0 R7", 0x00000000u},
    {"ladder.apart R7 R0 P0\n@P0 frame.number 0xb R7\n@!P0 frame.number 0x0 R7", 0x0000000bu},
    {"ladder.apart R7 R7 P0\n@P0 frame.number 0xb R7\n@!P0 frame.number 0x0 R7", 0x00000000u},
    // 0xffffffff is above 7 as an unsigned word and below it as a signed word
    {"frame.number 0xffffffff R6\nladder.less R7 R6 P0\n@P0 frame.number 0xb R7\n@!P0 frame.number 0x0 R7",
     0x0000000bu},
    {"ladder.less R7 R7 P0\n@P0 frame.number 0xb R7\n@!P0 frame.number 0x0 R7", 0x00000000u},
    {"frame.number 0xffffffff R6\nladder.less.signed R6 R7 P0\n@P0 frame.number 0xb R7\n@!P0 frame.number 0x0 R7",
     0x0000000bu},
    {"frame.number 0xffffffff R6\nladder.less.signed R7 R6 P0\n@P0 frame.number 0xb R7\n@!P0 frame.number 0x0 R7",
     0x00000000u},
    {"ladder.at_max R7 R7 P0\n@P0 frame.number 0xb R7\n@!P0 frame.number 0x0 R7", 0x0000000bu},
    {"frame.number 0xffffffff R6\nladder.at_max R6 R7 P0\n@P0 frame.number 0xb R7\n@!P0 frame.number 0x0 R7",
     0x00000000u},
    {"ladder.at_max.signed R7 R7 P0\n@P0 frame.number 0xb R7\n@!P0 frame.number 0x0 R7", 0x0000000bu},
    {"frame.number 0xffffffff R6\nladder.at_max.signed R7 R6 P0\n@P0 frame.number 0xb R7\n@!P0 frame.number 0x0 R7",
     0x00000000u},
    // 0xffffffff squared is 0xfffffffe00000001. With 0xffffffff added, it is 0xffffffff00000000
    {"frame.number 0xffffffff R2\nwide.product R2 R2 R6\nladder.add R6 RZ R7", 0x00000001u},
    {"frame.number 0xffffffff R2\nwide.product R2 R2 R6", 0xfffffffeu},
    {"frame.number 0xffffffff R2\nframe.number 0xffffffff R6\nframe.number 0x0 R7\nwide.product_add R2 R2 R6 R6\n"
     "ladder.add R6 RZ R7",
     0x00000000u},
    {"frame.number 0xffffffff R2\nframe.number 0xffffffff R6\nframe.number 0x0 R7\nwide.product_add R2 R2 R6 R6",
     0xffffffffu},
    // the loads of the case. An offset counts words, and the offset of a wide load counts pairs of words
    {"frame.load R2 0x2 R7", 0x00000003u},
    {"frame.number 0x0 R7\nwide.load R2 0x0 R6", 0x00000007u},
    {"wide.load R2 0x1 R6\nladder.add R6 RZ R7", 0x00000003u},
    // the stores, each read back from the answer
    {"frame.number 0x5a3c69a5 R6\nframe.store 0x2 R6\nframe.load R4 0x2 R7", 0x5a3c69a5u},
    {"frame.number 0x5a3c69a5 R6\nwide.store 0x1 R6 R4\nframe.load R4 0x2 R7", 0x5a3c69a5u},
    {"frame.number 0x5a3c69a5 R6\nwide.store 0x1 R6 R4\nframe.number 0x0 R7\nframe.load R4 0x3 R7", 0x00000007u},
    // What the launch passes: the address of the case, the count of cases and the threads of a block. Then the place of
    // the thread and of its block
    {"wide.parameter 0x0 R2\nframe.load R2 0x0 R7", 0x0000000bu},
    {"frame.parameter 0x10 R7", 0x00000001u},
    {"frame.dim R7", SASS_RELATION_THREADS},
    {"frame.lane R7", 0x00000000u},
    {"frame.block R7", 0x00000000u},
    // a thread that takes the exit stores nothing after it, and one that does not take it goes on
    {"frame.store 0x0 R0\nladder.same R7 R7 P0\nframe.exit P0", 0x0000000bu},
    {"frame.store 0x0 R0\nladder.same R7 R0 P0\nframe.exit P0", 0x00000007u},
    // a branch of 16 bytes goes over the one instruction after it
    {"frame.branch 0x10\nframe.number 0x0 R7", 0x00000007u},
    // R255 reads zero, whatever the code writes into it, and that alone is what RZ is
    {"frame.number 0x5a3c69a5 RZ\nladder.add RZ RZ R7", 0x00000000u},
};

// the next word of `*text` before the end of its line into `word`, `*text` moved past it. The return is its length, 0
// where the line has no more words
static size_t relation_word(const char **text, char *word, size_t room)
{
    const char *const start = *text + EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = *text,
                                                 .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " ");
    const size_t length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = start, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                     .other = " \n");
    VerbaLinea line = mmgr_line_over(word, room);
    mmgr_line_put_max(&line, start, length);
    (void)mmgr_line_finish(&line);
    *text = start + length;
    return length;
}

// the line that `lines` starts with, read into `read`. The return is the start of the next line, NULL where none is
static const char *relation_line_read(const char *lines, SassRelationLine *read)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = read, .bytes = sizeof(*read), .val = 0);
    const char *walk = lines;
    (void)relation_word(&walk, read->relation, sizeof(read->relation));
    if (read->relation[0] == '@')
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = read->guard, .src = read->relation, .bytes = sizeof(read->guard));
        (void)relation_word(&walk, read->relation, sizeof(read->relation));
    }
    char *const ending = (char *)EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = read->relation,
                                            .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = RELATION_SIGNED,
                                            .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    if (ending != NULL)
    {
        *ending = '\0';
        read->signed_read = 1;
    }
    while ((read->places < SASS_MACHINE_OPERANDS) &&
           (relation_word(&walk, read->place[read->places], SASS_MACHINE_TOKEN) != 0u))
    {
        read->places += 1u;
    }
    return (*walk == '\n') ? (walk + 1) : NULL;
}

// 1 where `form` answers the relation of `line` and holds a run for each of its places, and for no other
static int relation_form_fits(const SassForm *form, const SassRelationLine *line)
{
    if (((form->signed_read != 0) != (line->signed_read != 0)) ||
        !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = form->relation, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = line->relation, .ci = EMBED_FALSE))
    {
        return 0;
    }
    unsigned int held = 0u;
    int past = 0;
    for (unsigned int run = 0u; run < form->runs; run += 1u)
    {
        const unsigned int place = form->run[run].place;
        if ((place == SASS_RUN_NO_PLACE) || (form->run[run].tied != 0u))
        {
            continue;
        }
        past = past || (place >= line->places);
        held |= (place < line->places) ? (1u << place) : 0u;
    }
    return !past && (held == ((1u << line->places) - 1u));
}

// The form of `machine` that writes `line`: of the forms that fit it, the one at `number`, counted round. The count of
// them goes through `count`. The return is the place of the form in `machine`, or the count of its forms where none
// fits
static unsigned int relation_form(const SassMachine *machine, const SassRelationLine *line, unsigned int number,
                                  unsigned int *count)
{
    *count = 0u;
    for (unsigned int at = 0u; at < machine->forms; at += 1u)
    {
        *count += relation_form_fits(&machine->form[at], line) ? 1u : 0u;
    }
    unsigned int left = (*count != 0u) ? (number % *count) : 0u;
    for (unsigned int at = 0u; (*count != 0u) && (at < machine->forms); at += 1u)
    {
        if (!relation_form_fits(&machine->form[at], line))
        {
            continue;
        }
        if (left == 0u)
        {
            return at;
        }
        left -= 1u;
    }
    return machine->forms;
}

// `form` put on `text` as the instruction of `line`, each {<place>} of its text with the word of that place
static int relation_line_put(const SassForm *form, const SassRelationLine *line, VerbaLinea *text)
{
    char placed[SASS_MACHINE_TEXT];
    if (!sass_text_placed(form, placed, sizeof(placed)))
    {
        return 0;
    }
    mmgr_line_put(text, line->guard);
    mmgr_line_put(text, (line->guard[0] != '\0') ? " " : "");
    const char *walk = placed;
    while (*walk != '\0')
    {
        const size_t length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = walk,
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "{");
        mmgr_line_put_max(text, walk, length);
        walk += length;
        if (*walk == '{')
        {
            const char *after = NULL;
            const unsigned long place =
                EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = walk + 1, .end = &after, .base = 10);
            if ((place >= line->places) || (*after != '}'))
            {
                return 0;
            }
            mmgr_line_put(text, line->place[place]);
            walk = after + 1;
        }
    }
    return 1;
}

// The question `lines` written into `text` in the forms of `machine`, each line in the form at `number` of those that
// fit it. The max count of forms that one line has goes through `count`, and `put` marks each form written. The return
// is 1, or 0 where the part answered no form for a line, whose relation goes through `absent`
static int relation_text(const SassMachine *machine, const char *lines, unsigned int number, char *text, size_t room,
                         unsigned int *count, unsigned char *put, char *absent)
{
    VerbaLinea written = mmgr_line_over(text, room);
    *count = 0u;
    int learned = 1;
    for (const char *walk = lines; learned && (walk != NULL);)
    {
        SassRelationLine line;
        walk = relation_line_read(walk, &line);
        unsigned int fits = 0u;
        const unsigned int at = relation_form(machine, &line, number, &fits);
        *count = (fits > *count) ? fits : *count;
        learned = (at != machine->forms) && relation_line_put(&machine->form[at], &line, &written);
        if (!learned)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = absent, .src = line.relation, .bytes = sizeof(line.relation));
            break;
        }
        put[at] = 1u;
        mmgr_line_put(&written, (walk != NULL) ? "\n" : "");
    }
    const int fits_room = mmgr_line_ok(&written) != 0;
    (void)mmgr_line_finish(&written);
    return learned && fits_room;
}

// 1 where a form of `machine` names the encoding of `instruction`, with its text into `text` and its parts into `parts`
static int relation_named(const SassMachine *machine, const SassInstruction *instruction, char *text, size_t room,
                          SassInstructionParts *parts)
{
    if (!sass_encoding_read(machine, instruction->low, instruction->high, instruction->address, text, room))
    {
        return 0;
    }
    sass_instruction_read(text, parts);
    return !EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = parts->operation, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = RELATION_UNNAMED, .ci = EMBED_FALSE);
}

unsigned int sass_places_stored(SassMachine *machine, const SassListing *listing)
{
    unsigned int stored = 0u;
    for (unsigned int number = 0u; number < listing->count; number += 1u)
    {
        const SassInstruction *const instruction = &listing->instructions[number];
        char text[SASS_MACHINE_TEXT];
        SassInstructionParts listed;
        sass_instruction_read(instruction->text, &listed);
        if (sass_operation_control_or_wait(listed.operation) ||
            sass_encoding_read(machine, instruction->low, instruction->high, instruction->address, text, sizeof(text)))
        {
            continue;
        }
        VerbaLinea line = mmgr_line_over(text, sizeof(text));
        mmgr_line_put(&line, RELATION_UNNAMED);
        mmgr_line_hex(&line, instruction->low, 16u);
        mmgr_line_hex(&line, instruction->high, 16u);
        (void)mmgr_line_finish(&line);
        SassForm *taken = NULL;
        stored += sass_machine_take(machine, text, instruction->low, instruction->high, &taken) ? 1u : 0u;
    }
    return stored;
}

// `high` with the safety word of cubin_safe: the longest stall, no yield, a wait on all six barriers and no reuse. The
// barriers that the instruction sets stay
static unsigned long long relation_high_safe(unsigned long long high)
{
    const unsigned long long cut = (0xfULL << (SASS_STALL_FIRST - 64u)) | (1ULL << (SASS_YIELD_FIRST - 64u)) |
                                   (0x3fULL << (SASS_WAIT_FIRST - 64u)) | (0xfULL << (SASS_REUSE_FIRST - 64u));
    // Explicit casts widen two counts of a few bits to the word that they go into
    return (high & ~cut) | ((unsigned long long)SASS_STALL_MAX_LEN << (SASS_STALL_FIRST - 64u)) |
           ((unsigned long long)SASS_WAIT_EVERY << (SASS_WAIT_FIRST - 64u));
}

// 1 where `instruction` is the encoding that the machine file saw a form of ladder.add with. The learner and this probe
// ask in the place of the same add
static int relation_add_seen(const SassMachine *machine, const SassInstruction *instruction)
{
    const unsigned long long scheduler = ~0ULL << (SASS_STALL_FIRST - 64u);
    int seen = 0;
    for (unsigned int at = 0u; !seen && (at < machine->forms); at += 1u)
    {
        const SassForm *const form = &machine->form[at];
        seen = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = form->relation, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                          .other = "ladder.add", .ci = EMBED_FALSE) &&
               (form->low == instruction->low) && (((form->high ^ instruction->high) & ~scheduler) == 0ULL);
    }
    return seen;
}

int sass_cubin_related(const SassProbe *probe, const SassMachine *machine, const SassListing *listing, const char *name,
                       const char *question, const char *into, unsigned int *named)
{
    static unsigned char s_code[RELATION_CODE];
    unsigned long long size = 0ULL;
    int put = 0;
    int ended = 0;
    *named = 0u;
    for (unsigned int number = 0u; number < listing->count; number += 1u)
    {
        const SassInstruction *const instruction = &listing->instructions[number];
        if (!put && (question != NULL) && relation_add_seen(machine, instruction))
        {
            const unsigned int asked =
                sass_assemble_lines(machine, question, SASS_CONTROL_SAFE, &s_code[size], sizeof(s_code) - size);
            if (asked == 0u)
            {
                return 0;
            }
            put = 1;
            size += (unsigned long long)asked * RELATION_INSTRUCTION;
            continue;
        }
        if ((size + RELATION_INSTRUCTION) > sizeof(s_code))
        {
            return 0;
        }
        unsigned long long low = instruction->low;
        unsigned long long high = ended ? instruction->high : relation_high_safe(instruction->high);
        char text[SASS_MACHINE_TEXT];
        SassInstructionParts parts;
        // nothing reaches the code after an exit that every thread takes, and it stays as the toolchain wrote it
        const int read = !ended && relation_named(machine, instruction, text, sizeof(text), &parts);
        if (read && (question == NULL))
        {
            if (!sass_assemble(machine, text, instruction->address, 0ULL, SASS_CONTROL_SAFE, &low, &high))
            {
                return 0;
            }
            *named += 1u;
        }
        ended = ended || (read && (parts.guard[0] == '\0') &&
                          EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = parts.operation,
                                     .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "EXIT", .ci = EMBED_FALSE));
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = &s_code[size], .val = low, .width = MMGR_ENDIAN_64);
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = &s_code[size + 8u], .val = high,
                         .width = MMGR_ENDIAN_64);
        size += RELATION_INSTRUCTION;
    }
    if ((question != NULL) && !put)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  cubin: ");
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, " holds no add that the machine file saw");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0;
    }
    return sass_cubin_code(machine, probe->folder, name, s_code, size, into, "interface_probe");
}

// the question `text` put to the part in the kernel of `listing`, form_0. 1 where the word that it answers is `answer`
static int relation_answered(const SassProbe *probe, const SassMachine *machine, const SassListing *listing,
                             const char *text, unsigned int answer)
{
    char path[1024];
    char answered[256];
    unsigned int named = 0u;
    if (!sass_cubin_related(probe, machine, listing, "form_0", text, "queried", &named))
    {
        sass_class_take(SASS_CHANNEL_RUN, SASS_CLASS_ILLEGAL, text, 0u);
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  query ");
        mmgr_line_put(output_line, text);
        mmgr_line_put(output_line, ": not written\n");
        platform_line_out_ended();
        return 0;
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(path, sizeof(path));
        mmgr_line_put(&buffer_line, probe->folder);
        mmgr_line_put(&buffer_line, "/queried.cubin");
        (void)mmgr_line_finish(&buffer_line);
    }
    if (!sass_cubin_answer(probe, path, answered, sizeof(answered)))
    {
        sass_class_take(SASS_CHANNEL_RUN, SASS_CLASS_ILLEGAL, text, 0u);
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  query ");
        mmgr_line_put(output_line, text);
        mmgr_line_put(output_line, ": no answer\n");
        platform_line_out_ended();
        return 0;
    }
    // the answer's first word, which the run prints after "answered "
    const unsigned int word =
        (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = answered + 9, .end = NULL, .base = 16);
    const int same = (word == answer);
    sass_class_take(SASS_CHANNEL_RUN, same ? SASS_CLASS_ANSWERS : SASS_CLASS_NOTHING, text, word);
    char shown[SASS_TEXT];
    sass_query_named(text, shown, sizeof(shown));
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  query ");
    mmgr_line_put_columns(output_line, same ? shown : text, 52u);
    mmgr_line_put(output_line, " the part answers ");
    mmgr_line_hex(output_line, word, 8u);
    mmgr_line_put(output_line, ", the question specifies ");
    mmgr_line_hex(output_line, answer, 8u);
    mmgr_line_put(output_line, same ? "" : " <- differs");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
    return same;
}

unsigned int sass_cubin_relations(const SassProbe *probe, const SassMachine *machine, const SassListing *listing,
                                  unsigned int *queried)
{
    static char s_text[SASS_MACHINE_TEXT * SASS_MACHINE_OPERANDS];
    static unsigned char s_put[SASS_MACHINE_FORMS];
    unsigned int right = 0u;
    for (unsigned int number = 0u; number < (sizeof(s_related) / sizeof(s_related[0])); number += 1u)
    {
        const SassRelated *const related = &s_related[number];
        unsigned int count = 1u;
        for (unsigned int form = 0u; form < count; form += 1u)
        {
            char absent[SASS_MACHINE_TOKEN];
            if (!relation_text(machine, related->lines, form, s_text, sizeof(s_text), &count, s_put, absent))
            {
                // the machine file holds no form that writes the line, and the question stays out until it does
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  query not put: the part answered no form of ");
                mmgr_line_put(output_line, absent);
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
                break;
            }
            *queried += 1u;
            right += relation_answered(probe, machine, listing, s_text, related->answer) ? 1u : 0u;
        }
    }
    // each form with a relation that no question wrote, named, and the count of both
    unsigned int forms = 0u;
    unsigned int written = 0u;
    for (unsigned int at = 0u; at < machine->forms; at += 1u)
    {
        if (machine->form[at].relation[0] == '\0')
        {
            continue;
        }
        forms += 1u;
        written += s_put[at];
        if (s_put[at] == 0u)
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  form not put: ");
            mmgr_line_put(output_line, machine->form[at].relation);
            mmgr_line_put(output_line, " ");
            mmgr_line_put(output_line, machine->form[at].text);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "interface sass forms: ");
    mmgr_line_decimal(output_line, written, 1u);
    mmgr_line_put(output_line, " of the ");
    mmgr_line_decimal(output_line, forms, 1u);
    mmgr_line_put(output_line, " forms that answer a relation put to the part");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
    return right;
}
