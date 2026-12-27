// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_check.h: the checks of orior's C side. Each check prints `ok` or `FAIL` and what it checks. The count and the
// failures come last, as the harness reads them, `N checks, M failed` (cli_check.c)
#ifndef CLI_CHECK_H
#define CLI_CHECK_H

#include "../../../../../includes/develop/editor/view.h"
#include "../../../../../includes/program/command_line/command_line_base.h"
#include "../../../../../includes/text/json_tree/json_tree.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/glyphs.h"
#include "../../../../../ui/cli/src/builds/builds.h"

// The system's pages the window's block lays out in, the CLI's (includes/window/window_pages.c). Then the faces the
// window's glyphs read, this system's (ui/gui/src/faces.c)
const BlockPages *window_block_pages(void);
const GlyphsFaces *window_glyph_faces(void);

// the largest monitor a check reserves the window's block for, every raster a check draws a part of it
#define CLI_CHECK_MONITOR_WIDTH 3440u
#define CLI_CHECK_MONITOR_HEIGHT 1440u

// the checks begun: this process put on a lane as the one command it runs, the lane's cells rewound by cli_on_check
void cli_check_begun(void);
// a check made: whether it passed, and what it checks
void cli_check(int passed, const char *what);
// a check that `size` bytes of `text` are `required`, printed with what it checks and, where it failed, what came
void cli_check_text(const char *text, unsigned long long size, const char *required, const char *what);
// the folder `name` of the run's folder, removed whole and made anew, its full path into `full`, PATH_MAX_LEN
// bytes
void cli_check_folder(const char *name, char *full);
// `size` bytes of JSON read into the tree the checks share, in place of its last text. Returns the tree, its root into
// `root`, JSON_NONE where it is no JSON
const Json *cli_check_parsed(const char *text, unsigned long long size, unsigned int *root);
// a string member of a node of the shared tree, the empty text where it has none
const char *cli_check_member_text(unsigned int node, const char *name);
// The first finding of the shared tree's array `found`, a build file's diagnostics. Its code is `code` and its message
// contains `part`, each where it is not EMBED_NULL. Returns its node, JSON_NONE where none is
unsigned int cli_check_finding(unsigned int found, const char *code, const char *part);
// whether one of the completion items shows `label`
int cli_check_completes(const Completions *items, const char *label);
// what completes the end of `text`, an ASCII text of the build file at `path` of the tree at `root`
const Completions *cli_check_build_completed(const char *root, const char *path, const char *text);
// The server the tests of `name` reach, where one runs. Its host goes into `host`, NAME_MAX_LEN bytes, and its port
// into `at`. They come from ORIOR_<name>_ADDRESS, `host:port`, else they are 127.0.0.1 and `port`
void cli_check_server(const char *name, unsigned int port, char *host, unsigned int *at);
// the checks' count and their failures printed: the code to exit with, 1 where one failed
int cli_on_check(void);
// The frame of the view under `key`, built and read into the checks' own buffer, EMBED_NULL for none. The next read
// replaces it. The kept read reads the frame the view built last, and builds none
const ViewFrame *cli_check_frame(const char *key);
const ViewFrame *cli_check_frame_last(const char *key);

#endif
