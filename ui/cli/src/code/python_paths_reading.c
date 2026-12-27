// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// python_paths_reading.c: one script's reading, stored in a cell taken for the script. Each list of it has the size of
// the script's bytes, within the max that a reading contains. The call gives the cell back once the caller reads what
// it found
#include "python_paths_internal.h"

// the expressions and items that a reading stores past its script's bytes. Also the bytes of texts that it stores for
// each byte of its script, past the bytes that it stores for any. The call puts a script's names again as the paths
// that it joins
#define CLI_PY_SLACK 256u
#define CLI_PY_TEXT_EACH 8ULL
#define CLI_PY_TEXT_ANY (256ULL << 10u)

typedef struct
{
    unsigned long long at;
    CliPy *py;
} PythonPathsReadingCtx;
// the first place at or past `at` bytes that is a multiple of eight, where a list of any element starts aligned
EMBED_INLINE unsigned long long cli_py_align(const PythonPathsReadingCtx *args)
{
    return (args->at + 7ULL) & ~7ULL;
}

int cli_py_read_state_alloc(const CliPythonPathsSizeCtx *args)
{
    cli_py_read_state_free(args->py);
    // a script is no more than CLI_PY_CHARACTERS bytes of characters, and a reading of one no more than the max of each
    const unsigned long long bytes = (args->size < CLI_PY_CHARACTERS) ? args->size : CLI_PY_CHARACTERS;
    const unsigned int exprs =
        (unsigned int)(((bytes + CLI_PY_SLACK) < CLI_PY_EXPRS) ? (bytes + CLI_PY_SLACK) : CLI_PY_EXPRS);
    const unsigned int items =
        (unsigned int)(((bytes + CLI_PY_SLACK) < CLI_PY_ITEMS) ? (bytes + CLI_PY_SLACK) : CLI_PY_ITEMS);
    const unsigned long long texts = (CLI_PY_TEXT_EACH * bytes) + CLI_PY_TEXT_ANY;
    const unsigned int text_max = (unsigned int)((texts < CLI_PY_TEXT) ? texts : CLI_PY_TEXT);
    // a logical line is no longer than the script with a space that joins each of its lines. Its characters are no more
    // than that
    const unsigned int line_text = (unsigned int)((2ULL * bytes) + 2ULL);
    const unsigned int characters = line_text;
    const unsigned int lines = (unsigned int)(bytes + 1ULL);
    // the lists positioned one after another in the cell, each at a place its elements align to
    unsigned long long at = 0ULL;
    const unsigned long long expr_at = at;
    at = EMBED_CALL(cli_py_align, PythonPathsReadingCtx, .py = args->py,
                    .at = at + ((unsigned long long)exprs * EMBED_SIZEOF(CliExpr)));
    const unsigned long long item_at = at;
    at = EMBED_CALL(cli_py_align, PythonPathsReadingCtx, .py = args->py,
                    .at = at + ((unsigned long long)items * EMBED_SIZEOF(unsigned int)));
    const unsigned long long stack_at = at;
    at = EMBED_CALL(cli_py_align, PythonPathsReadingCtx, .py = args->py,
                    .at = at + ((unsigned long long)items * EMBED_SIZEOF(unsigned int)));
    const unsigned long long range_at = at;
    at = EMBED_CALL(cli_py_align, PythonPathsReadingCtx, .py = args->py,
                    .at = at + ((unsigned long long)items * EMBED_SIZEOF(Values)));
    const unsigned long long character_at = at;
    at = EMBED_CALL(cli_py_align, PythonPathsReadingCtx, .py = args->py,
                    .at = at + ((unsigned long long)characters * EMBED_SIZEOF(unsigned int)));
    const unsigned long long value_at = at;
    at = EMBED_CALL(cli_py_align, PythonPathsReadingCtx, .py = args->py,
                    .at = at + ((unsigned long long)CLI_PY_VALUES * EMBED_SIZEOF(unsigned int)));
    const unsigned long long found_at = at;
    at = EMBED_CALL(cli_py_align, PythonPathsReadingCtx, .py = args->py,
                    .at = at + ((unsigned long long)CLI_PY_VALUES * EMBED_SIZEOF(unsigned int)));
    const unsigned long long start_at = at;
    at = EMBED_CALL(cli_py_align, PythonPathsReadingCtx, .py = args->py,
                    .at = at + ((unsigned long long)lines * EMBED_SIZEOF(unsigned int)));
    const unsigned long long length_at = at;
    at = EMBED_CALL(cli_py_align, PythonPathsReadingCtx, .py = args->py,
                    .at = at + ((unsigned long long)lines * EMBED_SIZEOF(unsigned int)));
    const unsigned long long text_at = at;
    at += text_max;
    const unsigned long long line_text_at = at;
    at += line_text;
    // the reading lives for the one script: a cell of the temporary tier
    args->py->read_state = g_platform_guard->temporary_buf_alloc(at, g_python_owner);
    if (args->py->read_state == EMBED_NULL)
    {
        return 0;
    }
    args->py->expr = (CliExpr *)(void *)(args->py->read_state + expr_at);
    args->py->exprs_max = exprs;
    args->py->item = (unsigned int *)(void *)(args->py->read_state + item_at);
    args->py->stack = (unsigned int *)(void *)(args->py->read_state + stack_at);
    args->py->range = (Values *)(void *)(args->py->read_state + range_at);
    args->py->items_max = items;
    args->py->character = (unsigned int *)(void *)(args->py->read_state + character_at);
    args->py->characters_max = characters;
    args->py->value = (unsigned int *)(void *)(args->py->read_state + value_at);
    args->py->found = (unsigned int *)(void *)(args->py->read_state + found_at);
    args->py->text = (char *)(args->py->read_state + text_at);
    args->py->text_max = text_max;
    EMBED_CALL(cli_python_paths_text_text_max_internal.py_lines_position, CliPythonPathsTextTextMaxCtx, .py = args->py,
               .text_out = (char *)(args->py->read_state + line_text_at), .text_max = line_text,
               .start = (unsigned int *)(void *)(args->py->read_state + start_at),
               .length_u32s = (unsigned int *)(void *)(args->py->read_state + length_at), .lines_max = lines);
    return 1;
}

void cli_py_read_state_free(CliPy *py)
{
    g_platform_guard->buf_release(py->read_state, g_python_owner);
    py->read_state = EMBED_NULL;
    memor.set(&(MemoriaCfg){.dst = py, .val = 0, .bytes = EMBED_SIZEOF(*py)});
    EMBED_CALL(cli_python_paths_text_text_max_internal.py_lines_position, CliPythonPathsTextTextMaxCtx, .py = py,
               .text_out = EMBED_NULL, .text_max = 0u, .start = EMBED_NULL, .length_u32s = EMBED_NULL, .lines_max = 0u);
}
