// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pieces.c: the pieces. It reads a run and the pieces of the listing of the vendor. It gives what a read contains, and
// the reading and name of a piece. It composes the name of a form, and it begins the machine and takes forms out of it
#include "../../../../src/cu/transpiler/vendor_bin_layouts/nvidia/tables/read.h"
#include "../../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "khw_machine_write_internal.h"
#include "memoria_operor/memoria_operor.h"

// one piece of a name as the vendor's table gives it
typedef struct
{
    char type[KHW_PIECE];
    char piece[KHW_PIECE];
    char reads[KHW_READS];
} KhwPiece;

static KhwPiece s_piece[KHW_PIECES];
static unsigned int s_pieces;

// the vendor's instruction set, as khw_tables_set gives it. It is NULL where the writer has none
static const TablesSet *s_tables;

// the container that the system accepted, and the part where it enters. Then how many registers a thread of it uses,
// the code of the kernel, and how many places it holds
unsigned char s_pattern[KHW_PATTERN_BYTES];

unsigned long long s_pattern_size;
char s_kernel[128];
unsigned int s_registers;
unsigned char s_kernel_text[KHW_PLACES * KHW_INSTRUCTION];
unsigned int s_kernel_places;

// the machine the file contains
SassMachine s_machine;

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
    if (file == NULL)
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
    while (platform_file_text_read(line, sizeof(line), file) != NULL)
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
        const char *const reads_found = (piece_found != NULL)
                                            ? EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = piece_found + 1,
                                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\t')
                                            : NULL;
        if (reads_found == NULL)
        {
            continue;
        }
        char *const piece = &line[piece_found - line];
        char *const reads = &line[reads_found - line];
        *piece = '\0';
        *reads = '\0';
        const char *const gloss_found =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = reads + 1, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\t');
        char *const gloss = (gloss_found != NULL) ? &line[gloss_found - line] : NULL;
        if (gloss != NULL)
        {
            *gloss = '\0';
        }
        {
            VerbaLinea buffer_line = mmgr_line_over(s_piece[s_pieces].type, sizeof(s_piece[s_pieces].type));
            mmgr_line_put_max(&buffer_line, line, (size_t)((int)(KHW_PIECE - 1u)));
            (void)mmgr_line_finish(&buffer_line);
        }
        {
            VerbaLinea buffer_line = mmgr_line_over(s_piece[s_pieces].piece, sizeof(s_piece[s_pieces].piece));
            mmgr_line_put_max(&buffer_line, piece + 1, (size_t)((int)(KHW_PIECE - 1u)));
            (void)mmgr_line_finish(&buffer_line);
        }
        {
            VerbaLinea buffer_line = mmgr_line_over(s_piece[s_pieces].reads, sizeof(s_piece[s_pieces].reads));
            mmgr_line_put_max(&buffer_line, reads + 1, (size_t)((int)(KHW_READS - 1u)));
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
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = word, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const char *at = piece->reads;
    while ((at = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = word,
                            .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE)) != NULL)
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

// the piece of type `type` whose reads contain `word`, or NULL where the table gives none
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
    return NULL;
}

// the piece of type `type` whose own text is `text`, or NULL where the table gives none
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
    return NULL;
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
void khw_name_composed(const KhwForm *form, char *written, size_t room)
{
    const char *const type = khw_piece_reading("type", form->relation);
    const char *const operation = khw_piece_reading("operation", form->relation);
    written[0] = '\0';
    if (operation == NULL)
    {
        return;
    }
    size_t at = 0u;
    VerbaLinea formed_line_1 = mmgr_line_over(&written[at], room - at);
    mmgr_line_put(&formed_line_1, (type != NULL) ? type : "");
    mmgr_line_put(&formed_line_1, operation);
    (void)mmgr_line_finish(&formed_line_1);
    at += (size_t)(int)formed_line_1.at;
    // the count of sources the part answered fields for, written where the table contains that count for this relation
    char sources[KHW_PIECE];
    {
        VerbaLinea buffer_line = mmgr_line_over(sources, sizeof(sources));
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
            at += (size_t)(int)formed_line_2.at;
            break;
        }
    }
    // a test form carries the test that the relation reads. Then comes only the qualifier of the unsigned read, because
    // the vendor writes a signed comparison with no qualifier. Then comes the join of its flag to another
    const char *const test = khw_piece_reading("test", form->relation);
    if (test != NULL)
    {
        VerbaLinea formed_line_3 = mmgr_line_over(&written[at], room - at);
        mmgr_line_put(&formed_line_3, ".");
        mmgr_line_put(&formed_line_3, test);
        (void)mmgr_line_finish(&formed_line_3);
        at += (size_t)(int)formed_line_3.at;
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
            at += (size_t)(int)formed_line_6.at;
        }
    }
    if ((form->signedness_queried != 0) && ((test == NULL) || (form->signed_read == 0)))
    {
        const char *const read_as =
            khw_piece_named("qualifier", (form->signed_read != 0) ? KHW_PIECE_SIGNED : KHW_PIECE_UNSIGNED);
        if (read_as != NULL)
        {
            VerbaLinea formed_line_4 = mmgr_line_over(&written[at], room - at);
            mmgr_line_put(&formed_line_4, ".");
            mmgr_line_put(&formed_line_4, read_as);
            (void)mmgr_line_finish(&formed_line_4);
            at += (size_t)(int)formed_line_4.at;
        }
    }
    const char *const join = khw_piece_reading("join", form->relation);
    if (join != NULL)
    {
        VerbaLinea formed_line_5 = mmgr_line_over(&written[at], room - at);
        mmgr_line_put(&formed_line_5, ".");
        mmgr_line_put(&formed_line_5, join);
        (void)mmgr_line_finish(&formed_line_5);
        at += (size_t)(int)formed_line_5.at;
    }
    // the qualifiers that the vendor's instruction set gives the encoding, where the `qualified` row reads the relation
    const TablesClass *const class_ = ((s_tables != NULL) && (khw_piece_reading("qualified", form->relation) != NULL))
                                          ? tables_class_of(s_tables, form->low, form->high)
                                          : NULL;
    if ((class_ != NULL) && (at < room))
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
    if (found == NULL)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = machine, .bytes = sizeof(*machine), .val = 0);
    }
    else if (!sass_machine_bytes_read(machine, found, size, KHW_FOUND_NAME))
    {
        return 0;
    }
    // the part of the pass names the machine, and the field cuts a longer name to what it fits
    {
        VerbaLinea buffer_line = mmgr_line_over(machine->part, sizeof(machine->part));
        mmgr_line_put_max(&buffer_line, part, (size_t)((int)(sizeof(machine->part) - 1u)));
        (void)mmgr_line_finish(&buffer_line);
    }
    return 1;
}

unsigned int khw_machine_left(SassMachine *machine, const unsigned char *left, unsigned long long size)
{
    unsigned int taken_out = 0u;
    unsigned long long at = 0ULL;
    char line[256];
    while (line_read(left, size, &at, line, sizeof(line)))
    {
        char relation[SASS_MACHINE_TOKEN];
        unsigned long long low = 0ULL;
        unsigned long long high = 0ULL;
        const char *words = line;
        if (line_word(&words, relation, sizeof(relation)) && line_number(&words, 1, &low) &&
            line_number(&words, 1, &high))
        {
            taken_out += (unsigned int)sass_machine_form_left(machine, low, high, relation);
        }
    }
    return taken_out;
}
