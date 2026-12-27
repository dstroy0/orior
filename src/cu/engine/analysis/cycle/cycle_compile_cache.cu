// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cycle_compile_cache.cu: the compile and the link, and the PTX header. The images that they build go in the cache of
// the device (platform_device.h)
#include "../../../../../includes/base/error_frame/error_note.h"
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/platform/platform_device.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "cycle_compile_internal.h"
#include "memoria_operor/memoria_operor.h"

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
static inline int cycle_compile_cache_text_order(const char *left, const char *right, embed_word cap)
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

// the target for relocatable cubin, then the target for LTO-IR
static CycleTarget s_cycle_lane_targets[2];

// a log on stderr after `head`
static void cycle_log_noted(const char *head, const char *log)
{
    EngineNote engine_note;
    engine_note_begun(&engine_note);
    mmgr_line_put(&engine_note.line, head);
    mmgr_line_put(&engine_note.line, log);
    mmgr_line_ch(&engine_note.line, '\n');
    engine_note_written(&engine_note);
}

// The source compiled by NVRTC as relocatable code for the device's architecture: a relocatable cubin, or LTO-IR where
// `lto`. 0 where it errors, and its log then goes to stderr where the call reports
int cycle_program_compile(const char *source, const char *name, int major, int minor, int lto, int report,
                          CycleImage *image)
{
    const PlatformDeviceCompiler *const compiler = platform_device_compiler_opened();
    image->bytes = EMBED_NULL;
    image->count = 0ULL;
    void *program = EMBED_NULL;
    if ((compiler == EMBED_NULL) ||
        compiler->create(&program, source, name, 0, EMBED_NULL, EMBED_NULL) != PLATFORM_DEVICE_COMPILER_DONE)
    {
        return 0;
    }
    char architecture[48];
    {
        VerbaLinea buffer_line = mmgr_line_over(architecture, EMBED_SIZEOF(architecture));
        mmgr_line_put(&buffer_line, "--gpu-architecture=sm_");
        mmgr_line_decimal_signed(&buffer_line, major);
        mmgr_line_decimal_signed(&buffer_line, minor);
        (void)mmgr_line_finish(&buffer_line);
    }
    const char *const options[] = {architecture, "--std=c++17", "--relocatable-device-code=true", "-dlto"};
    const int compiled = compiler->compile(program, (lto != 0) ? 4 : 3, options);
    embed_word size = 0u;
    const int sized = (lto != 0) ? compiler->ltoir_size(program, &size) : compiler->cubin_size(program, &size);
    if ((compiled == PLATFORM_DEVICE_COMPILER_DONE) && (sized == PLATFORM_DEVICE_COMPILER_DONE) && (size != 0u))
    {
        image->bytes =
            (unsigned char *)platform_cell_taken(size, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        // NVRTC writes the image as its own bytes, which a char pointer reads
        const int taken = (image->bytes == EMBED_NULL) ? PLATFORM_DEVICE_COMPILER_OUT_OF_MEMORY
                          : (lto != 0)                 ? compiler->ltoir(program, (char *)image->bytes)
                                                       : compiler->cubin(program, (char *)image->bytes);
        image->count = (taken == PLATFORM_DEVICE_COMPILER_DONE) ? size : 0ULL;
        if (taken != PLATFORM_DEVICE_COMPILER_DONE)
        {
            cycle_image_ended(image);
        }
    }
    embed_word log_size = 0u;
    if ((compiled != PLATFORM_DEVICE_COMPILER_DONE) && (report != 0) &&
        (compiler->log_size(program, &log_size) == PLATFORM_DEVICE_COMPILER_DONE) && (log_size > 1u))
    {
        char *const log =
            (char *)platform_cell_taken(log_size, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if ((log != EMBED_NULL) && (compiler->log(program, log) == PLATFORM_DEVICE_COMPILER_DONE))
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  cycle: NVRTC errored ");
            mmgr_line_put(&engine_note.line, name);
            mmgr_line_put(&engine_note.line, " (");
            mmgr_line_decimal_signed(&engine_note.line, (int)compiled);
            mmgr_line_put(&engine_note.line, "):\n");
            mmgr_line_put(&engine_note.line, log);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        platform_cell_released(log, platform_place_g_program_owner);
    }
    compiler->destroy(&program);
    return (image->bytes != EMBED_NULL) ? 1 : 0;
}

// A program's relocatable image linked alone by nvJitLink into one cubin, its resident and its lane in the one text,
// with link-time optimization where `lto`. Where `ptx` the program is PTX's text, NUL and all, which nvJitLink
// assembles as it links. 0 where it errors, and its log then goes to stderr where the call reports
int cycle_program_link(const CycleTarget *lane_target, const void *object, unsigned long long count, int lto, int ptx,
                       int report, CycleImage *cubin)
{
    const PlatformDeviceLinker *const linker = platform_device_linker_opened();
    cubin->bytes = EMBED_NULL;
    cubin->count = 0ULL;
    char architecture[32];
    {
        VerbaLinea buffer_line = mmgr_line_over(architecture, EMBED_SIZEOF(architecture));
        mmgr_line_put(&buffer_line, "-arch=sm_");
        mmgr_line_decimal_signed(&buffer_line, lane_target->major);
        mmgr_line_decimal_signed(&buffer_line, lane_target->minor);
        (void)mmgr_line_finish(&buffer_line);
    }
    const char *options[] = {architecture, "-lto"};
    void *handle = EMBED_NULL;
    if ((linker == EMBED_NULL) || linker->create(&handle, (lto != 0) ? 2u : 1u, options) != PLATFORM_DEVICE_LINKER_DONE)
    {
        return 0;
    }
    const int type = (lto != 0) ? PLATFORM_DEVICE_LINKER_LTOIR : PLATFORM_DEVICE_LINKER_CUBIN;
    const int program_type = (ptx != 0) ? PLATFORM_DEVICE_LINKER_PTX : type;
    embed_word size = 0u;
    const int linked = (linker->add(handle, program_type, object, (embed_word)count, "cycle_program") ==
                        PLATFORM_DEVICE_LINKER_DONE) &&
                       (linker->complete(handle) == PLATFORM_DEVICE_LINKER_DONE) &&
                       (linker->cubin_size(handle, &size) == PLATFORM_DEVICE_LINKER_DONE) && (size != 0u);
    if (linked)
    {
        cubin->bytes =
            (unsigned char *)platform_cell_taken(size, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        cubin->count = size;
        if ((cubin->bytes == EMBED_NULL) || (linker->cubin(handle, cubin->bytes) != PLATFORM_DEVICE_LINKER_DONE))
        {
            cycle_image_ended(cubin);
        }
    }
    embed_word log_size = 0u;
    if (!linked && (report != 0) && (linker->log_size(handle, &log_size) == PLATFORM_DEVICE_LINKER_DONE) &&
        (log_size > 1u))
    {
        char *const log =
            (char *)platform_cell_taken(log_size, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if ((log != EMBED_NULL) && (linker->log(handle, log) == PLATFORM_DEVICE_LINKER_DONE))
        {
            cycle_log_noted("  cycle: nvJitLink errored on a record program:\n", log);
        }
        platform_cell_released(log, platform_place_g_program_owner);
    }
    linker->destroy(&handle);
    return (cubin->bytes != EMBED_NULL) ? 1 : 0;
}

// the most bytes of the target's text, its prelude among them
#define CYCLE_TARGET_SOURCE_BYTES (1ULL << 24u)

// the target for the device and the type of link, named once a process; it builds nothing and is always ready
const CycleTarget *cycle_target(int major, int minor, int lto, int report)
{
    CycleTarget *const lane_target = &s_cycle_lane_targets[(lto != 0) ? 1 : 0];
    if ((lane_target->tried != 0) && (lane_target->major == major) && (lane_target->minor == minor))
    {
        return lane_target;
    }
    // a text with no max has not begun: it begins at the target's first naming
    if (lane_target->source.max == 0ULL)
    {
        platform_text_begun(&lane_target->source, CYCLE_TARGET_SOURCE_BYTES, platform_place_g_program_owner,
                            PLATFORM_TIER_MOVABLE);
    }
    lane_target->tried = 1;
    lane_target->ready = 1;
    lane_target->major = major;
    lane_target->minor = minor;
    platform_text_reset(&lane_target->source);
    cycle_target_source(major, minor, lto, &lane_target->source);
    lane_target->hash =
        cycle_source_hash(platform_text_bytes(&lane_target->source), platform_text_size(&lane_target->source));
    if (report != 0)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  cycle: lanes written for sm_");
        mmgr_line_decimal_signed(&engine_note.line, major);
        mmgr_line_decimal_signed(&engine_note.line, minor);
        mmgr_line_put(&engine_note.line, " as ");
        mmgr_line_put(&engine_note.line, (lto != 0) ? "LTO-IR" : "relocatable cubin");
        mmgr_line_put(&engine_note.line, " against ");
        mmgr_line_hex(&engine_note.line, lane_target->hash, 16u);
        mmgr_line_put(&engine_note.line, ", each with its own resident");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    return lane_target;
}

// The first line of `ptx` that opens with `opening` copied onto `lines` with a newline after it: 1, or 0 where no line
// opens so
static int cycle_ptx_header_line(const char *ptx, const char *opening, VerbaLinea *lines)
{
    const embed_word opening_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = opening, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const char *line = ptx;
    while (*line != '\0')
    {
        const char *const end =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\n');
        // a line ends past its start, and its length is never negative
        const embed_word length = (end != EMBED_NULL) ? (embed_word)(end - line)
                                                      : EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line,
                                                                   .cap = PLATFORM_TEXT_TO_TERMINATOR);
        if ((length >= opening_length) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = line, .other = opening, .bytes = opening_length) == 0))
        {
            (void)mmgr_line_put_n(lines, line, length);
            mmgr_line_ch(lines, '\n');
            return 1;
        }
        line = (end != EMBED_NULL) ? (end + 1) : (line + length);
    }
    return 0;
}

// The .version, .target and .address_size lines of a PTX text, the first of each, in that order, into `lines`, `bytes`
// of it. Empty where one is not there or the address size is not 64, the size the lane's pointers take
static void cycle_ptx_header_lines(const char *ptx, char *lines, embed_word bytes)
{
    VerbaLinea written = mmgr_line_over(lines, bytes);
    char address[32];
    VerbaLinea address_line = mmgr_line_over(address, EMBED_SIZEOF(address));
    const int complete = cycle_ptx_header_line(ptx, ".version ", &written) &&
                         cycle_ptx_header_line(ptx, ".target ", &written) &&
                         cycle_ptx_header_line(ptx, ".address_size ", &address_line);
    (void)mmgr_line_finish(&address_line);
    const int wide =
        complete && (cycle_compile_cache_text_order(address, ".address_size 64\n", EMBED_SIZEOF(address)) == 0);
    mmgr_line_put(&written, address);
    (void)mmgr_line_finish(&written);
    if ((wide == 0) || (mmgr_line_ok(&written) == 0))
    {
        lines[0] = '\0';
    }
}

static CyclePtxHeader s_cycle_ptx_header;

// the bytes of the question put to NVRTC for PTX's header, its terminator among them
#define CYCLE_PTX_QUESTION_BYTES 256u

// the header's three lines; empty where NVRTC gives no answer, which leaves programs to the C source
const char *cycle_ptx_header(int major, int minor, int report)
{
    CyclePtxHeader *const header = &s_cycle_ptx_header;
    if ((header->tried != 0) && (header->major == major) && (header->minor == minor))
    {
        return header->lines;
    }
    header->tried = 1;
    header->major = major;
    header->minor = minor;
    header->lines[0] = '\0';
    const PlatformDeviceCompiler *const compiler = platform_device_compiler_opened();
    if ((compiler == EMBED_NULL) || (compiler->ptx_size == EMBED_NULL) || (compiler->ptx == EMBED_NULL))
    {
        return header->lines;
    }
    char question[CYCLE_PTX_QUESTION_BYTES];
    {
        VerbaLinea question_line = mmgr_line_over(question, EMBED_SIZEOF(question));
        mmgr_line_put(&question_line, "// PTX's header, requested for sm_");
        mmgr_line_decimal_signed(&question_line, major);
        mmgr_line_decimal_signed(&question_line, minor);
        mmgr_line_put(&question_line, " of NVRTC ");
        mmgr_line_decimal_signed(&question_line, compiler->major);
        mmgr_line_put(&question_line, ".");
        mmgr_line_decimal_signed(&question_line, compiler->minor);
        mmgr_line_ch(&question_line, '\n');
        mmgr_line_put(&question_line, "extern \"C\" __global__ void cycle_probe(void)\n{\n}\n");
        (void)mmgr_line_finish(&question_line);
    }
    const unsigned long long question_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = question, .cap = EMBED_SIZEOF(question));
    CycleImage answer = {EMBED_NULL, 0ULL};
    const int found = platform_device_image_found(question, question_length, &answer.bytes, &answer.count);
    if (found != 0)
    {
        VerbaLinea answer_line = mmgr_line_over(header->lines, EMBED_SIZEOF(header->lines));
        (void)mmgr_line_put_n(&answer_line, (const char *)answer.bytes, (embed_word)answer.count);
        (void)mmgr_line_finish(&answer_line);
        if (mmgr_line_ok(&answer_line) == 0)
        {
            header->lines[0] = '\0';
        }
    }
    cycle_image_ended(&answer);
    void *program = EMBED_NULL;
    if (!found && (compiler->create(&program, question, "cycle_probe.cu", 0, EMBED_NULL, EMBED_NULL) ==
                   PLATFORM_DEVICE_COMPILER_DONE))
    {
        char architecture[48];
        {
            VerbaLinea buffer_line = mmgr_line_over(architecture, EMBED_SIZEOF(architecture));
            mmgr_line_put(&buffer_line, "--gpu-architecture=compute_");
            mmgr_line_decimal_signed(&buffer_line, major);
            mmgr_line_decimal_signed(&buffer_line, minor);
            (void)mmgr_line_finish(&buffer_line);
        }
        const char *const options[] = {architecture};
        embed_word size = 0u;
        if ((compiler->compile(program, 1, options) == PLATFORM_DEVICE_COMPILER_DONE) &&
            (compiler->ptx_size(program, &size) == PLATFORM_DEVICE_COMPILER_DONE) && (size > 1u))
        {
            char *const ptx =
                (char *)platform_cell_taken(size, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
            if ((ptx != EMBED_NULL) && (compiler->ptx(program, ptx) == PLATFORM_DEVICE_COMPILER_DONE))
            {
                ptx[size - 1u] = '\0';
                cycle_ptx_header_lines(ptx, header->lines, EMBED_SIZEOF(header->lines));
            }
            platform_cell_released(ptx, platform_place_g_program_owner);
        }
        compiler->destroy(&program);
        if (header->lines[0] != '\0')
        {
            platform_device_image_kept(
                question, question_length, header->lines,
                EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = header->lines, .cap = EMBED_SIZEOF(header->lines)));
        }
    }
    if (report != 0)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  cycle: PTX's header for sm_");
        mmgr_line_decimal_signed(&engine_note.line, major);
        mmgr_line_decimal_signed(&engine_note.line, minor);
        mmgr_line_put(&engine_note.line, " ");
        mmgr_line_put(&engine_note.line, found ? "read from the cache" : "requested from NVRTC");
        mmgr_line_put(&engine_note.line, ": ");
        mmgr_line_put(&engine_note.line, (header->lines[0] == '\0') ? "none" : header->lines);
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    return header->lines;
}
