// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// krs_write.c: a language's ruleset and its part's, written from the forms the part answered for.
//
//     orior_krs_write <language> <part> <path.khw> <layout> <mnemonics> <machine writer> <named ruleset>
//
// Every form in the part's file is there because the part answered for it (P8). No name matches an operation. The
// vendor's writer, `machine writer` above, runs through the interface and reads the part's machine file. It passes
// back each form that answered a relation: the relation, whether the answers read a word signed, and the form's text.
// In that text each operand in the relation's tuple is its place.
//
// The word web (word_web.h) says which word a form writes. Each leaf of a word's tree is one of the relation's words.
// The word writes the relation if its tree answers it on every case the ladder satisfies (ladder.h, precept_value.h).
//
// A word's form takes the answer first and then the leaves by place. The answer's place is the form's first
// parameter. The word a leaf reads is the parameter of that leaf.
//
// The parameters have the names the ruleset at `named ruleset` gives the same form. This writer writes no word that
// ruleset names no form of, or names with another count of parameters. One form that writes a word is the word's
// form. If more than one form writes a word, P6 ranks them by each form's cost. The cost is the least launch m and the
// spread s that the part's .ksc beside the machine file stores, `run answers <m> cost <low> <high> <s>`. The least
// form is the word's if the next least is past it by more than the greatest spread.
//
// Otherwise the part's ruleset keeps the form it gave the word before this run (Step 11). It also keeps it if a form
// that writes the word has no cost yet. It keeps it only where a form of the run writes that same text. P6 ranks the
// survivors, and a form no survivor writes is not one of them. A word no form of the run writes keeps the form the
// ruleset gave it before.
//
// This writer drops no form. A form the part refuses moves where it belongs. A run with no form for a word reports
// nothing of the type.
//
// A form that answers a frame relation (frame_relation.h) writes no word of the web. The table beside this writer,
// krs_write/frame_forms.tsv, maps its relation to the schema's form. The writer writes it as that form, with the
// parameters the ruleset at `named ruleset` gives it, one line a row of the table. The writers of one placed text
// are one. A row the run passes no form for keeps the line the ruleset gave its form before, as a word does.
//
// The writer writes the lane's structure `nop`. The structure is each form the schema gives as SCHEMA_FORM_STRUCTURE
// (schema_forms.h). These forms are the declarations, the notes, the start and the end of the lane and the kernel, and
// the unit. They are also the launch's and the shared memory's forms, the states and the loads. These name no
// operation and have no tree. The kernel the system accepted is the lane's frame on the part (Open 6.3).
//
// A position whose relation is true of nothing has every form and the empty text as survivors, and P6 keeps the
// cheapest, the empty text. Every other form the part has not answered for stays open, and the reader reads it so
// (P10).
//
// The writer writes two files beside the machine file. The first, <language>.krs, opens a ruleset of the language
// and names the part. The second, <part>.krs, contains the forms, and the reader reads it after the first
// (ruleset_flat.cu). No form answers a bank, a fixed register, the toolchain or the header, and neither file gives one.
//
// The writer runs in a query run, the .qry QRY names (qry_member.h). The forms the vendor's writer passes back are the
// blob FORMS_BLOB_NAME of the run (forms_blob.h). What the writer prints goes into the run as KRS_MACHINE_NAME.
#include "../../compute/transpiler/transpiler_ladder/transpiler_ladder_calls.h"
#include "../../compute/transpiler/transpiler_precepts/transpiler_precepts_calls.h"
#include "../../compute/transpiler/transpiler_schema_forms/transpiler_schema_forms_calls.h"
#include "../../compute/transpiler/transpiler_word_web/transpiler_word_web_calls.h"
#include "../../platform/platform.h"
#include "../../text/parsers/line_read.h"
#include "../kernel_blob/forms_blob.h"
#include "../ksc/ksc.h"
#include "../qry/writer/qry_member.h"
#include "../vendor_writer_run.h"
#include "krs_write/fixed.h"
#include "krs_write/frame_forms.h"
#include "krs_write/head.h"
#include "krs_write/krs_write_internal.h"

#include "../../../src/cu/transpiler/rmc/word_web.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_scribo.h"

static int krs_vendor_run(char *const *word);
static unsigned int krs_forms_read(const unsigned char *bytes, unsigned long long size);
static unsigned int krs_costs_read(const char *path);
static unsigned int krs_given_read(const char *path);
static const char *krs_given_of(const char *name);
static unsigned int krs_ranked(const unsigned int *writer, unsigned int writers);
// the place in `writer` of the form with the fewest operands, the first where several have as few. The operands are
// the comma-separated places after the operation in the text of the form
static unsigned int krs_fewest_operands(const unsigned int *writer, unsigned int writers);

static KrsForm s_form[KRS_FORMS];

static unsigned int s_forms;

static KrsFrameForm s_frame_form[KRS_FRAME_FORMS];

static unsigned int s_frame_forms;

// The part's ruleset and the language's head. This writer builds each here, and each then goes to the run's writer
// as its file. Each holds the bytes it contains so far, and the room after a write did not fit.
static char s_forms_bytes[QRY_WRITER_RING_BYTES / 2ULL];
static embed_word s_forms_at;
static char s_head_bytes[QRY_WRITER_RING_BYTES / 2ULL];
static embed_word s_head_at;

// Write `text` after what the part's ruleset contains.
static void forms_text(const char *text)
{
    s_forms_at = verba_textus.put(
        &(VerbaTextusCfg){.out = s_forms_bytes, .cap = EMBED_SIZEOF(s_forms_bytes), .at = s_forms_at, .text = text});
}

// Write `given`, the line the ruleset gave a form before, after what the part's ruleset contains. Each fixed
// register the line names by its number gets its placeholder. A line that does not fit stays as it was.
static void forms_given(const char *given)
{
    char line[KRS_LINE * 2u];
    {
        VerbaLinea buffer_line = mmgr_line_over(line, EMBED_SIZEOF(line));
        mmgr_line_put(&buffer_line, given);
        (void)mmgr_line_finish(&buffer_line);
    }
    (void)krs_fixed_placed(line, EMBED_SIZEOF(line));
    forms_text(line);
    forms_text("\n");
}

// Write `text` after what the language's head contains.
static void head_text(const char *text)
{
    s_head_at = verba_textus.put(
        &(VerbaTextusCfg){.out = s_head_bytes, .cap = EMBED_SIZEOF(s_head_bytes), .at = s_head_at, .text = text});
}

// The schema's forms, each with its parameter count and its type.
#define KRS_SCHEMA_ROW(name_, text_, parameters_, type_) {text_, parameters_, type_},
static const struct
{
    const char *name;
    unsigned int parameters;
    unsigned int type;
} s_schema[] = {OPCODES(KRS_SCHEMA_ROW)};

// Write the lane's structure after what the part's ruleset contains. Each form the schema gives as structure is one
// `nop` line, with the parameters the ruleset at `named_ruleset` names. Return the count written. The writer reports
// a form that ruleset names with another count of parameters than the schema's, and leaves it out.
static unsigned int krs_structure_written(const char *named_ruleset)
{
    unsigned int written = 0u;
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_schema) / EMBED_SIZEOF(s_schema[0])); at += 1u)
    {
        if (s_schema[at].type != SCHEMA_FORM_STRUCTURE)
        {
            continue;
        }
        char parameter[KRS_PARAMETERS][KRS_NAME];
        const unsigned int parameters = krs_parameters_named(named_ruleset, s_schema[at].name, parameter);
        if (parameters != s_schema[at].parameters)
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  orior_krs_write: ");
                mmgr_line_put(output_line, named_ruleset);
                mmgr_line_put(output_line, " names ");
                mmgr_line_put(output_line, s_schema[at].name);
                mmgr_line_put(output_line, " with ");
                mmgr_line_decimal(output_line, parameters, 1u);
                mmgr_line_put(output_line, " parameters, where the schema gives it ");
                mmgr_line_decimal(output_line, s_schema[at].parameters, 1u);
                mmgr_line_put(output_line, ", and it is not written");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            continue;
        }
        forms_text("nop ");
        forms_text(s_schema[at].name);
        for (unsigned int place = 0u; place < parameters; place += 1u)
        {
            forms_text(" ");
            forms_text(parameter[place]);
        }
        forms_text("\n");
        written += 1u;
    }
    return written;
}

int program_main(int count, char **word)
{
    if (count != 8)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(
                output_line,
                "orior_krs_write <language> <part> <path.khw> <layout> <mnemonics> <machine writer> <named ruleset>");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }
    const char *const language = word[1];
    const char *const part = word[2];
    const char *const machine = word[3];
    const char *const named_ruleset = word[7];
    const QryShared *const run = qry_member_run();
    if (run == EMBED_NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  orior_krs_write: no query writer runs: ");
            mmgr_line_put(output_line, QRY_ENVIRONMENT);
            mmgr_line_put(output_line, " names no .qry a writer has open");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 1;
    }
    // Read the forms where the vendor's writer appends them: the latest record of their name. The writer took it
    // past every place the schedule reserved before the writer ran.
    const unsigned long long before = qry_member_rings_settled();
    if (!krs_vendor_run(word))
    {
        return 1;
    }
    qry_member_rings_settled();
    const unsigned char *forms = EMBED_NULL;
    unsigned long long forms_size = 0ULL;
    unsigned long long place = 0ULL;
    if (!qry_member_blob(FORMS_BLOB_NAME, &forms, &forms_size, &place) || (place < before))
    {
        return 1;
    }
    krs_forms_read(forms, forms_size);
    char rulesets[1024];
    krs_folder_of(machine, rulesets, EMBED_SIZEOF(rulesets));
    char path[1200];
    char ksc[1200];
    // Read the costs the part's .ksc stores, and the lines its ruleset gave before this run, before the ruleset
    // changes.
    {
        VerbaLinea buffer_line = mmgr_line_over(ksc, EMBED_SIZEOF(ksc));
        mmgr_line_put(&buffer_line, rulesets);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_put(&buffer_line, part);
        mmgr_line_put(&buffer_line, ".ksc");
        (void)mmgr_line_finish(&buffer_line);
    }
    krs_costs_read(ksc);
    // Read the fixed registers the language's head names. A form's text names each by its placeholder.
    char language_krs[1200];
    {
        VerbaLinea buffer_line = mmgr_line_over(language_krs, EMBED_SIZEOF(language_krs));
        mmgr_line_put(&buffer_line, rulesets);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_put(&buffer_line, language);
        mmgr_line_put(&buffer_line, ".krs");
        (void)mmgr_line_finish(&buffer_line);
    }
    krs_fixed_read(ksc, language_krs);
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, rulesets);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_put(&buffer_line, part);
        mmgr_line_put(&buffer_line, ".krs");
        (void)mmgr_line_finish(&buffer_line);
    }
    krs_given_read(path);
    forms_text("krs 1\n");
    unsigned int given = 0u;
    for (unsigned int at = 0u; at < KRS_WORDS; at += 1u)
    {
        const Word *const each = &s_word_web[at];
        static unsigned int s_writer[KRS_FORMS];
        static unsigned int s_order[KRS_FORMS][LADDER_WORDS];
        unsigned int writers = 0u;
        for (unsigned int form = 0u; form < s_forms; form += 1u)
        {
            if (krs_word_written(each, &s_form[form], s_order[writers]))
            {
                s_writer[writers] = form;
                writers += 1u;
            }
        }
        if (writers == 0u)
        {
            // No form the part answered for in this run writes the word. The ruleset keeps the form it gave the
            // word before. The writer drops no form. A form the part refuses moves where it belongs. A run with no
            // form for a word reports nothing of the type. A dropped form would lose a lesson the part gave.
            const char *const given_text = krs_given_of(each->name);
            if (given_text != EMBED_NULL)
            {
                forms_given(given_text);
                given += 1u;
                {
                    VerbaLinea *const output_line = platform_line_out();
                    mmgr_line_put(output_line, "  orior_krs_write: no form answered for in this run writes ");
                    mmgr_line_put(output_line, each->name);
                    mmgr_line_put(output_line, "; the ruleset retains its form");
                    mmgr_line_ch(output_line, '\n');
                    platform_line_out_ended();
                }
            }
            continue;
        }
        // One form writes the word, or P6 separates the least of several. Otherwise the survivors are one cost, and
        // the ruleset keeps the form it gave the word where a survivor writes that form (Step 11). If it gave none
        // yet, or no survivor writes it, the survivors are one answer of the part. Then the word takes the first form
        // of the fewest operands.
        char parameter[KRS_PARAMETERS][KRS_NAME];
        const unsigned int parameters = krs_parameters_named(named_ruleset, each->name, parameter);
        unsigned int ranked = (writers == 1u) ? 0u : krs_ranked(s_writer, writers);
        if (ranked == writers)
        {
            const char *const given_text = krs_given_of(each->name);
            unsigned int survives = writers;
            for (unsigned int writer = 0u; (given_text != EMBED_NULL) && (survives == writers) && (writer < writers);
                 writer += 1u)
            {
                survives =
                    krs_given_written(given_text, &s_form[s_writer[writer]], s_order[writer], parameter, parameters)
                        ? writer
                        : writers;
            }
            if (survives < writers)
            {
                forms_given(given_text);
                given += 1u;
                {
                    VerbaLinea *const output_line = platform_line_out();
                    mmgr_line_put(output_line, "  orior_krs_write: ");
                    mmgr_line_decimal(output_line, writers, 1u);
                    mmgr_line_put(output_line, " forms write ");
                    mmgr_line_put(output_line, each->name);
                    mmgr_line_put(output_line, ", one cost or a cost not read (P6); the ruleset retains its form");
                    mmgr_line_ch(output_line, '\n');
                    platform_line_out_ended();
                }
                continue;
            }
            ranked = krs_fewest_operands(s_writer, writers);
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  orior_krs_write: ");
                mmgr_line_decimal(output_line, writers, 1u);
                mmgr_line_put(output_line, " forms write ");
                mmgr_line_put(output_line, each->name);
                mmgr_line_put(output_line, (given_text != EMBED_NULL)
                                               ? ", one cost or a cost not read (P6); no one of them writes the form "
                                                 "the ruleset gave it, and the one of the fewest operands is written"
                                               : ", one cost or a cost not read (P6); the ruleset gave it none, and "
                                                 "the one of the fewest operands is written");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
        }
        const unsigned int first = s_writer[ranked];
        const unsigned int *const first_order = s_order[ranked];
        if (parameters != ((unsigned int)each->reads + 1u))
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  orior_krs_write: ");
                mmgr_line_put(output_line, named_ruleset);
                mmgr_line_put(output_line, " names ");
                mmgr_line_put(output_line, each->name);
                mmgr_line_put(output_line, " with ");
                mmgr_line_decimal(output_line, parameters, 1u);
                mmgr_line_put(output_line, " parameters, where the word takes a destination and ");
                mmgr_line_decimal(output_line, (unsigned int)each->reads, 1u);
                mmgr_line_put(output_line, ", and it is not written");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            continue;
        }
        char text[KRS_LINE * 2u];
        if (!krs_text_named(&s_form[first], first_order, parameter, parameters, text, EMBED_SIZEOF(text)) ||
            !krs_fixed_placed(text, EMBED_SIZEOF(text)))
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  orior_krs_write: ");
                mmgr_line_put(output_line, each->name);
                mmgr_line_put(output_line, " is written by a form whose operands do not carry its words");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            continue;
        }
        forms_text("form ");
        forms_text(each->name);
        for (unsigned int parameter_at = 0u; parameter_at < parameters; parameter_at += 1u)
        {
            forms_text(" ");
            forms_text(parameter[parameter_at]);
        }
        forms_text(" = ");
        forms_text(text);
        forms_text("\\n\n");
        given += 1u;
    }
    // Write the frame forms, each as the schema's form the table maps its relation to, one line a row of the table.
    // A row the run passes no form for keeps the line the ruleset gave its form before.
    if (krs_frame_read(EMBED_NULL) == 0u)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line,
                      "  orior_krs_write: the table of frame forms could not be read, and no frame form is written");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    given += krs_frame_written(s_forms_bytes, EMBED_SIZEOF(s_forms_bytes), &s_forms_at, s_frame_form, s_frame_forms,
                               named_ruleset, path, ksc);
    const unsigned int structure = krs_structure_written(named_ruleset);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  orior_krs_write: the lane's structure, ");
        mmgr_line_decimal(output_line, structure, 1u);
        mmgr_line_put(output_line, " forms, written nop");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    if (!verba_finis.ok(&(VerbaFinisCfg){.cap = EMBED_SIZEOF(s_forms_bytes), .at = s_forms_at}) ||
        !qry_member_filed(path, s_forms_bytes, s_forms_at))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  orior_krs_write: ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " could not be written");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 1;
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, rulesets);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_put(&buffer_line, language);
        mmgr_line_put(&buffer_line, ".krs");
        (void)mmgr_line_finish(&buffer_line);
    }
    head_text("krs 1\nruleset ");
    head_text(language);
    head_text("\n");
    // Write what turns the language's text into a program the part loads, and where the text's first lines come
    // from (krs.oracle.tsv). Each line is the part's answer in its .ksc (Open 6.3). The lines name the container
    // the vendor's writer makes, loaded and returned from, and the least head a kernel runs with. A line the part has
    // not answered for stays out, and the reader refuses the ruleset without it.
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = language, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "sass",
                   .ci = EMBED_FALSE))
    {
        char missing[128];
        krs_head_written(s_head_bytes, EMBED_SIZEOF(s_head_bytes), &s_head_at, ksc, missing, EMBED_SIZEOF(missing));
        if (missing[0] != '\0')
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  orior_krs_write: the part has not answered for its ");
            mmgr_line_put(output_line, missing);
            mmgr_line_put(output_line, "; the line is left out, and the reader refuses ");
            mmgr_line_put(output_line, language);
            mmgr_line_put(output_line, ".krs without it");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    head_text("part ");
    head_text(part);
    head_text("\n");
    // Write the part's register banks. Each bank is a template that the code generator fills with the register's
    // number. A general register is R{n} for every role the part uses in its file, and an even one for a wide's
    // pair. A predicate is P{n}, and an immediate is the number itself.
    //
    // The rows register last and predicate last in the part's .ksc bound the numbers. The bank line names, it does
    // not bound.
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = language, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "sass",
                   .ci = EMBED_FALSE))
    {
        head_text("bank file = R{n}\n");
        head_text("bank sign = R{n}\n");
        head_text("bank out = R{n}\n");
        head_text("bank atom = R{n}\n");
        head_text("bank temporary = R{n}\n");
        head_text("bank wide = R{n}\n");
        head_text("bank predicate = P{n}\n");
        head_text("bank member = R{n}\n");
        head_text("bank immediate = {n}\n");
        // Write the fixed registers the kernel the system accepted leaves at its position. Each is the part's answer
        // in its .ksc (Open 6.2). Zero is the register that reads 0 after every write to it. The lane's number, the
        // record and the index are where a register stores each at the position.
        //
        // A fixed register no row names keeps the line the ruleset gave it before this run, a hand line among them.
        // A line gives way only to the part's row for its register. The ten the banks' queries place (Open 6.1) stay
        // so until then. A register with neither stays out, and the reader refuses the ruleset without it.
        char unanswered[128];
        krs_fixed_written(s_head_bytes, EMBED_SIZEOF(s_head_bytes), &s_head_at, ksc, path, unanswered,
                          EMBED_SIZEOF(unanswered));
        if (unanswered[0] != '\0')
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  orior_krs_write: the part has not answered for its fixed ");
            mmgr_line_put(output_line, unanswered);
            mmgr_line_put(output_line, ", and the ruleset gave no line; each is left out, and the reader refuses ");
            mmgr_line_put(output_line, language);
            mmgr_line_put(output_line, ".krs without it");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    if (!verba_finis.ok(&(VerbaFinisCfg){.cap = EMBED_SIZEOF(s_head_bytes), .at = s_head_at}) ||
        !qry_member_filed(path, s_head_bytes, s_head_at))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  orior_krs_write: ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " could not be written");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 1;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  orior_krs_write: ");
        mmgr_line_decimal(output_line, given, 1u);
        mmgr_line_put(output_line, " form lines, the web's ");
        mmgr_line_decimal(output_line, KRS_WORDS, 1u);
        mmgr_line_put(output_line, " words' and the frame's, written from the ");
        mmgr_line_decimal(output_line, s_forms, 1u);
        mmgr_line_put(output_line, " forms and ");
        mmgr_line_decimal(output_line, s_frame_forms, 1u);
        mmgr_line_put(output_line, " frame forms the part answered for, in ");
        mmgr_line_put(output_line, rulesets);
        mmgr_line_put(output_line, "/");
        mmgr_line_put(output_line, part);
        mmgr_line_put(output_line, ".krs beside ");
        mmgr_line_put(output_line, language);
        mmgr_line_put(output_line, ".krs");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 0;
}

// The forms: the vendor's run, the forms, costs and givens read, a form's cost and given, and the
// forms of a word ranked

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

// each form's cost as the part's .ksc stores it: its encoding, its least launch m and its spread s
typedef struct
{
    unsigned long long low;
    unsigned long long high;
    unsigned long long least;
    unsigned long long spread;
} KrsCost;

#define LADDER_TEXT(name_, text_, words_, measured_) text_,

static const char *const s_anchor_text[] = {LADDER_ANCHORS(LADDER_TEXT)};

#undef LADDER_TEXT

static KrsCost s_cost[KRS_FORMS];
static unsigned int s_costs;

// the lines the part's ruleset gave before this run, a word's line by its name, to retain where P6 does not separate
static char s_given[KRS_FORMS][KRS_LINE * 2u];

static char s_given_name[KRS_FORMS][KRS_NAME];
static unsigned int s_givens;

// The writer of the vendor, run through the interface in its krs mode (vendor_writer_run.h). It gets the part, the
// machine file, the container layout, the table of the vendor and the name for the forms.
// Its output goes to the run as KRS_MACHINE_NAME. The result is 1 where it ended clean
static int krs_vendor_run(char *const *word)
{
    // the interface's command is a list of words it does not write to; the casts only meet its declared type
    const char *const command[] = {word[6], word[2], word[3], word[4], word[5], FORMS_BLOB_NAME, "krs", EMBED_NULL};
    return vendor_writer_run(command, KRS_MACHINE_NAME, "orior_krs_write", EMBED_NULL);
}

// the forms that the writer of the vendor appended, the `size` bytes at `bytes` (forms_blob.h), read row by row into
// s_form. Those that answer a frame relation or a wide relation go into s_frame_form.
// The code skips a row whose relation is none that the ladder satisfies, and no frame or wide relation. The result is
// the count read into s_form
static unsigned int krs_forms_read(const unsigned char *bytes, unsigned long long size)
{
    s_forms = 0u;
    s_frame_forms = 0u;
    const unsigned long long rows = size / EMBED_SIZEOF(FormsBlobRow);
    for (unsigned long long at = 0ULL; (at < rows) && (s_forms < KRS_FORMS); at += 1ULL)
    {
        FormsBlobRow row;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &row, .src = bytes + (at * EMBED_SIZEOF(FormsBlobRow)),
                   .bytes = EMBED_SIZEOF(row));
        row.relation[EMBED_SIZEOF(row.relation) - 1u] = '\0';
        row.text[EMBED_SIZEOF(row.text) - 1u] = '\0';
        const embed_word prefix =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = KRS_READS_LADDER, .cap = PLATFORM_TEXT_TO_TERMINATOR);
        const char *const name = (forms_text_order(row.relation, KRS_READS_LADDER, (embed_word)(prefix)) == 0)
                                     ? (row.relation + prefix)
                                     : row.relation;
        unsigned int anchor = (unsigned int)LADDER_ANCHOR_COUNT;
        for (unsigned int each = 0u; each < (unsigned int)LADDER_ANCHOR_COUNT; each += 1u)
        {
            anchor = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_anchor_text[each],
                                 .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = name, .ci = EMBED_FALSE))
                         ? each
                         : anchor;
        }
        // the form of a frame relation, a wide relation or a predicate relation goes out as a form of the schema.
        // That is the form that the table beside this writer maps it to. A predicate relation read as signed goes
        // under its relation with `.signed` after it
        const int predicate = (anchor != (unsigned int)LADDER_ANCHOR_COUNT) && ladder_predicate(anchor);
        if (krs_frame_relation(row.relation) || predicate)
        {
            static const char s_signed[] = ".signed";
            const embed_word relation =
                EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = row.relation, .cap = PLATFORM_TEXT_TO_TERMINATOR);
            const embed_word marked = (predicate && (row.signed_read != 0u)) ? (EMBED_SIZEOF(s_signed) - 1u) : 0u;
            if ((s_frame_forms < KRS_FRAME_FORMS) && ((relation + marked) < KRS_FRAME_RELATION))
            {
                KrsFrameForm *const frame_form = &s_frame_form[s_frame_forms];
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = frame_form->relation, .src = row.relation, .bytes = relation);
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = frame_form->relation + relation, .src = s_signed,
                           .bytes = marked);
                frame_form->relation[relation + marked] = '\0';
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = frame_form->text, .src = row.text,
                           .bytes = EMBED_SIZEOF(row.text));
                s_frame_forms += 1u;
            }
            continue;
        }
        if (anchor == (unsigned int)LADDER_ANCHOR_COUNT)
        {
            continue;
        }
        s_form[s_forms].anchor = anchor;
        s_form[s_forms].signed_read = (int)row.signed_read;
        s_form[s_forms].low = row.low;
        s_form[s_forms].high = row.high;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_form[s_forms].text, .src = row.text,
                   .bytes = EMBED_SIZEOF(row.text));
        s_forms += 1u;
    }
    return s_forms;
}

// every form's cost the part's .ksc at `path` stores, `run answers <least> cost <low> <high> <spread>`, into s_cost.
// The count read, 0 where the file is not there
static unsigned int krs_costs_read(const char *path)
{
    s_costs = 0u;
    static KscFile s_file;
    static KscRow s_row;
    ksc_read(&s_file, path);
    KfileLinesWalk walk = {0};
    for (unsigned int at = 0u; (at < s_file.lines) && (s_costs < KRS_FORMS); at += 1u)
    {
        KrsCost cost;
        const char *question = s_row.question;
        const char *const line = kfile_lines_line(&s_file, &walk, at);
        if ((line != EMBED_NULL) && ksc_row_read(line, "run", &s_row) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.answer, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "answers", .ci = EMBED_FALSE)) &&
            line_characters(&question, "cost ") && line_number(&question, 1, &cost.low) &&
            line_number(&question, 1, &cost.high) && line_number(&question, 1, &cost.spread))
        {
            cost.least = s_row.value;
            s_cost[s_costs] = cost;
            s_costs += 1u;
        }
    }
    kfile_lines_walk_end(&walk);
    ksc_free(&s_file);
    return s_costs;
}

// the stored cost for the form that first came as `low` and `high`, or EMBED_NULL where the store holds none
static const KrsCost *krs_cost_of(unsigned long long low, unsigned long long high)
{
    for (unsigned int at = 0u; at < s_costs; at += 1u)
    {
        if ((s_cost[at].low == low) && (s_cost[at].high == high))
        {
            return &s_cost[at];
        }
    }
    return EMBED_NULL;
}

// every form line the part's ruleset at `path` gave before this run, by the name it gives, into s_given. The count
static unsigned int krs_given_read(const char *path)
{
    s_givens = 0u;
    const unsigned char *file_bytes = EMBED_NULL;
    unsigned long long file_size = 0ULL;
    unsigned long long file_at = 0ULL;
    if (!qry_member_file_blob(path, &file_bytes, &file_size))
    {
        return 0u;
    }
    char line[KRS_LINE * 2u];
    while ((line_read(file_bytes, file_size, &file_at, line, EMBED_SIZEOF(line))) && (s_givens < KRS_FORMS))
    {
        char type[KRS_NAME];
        char name[KRS_NAME];
        const char *at = line;
        if (line_word(&at, type, EMBED_SIZEOF(type)) && line_word(&at, name, EMBED_SIZEOF(name)) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = type, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "form",
                        .ci = EMBED_FALSE)))
        {
            line[EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "\r\n")] = '\0';
            {
                VerbaLinea buffer_line = mmgr_line_over(s_given[s_givens], EMBED_SIZEOF(s_given[s_givens]));
                mmgr_line_put(&buffer_line, line);
                (void)mmgr_line_finish(&buffer_line);
            }
            {
                VerbaLinea buffer_line = mmgr_line_over(s_given_name[s_givens], EMBED_SIZEOF(s_given_name[s_givens]));
                mmgr_line_put(&buffer_line, name);
                (void)mmgr_line_finish(&buffer_line);
            }
            s_givens += 1u;
        }
    }
    return s_givens;
}

// the line the part's ruleset gave `name` before this run, or EMBED_NULL where it gave none
static const char *krs_given_of(const char *name)
{
    for (unsigned int at = 0u; at < s_givens; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_given_name[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = name, .ci = EMBED_FALSE))
        {
            return s_given[at];
        }
    }
    return EMBED_NULL;
}

static unsigned int krs_fewest_operands(const unsigned int *writer, unsigned int writers)
{
    unsigned int found = writers;
    unsigned int fewest = 0u;
    for (unsigned int at = 0u; at < writers; at += 1u)
    {
        const KrsForm *const form = &s_form[writer[at]];
        // a form whose text leaves a place of its relation's tuple unwritten carries no word there and writes none
        const unsigned int words = s_ladder_words[form->anchor];
        int carries = 1;
        for (unsigned int place = 0u; place <= words; place += 1u)
        {
            char place_text[8];
            {
                VerbaLinea buffer_line = mmgr_line_over(place_text, EMBED_SIZEOF(place_text));
                mmgr_line_put(&buffer_line, "{");
                mmgr_line_decimal(&buffer_line, place, 1u);
                mmgr_line_put(&buffer_line, "}");
                (void)mmgr_line_finish(&buffer_line);
            }
            carries =
                carries && (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = form->text,
                                       .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = place_text,
                                       .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL);
        }
        if (!carries)
        {
            continue;
        }
        unsigned int operands = (EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = form->text,
                                            .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ' ') != EMBED_NULL)
                                    ? 1u
                                    : 0u;
        // each comma, reached from the one before it
        for (const char *comma = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = form->text,
                                            .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ',');
             comma != EMBED_NULL; comma = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = comma + 1,
                                                     .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ','))
        {
            operands += 1u;
        }
        if ((found == writers) || (operands < fewest))
        {
            fewest = operands;
            found = at;
        }
    }
    return (found == writers) ? 0u : found;
}

// The form that P6 gives a word, of the `writers` forms in `writer`. It is c_1, the form of least m, where the next
// least m is past it by more than s, the greatest spread of them. The result is its place in `writer`. It is `writers`
// where a form has no stored cost or the least do not separate. The survivors are then one cost
static unsigned int krs_ranked(const unsigned int *writer, unsigned int writers)
{
    unsigned int first = writers;
    unsigned long long least = 0ULL;
    unsigned long long next = 0ULL;
    unsigned long long spread = 0ULL;
    for (unsigned int at = 0u; at < writers; at += 1u)
    {
        const KrsCost *const cost = krs_cost_of(s_form[writer[at]].low, s_form[writer[at]].high);
        if (cost == EMBED_NULL)
        {
            return writers;
        }
        spread = (cost->spread > spread) ? cost->spread : spread;
        if ((first == writers) || (cost->least < least))
        {
            next = (first == writers) ? cost->least : least;
            least = cost->least;
            first = at;
        }
        else if ((at == 1u) || (cost->least < next))
        {
            next = cost->least;
        }
    }
    return ((writers > 1u) && ((next - least) > spread)) ? first : writers;
}
