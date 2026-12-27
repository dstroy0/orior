# orior 1.10.0

## Programs

- The command line is `imp` and the window is `tab`.
- The installer puts `imp` and `tab` on the PATH and installs the bundle.
- The programs use no C library on Windows or Linux. The platform layer supplies the entry and the system calls.
- The programs use no lock. Threads share data through rings and passes of the memory pool.
- The window uses no timer while it is idle. It uses no processor time until an input or a job arrives.
- Preferences takes memory for its window's size only, and gives it back to the system when it closes.
- The messages of the programs are in catalogs, one for each locale, in includes/text/messages/catalogs and ui/cli/messages. Preferences > Language selects the locale, and the locale of the system is the default. A message that a catalog does not translate shows in English.
- A file `<tag>.json` in a folder `messages` beside `imp` and `tab` adds a locale, or changes the texts of a locale that comes with the programs.
- Each error is one message in the catalog, with its values in named places. A translation can put the values in the order that its language uses.

## Editor

- Column Selection Mode changes a selection across lines into a block. The text that you type, Backspace, Delete, Copy and Cut operate on each line.
- Mark File keeps a list of files in sequence. Ctrl+1 to Ctrl+9 open them, and Marked Files shows them in a menu.
- Copy, Cut and Paste use the clipboard of the system on Windows, X11 and macOS.
- View > Formatter's Line Width shows a line at the width that the formatter of the file uses.
- Format on Save formats the file when you save it. The settings also remove the spaces at the end of lines and add a last line end.
- A quote that you type in a string or a comment does not add a closing quote.
- The menu key and Shift+F10 open the editor menu at the caret.
- Macros > Retain Last Macro keeps the recorded macro with a name. Play Back Last Macro plays it by name.
- Macros > Keys sets a key combination that plays a retained macro.
- View > Cursor Past Line Ends lets the cursor go past the end of a line. Text that you type there comes after spaces that fill the cells to it.
- View > Split Right and Split Down show a second file beside the editor. A press on the second half, or Move to Next Split, gives it the keys. Unsplit closes it.
- Open in Next Split opens a file in the other half. Split Right and Split Down on a tab put the file of that tab beside the editor.
- View > Bracket Pair Colorization shows each bracket of a pair in a color of its depth.

## Navigation

- Go to File, the Command Palette, Go to Symbol, Go to Line and Search Everywhere open one quick search box.
- Go > Fuzzy Matching changes how Go to File finds a file.
- Go to Definition, Find Usages and Rename Symbol use the index of the project.
- Go > Peek Callers shows the callers of the function at the cursor.
- Edit > Search Structurally finds code that agrees with a code pattern.

## Explorer

- Cut, Copy and Paste move or copy files and folders.
- Select for Compare and Compare with Selected show two files side by side.
- Open in terminal starts a shell in the folder of the row.
- The explorer shows new and removed files when they occur.

## Git

- Git > Line History shows the author and the date of the last commit of each line.
- A row in the Changes pane shows the changes of the file since the last commit.
- A file row in the Git pane compares the file in a commit with the file on the disk.
- Undo History shows the saves of a file. You can compare with a save or revert to it.
- File > Open > Repository clones a repository into the repositories folder of orior. Then it opens the clone in a new window.

## Run, Debug and Test

- A row in the Run pane starts, stops or edits its job, or copies its path. A line row copies the line or the full output.
- Select all on a line row selects each line of the run. Copy then copies all of them.
- Toggle Breakpoint puts a dot on a line. The project keeps its breakpoints between runs.
- Debug File starts a debug session that stops at the breakpoints.
- Record and Debug File records a Python run. Step Back and Run Backward then go back through it, and Values Through
  the Run lists each value of a variable.
- Debug File with Its C debugs a Python file and attaches to its native code.
- Attach to Process lists the processes of the machine and attaches to the one you choose. A test's Debug debugs that
  test.
- Stop on an Exception and Stepping set where the debugger stops and which code a step goes into.
- Show Memory and Stop When Memory Changes act on an address. Show Bytecode or Instructions shows the code of a frame,
  or of the line of a Python file.
- On a variable, Retain Value, Compare with Retained, Stop When It Changes and Show Memory act on its value.
- Profile File runs the Python file in the editor under the profiler, on this machine or on another one. The Profile
  pane lists its functions, the most time first, with the own time and the memory of each. Stop Profiling stops it.
- On a function in the Profile pane, Open goes to its line, and Zoom to shows the functions below it. Zoom Out and Show
  the Whole Run widen the table again.
- Run Failed Tests runs the tests that failed again. Stop Tests stops the test run.
- Run Tests in Parallel turns on or off the parallel run of tests.
- Update Snapshots fetches the newest build of each snapshot dependency of a Maven or Gradle build. A notice tells how
  it ended.

## Databases

- The Database pane shows the connection, the tools, the schema and the connection form.
- The result of a statement opens in a grid over the editor. The grid reads rows when you scroll to them.

## Print

- File > Print opens a form. It prints the file to a PDF file or to an IPP printer.
- Print Here prints with the settings of the form.

## Remote work

- File > Open > Folder on Another Machine opens a project on a different computer as `user@host:folder`, in a running
  container as `docker:container:folder`, or in WSL as `wsl:distribution:folder`.
- The far computer keeps the files. Each edit and save goes to the far `imp`.
- Hover, completion, signatures and the diagnostics of the language servers come from the far computer.
- One window can hold many sessions over ssh. The far `imp` of a session runs its commands.
- A session can send the project over git to the far computer.
- A session on this machine, `local:folder`, runs its commands inside the window and starts no process.
- The far `imp` holds the sessions in its own process and starts no other. It ends 11 minutes after its last session
  ends.
- View > Containers lists the Docker containers of the machine, or the pods of the cluster that kubectl reaches. Each
  row shows the image or the containers, and the status.
- On a container or a pod, Logs and Open a Terminal open a terminal tab. On a container, Run a Command runs a command
  in it, and Open a Folder in a Window opens its folder. Start, Stop and Restart act on it, and the list then reads
  again.

## Plugins

- Each plugin and each language server runs in a kernel box. The box holds only the folders of its toolchain.
- A script plugin runs in a Node host with limits. The overseer stops a process that goes past its limits.
- A dot on the foot panel shows the state of each language server and remote session.
- A script plugin can keep secrets in the keychain of the system.
- A script plugin can start and stop its own language server.
- Stop Servers No Open Tab Needs stops each language server that no open tab uses.

## Commands

- A command that needs words opens a box. The box shows a label and an example of the words.
- A command of the command line runs from a menu inside the window. Its output and its end show in a terminal tab of
  its own.
- A command that serves another process on its standard streams does not run from a menu, and a notice tells why.
- Settings on Every Machine > File or folder keeps the file or folder for settings export and import. Export and import use it when you give no path.
- Maven Settings opens the Maven settings file. It makes the file if it does not exist.
- Help > What's New shows these notes.

## Window

- The pointer is a glass shape in the colors of the theme.
- A middle press on the editor starts a glide in eight directions. A compass shows the direction.
- The window can hold eight pointers. Each pointer has a name, and the `pointer --as` command moves it.
- The window reads raw mouse input and can lock the pointer.
- The tabs are clear glass with a purple tint on the tab that shows.
- On X11, the window has round corners and a focus border.
- The window draws only the parts that change.
- Themes stay in the store of orior and show their icons in the explorer.
- View > Move Window to Next Display moves the window to the next monitor. The window keeps its size and its place on the monitor.
- View > Flick Scrolling continues a fast turn of the wheel or the touchpad, and the scroll slows to a stop.
- View > Focus Follows the Pointer gives the keys to the editor, a pane or a terminal when the pointer moves onto it.
