// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_archive_write.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/archive_write.c
//
// Its cases come from the first suite test_archive.
//
// test_archive.c: deflate and inflate restore every byte; a CRC is what zip and gzip compute; the DOS page has a
// character for each high byte; a zip opens as a folder, its files read and one saved back; a run's .qry opens as a
// folder of its blobs and is never written back; an archive inside an archive opens and saves too; a gzipped tar and a
// gzipped file open and save back; archives Python writes are read here and those orior writes are read by Python; and
// a path of the tree runs into an archive only past an archive's file
#include "includes/develop/editor/document.h"
#include "includes/develop/runner/runner.h"
#include "includes/file_defs/qry/qry.h"
#include "includes/file_defs/qry/qry_read.h"
#include "ui/cli/src/editor/archive.h"
#include "ui/cli/src/editor/files.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static unsigned char s_run[4096];

static char s_read[1u << 16u];

static char s_dir[PATH_MAX_LEN];

static char s_error[1024];

static unsigned long long s_run_size;

static char s_python[PATH_MAX_LEN];

// `value` written little-endian in `width` bytes at `out` from `at`, `at` moved past them
static void le_written(unsigned char *out, unsigned long long *at, unsigned long long value, unsigned int width)
{
    for (unsigned int each = 0u; each < width; each += 1u)
    {
        // a byte of the value, its low eight bits
        out[*at + each] = (unsigned char)((value >> (8u * each)) & 0xffu);
    }
    *at += width;
}

// a record of `name` that contains `blob`, written at `time`, ordinary, written after the `at` bytes of s_run: the
// bytes after it
static unsigned long long record_written(unsigned long long at, const char *name, const char *blob,
                                         unsigned long long time)
{
    const unsigned long long name_size = CLI_UNITY_LENGTH(name);
    const unsigned long long blob_size = CLI_UNITY_LENGTH(blob);
    const unsigned long long whole = ((24ULL + name_size + blob_size + 7ULL) & ~7ULL) + 8ULL;
    unsigned char *const bytes = s_run + at;
    memor.set(&(MemoriaCfg){.dst = bytes, .val = 0, .bytes = whole});
    unsigned long long place = 0ULL;
    le_written(bytes, &place, time, 8u);
    le_written(bytes, &place, blob_size, 8u);
    le_written(bytes, &place, name_size, 4u);
    le_written(bytes, &place, QRY_ORDINARY, 4u);
    memor.cpy(&(MemoriaCfg){.dst = bytes + 24u, .src = name, .bytes = name_size});
    memor.cpy(&(MemoriaCfg){.dst = bytes + 24u + name_size, .src = blob, .bytes = blob_size});
    place = whole - 8ULL;
    le_written(bytes, &place, qry_record_crc(bytes, whole - 8ULL), 8u);
    return at + whole;
}

// a file of s_dir written, asserted
static void bytes_written(const char *name, const void *bytes, unsigned long long size)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_dir, .relative = name, .joined = path);
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                        .bytes = bytes, .size = size),
                             name);
}

// `text` saved as the file `path` of s_dir: 1, or 0 with why in s_error
static int text_saved(const char *path, const char *text)
{
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    const int saved =
        EMBED_CALL(cli_archive_size_data.write, CliArchiveSizeDataCfg, .root = s_dir, .path = path,
                   .data = (const unsigned char *)text, .size = CLI_UNITY_LENGTH(text), .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    return saved;
}

// a run's file of four records written at query1-x.qry in a fresh folder
static void run_written(void)
{
    cli_unity_folder("archive_qry", s_dir);
    unsigned long long size = record_written(0ULL, "bench/sqlite3.c", "int main(void)\n", 1ULL);
    size = record_written(size, "window.trace", "paint 0.000 0.400\n", 2ULL);
    size = record_written(size, "questions.txt", "why\n", 3ULL);
    s_run_size = record_written(size, "window.trace", "paint 6.900 0.380\n", 4ULL);
    bytes_written("query1-x.qry", s_run, s_run_size);
}

// what Python wrote out, its lines joined by `|`, into `out`, which has capacity for `capacity` bytes: 1, or 0 where it
// did not run whole
static int python_run_result(const char *code, char *out, unsigned long long capacity)
{
    const char *const words[5] = {s_python, "-c", code, s_dir, EMBED_NULL};
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    RunResult *const run_result = run_result_alloc();
    const int whole = EMBED_CALL(words_internal.run, WordsCtx, .words = words, .folder = EMBED_NULL,
                                 .settings = EMBED_NULL, .count = 0u, .run_result = run_result, .err_msg = &err_msg) &&
                      (run_result->code == 0LL);
    VerbaLinea line = {out, capacity, 0ULL};
    for (unsigned long long at = 0ULL; whole && (at < run_result->out_size); at += 1ULL)
    {
        const char character = run_result->out[at];
        if ((character == '\n') && (at + 1ULL < run_result->out_size))
        {
            mmgr_line_ch(&line, '|');
        }
        else if ((character != '\n') && (character != '\r'))
        {
            mmgr_line_ch(&line, character);
        }
    }
    (void)mmgr_line_finish(&line);
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    return whole;
}

// archives Python's own zipfile and tarfile write made in a fresh folder, the case ignored with no Python
static void python_archives_created(void)
{
    static const char s_make[] =
        "import sys, zipfile, tarfile, io\nd = sys.argv[1]\nwith zipfile.ZipFile(d + '/py.zip', 'w', "
        "zipfile.ZIP_DEFLATED) as z:\n    z.writestr('src/m.py', 'x = 1\\n' * 500)\n    z.writestr('notes.txt', "
        "'plain')\nwith tarfile.open(d + '/py.tar.gz', 'w:gz') as t:\n    data = b'tar text'\n    info = "
        "tarfile.TarInfo('pkg/a.txt'); info.size = len(data); t.addfile(info, io.BytesIO(data))\n";
    char out[1024];
    cli_unity_folder("archive_python", s_dir);
    EMBED_CALL(runner_name.python, RunnerNameCfg, .path = s_python);
    if (!python_run_result(s_make, out, EMBED_SIZEOF(out)))
    {
        TEST_IGNORE_MESSAGE("no Python to write the archives with");
    }
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_runs_record_is_not_written_back_and_its_file_is_unchanged(void)
{
    char path[PATH_MAX_LEN];
    run_written();
    TEST_ASSERT_FALSE(text_saved("query1-x.qry/questions.txt", "changed"));
    CLI_TEST_ASSERT_CONTAINS("not written back", s_error);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_dir, .relative = "query1-x.qry", .joined = path);
    const unsigned long long read = qry_member_file_read(path, (unsigned char *)s_read, EMBED_SIZEOF(s_read));
    TEST_ASSERT_EQUAL_UINT64(s_run_size, read);
    TEST_ASSERT_EQUAL_MEMORY(s_run, s_read, s_run_size);
}

void test_python_reads_what_orior_saved_back(void)
{
    static const char s_check[] =
        "import sys, zipfile, tarfile\nd = sys.argv[1]\nz = zipfile.ZipFile(d + '/py.zip')\nassert z.testzip() is "
        "None\nprint(z.read('notes.txt').decode())\nprint(len(z.read('src/m.py')))\nprint(tarfile.open(d + "
        "'/py.tar.gz').extractfile('pkg/a.txt').read().decode())\n";
    char out[1024];
    python_archives_created();
    TEST_ASSERT_TRUE_MESSAGE(text_saved("py.zip/notes.txt", "written by orior"), s_error);
    TEST_ASSERT_TRUE_MESSAGE(text_saved("py.tar.gz/pkg/a.txt", "tar text, written by orior"), s_error);
    TEST_ASSERT_TRUE(python_run_result(s_check, out, EMBED_SIZEOF(out)));
    TEST_ASSERT_EQUAL_STRING("written by orior|3000|tar text, written by orior", out);
}
