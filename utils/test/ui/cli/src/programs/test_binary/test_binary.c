// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_binary.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/programs/binary.c
//
// The case builds small Windows programs: a header of DOS and of PE, one section, and the tables of imports and of
// delay-loaded imports. Their libraries lie in folders of the case: beside the program, in a Windows folder, and on two
// PATHs. Stand-ins take the environment, the system's PATH and the read of ELF
#include "includes/develop/toolchains/toolchains.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/programs/binary.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// whether each stand-in below calls the tree's own part, for the cases that read a program on Windows itself
static int s_tree_own;

// the Windows folder that SystemRoot names, EMBED_NULL where the environment names none
static const char *s_windows;

static int environment_given(const QueryNameValueCtx *args)
{
    if (s_tree_own)
    {
        return query_name_value_internal.environment_read(args);
    }
    if (s_windows == EMBED_NULL)
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->value_out, .src = s_windows, .cap = args->capacity});
    return 1;
}

static const QueryNameValueNs s_test_environment = {.environment_read = environment_given};

// the folders of the system's PATH
static ToolchainsFolders s_system_folders;

static ToolchainsFolders system_folders_given(void)
{
    return s_tree_own ? toolchains_system_folders() : s_system_folders;
}

// what a read of ELF answers
static int s_elf_read;

static int elf_read_given(const CliBinaryPathReportCfg *args)
{
    return s_tree_own ? cli_binary_path_report.elf_read(args) : s_elf_read;
}

static const CliBinaryPathReportNs s_test_elf = {.elf_read = elf_read_given};

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses each temporary cell of `s_refused_size` bytes and each movable cell of
// `s_movable_refused` bytes. A size of 0 refuses none
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
static embed_word s_refused_size;
static embed_word s_movable_refused;

static void *temporary_refused(embed_word size, const CellOwner *owner)
{
    return ((s_refused_size != 0u) && (size == s_refused_size)) ? EMBED_NULL
                                                                : pool_guard()->temporary_buf_alloc(size, owner);
}

static const CarcerMovableEntry *movable_refused(embed_word size, const CellOwner *owner)
{
    return ((s_movable_refused != 0u) && (size == s_movable_refused)) ? EMBED_NULL
                                                                      : pool_guard()->movable_buf_alloc(size, owner);
}

// the source compiled here, with the test's environment, system PATH, read of ELF and guard
#define g_platform_guard s_test_guard
#define query_name_value_internal s_test_environment
#define toolchains_system_folders system_folders_given
#define cli_binary_path_report s_test_elf
#include "ui/cli/src/programs/binary.c"
#undef g_platform_guard
#undef query_name_value_internal
#undef toolchains_system_folders
#undef cli_binary_path_report

// ---- the programs of the case ----

// The shape of a program: its machine and its optional header's magic, its imports and its delay-loaded imports, each
// EMBED_NULL after the last. Then the place of its imports' table, its sections, and the bytes cut from its end
typedef struct
{
    unsigned int machine;
    unsigned int magic;
    const char *const *imports;
    const char *const *delayed;
    unsigned int imports_rva;
    unsigned int sections;
    unsigned long long size;
} PeShape;

// `value` put at `at` as `width` bytes, the low byte first
static void number_put(unsigned char *bytes, unsigned long long at, unsigned long long value, unsigned int width)
{
    for (unsigned int byte = 0u; byte < width; byte += 1u)
    {
        bytes[at + byte] = (unsigned char)((value >> (8u * byte)) & 0xFFu);
    }
}

// a program of `shape` built into `bytes`, 3072 bytes: its size
static unsigned long long pe_made(unsigned char *bytes, const PeShape *shape)
{
    memor.set(&(MemoriaCfg){.dst = bytes, .val = 0, .bytes = 3072u});
    bytes[0] = 'M';
    bytes[1] = 'Z';
    number_put(bytes, 0x3cu, 0x80u, 4u);
    memor.cpy(&(MemoriaCfg){.dst = &bytes[0x80], .src = "PE\0\0", .bytes = 4u});
    number_put(bytes, 0x84u, shape->machine, 2u);
    number_put(bytes, 0x86u, shape->sections, 2u);
    number_put(bytes, 0x94u, 0xF0u, 2u);
    number_put(bytes, 0x98u, shape->magic, 2u);
    // the directories after the optional header's fields, and the section's table after the optional header
    const unsigned long long directories = 0x98u + ((shape->magic == 0x10bu) ? 96u : 112u);
    number_put(bytes, directories + 8u, shape->imports_rva, 4u);
    number_put(bytes, directories + 104u, (shape->delayed != EMBED_NULL) ? 0x1200u : 0u, 4u);
    number_put(bytes, 0x188u + 8u, 0x1000u, 4u);
    number_put(bytes, 0x188u + 12u, 0x1000u, 4u);
    number_put(bytes, 0x188u + 16u, 0x800u, 4u);
    number_put(bytes, 0x188u + 20u, 0x400u, 4u);
    // a second section whose raw bytes pass its virtual ones, where the shape counts two
    number_put(bytes, 0x188u + 40u + 8u, 0x10u, 4u);
    number_put(bytes, 0x188u + 40u + 12u, 0x3000u, 4u);
    number_put(bytes, 0x188u + 40u + 16u, 0x20u, 4u);
    number_put(bytes, 0x188u + 40u + 20u, 0xB00u, 4u);
    unsigned int name = 0u;
    for (unsigned int at = 0u; (shape->imports != EMBED_NULL) && (shape->imports[at] != EMBED_NULL);
         at += 1u, name += 1u)
    {
        number_put(bytes, 0x400u + (20u * at) + 12u, 0x1400u + (32u * name), 4u);
        memor.cpy(&(MemoriaCfg){.dst = &bytes[0x800u + (32u * name)],
                                .src = shape->imports[at],
                                .bytes = CLI_UNITY_LENGTH(shape->imports[at])});
    }
    for (unsigned int at = 0u; (shape->delayed != EMBED_NULL) && (shape->delayed[at] != EMBED_NULL);
         at += 1u, name += 1u)
    {
        number_put(bytes, 0x600u + (32u * at) + 4u, 0x1400u + (32u * name), 4u);
        memor.cpy(&(MemoriaCfg){.dst = &bytes[0x800u + (32u * name)],
                                .src = shape->delayed[at],
                                .bytes = CLI_UNITY_LENGTH(shape->delayed[at])});
    }
    return (shape->size != 0ULL) ? shape->size : 3072ULL;
}

// the shape of a 64-bit program with `imports`
static PeShape pe_of(const char *const *imports)
{
    return (PeShape){0x8664u, 0x20bu, imports, EMBED_NULL, 0x1000u, 1u, 0ULL};
}

// a program of `shape` written as `name` in `folder`
static void pe_written(const char *folder, const char *name, const PeShape *shape)
{
    static unsigned char bytes[3072];
    const unsigned long long size = pe_made(bytes, shape);
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = name, .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = bytes, .size = size));
}

// the folders of the case: the program's, Windows', the system's PATH, and orior's PATH
static char s_program[PATH_MAX_LEN];
static char s_win[PATH_MAX_LEN];
static char s_path_folder[PATH_MAX_LEN];
static char s_orior_folder[PATH_MAX_LEN];
static const CarcerMovableEntry *s_orior_cell;

// a movable cell of one folder, `folder`
static const CarcerMovableEntry *folder_cell(const char *folder)
{
    const CarcerMovableEntry *const cell = pool_guard()->movable_buf_alloc(PATH_MAX_LEN, g_programs_owner);
    char text[PATH_MAX_LEN] = {0};
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = text, .src = folder, .cap = EMBED_SIZEOF(text)});
    (void)pool_guard()->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = text, .bytes = PATH_MAX_LEN});
    return cell;
}

// the report of the case, and why a read failed
static CliBinaryReport s_report;
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, EMBED_SIZEOF(s_why), 0ULL};

// the program `name` of the program's folder read: what the read answers
static int read_of(const char *name)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_program, .relative = name, .joined = path);
    s_err.at = 0ULL;
    const int read = cli_binary_read(&(CliBinaryPathOriorPathCfg){
        .path = path, .orior_path = s_orior_cell, .count = 1u, .report = &s_report, .err_msg = &s_err});
    (void)mmgr_line_finish(&s_err);
    return read;
}

// the library of the report named `name`, EMBED_NULL where it has none
static const CliLibrary *library_of(const char *name)
{
    for (unsigned int at = 0u; at < s_report.libraries; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = s_report.library[at].name, .other = name, .cap = NAME_MAX_LEN}))
        {
            return &s_report.library[at];
        }
    }
    return EMBED_NULL;
}

// The folder `name` of Windows into `out`, joined as Windows joins it, with a backslash. On this system the backslash
// is part of one name beside the Windows folder of the case
static void windows_folder(const char *name, char *out)
{
    VerbaLinea line = {out, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, s_win);
    mmgr_line_ch(&line, '\\');
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
}

// `text` written as the file `name` in `folder`
static void file_put(const char *folder, const char *name, const char *text)
{
    cli_unity_file(folder, name, text);
}

// ---- the fixture of the first suite of binary.c ----

// the bytes of a program made here
#define BINARY_CAPACITY 0x1400u

static unsigned char s_bytes[BINARY_CAPACITY];
static char s_error[512];
static VerbaLinea s_err_msg;

// `value` written little-endian, `width` bytes of it, at `at`
static void number_append(unsigned int at, unsigned long long value, unsigned int width)
{
    for (unsigned int each = 0u; each < width; each += 1u)
    {
        // a byte of the number, its low eight bits
        s_bytes[at + each] = (unsigned char)((value >> (8u * each)) & 0xffu);
    }
}

// a Windows program of one section that imports the `count` names, the last of them delay-loaded, into s_bytes
static void windows_program_written(const char *const *names, unsigned int count)
{
    memor.set(&(MemoriaCfg){.dst = s_bytes, .val = 0, .bytes = EMBED_SIZEOF(s_bytes)});
    memor.cpy(&(MemoriaCfg){.dst = s_bytes, .src = "MZ", .bytes = 2u});
    number_append(0x3Cu, 0x80u, 4u);
    memor.cpy(&(MemoriaCfg){.dst = s_bytes + 0x80u, .src = "PE\0\0", .bytes = 4u});
    number_append(0x84u, 0x8664u, 2u);
    number_append(0x86u, 1u, 2u);
    number_append(0x94u, 240u, 2u);
    number_append(0x98u, 0x20bu, 2u);
    const unsigned int section = 0x98u + 240u;
    number_append(section + 8u, 0x1000u, 4u);
    number_append(section + 12u, 0x1000u, 4u);
    number_append(section + 16u, 0x1000u, 4u);
    number_append(section + 20u, 0x400u, 4u);
    const unsigned int directories = 0x98u + 112u;
    number_append(directories + 8u, 0x1000u, 4u);
    number_append(directories + 13u * 8u, 0x1200u, 4u);
    unsigned int name_rva = 0x1300u;
    for (unsigned int index = 0u; index + 1u < count; index += 1u)
    {
        number_append(0x400u + index * 20u + 12u, name_rva, 4u);
        memor.cpy(&(MemoriaCfg){.dst = s_bytes + (name_rva - 0x1000u + 0x400u),
                                .src = names[index],
                                .bytes = CLI_UNITY_LENGTH(names[index])});
        // a name of a dozen characters is far below what an unsigned int counts
        name_rva += (unsigned int)CLI_UNITY_LENGTH(names[index]) + 1u;
    }
    number_append(0x600u, 1u, 4u);
    number_append(0x604u, name_rva, 4u);
    memor.cpy(&(MemoriaCfg){.dst = s_bytes + (name_rva - 0x1000u + 0x400u),
                            .src = names[count - 1u],
                            .bytes = CLI_UNITY_LENGTH(names[count - 1u])});
}

#if defined(_WIN32)
static char s_main_program[PATH_MAX_LEN];
static char s_app[PATH_MAX_LEN];

// the reader finds the library `name` of the report as `found`, and `by` loads it where `by` is not EMBED_NULL
static void assert_found(const char *name, unsigned int found, const char *by)
{
    const CliLibrary *library = EMBED_NULL;
    for (unsigned int at = 0u; (library == EMBED_NULL) && (at < s_report.libraries); at += 1u)
    {
        library = cellul.eq(&(CatenaFinitaCfg){.src = s_report.library[at].name, .other = name, .cap = POOL_BYTES})
                      ? &s_report.library[at]
                      : EMBED_NULL;
    }
    TEST_ASSERT_NOT_NULL_MESSAGE(library, name);
    TEST_ASSERT_EQUAL_UINT(found, library->found);
    if (by != EMBED_NULL)
    {
        TEST_ASSERT_EQUAL_STRING(by, library->by);
    }
}

// a program that imports a library in the folders of orior, which imports a library that is not there, read into
// s_report
static void program_read(void)
{
    static const char *const s_main[3] = {"kernel32.dll", "helper.dll", "nowhere.dll"};
    static const char *const s_helper[2] = {"kernel32.dll", "deeper.dll"};
    static char s_dir[PATH_MAX_LEN];
    static char s_tools[1][PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    // the system's own environment and folders read the program
    s_tree_own = 1;
    cli_unity_folder("binary", s_dir);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_dir, .relative = "app", .joined = s_app);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_dir, .relative = "tools", .joined = s_tools[0]);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = s_app));
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = s_tools[0]));
    windows_program_written(s_helper, 2u);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_tools[0], .relative = "helper.dll", .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = s_bytes, .size = EMBED_SIZEOF(s_bytes)));
    windows_program_written(s_main, 3u);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_app, .relative = "main.exe", .joined = s_main_program);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx,
                                .path = s_main_program, .bytes = s_bytes, .size = EMBED_SIZEOF(s_bytes)));
    // the tools folder handed as orior's PATH in a movable cell, as the process hands its folders
    const CarcerMovableEntry *const folders = g_platform_guard->movable_buf_alloc(PATH_MAX_LEN, g_text_owner);
    TEST_ASSERT_NOT_NULL(folders);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = folders, .offset = 0u, .src = s_tools[0], .bytes = PATH_MAX_LEN});
    const int read = EMBED_CALL(cli_binary_path_orior_path.read, CliBinaryPathOriorPathCfg, .path = s_main_program,
                                .orior_path = folders, .count = 1u, .report = &s_report, .err_msg = &s_err_msg);
    (void)g_platform_guard->movable_buf_release(folders, g_text_owner);
    TEST_ASSERT_TRUE(read);
}
#endif

void setUp(void)
{
    cli_unity_begun();
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_refused;
    s_guard.movable_buf_alloc = movable_refused;
    s_refused_size = 0u;
    s_movable_refused = 0u;
    s_elf_read = 1;
    s_tree_own = 0;
    s_err_msg = (VerbaLinea){s_error, EMBED_SIZEOF(s_error), 0ULL};
    cli_unity_folder("binary_program", s_program);
    cli_unity_folder("binary_windows", s_win);
    cli_unity_folder("binary_path", s_path_folder);
    cli_unity_folder("binary_orior", s_orior_folder);
    // the Windows folders beside the case's folder, made empty
    char system32[PATH_MAX_LEN];
    char wow[PATH_MAX_LEN];
    windows_folder("System32", system32);
    windows_folder("SysWOW64", wow);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = system32));
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = wow));
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = system32));
    s_windows = s_win;
    s_system_folders = (ToolchainsFolders){folder_cell(s_path_folder), 1u};
    s_orior_cell = folder_cell(s_orior_folder);
    memor.set(&(MemoriaCfg){.dst = &s_report, .val = 0, .bytes = EMBED_SIZEOF(s_report)});
    s_err.at = 0ULL;
    s_why[0] = '\0';
}

void tearDown(void)
{
    (void)pool_guard()->movable_buf_release(s_system_folders.cell, g_programs_owner);
    (void)pool_guard()->movable_buf_release(s_orior_cell, g_programs_owner);
    cli_unity_pool_emptied();
}

// ---- the numbers and the texts of a file ----

void test_a_number_is_read_low_byte_first_within_the_bytes(void)
{
    static const unsigned char bytes[4] = {0x34u, 0x12u, 0x78u, 0x56u};
    TEST_ASSERT_EQUAL_UINT64(0x56781234ULL, cli_binary_number(&(CliBinaryBytesSizeCfg){
                                                .bytes = bytes, .size = 4ULL, .at = 0ULL, .width = 4u}));
    TEST_ASSERT_EQUAL_UINT64(
        0ULL, cli_binary_number(&(CliBinaryBytesSizeCfg){.bytes = bytes, .size = 4ULL, .at = 2ULL, .width = 4u}));
}

void test_a_text_is_read_to_its_zero_within_the_bytes_and_its_room(void)
{
    static const unsigned char bytes[8] = {'a', 'b', 0u, 'c', 'd'};
    char out[4];
    TEST_ASSERT_TRUE(cli_binary_text(
        &(CliBinaryBytesCfg){.bytes = bytes, .size = 8ULL, .at = 0ULL, .out = out, .capacity = EMBED_SIZEOF(out)}));
    TEST_ASSERT_EQUAL_STRING("ab", out);
    TEST_ASSERT_FALSE(cli_binary_text(
        &(CliBinaryBytesCfg){.bytes = bytes, .size = 5ULL, .at = 3ULL, .out = out, .capacity = EMBED_SIZEOF(out)}));
    TEST_ASSERT_FALSE(cli_binary_text(
        &(CliBinaryBytesCfg){.bytes = bytes, .size = 8ULL, .at = 8ULL, .out = out, .capacity = EMBED_SIZEOF(out)}));
    TEST_ASSERT_FALSE(
        cli_binary_text(&(CliBinaryBytesCfg){.bytes = bytes, .size = 8ULL, .at = 0ULL, .out = out, .capacity = 2ULL}));
}

// ---- the imports of a program ----

// the imports of the program of `shape`, `capacity` at most, into `names`: what the read answers
static char s_names[8][NAME_MAX_LEN];

static int imports_of(const PeShape *shape, unsigned int capacity)
{
    static unsigned char bytes[3072];
    const unsigned long long size = pe_made(bytes, shape);
    unsigned int machine = 0u;
    s_err.at = 0ULL;
    const int count = cli_pe_imports(&(CliBinaryErrMsgCfg){.bytes = bytes,
                                                           .size = size,
                                                           .machine = &machine,
                                                           .names = s_names,
                                                           .count_i32 = 0,
                                                           .capacity_u32 = capacity,
                                                           .err_msg = &s_err});
    (void)mmgr_line_finish(&s_err);
    return count;
}

void test_the_imports_and_the_delay_loaded_imports_are_read_once_each(void)
{
    static const char *const imports[4] = {"A.dll", "b.dll", "a.DLL", EMBED_NULL};
    static const char *const delayed[2] = {"late.dll", EMBED_NULL};
    PeShape shape = pe_of(imports);
    shape.delayed = delayed;
    TEST_ASSERT_EQUAL_INT(3, imports_of(&shape, 8u));
    TEST_ASSERT_EQUAL_STRING("A.dll", s_names[0]);
    TEST_ASSERT_EQUAL_STRING("late.dll", s_names[2]);
    TEST_ASSERT_EQUAL_INT(1, imports_of(&shape, 1u));
    // a program of 32 bits, whose directories sit 16 bytes sooner, and a second section of more raw than virtual bytes
    shape.magic = 0x10bu;
    shape.machine = 0x14cu;
    shape.sections = 2u;
    TEST_ASSERT_EQUAL_INT(3, imports_of(&shape, 8u));
}

void test_a_program_whose_path_passes_the_room_of_a_path_is_refused(void)
{
    static char s_long[PATH_MAX_LEN + 1u];
    for (unsigned int at = 0u; at < PATH_MAX_LEN; at += 1u)
    {
        s_long[at] = 'p';
    }
    s_long[PATH_MAX_LEN] = '\0';
    s_err.at = 0ULL;
    TEST_ASSERT_FALSE(cli_binary_read(&(CliBinaryPathOriorPathCfg){
        .path = s_long, .orior_path = s_orior_cell, .count = 1u, .report = &s_report, .err_msg = &s_err}));
    (void)mmgr_line_finish(&s_err);
    CLI_TEST_ASSERT_CONTAINS(": its path is longer than impero reads a program at", s_why);
}

void test_a_file_that_is_no_windows_program_says_why(void)
{
    PeShape shape = pe_of(EMBED_NULL);
    shape.size = 0x3fULL;
    TEST_ASSERT_EQUAL_INT(-1, imports_of(&shape, 8u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("binary.file-ends-inside-headers"), s_why);
    shape.size = 0x82ULL;
    TEST_ASSERT_EQUAL_INT(-1, imports_of(&shape, 8u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("binary.file-not-windows-executable"), s_why);
    shape.size = 0ULL;
    shape.magic = 0x107u;
    TEST_ASSERT_EQUAL_INT(-1, imports_of(&shape, 8u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("binary.impero-does-not-support"), s_why);
    // the signature of a program of 16 bits where PE's goes
    static unsigned char bytes[3072];
    shape.magic = 0x20bu;
    (void)pe_made(bytes, &shape);
    bytes[0x80] = 'N';
    unsigned int machine = 0u;
    s_err.at = 0ULL;
    TEST_ASSERT_EQUAL_INT(-1, cli_pe_imports(&(CliBinaryErrMsgCfg){.bytes = bytes,
                                                                   .size = 3072ULL,
                                                                   .machine = &machine,
                                                                   .names = s_names,
                                                                   .count_i32 = 0,
                                                                   .capacity_u32 = 8u,
                                                                   .err_msg = &s_err}));
}

void test_a_table_outside_the_sections_or_cut_short_reads_none_past_it(void)
{
    static const char *const imports[2] = {"a.dll", EMBED_NULL};
    PeShape shape = pe_of(imports);
    shape.imports_rva = 0x9000u;
    TEST_ASSERT_EQUAL_INT(0, imports_of(&shape, 8u));
    shape.imports_rva = 0x500u;
    TEST_ASSERT_EQUAL_INT(0, imports_of(&shape, 8u));
    shape.imports_rva = 0u;
    TEST_ASSERT_EQUAL_INT(0, imports_of(&shape, 8u));
    // a file that ends inside the first entry of the table, and one that ends inside the section's table
    shape.imports_rva = 0x1000u;
    shape.size = 0x408ULL;
    TEST_ASSERT_EQUAL_INT(0, imports_of(&shape, 8u));
    shape.size = 0x190ULL;
    TEST_ASSERT_EQUAL_INT(0, imports_of(&shape, 8u));
}

void test_an_entry_whose_name_is_none_or_outside_the_file_is_passed_over(void)
{
    static unsigned char bytes[3072];
    static const char *const imports[3] = {"a.dll", "b.dll", EMBED_NULL};
    PeShape shape = pe_of(imports);
    (void)pe_made(bytes, &shape);
    unsigned int machine = 0u;
    // the first name's place outside every section, and the second name with no zero before the file's end
    number_put(bytes, 0x400u + 12u, 0x9000u, 4u);
    memor.set(&(MemoriaCfg){.dst = &bytes[0x820], .val = 'b', .bytes = 3072u - 0x820u});
    TEST_ASSERT_EQUAL_INT(0, cli_pe_imports(&(CliBinaryErrMsgCfg){.bytes = bytes,
                                                                  .size = 3072ULL,
                                                                  .machine = &machine,
                                                                  .names = s_names,
                                                                  .count_i32 = 0,
                                                                  .capacity_u32 = 8u,
                                                                  .err_msg = &s_err}));
    // an entry with its other fields set and its name none ends the table
    (void)pe_made(bytes, &shape);
    number_put(bytes, 0x400u + 12u, 0u, 4u);
    number_put(bytes, 0x400u, 7u, 4u);
    TEST_ASSERT_EQUAL_INT(0, cli_pe_imports(&(CliBinaryErrMsgCfg){.bytes = bytes,
                                                                  .size = 3072ULL,
                                                                  .machine = &machine,
                                                                  .names = s_names,
                                                                  .count_i32 = 0,
                                                                  .capacity_u32 = 8u,
                                                                  .err_msg = &s_err}));
}

// ---- the libraries of a program ----

void test_each_library_is_looked_for_where_windows_looks_and_read_in_turn(void)
{
    static const char *const imports[12] = {"a.dll",
                                            "KERNEL32.dll",
                                            "api-ms-win-core.dll",
                                            "ext-ms-x.dll",
                                            "vcruntime140.dll",
                                            "msvcp140d.dll",
                                            "ucrtbased.dll",
                                            "path.dll",
                                            "orior.dll",
                                            "gone.dll",
                                            "A.DLL",
                                            EMBED_NULL};
    static const char *const second[2] = {"b.dll", EMBED_NULL};
    PeShape shape = pe_of(imports);
    pe_written(s_program, "app.exe", &shape);
    shape = pe_of(second);
    pe_written(s_program, "a.dll", &shape);
    char system32[PATH_MAX_LEN];
    windows_folder("System32", system32);
    file_put(system32, "KERNEL32.dll", "k");
    file_put(system32, "vcruntime140.dll", "v");
    file_put(system32, "msvcp140d.dll", "m");
    file_put(s_path_folder, "path.dll", "p");
    file_put(s_orior_folder, "orior.dll", "o");
    TEST_ASSERT_TRUE(read_of("app.exe"));
    static const struct
    {
        const char *name;
        unsigned int found;
    } s_found[9] = {{"a.dll", CLI_FOUND_ADJACENT},
                    {"KERNEL32.dll", CLI_FOUND_SYSTEM},
                    {"vcruntime140.dll", CLI_FOUND_REDISTRIBUTABLE},
                    {"msvcp140d.dll", CLI_FOUND_DEBUG_RUNTIME},
                    {"ucrtbased.dll", CLI_FOUND_DEBUG_RUNTIME},
                    {"path.dll", CLI_FOUND_SYSTEM_PATH},
                    {"orior.dll", CLI_FOUND_ORIOR_PATH},
                    {"gone.dll", CLI_FOUND_MISSING},
                    {"b.dll", CLI_FOUND_MISSING}};
    for (unsigned int at = 0u; at < 9u; at += 1u)
    {
        const CliLibrary *const library = library_of(s_found[at].name);
        TEST_ASSERT_NOT_NULL_MESSAGE(library, s_found[at].name);
        TEST_ASSERT_EQUAL_UINT_MESSAGE(s_found[at].found, library->found, s_found[at].name);
    }
    TEST_ASSERT_EQUAL_UINT(9u, s_report.libraries);
    TEST_ASSERT_EQUAL_STRING("a.dll", library_of("b.dll")->by);
    TEST_ASSERT_EQUAL_STRING("app.exe", library_of("gone.dll")->by);
}

void test_a_program_of_32_bits_on_a_system_of_64_looks_in_syswow64(void)
{
    char wow[PATH_MAX_LEN];
    windows_folder("SysWOW64", wow);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = wow));
    file_put(wow, "wow.dll", "w");
    static const char *const imports[2] = {"wow.dll", EMBED_NULL};
    PeShape shape = pe_of(imports);
    shape.machine = 0x14cu;
    shape.magic = 0x10bu;
    pe_written(s_program, "old.exe", &shape);
    TEST_ASSERT_TRUE(read_of("old.exe"));
    TEST_ASSERT_EQUAL_UINT(CLI_FOUND_SYSTEM, library_of("wow.dll")->found);
    // with no SystemRoot, Windows' own folder takes its place, which holds no such library here
    s_windows = EMBED_NULL;
    TEST_ASSERT_TRUE(read_of("old.exe"));
    TEST_ASSERT_EQUAL_UINT(CLI_FOUND_MISSING, library_of("wow.dll")->found);
}

void test_a_program_that_breaks_its_form_reads_no_library(void)
{
    PeShape shape = pe_of(EMBED_NULL);
    shape.magic = 0x107u;
    pe_written(s_program, "bad.exe", &shape);
    TEST_ASSERT_FALSE(read_of("bad.exe"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("binary.impero-does-not-support"), s_why);
}

void test_a_read_with_no_cell_for_its_names_or_its_queue_reads_what_fits(void)
{
    static const char *const imports[2] = {"gone.dll", EMBED_NULL};
    PeShape shape = pe_of(imports);
    pe_written(s_program, "app.exe", &shape);
    s_refused_size = (embed_word)CLI_BINARY_LIBRARIES * NAME_MAX_LEN;
    TEST_ASSERT_FALSE(read_of("app.exe"));
    s_refused_size = 0u;
    s_movable_refused = CLI_BINARY_QUEUE_FIRST;
    TEST_ASSERT_TRUE(read_of("app.exe"));
    TEST_ASSERT_EQUAL_UINT(0u, s_report.libraries);
}

void test_a_queue_past_its_first_room_grows(void)
{
    static const char *const imports[11] = {"l0.dll", "l1.dll", "l2.dll", "l3.dll", "l4.dll",  "l5.dll",
                                            "l6.dll", "l7.dll", "l8.dll", "l9.dll", EMBED_NULL};
    PeShape shape = pe_of(imports);
    pe_written(s_program, "app.exe", &shape);
    TEST_ASSERT_TRUE(read_of("app.exe"));
    TEST_ASSERT_EQUAL_UINT(10u, s_report.libraries);
    // a queue whose growth finds no cell keeps the records that it has
    s_movable_refused = 2u * CLI_BINARY_QUEUE_FIRST;
    TEST_ASSERT_TRUE(read_of("app.exe"));
    TEST_ASSERT_EQUAL_UINT(8u, s_report.libraries);
}

void test_a_found_library_whose_imports_find_no_room_in_the_queue_queues_what_fits(void)
{
    static const char *const first[2] = {"a.dll", EMBED_NULL};
    static const char *const many[9] = {"m0.dll", "m1.dll", "m2.dll", "m3.dll",  "m4.dll",
                                        "m5.dll", "m6.dll", "m7.dll", EMBED_NULL};
    PeShape shape = pe_of(first);
    pe_written(s_program, "app.exe", &shape);
    shape = pe_of(many);
    pe_written(s_program, "a.dll", &shape);
    // the queue holds a.dll and seven of its imports, and the eighth finds no room to grow
    s_movable_refused = 2u * CLI_BINARY_QUEUE_FIRST;
    TEST_ASSERT_TRUE(read_of("app.exe"));
    TEST_ASSERT_EQUAL_UINT(8u, s_report.libraries);
    TEST_ASSERT_NULL(library_of("m7.dll"));
}

void test_a_report_that_holds_its_most_libraries_takes_no_more(void)
{
    static unsigned char bytes[3072];
    static const char *const imports[2] = {"gone.dll", EMBED_NULL};
    const PeShape shape = pe_of(imports);
    const unsigned long long size = pe_made(bytes, &shape);
    s_report.libraries = CLI_BINARY_LIBRARIES;
    TEST_ASSERT_TRUE(cli_pe_read(&(BinaryCtx){.bytes = bytes,
                                              .size = size,
                                              .path = "app.exe",
                                              .orior_path = EMBED_NULL,
                                              .orior_count = 0u,
                                              .report = &s_report,
                                              .err_msg = &s_err}));
    TEST_ASSERT_EQUAL_UINT(CLI_BINARY_LIBRARIES, s_report.libraries);
}

void test_a_program_named_with_no_folder_or_past_the_room_of_a_path_finds_nothing_beside_it(void)
{
    static unsigned char bytes[3072];
    static const char *const imports[2] = {"gone.dll", EMBED_NULL};
    const PeShape shape = pe_of(imports);
    const unsigned long long size = pe_made(bytes, &shape);
    TEST_ASSERT_TRUE(cli_pe_read(&(BinaryCtx){.bytes = bytes,
                                              .size = size,
                                              .path = "app.exe",
                                              .orior_path = EMBED_NULL,
                                              .orior_count = 0u,
                                              .report = &s_report,
                                              .err_msg = &s_err}));
    TEST_ASSERT_EQUAL_UINT(CLI_FOUND_MISSING, library_of("gone.dll")->found);
    // a folder that leaves no room for the library's name, beside the program and on each PATH
    static char long_path[PATH_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = long_path, .val = 'f', .bytes = PATH_MAX_LEN - 9u});
    memor.cpy(&(MemoriaCfg){.dst = &long_path[PATH_MAX_LEN - 9u], .src = "/app.exe", .bytes = 9u});
    (void)pool_guard()->movable_buf_release(s_orior_cell, g_programs_owner);
    long_path[PATH_MAX_LEN - 9u] = '\0';
    s_orior_cell = folder_cell(long_path);
    long_path[PATH_MAX_LEN - 9u] = '/';
    s_report.libraries = 0u;
    TEST_ASSERT_TRUE(cli_pe_read(&(BinaryCtx){.bytes = bytes,
                                              .size = size,
                                              .path = long_path,
                                              .orior_path = s_orior_cell,
                                              .orior_count = 1u,
                                              .report = &s_report,
                                              .err_msg = &s_err}));
    TEST_ASSERT_EQUAL_UINT(CLI_FOUND_MISSING, library_of("gone.dll")->found);
}

// ---- the read of a file ----

void test_a_file_of_elf_goes_to_its_own_read(void)
{
    file_put(s_program, "tool",
             "\x7f"
             "ELF....");
    TEST_ASSERT_TRUE(read_of("tool"));
    s_elf_read = 0;
    TEST_ASSERT_FALSE(read_of("tool"));
}

void test_a_file_of_macos_or_of_no_program_says_what_the_read_takes(void)
{
    file_put(s_program, "mac", "\xcf\xfa\xed\xfe....");
    TEST_ASSERT_FALSE(read_of("mac"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("binary.impero-reads-libraries-windows"), s_why);
    file_put(s_program, "fat", "\xca\xfe\xba\xbe....");
    TEST_ASSERT_FALSE(read_of("fat"));
    static const char *const others[3] = {"M", "MA..", "text"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        file_put(s_program, "other", others[at]);
        TEST_ASSERT_FALSE(read_of("other"));
        TEST_ASSERT_NOT_EQUAL(0, s_why[0]);
    }
}

void test_a_file_that_cannot_be_read_says_so(void)
{
    TEST_ASSERT_FALSE(read_of("none.exe"));
    TEST_ASSERT_TRUE(cellul.find(&(CatenaFinitaCfg){
                         .src = s_why, .cap = EMBED_SIZEOF(s_why), .other = "none.exe", .other_cap = 9u}) !=
                     EMBED_NULL);
}

// ---- the cases of the first suite of binary.c ----

void test_a_windows_program_releases_its_machine_imports_and_delayed_imports(void)
{
    static const char *const s_names[3] = {"KERNEL32.dll", "libstdc++-6.dll", "late.dll"};
    static char s_found[8][NAME_MAX_LEN];
    unsigned int machine = 0u;
    windows_program_written(s_names, 3u);
    TEST_ASSERT_EQUAL_INT(3, EMBED_CALL(cli_binary_err_msg.pe_imports, CliBinaryErrMsgCfg, .bytes = s_bytes,
                                        .size = EMBED_SIZEOF(s_bytes), .machine = &machine, .names = s_found,
                                        .count_i32 = 0, .capacity_u32 = 8u, .err_msg = &s_err_msg));
    TEST_ASSERT_EQUAL_HEX(0x8664u, machine);
    TEST_ASSERT_EQUAL_STRING("KERNEL32.dll", s_found[0]);
    TEST_ASSERT_EQUAL_STRING("libstdc++-6.dll", s_found[1]);
    TEST_ASSERT_EQUAL_STRING("late.dll", s_found[2]);
}

void test_windows_a_system_library_is_the_systems(void)
{
#if defined(_WIN32)
    program_read();
    assert_found("kernel32.dll", CLI_FOUND_SYSTEM, "main.exe");
#else
    TEST_IGNORE_MESSAGE("the Windows loader's search");
#endif
}

void test_windows_a_library_in_oriors_folders_is_found_through_them(void)
{
#if defined(_WIN32)
    program_read();
    assert_found("helper.dll", CLI_FOUND_ORIOR_PATH, "main.exe");
#else
    TEST_IGNORE_MESSAGE("the Windows loader's search");
#endif
}

void test_windows_a_library_a_library_loads_found_nowhere_is_missing(void)
{
#if defined(_WIN32)
    program_read();
    assert_found("deeper.dll", CLI_FOUND_MISSING, "helper.dll");
#else
    TEST_IGNORE_MESSAGE("the Windows loader's search");
#endif
}

void test_windows_a_library_two_files_load_is_reported_once_by_the_first(void)
{
#if defined(_WIN32)
    program_read();
    TEST_ASSERT_EQUAL_UINT(4u, s_report.libraries);
    assert_found("kernel32.dll", CLI_FOUND_SYSTEM, "main.exe");
#else
    TEST_IGNORE_MESSAGE("the Windows loader's search");
#endif
}

void test_windows_a_delayed_import_found_nowhere_is_missing(void)
{
#if defined(_WIN32)
    program_read();
    assert_found("nowhere.dll", CLI_FOUND_MISSING, EMBED_NULL);
#else
    TEST_IGNORE_MESSAGE("the Windows loader's search");
#endif
}
