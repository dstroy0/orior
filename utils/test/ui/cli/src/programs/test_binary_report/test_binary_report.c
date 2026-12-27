// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_binary_report.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/programs/binary_report.c
//
// On Windows, the report names a library that only impero finds, and the copy puts it beside the
// program
#include "includes/base/callback_cfg/callback_cfg.h"
#include "ui/cli/src/programs/binary.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

#if defined(_WIN32)
// the bytes of a program made here
#define BINARY_CAPACITY 0x1400u

static unsigned char s_bytes[BINARY_CAPACITY];
static char s_error[512];
static VerbaLinea s_err_msg;
static CliBinaryReport s_report;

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

static char s_lines[1u << 14u];
static VerbaLinea s_report_lines = {s_lines, EMBED_SIZEOF(s_lines), 0ULL};
static char s_copied[256];
static char s_program[PATH_MAX_LEN];
static char s_app[PATH_MAX_LEN];

// a line of the report appended
static void report_line_recorded(const EachLineSizeCfg *args)
{
    mmgr_line_put_n(&s_report_lines, args->line, args->size);
    mmgr_line_ch(&s_report_lines, '\n');
}

// a copied name appended
static void name_copied(const EachNameCfg *args)
{
    VerbaLinea *const copied = args->context;
    mmgr_line_put(copied, args->name);
    mmgr_line_ch(copied, '\n');
}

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
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_app, .relative = "main.exe", .joined = s_program);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = s_program,
                                .bytes = s_bytes, .size = EMBED_SIZEOF(s_bytes)));
    // the tools folder handed as orior's PATH in a movable cell, as the process hands its folders
    const CarcerMovableEntry *const folders = g_platform_guard->movable_buf_alloc(PATH_MAX_LEN, g_text_owner);
    TEST_ASSERT_NOT_NULL(folders);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = folders, .offset = 0u, .src = s_tools[0], .bytes = PATH_MAX_LEN});
    const int read = EMBED_CALL(cli_binary_path_orior_path.read, CliBinaryPathOriorPathCfg, .path = s_program,
                                .orior_path = folders, .count = 1u, .report = &s_report, .err_msg = &s_err_msg);
    (void)g_platform_guard->movable_buf_release(folders, g_text_owner);
    TEST_ASSERT_TRUE(read);
}
#endif

void setUp(void)
{
    cli_unity_begun();
#if defined(_WIN32)
    s_err_msg = (VerbaLinea){s_error, EMBED_SIZEOF(s_error), 0ULL};
    memor.set(&(MemoriaCfg){.dst = &s_report, .val = 0, .bytes = EMBED_SIZEOF(s_report)});
#endif
}

void tearDown(void)
{
}

void test_windows_the_library_only_impero_finds_is_reported(void)
{
#if defined(_WIN32)
    program_read();
    const QuerySink sink = {report_line_recorded, EMBED_NULL};
    s_report_lines.at = 0ULL;
    EMBED_CALL(cli_binary_report.report_print, CliBinaryReportCfg, .report_read = &s_report, .sink = sink);
    (void)mmgr_line_finish(&s_report_lines);
    CLI_TEST_ASSERT_CONTAINS("helper.dll, which main.exe loads, is found through the folders impero adds to PATH",
                             s_lines);
#else
    TEST_IGNORE_MESSAGE("the Windows loader's search");
#endif
}

// a library's name passed on as copied, counted
static void copied_counted(const EachNameCfg *args)
{
    *(unsigned int *)args->context += 1u;
}

void test_a_program_whose_path_passes_the_room_of_a_path_copies_nothing(void)
{
    static char s_long[PATH_MAX_LEN + 1u];
    static CliBinaryReport s_none;
    for (unsigned int at = 0u; at < PATH_MAX_LEN; at += 1u)
    {
        s_long[at] = 'p';
    }
    s_long[PATH_MAX_LEN] = '\0';
    char why[2u * PATH_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    unsigned int copied = 0u;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_binary_path.copy_adjacent, CliBinaryPathCfg, .path = s_long,
                                 .report_read = &s_none, .copied = copied_counted, .context = &copied,
                                 .err_msg = &err_msg));
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_UINT(0u, copied);
    CLI_TEST_ASSERT_CONTAINS(": its path is longer than impero reads a program at", why);
}

void test_windows_only_the_library_impero_finds_is_copied_adjacent_the_program(void)
{
#if defined(_WIN32)
    char path[PATH_MAX_LEN];
    program_read();
    VerbaLinea copied = {s_copied, EMBED_SIZEOF(s_copied), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_binary_path.copy_adjacent, CliBinaryPathCfg, .path = s_program,
                                .report_read = &s_report, .copied = name_copied, .context = &copied,
                                .err_msg = &s_err_msg));
    CLI_TEST_ASSERT_TEXT("helper.dll\n", s_copied, copied.at);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_app, .relative = "helper.dll", .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path));
#else
    TEST_IGNORE_MESSAGE("the Windows loader's search");
#endif
}
