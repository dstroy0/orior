// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// validate.h: a tool plugin checks a proof with its prover, and tells a failure of the mathematics from a limit of the
// machine. A tool plugin is a folder that holds plugin.json, as a language plugin is, of type "tool". Its keys:
//
// - `languages`, the languages whose files it checks;
// - `toolchain`, the toolchain in the manifest by which the code finds its program;
// - `run`, `{ program, args, project, inProject, patience }`. That is the program and its words, with `{file}` for the
//   file. Also the names of the files that mark a project's folder, and the words that run the program inside the
//   project, from its folder. Also the seconds that one check can take;
// - `barriers`, each a limit of the machine. The key `types` holds the types of message that the prover gives where the
//   limit stopped the check. Or the key `phrases` holds words that such a message contains, and the key `not` holds
//   words that it does not. The key `lift` holds the word that sets the limit, with `{value}` for its value. The keys
//   `default`, `grow` and `ceiling` say where it starts, how many times it grows a step, and how far it can go;
// - `flags`, each a list of `words`, the `severity` of a use of one, and its `message`;
// - `audit`, `{ declarations, print, trusted }`. That is the words that open a theorem, and the line that requests the
//   axioms that a theorem rests on, with `{name}` for its name. Also the axioms that the plugin trusts.
//
// The code checks the file as a copy, with the lines that request each theorem's axioms after it. Where a check stops
// at a barrier, the code checks it again with that barrier's limit a step higher. It stops when the check no longer
// stops there, the limit reaches its ceiling, or CLI_VALIDATE_CHECKS checks ran. A limit that the file sets for itself
// with `set_option <name> <value>` grows in the copy too. That is because the file's own setting comes after the one
// that the program gets. What remains once no barrier stops the check is the mathematics (validate.c, validate_tool.c,
// validate_run.c, validate_code.c, validate_messages.c, validate_axioms.c, validate_report.c)
#ifndef VALIDATE_H
#define VALIDATE_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliValidatePathCfg CliValidatePathCfg;
typedef struct CliValidateCfg CliValidateCfg;

// the max checks one validation runs
#define CLI_VALIDATE_CHECKS 16u

// the id of the tool plugin that checks files of `language`, into `id`, sized for NAME_MAX_LEN: 1, or 0 where none
// does. That is the first by id of those that come with orior and the reader's (validate_tool.c)
int cli_validate_tool_for(const CliValidateCfg *args);

// the file at `path` validated with the tool plugin `id`: 1, or 0 with why given (validate.c). The code checks it and
// lifts each barrier that stops it, as far as its ceiling. It reports what remains, the flags and the axioms, written
// as `{"tool", "file", "project", "passes", "verdict", "checks": [{"settings", "seconds", "errors", "barriers"}],`
// `"findings": [{"line", "col", "end_line", "end_col", "severity", "type", "barrier", "message", "lifted"}]}`
int cli_on_validate(const CliValidatePathCfg *args);

struct CliValidatePathCfg
{
    const char *id_read;
    const char *path;
    VerbaLinea *report;
    VerbaLinea *err_msg;
};

struct CliValidateCfg
{
    const char *language;
    char *id;
};

typedef struct
{
    int (*tool_for)(const CliValidateCfg *args);
} CliValidateNs;
EMBED_TABLE_LAYOUT(CliValidateNs, tool_for);
EMBED_TABLE_STORAGE CliValidateNs cli_validate EMBED_UNUSED = {
    .tool_for = cli_validate_tool_for,
};

typedef struct
{
    int (*validate)(const CliValidatePathCfg *args);
} CliValidatePathNs;
EMBED_TABLE_LAYOUT(CliValidatePathNs, validate);
EMBED_TABLE_STORAGE CliValidatePathNs cli_validate_path EMBED_UNUSED = {
    .validate = cli_on_validate,
};

#endif
