// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// code_page.h: the names in a zip read in a code page that the reader chooses. The page comes from the system's own
// files, as the faces do. Windows keeps each page as C_<number>.NLS in System32, and the C library keeps a charmap in
// /usr/share/i18n/charmaps. ORIOR_CODE_PAGES names a folder that the call looks in first, for either kind of file.
// The code only decodes. Orior writes UTF-8 alone, and a zip written anew keeps each name's own bytes
// (code_page.c, archive_names.c)
#ifndef CODE_PAGE_H
#define CODE_PAGE_H
#include "../../../../includes/program/command_line/command_line_base.h"

// A page in memory is blocks of 256 entries, one entry for each byte. Block 0 reads the first byte. An entry holds a
// character, or the block that reads the next byte, or nothing
#define CLI_CODE_PAGE_NEXT 0x80000000u
#define CLI_CODE_PAGE_HAS 0x40000000u
#define CLI_CODE_PAGE_VALUE 0x001fffffu
#define CLI_CODE_PAGE_BLOCK 256u

// the pages that one run reads and keeps, the bytes of a page's word, and the most bytes of one character's code
#define CLI_CODE_PAGES_MAX 16u
#define CLI_CODE_PAGE_WORD_MAX 32u
#define CLI_CODE_PAGE_CODE_MAX 4u

// the state key of an archive's page, before the archive's file
#define CLI_ARCHIVE_NAMES_KEY "archive-names."

typedef struct CliCodePageCfg CliCodePageCfg;
typedef struct CliCodePageTextCfg CliCodePageTextCfg;
typedef struct CliArchiveNamesCfg CliArchiveNamesCfg;

// The page that `word` names, as `shift_jis`, `cp1252`, `936` or a charmap's own name such as `EUC-JP`. The call
// reads it once and keeps it for the run. It gives the page's number from 1, or 0 with why given
struct CliCodePageCfg
{
    const char *word;
    VerbaLinea *err_msg;
};
unsigned int cli_code_page_read(const CliCodePageCfg *args);

// `size` bytes of `bytes` read in the page `page`, from cli_code_page_read, written as UTF-8 after `out`. A code
// that the page does not hold gives U+FFFD, and the read goes on at the byte after its first
struct CliCodePageTextCfg
{
    unsigned int page;
    const unsigned char *bytes;
    unsigned long long size;
    VerbaLinea *out;
};
void cli_code_page_decode(const CliCodePageTextCfg *args);

// The page of a zip's names. `file` is the archive's file. The setting goes on `path` of the tree `root`, in the page
// that `word` names. An empty `word` gives the zip its own reading back, UTF-8 where its flag says so and else DOS
// 437. The setting is in orior's state, under CLI_ARCHIVE_NAMES_KEY and the archive's file
struct CliArchiveNamesCfg
{
    const char *root;
    const char *path;
    const char *file;
    const char *word;
    VerbaLinea *err_msg;
};
// the page that the zip `file` has its names read in, 0 for its own reading
unsigned int cli_archive_names_page(const CliArchiveNamesCfg *args);
// the zip at `path` of the tree `root` set to read its names in the page `word`: 1, or 0 with why given
int cli_archive_names_set(const CliArchiveNamesCfg *args);

#endif
