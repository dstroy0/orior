// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// interface_sass_probe_main.c: the operations of each form, the fields of each operation, and main. The first argument
// is the path of interface_ptx_probe, and the second is a folder for the cubins, listings and decodings. Exit 0 where
// the probe listed every cubin and decoded every operation, 1 where it did not, and 2 where the probe could not query
// at all.
//
// Given `loop` and a machine file after those two, the folder holds the cubins of an earlier run. The probe then puts
// the loop query alone. Exit 0 where a form came back on every count, 1 where none did, and 2 where the probe could not
// read the machine file. Given `queries` and a machine file, the probe compiles the questions and puts the queries
// alone (sass_queries_main)
#include "../../../../../../includes/base/error_frame/error_note.h"
#include "../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../lstar/protocol/teacher/run_channel.h"
#include "interface_sass_probe.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the longest category and example that the reading of a bit gets
#define SASS_CATEGORY 32u

#define SASS_EXAMPLE 160u

static int sass_list(const SassProbe *probe, const char *name, SassListing *listing);
static void sass_operations_take(SassProbe *probe, const SassListing *listing);
static void sass_form_print(const char *name, const SassListing *form, const SassListing *kernel_listing);
static int sass_fields(const SassProbe *probe, const SassOperation *operation);
static int sass_cubin_same(const SassProbe *probe, const char *name, unsigned int *same);
static int sass_lane_written(const SassProbe *probe);
static int sass_loop_main(const SassProbe *probe, const char *path);
static int sass_questions_compile(SassProbe *probe);
static int sass_queries_main(SassProbe *probe, const char *path);

static SassProbe s_sass_probe;

static SassMachine s_sass_machine;

static SassListing s_sass_kernel;

static SassListing s_sass_resident;

static SassListing s_sass_form;

static int sass_probe_main(int count, char **arguments)
{
    if (count < 3)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  interface_sass_probe: <interface_ptx_probe> <output folder> "
                                             "[<machines> | loop <machine file> | queries <machine file>] "
                                             "--carrier <words>");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    SassProbe *const probe = &s_sass_probe;
    probe->folder = arguments[2];
    probe->prober = arguments[1];
    probe->machine = &s_sass_machine;
    if ((count > 4) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = arguments[3], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                   .other = "loop", .ci = EMBED_FALSE)))
    {
        return sass_loop_main(probe, arguments[4]);
    }
    if ((count > 4) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = arguments[3], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                   .other = "queries", .ci = EMBED_FALSE)))
    {
        return sass_queries_main(probe, arguments[4]);
    }
    if (!sass_questions_compile(probe))
    {
        return 2;
    }
    if (!sass_list(probe, "kernel", &s_sass_kernel))
    {
        return 2;
    }
    sass_operations_take(probe, &s_sass_kernel);
    sass_machine_listing(&s_sass_machine, &s_sass_kernel);
    for (unsigned int number = 0u; number < probe->questions; number += 1u)
    {
        char name[32];
        {
            VerbaLinea buffer_line = mmgr_line_over(name, EMBED_SIZEOF(name));
            mmgr_line_put(&buffer_line, "form_");
            mmgr_line_decimal(&buffer_line, number, 1u);
            (void)mmgr_line_finish(&buffer_line);
        }
        if (!sass_list(probe, name, &s_sass_form))
        {
            probe->failed += 1u;
            continue;
        }
        sass_form_print(probe->names[number], &s_sass_form, &s_sass_kernel);
        sass_operations_take(probe, &s_sass_form);
        sass_machine_listing(&s_sass_machine, &s_sass_form);
    }
    // The resident, the kernel that the host launches, which no question covers. Its PTX already runs, and the own
    // compiler of the part turned it into SASS that already runs. The call reads that SASS here. It is the floor that a
    // new arrangement must beat. It also has the operations that a whole coherent program needs and no single question
    // reaches.
    //
    // The listing puts it after the questions, and the order is important. The key of a form is its operation and the
    // types of its operands. Two calls are one form: CALL.ABS.NOINC
    // `(cycle_lane) in the resident and CALL.ABS.NOINC `(__cuda_sm20_div_u64) in the division question. The first
    // listing that the call sees keeps the form. The assembler carries a symbol operand by the text that the form came
    // with, and cannot write a relocation for another. Thus the call that the listing puts first is the only call that
    // assembles.
    //
    // With the resident first, it took that form, and the program could no longer write the division question. That
    // limit on symbol operands is real in both orders. This order keeps it from the loss of a question that passed
    // before
    if (sass_list(probe, "resident", &s_sass_resident))
    {
        sass_form_print("the program resident", &s_sass_resident, &s_sass_kernel);
        sass_operations_take(probe, &s_sass_resident);
        sass_machine_listing(&s_sass_machine, &s_sass_resident);
    }
    else
    {
        probe->failed += 1u;
    }
    for (unsigned int number = 0u; number < probe->operations; number += 1u)
    {
        probe->failed += sass_fields(probe, &probe->operation[number]) ? 0u : 1u;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "interface sass probe: ");
        mmgr_line_decimal(output_line, probe->questions, 1u);
        mmgr_line_put(output_line, " questions, ");
        mmgr_line_decimal(output_line, probe->operations, 1u);
        mmgr_line_put(output_line, " operations, ");
        mmgr_line_decimal(output_line, probe->failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    // every operation one bit from one that the listings gave. The call queries the disassembler for them before it
    // finds the fields, so that the widened forms get their operand runs in the same pass
    sass_machine_widen(&s_sass_machine, probe->architecture, probe->folder);
    // and every operation that the part has any coding for, queried with no start from the output of a compiler
    sass_machine_sweep(&s_sass_machine, probe->architecture, probe->folder);
    // the forms the listings contain and the bits each one's operands sit in, written out for the assembler
    probe->failed += sass_machine_fields(&s_sass_machine, probe->architecture, probe->folder) ? 0u : 1u;
    if (count > 3)
    {
        probe->failed += sass_machine_same(&s_sass_machine, arguments[3]) ? 0u : 1u;
    }
    // every instruction listed, assembled back from its text alone, then disassembled and same to that text
    SassCheck tally;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &tally, .bytes = EMBED_SIZEOF(tally), .val = 0);
    unsigned int differed = 0u;
    if (sass_list(probe, "kernel", &s_sass_kernel))
    {
        differed += sass_machine_check(&s_sass_machine, &s_sass_kernel, probe->architecture, probe->folder, &tally, 4u);
    }
    for (unsigned int number = 0u; number < probe->questions; number += 1u)
    {
        char name[32];
        {
            VerbaLinea buffer_line = mmgr_line_over(name, EMBED_SIZEOF(name));
            mmgr_line_put(&buffer_line, "form_");
            mmgr_line_decimal(&buffer_line, number, 1u);
            (void)mmgr_line_finish(&buffer_line);
        }
        if (sass_list(probe, name, &s_sass_form))
        {
            differed += sass_machine_check(&s_sass_machine, &s_sass_form, probe->architecture, probe->folder, &tally,
                                           (differed < 4u) ? 4u : 0u);
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "interface sass assemble: ");
        mmgr_line_decimal(output_line, tally.checked, 1u);
        mmgr_line_put(output_line, " written back, ");
        mmgr_line_decimal(output_line, tally.refused, 1u);
        mmgr_line_put(output_line, " refused, ");
        mmgr_line_decimal(output_line, tally.same_bits, 1u);
        mmgr_line_put(output_line, " the same bytes, ");
        mmgr_line_decimal(output_line, tally.same_text, 1u);
        mmgr_line_put(output_line, " read back as the same text, ");
        mmgr_line_decimal(output_line, tally.by_bytes, 1u);
        mmgr_line_put(output_line, " same to their bytes alone, ");
        mmgr_line_decimal(output_line, differed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    probe->failed += (differed == 0u) ? 0u : 1u;
    // The resident, put through the same check and counted apart. All above came from a membership question. An
    // instruction of one that no longer assembles is a break of this assembler.
    //
    // The resident is a whole program that the compiler of the part wrote, and it reaches operands that no question
    // ever made. Examples are a convergence barrier B0, the predicate file PR, a uniform predicate UP0 and a constant
    // bank past 0. Another is a call to a symbol that the form did not come with. The reader refuses those and never
    // guesses at them, as it must.
    //
    // A count of them beside the questions would read as a break where it is a frontier. The call counts and names them
    // on their own
    SassCheck reached;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &reached, .bytes = EMBED_SIZEOF(reached), .val = 0);
    unsigned int resident_differed = 0u;
    if (sass_list(probe, "resident", &s_sass_resident))
    {
        resident_differed =
            sass_machine_check(&s_sass_machine, &s_sass_resident, probe->architecture, probe->folder, &reached, 8u);
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "interface sass resident: ");
        mmgr_line_decimal(output_line, reached.checked, 1u);
        mmgr_line_put(output_line, " written back, ");
        mmgr_line_decimal(output_line, reached.refused, 1u);
        mmgr_line_put(output_line, " refused, ");
        mmgr_line_decimal(output_line, reached.same_bits, 1u);
        mmgr_line_put(output_line, " the same bytes, ");
        mmgr_line_decimal(output_line, reached.same_text, 1u);
        mmgr_line_put(output_line, " read back as the same text, ");
        mmgr_line_decimal(output_line, reached.by_bytes, 1u);
        mmgr_line_put(output_line, " same to their bytes alone, ");
        mmgr_line_decimal(output_line, resident_differed, 1u);
        mmgr_line_put(output_line, " the assembler does not reach yet");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    // A lane of our own, put into the cubin of the resident: how the program builds a SASS program. The resident keeps
    // the code that the own compiler of the part gave it, and the call replaces only cycle_lane. This checks that a
    // replacement of one function of a cubin leaves the other as it was, byte for byte
    probe->failed += sass_lane_written(probe) ? 0u : 1u;
    // each kernel written again into a cubin of its own, loaded and run, and its answer same to the toolchain's
    unsigned int cubins = 0u;
    unsigned int same = 0u;
    unsigned int same_count = 0u;
    same +=
        (sass_cubin_round(&s_sass_machine, probe->folder, "kernel") && sass_cubin_same(probe, "kernel", &same_count))
            ? 1u
            : 0u;
    cubins += 1u;
    for (unsigned int number = 0u; number < probe->questions; number += 1u)
    {
        char name[32];
        {
            VerbaLinea buffer_line = mmgr_line_over(name, EMBED_SIZEOF(name));
            mmgr_line_put(&buffer_line, "form_");
            mmgr_line_decimal(&buffer_line, number, 1u);
            (void)mmgr_line_finish(&buffer_line);
        }
        same += (sass_cubin_round(&s_sass_machine, probe->folder, name) && sass_cubin_same(probe, name, &same_count))
                    ? 1u
                    : 0u;
        cubins += 1u;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "interface sass cubin: ");
        mmgr_line_decimal(output_line, cubins, 1u);
        mmgr_line_put(output_line, " kernels written again, ");
        mmgr_line_decimal(output_line, same, 1u);
        mmgr_line_put(output_line, " answering as the toolchain's did, ");
        mmgr_line_decimal(output_line, same_count, 1u);
        mmgr_line_put(output_line, " blocked from the part");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    probe->failed += ((same + same_count) == cubins) ? 0u : 1u;
    // the interface's own questions, in code no toolchain wrote
    unsigned int queried = 0u;
    const unsigned int answered = sass_cubin_queries(probe, &s_sass_machine, &queried);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "interface sass query: ");
        mmgr_line_decimal(output_line, queried, 1u);
        mmgr_line_put(output_line, " questions queried in the part's own code, ");
        mmgr_line_decimal(output_line, answered, 1u);
        mmgr_line_put(output_line, " answered as the question specifies");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    probe->failed += (answered == queried) ? 0u : 1u;
    // and the questions of preference: which of two codings of one thing the part prefers. A reading
    // that does not come back is not a failure, since nothing yet depends on one
    unsigned int weighed = 0u;
    const unsigned int read = sass_cubin_prefers(probe, &s_sass_machine, &weighed);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "interface sass prefer: ");
        mmgr_line_decimal(output_line, weighed, 1u);
        mmgr_line_put(output_line, " codings weighed against each other, ");
        mmgr_line_decimal(output_line, read, 1u);
        mmgr_line_put(output_line, " read in the part's own clock");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    // How the program queried this system, and what came back. The call writes it beside the machine that this run
    // learned, in the own folder of the run. A person copies it into the tree, as with the machine. A test writes
    // nothing into the source tree. A record of what the part reported is worth a read before it replaces the one
    // already there
    probe->failed += sass_class_write(probe->folder, s_sass_machine.part) ? 0u : 1u;
    return (probe->failed == 0u) ? 0 : 1;
}

// The words after --carrier open the run channel (run_channel.h): the carrier, its pop and its cross. Every cubin of
// the probe goes to the part through it. With no such words, the probe launches nothing, and exits 2
int program_main(int count, char **arguments)
{
    int words = count;
    for (int at = count - 1; at > 0; at -= 1)
    {
        words = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = arguments[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = "--carrier", .ci = EMBED_FALSE)
                    ? at
                    : words;
    }
    // the channel gives each question a minute, as the learner does
    if ((words < count) && !run_channel_open((const char *const *)&arguments[words + 1], 60000000ULL))
    {
        return 2;
    }
    const int status = sass_probe_main((words < count) ? words : 0, arguments);
    run_channel_close();
    return status;
}

// The forms: the listing, the operations taken and counted, a form printed, a bit
// read, and the fields

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
static inline int forms_text_order(const char *left, const char *right, embed_word cap)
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

static char s_sass_texts[SASS_ENCODINGS][SASS_TEXT];

// `name`.cubin in the folder, listed with its encodings into `listing`, with the listing written to `name`.sass. Then
// the whole ELF, read by `cuobjdump -elf` into `name`.elf. The return is 1, or 0 with the reason printed
static int sass_list(const SassProbe *probe, const char *name, SassListing *listing)
{
    char cubin[1024];
    char output[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(cubin, EMBED_SIZEOF(cubin));
        mmgr_line_put(&buffer_line, probe->folder);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_put(&buffer_line, name);
        mmgr_line_put(&buffer_line, ".cubin");
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(output, EMBED_SIZEOF(output));
        mmgr_line_put(&buffer_line, probe->folder);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_put(&buffer_line, name);
        mmgr_line_put(&buffer_line, ".sass");
        (void)mmgr_line_finish(&buffer_line);
    }
    // the tools read the cubin where the run holds it as a stream, or at its path (qry_member_tool_path)
    char read[1024];
    if (!qry_member_tool_path(cubin, read, EMBED_SIZEOF(read)))
    {
        return 0;
    }
    const char *const command[] = {"nvdisasm", "-c", "-hex", read, EMBED_NULL};
    const int status = sass_run(command, output);
    if (status != 0)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, name);
            mmgr_line_put(output_line, ": nvdisasm exited ");
            mmgr_line_decimal_signed(output_line, status);
            mmgr_line_put(output_line, "\n");
            mmgr_line_put(output_line, (status > 0) ? sass_output() : "");
            platform_line_out_ended();
        }
        return 0;
    }
    if (!sass_listing_read(sass_output(), listing))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, name);
            mmgr_line_put(output_line, ": more than ");
            mmgr_line_decimal(output_line, SASS_LISTING_LIMIT, 1u);
            mmgr_line_put(output_line, " instructions");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    // the rest of the cubin as cuobjdump reads it: its sections, symbols, segments and the kernel's attributes
    {
        VerbaLinea buffer_line = mmgr_line_over(output, EMBED_SIZEOF(output));
        mmgr_line_put(&buffer_line, probe->folder);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_put(&buffer_line, name);
        mmgr_line_put(&buffer_line, ".elf");
        (void)mmgr_line_finish(&buffer_line);
    }
    const char *const elf[] = {"cuobjdump", "-elf", read, EMBED_NULL};
    const int elf_status = sass_run(elf, output);
    if (elf_status != 0)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, name);
            mmgr_line_put(output_line, ": cuobjdump exited ");
            mmgr_line_decimal_signed(output_line, elf_status);
            mmgr_line_put(output_line, "\n");
            mmgr_line_put(output_line, (elf_status > 0) ? sass_output() : "");
            platform_line_out_ended();
        }
        return 0;
    }
    return 1;
}

// each instruction of the listing whose operation is not yet stored, stored
static void sass_operations_take(SassProbe *probe, const SassListing *listing)
{
    for (unsigned int number = 0u; number < listing->count; number += 1u)
    {
        const SassInstruction *const instruction = &listing->instructions[number];
        // the key is the low 12 bits of the word, which fit an unsigned int
        const unsigned int key = (unsigned int)(instruction->low & SASS_OPERATION_MASK);
        int known = 0;
        for (unsigned int taken = 0u; taken < probe->operations; taken += 1u)
        {
            known = known || (probe->operation[taken].key == key);
        }
        if (!known && (probe->operations < SASS_OPERATIONS))
        {
            probe->operation[probe->operations].key = key;
            probe->operation[probe->operations].first = *instruction;
            probe->operations += 1u;
        }
    }
}

// how many instructions of the listing have the operation
static unsigned int sass_operation_count(const SassListing *listing, const char *operation)
{
    unsigned int found = 0u;
    for (unsigned int number = 0u; number < listing->count; number += 1u)
    {
        SassParts parts;
        sass_parts_read(listing->instructions[number].text, &parts);
        found += (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = parts.operation, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = operation, .ci = EMBED_FALSE))
                     ? 1u
                     : 0u;
    }
    return found;
}

// the operations the form's listing contains more of than the kernel's, each once with how many more, and those it
// contains fewer of
static void sass_form_print(const char *name, const SassListing *form, const SassListing *kernel_listing)
{
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "form ");
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, ":");
        platform_line_out_ended();
    }
    for (int more = 1; more >= 0; more -= 1)
    {
        const SassListing *const counted = more ? form : kernel_listing;
        const SassListing *const against = more ? kernel_listing : form;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, more ? "" : " |");
            platform_line_out_ended();
        }
        for (unsigned int number = 0u; number < counted->count; number += 1u)
        {
            SassParts parts;
            sass_parts_read(counted->instructions[number].text, &parts);
            int earlier = 0;
            for (unsigned int before = 0u; before < number; before += 1u)
            {
                SassParts other;
                sass_parts_read(counted->instructions[before].text, &other);
                earlier = earlier ||
                          (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = other.operation,
                                      .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = parts.operation, .ci = EMBED_FALSE));
            }
            const unsigned int here = sass_operation_count(counted, parts.operation);
            const unsigned int there = sass_operation_count(against, parts.operation);
            // NOP fills the code to its alignment and is none of a form's
            if (!earlier && (here > there) &&
                (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = parts.operation, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "NOP", .ci = EMBED_FALSE)))
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, " ");
                mmgr_line_put(output_line, more ? "" : "-");
                mmgr_line_put(output_line, parts.operation);
                mmgr_line_put(output_line, " x");
                mmgr_line_decimal(output_line, here - there, 1u);
                platform_line_out_ended();
            }
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

// what the turn of one bit did to the text of the base: its category, and an example of the change
static void sass_bit_read(const SassParts *base, const char *base_text, const char *text, char *category, char *example)
{
    SassParts parts;
    sass_parts_read(text, &parts);
    {
        VerbaLinea buffer_line = mmgr_line_over(example, SASS_EXAMPLE);
        mmgr_line_put(&buffer_line, text);
        (void)mmgr_line_finish(&buffer_line);
    }
    if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "illegal",
                    .ci = EMBED_FALSE)) ||
        (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "unprinted",
                    .ci = EMBED_FALSE)))
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(category, SASS_CATEGORY);
            mmgr_line_put(&buffer_line, text);
            (void)mmgr_line_finish(&buffer_line);
        }
        return;
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = base_text,
                   .ci = EMBED_FALSE))
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(category, SASS_CATEGORY);
            mmgr_line_put(&buffer_line, "unchanged");
            (void)mmgr_line_finish(&buffer_line);
        }
        return;
    }
    if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = parts.operation, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = base->operation, .ci = EMBED_FALSE))
    {
        const embed_word stem = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = base->operation,
                                           .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".");
        const int same_stem = (EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = parts.operation,
                                          .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".") == stem) &&
                              (forms_text_order(parts.operation, base->operation, (embed_word)(stem)) == 0);
        {
            VerbaLinea buffer_line = mmgr_line_over(category, SASS_CATEGORY);
            mmgr_line_put(&buffer_line, same_stem ? "modifier" : "operation");
            (void)mmgr_line_finish(&buffer_line);
        }
        {
            VerbaLinea buffer_line = mmgr_line_over(example, SASS_EXAMPLE);
            mmgr_line_put(&buffer_line, base->operation);
            mmgr_line_put(&buffer_line, " -> ");
            mmgr_line_put(&buffer_line, parts.operation);
            (void)mmgr_line_finish(&buffer_line);
        }
        return;
    }
    if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = parts.predicate, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = base->predicate, .ci = EMBED_FALSE))
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(category, SASS_CATEGORY);
            mmgr_line_put(&buffer_line, "predicate");
            (void)mmgr_line_finish(&buffer_line);
        }
        {
            VerbaLinea buffer_line = mmgr_line_over(example, SASS_EXAMPLE);
            mmgr_line_put(&buffer_line, "'");
            mmgr_line_put(&buffer_line, base->predicate);
            mmgr_line_put(&buffer_line, "' -> '");
            mmgr_line_put(&buffer_line, parts.predicate);
            mmgr_line_put(&buffer_line, "'");
            (void)mmgr_line_finish(&buffer_line);
        }
        return;
    }
    unsigned int changed = 0u;
    unsigned int which = 0u;
    for (unsigned int operand = 0u; (operand < parts.operands) && (operand < base->operands); operand += 1u)
    {
        if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = parts.operand[operand], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = base->operand[operand], .ci = EMBED_FALSE))
        {
            changed += 1u;
            which = operand;
        }
    }
    if ((parts.operands == base->operands) && (changed == 1u))
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(category, SASS_CATEGORY);
            mmgr_line_put(&buffer_line, "operand ");
            mmgr_line_decimal(&buffer_line, which, 1u);
            (void)mmgr_line_finish(&buffer_line);
        }
        {
            VerbaLinea buffer_line = mmgr_line_over(example, SASS_EXAMPLE);
            mmgr_line_put(&buffer_line, base->operand[which]);
            mmgr_line_put(&buffer_line, " -> ");
            mmgr_line_put(&buffer_line, parts.operand[which]);
            (void)mmgr_line_finish(&buffer_line);
        }
        return;
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(category, SASS_CATEGORY);
        mmgr_line_put(&buffer_line, "operands");
        (void)mmgr_line_finish(&buffer_line);
    }
}

// the 128 bits of the operation, turned over one at a time and decoded. The call prints each run of bits of one
// category, and writes the reading of each bit to `opcode_<key>.bits` in the folder. The return is 1, or 0 where the
// disassembler failed
static int sass_fields(const SassProbe *probe, const SassOperation *operation)
{
    unsigned long long low[SASS_ENCODINGS];
    unsigned long long high[SASS_ENCODINGS];
    low[0] = operation->first.low;
    high[0] = operation->first.high;
    for (unsigned int bit = 0u; bit < SASS_BITS; bit += 1u)
    {
        low[1u + bit] = low[0] ^ ((bit < 64u) ? (1ULL << bit) : 0ULL);
        high[1u + bit] = high[0] ^ ((bit >= 64u) ? (1ULL << (bit - 64u)) : 0ULL);
    }
    char path[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, probe->folder);
        mmgr_line_put(&buffer_line, "/opcode_");
        mmgr_line_hex(&buffer_line, operation->key, 3u);
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "operation ");
        mmgr_line_hex(output_line, operation->key, 3u);
        mmgr_line_put(output_line, ": ");
        mmgr_line_put(output_line, operation->first.text);
        mmgr_line_put(output_line, " (0x");
        mmgr_line_hex(output_line, low[0], 16u);
        mmgr_line_put(output_line, " 0x");
        mmgr_line_hex(output_line, high[0], 16u);
        mmgr_line_put(output_line, ")");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    if (!sass_decode(probe->architecture, path, low, high, SASS_ENCODINGS, s_sass_texts))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  not decoded");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    SassParts base;
    sass_parts_read(s_sass_texts[0], &base);
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, probe->folder);
        mmgr_line_put(&buffer_line, "/opcode_");
        mmgr_line_hex(&buffer_line, operation->key, 3u);
        mmgr_line_put(&buffer_line, ".bits");
        (void)mmgr_line_finish(&buffer_line);
    }
    // the record of the bits, built here and given whole to the run's writer before the call returns
    PlatformText bits_text;
    platform_text_begun(&bits_text, (SASS_BITS + 1u) * (SASS_TEXT + SASS_CATEGORY + 16u),
                        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    VerbaLinea *const bits = &bits_text.line;
    mmgr_line_put(bits, "base: ");
    mmgr_line_put(bits, s_sass_texts[0]);
    mmgr_line_put(bits, "\n");
    char run_category[SASS_CATEGORY] = "";
    char run_example[SASS_EXAMPLE] = "";
    unsigned int run_start = 0u;
    for (unsigned int bit = 0u; bit <= SASS_BITS; bit += 1u)
    {
        char category[SASS_CATEGORY] = "";
        char example[SASS_EXAMPLE] = "";
        if (bit < SASS_BITS)
        {
            sass_bit_read(&base, s_sass_texts[0], s_sass_texts[1u + bit], category, example);
            mmgr_line_put(bits, "bit ");
            mmgr_line_decimal(bits, bit, 1u);
            mmgr_line_put(bits, ": ");
            mmgr_line_put(bits, category);
            mmgr_line_put(bits, ": ");
            mmgr_line_put(bits, s_sass_texts[1u + bit]);
            mmgr_line_put(bits, "\n");
        }
        // a modifier bit is a run of its own, since each names a modifier of its own
        const int joined = (bit < SASS_BITS) && (bit != 0u) &&
                           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = category, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                       .other = run_category, .ci = EMBED_FALSE)) &&
                           (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = category, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                        .other = "modifier", .ci = EMBED_FALSE)) &&
                           (bit != 64u);
        if (!joined && (bit != 0u))
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  bits ");
            mmgr_line_decimal_columns(output_line, run_start, 3u);
            mmgr_line_put(output_line, "-");
            mmgr_line_decimal_columns(output_line, bit - 1u, 3u);
            mmgr_line_put(output_line, " ");
            mmgr_line_put(output_line, run_category);
            mmgr_line_put(output_line, ": ");
            mmgr_line_put(output_line, run_example);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        if (!joined)
        {
            run_start = bit;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = run_category, .src = category,
                       .bytes = EMBED_SIZEOF(run_category));
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = run_example, .src = example, .bytes = EMBED_SIZEOF(run_example));
        }
    }
    const char *const bits_bytes = platform_text_bytes(&bits_text);
    const int filed = mmgr_line_ok(bits) && (bits_bytes != EMBED_NULL) &&
                      (qry_member_written(path, bits_bytes, platform_text_size(&bits_text)) != 0ULL);
    platform_text_ended(&bits_text);
    if (!filed)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, path);
        mmgr_line_put(output_line, " could not be written");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 1;
}

// The queries: two containers the same, the lane written, the compiles counted,
// the questions read and compiled, the loop and the queries run

// The kernel `name` and the one written again from it, <name>_written.cubin. The call runs both cubins and compares
// their answers. The return is 1 where the two answer the same. A written kernel that cubin_safe blocks from the part
// runs on nothing, and adds one to `same`
static int sass_cubin_same(const SassProbe *probe, const char *name, unsigned int *same)
{
    char path[1024];
    char was[256];
    char now[256];
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, probe->folder);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_put(&buffer_line, name);
        mmgr_line_put(&buffer_line, "_written.cubin");
        (void)mmgr_line_finish(&buffer_line);
    }
    if (!sass_cubin_safe(probe, path))
    {
        *same += 1u;
        return 0;
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, probe->folder);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_put(&buffer_line, name);
        mmgr_line_put(&buffer_line, ".cubin");
        (void)mmgr_line_finish(&buffer_line);
    }
    if (!sass_cubin_answer_toolchain(probe, path, was, EMBED_SIZEOF(was)))
    {
        return 0;
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, probe->folder);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_put(&buffer_line, name);
        mmgr_line_put(&buffer_line, "_written.cubin");
        (void)mmgr_line_finish(&buffer_line);
    }
    if (!sass_cubin_answer(probe, path, now, EMBED_SIZEOF(now)))
    {
        return 0;
    }
    if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = was, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = now,
                    .ci = EMBED_FALSE))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  cubin ");
            mmgr_line_put(output_line, name);
            mmgr_line_put(output_line, ": the toolchain's ");
            mmgr_line_put(output_line, was);
            mmgr_line_put(output_line, ", the one written ");
            mmgr_line_put(output_line, now);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    return 1;
}

// An own lane of the interface, written into the cubin of the resident, and a check that the resident survived it.
// What goes in is the own text of the kernel, which assembles and needs nothing of the launch. The test here is of the
// cubin writer. It does not test the lane. The return is 1 where every instruction of the resident is still in the
// cubin after
static int sass_lane_written(const SassProbe *probe)
{
    // A lane is a function that the resident calls, and a function ends where the call came from. A kernel body here
    // in place of this would be code that EXITs where the part expects a RET. The cubin writer refuses that, as it
    // must
    static const char s_lane[] = "\tIMAD.MOV.U32 R16, RZ, RZ, R4;\n"
                                 "\tIMAD.MOV.U32 R17, RZ, RZ, R5;\n"
                                 "\tRET.ABS.NODEC R20 0x0;\n";
    if (!sass_cubin_lane_into(&s_sass_machine, probe->folder, s_lane, "program"))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "interface sass lane: the lane did not go into the resident's cubin");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    static SassListing s_before;
    static SassListing s_after;
    if (!sass_list(probe, "resident", &s_before) || !sass_list(probe, "program", &s_after))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "interface sass lane: the cubin did not list");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    // every instruction in the cubin of the resident, looked for in the cubin that the lane went into. The
    // function cycle_program is the bulk of both, and none of it can move. The empty cycle_lane that the build gave it
    // is two instructions, and the check expects the new cubin to lack those two
    unsigned int same_count = 0u;
    for (unsigned int number = 0u; number < s_before.count; number += 1u)
    {
        int found = 0;
        for (unsigned int at = 0u; (found == 0) && (at < s_after.count); at += 1u)
        {
            found = ((s_before.instructions[number].low == s_after.instructions[at].low) &&
                     (s_before.instructions[number].high == s_after.instructions[at].high))
                        ? 1
                        : 0;
        }
        same_count += (unsigned int)found;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "interface sass lane: ");
        mmgr_line_decimal(output_line, s_after.count, 1u);
        mmgr_line_put(output_line, " instructions in the cubin the lane went into, ");
        mmgr_line_decimal(output_line, same_count, 1u);
        mmgr_line_put(output_line, " of the resident's ");
        mmgr_line_decimal(output_line, s_before.count, 1u);
        mmgr_line_put(output_line, " still in it");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    // the resident's own instructions all survive; what the empty lane contained is what the new lane replaced
    return (s_before.count - same_count) <= 2u;
}

// every kernel that interface_ptx_probe passed to the compiler of the toolchain, counted on the compile channel from
// what it printed. A line "cubin <number> <name>" is a kernel that the compiler emitted. A line "errored: nvJitLink did
// not assemble" is one that it refused. The compiler compiles the kernel and the resident before every question. They
// print no line of their own when the compiler emits them, and the call counts both with the line of the first
// question
static void sass_compiles_count(const char *output)
{
    const char *const emitted = "\ncubin 0 ";
    if (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = output, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = emitted,
                   .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL)
    {
        sass_class_count(SASS_CHANNEL_COMPILE, SASS_CLASS_ANSWERS);
        sass_class_count(SASS_CHANNEL_COMPILE, SASS_CLASS_ANSWERS);
    }
    for (const char *line =
             EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = output, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "\ncubin ", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
         line != EMBED_NULL;
         line = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = line + 1, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = "\ncubin ", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE))
    {
        sass_class_count(SASS_CHANNEL_COMPILE, SASS_CLASS_ANSWERS);
    }
    for (const char *line =
             EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = output, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "errored: nvJitLink", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
         line != EMBED_NULL;
         line = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = line + 1, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = "errored: nvJitLink", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE))
    {
        sass_class_count(SASS_CHANNEL_COMPILE, SASS_CLASS_ILLEGAL);
    }
}

static int sass_questions_read(SassProbe *probe, const char *output)
{
    // the line may follow others the ruleset's reader printed
    const char *const line =
        (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = output, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "sm_",
                    .ci = EMBED_FALSE))
            ? output
            : EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = output, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                         .other = "\nsm_", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    if (line == EMBED_NULL)
    {
        return 0;
    }
    const unsigned long version = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg,
                                             .src = line + ((*line == '\n') ? 4 : 3), .end = EMBED_NULL, .base = 10);
    {
        VerbaLinea buffer_line = mmgr_line_over(probe->architecture, EMBED_SIZEOF(probe->architecture));
        mmgr_line_put(&buffer_line, "SM");
        mmgr_line_decimal(&buffer_line, version, 1u);
        (void)mmgr_line_finish(&buffer_line);
    }
    probe->questions = 0u;
    for (const char *entry =
             EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = output, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "\ncubin ", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
         entry != EMBED_NULL;
         entry = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = entry + 1, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "\ncubin ", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE))
    {
        const char *after = EMBED_NULL;
        const unsigned long number =
            EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = entry + 7, .end = &after, .base = 10);
        if ((number != (unsigned long)probe->questions) || (probe->questions == SASS_QUESTIONS) || (*after != ' '))
        {
            return 0;
        }
        const embed_word length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = after + 1,
                                             .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "\r\n");
        {
            VerbaLinea buffer_line = mmgr_line_over(probe->names[probe->questions], SASS_NAME);
            mmgr_line_put_max(&buffer_line, after + 1, (embed_word)((int)length));
            (void)mmgr_line_finish(&buffer_line);
        }
        probe->questions += 1u;
    }
    return probe->questions != 0u;
}

// The loop query alone, against the machine file at `path` and the cubins already in the folder of the probe. The
// call asks the part how it loops, and does not learn the machine again. It writes the classification of the system
// beside them
static int sass_loop_main(const SassProbe *probe, const char *path)
{
    if (!sass_machine_read(&s_sass_machine, path))
    {
        return 2;
    }
    unsigned int queried = 0u;
    const unsigned int looped = sass_cubin_loops(probe, &s_sass_machine, &queried);
    const int written = sass_class_write(probe->folder, s_sass_machine.part);
    return ((looped != 0u) && written) ? 0 : 1;
}

// interface_ptx_probe requested to compile every question into the probe's folder, each compile counted on its channel:
// 1, or 0 with what it printed
static int sass_questions_compile(SassProbe *probe)
{
    char output[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(output, EMBED_SIZEOF(output));
        mmgr_line_put(&buffer_line, probe->folder);
        mmgr_line_put(&buffer_line, "/cubins.out");
        (void)mmgr_line_finish(&buffer_line);
    }
    const char *const command[] = {probe->prober, "cubins", probe->folder, EMBED_NULL};
    const int status = sass_run(command, output);
    sass_compiles_count(sass_output());
    if ((status != 0) || !sass_questions_read(probe, sass_output()))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  interface_ptx_probe cubins exited ");
            mmgr_line_decimal_signed(output_line, status);
            mmgr_line_put(output_line, "\n");
            mmgr_line_put(output_line, (status >= 0) ? sass_output() : "");
            platform_line_out_ended();
        }
        return 0;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, probe->architecture);
        mmgr_line_put(output_line, ": ");
        mmgr_line_decimal(output_line, probe->questions, 1u);
        mmgr_line_put(output_line, " questions");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 1;
}

// The queries alone, against the machine file at `path`. The call compiles every question.
//
// Our assembler writes again each place of a kernel that the machine file names. The call runs that kernel beside the
// kernel of the toolchain. The questions of the relations then run in every form that the part answered for
// (sass_cubin_relations). The machine comes from the tree, and the call does not learn it again. It writes the
// classification of the system into the folder of the probe.
//
// Exit 0 where every kernel and every question answered as it specifies, and 1 where one did not. Exit 2 where the
// machine file did not read, or nothing compiled
static int sass_queries_main(SassProbe *probe, const char *path)
{
    if (!sass_machine_read(&s_sass_machine, path) || !sass_questions_compile(probe))
    {
        return 2;
    }
    // a kernel that the gate blocked from the part is no check, because the call queried nothing of it
    unsigned int checks = 0u;
    unsigned int failed = 0u;
    unsigned int same_count = 0u;
    for (unsigned int number = 0u; number <= probe->questions; number += 1u)
    {
        char name[32];
        {
            VerbaLinea buffer_line = mmgr_line_over(name, EMBED_SIZEOF(name));
            mmgr_line_put(&buffer_line, "form_");
            mmgr_line_decimal(&buffer_line, number - 1u, 1u);
            (void)mmgr_line_finish(&buffer_line);
        }
        if (number == 0u)
        {
            VerbaLinea buffer_line = mmgr_line_over(name, EMBED_SIZEOF(name));
            mmgr_line_put(&buffer_line, "kernel");
            (void)mmgr_line_finish(&buffer_line);
        }
        const unsigned int was_same = same_count;
        char into[40];
        {
            VerbaLinea buffer_line = mmgr_line_over(into, EMBED_SIZEOF(into));
            mmgr_line_put(&buffer_line, name);
            mmgr_line_put(&buffer_line, "_written");
            (void)mmgr_line_finish(&buffer_line);
        }
        const int listed = sass_list(probe, name, &s_sass_form);
        unsigned int named = 0u;
        const int same = listed &&
                         sass_cubin_related(probe, &s_sass_machine, &s_sass_form, name, EMBED_NULL, into, &named) &&
                         sass_cubin_same(probe, name, &same_count);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  cubin ");
            mmgr_line_put(output_line, name);
            mmgr_line_put(output_line, ": ");
            mmgr_line_decimal(output_line, named, 1u);
            mmgr_line_put(output_line, " places written from their names");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        checks += (same_count == was_same) ? 1u : 0u;
        failed += (same || (same_count != was_same)) ? 0u : 1u;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "interface sass cubin: ");
        mmgr_line_decimal(output_line, probe->questions + 1u, 1u);
        mmgr_line_put(output_line, " kernels written again, ");
        mmgr_line_decimal(output_line, checks - failed, 1u);
        mmgr_line_put(output_line, " answering as the toolchain's did, ");
        mmgr_line_decimal(output_line, same_count, 1u);
        mmgr_line_put(output_line, " blocked from the part");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    // the kernel of form_0 carries each question. A file that did not list leaves no question put, which is a failure
    const int carried = sass_list(probe, "form_0", &s_sass_form);
    unsigned int queried = 0u;
    const unsigned int answered = carried ? sass_cubin_relations(probe, &s_sass_machine, &s_sass_form, &queried) : 0u;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "interface sass query: ");
        mmgr_line_decimal(output_line, queried, 1u);
        mmgr_line_put(output_line, " questions queried in the part's own code, ");
        mmgr_line_decimal(output_line, answered, 1u);
        mmgr_line_put(output_line, " answered as the question specifies");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    checks += (queried != 0u) ? queried : 1u;
    failed += (queried != 0u) ? (queried - answered) : 1u;
    failed += sass_class_write(probe->folder, s_sass_machine.part) ? 0u : 1u;
    checks += 1u;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "interface sass queries: ");
        mmgr_line_decimal(output_line, checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (failed == 0u) ? 0 : 1;
}
