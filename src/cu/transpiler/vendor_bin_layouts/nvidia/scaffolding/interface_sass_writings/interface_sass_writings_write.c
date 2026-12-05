// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// interface_sass_writings_write.c: the writings written to the part and read back: each relation's forms written and
// answered, the answers read, the writings loaded and read
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../engine/engine_note.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "writings_internal.h"

// every form that fits, written into a cubin of its own, with the list, the cases and the forms beside them. The
// return is 0, or 2 where the call could not read or write anything
int writings_write(const char *pattern, const char *kernel_text, const char *machine, const char *folder)
{
    s_pattern_size = writings_file_read(pattern, s_pattern, sizeof(s_pattern));
    const unsigned long long kernel_text_size =
        writings_file_read(kernel_text, (unsigned char *)s_kernel_text, sizeof(s_kernel_text) - 1u);
    s_kernel_text[kernel_text_size] = '\0';
    if ((s_pattern_size == 0ULL) || (kernel_text_size == 0ULL) ||
        !writings_kernel(s_kernel_text, s_kernel, sizeof(s_kernel)) || !sass_machine_read(&s_machine, machine))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "the pattern ");
            mmgr_line_put(&engine_note.line, pattern);
            mmgr_line_put(&engine_note.line, ", the kernel ");
            mmgr_line_put(&engine_note.line, kernel_text);
            mmgr_line_put(&engine_note.line, " or the machine file ");
            mmgr_line_put(&engine_note.line, machine);
            mmgr_line_put(&engine_note.line, " did not read");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    writings_cases();
    char path[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(path, sizeof(path));
        mmgr_line_put(&buffer_line, folder);
        mmgr_line_put(&buffer_line, "/cases.txt");
        (void)mmgr_line_finish(&buffer_line);
    }
    PlatformFile *const cases = platform_file_open(path, "wb");
    {
        VerbaLinea buffer_line = mmgr_line_over(path, sizeof(path));
        mmgr_line_put(&buffer_line, folder);
        mmgr_line_put(&buffer_line, "/list.txt");
        (void)mmgr_line_finish(&buffer_line);
    }
    PlatformFile *const list = platform_file_open(path, "wb");
    {
        VerbaLinea buffer_line = mmgr_line_over(path, sizeof(path));
        mmgr_line_put(&buffer_line, folder);
        mmgr_line_put(&buffer_line, "/forms.txt");
        (void)mmgr_line_finish(&buffer_line);
    }
    PlatformFile *const forms = platform_file_open(path, "wb");
    if ((cases == NULL) || (list == NULL) || (forms == NULL))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "the folder ");
            mmgr_line_put(&engine_note.line, folder);
            mmgr_line_put(&engine_note.line, " was not written");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    for (unsigned int at = 0u; at < s_cases; at += 1u)
    {
        mmgr_line_hex(platform_file_line(cases), s_case[at][0], 8u);
        mmgr_line_put(platform_file_line(cases), " ");
        mmgr_line_hex(platform_file_line(cases), s_case[at][1], 8u);
        mmgr_line_put(platform_file_line(cases), "\n");
    }
    unsigned int fitting = 0u;
    unsigned int written = 0u;
    for (unsigned int at = 0u; at < s_machine.forms; at += 1u)
    {
        const SassForm *const form = &s_machine.form[at];
        if (!writings_form_fits(form))
        {
            continue;
        }
        fitting += 1u;
        // The program puts a form that holds a truth table with every value of it, its sources in order. A table over
        // three inputs already holds every order of them. It puts any other form with every assignment of the two words
        // and RZ to its register sources that gives both words. It also puts it with the first word alone, where it
        // reads one source
        const unsigned int table = writings_table(form);
        const unsigned int values = (table < form->operands) ? 256u : 1u;
        const unsigned int sources = writings_sources(form);
        unsigned int assignments = 1u;
        for (unsigned int source = 0u; source < sources; source += 1u)
        {
            assignments *= 3u;
        }
        for (unsigned int put = 0u; put < (values * assignments); put += 1u)
        {
            const unsigned int value = put / assignments;
            const unsigned int assignment = put % assignments;
            unsigned int lefts = 0u;
            unsigned int rights = 0u;
            for (unsigned int source = 0u; source < sources; source += 1u)
            {
                lefts += (writings_digit(assignment, source) == 0u) ? 1u : 0u;
                rights += (writings_digit(assignment, source) == 1u) ? 1u : 0u;
            }
            const int in_order = (assignment == writings_in_order(sources));
            const int both = (lefts != 0u) && (rights != 0u);
            if (!in_order && ((table < form->operands) || !both))
            {
                continue;
            }
            char instruction[256];
            char lines[2048];
            if (!writings_instruction(form, table, value, assignment, instruction, sizeof(instruction)))
            {
                continue;
            }
            VerbaLinea formed_line = mmgr_line_over(lines, sizeof(lines));
            mmgr_line_put(&formed_line, WRITINGS_HEAD);
            mmgr_line_put(&formed_line, instruction);
            mmgr_line_put(&formed_line, WRITINGS_TAIL);
            (void)mmgr_line_finish(&formed_line);
            if ((formed_line.at >= sizeof(lines)) ||
                !writings_splice(s_kernel_text, lines, s_query_text, sizeof(s_query_text)))
            {
                continue;
            }
            const unsigned int count =
                sass_assemble_lines(&s_machine, s_query_text, SASS_CONTROL_SAFE, s_code, sizeof(s_code));
            char cubin[1024];
            {
                VerbaLinea buffer_line = mmgr_line_over(cubin, sizeof(cubin));
                mmgr_line_put(&buffer_line, folder);
                mmgr_line_put(&buffer_line, "/form_");
                mmgr_line_decimal(&buffer_line, written, 5u);
                mmgr_line_put(&buffer_line, ".cubin");
                (void)mmgr_line_finish(&buffer_line);
            }
            if ((count == 0u) || !writings_cubin(count, cubin))
            {
                continue;
            }
            {
                mmgr_line_put(platform_file_line(list), cubin);
                mmgr_line_put(platform_file_line(list), " ");
                mmgr_line_put(platform_file_line(list), s_kernel);
                mmgr_line_put(platform_file_line(list), "\n");
            }
            {
                mmgr_line_decimal(platform_file_line(forms), written, 1u);
                mmgr_line_put(platform_file_line(forms), "\t");
                mmgr_line_put(platform_file_line(forms), instruction);
                mmgr_line_put(platform_file_line(forms), "\n");
            }
            written += 1u;
        }
    }
    platform_file_close(cases);
    platform_file_close(list);
    platform_file_close(forms);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "interface sass writings: ");
        mmgr_line_decimal(output_line, fitting, 1u);
        mmgr_line_put(output_line, " forms of ");
        mmgr_line_decimal(output_line, s_machine.forms, 1u);
        mmgr_line_put(output_line, " fit, ");
        mmgr_line_decimal(output_line, written, 1u);
        mmgr_line_put(output_line, " written and checked by cubin_safe, ");
        mmgr_line_decimal(output_line, s_cases, 1u);
        mmgr_line_put(output_line, " cases");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 0;
}

// the answers that `answers` holds, one line for each cubin as interface_sass_run writes them, read into `answered`.
// That holds s_cases words for each cubin. The call sets s_ran for each cubin that answered every case. It gives
// the counts of those that answered, and of those that the part refused, through `ran` and `refused`
void writings_answers_read(PlatformFile *answers, unsigned int count, unsigned int (*answered)[WRITINGS_CASES],
                           unsigned char *ran_one, unsigned int *ran, unsigned int *refused)
{
    char line[WRITINGS_LINE];
    while (platform_file_text_read(line, sizeof(line), answers) != NULL)
    {
        const char *walk = NULL;
        const unsigned long number =
            EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = line, .end = &walk, .base = 10);
        if ((walk == line) || (number >= count))
        {
            continue;
        }
        walk += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = walk, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " ");
        if (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = walk, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "answered", .ci = EMBED_FALSE))
        {
            *refused += 1u;
            continue;
        }
        walk += 8;
        unsigned int read = 0u;
        while ((read < s_cases) && (*walk != '\0'))
        {
            const char *next = NULL;
            answered[number][read] =
                (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = walk, .end = &next, .base = 16);
            if (next == walk)
            {
                break;
            }
            walk = next;
            read += 1u;
        }
        ran_one[number] = (unsigned char)(read == s_cases);
        *ran += (read == s_cases) ? 1u : 0u;
    }
}

char s_forms[WRITINGS_FORMS_MAX][256];
unsigned int s_form_count;
static unsigned int s_answered[WRITINGS_FORMS_MAX][WRITINGS_CASES];
unsigned char s_ran[WRITINGS_FORMS_MAX];
unsigned char s_relation_agreed[WRITINGS_FORMS_MAX][WRITINGS_RELATIONS];
static unsigned int s_forms_ran;
static unsigned int s_forms_refused;

// <folder>/forms.txt and <folder>/answers.txt read, and each form that answered checked against every relation: 1, or 0
// where either file did not read
int writings_load(const char *folder)
{
    writings_cases();
    writings_relations();
    char path[1024];
    char line[WRITINGS_LINE];
    {
        VerbaLinea buffer_line = mmgr_line_over(path, sizeof(path));
        mmgr_line_put(&buffer_line, folder);
        mmgr_line_put(&buffer_line, "/forms.txt");
        (void)mmgr_line_finish(&buffer_line);
    }
    PlatformFile *const forms = platform_file_open(path, "rb");
    {
        VerbaLinea buffer_line = mmgr_line_over(path, sizeof(path));
        mmgr_line_put(&buffer_line, folder);
        mmgr_line_put(&buffer_line, "/answers.txt");
        (void)mmgr_line_finish(&buffer_line);
    }
    PlatformFile *const answers = platform_file_open(path, "rb");
    if ((forms == NULL) || (answers == NULL))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "the forms or the answers in ");
            mmgr_line_put(&engine_note.line, folder);
            mmgr_line_put(&engine_note.line, " did not read");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    s_form_count = 0u;
    while ((s_form_count < WRITINGS_FORMS_MAX) && (platform_file_text_read(line, sizeof(line), forms) != NULL))
    {
        const char *const tab =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\t');
        if (tab != NULL)
        {
            {
                VerbaLinea buffer_line = mmgr_line_over(s_forms[s_form_count], sizeof(s_forms[0]));
                mmgr_line_put_max(&buffer_line, tab + 1,
                                  (size_t)((int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = tab + 1,
                                                           .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "\r\n")));
                (void)mmgr_line_finish(&buffer_line);
            }
            s_form_count += 1u;
        }
    }
    platform_file_close(forms);
    s_forms_ran = 0u;
    s_forms_refused = 0u;
    writings_answers_read(answers, s_form_count, s_answered, s_ran, &s_forms_ran, &s_forms_refused);
    platform_file_close(answers);
    for (unsigned int number = 0u; number < s_form_count; number += 1u)
    {
        for (unsigned int relation = 0u; s_ran[number] && (relation < s_relations); relation += 1u)
        {
            unsigned int agreed = 0u;
            for (unsigned int at = 0u; at < s_cases; at += 1u)
            {
                agreed += (s_answered[number][at] == writings_expected(&s_relation[relation], s_case[at])) ? 1u : 0u;
            }
            s_relation_agreed[number][relation] = (unsigned char)(agreed == s_cases);
        }
    }
    return 1;
}

// The answers read back against every relation: the forms that give every case of each relation its word, written to
// `record`. The part has no single instruction for a relation that no form gives in one instruction, among the forms
// that the machine file holds. The return is 0, or 2 where the call could not read anything
int writings_read(const char *folder, const char *record)
{
    PlatformFile *const out = writings_load(folder) ? platform_file_open(record, "wb") : NULL;
    if (out == NULL)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "the record ");
            mmgr_line_put(&engine_note.line, record);
            mmgr_line_put(&engine_note.line, " was not written");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    const unsigned int form_count = s_form_count;
    const unsigned int ran = s_forms_ran;
    const unsigned int refused = s_forms_refused;
    {
        mmgr_line_put(platform_file_line(out), "# Writings found on the part\n\n");
    }
    {
        mmgr_line_put(
            platform_file_line(out),
            "Written by `interface_sass_writings.sh` whole on every run. Every form of the machine file that writes a "
            "register from registers, predicates and numbers alone is run on the part in place of the kernel's IADD3, "
            "its first two register sources given each case's two words and every other register source RZ. The cases "
            "are the ladder's own two-word cases, the words a width turns on against the counts a shift turns on, and "
            "drawn words, put at once. A form is listed under a ladder relation or a precept where it gives every case "
            "the word that relation or precept gives it. ");
        mmgr_line_decimal(platform_file_line(out), ran, 1u);
        mmgr_line_put(platform_file_line(out), " forms ran over ");
        mmgr_line_decimal(platform_file_line(out), s_cases, 1u);
        mmgr_line_put(platform_file_line(out), " cases and ");
        mmgr_line_decimal(platform_file_line(out), refused, 1u);
        mmgr_line_put(platform_file_line(out), " were refused by the part.\n\n");
    }
    unsigned int found_total = 0u;
    for (unsigned int relation = 0u; relation < s_relations; relation += 1u)
    {
        unsigned int found = 0u;
        for (unsigned int number = 0u; number < form_count; number += 1u)
        {
            found += (s_ran[number] && s_relation_agreed[number][relation]) ? 1u : 0u;
        }
        {
            mmgr_line_put(platform_file_line(out), "## ");
            mmgr_line_put(platform_file_line(out), s_relation[relation].precept ? "precept" : "relation");
            mmgr_line_put(platform_file_line(out), " ");
            mmgr_line_put(platform_file_line(out), s_relation[relation].name);
            mmgr_line_put(platform_file_line(out), "\n\n");
            mmgr_line_decimal(platform_file_line(out), found, 1u);
            mmgr_line_put(platform_file_line(out), " forms give every case its word.\n\n");
        }
        for (unsigned int number = 0u; number < form_count; number += 1u)
        {
            if (s_ran[number] && s_relation_agreed[number][relation])
            {
                mmgr_line_put(platform_file_line(out), "- `");
                mmgr_line_put(platform_file_line(out), s_forms[number]);
                mmgr_line_put(platform_file_line(out), "`\n");
            }
        }
        {
            mmgr_line_put(platform_file_line(out), "\n");
        }
        found_total += found;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_columns(output_line, s_relation[relation].precept ? "precept" : "relation", 8u);
            mmgr_line_put(output_line, " ");
            mmgr_line_put_columns(output_line, s_relation[relation].name, 8u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal(output_line, found, 1u);
            mmgr_line_put(output_line, " forms give every case its word");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    platform_file_close(out);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "interface sass writings: ");
        mmgr_line_decimal(output_line, ran, 1u);
        mmgr_line_put(output_line, " forms ran, ");
        mmgr_line_decimal(output_line, refused, 1u);
        mmgr_line_put(output_line, " refused, ");
        mmgr_line_decimal(output_line, found_total, 1u);
        mmgr_line_put(output_line, " writings found, the record written to ");
        mmgr_line_put(output_line, record);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 0;
}
