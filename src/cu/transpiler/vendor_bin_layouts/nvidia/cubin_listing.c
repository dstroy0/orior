// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cubin_listing.c: the vendor's listing of many kernels' codes, read at one start of its disassembler. The program puts
// every code into one cubin, with the kernels' own that a toolchain made. Then it cuts the listing into each kernel's.
//
//     orior_cubin_listing <pattern> <kernel prefix> <architecture> <nvdisasm> <codes>
//
// <codes> is a blob of the run, one line for each code. A line is the path of a file of the encodings of a kernel, with
// its name `<number>.bin`. It is the code of the kernel `<kernel prefix><number>` of the cubin at <pattern>. The
// program puts each code into the code section of that kernel, and finds its exits by the own EXIT encoding of the
// pattern. It then reads the whole cubin once. A start of the disassembler costs far more than the codes that it
// reads, and one start reads them all.
//
// The vendor reads nothing of a cubin that it stops in. Where it stops, the program reads the codes as one raw run,
// which names the address where it stops. The program sets that code aside, and reads the run again without it,
// until it reads clean. It then reads the cubin of the codes that remain once. It reads each code set aside alone as a
// raw run, as the vendor reads it, and what it prints is its listing. It also sets aside a code whose kernel is not in
// the pattern.
//
// The program passes the listing of each code to the run as `<number>.dis`: its instruction lines, as the vendor
// prints the code read alone (cubin_listing.h). Exit 0 where the program read every code. Exit 2 where it did not
// reach the run, the pattern, a code or the disassembler
#include "cubin_listing.h"
#include "../../../../../includes/base/error_frame/error_note.h"
#include "../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "cubin_write.h"
#include "memoria_operor/memoria_operor.h"

#include "../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../lstar/interface/interface.h"

// one code of the list: its number, the name of its kernel, its bytes and their size, and its exits. Then 1 where the
// program sets it aside for a read alone
typedef struct
{
    char number[64];
    char kernel[160];
    const unsigned char *code;
    unsigned long long size;
    unsigned int *exits;
    unsigned int exit_count;
    int aside;
} ListedCode;

// the output the disassembler printed, grown to contain the max it prints
static char *s_output = EMBED_NULL;
static unsigned long long s_output_room = 0ULL;
static unsigned long long s_output_size = 0ULL;
static unsigned int s_starts = 0u;

// The disassembler, run over the stream at `path`, raw as `architecture` where that is not EMBED_NULL. The call stores
// what it printed in s_output. The return is 0 where it ended clean, 1 where it did not, and -1 where it could not run
static int listing_read(const char *nvdisasm, const char *architecture, const char *path)
{
    char binary[] = "--binary";
    const char *const raw[] = {nvdisasm, binary, architecture, path, EMBED_NULL};
    const char *const whole[] = {nvdisasm, path, EMBED_NULL};
    for (unsigned int tried = 0u; tried < 2u; tried += 1u)
    {
        InterfaceAnswer answer;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &answer, .bytes = EMBED_SIZEOF(answer), .val = 0);
        answer.output = s_output;
        answer.output_capacity = s_output_room;
        const InterfaceProbe probe = {(architecture != EMBED_NULL) ? raw : whole, EMBED_NULL, 0ULL};
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        s_starts += 1u;
        if ((interface_probe_run(&probe, &answer, &error) != 0L) || (answer.ending == INTERFACE_ENDING_NOT_STARTED))
        {
            return -1;
        }
        if (answer.output_bytes < s_output_room)
        {
            s_output_size = answer.output_bytes;
            return ((answer.ending == INTERFACE_ENDING_EXITED) && (answer.code == 0ULL)) ? 0 : 1;
        }
        // The output ran past its room, and the code now knows its count. The old cell goes back, and the code takes a
        // new one at that count, with the room of the terminator. The read again fills it, and so the old bytes need no
        // copy
        const unsigned long long room = answer.output_bytes + 1ULL;
        platform_cell_released(s_output, platform_place_g_program_owner);
        s_output = (char *)platform_cell_taken(room, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        s_output_room = (s_output != EMBED_NULL) ? room : 0ULL;
        if (s_output == EMBED_NULL)
        {
            return -1;
        }
    }
    return -1;
}

// the digits of an address as the vendor prints it, which the span of an address reads
_Alignas(8) static const char s_listing_hex_digits[] = "0123456789abcdef";

// the most digits of an address that an unsigned long long holds
#define LISTING_ADDRESS_DIGITS 16u

// The address the vendor stopped at, read off the first `at address 0x<hex>` that names one: 1, or 0 where it names
// none. Of more digits than an unsigned long long holds, the last sixteen are the address
static int listing_stopped_at(unsigned long long *address)
{
    static const char s_address_marker[] = "at address 0x";
    const embed_word marker_length = EMBED_SIZEOF(s_address_marker) - 1u;
    const char *const end = s_output + s_output_size;
    const char *at = (s_output_size != 0ULL) ? s_output : EMBED_NULL;
    while (at != EMBED_NULL)
    {
        at = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = at, .cap = (embed_word)(end - at),
                        .other = s_address_marker, .other_len = EMBED_SIZEOF(s_address_marker) - 1u);
        if (at == EMBED_NULL)
        {
            return 0;
        }
        const char *const digits_at = at + marker_length;
        const embed_word digits = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = digits_at,
                                             .cap = (embed_word)(end - digits_at), .other = s_listing_hex_digits);
        if (digits != 0u)
        {
            const embed_word kept = (digits < LISTING_ADDRESS_DIGITS) ? digits : LISTING_ADDRESS_DIGITS;
            // the copy ends the digits, so that the conversion reads no byte after them
            char piece[LISTING_ADDRESS_DIGITS + 1u];
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = piece, .src = digits_at + (digits - kept), .bytes = kept);
            piece[kept] = '\0';
            *address = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = piece, .end = EMBED_NULL, .base = 16u);
            return 1;
        }
        at = digits_at;
    }
    return 0;
}

// the codes not set aside, read as one raw run. The call sets aside each code that stops the vendor, and reads the run
// again without it, until it reads clean. The return is 1, or 0 where the vendor could not run or the call could not
// pass the run. The same is true where the vendor stopped at no address that it named. Then the call sets every code
// that remains aside
static int listing_raw_cleared(ListedCode *codes, unsigned int count, const char *nvdisasm, const char *architecture)
{
    unsigned long long total = 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        total += codes[at].size;
    }
    // the joined run and its starts end with this call: cells of the temporary tier
    unsigned char *const joined = (unsigned char *)platform_cell_taken(
        (embed_word)total + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const start =
        (unsigned long long *)platform_cell_cleared((embed_word)count + 1u, EMBED_SIZEOF(unsigned long long),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((joined == EMBED_NULL) || (start == EMBED_NULL))
    {
        platform_cell_released(joined, platform_place_g_program_owner);
        platform_cell_released(start, platform_place_g_program_owner);
        return 0;
    }
    int cleared = 0;
    // The loop ends on its condition, and each early end clears its flag.
    int going = 1;
    while (going && (!cleared))
    {
        unsigned long long size = 0ULL;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            start[at] = size;
            if (!codes[at].aside)
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = joined + size, .src = codes[at].code,
                           .bytes = (embed_word)codes[at].size);
                size += codes[at].size;
            }
        }
        char path[1400];
        if (size == 0ULL)
        {
            cleared = 1;
            going = 0;
            continue;
        }
        if (qry_member_streamed("cubin_listing_raw", joined, size, path, EMBED_SIZEOF(path)) == 0ULL)
        {
            going = 0;
            continue;
        }
        const int status = listing_read(nvdisasm, architecture, path);
        unsigned long long address = 0ULL;
        if (status == 0)
        {
            cleared = 1;
        }
        else if ((status < 0) || !listing_stopped_at(&address))
        {
            going = 0;
            continue;
        }
        else
        {
            // the code the stop lies in, the last not set aside whose start lies at or before it
            unsigned int stopped = count;
            for (unsigned int at = 0u; at < count; at += 1u)
            {
                stopped = (!codes[at].aside && (start[at] <= address)) ? at : stopped;
            }
            if (stopped == count)
            {
                going = 0;
                continue;
            }
            codes[stopped].aside = 1;
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  orior_cubin_listing: ");
                mmgr_line_put(output_line, codes[stopped].number);
                mmgr_line_put(output_line, " stops the vendor at byte ");
                mmgr_line_decimal(output_line, address - start[stopped], 1u);
                mmgr_line_put(output_line, " of it, and is read alone");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
        }
    }
    platform_cell_released(joined, platform_place_g_program_owner);
    platform_cell_released(start, platform_place_g_program_owner);
    for (unsigned int at = 0u; !cleared && (at < count); at += 1u)
    {
        codes[at].aside = 1;
    }
    return cleared;
}

// the cubin of every code not set aside, written from the pattern and read once. The call cuts its listing into the
// listing of each code, and passes them to the run. The return is 1 where it read clean, and 0 where it did not, with
// nothing passed
static int listing_cubin_read(const ListedCode *codes, unsigned int count, const unsigned char *pattern,
                              unsigned long long pattern_size, const char *nvdisasm)
{
    // the parts, the names, the map and the cubin end with this call: cells of the temporary tier
    ContainerPart *const parts = (ContainerPart *)platform_cell_cleared(
        (embed_word)count + 1u, EMBED_SIZEOF(ContainerPart), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const char **const names = (const char **)platform_cell_cleared(
        (embed_word)count + 1u, EMBED_SIZEOF(const char *), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const of = (unsigned int *)platform_cell_cleared(
        (embed_word)count + 1u, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long total = 0ULL;
    unsigned int retained = 0u;
    for (unsigned int at = 0u; (parts != EMBED_NULL) && (names != EMBED_NULL) && (of != EMBED_NULL) && (at < count);
         at += 1u)
    {
        if (codes[at].aside)
        {
            continue;
        }
        parts[retained] = (ContainerPart){codes[at].kernel, codes[at].code,      codes[at].size, 0u,
                                          codes[at].exits,  codes[at].exit_count};
        names[retained] = codes[at].kernel;
        of[retained] = at;
        total += codes[at].size;
        retained += 1u;
    }
    // every section may move by its alignment, and every part's attributes grow by four bytes an exit
    const unsigned long long room = (pattern_size * 2ULL) + (total * 2ULL) + 1048576ULL;
    unsigned char *const cubin =
        (unsigned char *)platform_cell_taken((embed_word)room, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long cubin_size = 0ULL;
    const CubinKernels kernels = {pattern, pattern_size, parts, retained};
    char path[1400];
    int read = (parts != EMBED_NULL) && (names != EMBED_NULL) && (of != EMBED_NULL) && (cubin != EMBED_NULL) &&
               (retained != 0u) && cubin_kernels_write(&kernels, cubin, room, &cubin_size) &&
               (qry_member_streamed("cubin_listing_cubin", cubin, cubin_size, path, EMBED_SIZEOF(path)) != 0ULL) &&
               (listing_read(nvdisasm, EMBED_NULL, path) == 0);
    platform_cell_released(cubin, platform_place_g_program_owner);
    CubinListingCut cut;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &cut, .bytes = EMBED_SIZEOF(cut), .val = 0);
    read = read && cubin_listing_cut(s_output, (embed_word)s_output_size, names, retained, &cut);
    for (unsigned int at = 0u; read && (at < retained); at += 1u)
    {
        read = cut.found[at];
    }
    // the cut's text is movable: one copy of it, which the cut holds until it ends
    const char *const cut_text = read ? platform_text_bytes(&cut.text) : EMBED_NULL;
    read = read && (cut_text != EMBED_NULL);
    for (unsigned int at = 0u; read && (at < retained); at += 1u)
    {
        char name[96];
        {
            VerbaLinea buffer_line = mmgr_line_over(name, EMBED_SIZEOF(name));
            mmgr_line_put(&buffer_line, codes[of[at]].number);
            mmgr_line_put(&buffer_line, ".dis");
            (void)mmgr_line_finish(&buffer_line);
        }
        read = qry_member_append(name, cut_text + cut.start[at], cut.size[at], QRY_ORDINARY) != 0;
    }
    cubin_listing_cut_freed(&cut);
    platform_cell_released(parts, platform_place_g_program_owner);
    platform_cell_released(names, platform_place_g_program_owner);
    platform_cell_released(of, platform_place_g_program_owner);
    return read || (retained == 0u);
}

// the line of `list` at `*at` into `line`, which has room for `room`, with `*at` moved past it. The return is 1, or 0
// at the end of the list
static int listing_line(const unsigned char *list, unsigned long long size, unsigned long long *at, char *line,
                        embed_word room)
{
    if (*at >= size)
    {
        return 0;
    }
    const unsigned char *const end = (const unsigned char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = list + *at,
                                                                       .bytes = (embed_word)(size - *at), .val = '\n');
    embed_word length = (end != EMBED_NULL) ? (embed_word)(end - (list + *at)) : (embed_word)(size - *at);
    const unsigned long long next = *at + length + 1ULL;
    length = ((length != 0u) && (list[*at + length - 1u] == '\r')) ? (length - 1u) : length;
    {
        VerbaLinea buffer_line = mmgr_line_over(line, room);
        mmgr_line_put_max(&buffer_line, (const char *)(list + *at), (embed_word)((int)length));
        (void)mmgr_line_finish(&buffer_line);
    }
    *at = next;
    return 1;
}

int program_main(int count, char **words)
{
    if (count != 6)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line,
                          "orior_cubin_listing <pattern> <kernel prefix> <architecture> <nvdisasm> <codes>");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    const char *const pattern_path = words[1];
    const char *const prefix = words[2];
    const char *const architecture = words[3];
    const char *const nvdisasm = words[4];
    const QryShared *const run = qry_member_run();
    const unsigned char *list = EMBED_NULL;
    unsigned long long list_size = 0ULL;
    const unsigned char *pattern = EMBED_NULL;
    unsigned long long pattern_size = 0ULL;
    if ((run == EMBED_NULL) || !qry_member_blob(words[5], &list, &list_size, EMBED_NULL) ||
        !qry_member_file_blob(pattern_path, &pattern, &pattern_size))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "orior_cubin_listing: no run, no list ");
            mmgr_line_put(&engine_note.line, words[5]);
            mmgr_line_put(&engine_note.line, " in it, or no pattern ");
            mmgr_line_put(&engine_note.line, pattern_path);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    // the count of lines first, one jump from each newline to the next
    unsigned int lines = 0u;
    unsigned long long next = 0ULL;
    while (next < list_size)
    {
        const unsigned char *const end = (const unsigned char *)EMBED_CALL(
            memor.chr, MemoriaCfg, .src = list + next, .bytes = (embed_word)(list_size - next), .val = '\n');
        lines += (end != EMBED_NULL) ? 1u : 0u;
        next = (end != EMBED_NULL) ? ((unsigned long long)(end - list) + 1ULL) : list_size;
    }
    // the codes and their exits end with the command: cells of the temporary tier
    ListedCode *const codes = (ListedCode *)platform_cell_cleared(
        (embed_word)lines + 2u, EMBED_SIZEOF(ListedCode), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (codes == EMBED_NULL)
    {
        return 2;
    }
    // the pattern's own EXIT encoding, read where its first kernel's info specifies its first exit lies
    unsigned long long exit_low = 0ULL;
    int exit_known = 0;
    unsigned int code_count = 0u;
    unsigned long long at = 0ULL;
    char line[1400];
    while (listing_line(list, list_size, &at, line, EMBED_SIZEOF(line)))
    {
        if (line[0] == '\0')
        {
            continue;
        }
        ListedCode *const code = &codes[code_count];
        const char *const forward =
            EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '/');
        const char *const back =
            EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\\');
        const char *const slash =
            ((forward != EMBED_NULL) && ((back == EMBED_NULL) || (forward > back))) ? forward : back;
        const char *const base = (slash != EMBED_NULL) ? (slash + 1) : line;
        const char *const dot =
            EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = base, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '.');
        {
            VerbaLinea buffer_line = mmgr_line_over(code->number, EMBED_SIZEOF(code->number));
            mmgr_line_put_max(
                &buffer_line, base,
                (embed_word)((int)((dot != EMBED_NULL) ? (embed_word)(dot - base)
                                                       : EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = base,
                                                                    .cap = PLATFORM_TEXT_TO_TERMINATOR))));
            (void)mmgr_line_finish(&buffer_line);
        }
        {
            VerbaLinea buffer_line = mmgr_line_over(code->kernel, EMBED_SIZEOF(code->kernel));
            mmgr_line_put(&buffer_line, prefix);
            mmgr_line_put(&buffer_line, code->number);
            (void)mmgr_line_finish(&buffer_line);
        }
        if (!qry_member_file_blob(line, &code->code, &code->size) || ((code->size % 16ULL) != 0ULL))
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "orior_cubin_listing: the code ");
                mmgr_line_put(&engine_note.line, line);
                mmgr_line_put(&engine_note.line, " could not be read, or is no whole count of instructions");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            return 2;
        }
        unsigned long long offset = 0ULL;
        unsigned long long size = 0ULL;
        unsigned int first_exit[1] = {0u};
        if (!exit_known && cubin_code_of(pattern, pattern_size, code->kernel, &offset, &size) &&
            (cubin_exits_read(pattern, pattern_size, code->kernel, first_exit, 1u) == 1u) &&
            ((first_exit[0] + 16ULL) <= size))
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &exit_low, .src = pattern + offset + first_exit[0], .bytes = 8u);
            exit_known = 1;
        }
        code_count += 1u;
    }
    for (unsigned int one = 0u; one < code_count; one += 1u)
    {
        ListedCode *const code = &codes[one];
        unsigned long long offset = 0ULL;
        unsigned long long size = 0ULL;
        const unsigned int room = (unsigned int)(code->size / 16ULL) + 1u;
        code->exits = (unsigned int *)platform_cell_cleared(room, EMBED_SIZEOF(unsigned int),
                                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        code->exit_count = (exit_known && (code->exits != EMBED_NULL))
                               ? cubin_exits_find(code->code, code->size, exit_low, code->exits, room)
                               : 0u;
        // the program reads alone a code whose kernel the pattern does not hold, or that holds no exit
        code->aside = !cubin_code_of(pattern, pattern_size, code->kernel, &offset, &size) || (code->exit_count == 0u);
    }
    s_output_room = ((unsigned long long)code_count * 65536ULL) + 16777216ULL;
    // the output goes back before this call returns: a cell of the temporary tier
    s_output =
        (char *)platform_cell_taken((embed_word)s_output_room, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (s_output == EMBED_NULL)
    {
        return 2;
    }
    // the cubin, read once. Where the vendor stops in it, the call finds the codes that stop it as one raw run, and
    // sets them aside. It then reads the cubin of the rest once more
    int whole = listing_cubin_read(codes, code_count, pattern, pattern_size, nvdisasm);
    if (!whole)
    {
        whole = listing_raw_cleared(codes, code_count, nvdisasm, architecture) &&
                listing_cubin_read(codes, code_count, pattern, pattern_size, nvdisasm);
    }
    // where the cubin of the codes that the raw run read clean still did not read, the call reads every code alone
    for (unsigned int one = 0u; !whole && (one < code_count); one += 1u)
    {
        codes[one].aside = 1;
    }
    unsigned int aside = 0u;
    int reached = 1;
    for (unsigned int one = 0u; one < code_count; one += 1u)
    {
        if (!codes[one].aside)
        {
            continue;
        }
        aside += 1u;
        char path[1400];
        char name[96];
        {
            VerbaLinea buffer_line = mmgr_line_over(name, EMBED_SIZEOF(name));
            mmgr_line_put(&buffer_line, codes[one].number);
            mmgr_line_put(&buffer_line, ".dis");
            (void)mmgr_line_finish(&buffer_line);
        }
        const int streamed = qry_member_streamed("cubin_listing_alone", codes[one].code, codes[one].size, path,
                                                 EMBED_SIZEOF(path)) != 0ULL;
        const int status = streamed ? listing_read(nvdisasm, architecture, path) : -1;
        reached = reached && (status >= 0);
        if (status >= 0)
        {
            qry_member_append(name, s_output, s_output_size, QRY_ORDINARY);
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "orior_cubin_listing: ");
        mmgr_line_decimal(output_line, code_count, 1u);
        mmgr_line_put(output_line, " codes read in ");
        mmgr_line_decimal(output_line, s_starts, 1u);
        mmgr_line_put(output_line, " starts of the vendor, ");
        mmgr_line_decimal(output_line, aside, 1u);
        mmgr_line_put(output_line, " of them read alone");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    for (unsigned int one = 0u; one < code_count; one += 1u)
    {
        platform_cell_released(codes[one].exits, platform_place_g_program_owner);
    }
    platform_cell_released(codes, platform_place_g_program_owner);
    platform_cell_released(s_output, platform_place_g_program_owner);
    return reached ? 0 : 2;
}
