// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// interface_sass_probe_fields_cubin.c: the container. It holds a file read and written, a word read and written, the
// kernel, a splice and a place found. Also the container written, the keys, and a flip checked safe. Last, the first
// field and the operand at a place.
#include "../../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "fields_internal.h"
#include "memoria_operor/memoria_operor.h"

SassMachine s_machine;
unsigned char s_pattern[FIELDS_CUBIN_BYTES];
static unsigned char s_cubin[FIELDS_CUBIN_BYTES];
unsigned char s_code[FIELDS_CODE_BYTES];
char s_kernel_text[FIELDS_TEXT_BYTES];
char s_query_text[FIELDS_TEXT_BYTES];
static unsigned int s_exits[FIELDS_EXITS];
char s_kernel[128];
unsigned long long s_pattern_size;

// each operation key, the bits of the low word that the sweep puts every value of. It holds whether the machine file
// has a form under it, and whether any form that it has there transfers control or waits
static unsigned char s_key_known[SASS_OPERATION_MASK + 1u];

static unsigned char s_key_control[SASS_OPERATION_MASK + 1u];

// `path` read whole into `bytes`, which has room for `room`. The return is the bytes read, 0 where the read failed
unsigned long long fields_file_read(const char *path, unsigned char *bytes, unsigned long long room)
{
    PlatformFile *const file = platform_file_open(path, "rb");
    if (file == NULL)
    {
        return 0ULL;
    }
    const unsigned long long read = (unsigned long long)platform_file_read_items(bytes, 1u, (size_t)room, file);
    platform_file_close(file);
    return read;
}

static int fields_file_write(const char *path, const unsigned char *bytes, unsigned long long size)
{
    PlatformFile *const file = platform_file_open(path, "wb");
    const int written = (file != NULL) && (platform_file_write_items(bytes, 1u, (size_t)size, file) == size);
    const int closed = (file != NULL) && (platform_file_close(file) == 0);
    return written && closed;
}

// the eight bytes at `bytes` read as one word, lowest first, and written back
unsigned long long fields_word_read(const unsigned char *bytes)
{
    unsigned long long word = 0ULL;
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        word |= (unsigned long long)bytes[at] << (8u * at);
    }
    return word;
}

static void fields_word_write(unsigned char *bytes, unsigned long long word)
{
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        bytes[at] = (unsigned char)(word >> (8u * at));
    }
}

// the kernel the kernel opens with, `.text.<kernel>:`, into `kernel`: 1, or 0 where it opens otherwise
int fields_kernel(const char *kernel_text, char *kernel, size_t room)
{
    if (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = kernel_text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = ".text.", .ci = EMBED_FALSE))
    {
        return 0;
    }
    const size_t length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = kernel_text + 6,
                                     .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ":\r\n");
    if (kernel_text[6u + length] != ':')
    {
        return 0;
    }
    VerbaLinea formed_line_11 = mmgr_line_over(kernel, room);
    mmgr_line_put_max(&formed_line_11, kernel_text + 6, (size_t)((int)length));
    (void)mmgr_line_finish(&formed_line_11);
    return (int)formed_line_11.at < (int)room;
}

// the kernel with its line that begins `IADD3 ` replaced by `lines`, into `text`: 1, or 0 where the kernel contains no
// such line or `text` will not contain the whole
int fields_splice(const char *kernel_text, const char *lines, char *text, size_t room)
{
    const char *const line =
        EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = kernel_text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                   .other = "\nIADD3 ", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    if (line == NULL)
    {
        return 0;
    }
    const char *const after =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line + 1, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\n');
    const size_t before = (size_t)(line - kernel_text) + 1u;
    VerbaLinea formed_line_1 = mmgr_line_over(text, room);
    mmgr_line_put_max(&formed_line_1, kernel_text, (size_t)((int)before));
    mmgr_line_put(&formed_line_1, lines);
    mmgr_line_put(&formed_line_1, (after != NULL) ? after : "");
    (void)mmgr_line_finish(&formed_line_1);
    return (int)formed_line_1.at < (int)room;
}

// the instruction of `code`, `count` of them, whose operation bits are those of `low` and `high`. The return is its
// number, or `count` where none is or more than one is. The match leaves out the scheduler bits, 105 and above
unsigned int fields_find(const unsigned char *code, unsigned int count, unsigned long long low, unsigned long long high)
{
    const unsigned long long mask = (1ULL << (FIELDS_OPERATION_BITS - 64u)) - 1ULL;
    unsigned int found = count;
    unsigned int matches = 0u;
    for (unsigned int number = 0u; number < count; number += 1u)
    {
        const unsigned long long one = fields_word_read(&code[16u * number]);
        const unsigned long long two = fields_word_read(&code[(16u * number) + 8u]);
        if ((one == low) && ((two & mask) == (high & mask)))
        {
            found = number;
            matches += 1u;
        }
    }
    return (matches == 1u) ? found : count;
}

// `code` of `count` instructions, with the instruction at `place` turned at bit `bit` where `bit` is under 128,
// positioned into a cubin and written to `path`: 1, or 0 with the reason printed. A bit of 128 writes the code as it is
int fields_cubin(const unsigned char *code, unsigned int count, unsigned int place, unsigned int bit, const char *path)
{
    static unsigned char s_turned[FIELDS_CODE_BYTES];
    const unsigned long long code_size = 16ULL * count;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_turned, .src = code, .bytes = (size_t)code_size);
    if (bit < 128u)
    {
        const unsigned int at = (16u * place) + ((bit < 64u) ? 0u : 8u);
        unsigned long long word = fields_word_read(&s_turned[at]);
        word ^= 1ULL << (bit % 64u);
        fields_word_write(&s_turned[at], word);
    }
    CubinWrite written;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &written, .bytes = sizeof(written), .val = 0);
    written.pattern = s_pattern;
    written.pattern_size = s_pattern_size;
    written.kernel = s_kernel;
    written.code = s_turned;
    written.code_size = code_size;
    written.registers = FIELDS_REGISTERS;
    written.exit_count = cubin_exits_find(s_turned, code_size, sass_exit_encoding(&s_machine), s_exits, FIELDS_EXITS);
    written.exits = s_exits;
    unsigned long long size = 0ULL;
    if (!cubin_write(&written, s_cubin, sizeof(s_cubin), &size) || !fields_file_write(path, s_cubin, size))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " was not written");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    return 1;
}

// the key table, filled from the forms of the machine file. A key counts as known where any form sits under it, and
// control where any form under it transfers control or waits. The sweep put every key to the disassembler from each of
// several carriers, and the file holds every operation that a key named there. The counts go to the standard output
void fields_keys(void)
{
    unsigned int known = 0u;
    unsigned int control = 0u;
    for (unsigned int at = 0u; at < s_machine.forms; at += 1u)
    {
        const unsigned long long key = s_machine.form[at].low & SASS_OPERATION_MASK;
        known += (s_key_known[key] == 0u) ? 1u : 0u;
        s_key_known[key] = 1u;
        // the probe skips a turned bit that writes a control transfer or a wait, and does not refuse it. Its key
        // stays off the part
        if (sass_operation_control_or_wait(s_machine.form[at].operation) && (s_key_control[key] == 0u))
        {
            s_key_control[key] = 1u;
            control += 1u;
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "operation keys: ");
        mmgr_line_decimal(output_line, known, 1u);
        mmgr_line_put(output_line, " known, ");
        mmgr_line_decimal(output_line, control, 1u);
        mmgr_line_put(output_line, " containing a control or wait form");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

// 1 where the instruction at `place` in s_code, turned at `bit`, is safe to run on the part. The operation key names
// the operation. The probe runs the turned encoding only where the machine file has forms under its key, and no control
// transfer or wait among them. Such an instruction falls through whatever its other bits hold, and cannot loop or stall
// the part.
//
// A turn past the key leaves the key, and the own operation of the instruction, as they were. `name` takes the
// operation that the turned encoding reads back as, or the key where no form reads it back. A `bit` of 128 turns
// nothing
int fields_flip_safe(unsigned int place, unsigned int bit, char *name, size_t room)
{
    unsigned long long low = fields_word_read(&s_code[16u * place]);
    unsigned long long high = fields_word_read(&s_code[(16u * place) + 8u]);
    if (bit < 64u)
    {
        low ^= 1ULL << bit;
    }
    else if (bit < 128u)
    {
        high ^= 1ULL << (bit - 64u);
    }
    const unsigned long long key = low & SASS_OPERATION_MASK;
    char text[256];
    if (sass_encoding_read(&s_machine, low, high, 0ULL, text, sizeof(text)))
    {
        SassInstructionParts parts;
        sass_instruction_read(text, &parts);
        {
            VerbaLinea buffer_line = mmgr_line_over(name, room);
            mmgr_line_put(&buffer_line, parts.operation);
            (void)mmgr_line_finish(&buffer_line);
        }
    }
    else
    {
        VerbaLinea buffer_line = mmgr_line_over(name, room);
        mmgr_line_put(&buffer_line, "key_0x");
        mmgr_line_hex(&buffer_line, key, 3u);
        (void)mmgr_line_finish(&buffer_line);
    }
    return (s_key_known[key] != 0u) && (s_key_control[key] == 0u);
}

// the first instruction of the file at `path` that is a form to probe, into `instruction`. The return is 1, or 0 where
// the file holds none. The call passes over the own IADD3 of the kernel and blank lines, as the write pass does
int fields_first(const char *path, char *instruction, size_t room)
{
    PlatformFile *const file = platform_file_open(path, "rb");
    if (file == NULL)
    {
        return 0;
    }
    char line[512];
    int found = 0;
    while (!found && (platform_file_text_read(line, sizeof(line), file) != NULL))
    {
        line[EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "\r\n")] = '\0';
        const char *const walk = line + EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = line,
                                                   .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t");
        if ((*walk != '\0') &&
            (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = walk, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                         .other = "IADD3 R8", .ci = EMBED_FALSE)))
        {
            VerbaLinea formed_line_2 = mmgr_line_over(instruction, room);
            mmgr_line_put(&formed_line_2, walk);
            (void)mmgr_line_finish(&formed_line_2);
            found = (int)formed_line_2.at < (int)room;
        }
    }
    platform_file_close(file);
    return found;
}

// the operand whose run covers operation bit `bit` in `form`, or the operand count where none does
unsigned int fields_operand_at(const SassForm *form, unsigned int bit)
{
    for (unsigned int at = 0u; at < form->runs; at += 1u)
    {
        if ((bit >= form->run[at].first) && (bit <= form->run[at].last))
        {
            return form->run[at].operand;
        }
    }
    return form->operands;
}
