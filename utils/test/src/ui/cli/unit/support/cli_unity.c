// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_unity.c: what impero's Unity suites share
#include "cli_unity.h"
#include "../../../../../../../includes/platform/platform.h"
#include "embed_types.h"

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "includes/base/pool/pool.h"
#include "includes/text/text.h"

// ORIOR_CELLS_OWNERS set: the pool's report and MMgr's owner table written as the process ends, each owner's bytes now
// and its peak
static void owners_written(void)
{
    char requested[8];
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_CELLS_OWNERS",
                    .value_out = requested, .capacity = EMBED_SIZEOF(requested)))
    {
        return;
    }
    static char s_owners[256ULL * 1024ULL];
    VerbaLinea owners = {s_owners, EMBED_SIZEOF(s_owners), 0ULL};
    mmgr_line_put(&owners, "cells pool ");
    pool_usage_write(&owners);
    mmgr_line_ch(&owners, '\n');
    mmgr_line_put(&owners, "cells owners ");
    pool_owners_write(&owners);
    mmgr_line_ch(&owners, '\n');
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 0, .text = owners.out,
               .length = mmgr_line_ok(&owners) ? owners.at : 0ULL);
}

void cli_unity_begun(void)
{
    static int s_begun;
    if (!s_begun)
    {
        (void)pool_made(POOL_BYTES);
        (void)platform_at_close(owners_written);
        s_begun = 1;
    }
}

void cli_unity_folder(const char *name, char *full)
{
    if (!EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = name, .full = full,
                    .capacity = PATH_MAX_LEN))
    {
        memor.cpy(&(MemoriaCfg){.dst = full, .src = name, .bytes = CLI_UNITY_LENGTH(name) + 1ULL});
    }
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = full);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = full);
}

void cli_unity_file(const char *root, const char *name, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = name, .joined = path);
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                        .bytes = text, .size = CLI_UNITY_LENGTH(text)),
                             name);
}

// the folders of one depth that a listing gathers, and how many
#define PAPER_FOLDERS 64u
#define PAPER_DEPTHS 4u
typedef struct
{
    char name[PAPER_FOLDERS][128];
    unsigned int count;
} PaperFolders;

// a folder of a listing kept, where it fits
static void paper_folder_heard(void *context, const char *name, int folder)
{
    PaperFolders *const folders = (PaperFolders *)context;
    const unsigned long long length = CLI_UNITY_LENGTH(name);
    if (folder && (folders->count < PAPER_FOLDERS) && (length < EMBED_SIZEOF(folders->name[0])))
    {
        memor.cpy(&(MemoriaCfg){.dst = folders->name[folders->count], .src = name, .bytes = length + 1ULL});
        folders->count += 1u;
    }
}

// the papers in `folder`, itself `depth` folders deep, given to `heard`
static void papers_walked(const char *folder, unsigned int depth, void (*heard)(void *context, const char *folder),
                          void *context)
{
    static PaperFolders s_folders[PAPER_DEPTHS];
    char path[PATH_MAX_LEN];
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&line, folder);
    mmgr_line_put(&line, "/main.tex");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0ULL);
    unsigned long long size = 0ULL;
    if (platform_file_size(path, &size))
    {
        heard(context, folder);
        return;
    }
    if (depth >= PAPER_DEPTHS)
    {
        return;
    }
    PaperFolders *const folders = &s_folders[depth];
    folders->count = 0u;
    (void)platform_folder_listed(folder, paper_folder_heard, folders);
    for (unsigned int at = 0u; at < folders->count; at += 1u)
    {
        VerbaLinea under = {path, EMBED_SIZEOF(path), 0ULL};
        mmgr_line_put(&under, folder);
        mmgr_line_ch(&under, '/');
        mmgr_line_put(&under, folders->name[at]);
        TEST_ASSERT_TRUE(mmgr_line_finish(&under) != 0ULL);
        papers_walked(path, depth + 1u, heard, context);
    }
}

void cli_unity_papers(void (*heard)(void *context, const char *folder), void *context)
{
    papers_walked("../../theory", 0u, heard, context);
}

void cli_unity_git(const char *root, const char *const *words, unsigned int count)
{
    const char *line[8] = {"git"};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        line[at + 1u] = words[at];
    }
    line[count + 1u] = EMBED_NULL;
    RunResult *const run_result = run_result_alloc();
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int run_result_well =
        EMBED_CALL(words_internal.run, WordsCtx, .words = line, .folder = root, .settings = EMBED_NULL, .count = 0u,
                   .run_result = run_result, .err_msg = &err_msg) &&
        (run_result->code == 0);
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    TEST_ASSERT_TRUE_MESSAGE(run_result_well, words[0]);
}

// the tree a parse writes a test's JSON into, anew at each parse
static Json s_json;

const Json *cli_unity_parsed(const char *text, unsigned long long size, unsigned int *root)
{
    g_platform_guard->buf_release(s_json.node, mmgr_owner_of_buf(platform_pool_series(), s_json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&s_json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    *root = EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &s_json, .text = text,
                       .size = size, .nodes_more = 0u, .text_more = 0ULL, .err_msg = &err_msg, .owner = g_checks_owner);
    return &s_json;
}

void cli_unity_parsed_released(void)
{
    g_platform_guard->buf_release(s_json.node, mmgr_owner_of_buf(platform_pool_series(), s_json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&s_json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
}

const char *cli_unity_member_text(unsigned int node, const char *name)
{
    const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &s_json,
                                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = &s_json, .object = node, .name = name),
                                        .length_pointer = EMBED_NULL);
    return (text != EMBED_NULL) ? text : "";
}

unsigned int cli_unity_finding(unsigned int found, const char *code, const char *part)
{
    for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &s_json,
                                          .array = found, .index = at) != JSON_NONE;
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                            .json_read = &s_json, .array = found, .index = at);
        const char *const message =
            cli_unity_member_text(EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &s_json,
                                             .object = one, .name = "message"),
                                  "value");
        const int code_matches =
            (code == EMBED_NULL) ||
            cellul.eq(&(CatenaFinitaCfg){.src = cli_unity_member_text(one, "code"), .other = code, .cap = POOL_BYTES});
        const int part_matches =
            (part == EMBED_NULL) ||
            (cellul.find(&(CatenaFinitaCfg){
                 .src = message, .cap = POOL_BYTES, .other = part, .other_cap = POOL_BYTES}) != EMBED_NULL);
        if (code_matches && part_matches)
        {
            return one;
        }
    }
    return JSON_NONE;
}

int cli_unity_completes(const Completions *items, const char *label)
{
    for (unsigned int at = 0u; at < items->count; at += 1u)
    {
        const Completion *const item = &items->item[at];
        if ((item->label_size == CLI_UNITY_LENGTH(label)) &&
            (memor.cmp(&(MemoriaCfg){.src = items->text + item->label_at, .other = label, .bytes = item->label_size}) ==
             0))
        {
            return 1;
        }
    }
    return 0;
}

const Completions *cli_unity_build_completed(const char *root, const char *path, const char *text)
{
    static Completions s_items;
    unsigned int line = 0u;
    unsigned int col = 0u;
    for (const char *at = text; at[0] != '\0'; at += 1)
    {
        line += (at[0] == '\n') ? 1u : 0u;
        col = (at[0] == '\n') ? 0u : col + 1u;
    }
    EMBED_CALL(edits_items.completions_begin, EditsItemsCfg, .items = &s_items);
    EMBED_CALL(cli_builds_path.build_complete, CliBuildsPathCfg, .root = root, .path = path, .text = text,
               .size = CLI_UNITY_LENGTH(text), .line = line, .col = col, .items = &s_items);
    return &s_items;
}

void cli_unity_server(const char *name, unsigned int port, char *host, unsigned int *at)
{
    char variable[64];
    VerbaLinea line = {variable, EMBED_SIZEOF(variable), 0ULL};
    mmgr_line_put(&line, "ORIOR_");
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, "_ADDRESS");
    (void)mmgr_line_finish(&line);
    char named[NAME_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = host, .src = "127.0.0.1", .bytes = 10u});
    *at = port;
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = variable, .value_out = named,
                    .capacity = EMBED_SIZEOF(named)))
    {
        return;
    }
    const char *const colon =
        EMBED_CALL(text_byte.last, TextByteCfg, .text = named, .length_value = CLI_UNITY_LENGTH(named), .byte = ':');
    unsigned long long number = 0ULL;
    int digits = (colon != EMBED_NULL) && (colon[1] != '\0');
    for (const char *character = (colon != EMBED_NULL) ? colon + 1 : ""; digits && (character[0] != '\0');
         character += 1)
    {
        // Explicit cast reads the byte as its code point
        digits = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)character[0]}) && (number < 65536ULL);
        number = (number * 10ULL) + (unsigned long long)(character[0] - '0');
    }
    if (digits && (number < 65536ULL))
    {
        named[colon - named] = '\0';
        memor.cpy(&(MemoriaCfg){.dst = host, .src = named, .bytes = CLI_UNITY_LENGTH(named) + 1ULL});
        // a port is below 65536, which an unsigned int represents
        *at = (unsigned int)number;
    }
}

// The cells that fill the temporary tier, their count and their owner
static struct
{
    void *cell[1u << 16u];
    unsigned int count;
    const CellOwner *owner;
} s_unity_fill;

void cli_unity_pool_filled(const CellOwner *owner)
{
    s_unity_fill.count = 0u;
    s_unity_fill.owner = owner;
    for (unsigned long long size = 1ULL << 32u; (size >= 8ULL) && (s_unity_fill.count < (1u << 16u));)
    {
        void *const cell = g_platform_guard->temporary_buf_alloc(size, owner);
        if (cell == EMBED_NULL)
        {
            size /= 2ULL;
            continue;
        }
        s_unity_fill.cell[s_unity_fill.count] = cell;
        s_unity_fill.count += 1u;
    }
}

void cli_unity_pool_emptied(void)
{
    for (unsigned int at = 0u; at < s_unity_fill.count; at += 1u)
    {
        g_platform_guard->buf_release(s_unity_fill.cell[at], s_unity_fill.owner);
    }
    s_unity_fill.count = 0u;
}

// the buffer a suite reads a view's frame into, larger than any frame a suite builds
static _Alignas(16) unsigned char s_unity_frame[1u << 22u];

const ViewFrame *cli_unity_frame(const char *key)
{
    const unsigned long long bytes = view_frame_build(&(ViewAtCfg){.key = key});
    TEST_ASSERT_TRUE(bytes <= EMBED_SIZEOF(s_unity_frame));
    return (bytes != 0ULL) ? view_frame_read(&(ViewAtCfg){
                                 .key = key, .frame_out = s_unity_frame, .capacity = EMBED_SIZEOF(s_unity_frame)})
                           : EMBED_NULL;
}

// One character of Unity's report onto the output line of the platform, which goes out at each end of a line
void cli_unity_output_char(int character)
{
    // Explicit cast takes the character of the report, which Unity gives from 0 to 255
    mmgr_line_ch(platform_line_out(), (char)character);
    if (character == '\n')
    {
        platform_line_out_ended();
    }
}

// The jump of Unity with no C library, on Linux alone (cli_unity_jump.h). Windows and macOS keep their C library's
// setjmp, and their objects are not ELF
#if defined(__linux__)
// the frame of the test that runs, which Unity's TEST_PROTECT saves and its TEST_ABORT restores (cli_unity_jump.h)
static unsigned long long s_jump_frame[CLI_UNITY_FRAME_WORDS];

unsigned long long *cli_unity_jump_frame(void)
{
    return s_jump_frame;
}

#if defined(__aarch64__)
// AAPCS64 5.1.1 and 5.1.2 keep x19 to x28, the frame pointer x29, the link register x30 and the stack pointer. They
// also keep the low halves d8 to d15 of v8 to v15. The jump answers its value, or 1 where the value is 0
__asm__(".text\n"
        ".global cli_unity_setjmp\n"
        ".type cli_unity_setjmp, %function\n"
        "cli_unity_setjmp:\n"
        "    stp x19, x20, [x0, #0]\n"
        "    stp x21, x22, [x0, #16]\n"
        "    stp x23, x24, [x0, #32]\n"
        "    stp x25, x26, [x0, #48]\n"
        "    stp x27, x28, [x0, #64]\n"
        "    stp x29, x30, [x0, #80]\n"
        "    mov x2, sp\n"
        "    str x2, [x0, #104]\n"
        "    stp d8, d9, [x0, #112]\n"
        "    stp d10, d11, [x0, #128]\n"
        "    stp d12, d13, [x0, #144]\n"
        "    stp d14, d15, [x0, #160]\n"
        "    mov w0, #0\n"
        "    ret\n"
        ".size cli_unity_setjmp, . - cli_unity_setjmp\n"
        ".global cli_unity_longjmp\n"
        ".type cli_unity_longjmp, %function\n"
        "cli_unity_longjmp:\n"
        "    ldp x19, x20, [x0, #0]\n"
        "    ldp x21, x22, [x0, #16]\n"
        "    ldp x23, x24, [x0, #32]\n"
        "    ldp x25, x26, [x0, #48]\n"
        "    ldp x27, x28, [x0, #64]\n"
        "    ldp x29, x30, [x0, #80]\n"
        "    ldr x2, [x0, #104]\n"
        "    mov sp, x2\n"
        "    ldp d8, d9, [x0, #112]\n"
        "    ldp d10, d11, [x0, #128]\n"
        "    ldp d12, d13, [x0, #144]\n"
        "    ldp d14, d15, [x0, #160]\n"
        "    cmp w1, #0\n"
        "    csinc w0, w1, wzr, ne\n"
        "    br x30\n"
        ".size cli_unity_longjmp, . - cli_unity_longjmp\n");
#elif defined(__x86_64__)
// the System V ABI of x86-64: rbx, rbp and r12 to r15, the stack pointer past the return address, and the return
// address. The jump answers its value, or 1 where the value is 0
__asm__(".text\n"
        ".global cli_unity_setjmp\n"
        ".type cli_unity_setjmp, @function\n"
        "cli_unity_setjmp:\n"
        "    mov %rbx, 0(%rdi)\n"
        "    mov %rbp, 8(%rdi)\n"
        "    mov %r12, 16(%rdi)\n"
        "    mov %r13, 24(%rdi)\n"
        "    mov %r14, 32(%rdi)\n"
        "    mov %r15, 40(%rdi)\n"
        "    lea 8(%rsp), %rdx\n"
        "    mov %rdx, 48(%rdi)\n"
        "    mov (%rsp), %rdx\n"
        "    mov %rdx, 56(%rdi)\n"
        "    xor %eax, %eax\n"
        "    ret\n"
        ".size cli_unity_setjmp, . - cli_unity_setjmp\n"
        ".global cli_unity_longjmp\n"
        ".type cli_unity_longjmp, @function\n"
        "cli_unity_longjmp:\n"
        "    xor %eax, %eax\n"
        "    cmp $1, %esi\n"
        "    adc %esi, %eax\n"
        "    mov 0(%rdi), %rbx\n"
        "    mov 8(%rdi), %rbp\n"
        "    mov 16(%rdi), %r12\n"
        "    mov 24(%rdi), %r13\n"
        "    mov 32(%rdi), %r14\n"
        "    mov 40(%rdi), %r15\n"
        "    mov 48(%rdi), %rsp\n"
        "    jmp *56(%rdi)\n"
        ".size cli_unity_longjmp, . - cli_unity_longjmp\n");
#endif
#endif
