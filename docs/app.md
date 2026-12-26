# The app

`orior` is one program with two faces. One is a window that runs each job in the tree and edits its files. The other is a command line over the same jobs. You do the majority of what follows from the window, and each menu command is a word at the command line as well.

## Get started

1. **Install orior.** [The latest release](https://github.com/dstroy0/orior/releases/latest) has one archive for each system, with impero (`imp`), tabvla (`tab`) and the license texts in it. Unpack it anywhere, open a terminal in the folder and run the install:

    ```sh
    ./imp file install          # Linux and macOS
    imp.exe file install        # Windows
    ```

    It shows the license and asks you to accept it, copies the programs into your programs folder (`~/.local/orior`, or `%LOCALAPPDATA%\Programs\orior` on Windows) or the folder you name after `install`, and puts `imp` and `tab` on your PATH: links in `~/.local/bin`, or shims in the install folder's `bin` on Windows. A name that already answers to another program is left to that program and said so; `--no-imp` and `--no-tab` leave a name out by choice, `--aliases` writes shell aliases in place of links, `--checks-host user@host` names the Linux host the window's checks run on, which Preferences holds under Window Checks, and `--accept` and `--yes` answer the questions on the command line. `imp file uninstall` takes everything the install made out again, and `--files` removes your settings, themes and terminal logs too. From a clone, `python utils/test/harness.py package` builds the archive.

    The programs are not signed. Windows warns before the first run; choose More info, then Run anyway. On macOS, right-click the program and choose Open the first time.

2. **Open it and clone orior.** Started outside a tree, orior offers Open and Clone Repository. Clone Repository already holds orior's own address: choose the folder the clone goes in and press Clone. The window opens on the tree when the clone is complete. It needs [git](https://git-scm.com/downloads), and on Windows, Git for Windows, whose bash the jobs run in.

    ![Clone Repository with orior's address, the folder to clone into, and the progress bar while git receives the objects](https://github.com/dstroy0/orior/raw/main/ui/docs/img/clone.png)

3. **Run a job.** The Run view, from the chart icon at the foot of the tool strip, lists every job. Choose one, set its values and press F5.

In a clone, it also runs with no install. The harness builds the two programs under `build/cli/<target>/`:

```sh
python utils/test/harness.py build gui          # build impero and tabvla
build/cli/x86_64-pc-windows-msvc/tab.exe        # open the window
build/cli/x86_64-pc-windows-msvc/imp.exe run list   # the command line given words
```

The window works on the tree it starts in, or the one `ORIOR_ROOT` names. Started anywhere else, it offers Open and Clone Repository, and File, Open, Folder and File, Clone Repository move it to another tree at any time. Each tree retains its own open tabs.

| File | holds |
| --- | --- |
| Create | File (Ctrl+N) and Folder, each named by its path from the tree's top, the open file's folder to start with; and Repository, which asks whether git makes it here in the open tree or in a folder chosen |
| Open | File (Ctrl+O), a file of the tree from the system's picker; Folder, another tree; and Repository, an address that is cloned into orior's own folder and opened, or opened as it is where it was cloned before |
| Clone Repository | an address and the folder its clone goes in: beside the open tree, or somewhere else |

[The app's own page](https://github.com/dstroy0/orior/blob/main/ui/README.md) covers the installers, what each platform needs, and where the window reads each job from.

## The window

![The Edit view with a coherence file open, the bridge beside it and the terminal under it, each part numbered as in the table](https://github.com/dstroy0/orior/raw/main/ui/docs/img/window.png)

| | part | what it holds |
| --- | --- | --- |
| 1 | Top bar | File, Edit, Selection, View, Go and Run, the Build and Test jobs, Terminal and Help, then the tree's name and its branch, with a star where a file differs from the last commit. At its right end Preferences, Notifications, which retains what the status bar has said, Toolchains, and m, which shows or hides the definitions, then the window's own minimize, maximize and close. The bar is what the window moves by: a press on its empty middle drags it, and a double press maximizes or restores it. A key displayed beside a command runs it from anywhere in the window. |
| 2 | Tool strip | an icon for each tool window down the left edge, the one open marked in signal; a press on it again closes it. The pointer resting on Explorer, Structure, Commit, Run, Problems or Git shows its pane from either view, a pointer only passing over the strip changing nothing. A press on the icon or in the pane retains it; leaving the strip and the pane without one brings back the pane chosen before. At the top Explorer (the Edit view and its files, Ctrl+Shift+E), Structure (the open file's outline), Commit (the files that differ from the last commit, the Timeline and Local History), and more panes; under them, a line apart, the jobs of Protocol, Ingest, Render, Sim, Pipeline and Stage, each a menu beside its icon. At the foot Run (the Run view and its jobs, Ctrl+Shift+D), Debug, Terminal, Problems (the open files' diagnostics, marked while there are errors) and Git (the branch's commits). |
| 3 | Explorer | the panes of the icon chosen. For Explorer: Search, Usages, TODO, Open Editors and the tree's files. Its … menu shows or hides each pane. |
| 4 | Editor | a tab for each file, and the minimap down its right edge |
| 5 | Definitions | the definition of the open file's type, and in a coherence file, the bridge |
| 6 | Terminal (Ctrl+`) | a shell in the tree's top folder, under both views. What scrolls off its top goes to a file the system deletes when the app closes, and the window holds only the lines in sight and those just above the prompt, reading the rest back as it is scrolled to. |
| 7 | Status bar | the open file's breadcrumbs, its folders, it and the symbols the cursor is in; the runs going; the memory the app and every process it started hold, each part displayed on hover. In the Edit view, the cursor's line:column, the selection, the line ends, the encoding, the indent, and a lock that makes the file read-only for as long as its tab is open. |

The panes at the sides collapse toward their edge a moment after the pointer leaves them, and the pointer at that edge brings them back. Ctrl+B shows or collapses the view's own pane, and View, Auto Collapse Panes retains them open.

## Run a job

1. Choose Run at the foot of the tool strip (Ctrl+Shift+D), or open the menu of the job type.
   Build and Test are on the top bar. Protocol, Ingest, Render, Sim, Pipeline and Stage are on the tool strip.
2. Choose the job. The arrow keys move through the list, and a job's description is the opening comment of its own file.
3. Set its values and press F5 to start it. Shift+F5 stops it.

![A test job a minute into its run. Its output is above the fuse and the time ruler, and the pointer reads 34.09 s off the ruler.](https://github.com/dstroy0/orior/raw/main/ui/docs/img/run.png)

The output streams as it comes. The fuse along its foot burns on the time ruler under it, with its head at the latest moment of the run. It flashes when the run ends well, and sputters dark when the run fails or you stop it. The ruler marks where each step started and where the output came, in red where it went to stderr.

The wheel over either one zooms the time down to a few milliseconds across, and so do + and - when the ruler has the keys. A drag, or Left and Right, moves it, and 0 or a double click fits the whole run again. A page that a viewer writes opens in a window of its own.

## Edit a file

Open a file from the tree, from Go to File (Ctrl+P), or from the command line with `orior <file>:<line>:<column>`. The editor colors `.g`, `.gsm`, the k-files and every language under `src/lng/`, and shows the type's definition beside the file. In a file of `src/cu/transpiler/lstar/protocol/table/`, the bridge shows beside it. For the key under the cursor it lists its pairs and their verdicts, its name in each language, and the entry of each ruleset. Each line is a click from its file. A file that is not text opens as its bytes.

A file too large to read whole opens at your last line in it, and reads outward from there.

| to | do this |
| --- | --- |
| complete the word at the cursor | Ctrl+Space; a hover over a word shows what it means |
| add a cursor | Ctrl+Alt+Up or Ctrl+Alt+Down; Ctrl+D adds the next occurrence of the selection, Ctrl+Shift+L every one |
| select a column | drag with Shift+Alt pressed, or turn on Selection, Column Selection Mode and drag |
| move or copy lines | Alt+Up and Alt+Down move them; Shift+Alt+Up and Shift+Alt+Down copy them |
| rework lines | Selection holds Join Lines (Ctrl+J), Sort Lines Ascending and Descending, Delete Duplicate Lines, and the case changes. With nothing selected, sorting and duplicates take the whole text and a case change takes the word at the cursor. |
| comment lines | Ctrl+/ |
| format the file | Shift+Alt+F, or Edit, Format Document: Black for Python, clang-format for C, C++ and CUDA, rustfmt for Rust, Prettier for JavaScript, CSS, HTML, JSON, Markdown and YAML. Each retains to the project's own pyproject.toml, .clang-format, rustfmt.toml or .prettierrc, and one undo takes it back. |
| run the file | Ctrl+F5, or Run, Run Without Debugging: it is saved, then runs in the terminal with its language's toolchain. Python, R, Ruby, JavaScript, the shells and PowerShell run as scripts; MATLAB runs with -batch, or in Octave where MATLAB is not installed; Lean with lean --run, TeX with latexmk, netlists with ngspice or LTspice, VHDL with GHDL; C, C++, CUDA and Rust are compiled to build/run/ and run. |
| fold | the arrow in the gutter; Ctrl+K Ctrl+0 folds everything and Ctrl+K Ctrl+J unfolds it |
| grow the selection | Shift+Alt+Right takes in the word, then the string or brackets around it, the line and each block out from there; Shift+Alt+Left gives each step back |
| see a file twice | View, Split Right (Ctrl+\) or Split Down, or a tab's menu: a second editor on the file beside the first or under it, the text the same in both and the cursor and place each its own. The menus act on the one last pressed in. View, Join All Editor Groups, the × over it, or closing the file's tab closes it. |
| see a LaTeX or a Markdown file as its pages | View, Open Preview to the Side (Ctrl+K V). The pages follow the text while you type, and show the PNG, JPEG and PDF graphics that the text names. |
| read a PDF file | Open it as you open any file. The editor shows its pages, and shows them again each time the file changes. |

In C, C++ and CUDA the editor asks clangd, from File, Toolchains, what the code means; in Rust it asks rust-analyzer, and in Python Pyright. A wavy line marks each error in red and each warning in yellow, and a hover over it says what is wrong. Problems on the tool strip lists them, and F8 and Shift+F8 step to the next and the previous. A hover over a name shows its type and its declaration. Ctrl+Space completes from what the code declares, and F12 or a click with Ctrl pressed goes to a definition.

| to | press |
| --- | --- |
| list every place a name is used | Shift+F12 or Alt+F7, Go, Find All References: the References pane in the side lists them by file, each with its line, and a row opens the file at the name. The tree answers, in every language its grammars read. |
| rename it everywhere | F2 or Shift+F6, Edit, Rename Symbol: type the new name over the old and press Enter. Open tabs change where undo takes it back, and files no tab holds are written. |
| fix what is marked | Ctrl+. or Alt+Enter, Edit, Quick Fix, or the bulb beside a marked line: the fixes and refactorings the server offers there. |
| see a call's parameters | Ctrl+Shift+Space, Edit, Trigger Parameter Hints. It opens on its own as ( or , is typed in a call, the parameter the cursor is at in bold. |
| read a name's documentation | Ctrl+K Ctrl+I or Ctrl+Q, Edit, Show or Focus Hover |

## Commit, push and pull

Commit on the tool strip lists each file that differs from the last commit. Each has a box that says whether the next commit takes it, and each box stays ticked until you clear it. A press on a file shows its changes side by side over the editor, with the last commit on the left. F7 and Shift+F7 step through them, and Escape closes them. Under the files are the message, then Commit, or Commit and Push. Both save the open files first and run the tree's own hooks and signature.

Where git refuses, its words show under the buttons. The bar of the window reads the tree again, and rolls the chosen files back to the last commit after a second press. It pulls only where nothing would merge, and pushes. Beside it is the count of commits that the branch is behind and ahead of its remote. Git on the strip lists the commits of the branch.

## Debug a file

Run, Debug File (Shift+F9) runs the file in the editor under the debugger of its language. That is lldb-dap for C, C++ and Rust, built first with clang or rustc into build/debug/. It is gdb on Linux and macOS, and debugpy for Python. A press in the strip of the gutter left of the line number, or F9, sets a breakpoint there. The dot is hollow where the debugger could not bind it to code.

Where the program stops, its file opens at the line, marked until it runs on. The Debug window under the editor (View, Debug, Alt+5) shows the calls in Frames, and the variables and watches of the chosen frame in Variables. It shows the output of the program in Console, whose field evaluates in that frame.

| to | press |
| --- | --- |
| continue | F5 |
| step over, into, out | F10; F11 or F7; Shift+F11 |
| pause | F6 |
| stop, or start again | Shift+F5 or Ctrl+F2; Ctrl+Shift+F5 |

The lldb-dap of the LLVM release loads the library of Python 3.11, and orior gives it the install folder of Python 3.11. Where it does not start, File, Toolchains says what it lacks. debugpy goes into the Python orior uses with `python -m pip install debugpy`.

![A C file with factor not declared: a red wave under it, and the hover with what clangd found](https://github.com/dstroy0/orior/raw/main/ui/docs/img/clangd.png)

clangd reads the compile flags of each file from `build/compile_commands.json`, which `python -I utils/maint/engine/clangd_database.py` writes. Run it once after a clone, and again after you add or move a file.

## Check a Lean proof

A proof can fail for a reason outside its mathematics. Lean stops an elaboration that takes too many heartbeats, recurs too deep or runs out of stack, and the error reads like any other. Run, Validate (Ctrl+Alt+F5) checks the Lean file in the editor and tells the two apart. Where Lean stops at a limit, the check runs again with a higher limit, step by step up to a ceiling. It goes on until the file goes through or stops for another reason.

A `set_option` in the file rises with it. The file itself stays as it is: the checks run on a copy beside it, which they delete after.

| marked | means |
| --- | --- |
| math | an error Lean reports with every limit raised: the proof is wrong as written |
| barrier | a limit stopped Lean here; the hover says the setting it goes through at, or that it still stops at the ceiling |
| axiom | a theorem rests on an axiom past `propext`, `Classical.choice` and `Quot.sound`: `sorryAx` from a `sorry`, or the answer of compiled code that `native_decide` took |
| flag | a place where an exact number is carried in a type that can lose it, such as `Float` or `UInt64`, or where compiled code is in for the definition the proof reads |

Each one shows in the editor as a wave with its hover, and the status bar says whether the file holds and at which settings. Inside a Lake project, found by its `lakefile.lean`, `lakefile.toml` or `lean-toolchain`, the check runs `lake env lean`. `orior run validate <file>...` does the same from the command line and exits 1 when a file does not hold; `--json` prints the report.

View turns three aids on and off. Sticky Scroll holds the opening line of each block around the top of the screen. Breadcrumbs shows the folders, the file and the symbols around the cursor, each a click from its target. Bracket Pair Colorization colors each pair of brackets by its depth.

Ctrl+S saves the file displayed and File, Save All saves every one. File, Auto Save saves each file a moment after it changes. File, Format On Save formats each file as Ctrl+S or Save All writes it, though not as Auto Save does. A formatter that fails says why on the status bar, and the save writes the file as it was. A tab with changes not yet saved asks for a second click before it closes. Closing the app with changes open retains them: they come back, still unsaved, the next time the tree opens.

## Find your way

![Go to File with fuse typed, fuse.js first and the characters each name matched marked](https://github.com/dstroy0/orior/raw/main/ui/docs/img/go_to_file.png)

| to go to | press |
| --- | --- |
| anything | Shift twice, Go, Quick Open: files, the open file's symbols and commands, each under its heading |
| a file | Ctrl+P, then part of its name. `path:line:column` goes to a place in it, and the files opened last come first. |
| a file opened lately | Ctrl+E, Go, Quick Open Recent |
| a line marked | Ctrl+F11, Go, Toggle Bookmark, marks the cursor's line with a ribbon in the gutter; Ctrl+Shift+F11, Go, Bookmarks, lists every line marked in the tree, each a press from its place |
| a command | Ctrl+Shift+P, or `>` in Go to File |
| a symbol in the file | Ctrl+Shift+O, or `@` in Go to File. The Outline pane lists them all. |
| a line | Ctrl+G, or `:` in Go to File |
| the matching bracket | Ctrl+Shift+\ |
| a definition, in C, C++ and CUDA | F12, or a click with Ctrl pressed |
| the next error or warning | F8, and Shift+F8 for the one before |
| where the cursor was | Alt+Left, and Alt+Right to come back |
| the tab displayed last | Ctrl+Tab; hold Ctrl and press Tab again to step further back |

## Search

Ctrl+F finds in the file and Ctrl+H replaces, with F3 and Shift+F3 for the next and the previous match. Ctrl+Shift+F opens Find in Files, the Search pane of the explorer. Case, whole words and regular expressions each turn on beside the field. The row of each file holds its count, and the row of a line opens the file at the match. `orior edit search <text>` searches the tree from the command line.

![The Search pane with makeRuler found four times in three files, beside the file it opened](https://github.com/dstroy0/orior/raw/main/ui/docs/img/find_in_files.png)

## Version control

The tree colors each file's name by how it differs from the last commit, with git's character after it. A folder with a changed file takes the color of that file with a dot, and the tree dims what the ignore files leave out.

In the editor, the gutter marks each line added or changed since the last commit, and each place where lines went out. A click on a mark shows the change under it: the lines the commit had and the lines there now. Revert puts the commit's lines back as one edit, which Ctrl+Z takes back. Alt+F5 and Shift+Alt+F5 step to the next and the previous change.

The strip down the right edge of the minimap marks the whole file at once. The changes are in one lane, and the matches of find and the cursors in the other. A click on it goes there.

![A changed line open under its gutter mark: the line the last commit had, the line there now, and Revert](https://github.com/dstroy0/orior/raw/main/ui/docs/img/change.png)

The Timeline pane lists the commits that touched the open file. Open shows the file as a commit left it, read only, in a tab of its own.

Local History, under Commit on the tool strip, lists the open file as each save left it, newest first. It also holds the text of the file before the first of them. The app keeps the newest hundred of each file in its own folder, apart from git. A press on one shows it beside the file as it is. Restore Contents in its menu puts it back as one edit, which Ctrl+Z takes back.

TODO, in the … menu of the Explorer, lists each TODO, FIXME, XXX and HACK in the tree as a whole word, by file. Each line is a press from its place.

## Settings and themes

File, Preferences (Ctrl+,) holds the zoom and each setting that the menus turn on and off. It also holds Trim Trailing Whitespace and Insert Final Newline on save, the fonts and the colors. Ctrl+=, Ctrl+- and Ctrl+0 zoom in, out and back. View switches between light and dark. View, Auto Detect Color Scheme takes the scheme from the system, and changes when the system does.

To make a theme of your own, choose Light or Dark under Color Theme and press New. You can then change each color of the palette, from the editor and the menu bar to the eye, the fuse and the lattice. Search narrows the list, and ↺ puts one color back. Export copies the theme to the clipboard, and Import reads one from it. The app keeps themes between runs, and the chosen one shows from the first frame.

![Preferences: the settings, the color theme and its palette](https://github.com/dstroy0/orior/raw/main/ui/docs/img/preferences.png)

File, User Stylesheet, Export writes the window colors of the theme that shows to `user.css` in orior's own folder, and opens it. Each color is a CSS variable with the name that Preferences lists, and `-` for each `.`: `--fuse-fire: #ff7a1a;` is the flame of the fuse. Import reads the file into a new theme and shows it. The file has no colors of a language.

orior's own folder is `%APPDATA%\orior` on Windows and `~/.config/orior` elsewhere, or the folder `ORIOR_HOME` names.

## Languages and plugins

Each language that the editor colors is a plugin. orior comes with plugins for MATLAB, Octave, R, Python, C, C++ and CUDA, Rust and JavaScript. Others cover Lean, VHDL, SHARC assembly, LTspice, ngspice, TeX, Markdown, HTML and XML, CSS, JSON, TOML, YAML, the shells and plain text.

A plugin is a folder with a `plugin.json`. It names the extensions that the plugin opens, its comments, brackets and quotes, a grammar, and the words and snippets that it completes. File, Plugins lists each plugin with what it opens, turns each on or off, and shows the fault of one that does not read. Your own plugins go in `plugins` in orior's own folder. Open Plugins Folder opens it, and Reload reads them again. One of yours with the id of a plugin of orior takes its place.

Where two plugins name one extension, as MATLAB and Octave both name `.m`, yours comes first, then the first by id. The list strikes out an extension that another plugin opens, and with that plugin off, the extension passes on.

![File, Plugins: each plugin with its extensions, Octave's .m struck out where MATLAB opens it](https://github.com/dstroy0/orior/raw/main/ui/docs/img/plugins.png)

File, New Language Plugin asks for a name, the extensions, the comments, the keywords, the types, the constants and the quotes. It can also start from a plugin already there. A sample on the right shows how the plugin colors code as you type, over the `plugin.json` it will write. Create writes it to your plugins folder, with a sample file beside it, and the editor opens those extensions in it at once.

A plugin whose `type` is `tool` adds a check to languages it names, in place of a language of its own. The Lean checker above is one. Its `plugin.json` lists each limit with the words of the Lean stop, the option that raises it, its default and its ceiling. Then come the words to flag and the axioms to trust. File, Plugins shows such a plugin with the languages it checks.

## Toolchains

orior installs no compiler or language of its own. File, Toolchains lists each one that the tree and the app use, with its purpose, where orior found it, and its version. The list runs from Git, Bash and Python through CUDA, MSVC, GCC, LLVM, Rust, Node.js, Ruby and R. It goes on through MATLAB, Octave, Lean, TeX, ngspice, LTspice, GHDL and CrossCore Embedded Studio, to the formatters Black, clang-format and Prettier.

![File, Toolchains: Git, Bash, Python, PowerShell and the GitHub CLI, then the C, C++ and CUDA compilers. Each was on PATH, with its version and its folder.](https://github.com/dstroy0/orior/raw/main/ui/docs/img/toolchains.png)

| displayed | means | what you can do |
| --- | --- | --- |
| on PATH | found on your PATH | Choose Folder to use another copy |
| installed, not on PATH | found where it usually installs | Add to PATH, or Use This Folder |
| not found | not on your PATH or in its usual folders | Install Page opens its makers' download page; Choose Folder takes its `bin` folder. For Lean, Install runs elan's installer in the terminal. |
| from your folder | orior runs it from the folder you gave | Forget Folder |

Every job needs Git, Bash and Python. As a tree opens, the status bar names any of them orior cannot find, and a press on it opens File, Toolchains.

The list takes toolchains and groups of your own. Add Toolchain asks for its name, and its group, one already there or a new one. It asks for its purpose, its programs, the words that make it say its version, and its install page. The app then finds it and offers it as it does its own. Add Group adds a group that is empty until a toolchain goes in it. Remove on a toolchain that you added, and Remove Group on an empty group, take them out again; orior's own stay.

orior keeps them in `user_toolchains.json` in its own folder, each in the form of its own `toolchains.json`. By hand you can add a field there that the sheet does not ask for, such as how a file runs or its language server. `orior file toolchains add <name> --group <group> --program <name,...>`, `add-group`, `remove` and `remove-group` do the same from a terminal.

Above the list, Add orior to PATH puts orior's own folder on your PATH, and `orior` then works in any terminal. On Windows a folder goes on your own Path in the registry, and its `%VARIABLES%` stay as written. Elsewhere it is a line at the end of `~/.profile`. The runs of orior and its terminal read the PATH again each time, and put your folders first. A change shows there at once, and a terminal opened before it does not have it. orior keeps your folders in `toolchains.json` in its own folder.

## The terminal

Ctrl+` opens and closes the terminal, and Ctrl+Shift+` starts a new shell. Closing the panel leaves the shell running. Ctrl+C copies where a selection exists and interrupts where none does; Ctrl+Shift+C copies and Ctrl+Shift+V pastes. Its top edge drags to set its height. Open in Integrated Terminal, on a folder of the tree, starts a shell there.

## Keyboard shortcuts

| keys | does |
| --- | --- |
| Ctrl+Shift+P | Command Palette |
| Ctrl+P | Go to File |
| Ctrl+Shift+F | Find in Files |
| Ctrl+Shift+E, Ctrl+Shift+D | the Edit view, the Run view |
| F5, Shift+F5 | start the job, stop it |
| Ctrl+F5 | run the file |
| Ctrl+Alt+F5 | check a Lean proof |
| Ctrl+S | save |
| Shift+Alt+F | format the file |
| F12 | go to the definition |
| F8, Shift+F8 | the next error or warning, the one before |
| Ctrl+B | show or collapse the side pane |
| Ctrl+` | the terminal |
| Alt+Left, Alt+Right | back, forward |
| Ctrl+D | add the next occurrence |
| Alt+F5 | the next change since the last commit |
| Ctrl+, | Preferences |

Help, Keyboard Shortcuts lists every one, and `orior help keys` prints them.

## The command line

Given no words, `orior` opens the window. Given words, it runs them in the terminal: a menu's title and one of its commands. `orior help` lists every one, and a command marked `*` there acts in the window, and opens the window if it is not open.

```
orior run list [word]                   the jobs, or those whose id, title or about holds the word
orior run show <job>                    a job's file, values and the commands it runs
orior run <job> [key=value] [-- words]  run a job; a key given twice gives two values
orior run run-without-debugging <file>  run a file with its language's toolchain
orior run validate [--json] <file>...   check Lean proofs, lifting the limits Lean stops at
orior build [job]                       the build jobs, or one of them; each type of job is a word
orior edit search [--case] [--word] [--regex] <text>
orior edit format [--check] <file>...   format files in place; --check names those that would change
orior go bridge [key]                   the keys of Lstar.klq, or one key's pairs, maps and rulesets
orior view scheme dark                  any window command, here switching to the dark scheme
orior file plugins                      every plugin, where it comes from and what it opens
orior file new-plugin <name> --ext <e>  write a language plugin; orior help names its other words
orior file user-css-export              the window colors written to user.css
orior file user-css-import              a theme made from the window colors in user.css
orior file clone [url] [folder]         clone a repository, orior's where none is named, into a folder
orior file toolchains                   each toolchain, where it was found and its version
orior file toolchains install <tool>    run its installer where orior has one, else open its install page
orior file toolchains add-path <tool>   put its folder on your PATH; add-path orior adds orior
orior file toolchains use <tool> <dir>  run a toolchain from a folder; forget <tool> drops it
orior file toolchains where <tool> [p]  the path of its program, or of program p beside it, for a script
orior file tessera <job>                tessera's service: install, start, stop, reinstall or clean
orior <file>[:line[:column]]            open a file of the tree in the window
orior --completions <shell>             completions for bash, zsh, fish or powershell
```

`list`, `show` and `bridge` work alone as well. You name a job by its id, by the end of its id after a slash, or by its title, where that names only one: `orior run sim/noise_floor`, `orior run show noise_floor`. A run's output streams as it comes, and `orior` exits with the code of its last step.

`orior file tessera <job>` runs a job of tessera's service, the one daemon of the system, which gates the host's processors and each GPU. A job runs only when you name it. `install` and `reinstall` build the daemon in the tree first, with your own rights. The system then prompts you for its rights, and the job runs with them.

A stop is graceful: the daemon admits no new job, and the stop waits until the jobs that it holds end. `install`, `reinstall` and `clean` stop the service first. `clean` removes the service, the daemon, its user and its folder. The daemon's [README](https://github.com/dstroy0/orior/blob/main/includes/compute/tessera/README.md) says what each system holds.

To complete words as you type, load the script for your shell: `eval "$(orior --completions bash)"` in bash, `orior --completions fish | source` in fish, and `orior --completions powershell | Out-String | Invoke-Expression` in PowerShell.

| setting | names |
| --- | --- |
| `--root <folder>` | the tree to work on, ahead of `ORIOR_ROOT` |
| `ORIOR_ROOT` | the tree, ahead of the one the working folder or the program is in |
| `ORIOR_BASH`, `ORIOR_PYTHON` | the bash and the Python the jobs run with, where the ones on the path are not the ones to use |
| `ORIOR_NO_REPORTS` | no error reports for this run |
| `ORIOR_HOME` | orior's own folder, for the settings, the plugins and `user.css` |

## When something goes wrong

The app files the errors it meets as issues on dstroy0/orior, and asks once whether to. Help, Automatic Error Reports turns that on or off, and the status bar shows where each report went. Help, Report Issue opens a form for a report of your own, and `orior help report` does the same from the command line.

**Author:** dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
