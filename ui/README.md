# The orior app

One window for the engine. **Run** starts each build, ingest, run, render, sim, viewer, stage pipeline
and test suite in the tree. It shows their output as it arrives, and opens each page that a viewer
writes in a window of its own. **Edit** is the editor for `.g`, `.gsm` and the k-files, with each file
type's definition beside the file.

In a file of `src/cu/transpiler/lstar/protocol/table/`, the bridge shows beside it as well. For the key
under the cursor, it shows its pairs and their verdicts in `Lstar.klq`, its name in each `.klm`, and
each ruleset's entry of that name.

The app reads all of it from the tree each time:

| what | read from |
| --- | --- |
| the builds | every `build*.sh` under `src/`, `utils/maint/engine/`, `utils/maint/texbuild/` and each example |
| the protocol | every `klq_*.sh` under `utils/maint/engine/`: its modes from its usage lines, and its settings, `KLQ_TRACE` and `KLQ_SEED`, from its opening comment, each set in the script's environment |
| ingest, the run parts, render | `examples/cell_tracking/src/track_driver/track_driver.cu`, its usage text |
| the sims | the `case` in `src/sims/run.sh` |
| the other runs | `examples/navier_stokes/run.sh` and its cfgs, `examples/qasm/run.sh` and its circuits |
| the viewers | every `build_*_view.py` under `examples/` |
| the stages and the pipelines | `examples/<subject>/<n>_<stage>/*.py` |
| the tests | every `run.sh` under `utils/test/` and each example's `test/` |
| the languages and file types | `src/lng/*.tsv` and `includes/file_defs/*/*.oracle.tsv` |

A job's description is the opening comment or docstring of its own file.

## The protocol panel

The protocol is one job, the course, which runs the passes in order. It is the Protocol menu's one entry, the Protocol button of the strip, and the one job that the Run view lists under protocol. Its other commands belong to the command line: a query, a learn pass, a cross, a write or the pairs. A protocol job launched either way shows its run as it goes in the protocol panel, in place of a console tee.

The panel reads the run where the run writes it (the table's run section). That is the run's buffer in shared memory through `qry_read`, from where its last read stopped. It reads each blob's sequence, time, priority, member, size and name, in the order of the writer. The panel is the run's telemetry, for an engineer who tunes the protocol.

The panel keeps the job's option fields at the top, as the run started with them. Under them, the console box holds the run as tabs: the overview and the console. The overview is the run's line:
- a circle for each step, with its name;
- the fuse between them, burnt behind the step under way and afire at it;
- the fuse part way to the next, by the progress of the step's own pass;
- that progress, from the run's blobs as each round places its questions and answers;
- a step where the course stopped, in the error's color.

The panel reads the course's steps off its console lines: `course: <n> steps: ...` before the first, and `course: step <k> of <n>: <name>` at each. A pass run alone shows its own steps: Tools, Run, Carried in, Plan, its rounds, Written and Leave.

Under the line, one line of words says the step and its round, the answers of the questions, and the time gone. It also says the questions withheld, refused and faulted, and any panics. It counts them off the console and the run's buffer.

A run whose buffer the window cannot read leaves the panel to the console.

Checks:
- the app's harness holds that a recorded run's blobs reach the line's nodes;
- it holds that a plan of many rounds is one stretch;
- it holds that a plan read late counts the earlier rounds as rounds;
- `imp protocol learn dry 1 --leave none` is the end-to-end run, with nothing launched.

## Precepts

1. Never cause the user friction: a fast response. The user does what they need to, while our processes run in the background.
2. Always give graceful errors that hold their state.
3. Do not annoy the user. If they try to do something, notify them, and then leave them alone.

## How a feature is made

1. Build the feature.
2. Put its check in `utils/test/src/ui/gui/window_test.c`, the window's checks, and in a command line module's Unity suite under `utils/test/src/ui/cli/unit/`.
3. Check a feature of the window in each way of use. That is each press, key, menu item, drag, hover and wheel sent to the window through its door. It is also each state it can be in, and each error it can give. Check each for what it shows and what it does.
4. `python utils/test/harness.py window check` runs the window's checks.
   `python utils/test/harness.py window test` sweeps each command and option of the command line over a window of its own.
5. Commit and push the feature once all of it passes.

Each program that the tree builds has the name orior_<thing>. Only `bin_names.tsv` at the top of the tree keeps the names. Each row is an id, its name, what it is, where its sources are, and where the build puts it. A build script, the harness and the window's scripts read a name from there by its id and write none of their own.

## Testing it

```
python utils/test/harness.py window check [NAME...] [--on HOST | --docker]
python utils/test/harness.py window test [--only TEXT] [--monitor N]
python utils/test/harness.py cli test [MODULE]
```

The window's checks build the window's C into one program with the checks. They run them with no
display: here, on a Linux host over ssh, or in the harness's own Docker image from `test/docker/`.

The sweep starts the released window on a tree and a home of its own. It uses the harness's display, or
the one that `--monitor` or `ORIOR_TEST_MONITOR` numbers. It sends it each command and option of the
command line, with a picture of each that acts in the window. Its report is in
`build/ui_test/cli_sweep/<time>/cli_sweep.md`. The command line's Unity suites run under `cli test`.

`.github/workflows/ui.yml` runs the checks and the suites on each pull request, beside CodeQL and
SonarQube Cloud. `.github/workflows/bounds.yml` keeps each copy of a text by its own length to the room
of its place, by `utils/maint/source/bounds_check.py`. A copy whose types do not show that it fits
needs a row of `utils/maint/source/bounds_read.tsv`. That row says why a person found it sound.

## Running it

The window and the command line are C, built by `ui/cli/build.sh` through the harness:

```
python utils/test/harness.py build gui
```

Clone with `--recurse-submodules`, because MMgr, base, window, arto and tessera are submodules. Before the first compile, `ui/cli/build.sh` checks each program, header and submodule that the build needs. If the machine does not have one, the build stops. It shows each part that the machine does not have, and the command that installs it. It knows apt, dnf, pacman, apk, zypper, brew and winget. Install the parts, then run the build again.

| system | the build needs |
| --- | --- |
| Linux | clang, CMake, Ninja and binutils. The window needs no X11 library: it speaks the X protocol itself. Install lld also: without lld, the link needs the LTO plugin of clang. |
| Windows | Git for Windows, LLVM, CMake and Ninja |
| macOS | the Xcode command line tools, CMake and Ninja. The window reaches AppKit through the runtime of Objective-C, and needs no other library. |

`utils/test/window_packages.tsv` gives the package of each part for each manager, and `utils/test/window_managers.tsv` gives the install command of each manager. The build and `harness.py window check --on` read the same two files.

The programs land under `build/cli/<target>/`: `imp`, the command line, and `tab`, the window, as
`bin_names.tsv` at the top of the tree names them. `python utils/test/harness.py package` makes
the install bundle of a target with the license texts, and `package --check` installs and removes it.

orior files the errors it meets as issues on dstroy0/orior on its own, and asks once whether to,
yes the answer given by default. The installer asks as it installs; every other install asks on its
first run, in the window or at the terminal. Help, Automatic Error Reports turns it on or off later,
and `ORIOR_NO_REPORTS` turns it off for a run.

| platform | also needs |
| --- | --- |
| Windows | Git for Windows for the bash the scripts run in |
| macOS | the Xcode command line tools |
| Linux | `libssl`, by its name in the distribution |

The app works on the tree where it starts, or the one that `ORIOR_ROOT` names. `ORIOR_BASH` and
`ORIOR_PYTHON` name the bash and the Python for the jobs, where the ones on the path are the wrong
ones.

## orior's own folder

orior keeps what it carries from one run to the next in a folder of its own. That is `orior` in
`%APPDATA%` on Windows, in `$XDG_CONFIG_HOME` or `~/.config` elsewhere, or the folder that `ORIOR_HOME`
names.

| what | where in it |
| --- | --- |
| the settings Preferences and the menus set, the macros retained, and whether errors file on their own | `settings.json` |
| each theme of the reader's | `themes/`, a file each, named for the theme |
| the reader's plugins | `plugins/`, a folder each |
| each plugin's own settings | `plugin_settings/`, a file each, named for the plugin |
| the window colors of a theme, as Export writes them and Import reads them | `user.css` |
| the toolchains the reader added | `user_toolchains.json` |
| the panes, each tree's tabs and the files opened last, the places left in them, bookmarks, breakpoints, watches and the values each job last ran with | `state.json` |
| the text of each tab with changes not saved | `backups/`, a file each |
| each file's Local History | `history/` |
| the repositories File, Open, Repository clones | `repositories/` |
| the hashes of the files each deployment last sent to each place | `deployed/`, a file each |
| each taking of another machine's settings, the files it wrote over as they were | `carried/`, a folder each |
| each address orior has reached off this machine, when and what for, the last thousand | `network.jsonl` |
| the reader's language files, which give the window's texts in another language | `languages/`, `<tag>.json` each |

`settings.json` and `state.json` hold each entry under its own key, as JSON. The app reads the folder
as it starts, and that takes in an edit from the time it was not open. A key taken out goes back to its
default.

A tree's own settings are in `.orior/settings.json` at its top folder. They are over the reader's as
the tree opens, and each time the file changes. Preferences, Settings in force, shows each setting
that a file sets, its value, and the file it comes from.

A settings file, the tree's or `settings.json`, is JSON with comments and trailing commas. It has keys
of its own beside its settings:
- `takes`, the path of another settings file, from the file's folder, whose settings it changes;
- `windows`, `linux` and `macos`, the settings for that system alone;
- `machine`, in `settings.json`, the settings for this machine alone;
- `[type]`, as `[markdown]`: for each scheme, `theme.dark` and `theme.light`, the theme of that language's files.

Text in a value names three kinds of thing:
- another setting's value, as `${setting:name}`;
- a variable of the system's environment, as `${env:NAME}`;
- the home folder, the tree's folder and the system, as `${home}`, `${tree}` and `${system}`.

A tree's file does not set `signing.`, `environment.`, `checkers` or `titlebar`, which
run programs or name the reader's own.

```json
{
  "takes": "../shared/settings.json",
  "render-whitespace": "true",
  "windows": { "zoom": 1.25 },
  "[markdown]": { "theme.dark": "Light" },
  "fonts": { "--code": "${env:CODE_FONT}" }
}
```

A theme's file in `themes/` holds its name, the scheme under it, and its colors. Among them is one
for any type of token that a grammar names, as `--t-string-escape`. Where it has them, it also holds:
- `image`, a picture behind the editor as a data address, with the share of it that shows;
- `icons`, each a pattern of files' names, the mark that the explorer shows for them, and its color.

 Preferences,
Colors, marks each color whose contrast with the color under it is under 4.5:1.

```json
{
  "name": "Night",
  "base": "dark",
  "colors": { "--t-string-escape": "#ffb86c" },
  "image": { "src": "data:image/png;base64,…", "opacity": 0.15 },
  "icons": [{ "pattern": "*_test.c", "mark": "T", "color": "--t2" }]
}
```

Preferences, Settings on Every Machine, sends a set of files to a file or a folder of the reader's.
The folder can be a repository, with its commits made and pushed. The set is `settings.json`, the themes, the plugins
with each one's own settings, `menus.json` and `user.css`. It takes them in from one on another
machine.

What an intake would change shows first, a file at a time, and `settings.json` a setting at a time.
Nothing goes to disk until the reader takes the chosen part. `carried/` keeps each intake, and the list
there undoes it. `machine`, `signing.`, `environment.`, `memory-budget`, `cores-reserved` and
`carry.place` stay on the machine that set them.

orior reaches an address off this machine only for what the reader asked of it:
- a request sent, or a database connected;
- a debug adapter joined, or a command run over ssh;
- a repository cloned, pulled or pushed;
- an error report that the reader let file on its own.

It sends nothing about the reader. Help, Off the Network, kept as `network`, holds it off the network
entirely. It refuses each reach, with what it was for. A tree's settings file does not set it. Help, Network… lists each address reached,
when and what for.

The window shows in the reader's language where a language file gives it. The file is
`languages/<tag>.json`: each of the window's English texts with the reader's for it, as
`{ "File": "…" }`. The setting `language` names the tag, chosen in Preferences, or the system gives
it. A text that the file does not give stays in English. The editor's text, the terminal's, and
the files' names never change.

In the editor, take a line where Hebrew, Arabic or another right-to-left script meets left-to-right
text. The editor draws it in the order of a read, and the arrows move by that order. A press or a
selection lands where the page draws each character. The word keys count a character's marks as part
of its word.

File, Plugins reads a catalog of plugins that others publish, at an address that the reader names on
the web or on this machine. It installs a plugin that the search finds from its package, a JSON file of
its files by name. Its hash and its version must be those that the catalog gives.

A script plugin's plugin.json
says what it reads and writes, as patterns of the tree's files, and the hosts it reaches. It also
names the keys of the secrets it keeps in the system's keychain. It runs
only once the reader lets it, and Install lets it as the catalog showed. Each call stays inside what it
asked for. Only Update updates a plugin, and an update that asks for more waits for Let It Run.

A script plugin's `server` lists in `methods` each method the plugin takes from its language server.
The window drops each other message of the server and logs it in confinement.jsonl. A request for a
method outside the list gets Method not found.

```json
{ "orior": "plugin catalog", "plugins": [{ "id": "word-count", "name": "Word Count", "version": "1.2.0", "about": "Counts a file's words.", "package": "word-count-1.2.0.json", "sha256": "…", "reads": ["**/*.md"], "writes": [], "reaches": [] }] }
```

A tree names its deployments in `deploy.json` at its top folder. Each is a job of Build. It holds
its name, the folder whose files go, and the patterns of the files that stay. It also holds the places,
and how many releases each place keeps.

```json
{"deployments": [{"name": "site", "from": "dist", "exclude": ["*.map", "drafts/"], "to": ["me@web1:/srv/site", "docker:web:/srv/site"], "retain": 5}]}
```

A place is an address as File, Open, Folder on Another Machine… takes one, or a folder on this
machine. A machine takes each deployment as a new release under `releases/`, and `current` turns
to it once each place holds it. `"inPlace": true` sends the files into the folder itself, as a folder
on this machine always takes them. `deployed/` in orior's own folder keeps the hashes of the files
last sent to each place. They tell when a file changed at a place since.

A tree's builds sign the programs they make where `settings.json` names how:
- `signing.windows`, a certificate's thumbprint in the reader's store or the path of a `.pfx` file;
  its password comes from `ORIOR_SIGN_PASSWORD`, and from no file;
- `signing.timestamp`, the address of a timestamp server;
- `signing.macos`, the identity that `codesign` signs with;
- `signing.notarize`, the keychain profile that `notarytool` sends the program with.

## The command line

The programs are `imp`, the command line, and `tab`, the window, over the same jobs and the same
door. A menu's title and one of its commands are the words for it, read from `cli/commands.json`,
the file that the window also draws the menus from. [The app](../docs/app.md) is the guide to the window and the
command line, and `imp help` lists every word.

From inside the tree, `build/cli/<target>/imp run list` runs it without an install.
