// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bridge.h: the bridge between languages as the editor reads it (bridge.c). That is Lstar.klq, each language's .klm,
// and every ruleset, all in src/cu/transpiler/lstar/protocol/table.
//
// A language's name goes through its .klm to a key of the bridge, and the key's pairs and their verdicts are in
// Lstar.klq. Each ruleset's entry of the key's name is the form that it writes. The forms of each line are in
// includes/file_defs/klq and klm.
//
// The call checks only the line shapes: `key`, `pair`, the verdict under a pair (`open` or `closed`), and a .klm's
// `key`, `type` and `breaks`. The call keeps every other line under a pair as a note, its first word and the rest. A
// line that the query adds later shows without a change here. The call reads a .klm's name and its key as two words
// even where they are equal
#ifndef BRIDGE_H
#define BRIDGE_H
#include "../../../../includes/json_tree/json_tree.h"
#include "embed_dispatch_layout.h"

typedef struct CliBridgePathCfg CliBridgePathCfg;
typedef struct CliBridgeCfg CliBridgeCfg;

#define CLI_BRIDGE_DIR "src/cu/transpiler/lstar/protocol/table"

// the bridge of the tree at `root`, read into `json` as the window and the command line read it. It goes in a cell of
// its own sized to the bridge's files, which buf_release releases. CLI_JSON_NONE where the tree is full.
//
// Its node is `{"dir", "klq", "maps", "rulesets"}`. Its `klq` is null, or `{"path", "keys": {name: {"line", "pairs":
// [{"first", "second", "line", "verdict": note or null, "notes": [note...]}]}}, "identities": [note...]}`. Each of its
// `maps` is `{"path", "language", "names": {name: {"key", "line", "type": note or null, "breaks": [note...]}}}`, and
// each map's names go in order. Each of its `rulesets` is `{"path", "entries": {name: [{"type", "line"}]}}`. A note is
// `{"word", "rest", "line"}`
unsigned int cli_bridge_read(const CliBridgeCfg *args);
// a Lstar.klq's, a .klm's and a ruleset's text, at `path` in the tree, read into `json`: its node
unsigned int cli_bridge_klq(const CliBridgePathCfg *args);
unsigned int cli_bridge_klm(const CliBridgePathCfg *args);
unsigned int cli_bridge_ruleset(const CliBridgePathCfg *args);

struct CliBridgePathCfg
{
    CliJson *json;
    const char *path;
    const char *text;
    unsigned long long size;
};

struct CliBridgeCfg
{
    CliJson *json;
    const char *root;
};

typedef struct
{
    unsigned int (*read)(const CliBridgeCfg *args);
} CliBridgeNs;
EMBED_TABLE_LAYOUT(CliBridgeNs, read);
EMBED_TABLE_STORAGE CliBridgeNs cli_bridge EMBED_UNUSED = {
    .read = cli_bridge_read,
};

typedef struct
{
    unsigned int (*klq)(const CliBridgePathCfg *args);
    unsigned int (*klm)(const CliBridgePathCfg *args);
    unsigned int (*ruleset)(const CliBridgePathCfg *args);
} CliBridgePathNs;
EMBED_TABLE_LAYOUT(CliBridgePathNs, klq, klm, ruleset);
EMBED_TABLE_STORAGE CliBridgePathNs cli_bridge_path EMBED_UNUSED = {
    .klq = cli_bridge_klq,
    .klm = cli_bridge_klm,
    .ruleset = cli_bridge_ruleset,
};

#endif
