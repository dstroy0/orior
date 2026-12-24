# ui audit findings

The pass that writes the comments of `ui/` in ASD-STE100 changes comments only. This list keeps the code findings that
the pass finds. Each finding gives the file and its line on `main` at the time of the entry. It also gives what the
code does, and the commit that the history points to. No fix for these is on `main` yet. A finding stays on the list
until a fix lands and a test shows the fix works.

## Open

### The Requests job and Copy as curl race in comms_test

`utils/test/src/ui/gui/comms_test.c:228` runs the eight Comms commands in a row. `send-request` starts a job,
`requests_send_run` at `ui/cli/src/requests/requests_pane.c:1127`, and the next commands run on the main thread while
it works. In 3 of about 14 runs under `harness.py window check comms` the job faults in `mmgr_memor_cmp`, called from
`parse_begins` at `ui/cli/src/requests/requests_parse.c:55`. At that time the main thread is in `cli_requests_nearest`
at `requests_values.c:58`, under `cli_requests_pane_curl`. Each thread reads the file through `document_text_each`
and parses its own copy.

The fault did not come in 10 runs of the program alone, nor in 8 under gdb. The cause is still to find.

### A tab's command of the door takes the view's key, not the file's path

`imp tab tab-group <file> [group]` and the other rows of the Tab popup name `<file>`. The window finds the tab by its
view's key in `cli_tab_commands_at`, `ui/cli/src/command_line/tab_commands.c`. The key is `window:` and the path under the tree, as
`ui/cli/src/editor/view_files.c:166` writes it. A path alone, as `imp tab tab-group ui/a.c pair` gives it, finds no tab.
The window then does nothing and says nothing. The sweep's forms pass a path, and they report such a run as ran.

### Every Linux build of the CLI fails to link

Commit ee05ec5ac added `includes/platform/posix/linux/linux_runtime.c`, the entry of a static program with no C
library, with its own `_start`. The platform's `find` in `ui/cli/build.sh:146-149` takes every posix source but the
probes, `tessera_run` and the window. Thus the file goes into the library. The same commit took
`includes/platform/platform_process.c`, which defines `linux_program_run`, out of the sources, and the link still uses
the C library's start files. The bundler's link then stops with `multiple definition of '_start'` and
`undefined reference to 'linux_program_run'`. The sonarcloud workflow and `harness.py cli coverage build` on the Pi
stop there, and no coverage comes out.

### Declarations with no definition

- `ui/cli/src/builds/version_catalog_internal.h:130` declares `void cli_versions_release(void);`.
- `ui/cli/src/plugins/validate_internal.h:218` declares `void cli_validate_release(void);`.
- `ui/cli/src/code/schema_internal.h:201` declares `void cli_schema_release(void);`.

Commit 25c1fe986 took out the bodies of these calls, and no file in the repository defines or calls them now. A call to
any one of them links to nothing.

### An include between the license lines

`ui/cli/src/databases/db_grid.c:2` is `#include "../text/text.h"`. It is between the copyright line and the
`SPDX-License-Identifier` line. Every other file has the two license lines first, and a check that reads the head of a
file for the license can miss this one.

### Counters that nothing reads

`ui/cli/src/runs/qry_queue.c:47-49` keeps `s_transferred`, `s_failed` and `s_last_err`. The queue writes them at lines
89-93 and 122-126. Commit e7d2ea451 took out `cli_qry_queued`, which wrote them out as
`{"passed", "dumped", "failed", "message"}`. No code reads them now.

### Contexts that no call takes

- `ui/cli/src/requests/requests_internal.h:30` declares `CliRequestsSentCtx`, and line 474 defines it. Commit
  5e63781db took out `cli_requests_send`, the only call that took it.
- `ui/cli/src/requests/requests.h:35` declares `CliRequestsAddressCfg`, and line 80 defines it. Commit 5e63781db took
  out `cli_requests_get`, the only call that took it.
- `ui/cli/src/editor/pages.h:21` declares `CliPagesOutCfg`, and line 104 defines it. Commit 5e63781db took out
  `cli_pages_read`, the only call that took it.

No code uses these types now.

### Two functions with one name

- `ui/cli/src/command_line/command_line.c:60` defines `void command_line_cut(const CommandLineTextSizeCtx *args)`, which
  `command_line_internal.h` declares for the whole program. `ui/cli/src/editor/cli_pages.c:81` defines
  `EMBED_INLINE CliPagePiece command_line_cut(const PagesEditCtx *args)`, a different function with the same name. The build
  compiles now, because `cli_pages.c` does not include `command_line_internal.h`. Where a file includes both
  declarations, the build stops with a conflict of types. The library keeps one global namespace, and each name stands
  for one function.

## Comments still to correct

- About 240 comments in `ui/` name a lock. Commit 76c9f3583 took out every mutex, but some locks are real:
  `checkers_lock`, `lsp_writer_lock`, `cli_archive_lock` and `cli_validate_lock`. The pass checks each comment
  against the code of its file when it gets to that file.
- `includes/toolchains/toolchains_chosen.c` says "Under the cache's lock" at lines 375, 398, 454 and 518, and line 31
  says each tool locks the cache. Commit 76c9f3583 took the cache's lock out of that file, and it has no lock now.

## Strings still to check

- Commit d1737cb53 swapped words in string literals as well as in comments. For example,
  `ui/cli/src/machine/reach.c:694` was "the command's id does not fit what the window keeps", and it is now "...what
  the window retains". A grep of that commit finds 871 added lines with a quoted "retain", "located" or "positioned"
  word. That count is from the grep alone, and those lines are still to read. A string is code, and thus the comment
  pass leaves it as it is.

## Checked, not a fault

- clangd marks `BLOCK_TAB_BEADS` as undeclared at `ui/gui/src/preferences.c:1795` and `ui/gui/src/tabs.c:273`. The
  build defines it through `-DBLOCK_PARTS_OWN(part_)=part_(TAB_BEADS,2u)` in `ui/cli/build.sh:117` and
  `utils/test/src/ui/gui/gui_test.sh:44`. The editor's compile flags do not have that definition.
- clangd marks the member `export` at `ui/cli/src/databases/db.h:352` as an error. Thus clangd reads the header as
  C++, where `export` is a keyword. In C it is a plain name, and the C build compiles it.
