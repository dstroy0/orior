// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// khw_machine_write.c: the vendor's writer, which reads what the query protocol answered and writes the .khw the gate
// reads. The protocol queries and records the answers; this names them and positions them out in the vendor's own
// machine file (P14). It is a program the protocol runs through the interface, and nothing of it reaches back into the
// protocol.
//
//     orior_khw_machine_write <part> <path.khw> <layout> <mnemonics> <answers> <mode>
//
// Seven modes. `assemble` assembles the texts that the protocol passes, and passes them back (assembled.c).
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
// show as places, for the protocol to fill (writings.c).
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
#include "../../../src/cu/transpiler/vendor_bin_layouts/nvidia/tables/read.h"
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "khw_machine_write/khw_machine_write_internal.h"
#include "khw_machine_write/opening.h"
#include "memoria_operor/memoria_operor.h"

// the path of the .ksc of the part beside the machine file at `path`, into `ksc`, which has room for `room`. Its
// extension takes the place of the extension of the machine file. The result is 1, or 0 where it does not fit
static int khw_ksc_path(const char *path, char *ksc, size_t room)
{
    static const char s_extension[] = ".ksc";
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '.');
    const size_t stem = (dot != NULL)
                            ? (size_t)(dot - path)
                            : EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const size_t extension = (dot != NULL) ? sizeof(s_extension) : 1u;
    if ((stem + extension) > room)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = ksc, .src = path, .bytes = stem);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = ksc + stem, .src = (dot != NULL) ? s_extension : "", .bytes = extension);
    return 1;
}

// The wide arrangement of the kernel, as the teacher arranges it, into `wide`. The runs come from the frame forms of
// the machine file as the pass found it, the blob KHW_FOUND_NAME of the run. Each run then widens to the field of the
// .ksc at `ksc` that covers it. The call reads the found machine into s_machine, and the caller begins s_machine again
// after it. The result is 1, or 0 where the run holds no such forms or no field covers a run
static int khw_gate_wide_read(const char *ksc, const char *part, KhwWide *wide)
{
    const unsigned char *found = NULL;
    unsigned long long found_size = 0ULL;
    unsigned int load_bits = 0u;
    unsigned int store_bits = 0u;
    if (!qry_member_blob(KHW_FOUND_NAME, &found, &found_size, NULL) ||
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
        if (!khw_kernel_read(layout) || !khw_ksc_path(path, ksc, sizeof(ksc)))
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
        static unsigned char s_kernel_blob[sizeof(KernelBlobHead) + sizeof(s_kernel_text)];
        const size_t code = (size_t)s_kernel_places * KHW_INSTRUCTION;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_kernel_blob, .src = &head, .bytes = sizeof(head));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_kernel_blob + sizeof(head), .src = s_kernel_text, .bytes = code);
        const QryShared *const run = qry_member_run();
        const int appended =
            (run != NULL) && (qry_member_append(answers, s_kernel_blob, sizeof(head) + code, QRY_ORDINARY) != 0);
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
            EMBED_CALL(memor.set, MemoriaCfg, .dst = row, .bytes = sizeof(*row), .val = 0);
            const size_t relation =
                EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = form->relation, .cap = PLATFORM_TEXT_TO_TERMINATOR);
            if ((relation == 0u) || (relation >= sizeof(row->relation)) ||
                !sass_text_placed(form, row->text, sizeof(row->text)))
            {
                continue;
            }
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = row->relation, .src = form->relation, .bytes = relation);
            row->signed_read = (form->signed_read != 0) ? 1u : 0u;
            row->low = form->low;
            row->high = form->high;
            written += 1u;
        }
        const unsigned long long bytes = (unsigned long long)written * sizeof(FormsBlobRow);
        const QryShared *const run = qry_member_run();
        const int appended = (run != NULL) && (qry_member_append(answers, s_rows, bytes, QRY_ORDINARY) != 0);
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
            VerbaLinea buffer_line = mmgr_line_over(named, sizeof(named));
            mmgr_line_put(&buffer_line, "build/vendor/nvidia/tables/");
            mmgr_line_put(&buffer_line, part);
            mmgr_line_put(&buffer_line, "_instructions.txt");
            (void)mmgr_line_finish(&buffer_line);
        }
        // the name is a path from the top of the tree, and the run reads a file at the path under its top
        char tables[512];
        const unsigned char *text = NULL;
        unsigned long long size = 0ULL;
        if (!qry_member_top_path(named, tables, sizeof(tables)) || !qry_member_file_blob(tables, &text, &size))
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  orior_khw_machine_write: ");
            mmgr_line_put(output_line, named);
            mmgr_line_put(output_line, " could not be read");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        // a file that the process holds in one cell has a size that a size_t counts
        else if (!tables_set_read(&s_tables, text, (size_t)size))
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
        if (khw_ksc_path(path, ksc, sizeof(ksc)) && khw_guard_field_read(ksc, &guard_first, &guard_bits))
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
        gate && khw_ksc_path(path, gate_ksc, sizeof(gate_ksc)) && khw_gate_wide_read(gate_ksc, part, &wide);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_machine, .bytes = sizeof(s_machine), .val = 0);
    {
        VerbaLinea buffer_line = mmgr_line_over(s_machine.part, sizeof(s_machine.part));
        mmgr_line_put(&buffer_line, part);
        (void)mmgr_line_finish(&buffer_line);
    }
    // In `final`, the machine begins from the forms of the machine file as the pass found it. The learn appends that
    // file to the run as KHW_FOUND_NAME. Where the pass found no machine file, the run holds no such blob, and the
    // machine begins with no form
    if (!gate && !costs)
    {
        const unsigned char *found = NULL;
        unsigned long long found_size = 0ULL;
        if (!qry_member_blob(KHW_FOUND_NAME, &found, &found_size, NULL))
        {
            found = NULL;
            found_size = 0ULL;
        }
        if (!khw_machine_begun(&s_machine, found, found_size, part))
        {
            return 1;
        }
        // the found forms that the pass asked again and lets go. Where the run holds no such blob, none goes
        const unsigned char *left = NULL;
        unsigned long long left_size = 0ULL;
        if (qry_member_blob(KHW_LEFT_NAME, &left, &left_size, NULL))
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
            khw_text_composed(&s_form[at], text, sizeof(text));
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
