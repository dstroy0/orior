// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_binary_elf.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/programs/binary_elf.c
//
// A Linux program gives the libraries it needs, its run paths and the newest glibc it requires. Its
// libraries read once each, with the run paths of its builder
#include "includes/base/callback_cfg/callback_cfg.h"
#include "ui/cli/src/programs/binary.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the bytes of a program made here
#define BINARY_CAPACITY 0x1400u

static unsigned char s_bytes[BINARY_CAPACITY];
static char s_error[512];
static VerbaLinea s_err_msg;
static CliDynamic s_dynamic;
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

// a Linux program of two needs, a run path and two glibc versions, into s_bytes
static void linux_program_written(void)
{
    static const char s_strings[] =
        "\0libc.so.6\0libfoo.so\0$ORIGIN/../lib:/home/me/build/lib\0GLIBC_2.17\0GLIBC_2.34\0";
    static const unsigned long long s_entries[6][2] = {
        {1u, 1u}, {1u, 11u}, {29u, 21u}, {5u, 0x300u}, {0x6ffffffeu, 0x380u}, {0x6fffffffu, 1u}};
    static const unsigned int s_heads[2][4] = {{0x40u, 1u, 0u, 0x1000u}, {0x78u, 2u, 0x200u, 0x80u}};
    memor.set(&(MemoriaCfg){.dst = s_bytes, .val = 0, .bytes = 0x1000u});
    memor.cpy(&(MemoriaCfg){.dst = s_bytes,
                            .src = "\x7f"
                                   "ELF\x02\x01",
                            .bytes = 6u});
    number_append(0x20u, 0x40u, 8u);
    number_append(0x38u, 2u, 2u);
    for (unsigned int head = 0u; head < 2u; head += 1u)
    {
        number_append(s_heads[head][0], s_heads[head][1], 4u);
        number_append(s_heads[head][0] + 8u, s_heads[head][2], 8u);
        number_append(s_heads[head][0] + 16u, s_heads[head][2], 8u);
        number_append(s_heads[head][0] + 32u, s_heads[head][3], 8u);
    }
    memor.cpy(&(MemoriaCfg){.dst = s_bytes + 0x300u, .src = s_strings, .bytes = EMBED_SIZEOF(s_strings) - 1u});
    for (unsigned int index = 0u; index < 6u; index += 1u)
    {
        number_append(0x200u + index * 16u, s_entries[index][0], 8u);
        number_append(0x208u + index * 16u, s_entries[index][1], 8u);
    }
    number_append(0x380u, 1u, 2u);
    number_append(0x382u, 2u, 2u);
    number_append(0x384u, 1u, 4u);
    number_append(0x388u, 16u, 4u);
    number_append(0x390u + 8u, 55u, 4u);
    number_append(0x390u + 12u, 16u, 4u);
    number_append(0x390u + 16u + 8u, 66u, 4u);
}

void setUp(void)
{
    cli_unity_begun();
    s_err_msg = (VerbaLinea){s_error, EMBED_SIZEOF(s_error), 0ULL};
    memor.set(&(MemoriaCfg){.dst = &s_report, .val = 0, .bytes = EMBED_SIZEOF(s_report)});
}

void tearDown(void)
{
}

void test_a_linux_program_releases_the_libraries_it_needs(void)
{
    linux_program_written();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_binary_err_msg_bytes.elf_dynamic, CliBinaryErrMsgBytesCfg, .bytes = s_bytes,
                                .size = 0x1000u, .found = &s_dynamic, .err_msg = &s_err_msg));
    TEST_ASSERT_EQUAL_UINT(2u, s_dynamic.count);
    TEST_ASSERT_EQUAL_STRING("libc.so.6", s_dynamic.needed[0]);
    TEST_ASSERT_EQUAL_STRING("libfoo.so", s_dynamic.needed[1]);
}

void test_a_linux_program_releases_its_run_paths(void)
{
    linux_program_written();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_binary_err_msg_bytes.elf_dynamic, CliBinaryErrMsgBytesCfg, .bytes = s_bytes,
                                .size = 0x1000u, .found = &s_dynamic, .err_msg = &s_err_msg));
    TEST_ASSERT_EQUAL_STRING("$ORIGIN/../lib:/home/me/build/lib", s_dynamic.runpath);
}

void test_a_linux_program_releases_the_newest_glibc_it_requires(void)
{
    linux_program_written();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_binary_err_msg_bytes.elf_dynamic, CliBinaryErrMsgBytesCfg, .bytes = s_bytes,
                                .size = 0x1000u, .found = &s_dynamic, .err_msg = &s_err_msg));
    TEST_ASSERT_TRUE(s_dynamic.has_glibc);
    TEST_ASSERT_EQUAL_STRING("GLIBC_2.34", s_dynamic.glibc);
}

void test_a_programs_libraries_are_read_each_once_with_the_builders_run_paths(void)
{
    linux_program_written();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_binary_path_report.elf_read, CliBinaryPathReportCfg, .bytes = s_bytes,
                                .size = 0x1000u, .path = "/nowhere/program", .report = &s_report,
                                .err_msg = &s_err_msg));
    TEST_ASSERT_EQUAL_UINT(2u, s_report.libraries);
    TEST_ASSERT_EQUAL_STRING("libfoo.so", s_report.library[1].name);
    TEST_ASSERT_EQUAL_UINT(1u, s_report.build_paths);
    TEST_ASSERT_EQUAL_STRING("/home/me/build/lib", s_report.build_path[0]);
}
