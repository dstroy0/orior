// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// python_paths.h: the folders that a tree's Python scripts put on `sys.path` as they run, read from their text with no
// setup. Python's server then searches for the modules that the scripts import from them. A script that writes
// `sys.path.insert(0, os.path.join(ROOT, "src", "python"))` names a folder. Its server knows nothing of that folder
// until the call gives it.
//
// What the call reads: `sys.path.insert`, `sys.path.append`, `sys.path.extend` and `sys.path[:0] = [...]`. Each of an
// expression made of `__file__`, strings, and the names that the script set before it. Also `os.path`'s `dirname`,
// `abspath`, `realpath`, `normpath` and `join`, and `pathlib.Path` with `parent`, `parents`, `resolve`, `/` and
// `joinpath`. Also `str`, `os.fspath`, and a string's `rsplit(sep, 1)[0]`.
//
// A loop can set a name again from itself, as it walks up a folder at a time until a folder is there. Such a name
// stands for each folder above its first value. A name that a `for` takes from a tuple or a list stands for each of
// them. One that it takes from `os.scandir`, `os.listdir` or `iterdir` stands for each folder in that folder. Of what
// an expression can be, the call keeps the folders that are there in the tree (python_paths.c, python_paths_parse.c,
// python_paths_eval.c)
#ifndef PYTHON_PATHS_H
#define PYTHON_PATHS_H
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliPythonPathsCfg CliPythonPathsCfg;

// the folders that the Python scripts of the tree at `root` put on `sys.path`, each a folder there in the tree other
// than its top. The most used go first, and the call passes the first `max` of them each to `each`. Their count. The
// call reads a tree again after thirty seconds
unsigned int cli_python_paths(const CliPythonPathsCfg *args);

struct CliPythonPathsCfg
{
    const char *root;
    unsigned int max;
    void (*each)(const EachPathCfg *args);
    void *context;
};

typedef struct
{
    unsigned int (*python_paths)(const CliPythonPathsCfg *args);
} CliPythonPathsNs;
EMBED_TABLE_LAYOUT(CliPythonPathsNs, python_paths);
EMBED_TABLE_STORAGE CliPythonPathsNs cli_python_paths_table EMBED_UNUSED = {
    .python_paths = cli_python_paths,
};

#endif
