// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// khw_machine_write.c: the vendor's writer, which reads what the query protocol answered and writes the .khw the gate
// reads. The protocol queries and records the answers; this names them and positions them out in the vendor's own
// machine file (P14). It is a program the protocol runs through the interface, and nothing of it reaches back into the
// protocol.
//
//     orior_khw_machine_write <part> <path.khw> <layout> <mnemonics> <answers> <mode>
//
// Seven modes. `assemble` assembles the texts that the protocol passes, and passes them back (khw_machine_write.c).
//
// `krs`, `writings` and `kernel` write their output for the protocol to `answers`. `final` and `costs` read their input
// from the protocol from `answers`. Where a writer of a run runs, that is the blob of that name in the run
// (qry_member.h). Where none runs, it is the file.
//
// In `krs`, the writer reads the file at `path.khw`. It gives each form that answered a relation, one a line:
//   - the relation.
//   - 1 where the answers read a word as signed, and 0 where not.
//   - the encoding that the form first came with, low word first.
//   - the text of the form. Each operand in the tuple of the relation shows as its place, {<place>}, for the protocol
//     to name.
//
// The writer reads nothing else in `krs`.
//
// In `writings`, the writer reads the file at `path.khw`. It gives each form that writes a register from registers,
// predicates and numbers alone, one row a form (writings_blob.h). The result, each register source and a truth table
// show as places, for the protocol to fill (khw_machine_write.c).
//
// In `kernel`, the writer reads the container in the layout. It appends the kernel that the system accepted, in the
// form of kernel_blob.h:
//   - its head, the places, and the registers that a thread uses.
//   - the place where the least opening begins, and the probe place. The .ksc of the part beside the machine file
//     answers each (Open 6.3).
//   - the encoding of each place, as the container stores it.
//
// In `gate`, the file holds those same places, one form a place. The gate then reads each question of a round against
// what the part ran before (cubin_safe.h).
//
// The file also holds the wide places of the kernel, each whole. The first is the first load before the probe place,
// with its destination at the low register of the pair. The second is the store after the probe, which stores that
// register. Their runs come from the frame forms of the machine file as the pass found it. The .ksc beside the machine
// file gives the fields that cover the runs, the place where the least opening begins, and the probe place.
//
// In `final`, the file holds the forms of the machine file as the pass found it, from the blob KHW_FOUND_NAME of the
// run. A form of the answers with the shape of a found form takes its place.
//
// The file then holds the forms that the part answered for, read from `answers` as the protocol gave them. The table
// of the vendor (mnemonic_nvidia.tsv) names each. The vendor's instruction set for the part gives the qualifiers of a
// frame form (read.h). Each goes out as the instruction that its runs make. A form that the
// table does not name is no form of the file. The answers are one form a line:
//   - the relation that the protocol read.
//   - whether it read a word as signed, and whether it queried.
//   - the encoding, and how many runs its operands sit in.
//   - the first and last bit of each run, and its place in the tuple of the relation, or - where it has none.
//
// The writer writes each form with its relation, its signedness and the places of its runs, as the protocol read them.
//
// In `costs`, the file holds both. First come the places of the kernel, as `gate` puts them out. Then come the forms
// that the part answered for, as `final` puts them out. A costs question is a form, written many times over from the
// probe place inside the places of the kernel. The gate then reads a costs question as stored whole.
#include "../../compute/transpiler/transpiler_cubin_write/transpiler_cubin_write_calls.h"
#include "../../compute/transpiler/transpiler_read/transpiler_read_calls.h"
#include "../../compute/transpiler/transpiler_sass_assemble/transpiler_sass_assemble_calls.h"
#include "../../compute/transpiler/transpiler_sass_machine/transpiler_sass_machine_calls.h"
#include "../../platform/platform.h"
#include "../../text/parsers/line_read.h"
#include "../kernel_blob/assembled_blob.h"
#include "../kernel_blob/forms_blob.h"
#include "../kernel_blob/kernel_blob.h"
#include "../kernel_blob/writings_blob.h"
#include "../qry/writer/qry_member.h"
#include "khw_machine_write/khw_machine_write_internal.h"
#include "khw_machine_write/opening.h"

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

static unsigned int khw_kernel_forms_store(void);
static unsigned int khw_answers_read(const char *answers, KhwForm *form, unsigned int room);

// Each form of the machine file at `path` that writes a register from registers, predicates and numbers alone. The
// call appends one row a form (writings_blob.h) for the protocol as `answers`. 1, or 0 where the machine file does not
// read or no writer of a run runs
static int khw_writings_appended(const char *path, const char *answers);

// the container that the system accepted, and the part where it enters. Then how many registers a thread of it uses,
// the code of the kernel, and how many places it holds
static unsigned char s_pattern[KHW_PATTERN_BYTES];

static unsigned long long s_pattern_size;

static char s_kernel[128];

static unsigned int s_registers;

static unsigned char s_kernel_text[KHW_PLACES * KHW_INSTRUCTION];

static unsigned int s_kernel_places;

// the machine the file contains
static SassMachine s_machine;

// the path of the .ksc of the part beside the machine file at `path`, into `ksc`, which has room for `room`. Its
// extension takes the place of the extension of the machine file. The result is 1, or 0 where it does not fit
static int khw_ksc_path(const char *path, char *ksc, embed_word room)
{
    static const char s_extension[] = ".ksc";
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '.');
    const embed_word stem =
        (dot != EMBED_NULL) ? (embed_word)(dot - path)
                            : EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const embed_word extension = (dot != EMBED_NULL) ? EMBED_SIZEOF(s_extension) : 1u;
    if ((stem + extension) > room)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = ksc, .src = path, .bytes = stem);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = ksc + stem, .src = (dot != EMBED_NULL) ? s_extension : "",
               .bytes = extension);
    return 1;
}

// The wide arrangement of the kernel, as the teacher arranges it, into `wide`. The runs come from the frame forms of
// the machine file as the pass found it, the blob KHW_FOUND_NAME of the run. Each run then widens to the field of the
// .ksc at `ksc` that covers it. The call reads the found machine into s_machine, and the caller begins s_machine again
// after it. The result is 1, or 0 where the run holds no such forms or no field covers a run
static int khw_gate_wide_read(const char *ksc, const char *part, KhwWide *wide)
{
    const unsigned char *found = EMBED_NULL;
    unsigned long long found_size = 0ULL;
    unsigned int load_bits = 0u;
    unsigned int store_bits = 0u;
    if (!qry_member_blob(KHW_FOUND_NAME, &found, &found_size, EMBED_NULL) ||
        !khw_machine_begun(&s_machine, found, found_size, part) || !khw_wide_runs_read(&s_machine, wide) ||
        !khw_field_covering_read(ksc, wide->load_first, wide->load_last, &wide->load_first, &load_bits) ||
        !khw_field_covering_read(ksc, wide->store_first, wide->store_last, &wide->store_first, &store_bits))
    {
        return 0;
    }
    wide->load_last = wide->load_first + load_bits - 1u;
    wide->store_last = wide->store_first + store_bits - 1u;
    return 1;
}

int program_main(int count, char **word)
{
    if (count != 7)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line,
                          "orior_khw_machine_write <part> <path.khw> <layout> <mnemonics> <answers> <mode>");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }
    const char *const part = word[1];
    const char *const path = word[2];
    const char *const layout = word[3];
    const char *const mnemonics = word[4];
    const char *const answers = word[5];
    const char *const mode = word[6];
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = mode, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "kernel",
                   .ci = EMBED_FALSE))
    {
        // the kernel, read out of the container and appended for the protocol as `answers` (kernel_blob.h). It is its
        // head, then the encoding of each place as the container stores it
        char ksc[1024];
        if (!khw_kernel_read(layout) || !khw_ksc_path(path, ksc, EMBED_SIZEOF(ksc)))
        {
            return 1;
        }
        // the place where the least opening begins, and the probe place. Each is the answer of the part in its .ksc
        // beside the machine file. Each is 0 and none where the part gave no answer, or names a place past the kernel
        const unsigned int from = khw_opening_read(ksc);
        const unsigned int place = khw_probe_place_read(ksc);
        const KernelBlobHead head = {
            s_kernel_places, s_registers, (from < s_kernel_places) ? from : 0u,
            ((place != KHW_PROBE_PLACE_NONE) && (place < s_kernel_places)) ? place : KERNEL_BLOB_PLACE_NONE};
        static unsigned char s_kernel_blob[EMBED_SIZEOF(KernelBlobHead) + EMBED_SIZEOF(s_kernel_text)];
        const embed_word code = (embed_word)s_kernel_places * KHW_INSTRUCTION;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_kernel_blob, .src = &head, .bytes = EMBED_SIZEOF(head));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_kernel_blob + EMBED_SIZEOF(head), .src = s_kernel_text,
                   .bytes = code);
        const QryShared *const run = qry_member_run();
        const int appended = (run != EMBED_NULL) &&
                             (qry_member_append(answers, s_kernel_blob, EMBED_SIZEOF(head) + code, QRY_ORDINARY) != 0);
        return appended ? 0 : 1;
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = mode, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "assemble",
                   .ci = EMBED_FALSE))
    {
        // the texts the protocol passed as `answers`, assembled against the machine file and passed back
        return khw_texts_assembled(path, answers) ? 0 : 1;
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = mode, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "writings",
                   .ci = EMBED_FALSE))
    {
        // each form of the machine file the protocol's search puts, one row a form, appended as `answers`
        return khw_writings_appended(path, answers) ? 0 : 1;
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = mode, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "krs",
                   .ci = EMBED_FALSE))
    {
        // each form of the machine file that answered a relation, one row a form (forms_blob.h), appended for the
        // protocol as `answers`
        if (!sass_machine_read(&s_machine, path))
        {
            return 1;
        }
        static FormsBlobRow s_rows[SASS_MACHINE_FORMS];
        unsigned int written = 0u;
        for (unsigned int at = 0u; at < s_machine.forms; at += 1u)
        {
            const SassForm *const form = &s_machine.form[at];
            FormsBlobRow *const row = &s_rows[written];
            EMBED_CALL(memor.set, MemoriaCfg, .dst = row, .bytes = EMBED_SIZEOF(*row), .val = 0);
            const embed_word relation =
                EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = form->relation, .cap = PLATFORM_TEXT_TO_TERMINATOR);
            if ((relation == 0u) || (relation >= EMBED_SIZEOF(row->relation)) ||
                !sass_text_placed(form, row->text, EMBED_SIZEOF(row->text)))
            {
                continue;
            }
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = row->relation, .src = form->relation, .bytes = relation);
            row->signed_read = (form->signed_read != 0) ? 1u : 0u;
            row->low = form->low;
            row->high = form->high;
            written += 1u;
        }
        const unsigned long long bytes = (unsigned long long)written * EMBED_SIZEOF(FormsBlobRow);
        const QryShared *const run = qry_member_run();
        const int appended = (run != EMBED_NULL) && (qry_member_append(answers, s_rows, bytes, QRY_ORDINARY) != 0);
        return appended ? 0 : 1;
    }
    if (!khw_pieces_read(mnemonics))
    {
        return 1;
    }
    // The vendor's instruction set for the part, read once, as cubin_safe/constant.c reads it. It gives the qualifiers
    // of a frame form and of a wide frame form. Where the tables pass did not pull it, no form takes them. A text
    // that the reader refuses gives none, and the writer writes the line that passed a bound
    {
        static TablesSet s_tables;
        char named[256];
        {
            VerbaLinea buffer_line = mmgr_line_over(named, EMBED_SIZEOF(named));
            mmgr_line_put(&buffer_line, "build/vendor/nvidia/tables/");
            mmgr_line_put(&buffer_line, part);
            mmgr_line_put(&buffer_line, "_instructions.txt");
            (void)mmgr_line_finish(&buffer_line);
        }
        // the name is a path from the top of the tree, and the run reads a file at the path under its top
        char tables[512];
        const unsigned char *text = EMBED_NULL;
        unsigned long long size = 0ULL;
        if (!qry_member_top_path(named, tables, EMBED_SIZEOF(tables)) || !qry_member_file_blob(tables, &text, &size))
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  orior_khw_machine_write: ");
            mmgr_line_put(output_line, named);
            mmgr_line_put(output_line, " could not be read");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        // a file that the process holds in one cell has a size that an embed_word counts
        else if (!tables_set_read(&s_tables, text, (embed_word)size))
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  orior_khw_machine_write: ");
            mmgr_line_put(output_line, named);
            mmgr_line_put(output_line, ": ");
            mmgr_line_put(output_line, s_tables.refused);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        else
        {
            khw_tables_set(&s_tables);
        }
    }
    // the guard field, as the .ksc of the part beside the machine file names it. A predicate run inside it prints as
    // the guard. A predicate run outside it prints as an operand
    {
        char ksc[1024];
        unsigned int guard_first = 0u;
        unsigned int guard_bits = 0u;
        if (khw_ksc_path(path, ksc, EMBED_SIZEOF(ksc)) && khw_guard_field_read(ksc, &guard_first, &guard_bits))
        {
            khw_guard_field_set(guard_first, guard_bits);
        }
    }
    const int gate = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = mode, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                .other = "gate", .ci = EMBED_FALSE);
    const int costs = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = mode, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                 .other = "costs", .ci = EMBED_FALSE);
    if (!gate && !costs &&
        (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = mode, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "final",
                     .ci = EMBED_FALSE)))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  orior_khw_machine_write: ");
            mmgr_line_put(output_line, mode);
            mmgr_line_put(output_line, " is no mode this writes");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }
    // In `gate`, the wide arrangement of the kernel, read before the machine begins (khw_gate_wide_read)
    char gate_ksc[1024];
    KhwWide wide;
    const int wide_read =
        gate && khw_ksc_path(path, gate_ksc, EMBED_SIZEOF(gate_ksc)) && khw_gate_wide_read(gate_ksc, part, &wide);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_machine, .bytes = EMBED_SIZEOF(s_machine), .val = 0);
    {
        VerbaLinea buffer_line = mmgr_line_over(s_machine.part, EMBED_SIZEOF(s_machine.part));
        mmgr_line_put(&buffer_line, part);
        (void)mmgr_line_finish(&buffer_line);
    }
    // In `final`, the machine begins from the forms of the machine file as the pass found it. The learn appends that
    // file to the run as KHW_FOUND_NAME. Where the pass found no machine file, the run holds no such blob, and the
    // machine begins with no form
    if (!gate && !costs)
    {
        const unsigned char *found = EMBED_NULL;
        unsigned long long found_size = 0ULL;
        if (!qry_member_blob(KHW_FOUND_NAME, &found, &found_size, EMBED_NULL))
        {
            found = EMBED_NULL;
            found_size = 0ULL;
        }
        if (!khw_machine_begun(&s_machine, found, found_size, part))
        {
            return 1;
        }
        // the found forms that the pass asked again and lets go. Where the run holds no such blob, none goes
        const unsigned char *left = EMBED_NULL;
        unsigned long long left_size = 0ULL;
        if (qry_member_blob(KHW_LEFT_NAME, &left, &left_size, EMBED_NULL))
        {
            (void)khw_machine_left(&s_machine, left, left_size);
        }
    }
    // the kernel's places, one form a place, where the gate reads questions against them
    unsigned int kernel_forms = 0u;
    if (gate || costs)
    {
        if (!khw_kernel_read(layout))
        {
            return 1;
        }
        kernel_forms = khw_kernel_forms_store();
        kernel_forms +=
            wide_read ? khw_kernel_wide_store(&wide, khw_opening_read(gate_ksc), khw_probe_place_read(gate_ksc)) : 0u;
    }
    // the forms that the part answered for, each named from the table of the vendor. They come after the places of the
    // kernel, where the file stores those
    static KhwForm s_form[SASS_MACHINE_FORMS];
    unsigned int forms = 0u;
    unsigned int named = 0u;
    if (!gate)
    {
        forms = khw_answers_read(answers, s_form, SASS_MACHINE_FORMS);
        for (unsigned int at = 0u; at < forms; at += 1u)
        {
            char text[SASS_MACHINE_TEXT];
            khw_text_composed(&s_form[at], text, EMBED_SIZEOF(text));
            if (text[0] == '\0')
            {
                continue;
            }
            if (!khw_form_store(&s_machine, &s_form[at], text))
            {
                {
                    VerbaLinea *const output_line = platform_line_out();
                    mmgr_line_put(output_line, "  orior_khw_machine_write: ");
                    mmgr_line_put(output_line, path);
                    mmgr_line_put(output_line, " contains no more forms");
                    mmgr_line_ch(output_line, '\n');
                    platform_line_out_ended();
                }
                return 1;
            }
            named += 1u;
        }
    }
    if (!sass_machine_write(&s_machine, path))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  orior_khw_machine_write: ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " could not be written");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 1;
    }
    if (gate)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  the kernel's places: ");
            mmgr_line_decimal(output_line, kernel_forms, 1u);
            mmgr_line_put(output_line, " forms the gate reads a question against");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    if (costs)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  the kernel's places, ");
            mmgr_line_decimal(output_line, kernel_forms, 1u);
            mmgr_line_put(output_line, " forms, and ");
            mmgr_line_decimal(output_line, named, 1u);
            mmgr_line_put(output_line, " of the ");
            mmgr_line_decimal(output_line, forms, 1u);
            mmgr_line_put(output_line, " forms the part answered for named by the vendor's table: what the gate reads "
                                       "a costs question against, written to ");
            mmgr_line_put(output_line, path);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  orior_khw_machine_write: ");
        mmgr_line_decimal(output_line, named, 1u);
        mmgr_line_put(output_line, " of the ");
        mmgr_line_decimal(output_line, forms, 1u);
        mmgr_line_put(output_line, " forms the part answered for named by the vendor's table and written to ");
        mmgr_line_put(output_line, path);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 0;
}

// The pieces. It reads a run and the pieces of the listing of the vendor. It gives what a read contains, and
// the reading and name of a piece. It composes the name of a form, and it begins the machine and takes forms out of it

// one piece of a name as the vendor's table gives it
typedef struct
{
    char type[KHW_PIECE];
    char piece[KHW_PIECE];
    char reads[KHW_READS];
} KhwPiece;

static KhwPiece s_piece[KHW_PIECES];
static unsigned int s_pieces;

// the vendor's instruction set, as khw_tables_set gives it. It is EMBED_NULL where the writer has none
static const TablesSet *s_tables;

unsigned long long khw_bits_read(unsigned long long low, unsigned long long high, unsigned int first, unsigned int last)
{
    unsigned long long value = 0ULL;
    for (unsigned int bit = first; bit <= last; bit += 1u)
    {
        const unsigned long long word = (bit < 64u) ? low : high;
        value |= ((word >> (bit % 64u)) & 1ULL) << (bit - first);
    }
    return value;
}

// the pieces of the vendor's table at `path`, into s_piece. 1, or 0 with the reason printed
int khw_pieces_read(const char *path)
{
    PlatformFile *const file = platform_file_open(path, "rb");
    if (file == EMBED_NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  orior_khw_machine_write: ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " could not be read");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    char line[1024];
    while (platform_file_text_read(line, EMBED_SIZEOF(line), file) != EMBED_NULL)
    {
        line[EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "\r\n")] = '\0';
        if ((line[0] == '#') || (line[0] == '\0') || (s_pieces == KHW_PIECES))
        {
            continue;
        }
        // each tab reached through the line itself, which the loop writes
        const char *const piece_found =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\t');
        const char *const reads_found = (piece_found != EMBED_NULL)
                                            ? EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = piece_found + 1,
                                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\t')
                                            : EMBED_NULL;
        if (reads_found == EMBED_NULL)
        {
            continue;
        }
        char *const piece = &line[piece_found - line];
        char *const reads = &line[reads_found - line];
        *piece = '\0';
        *reads = '\0';
        const char *const gloss_found =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = reads + 1, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\t');
        char *const gloss = (gloss_found != EMBED_NULL) ? &line[gloss_found - line] : EMBED_NULL;
        if (gloss != EMBED_NULL)
        {
            *gloss = '\0';
        }
        {
            VerbaLinea buffer_line = mmgr_line_over(s_piece[s_pieces].type, EMBED_SIZEOF(s_piece[s_pieces].type));
            mmgr_line_put_max(&buffer_line, line, (embed_word)((int)(KHW_PIECE - 1u)));
            (void)mmgr_line_finish(&buffer_line);
        }
        {
            VerbaLinea buffer_line = mmgr_line_over(s_piece[s_pieces].piece, EMBED_SIZEOF(s_piece[s_pieces].piece));
            mmgr_line_put_max(&buffer_line, piece + 1, (embed_word)((int)(KHW_PIECE - 1u)));
            (void)mmgr_line_finish(&buffer_line);
        }
        {
            VerbaLinea buffer_line = mmgr_line_over(s_piece[s_pieces].reads, EMBED_SIZEOF(s_piece[s_pieces].reads));
            mmgr_line_put_max(&buffer_line, reads + 1, (embed_word)((int)(KHW_READS - 1u)));
            (void)mmgr_line_finish(&buffer_line);
        }
        s_pieces += 1u;
    }
    platform_file_close(file);
    if (s_pieces == 0u)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  orior_khw_machine_write: ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " contains no piece of a name");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    return 1;
}

// 1 where the reads of `piece` contain `word` whole, and not as part of a longer one
static int khw_reads_contain(const KhwPiece *piece, const char *word)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = word, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const char *at = piece->reads;
    while ((at = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = word,
                            .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE)) != EMBED_NULL)
    {
        const int before = (at == piece->reads) || (*(at - 1) == ' ');
        const int after = (at[length] == '\0') || (at[length] == ' ');
        if (before && after)
        {
            return 1;
        }
        at += length;
    }
    return 0;
}

// the piece of type `type` whose reads contain `word`, or EMBED_NULL where the table gives none
const char *khw_piece_reading(const char *type, const char *word)
{
    for (unsigned int at = 0u; at < s_pieces; at += 1u)
    {
        if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_piece[at].type, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = type, .ci = EMBED_FALSE)) &&
            khw_reads_contain(&s_piece[at], word))
        {
            return s_piece[at].piece;
        }
    }
    return EMBED_NULL;
}

// the piece of type `type` whose own text is `text`, or EMBED_NULL where the table gives none
static const char *khw_piece_named(const char *type, const char *text)
{
    for (unsigned int at = 0u; at < s_pieces; at += 1u)
    {
        if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_piece[at].type, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = type, .ci = EMBED_FALSE)) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_piece[at].piece, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = text, .ci = EMBED_FALSE)))
        {
            return s_piece[at].piece;
        }
    }
    return EMBED_NULL;
}

// The name of a form that the part answered `form` of, made from the pieces of the table of the vendor, into
// `written`, which has room for `room`. In order:
//   - the type of value in the cases: the piece whose reads hold the relation, none where no type row reads it.
//   - the answered relation.
//   - how many sources the fields found.
//   - the test of a comparison.
//   - each qualifier whose reads hold the relation, in the order of the table.
//   - the qualifier that the answers read a word into, where a case of the relation reads two ways.
//   - the join of a flag to another.
//   - the qualifiers that the vendor's instruction set gives the encoding, where the `qualified` row reads the
//   relation.
void khw_name_composed(const KhwForm *form, char *written, embed_word room)
{
    const char *const type = khw_piece_reading("type", form->relation);
    const char *const operation = khw_piece_reading("operation", form->relation);
    written[0] = '\0';
    if (operation == EMBED_NULL)
    {
        return;
    }
    embed_word at = 0u;
    VerbaLinea formed_line_1 = mmgr_line_over(&written[at], room - at);
    mmgr_line_put(&formed_line_1, (type != EMBED_NULL) ? type : "");
    mmgr_line_put(&formed_line_1, operation);
    (void)mmgr_line_finish(&formed_line_1);
    at += (embed_word)(int)formed_line_1.at;
    // the count of sources the part answered fields for, written where the table contains that count for this relation
    char sources[KHW_PIECE];
    {
        VerbaLinea buffer_line = mmgr_line_over(sources, EMBED_SIZEOF(sources));
        mmgr_line_decimal(&buffer_line, (form->runs > 0u) ? (form->runs - 1u) : 0u, 1u);
        (void)mmgr_line_finish(&buffer_line);
    }
    for (unsigned int piece = 0u; piece < s_pieces; piece += 1u)
    {
        if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_piece[piece].type, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "count", .ci = EMBED_FALSE)) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_piece[piece].piece, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = sources, .ci = EMBED_FALSE)) &&
            khw_reads_contain(&s_piece[piece], form->relation))
        {
            VerbaLinea formed_line_2 = mmgr_line_over(&written[at], room - at);
            mmgr_line_put(&formed_line_2, sources);
            (void)mmgr_line_finish(&formed_line_2);
            at += (embed_word)(int)formed_line_2.at;
            break;
        }
    }
    // a test form carries the test that the relation reads. Then comes only the qualifier of the unsigned read, because
    // the vendor writes a signed comparison with no qualifier. Then comes the join of its flag to another
    const char *const test = khw_piece_reading("test", form->relation);
    if (test != EMBED_NULL)
    {
        VerbaLinea formed_line_3 = mmgr_line_over(&written[at], room - at);
        mmgr_line_put(&formed_line_3, ".");
        mmgr_line_put(&formed_line_3, test);
        (void)mmgr_line_finish(&formed_line_3);
        at += (embed_word)(int)formed_line_3.at;
    }
    // a qualifier whose reads hold the relation comes next, each one in the order of the table
    for (unsigned int piece = 0u; piece < s_pieces; piece += 1u)
    {
        if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_piece[piece].type, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "qualifier", .ci = EMBED_FALSE)) &&
            khw_reads_contain(&s_piece[piece], form->relation))
        {
            VerbaLinea formed_line_6 = mmgr_line_over(&written[at], room - at);
            mmgr_line_put(&formed_line_6, ".");
            mmgr_line_put(&formed_line_6, s_piece[piece].piece);
            (void)mmgr_line_finish(&formed_line_6);
            at += (embed_word)(int)formed_line_6.at;
        }
    }
    if ((form->signedness_queried != 0) && ((test == EMBED_NULL) || (form->signed_read == 0)))
    {
        const char *const read_as =
            khw_piece_named("qualifier", (form->signed_read != 0) ? KHW_PIECE_SIGNED : KHW_PIECE_UNSIGNED);
        if (read_as != EMBED_NULL)
        {
            VerbaLinea formed_line_4 = mmgr_line_over(&written[at], room - at);
            mmgr_line_put(&formed_line_4, ".");
            mmgr_line_put(&formed_line_4, read_as);
            (void)mmgr_line_finish(&formed_line_4);
            at += (embed_word)(int)formed_line_4.at;
        }
    }
    const char *const join = khw_piece_reading("join", form->relation);
    if (join != EMBED_NULL)
    {
        VerbaLinea formed_line_5 = mmgr_line_over(&written[at], room - at);
        mmgr_line_put(&formed_line_5, ".");
        mmgr_line_put(&formed_line_5, join);
        (void)mmgr_line_finish(&formed_line_5);
        at += (embed_word)(int)formed_line_5.at;
    }
    // the qualifiers that the vendor's instruction set gives the encoding, where the `qualified` row reads the relation
    const TablesClass *const class_ =
        ((s_tables != EMBED_NULL) && (khw_piece_reading("qualified", form->relation) != EMBED_NULL))
            ? tables_class_of(s_tables, form->low, form->high)
            : EMBED_NULL;
    if ((class_ != EMBED_NULL) && (at < room))
    {
        (void)tables_class_qualified(s_tables, class_, form->low, form->high, &written[at], room - at);
    }
}

void khw_tables_set(const struct TablesSetTag *tables)
{
    s_tables = tables;
}

int khw_machine_begun(SassMachine *machine, const unsigned char *found, unsigned long long size, const char *part)
{
    if (found == EMBED_NULL)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = machine, .bytes = EMBED_SIZEOF(*machine), .val = 0);
    }
    else if (!sass_machine_bytes_read(machine, found, size, KHW_FOUND_NAME))
    {
        return 0;
    }
    // the part of the pass names the machine, and the field cuts a longer name to what it fits
    {
        VerbaLinea buffer_line = mmgr_line_over(machine->part, EMBED_SIZEOF(machine->part));
        mmgr_line_put_max(&buffer_line, part, (embed_word)((int)(EMBED_SIZEOF(machine->part) - 1u)));
        (void)mmgr_line_finish(&buffer_line);
    }
    return 1;
}

unsigned int khw_machine_left(SassMachine *machine, const unsigned char *left, unsigned long long size)
{
    unsigned int taken_out = 0u;
    unsigned long long at = 0ULL;
    char line[256];
    while (line_read(left, size, &at, line, EMBED_SIZEOF(line)))
    {
        char relation[SASS_MACHINE_TOKEN];
        unsigned long long low = 0ULL;
        unsigned long long high = 0ULL;
        const char *words = line;
        if (line_word(&words, relation, EMBED_SIZEOF(relation)) && line_number(&words, 1, &low) &&
            line_number(&words, 1, &high))
        {
            taken_out += (unsigned int)sass_machine_form_left(machine, low, high, relation);
        }
    }
    return taken_out;
}

// The kernel: its code read, its forms stored, the runs and the answers read, and the listing given

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
static inline int kernel_text_order(const char *left, const char *right, embed_word cap)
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

// the kernel, read out of the container in the layout at `path`. That is the bytes of the container, the part where it
// enters, the registers that a thread of it uses, and its code. The result is 1, or 0 with the reason printed
int khw_kernel_read(const char *path)
{
    s_pattern_size = cubin_pattern_read(path, s_pattern, EMBED_SIZEOF(s_pattern), s_kernel, EMBED_SIZEOF(s_kernel));
    if (s_pattern_size == 0ULL)
    {
        return 0;
    }
    unsigned long long offsets[KHW_PLACES];
    unsigned long long sizes[KHW_PLACES];
    const unsigned int sections = cubin_code_sections(s_pattern, s_pattern_size, offsets, sizes, KHW_PLACES);
    if (sections == 0u)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  orior_khw_machine_write: the container at ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " contains no code the kernel is read from");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    if ((sizes[0] == 0ULL) || ((sizes[0] % KHW_INSTRUCTION) != 0ULL) ||
        (sizes[0] > (unsigned long long)EMBED_SIZEOF(s_kernel_text)))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  orior_khw_machine_write: the kernel is ");
            mmgr_line_decimal(output_line, sizes[0], 1u);
            mmgr_line_put(output_line, " bytes, which is no whole count of places");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_kernel_text, .src = &s_pattern[offsets[0]],
               .bytes = (embed_word)sizes[0]);
    s_kernel_places = (unsigned int)(sizes[0] / KHW_INSTRUCTION);
    s_registers = cubin_registers_read(s_pattern, s_pattern_size, s_kernel);
    if (s_registers == 0u)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line,
                          "  orior_khw_machine_write: the container reports how many registers no thread of ");
            mmgr_line_put(output_line, s_kernel);
            mmgr_line_put(output_line, " uses");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    return 1;
}

// Each place of the kernel, stored in the machine as a form. The gate then reads a question against what the part ran
// before (cubin_safe.h, its rules 2 and 3).
// A place that the container records as an end carries the name of the table for the end of the thread. The gate
// reads it to find where the code stops.
//
// Each other place carries its own encoding whole. The gate then stores it as the system wrote it, until the part names
// it. The result is the count stored
static unsigned int khw_kernel_forms_store(void)
{
    unsigned int exits[KHW_EXITS];
    const unsigned int endings = cubin_exits_read(s_pattern, s_pattern_size, s_kernel, exits, KHW_EXITS);
    const char *const ends = khw_piece_reading("operation", "control_coherence");
    unsigned int stored_count = 0u;
    for (unsigned int place = 0u; place < s_kernel_places; place += 1u)
    {
        const unsigned long long low = EMBED_CALL(
            parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[place * KHW_INSTRUCTION], .width = MMGR_ENDIAN_64);
        const unsigned long long high =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[place * KHW_INSTRUCTION] + 8u,
                       .width = MMGR_ENDIAN_64);
        int ending = 0;
        for (unsigned int at = 0u; at < endings; at += 1u)
        {
            ending = ending || (exits[at] == (place * KHW_INSTRUCTION));
        }
        char text[KHW_NAME];
        if ((ending != 0) && (ends != EMBED_NULL))
        {
            VerbaLinea buffer_line = mmgr_line_over(text, EMBED_SIZEOF(text));
            mmgr_line_put(&buffer_line, ends);
            (void)mmgr_line_finish(&buffer_line);
        }
        else
        {
            VerbaLinea buffer_line = mmgr_line_over(text, EMBED_SIZEOF(text));
            mmgr_line_put(&buffer_line, "0x");
            mmgr_line_hex(&buffer_line, low, 16u);
            mmgr_line_hex(&buffer_line, high, 16u);
            (void)mmgr_line_finish(&buffer_line);
        }
        SassForm *taken = EMBED_NULL;
        const int took = sass_machine_take(&s_machine, text, low, high, &taken);
        // the code stores an end whose encoding differs from the one under its name whole beside it. The gate then
        // stores each end as the system wrote it
        if (took && (taken != EMBED_NULL) && ((taken->low != low) || (taken->high != high)) &&
            (s_machine.forms < SASS_MACHINE_FORMS))
        {
            s_machine.form[s_machine.forms] = *taken;
            s_machine.form[s_machine.forms].low = low;
            s_machine.form[s_machine.forms].high = high;
            s_machine.forms += 1u;
        }
        stored_count += took ? 1u : 0u;
    }
    return stored_count;
}

// the bits `first` to `last` of the instruction that `low` and `high` make, set to `value`
static void kernel_run_write(unsigned long long *low, unsigned long long *high, unsigned int first, unsigned int last,
                             unsigned long long value)
{
    for (unsigned int bit = first; bit <= last; bit += 1u)
    {
        unsigned long long *const word = (bit < 64u) ? low : high;
        const unsigned long long one = (value >> (bit - first)) & 1ULL;
        *word = (*word & ~(1ULL << (bit % 64u))) | (one << (bit % 64u));
    }
}

// The run at the tuple place `place` of the first form of `found` whose relation is `relation`. The encoding of the
// form goes into `low`, and the first and last bit of the run into `first` and `last`. The result is 1, or 0 where no
// form of that relation has an untied run at that place
static int kernel_frame_run(const SassMachine *found, const char *relation, unsigned int place, unsigned long long *low,
                            unsigned int *first, unsigned int *last)
{
    for (unsigned int at = 0u; at < found->forms; at += 1u)
    {
        const SassForm *const form = &found->form[at];
        if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = form->relation, .cap = EMBED_SIZEOF(form->relation),
                        .other = relation, .ci = EMBED_FALSE))
        {
            continue;
        }
        for (unsigned int run = 0u; run < form->runs; run += 1u)
        {
            if ((form->run[run].place == place) && !form->run[run].tied)
            {
                *low = form->low;
                *first = form->run[run].first;
                *last = form->run[run].last;
                return 1;
            }
        }
    }
    return 0;
}

int khw_wide_runs_read(const SassMachine *found, KhwWide *wide)
{
    unsigned long long store_low = 0ULL;
    return kernel_frame_run(found, "frame.load", KERNEL_BLOB_LOAD_DESTINATION, &wide->load_low, &wide->load_first,
                            &wide->load_last) &&
           kernel_frame_run(found, "frame.store", KERNEL_BLOB_STORE_REGISTER, &store_low, &wide->store_first,
                            &wide->store_last);
}

// The encoding `low` and `high`, stored in s_machine whole under the text of its encoding. That is how
// khw_kernel_forms_store stores a place. The result is 1 where it went in, and 0 where the machine is full
static unsigned int kernel_place_store(unsigned long long low, unsigned long long high)
{
    char text[KHW_NAME];
    {
        VerbaLinea buffer_line = mmgr_line_over(text, EMBED_SIZEOF(text));
        mmgr_line_put(&buffer_line, "0x");
        mmgr_line_hex(&buffer_line, low, 16u);
        mmgr_line_hex(&buffer_line, high, 16u);
        (void)mmgr_line_finish(&buffer_line);
    }
    SassForm *taken = EMBED_NULL;
    return sass_machine_take(&s_machine, text, low, high, &taken) ? 1u : 0u;
}

unsigned int khw_kernel_wide_store(const KhwWide *wide, unsigned int from, unsigned int probe)
{
    if ((probe >= s_kernel_places) || ((probe + 1u) >= s_kernel_places))
    {
        return 0u;
    }
    const unsigned long long key = (1ULL << KHW_KEY_BITS) - 1ULL;
    unsigned int stored = 0u;
    for (unsigned int place = from; place < probe; place += 1u)
    {
        unsigned long long low = EMBED_CALL(parva_extremitas.rd, EndianCfg,
                                            .src = &s_kernel_text[place * KHW_INSTRUCTION], .width = MMGR_ENDIAN_64);
        unsigned long long high =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[place * KHW_INSTRUCTION] + 8u,
                       .width = MMGR_ENDIAN_64);
        if (((low ^ wide->load_low) & key) == 0ULL)
        {
            kernel_run_write(&low, &high, wide->load_first, wide->load_last, KERNEL_BLOB_WIDE_REGISTER);
            stored += kernel_place_store(low, high);
            break;
        }
    }
    unsigned long long low = EMBED_CALL(parva_extremitas.rd, EndianCfg,
                                        .src = &s_kernel_text[(probe + 1u) * KHW_INSTRUCTION], .width = MMGR_ENDIAN_64);
    unsigned long long high =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[(probe + 1u) * KHW_INSTRUCTION] + 8u,
                   .width = MMGR_ENDIAN_64);
    kernel_run_write(&low, &high, wide->store_first, wide->store_last, KERNEL_BLOB_WIDE_REGISTER);
    stored += kernel_place_store(low, high);
    return stored;
}

// the runs of `answered_form` read from `text`, `answered_form->runs` of them:
//   - three words a run: its first bit, its last, and its place with the character of its type after it, a register
//     where none.
//   - or two words, its first bit and its last, where the line holds no place. Each run then holds none.
//
// The result is 1, or 0 where the words are neither
static int khw_runs_read(KhwForm *answered_form, const char *text)
{
    unsigned int words = 0u;
    for (const char *at = text; *at != '\0';)
    {
        at +=
            EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t\r\n");
        const embed_word length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at,
                                             .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t\r\n");
        words += (length != 0u) ? 1u : 0u;
        at += length;
    }
    const unsigned int each =
        (words == (3u * answered_form->runs)) ? 3u : ((words == (2u * answered_form->runs)) ? 2u : 0u);
    if (each == 0u)
    {
        return 0;
    }
    const char *rest = text;
    for (unsigned int run = 0u; run < answered_form->runs; run += 1u)
    {
        char place[16];
        answered_form->place[run] = SASS_RUN_NO_PLACE;
        answered_form->type[run] = KHW_TYPE_REGISTER;
        if (each == 2u)
        {
            if (!line_unsigned(&rest, &answered_form->first[run]) || !line_unsigned(&rest, &answered_form->last[run]))
            {
                return 0;
            }
        }
        else
        {
            if (!line_unsigned(&rest, &answered_form->first[run]) || !line_unsigned(&rest, &answered_form->last[run]) ||
                !line_word(&rest, place, EMBED_SIZEOF(place)))
            {
                return 0;
            }
            // the none mark, with its type's character after it where the run is no register's, or the place with its
            // character after it. The character's place among the four is its type, and no character is a register's
            const char *end = EMBED_NULL;
            const int none =
                (kernel_text_order(place, SASS_RUN_NO_PLACE_TEXT,
                                   (embed_word)(EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = SASS_RUN_NO_PLACE_TEXT,
                                                           .cap = PLATFORM_TEXT_TO_TERMINATOR))) == 0);
            answered_form->place[run] = none ? SASS_RUN_NO_PLACE
                                             : (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg,
                                                                        .src = place, .end = &end, .base = 10);
            end = none ? (place + EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = SASS_RUN_NO_PLACE_TEXT,
                                             .cap = PLATFORM_TEXT_TO_TERMINATOR))
                       : end;
            // Explicit cast reads the character as the byte that the search takes
            const char *const character = ((end != EMBED_NULL) && (*end != '\0'))
                                              ? EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = KHW_TYPE_CHARACTERS,
                                                           .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = (embed_u8)*end)
                                              : EMBED_NULL;
            answered_form->type[run] =
                (character != EMBED_NULL) ? (unsigned int)(character - KHW_TYPE_CHARACTERS) : KHW_TYPE_REGISTER;
        }
    }
    return 1;
}

// the forms that the protocol answered for, read from `answers` into `form`, as many as `room` has room for. That is
// the latest blob of that name in the run (qry_member.h). The result is the count read, 0 where no writer of a run runs
// or the run holds none
static unsigned int khw_answers_read(const char *answers, KhwForm *form, unsigned int room)
{
    const QryShared *const run = qry_member_run();
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    if (run == EMBED_NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  orior_khw_machine_write: no run's writer runs to read ");
            mmgr_line_put(output_line, answers);
            mmgr_line_put(output_line, " from");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0u;
    }
    if (!qry_member_blob(answers, &bytes, &size, EMBED_NULL))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  orior_khw_machine_write: the run's buffer contains no ");
            mmgr_line_put(output_line, answers);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0u;
    }
    char line[2048];
    unsigned int read = 0u;
    unsigned long long next = 0ULL;
    while ((next < size) && (read < room))
    {
        const unsigned char *const end = (const unsigned char *)EMBED_CALL(
            memor.chr, MemoriaCfg, .src = bytes + next, .bytes = (embed_word)(size - next), .val = '\n');
        const embed_word length = (end != EMBED_NULL) ? (embed_word)(end - (bytes + next)) : (embed_word)(size - next);
        {
            VerbaLinea buffer_line = mmgr_line_over(line, EMBED_SIZEOF(line));
            mmgr_line_put_max(&buffer_line, (const char *)(bytes + next), (embed_word)((int)length));
            (void)mmgr_line_finish(&buffer_line);
        }
        next += (unsigned long long)length + 1ULL;
        if ((line[0] == '#') || (line[0] == '\0') || (line[0] == '\r'))
        {
            continue;
        }
        KhwForm answered_form;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &answered_form, .bytes = EMBED_SIZEOF(answered_form), .val = 0);
        const char *runs_at = line;
        if (!line_word(&runs_at, answered_form.relation, EMBED_SIZEOF(answered_form.relation)) ||
            !line_signed(&runs_at, &answered_form.signed_read) ||
            !line_signed(&runs_at, &answered_form.signedness_queried) ||
            !line_number(&runs_at, 1, &answered_form.low) || !line_number(&runs_at, 1, &answered_form.high) ||
            !line_unsigned(&runs_at, &answered_form.runs))
        {
            continue;
        }
        if ((answered_form.runs > SASS_MACHINE_RUNS) || !khw_runs_read(&answered_form, runs_at))
        {
            continue;
        }
        form[read] = answered_form;
        read += 1u;
    }
    return read;
}

// The forms of the machine file that write a register from registers, predicates and numbers alone. Each
// goes to the protocol with its result, its register sources and its truth table as places

// the sign an operand carries back as its text, since the reader of the parts cuts it off
static const char *writings_mark(unsigned int mark)
{
    return (mark == SASS_MARK_NEGATE) ? "-" : (mark == SASS_MARK_INVERT) ? "~" : (mark == SASS_MARK_NOT) ? "!" : "";
}

// 1 where the protocol puts `form` in its search. The form writes its first operand, a register, and it neither
// transfers control nor waits. Every operand is a register, a predicate or a number, which reach no memory and no own
// state of the part. At least one operand past the first is a register, and at max WRITINGS_BLOB_SOURCES are
static int writings_form_fits(const SassForm *form)
{
    if ((form->operands < 2u) || (form->type[0] != SASS_OPERAND_REGISTER) ||
        sass_operation_control_or_wait(form->operation) ||
        EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = form->operation, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                   .other = "NOP", .ci = EMBED_FALSE))
    {
        return 0;
    }
    unsigned int sources = 0u;
    for (unsigned int at = 0u; at < form->operands; at += 1u)
    {
        const unsigned int type = form->type[at];
        if ((type != SASS_OPERAND_REGISTER) && (type != SASS_OPERAND_PREDICATE) && (type != SASS_OPERAND_IMMEDIATE))
        {
            return 0;
        }
        sources += ((at != 0u) && (type == SASS_OPERAND_REGISTER)) ? 1u : 0u;
    }
    return (sources != 0u) && (sources <= WRITINGS_BLOB_SOURCES);
}

// the operand of `form` that is a number whose field is eight bits wide, a truth table of three inputs. It is the
// count of operands where none is
static unsigned int writings_table(const SassForm *form)
{
    for (unsigned int operand = 1u; operand < form->operands; operand += 1u)
    {
        unsigned int width = 0u;
        for (unsigned int at = 0u; at < form->runs; at += 1u)
        {
            width += (form->run[at].operand == operand) ? (form->run[at].last - form->run[at].first + 1u) : 0u;
        }
        if ((form->type[operand] == SASS_OPERAND_IMMEDIATE) && (width == 8u))
        {
            return operand;
        }
    }
    return form->operands;
}

// `operand`, which begins with a register token, onto `line` with that token as the place `place`. The call drops a
// .hi, and keeps every other suffix
static void writings_placed(const char *operand, char place, VerbaLinea *line)
{
    embed_word length = 0u;
    if (operand[0] == 'R')
    {
        length = (operand[1] == 'Z') ? 2u
                                     : (1u + EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = operand + 1,
                                                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "0123456789"));
    }
    const char *const rest = operand + length;
    const embed_word rest_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = rest, .cap = PLATFORM_TEXT_TO_TERMINATOR) -
        (sass_high_half(operand) ? 3u : 0u);
    mmgr_line_ch(line, '{');
    mmgr_line_ch(line, place);
    mmgr_line_ch(line, '}');
    (void)mmgr_line_put_n(line, rest, rest_length);
}

// `form` as a row of the blob into `row`: its count of register sources and whether it holds a truth table. Then its
// text with each as a place. 1, or 0 where the form's text does not read as its operands or does not fit the row
static int writings_row(const SassForm *form, WritingsBlobRow *row)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = row, .bytes = EMBED_SIZEOF(*row), .val = 0);
    SassInstructionParts parts;
    sass_instruction_read(form->text, &parts);
    if (parts.operands != form->operands)
    {
        return 0;
    }
    const unsigned int table = writings_table(form);
    VerbaLinea line = mmgr_line_over(row->text, EMBED_SIZEOF(row->text));
    mmgr_line_put(&line, parts.operation);
    unsigned int sources = 0u;
    for (unsigned int operand = 0u; operand < parts.operands; operand += 1u)
    {
        mmgr_line_put(&line, (operand == 0u) ? " " : ", ");
        mmgr_line_put(&line, writings_mark(parts.mark[operand]));
        if (parts.type[operand] == SASS_OPERAND_REGISTER)
        {
            // a place is one character, and the sources are at max WRITINGS_BLOB_SOURCES
            const char place = (operand == 0u) ? WRITINGS_BLOB_RESULT : (char)(WRITINGS_BLOB_SOURCE + sources);
            sources += (operand != 0u) ? 1u : 0u;
            writings_placed(parts.operand[operand], place, &line);
        }
        else if (operand == table)
        {
            mmgr_line_ch(&line, '{');
            mmgr_line_ch(&line, WRITINGS_BLOB_TABLE);
            mmgr_line_ch(&line, '}');
        }
        else
        {
            mmgr_line_put(&line, parts.operand[operand]);
        }
    }
    const int fits = mmgr_line_ok(&line) != 0;
    (void)mmgr_line_finish(&line);
    row->sources = sources;
    row->table = (table < form->operands) ? 1u : 0u;
    return fits;
}

static int khw_writings_appended(const char *path, const char *answers)
{
    if (!sass_machine_read(&s_machine, path))
    {
        return 0;
    }
    static WritingsBlobRow s_rows[SASS_MACHINE_FORMS];
    unsigned int written = 0u;
    for (unsigned int at = 0u; at < s_machine.forms; at += 1u)
    {
        const SassForm *const form = &s_machine.form[at];
        if (writings_form_fits(form) && writings_row(form, &s_rows[written]))
        {
            written += 1u;
        }
    }
    const unsigned long long bytes = (unsigned long long)written * EMBED_SIZEOF(WritingsBlobRow);
    const QryShared *const run = qry_member_run();
    const int appended = (run != EMBED_NULL) && (qry_member_append(answers, s_rows, bytes, QRY_ORDINARY) != 0);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  orior_khw_machine_write: ");
        mmgr_line_decimal(output_line, written, 1u);
        mmgr_line_put(output_line, " of the ");
        mmgr_line_decimal(output_line, s_machine.forms, 1u);
        mmgr_line_put(output_line, " forms write a register from registers, predicates and numbers alone");
        mmgr_line_put(output_line, appended ? ", appended as " : ", not appended as ");
        mmgr_line_put(output_line, answers);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return appended;
}

// The texts the protocol passes, each assembled against the machine file with every stall safe, and passed
// back to the run

// what goes back to the run: the number of the call, the count of texts, and the count and code of each text. Then
// one text with its end. The call sizes each once
#define ASSEMBLED_BLOB_ROOM                                                                                            \
    (EMBED_SIZEOF(unsigned long long) + EMBED_SIZEOF(unsigned int) +                                                   \
     (ASSEMBLED_BLOB_TEXTS * (EMBED_SIZEOF(unsigned int) + (KHW_INSTRUCTION * ASSEMBLED_BLOB_MAX))))
static unsigned char s_assembled[ASSEMBLED_BLOB_ROOM];
static char s_text[ASSEMBLED_BLOB_TEXT_BYTES + 1u];
static char s_reason[QRY_NAME_MAX_LEN + 64u];

// `first` and then `second` appended to the run as ASSEMBLED_BLOB_REASON, the reason that the call did not assemble
// the texts: 0
static int khw_assembled_reason(const char *first, const char *second)
{
    const embed_word first_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = first, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const embed_word second_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = second, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if ((first_length + second_length) <= EMBED_SIZEOF(s_reason))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_reason, .src = first, .bytes = first_length);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_reason + first_length, .src = second, .bytes = second_length);
        qry_member_append(ASSEMBLED_BLOB_REASON, s_reason, first_length + second_length, QRY_ORDINARY);
    }
    return 0;
}

// The texts of the latest blob of `answers`, read where the run stores it. The blob has a first line `call <n>`, then
// each text, and a line that holds only a form feed ends each text. The call assembles each text against the machine
// file at `path` with every stall safe. It adds the result to the run as ASSEMBLED_BLOB_NAME: the number of the call
// and the count of texts, eight bytes and four. Then for each text, the count of its instructions in four bytes, 0
// where a line of it does not assemble. Then its code, sixteen bytes an instruction.
//
// The return is 1, or 0 with the reason added as ASSEMBLED_BLOB_REASON
int khw_texts_assembled(const char *path, const char *answers)
{
    const unsigned char *texts = EMBED_NULL;
    unsigned long long size = 0ULL;
    if (!qry_member_blob(answers, &texts, &size, EMBED_NULL))
    {
        return khw_assembled_reason("the run contains no ", answers);
    }
    if (!sass_machine_read(&s_machine, path))
    {
        return khw_assembled_reason(path, " is not read");
    }
    // the call's number, the digits after `call ` on the first line
    static const char s_call[] = "call ";
    unsigned long long from = EMBED_SIZEOF(s_call) - 1u;
    if ((size < from) ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = texts, .other = s_call, .bytes = (embed_word)from) != 0))
    {
        return khw_assembled_reason(answers, " names no call");
    }
    unsigned long long call = 0ULL;
    while ((from < size) && EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = texts[from]))
    {
        call = (call * 10ULL) + (unsigned long long)(texts[from] - '0');
        from += 1ULL;
    }
    if ((from >= size) || (texts[from] != '\n'))
    {
        return khw_assembled_reason(answers, " names no call");
    }
    from += 1ULL;
    unsigned int taken = 0u;
    embed_word written = EMBED_SIZEOF(call) + EMBED_SIZEOF(taken);
    while (from < size)
    {
        // the rest of the blob, which an embed_word counts as the blob fits the buffer
        const unsigned char *const end = (const unsigned char *)EMBED_CALL(
            memor.chr, MemoriaCfg, .src = texts + from, .bytes = (embed_word)(size - from), .val = '\f');
        const embed_word length = (end == EMBED_NULL) ? 0u : (embed_word)(end - (texts + from));
        if ((end == EMBED_NULL) || (taken == ASSEMBLED_BLOB_TEXTS) || (length > ASSEMBLED_BLOB_TEXT_BYTES))
        {
            return khw_assembled_reason(answers, " contains a text past the room to assemble it");
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_text, .src = texts + from, .bytes = length);
        s_text[length] = '\0';
        const unsigned int instructions = sass_assemble_lines(&s_machine, s_text, SASS_CONTROL_SAFE,
                                                              s_assembled + written + EMBED_SIZEOF(unsigned int),
                                                              KHW_INSTRUCTION * ASSEMBLED_BLOB_MAX);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_assembled + written, .src = &instructions,
                   .bytes = EMBED_SIZEOF(instructions));
        written += EMBED_SIZEOF(instructions) + ((embed_word)instructions * KHW_INSTRUCTION);
        taken += 1u;
        // past the form feed and the line's end after it
        from = (unsigned long long)(end - texts) + 2ULL;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_assembled, .src = &call, .bytes = EMBED_SIZEOF(call));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_assembled + EMBED_SIZEOF(call), .src = &taken,
               .bytes = EMBED_SIZEOF(taken));
    if (!qry_member_append(ASSEMBLED_BLOB_NAME, s_assembled, written, QRY_ORDINARY))
    {
        return khw_assembled_reason(ASSEMBLED_BLOB_NAME, " could not be appended to the run");
    }
    return 1;
}
