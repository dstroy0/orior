# The orior app: completed roadmap

What the window does that [the roadmap](ROADMAP.md) asked of it, by area. Each time given comes from real keys on a file of 2,677 lines. It runs from the key's press to the screen's answer.

## Set up for work

1. **One compiler for the build, the code help and the debugger.** A tree that holds its own compilation database keeps it. Otherwise orior writes build/orior/compile_commands.json from the builds that it configured:
   - the targets of each CMake project, from CMake's file API, for each generator, Visual Studio's among them;
   - each Meson build's own database.

   The clangd server reads it, and asks each compiler but MSVC's cl for its own headers and target. It runs in Visual Studio's environment where the compiler is cl. It starts again when a build gets a new configuration.

   Debug on a C or C++ file of a CMake or Meson program builds its target with the build itself. It uses a configuration with debug information where one exists. It debugs the program that the build makes: under gdb where GCC built it, and lldb-dap where Clang or MSVC did.

   Take a file in a program of two files, which needs its build's include folder and define. The clangd server reads it with no error. Debug stops at its breakpoint, with the value that both give. That holds with MSVC through Visual Studio's generator on Windows, and with GCC through Makefiles and through Meson on Linux. Before, clangd read two errors in it, and Debug did not find its header. The clangd default reads a file that no build holds, and the debugger's own compiler builds it for Debug.

## At the start

1. **Nothing in the way at the start.** The window opens on the tree and the tabs that were open. It shows no page of welcome, release notes, walkthroughs or plugins to try. No plugin updates as it opens. Help, What's New shows what each release changed, from CHANGES.md, for the reader who asks.

   Silence, beside a notice on the status bar, puts that type of notice away for good. A number in it reads as any number. The bell still keeps it. Preferences, Notices, brings a type back.

2. **A tree put back as it was, and only that tree.** The tabs, panes and window of the tree come back, on a screen that exists. The app keeps each tree's state with that tree. It leaves out a file gone since, with no error. The window's place stays for each tree as it closes. It comes back on a monitor that exists, at a size that fits it. The tabs opened again as the tree starts leave the keys in the field where the reader types.

3. **At work at once, with the read behind.** Each key works from the first frame. The read of the tree comes in behind, and nothing waits on it. The app reads the tree's files, and what they declare, behind the window from the tree's start.

   Until that read ends, Go to File answers from the files opened lately. The tree's symbols answer from the read so far. Each says that more may come, and asks again until the read ends. The status bar says what part of the tree the app has not read yet.

4. **Trust asked once, and kept.** A tree's own code runs only once the reader says so. The answer holds for the tree and each tree under it. The app asks only when a tree holds code that its tools run as they read it:
   - a build script or a procedural macro that rust-analyzer builds;
   - a Prettier or ESLint configuration in JavaScript;
   - an fsmonitor hook in the tree's git configuration.

   The answer, Trust It, Trust Every Tree in the folder above, or Hold It Back, stays in trust.json in orior's home. Until the reader trusts the tree:
   - rust-analyzer starts with its build scripts, procedural macros and checks off;
   - the checkers do not run, and Prettier does not run the tree's configuration;
   - git runs no fsmonitor hook.

   The status bar says that the code is on hold. A press there, or File, Trust This Tree, asks again.

5. **Nothing sent before the app asks the reader.** The app makes no request of the network as it opens, on the first launch or any other. Each address that it reaches goes through one gate, and network.jsonl keeps it. The window reaches none as it opens. An error report files on its own only once the reader says that it may. Nothing files before they answer. The app has no update check.

## Responsiveness

1. **Go to File puts the exact name first.** A file whose name matches the typed text comes above a longer name that holds it. A name that starts with it comes next.
2. **No browser autofill.** Every field of the window refuses the web view's list of words typed before, and a search's results are clear.
3. **Completion as you type.** The list opens on its own at the start of a name, and also on Ctrl+Space. One question to the language server answers each character typed while it is out. The list comes about 0.85 s after the first character.
4. **The minimap moves with the text.** A scroll or a jump redraws the minimap in the same frame as the code. A page down settles in about 110 ms, minimap and all.
5. **A language server ready before the ask.** The server for each tab that a tree opens again starts as the tree opens. The server reads a file passed to it through at once. A language with no open tab starts no server. A tree opened in place of another stops the servers that the first started. Go to Definition three seconds after a file opens answers in about 135 ms, as quickly as the next one.
6. **A tab back at its saved text shows no change.** Type a character and take it out again, and the tab stays marked as saved.
7. **A large file as quick as a small one.** Take a file of 50 MB and 870,025 lines:
   - it opens in about 120 ms, and goes to its end in about 170 ms;
   - it takes a character there in about 60 ms, and pages in about 120 ms.

   Each is the time that the file of 2,677 lines takes, and each settles as soon. The app reads the rest of the file behind the view. By the page's clock, that takes 2.6 s from its top, or 5.3 s from its end. A row far down draws as sharply as the first.
8. **Smooth motion counted.** The count is frame by frame, on a display that draws 120 frames a second. The lattice draws at about 114 a second, and misses none of 60. A fuse that burns holds all 120. A fast scroll through a file of 2,677 lines or of 870,025 holds 60 a second, and misses at most 4 frames in 4 s. It reaches 77 to 88 of the display's 120.
9. **Start measured.** Launched cold from the release build, the window draws in about 0.96 s, and binds its keys in about 1.04 s. That is the middle of five launches. Each reads the page's own clock against the moment of the launch. The page itself starts about 0.65 s in.
10. **Go to File matched in Rust.** Go to File sends the typed text to files.rs. That holds the tree's files, with their names in lower case. It reads them again behind the search once they are four seconds old. It gives back the best 200, with the characters that matched, scored as the palette scores them.

   No list of the tree's files crosses to the page. There, a read of one took 119 ms on the window's own thread, and ran again each 20 seconds. In the release build, a keystroke's answer comes back in 1.9 to 3.6 ms over the 2,836 files of this repository. A match in the page took 0.7 to 4.8 ms. The work now grows with the tree in Rust, and not in the page.
11. **Start under a second.** Launched cold from the release build, the window draws its page in about 0.76 s. It binds its keys in about 0.79 s. That is the middle of five launches, and the slowest is 0.85 s. Each reads the page's own clock against the moment of the launch. The lattices start once the keys bind. Their first draw sets up WebGL. The menu bar's commands, read before the keys bind, no longer wait behind it.
12. **The highlighter in Rust.** The colors of the editor's lines come from orior's own Rust. Each grammar goes to it once, and it keeps it. A regular-expression engine of orior's own reads the syntax that the grammars write.

   As the reader edits, the editor asks for the lines that the edit reaches, a screen's worth below it. Where it can, the answer comes before the frame that draws it. Until it comes, a line keeps its old tokens, which move with it. A jump into a large file colors there, off the page's thread.

   Fifty thousand lines take about 0.12 s, against 0.19 s in the page. Each bundled grammar colors as the page did, line for line. The check covers 23,620 lines of the tree, and lines made from each grammar's words. A grammar with what the engine does not read, lookbehind or a named group, colors in the page as before. So does the token at a place where an edit asks for it at once.
13. **Memory kept down.** The memory reading counts each process with the one that the app started it from.
   - It names a language server by its program, and the web view as the web view.
   - Beside the total on the bar, it shows the name of what holds the most.

   View, Memory Budget sets the megabytes that the app keeps to, 2048 by default, kept with the settings. A press on the reading lists each part and sets the budget. It also stops the servers that no open tab needs.

   While the reading is over the budget, it carries a mark. The app stops the servers that no open tab needs. Then it stops the one that holds the most and does not serve the tab on screen. The tabs of each stopped server lose their diagnostics. Each goes to a server again as it shows, and the bar says what stopped. The orior-engine tree, open with its Python server, holds about 300 MB in RAM.
14. **Smooth scrolls that glide.** A wheel's step over the text or the gutter glides on a critically damped spring. So do Page Up and Page Down.
   - The spring covers all but a twentieth of its way in about 190 ms.
   - A step during a glide moves where the glide heads.
   - A cursor kept in sight during a glide moves the glide's end, and not the view.

   A touchpad's movement follows the fingers. They lift, and for 50 ms no event comes, and the system gives no run of its own. The view then runs on from its last speed, and slows to rest. Any wheel stops it.

   View, Smooth Scrolling and View, Flick Scrolling set each on or off, kept with the settings. Both are on by default. Smooth Scrolling is off where the system asks for reduced motion.
15. **A restart that loses nothing.** After a restart, the app opens each tree with:
   - each tab that it had, and each change not yet saved in its text;
   - each tab's cursor;
   - the split, with its file and its way, which the tree's session now keeps as it changes.

   The terminal keeps its place:
   - whether its panel is open;
   - the folder of its shell, which Git's bash says before each prompt as OSC 7, as any shell that says it does;
   - its last 300 lines, kept a moment after the shell writes, and as the window closes.

   After a restart, the panel shows those lines and opens as it was, with its shell in that folder.
16. **Scrolls at the display's rate.** A fast scroll through a long file holds the display's own rate. Each row keeps its one form, and its keywords stay colored the whole way.

   The window keeps direct composition, and the GPU draws its page. With the processor as the drawer, a frame of 2560 by 1440 takes 15 to 17 ms in `SoftwareRenderer::DoDrawQuad`, and holds the scroll to 48. A wheel's step glides on a critically damped spring, and a new step moves where it heads. Each frame moves the text by the time since the one before.

   The rows in sight draw at once. The rest draw out from them a slice at a time, in the idle moments when no press comes. They go below and above in turn, and the way that the view heads while it scrolls, as the app reads a large file. A scroll finds the rows that it comes to already drawn. The text and the gutter's numbers each move on a layer of their own.

   A row draws across as far as the view reaches, and a step past it. The rows are in blocks of four, and the Outline holds only the rows in its sight. A frame reads no size from the page after it writes the rows.
   - A scroll that stutters while a language server answers, a check runs or a file saves. A test holds a fast scroll to the display's rate while files of 60 KB save beside it each half second. No wait between two frames passes 100 ms.
   - An editor that draws 60 frames a second on a display of 120 or 144. The test reads the display's rate from the page's own frames at rest, and holds the scroll to it, whatever that rate is.
   - A scroll that judders. A test holds a steady wheel to at most 3% of frames missed past those missed at rest. It allows at most two frames where the text does not move, and steps within 0.3 of each other.
   - The files that people report other editors slow to scroll: checker.ts, sqlite3.c and large-file.json, and orior's own query runs. A test scrolls each the whole way under a fast wheel, with the window's trace and the browser's in a query run.
     - It holds it to at most 3% of frames late past those late at rest.
     - Each line on screen has the colors that it has at rest.
     - The text comes to rest within 400 ms of the last wheel step, with no row written again.
   - Smooth scrolling starts off where the system asks for reduced motion, and the reader's own choice wins either way.
17. **A key on the screen in the next frame.** A typed character draws in its own event. The page writes its row before the next frame begins.
   - In the middle of a file of 250,000 lines, the page's own work for a key is 2.3 ms in the middle and 3.4 ms at most.
   - Inside a line of 20,000 characters, it is 1.8 and 2.6.
   - The frame after each key comes on time, 30 keys of 30 in each.

   From the key's event to the display, as Chrome's own EventLatency reads it, a key takes 10 to 11 ms at 144 frames a second. That is the wait for the next frame, and that frame's own way to the display. With the GPU as the drawer, the frame's commit takes about 2 ms.
   - Keys that lag while a language server, a linter or a plugin works. The parts that hear of each edit, the preview and the plugins among them, hear of it once the key draws it. A test finds the character in its row as the first of them hears of the edit.
   - Lag that grows with the length of the file or of a line. A test types in the middle of 250,000 lines, and inside a line of 20,000 characters. It holds each character to the frame after its key. It holds the page's own work for it to 5 ms in the middle, and 12 at most.
18. **The page's slow modules in Rust, vectorized.** The Rust side keeps a text of 10,000 lines or more as the page holds it.
   - It reads it from its file, or the page gives it in parts of 90,000 characters.
   - Each change that the page's document writes goes after it.
   - It lets the text go as its tab closes.

   A trace of the tests' long file of 250,000 lines finds what costs the page a frame. That work runs on the Rust side, and passes back only its answer:
   - the gutter's marks against the last commit: 195 ms on the page, and 25 ms there;
   - find in a text of 100,000 lines or more: 12 ms on the page, and 2 to 3 ms there once its lines join.

   The longest wait between two frames meanwhile is 8 to 9 ms.

   Their inner loops are in `vector.rs`, in the processor's vector instructions through `std::arch`. The loops find a unit, find a run of units with case and without, and compare two runs. They also find how far two runs of line hashes agree. Each runs on SSE2, on AVX2 where the machine has it, on NEON, and on a plain loop. The app chooses the widest that the machine runs, once. Through 8.9 million units, a run search takes 0.7 ms on AVX2, 0.8 on SSE2, and 18 on the plain loop.

   Work that the trace finds cheaper than a frame, or that already runs there, stays as it is:
   - a pattern, which the page's engine matches in 19 ms where this side takes 159;
   - the whole minimap draw, 3.9 ms;
   - the fuzzy match, whose long lists Go to File reads on the Rust side;
   - the tokens, which the Rust side works out in 6.4 ms for 2,000 lines, where the page takes 24.
   - Tokens, diffs and searches that hold the page's one thread on a large file.
     - A test holds a text of 20,000 lines on the Rust side. It finds it there line for line and unit for unit after typed characters, a line taken out, and a line put in.
     - It finds that the gutter's marks from there equal the page's own, with the lines of each change as the commit holds them.
     - Another test finds there the page's own matches for words with case and without, whole words, folded `ſ` and Kelvin sign, and text past the basic plane.
     - It leaves a pattern, and text outside ASCII with no case, to the page.
   - A speedup on one machine that is a slowdown or a wrong answer on another. A test runs each vector path beside the plain loop on the same inputs, on x86-64 here and on aarch64 in Docker. Each gives the same answer.

19. **Completion that keeps up with fast keys.** The list comes at the start of a name, on the language's own words and the file's. A language server's answer joins them as it comes. Each character typed meanwhile filters the list.

   The list does its work once the frame that draws the character is complete. A key that acts on the list first brings it up to the typed word. No fast key drops out or comes out of order. The tab's server hears of a change as soon as its frame draws, with no wait of the window's own. Its marks show as soon as the server gives them.

20. **A large file kept in little memory.** The app stores a file of 64 MB or more as pages.
   - The Rust side holds the file, the lines written over it, and an index of its lines read behind the window.
   - The page holds a window of at most 120,000 lines about the view.
   - That window moves as the view scrolls, and goes at once to a line far down the file.

   An edit goes to the Rust side at once. A save writes the file through a file beside it. A file of 300 MB opens in sight in under a second and a half. The page takes less than 64 MB more for it.

   The app works out its colors and outline in the window about the view. A plugin reads a part of it through orior.editor.lines, and the app refuses it the whole text. A file dropped on the window from outside copies behind it, with a bar on the status bar, and does not open. The status bar shows the window's memory. The Rust side lets go of a closed tab's text.

21. **A start that no plugin can slow.** The window waits on no plugin or shell profile before it takes keys. Script plugins start once the current frame is complete, each on its own. None waits for the read of another's code. On Linux and macOS, a thread of its own reads the login shell's PATH, with ten seconds to do it. Its folders join the toolchains' once the read ends.

22. **The minimap goes to the press.** A press on the minimap brings that line to the middle of the view. A press on its strip goes to that part of the file. The wheel over the map scrolls the text as it does over the text.

23. **A trackpad kept as smooth as a wheel.** Fingers on a trackpad move the text at the display's own rate, wrapped or not. It moves as far as the fingers go.

   View, Word Wrap, Alt+Z, wraps each line longer than the view after the last space that fits.
   - Up and Down move through its rows, and a press or a selection acts on rows.
   - The line's number shows on its first row alone.
   - The app keeps the choice.

24. **Go to File as the reader means it.** A file named as typed, with or without its extension, comes first. It comes above each looser match, and above the files opened lately. One whose name starts with it comes next. With Go, Fuzzy Matching off, a file answers only where its path holds the typed text. The part in its name comes first. The app keeps the choice.

25. **Saved means saved, however one gets back.** A tab carries the changed mark while its text differs from the saved text. The app compares its lines against the saved lines, and not by the history that led there.
   - A key taken back leaves the tab back at its saved text, with no mark.
   - So does an input method's character, composed and taken back.
   - So does Vim's undo.
   - A composition left with nothing writes nothing.

26. **No window's changes lost.** Each window keeps its unsaved changes a moment after the keys rest. It keeps them at once as it closes, hides or loses the keys, whichever window closes first. A file opened again in any window comes back with its changes, and the tab shows the changed mark. A tab back at its saved text keeps nothing.

## The backend

1. **One container, each process under it.** The app's window and its command line each put themselves at the head of a container as they start. Each process that either starts goes under it, and each process that those start. That covers the language servers, kernels, debuggers, shells, database links and runs.
   - On Windows the container is a job object. It lists its processes, and ends each of them with orior, however orior ends.
   - On Linux and macOS, the container reads its descendants from the system's list, and ends them as it ends.
   - What orior opens for the reader to keep starts outside it, and stays. That is a page in the browser, a folder in the file manager, or another window of orior's.
   - The memory on the status bar is the container's whole, as the system counts it:
     - on Windows, each process of the job, one whose parent ended among them;
     - on Linux, each process's private pages;
     - on macOS, each process's physical footprint.
   - A language server that ends starts again the next time something needs it. It gets back each file that it kept. One that ends a fourth time within a minute stays stopped, with the last line that it wrote to its errors.
2. **One comms layer: keys and channels.** Each part of orior's container speaks and listens through it, with each message on a named channel. One example is the server that tells the window of its events. Another is each terminal's shell, with each program run in it.

   A part registers and gets a key, drawn from the system's own source of secrets. The key names the channels that the part may listen and speak on. A part grants the parts that it starts only channels of its own. The layer refuses and counts a message on a channel that its key does not name.

   A process joins at the interface. On Windows that is a named pipe that takes no one from another machine. Elsewhere it is a socket in a folder that only the reader can open. The interface takes a key only from the process that got it, or a process under it. It asks the system who is at the other end. The key of a part of orior's own process opens nothing there.
   - A run that `orior run start` or `orior run run-file` starts in a terminal of the window's tells the window as it goes. It uses a channel of its own under runs. It says that it started, each line where orior reads them, and how it ended.
   - The Comms window, from the tool strip or View, Comms, lists each part and each channel.
     - For a part, it shows its process, its grants, what it said, and what the layer refused it.
     - For a channel, it shows its messages, bytes, refusals and listeners.
     - A press on a channel shows its last 20 messages.
3. **One transfer layer.** A body longer than 64 KiB goes between orior and a process of its container through shared memory. The message carries only its length and the means to reach it. A region has no name that another process could find.
   - On Windows it is a section of the paging file. The app makes its handle in the other process itself, as Chromium's broker does. The handle reads the region, and cannot write it.
   - On Linux it is a memory file, sealed against each change once written.
   - On macOS it is a file in the reader's own temporary folder, unlinked as the app makes it.
   - Either goes over the interface's socket with the frame that names it.
   - The app reads a region from another process only once its seals hold, or on macOS reads it out whole.
   - A big answer that stalls each channel behind it. A body of any size up to a gigabyte crosses as a region, and the frame that names it is a few bytes. The Comms window counts each channel's bytes that went through the transfer layer.

4. **No process left behind.** Each server, analyzer, kernel, debugger, shell and run that orior starts is in its container. Each ends when orior does.
   - On Windows, a job ends them however orior ends.
   - On Linux and macOS, orior ends them as it closes.
   - The command orior serve is the window's server on a machine that it reached. It ends each process that it started as soon as the window's link ends.

5. **Large files over a link with no stalls.** A file on another machine costs nothing until the reader opens it. The tree's side there reads the tree's symbols, tests and inspections only from files under their bounds. The app reads a large file a window at a time, or stores it as pages.

   Files dropped on a window whose tree is on another machine move a part of a megabyte at a time, behind the window. The app reads them here and writes them there, each with its bar on the status bar. Each goes into a file beside its target, and moves over it once whole.

## Perception

1. **The lattice drawn at the rate of sight.** A lattice draws a frame only where some point moved a whole pixel of the page since the last frame.
   - It draws no faster than one each 33 ms, and only in a frame that nothing else wants.
   - It draws again at once in a new scheme or theme.
   - Over its loop it draws about one frame in three of those offered, and none while it rests.

   No one follows its points one by one. A frame that moves none of them by a pixel shows nothing that a reader could see.
2. **No animation below the visible.** As a transition starts, the app measures its whole change in the display's own units. Those are device pixels for a move or a size, and levels of 255 for an opacity or a color.
   - One that changes nothing by a whole unit, or would end within two frames, gets no animation. Its end draws at once.
   - One that changes less than a unit in each of its frames draws in whole units. Each frame that it shows moves something by a pixel or a level. The frames between show nothing new.
   - Motion that the eye cannot pursue, small and unpredictable, needs fewer frames than motion that it can pursue. It gets fewer. A twisty's quarter turn of a few pixels draws in as many frames as it has pixels to move.
3. **What is in view, and what the motion heads into, in the editor and the grid of rows.** The grid of rows reads the rows in view.
   - It also reads more the way it scrolls, as many as its speed carries it over two reads. The app times each read as it comes.
   - It reads a few the other way.
   - It holds up to 600 rows, and lets go of those behind the motion first, the farthest first.

   The faster the editor goes, the more rows it draws past the edge it heads for. It colors ahead of a view at rest, as far as its final speed carries it over two screens of color. It reads a large file a slice at a time the way it scrolls, and below and above in turn at rest.
   - Motion says where the view goes next. Among people who watched video all around them, in 97% of cases the view 200 ms later lay the way the head turned.
4. **What is in view, in the explorer and each list.** Take a row of the explorer's tree and panes, or of the jobs beside a run. Out of sight, it gets no layout and no paint, and keeps its old height. The scroll stays where it would be. As a list scrolls, the rows past its edge the way it heads draw ahead of it. Their count is what its speed carries over two frames of draw, and never fewer than eight.
   - A tree of thousands of files that lays out each row on each change. Here, only the rows in sight get layout and paint.
5. **Detail as the motion allows.** While the editor scrolls fast, what the motion hides from the eye waits. The faster the scroll, the more waits, in this order:
   - the guides, the marks on the word under the cursor, and the bracket pair;
   - the colors of lines not yet worked out, the fold marks, the find matches and the diagnostics;
   - the gutter's marks, all but its numbers, breakpoints and paused line;
   - each color, with the minimap drawn in one.

   A frame that runs past its time drops a step, whatever the speed. Once the view rests, a frame draws all. The lines ahead of where it went get color a slice at a time.
   - The eye seldom sees a change made while it moves fast. Shifts of up to 1.2 degrees went unnoticed during eye movements of 66 ms or more.
6. **Motion the way the reader moves.**
   - A menu grows out of the point of its open, in a tenth of a second. That is a press's point, or the edge of the item that a submenu opened from.
   - A tool window comes in from the edge where it docks: the foot, the left or the right.
   - A pane collapses toward its own edge, and comes back from it.

   None moves while the window hides, or where the system asks for less motion.
   - The eye places a moving thing a little ahead along its path.
7. **The three limits of a response.** The app watches each call that a press or a key makes until it answers.
   - Past a tenth of a second, the pointer shows the window at work.
   - Past a second, the status bar says what the window waits on, and for how long.
   - Where the work tells, it also says how far along the work is, and the time left. An export of rows does that row by row.
   - It offers Stop. Stop always ends the wait. It also stops the work where the work has a stop of its own: a statement, an export, a run of tests or a profile.

   The page's styles draw a hover's and a press's own marks in the frame where the pointer moves.
   - Within 0.1 s a person feels that they act on the thing itself. Within 1 s their thought goes on unbroken. Past 10 s they turn to something else.
   - Nobody sees a delay of the pointer under 50 ms. Each response to the pointer stays under it.
8. **Waits that read as short.** Where the work tells its size, a progress bar moves at one pace between reports, and never back. It moves faster toward its end: it draws the share done to the power 1.5. The words beside it say the true share. Each file that the editor reads a slice at a time shows one on the status bar. So does a wait past ten seconds whose work tells its whole.
   - A bar that slows or stops near its end reads as a longer wait than the same time spent steadily.

9. **Each motion stilled on request.** The system's reduced motion, or orior's own View, Reduce Motion, stills each animation and transition of the window. That covers its own draw and the editor's glide. A plugin's panel draws with its animations ended.

10. **A caret that never trails a key.** In the frame after its key, the caret is past the typed character, a character's width on. No blink hides it while keys come.

   The test holds a key down, with a press each 33 ms as the system's repeat sends them. It does this in the middle of a file of 250,000 lines, and inside a line of 20,000 characters. It checks the character and the caret in the frame after each press.

11. **A tree of any size that scrolls freely.** The explorer's tree puts on the page only the rows in sight, and those that its scroll heads into. That is never more than two screens of them. It keeps the height that each row would take.
   - On Windows, in the build of the tests, a folder of 20,000 files opens in about 0.6 s, with no frame over 45 ms.
   - A fast scroll through it holds 133 to 142 frames a second of the display's 144, with no wait over 21 ms.
   - About 75 rows are on the page.

   The keys step through each row, on the page or not. Typed characters find a row far below. The window hears of new files before the tree's check reads them. Files that git leaves out, as a build's output is, show in the tree, and get no check.

12. **Each wait told: what, how far, and how long.**
   - Past a tenth of a second, the pointer shows the window at work.
   - Past a second, the status bar says what the window waits on, and for how long. Where the work tells, it says how far along it is, and the time left. It offers Stop.

   The read of the tree's symbols shows on the status bar with its bar. It says how many of its files it read, of how many, and the time left. Stop ends it, and Go to Symbol answers from the read so far.

   The tree's check says in Problems how many files it checked, of how many, and the time left. Stop lets the files that wait go. A file that changes after that still gets its check as it changes. A file read behind the view shows its share and its time left. The app reads the time left from the pace so far, once a second of it passes.

## Tools

1. **Databases.** The Database window, from the tool strip or View, Database, holds the connections that the tree's databases.json names. They are PostgreSQL, MySQL or MariaDB, and SQLite. The reader makes, changes or takes out each from its sheet.
   - The app speaks PostgreSQL's and MySQL's protocols itself. For PostgreSQL that is SCRAM, md5 and the clear sign-in. For MySQL it is the native and SHA-2 sign-ins.
   - It reads SQLite through the sqlite3 of the tree's Python, with no driver and nothing fetched.
   - A password goes to the system's keychain only on the reader's request, and never to a file.
   - A connection through ssh goes through the system's ssh, or the one that ORIOR_SSH names, with the reader's config, keys and agent. A tunnel that drops comes back at the next statement.
   - The app reads the schema a level at a time, as the reader opens each level. The reader can stop a read from the bar. A statement that makes, changes or drops an object reads again the level that holds it.
   - Run Statement, Ctrl+Enter in an SQL file, runs the statement that holds the cursor, or the selected text. It runs nothing where the cursor is in no statement. Run SQL File runs each statement in turn, and stops at the first that fails.
   - A statement that the server finds wrong puts the cursor where the server says. A character past the basic plane before it counts as one.
   - Rows come a page at a time as the grid scrolls. The server holds them, and the grid holds only those in view. Stop stops a statement as it runs. Export writes the rows kept, and reads the rest from the same run.
   - A connection that matters opens read-only, or asks before each statement that writes. On each connection, a write that reaches each row of its target asks first, with the count of rows.
   - Each statement commits on its own until the reader begins a transaction. An open one shows on the status bar until Commit or Roll Back ends it. The bar names the connection of the SQL file on screen, and the zone of its session's times.
   - The connection's history keeps each statement run across restarts, and History runs one again.
2. **Files in an archive.** These open in the explorer as folders, with their files' icons:
   - a zip, and a jar, a wheel or any other zip by another name;
   - a tar, a gzipped tar, and a gzipped file.

   The app reads their files with no unpack. A path of the tree runs on into an archive past its file, and on into an archive inside it. A file changed in an archive saves back into it. The app writes the archive anew beside the old one, with the bytes of each other file as they were. It then puts it in the old one's place.

   Deflate, CRC-32, zip, zip64, tar and gzip are orior's own code, with nothing from outside. Python's zipfile and tarfile read what it writes.
   - Names that come out garbled. The app reads each name in the encoding that the archive's flag gives, UTF-8 or the old DOS page. The archive's menu, Names' Encoding, reads them in another. Shift_JIS, GBK, Big5, EUC-KR, Cyrillic and Western are among them.
   - An archive inside an archive: it opens as a folder too, and a file in it saves back through both.
   - Jars, wheels and tarballs that are archives too: a jar, a wheel, a tar and a gzipped tar open as a zip does.
3. **A Markdown preview.** A Markdown file shows as it reads. It shows beside its text and scrolls with it, or alone in the editor's place. The reader chooses once for each Markdown file: View, Preview (Ctrl+K V) and Preview Alone.
   - A preview that jumps back to the top as the reader types, or scrolls out of step. Here, each block of the preview ties to its source line, and the two scroll by those lines. The one that the reader scrolls leads. The follow scroll of the other leads nothing in turn.
   - A preview that differs from GitHub's. The preview draws, in GitHub's colors:
     - headings, lists and task lists, quotes, and GitHub's five alerts;
     - tables, and footnotes numbered in the order of their citation;
     - math between dollars and in math fences, as MathML from orior's own read of TeX;
     - Mermaid's flowcharts, sequence diagrams and pies, as SVG by orior's own layout.

     A diagram of another type shows as its text, with its type named.
   - Images by a path relative to the file that do not show. Here, an image's path starts from the file's own folder. A link to another file of the tree opens it in the editor.
   - A large file whose preview holds up the editor. Here, the app reads the text again in the page's free time.
     - A block whose HTML did not change stays as drawn.
     - One whose lines only moved learns its new lines.
     - Only a block that changed draws again.
     - A diagram gets a new layout only when its own text changes.
4. **Mermaid's other diagrams.** The app's own code draws these as GitHub draws them:
   - state diagrams, with their starts, ends, choices and forks;
   - class diagrams: each class a box of its fields and methods, with each relation's type and counts at its ends;
   - entity-relationship diagrams: each entity a box of its attributes, with each relation's counts at its ends;
   - mind maps, with each idea hung from the one above its indent;
   - Gantt charts: tasks as bars over a scale of days by section, with done, active, critical and milestone marks;
   - journeys, with each task's score and actors;
   - git graphs: commits along their branches' lanes, with merges and tags.
   - A diagram that shows as code in the preview, and as a drawing on GitHub. Here, the preview draws `classDiagram`, `stateDiagram`, `erDiagram`, `gantt`, `journey`, `gitGraph` and `mindmap`, beside flowcharts, sequence diagrams and pies.
5. **A live preview pane.** The preview shows each type of file that sets how something looks and runs nothing. It shows it beside the text or alone. It draws it as the reader types, with a mark at the cursor's place. The types are:
   - Markdown;
   - a page of HTML, in a frame that runs none of its scripts, with the stylesheets that it links;
   - a CSS file, over a page made from its own selectors, with the elements of each selector that hold its text;
   - SVG, and a Mermaid file as its diagram;
   - LaTeX as its pages: the TeX of the toolchains makes them, and pdftocairo draws them.

   The commands are View, Preview (Ctrl+K V) and Preview Alone.
   - A page that reloads whole on each change, and loses its scroll, its form's fields and its state. Here, the app patches a change into the page where it changed. It keeps each node of the same type in the same place. While the reader edits a linked stylesheet in its own tab, the page stays on screen. The sheet swaps into it during the edit, at the same scroll.
   - LaTeX that takes seconds to show a change. Here, the app makes the text in the editor, saved or not, one make at a time.
     - The last pages stay until the next draw.
     - The errors of a failed make list over them, and each takes the editor to its line.
     - The app reads SyncTeX's boxes with its own code. They mark the cursor's line on the pages.
     - A press on a page takes the editor to the line set there.
   - A diagram drawn again on each key. Here, a diagram draws again only when its own block changes. A move of the cursor draws nothing again.
6. **Requests.** A file of HTTP requests, `.http` or `.rest`, in the form of JetBrains' HTTP Client, with colors as the reader types. Ctrl+Enter, or Send over the answers, sends the request that holds the cursor. Its answer shows beside it in the preview:
   - its status, and how long each part took;
   - its headers, and what went out;
   - its body, with JSON laid out, and an image as itself.

   Variables come from the file, and from the chosen environment. The app reads them from http-client.env.json and the reader's http-client.private.env.json. Its commands: Run, Send Request, Copy as curl and Private Environment File.
   - A sign-in and a cloud account to send a request. Here, there is none. Requests are `.http` files in the tree, plain text kept with git.
   - Secrets in a file that gets committed. Here, each environment's private values come from the reader's http-client.private.env.json. Private Environment File makes it beside the file, and names it in the tree's .gitignore as it makes it.
   - Answers lost once the next one goes. Here, each request keeps its last ten answers, the last first. The reader checks two of them, and compares them side by side.
   - Requests copied from a browser or a terminal. Here, a curl line pasted into the file becomes a request, and so does one copied for cmd. Copy as curl gives the request back as a curl line.
   - A client that holds a gigabyte to send text. Here, requests go out from the window's own process over orior's own HTTP/1.1. HTTPS goes through the system's own TLS: Schannel, Secure Transport or libssl. The certificate gets a check against the system's roots and the host's name.
7. **Runs watched as they run.** Each run that a script starts shows in the window's Runs on the tool strip while it runs. That holds for a start from the command line, or from anywhere else.
   - The window finds each as its .qry file appears in a folder of the tree. It is live while its writer runs.
   - The window reads its blobs from the run's shared buffer as the writer writes them.
   - A panic shows the moment that it lands.
   - Each conference's accounts show as the experts give them, with the overseer's verdict.
   - The window reads the run's table of contents once it ends, and checks each blob against its sum.

   The Rust side maps the run's buffer read-only, by the name that `qry_buffer.c` gives it, and reads it while its writer runs. A test starts the writer of src/cu apart from the window. It passes it blobs, a conference in two parts and a panic. It finds each in the window as it passes, the panic within 3 s. It finds the run read again from its table once its writer stops.
   - A run started from a terminal that the window never hears of. Here, the window finds each run by its file and its writer, wherever it started. It walks the tree again each 10 s, and reads each folder of runs again at each look.
   - A fault in the middle of a long run, seen only at its end. Here, a panic in the shared buffer shows in the window as the writer writes it. The status bar says it, and it marks the strip's Runs while its run is live.
   - A verdict seen with no view of what led to it. Here, a conference shows each line `<expert>: <account>` as the expert writes it.
     - Its blob is `conference_`, then its question's identity, with each space written as an underscore.
     - The line that starts `overseer:` shows as the verdict.
     - The lessons in `overseer.txt` show beside the runs, one `lesson <cause> <carrier or *> <stand-in>` a line.

## How developers work

1. **Menus that stay where they are, and their keys in sight.** No menu orders itself by use. An item stays where the reader learned it, and only a search ranks what it finds.

   Hold Ctrl or Alt alone for half a second. Over each button in sight that has keys, the keys that press it show. They come from the keys that it names, or the keys at the end of its title. Over each menu's title, its Alt character shows. A release, another key, a press, a wheel, or the window's move to the back takes them away.
   - The speed of a choice depends on an item's place, when that place stays the same.
   - Many people never learn an item's keys unless the keys show where they already look.
2. **Code seen with no move to it.** Peek Definition (Alt+F12, Ctrl+Shift+I) shows what the language server finds. So do Peek Usages (Ctrl+Alt+F7) and Peek Callers. They show it over the editor under the cursor's line, in an editor of their own.
   - A file that a tab holds shows its live text, with unsaved changes, and takes edits as the tab does.
   - One that no tab holds shows as the app read it.
   - No tab opens. Several places are in a list that the arrows go through. Escape closes the peek.

   Enter, or Open, opens the place in a preview tab, with its name in italics. It stays a preview until an edit, or a double press on its tab. The next preview opened takes its place.
   - Developers spent 35% of their time on the mechanics of moves between code. They spent a fifth of it to read code in one fixed view.
3. **What a file is for, before the reader opens it.** Rest the pointer on a file in the explorer for half a second. A card shows beside it with:
   - what the file's first comment says, read past a first line of `#!`, and past a comment of copyright or license;
   - a Python module's docstring, or a Markdown file's first paragraph, which count as that comment;
   - the files of the tree that use it, each of which opens at a press.

   A file uses another where it names the other's file name, as an import, an include, a link or a stylesheet does. It also uses it where a line that imports, uses, includes or inputs names it with no extension. The app reads the tree's files on each core of the machine. The card goes when the pointer leaves the file and the card, at a key, and when the explorer scrolls.
   - With no cues before an open, developers open file after file to judge each one.
4. **The task's code in one place.** Gather Lines (Ctrl+Alt+G) adds the selected lines to the task. With none selected, it adds the declaration that holds the cursor, down to the next at its depth.

   Gathered Lines (Ctrl+Alt+Shift+G) shows the task's pieces side by side over the editor. Each is in an editor of its own, with its file's text. A piece's name opens its file at its lines.
   - A file that a tab holds shows as the tab has it, with unsaved changes. It takes edits as the tab does.
   - Each piece keeps the text of its first line. The app finds it again by that text, where lines come or go above it.
   - Tasks have names, and one is the task that gets new lines. Each keeps its pieces with the tree from one run to the next.
   - Developers kept what they found in memory, in notes, or in tabs that closed. They went back to find it again.
5. **Notices at the reader's breaks.** Take a notice that answers what the reader did. It comes within a second and a half of a press, or of a key that gives a command. It shows at once. Any other needs no action, and waits for a break in the work:
   - a save, a commit, or a run's end;
   - the keys at rest for two seconds.

   The bar keeps the last of those, and the bell keeps each of them. No notice takes the keys. View, Focus holds each notice until it ends, and the bar says how many it holds. A press there ends it.
   - Readers took up suggestions offered at such a break 52% of the time. They mostly dismissed those offered in the middle of a task.
   - An interruption on the screen that demands attention slows the read of code.
6. **A change reviewed by its structure.** Git, Review Changes by Structure shows the tree's change against its last commit, or a commit's against its first parent. It shows it as the declarations that it touches across its files, and not file by file.
   - Each piece is its declaration's lines, with marks on those taken out and those put in.
   - The view says so for one added or taken out whole.
   - The pieces that call one another sit together in a row, each caller before what it calls.
   - The names that a piece calls go to those pieces, and a piece's name opens its file at its line.

   A commit shows who made it. Authors stay off everywhere else, until the reader turns them on.
   - In about 40% of pull requests, more than half the changed functions call each other. The function that a caller needs is often in another file.
   - A moved function shows as one move, and not as lines out of one file and into another. Take one taken out of a place and put in at another, in the same file or another. If its name and type match, and most of its lines stay, it is one piece. Its label gives its old place.
7. **The debugger as simple as print.** Run, Print Here (Ctrl+Alt+P) puts a message breakpoint on the cursor's line. Each time the line runs under the debugger, it writes the line's values, and the file stays as it was. The values are the selected expression, or each name that the line reads, with its value.

   The Commit window lists the print statements that a change added, in each language's own form, and each opens at its line. The forms run from Python's print( and JavaScript's console.log( to Rust's dbg! and C's printf. Take Them Out takes each of them out in one step. In a tab that holds its file, that is one edit that undo takes back. In a file that no tab holds, the app writes the file.
   - Most developers never start a debugger. They use only its plainest parts, and print values instead.
   - Print statements left in by mistake are a common part of commits.

## Plugins

1. **Plugins that draw.** A plugin of type `script` runs code of its own, and draws through orior's calls, `orior` in its worker. It can:
   - put marks on a file's lines, each a dot in the gutter in the color of its type, with a word after the line's end;
   - put an overlay of text under a line;
   - show panels of its own down the window's right side, each its HTML in a frame that runs none of its scripts;
   - set the label of a file's tab, and read the theme's colors;
   - change the window's chrome: a badge on the top bar, and the color of its signal.

   It hears when a file opens, changes and saves, and when the cursor moves. It reads and writes the tree's files.
   - Plugins that reach into the editor's own parts, and break when it changes. Here, a plugin draws through the calls alone. It names the form of the calls that it targets, `api` in its plugin.json. The app keeps each form that it gave. A plugin of an older form gets that form's calls, each with its old answer.
2. **Plugins off the editor's thread.** Each script plugin runs in a worker of its own, apart from the editor and from each other plugin. One that is slow or stuck holds up neither the keys nor the others.
   - One plugin's slowness that freezes all the others. Here, each plugin has a worker of its own. The app asks each one, each second, whether it is there. The status bar names one that gives no answer for two seconds, with how long. Stop there ends it.
   - A window slowed by a plugin that the reader cannot name. Here, View, Find the Slow Plugin turns off half of the active plugins at a time. Each time, it asks whether the window is still slow. When one stays, it names it, and sets each plugin back as it was.
3. **Plugins that write files with care.** A plugin's write that the system refuses does not simply fail. The app names the plugin, and asks the reader whether to write the file with the rights that it needs.
   - On Write with Rights, the system asks for the rights in its own way, and the app writes the file.
   - On Leave It, the file stays as it was, and the plugin learns that the system refused.

## Settings

1. **A save where it needs rights.** The app saves a file that the reader may not write after the system asks for the rights. A save that the system refuses asks the reader first. On Write with Rights, the app stages the text in a file of its own. It copies it over the file with the rights.
   - A save with raised rights that fails, or offers no way to raise them. Here:
     - on Windows, the system's own prompt raises orior's own program, run again as `orior write-raised`, which writes that one file and ends;
     - on Linux, pkexec runs cp;
     - on macOS, the system's authorization does;
     - a reader who declines leaves the file as it was.
2. **Keys.** Preferences, Keys sets any command's keys when the reader presses them. A command takes two at most. Each is a press, two presses, or a mouse button past its first three. It can also be the wheel turned with a key down. Its cross takes each off, and Reset gives a command back the keys of the set.

   Keys from chooses orior's own keys or JetBrains'. The mouse's back and forward buttons go back and forward, as Alt+Left and Alt+Right do. A command's keys show where the reader reaches it: in the menus, the palette and the toolbar. They change there as they change in Preferences.
   - Keys that do the wrong thing on AZERTY, QWERTZ and the like, as an Undo that closes a tab. Here, the reader sets how a character or a digit binds: by the character that it types, or by its place on the board. On a layout that types none of the Latin alphabet, as a Greek or a Cyrillic one, it binds by its place.
   - Two commands on one key, found only when one of them fails. Here, Preferences lists each key that more than one command holds, with those commands. Each set of keys holds no key twice, except where the commands act in different places.
3. **Settings by tree and by system.** A tree's `.orior/settings.json` is over the reader's own settings as the tree opens, and each time the file changes. A setting that the reader changes, where the file sets it, keeps the file's value. The status bar names the file. A settings file is JSON with comments:
   - `takes` names another settings file, whose settings it changes;
   - `windows`, `linux` and `macos` hold settings for that system alone;
   - `[type]` gives the files of a language the theme of each scheme;
   - text in a value names another setting's value, a variable of the system's environment, the home folder, the tree's folder and the system.

   The editor shows a file of a type with a theme of its own in that theme's colors, and the rest in the window's. A tree's file does not set the settings that run programs or name the reader's own.
   - A setting whose value the reader cannot account for. Here, Preferences, Settings in force, shows each setting that a file sets, with:
     - its value, and the file and part of it that the value comes from;
     - the files that it is over, and what a file could not say.

     A press on a file opens it.
4. **Themes that reach further.** A theme can:
   - put an image behind the editor's text, at a share that it sets. The image comes from a picture that the reader chooses in Preferences, kept in the theme as a data address.
   - set a color for any type of token that a grammar names. The palette lists each type that each grammar names. A type that no theme colors keeps the color of the type that it is part of.
   - give files icons by patterns of their names. The first pattern that a name matches gives its mark and color in the explorer.

   A theme copied out and read back keeps its image, its icons, and its colors of types of token.
   - A theme whose text is hard to read on its own background. Here, Preferences, Colors, marks each text color whose contrast with the color under it is under 4.5:1. That is the level that WCAG 2 asks of text. It shows the ratio and the color under it, and lists them over the palette.
5. **Settings on each machine.** Preferences, Settings on Every Machine, sends the reader's settings, keys, themes, plugins, menus and stylesheet. It sends them to a file, or to a folder of the reader's laid out as orior's own folder. The folder can be a repository, with a commit made and pushed. It takes them in from one on another machine, after a pull of the repository.

   The page takes in what an intake writes at once. Each part of the window that read a setting shows again. The app reads the plugins, the stylesheet and the menus again.
   - One machine's settings written over another's with no question. Here, what an intake would change shows first. It shows a file at a time, and settings.json a setting at a time, each chosen or not.
     - Nothing goes to disk until the reader takes the chosen part.
     - `carried/` keeps each file that an intake writes over, and Preferences undoes the intake.
     - Some things stay on the machine that set them: `machine` in settings.json, the signing, the trees' environments, the memory budget, and the carried file or folder.
   - Plugins' own settings that do not travel. Here, a script plugin of the calls' second form keeps settings of its own in `plugin_settings/`, which travels with the plugins. The calls are `orior.settings.read()` and `orior.settings.write(values)`.
6. **Nothing from the network unasked.** The app reaches an address off this machine only for what the reader asked of it. Each reach needs an ask in one place first:
   - a request sent, or a database connected;
   - a debug adapter joined, or a command run over ssh;
   - a repository cloned, pulled or pushed, or settings carried;
   - an error report that the reader let file on its own.

   Help, Off the Network, kept as the setting `network`, holds it off the network entirely. It refuses each reach, with what it was for, and keeps the error reports with it. A tree's settings file does not set it. This machine's own addresses and folders are no part of the network.
   - Editors that still call home with their telemetry off, through experiments, recommendations or plugins. Here, orior sends nothing about the reader. Help, Network… lists each address that it reached, when and what for. `network.jsonl` in orior's own folder keeps the list.
7. **A plugin catalog.** File, Plugins reads a catalog of plugins that others publish. It is at an address that the reader names on the web or on this machine, kept as a setting. The window lists the plugins that the search finds by name. Each shows what it reads, writes and reaches.

   Install fetches the plugin's package, a JSON file of its files. Its hash and its version must be those that the catalog gives. Install writes it to the reader's plugins folder. Its box sets each plugin on or off, kept in settings.json as `plugins.off`. A tree's settings file sets that as well.
   - Plugins in a catalog that carry malware, and run with all of the reader's rights. Here, a script plugin's plugin.json says what it reads and writes, as patterns of the tree's files. It also says the hosts that it reaches, through the calls' third form.
     - It runs only once the reader lets it, and Install lets it as the catalog showed it.
     - Each call stays inside what it asked for, and the app refuses a file or a host outside that.
     - `plugins.allowed` keeps what the reader let each one do. A tree's settings file does not set it.
     - An update that asks for more waits for Let It Run.
   - Plugins that update themselves unasked. Here, the app reads nothing from a catalog, and installs nothing, until the reader asks. Only Update updates a plugin.
8. **Other languages and other scripts.** The window shows in the reader's language where a language file in orior's own folder gives it. The file is `languages/<tag>.json`: each of the window's English texts, with the reader's for it. The setting `language` names the language, chosen in Preferences, or the system gives it.

   Each text drawn, then and later, shows in the file's words. A menu's title underlines its key's character where the words hold it. Each title and placeholder changes too. A text that the file does not give stays in English. The editor's text, the terminal's, and the files' names and paths never change.

   The app holds no language file of its own. A file is the reader's or a translator's, and goes to another machine with the reader's settings.
   - A cursor that jumps the wrong way, or words drawn in reverse, where Arabic or Hebrew meets left-to-right text. Here:
     - the line draws in the order of a read, and the arrows move by that order;
     - the caret, a press and a selection land where the page draws each character;
     - the app places a character of a right-to-left script by its right edge;
     - the word keys stop at the words of either script, and count a character's marks as part of its word.
9. **Packages for Linux.** The app builds as a Flatpak and as a snap from `packaging/linux/`.
   - The Flatpak's manifest, `com.dstroy0.orior.yml`, builds the window and the command line offline against GNOME's runtime. It uses the crates that `cargo_sources.py` lists from the two Cargo.locks, with its desktop file and its metadata.
   - The snap's `snapcraft.yaml` builds them on core24 with classic confinement, as an IDE's snap has.
   - `check_flatpak.sh` checks the manifest, the desktop file, the metadata and the crates' list in a small container. It fetches no runtime. Flathub builds the Flatpak from the manifest.
   - An editor from Flathub that cannot reach the machine's compilers, SDKs and tools from inside its sandbox. Here, inside the sandbox, orior gives each program on the machine's PATH a stand-in. The stand-in runs it on the machine through `flatpak-spawn --host`, in the folder of its start. The app puts their folder first on its PATH as it starts. The tree's jobs and tools, the language servers, git and the terminal's shell then run on the machine itself.

## Code intelligence

1. **Symbols of the whole tree.** Go to Symbol in Tree finds a declaration in any file of the tree, and so does Search Everywhere. The keys are Ctrl+T, or `#` in Go to File. They use an index of what each file declares. The app reads it by the line, as the outline reads the open file. It reads a file again once it changes. The read of the whole of this repository takes about 1.1 s, behind the window. A search answers in about 70 ms.
2. **Refactorings of orior's own.**
   - Extract Variable, Ctrl+Alt+V, puts the selected expression into a variable above its statement.
   - Extract Constant, Ctrl+Alt+C, puts it into a constant at the head of the file.
   - Both leave the new name selected in both places, for the next typed name.
   - Inline Variable, Ctrl+Alt+N, puts a variable's value at each use, and takes its declaration out. It refuses where the code gives the variable another value.

   Each is one change that undo takes back. They work in Python, JavaScript, Rust, the C family, Ruby, R, MATLAB, Octave and PowerShell. They are in the Edit menu's Refactor group, and the editor's own menu.
3. **Extract Function.** In Python and JavaScript, Ctrl+Alt+M puts the selected lines into a function of its own. It does the same for an expression on one line. The function goes after the definition that holds them.
   - Its parameters are what the selection reads that its function set before it.
   - It gives back what the selection sets that its function reads after it. In Python, several come back as a tuple.
   - A selection that returns, or that leaves a loop that it does not hold, stays where it is.

   Each Python result tried runs, and prints what its source code prints.
4. **Extract Function in Rust and the C family.** In Rust, C, C++ and CUDA, the same key types each parameter and the return value. It takes them from the language server's hover. It gets an expression's type from the server's hover on a declaration of it. The app shows that declaration to the server for that question alone.
   - In Rust, a value read again after the selection goes by reference. It goes by a mutable reference where its declaration says `mut` and the selection reaches into it.
   - In Rust, several values come back as a tuple. A selection that reads `self` becomes a method of its impl.
   - In the C family, the function goes above the one that holds the selection, as C needs.
   - In the C family, the app says so, and writes nothing, for a field out of reach, or more than one return value.

   Each Rust and C result tried builds, and prints what its source code prints.
5. **More refactorings of orior's own.** In JavaScript, Python, Rust and the C family, Change Signature, Ctrl+F6, changes a function's parameters. It changes them in its declaration, and at each call of it in the tree.
   - A sheet lists its parameters as written. The reader can write each anew, move it up or down, or take it out.
   - An added parameter gets the value that each call passes for it.
   - Each call's arguments move as their parameters moved, and a gap takes a parameter's default.
   - Python's keyword arguments take a parameter's new name.

   Move, from the Refactor menu, puts the declaration on the cursor's line at the end of another file of the tree. The decorators and comments above it go with it. The app makes the file where it does not exist.
   - In JavaScript, the app exports it there, and imports it where the old file still names it.
   - In Python, the old file imports it from the new file's module.

   Where no language server offers these, each is one step that undo takes back in each file it changed, from any of them. A file that Move made stays after an undo, empty.
6. **Problems of the whole tree.** Problems lists what is wrong in each file of the tree, and not only in the open files. Once Problems shows, each file that is not open in the editor goes to its server, six at a time. The app lets it go once the server says what is wrong in it.
   - The server says it by its answer, where it answers a question about a file.
   - Where it does not, it says it by its own report.
   - rust-analyzer checks each crate whole with cargo check.

   The pane says how far the check went. A file's row opens and closes its problems. Those of a file open in the editor are open from the start.
   - A file that changes on the disk gets a new check, with the files whose includes or imports name it.
   - The app reads a file that the editor holds again, against a header that changed under it.
   - A file taken out loses its rows.
   - A file closed in the editor keeps its problems as the disk holds it.

   While the check goes on, the memory budget stops no server. The check of the whole of this repository takes about four minutes: 1451 files of C, CUDA and Python, and two crates. The pane draws its 768 files in about 17 ms.
7. **Inspections.** Checks of orior's own, in Rust, run over the tree's Python and JavaScript. They run as files change on the disk and in the editor. Problems lists each one beside the servers' diagnostics, and it draws under the text. Quick Fix, Ctrl+., offers a finding's fix in any tab, also one that no server serves. The checks find:
   - an import that leads back round to the file that makes it, named with the files that it passes through;
   - a name that a function sets and never reads. Its fix takes it out, and keeps its value where the value calls something.
   - code that no path reaches after a return, a raise, a throw, a break or a continue. Its fix takes it out.
   - a docstring out of PEP 257's form: in its quotes, its lines, its period, its blank line and its closing quotes, most with a fix;
   - an attribute that a method reads of `self`, where no class in its line sets it.

   A method that a mixin class supplies counts as found. The app does not pass on pyright's report that the mixin has no such method. The read of the whole of this repository, 783 files, takes about 0.6 s.
8. **Call hierarchy.** Go, Call Hierarchy, Ctrl+Alt+H, shows the callers of the function at the cursor, and its callees. They show in the Call Hierarchy pane. Each is a tree that opens a level at a time, by its arrow or the list's keys. A press on a function goes to its call.
   - A language server that answers for calls gives them, as clangd, pyright and rust-analyzer do.
   - Where none does, orior's own index of the tree's Python and JavaScript functions finds them.
   - A call of a name reaches the functions of that name in its file. Where its file declares none, it reaches those in the tree.
9. **Types written in the text.** The window draws two hints in the line, in a smaller face, and they are not part of it:
   - the types that a language server infers for names, after the name;
   - the names of the parameters that an argument meets, before the argument.

   rust-analyzer and clangd give them. The caret, a press, a selection and the marks under the text each allow for them. A hint stays with its line as lines come in or go out around it. The app asks for them again for the lines on screen once the keys and the scroll rest. View, Inferred Types and View, Parameter Names set each type on or off.
10. **Diagnostics in their own form.** A diagnostic whose server writes it in Markdown shows in the hover as written. Its code shows as code, its links as links, and its lists as lists. A heading names its severity, its source and its code. Where the server names a page about the code, the code is a link to it.

   The app writes its own findings so. A name shows as code, and an import's way back round as a numbered list of its files. A PEP 257 finding links to PEP 257. Problems sets a finding's code as code in its row. A press on a link opens the page in the browser, an https page only, and the window stays where it was.
11. **Colors from a parse.** A Python or JavaScript file gets its colors from orior's own parse of it, in Rust. The parse reads it whole as it changes, and not from patterns over a line at a time. Each name gets a color by what it is: a function's, a class's, a parameter's, an attribute's or a module's. Each is a color of the theme that Preferences sets.
   - A file that a language server serves takes the server's semantic tokens over its patterns, as rust-analyzer gives them.
   - The regions that fold come from the same parse, or from the server's folding ranges.
   - Expand Selection steps through the parse's spans: a string, the inside of its brackets, the brackets, the statement and the block. It can also step through the server's selection ranges.
   - A typed line keeps its colors until the keys rest, and the parse reads it again.

   The parse of the largest file of this repository, 3425 lines, takes 7.5 ms.
12. **Structural search and replace.** Edit, Search Structurally finds code by its shape, in Rust. It searches the open file, or each file of the tree in its language, as the editor holds it. A pattern is code with placeholders:
   - `$x$` for an expression;
   - `$x:name$` for one name;
   - `$x:stmt$` for statements.

   The search reads the pattern as tokens, past spaces, line breaks and comments. A placeholder named twice matches the same code both times. The sheet lists each match under its fields, and a press goes to it. Replace All writes each match again from a template that uses what the placeholders took. The changes to each file are one step that undo takes back. The app keeps the last pattern and template, by language.
13. **Code written for the reader.** Edit, Write Docstring draws up a docstring for the function at the cursor, in Rust. It uses the function's parameters and their annotations, what it returns or yields, and what it raises. It leaves the cursor on the summary line.
   - For Python, it uses the form that Edit, Docstring Form chooses: Google's, NumPy's, reStructuredText's fields, or a summary line alone.
   - For JavaScript, it writes JSDoc.

   Edit, Sort Methods by Name sorts the methods of the class at the cursor, Python's or JavaScript's. Each keeps the comments and decorators over it. The class's other members and its blank lines stay where they are. Each is one change that undo takes back.

   File, Create, Project from Template begins a project in a chosen folder, as a copy of one of the reader's templates. The templates are the folders in `templates/` in orior's own folder. The app writes the project's name for `{{name}}` in each file's name and text, and opens it. File, Save Project as Template… keeps the open tree as one.
14. **Regions in Structure.** A file's comments mark regions, in forms such as `# region Name` and `# endregion`, `//#region`, `#pragma region` and `<!-- #region -->`.
   - The regions show in the Outline as nodes that hold their contents.
   - A region inside a class shows under the class.
   - Its arrow or the list's keys open and close each one.
   - A line of code that names a region is not one.

   The Outline's menu pins it to the file on screen, and its head names the file. It stays on that file while another is open, until an unpin or the file's close. A press on a symbol goes to it.
15. **The hover stays.** What the editor shows of a name under the pointer stays open while the pointer:
   - is on the name, or a character's step either side of it;
   - crosses the gap toward the box;
   - rests in the box.

   Meanwhile the app asks about no other name under the pointer. Once the pointer leaves all of them, the hover goes 300 ms after. Or the next thing under the pointer takes its place. A place with nothing to show closes nothing at once.

   A test rests the pointer on a name that a plugin's hovers tell of. It steps it off onto the space after it, and moves it between the name and the box. It moves it into the box, back onto the name, and away to words with nothing to show. It finds the hover open at each step but the last, where it goes a moment after.

## Languages and formatting

1. **The formatter's own settings, and its width drawn.** Format Document and Format on Save run one formatter for each language, and each reads the project's own settings:
   - Black for Python, and rustfmt for Rust;
   - clang-format for the C family, and Prettier for the web's languages.

   The rustfmt format follows the edition that the crate's Cargo.toml names. A line down the editor marks the width that the formatter keeps lines to. That is Black's `line-length` in a pyproject.toml, rustfmt's `max_width`, clang-format's `ColumnLimit` or Prettier's `printWidth`. Where the project sets none, it is the formatter's own, 88 for Black.
2. **Keys that type as Black writes.** Take a bracket that the line leaves open, outside its strings and comments. Enter after it puts the new line one step in. That is how Black, rustfmt and Prettier lay out a call that runs past one line. Where the cursor is before that bracket's close, the close goes down to a line of its own. It sits at the first line's depth. A close bracket typed at the start of a line steps back to the depth of its open line.
3. **Type checkers and linters in the editor.** View, Checkers names the checkers to run: ruff, flake8, mypy, Pylint, ESLint and ShellCheck among the toolchains. The app finds each as it finds any toolchain. Each needs no setup past its name.
   - Each checks a file as it opens.
   - One that reads a file on its input checks it again as the reader types, as ruff, flake8, ESLint and ShellCheck do.
   - Each checks it as it changes on the disk. mypy and the rest check the whole tree with the tree's check.

   Their findings draw under the text, and Problems lists them beside the language server's and orior's own. Each shows its checker. Quick Fix offers a fix that a checker gives, as ruff does. The app says so for a name that no checker answers to.
4. **The tree's environments.** File, Tree Environment lists the environments that the tree holds at any depth, each by its folder in the tree:
   - a virtual environment: a folder with `pyvenv.cfg`;
   - a Pipfile's folder, whose environment the app asks Pipenv for;
   - a folder with `shell.nix`, `flake.nix` or `default.nix`, whose development shell's PATH the app asks Nix for.

   The list shows each with the packages that the `setup.cfg`, Pipfile or `requirements.txt` beside it requires. A chosen one says which it has not installed. The app keeps the chosen environment for the tree, by its folder in it, and it moves with the tree. As the tree opens:
   - the app takes it up again;
   - its folders come first on the PATH of each job, terminal, checker and server that orior starts;
   - its Python is the tree's Python, and pyright learns of it.

   The app says so when it cannot find Pipenv or Nix. A press brings back the toolchains' own Python.
5. **A format of the reader's own.** Edit, Formatting, Continuation Indent sets the indent of a new line inside a bracket. It sets a separate indent for each place of the bracket. That is a call's arguments, a declaration's parameters, or any other bracket. The default is one step of the indent.
   - With Operator Sign on the Next Line, Enter after a binary operator inside brackets takes the operator to the head of the new line.
   - Documentation Margin sets a column apart for documentation, drawn as a dashed line beside the code's.
   - Edit, Fill Paragraph fills the paragraph at the cursor to it, in Rust. That is a comment, a Python docstring or plain text. A docstring's quotes stay where they are.
   - In a `/** */` comment, Fill Paragraph lines up each run of tags of one type. The types, the names and the descriptions each start in one column. A description past the margin goes on under its first word.
6. **Build files read.** The app checks a Gradle script, in Groovy or Kotlin, during the edit. It finds:
   - a brace left open, or a configuration that neither Gradle nor the script declares;
   - `compile`, and the other configurations that Gradle 7 no longer has;
   - a dependency's string that is no `group:name:version`;
   - each name after a version catalog's accessor that the catalog does not hold, as `libs.groovy.core`.

   Each comes with its fix where a near name exists. It completes the words of its block, a `dependencies` block's configurations among them. It completes a catalog's aliases after its accessor.

   The app checks a version catalog against itself: its `version.ref`s, and its bundles' libraries. It completes its sections, its tables' keys and its aliases.

   The app checks a POM as XML and as a POM:
   - its elements against the POM's own;
   - each property that it names, against those that it, its parents and Maven set;
   - its dependencies' versions, scopes and repeats, and its executions' phases.

   It completes an element's children after `<`, and a property after `${`. It also completes the values that an element takes, and the local repository's groups, artifacts and versions.

   File, Maven Settings shows the compiler's settings that the POM gives: its release, source, target and encoding. It also shows Maven's own from `settings.xml`, the local repository and offline work among them. The reader sets each from the sheet.

   An SConstruct or an SConscript opens as Python. The app passes over SCons's names where Python's server reports them undefined. It finds each SConscript that it reads. Each name that it imports must be one that a file of the tree exports. SCons's names, an environment's methods and its construction variables complete.

   The app notes a dependency whose version is a snapshot. The note offers the line that fetches its newest build, run in the terminal. Run, Update Snapshots runs Maven's or Gradle's update for the whole build in one press.
7. **More languages.** These come with orior as language plugins: Zig, Mojo, Quarto's `.qmd`, Org, Jenkins pipelines, Ansible, API Blueprint, RAML and StringTemplate. Each gets colors from its grammar, and an outline from its own rules:
   - Zig's functions, types and tests, and Mojo's structs, traits and functions;
   - a pipeline's stages, and a playbook's plays and tasks;
   - RAML's resources and methods, and a template group's templates.

   A plugin names the files that it opens by their whole names, as `Jenkinsfile`. It also names them by patterns of their paths, as a playbook under `playbooks/` or a role's tasks.
   - It marks its headings, Org's `*` and Quarto's and API Blueprint's `#` among them. Each folds its section to the next heading of its level, and outlines it by its level.
   - It marks the blocks that fold whole: a Quarto chunk, an Org `#+BEGIN_` block, and a template's `<< >>`.
   - The lines of a fenced block are never headings.

   Where the app finds them, ZLS serves Zig, `mojo-lsp-server` serves Mojo, and the Ansible language server serves a playbook. A fold from the parse ends on the line before its close bracket. It takes that line in where it holds close brackets alone. Lines with no fold from the parse fold by their indent.
8. **JSON by its schema.** The app reads a JSON file with the place of each of its values. It finds its faults during the edit:
   - a value that is absent or misspelt;
   - a member or an item with no `,`, or a `,` that nothing follows;
   - a key above it written again, or a bracket left open;
   - a comment, which it passes over.

   It checks the file against the schema that its `$schema` names, beside it by its path, or by its URL. Or it uses the schema for its name, as for `package.json`, `tsconfig.json` and the rest.
   - It checks each keyword of drafts 4 to 2020-12 that says what a value is.
   - It follows `$ref` within a schema, and across files.
   - It offers fixes: an `enum`'s near value, and a property that the schema gives in place of one that it does not.
   - It notes a deprecated key.

   Keys complete from the schema of the object at the cursor, without the keys that it already holds. Values complete from the schema's `enum`, `const`, `default` and `examples`. A schema gets its check and completion against its own. The meta-schemas of drafts 4, 6 and 7, 2019-09 and 2020-12 come with orior.

   The app notes a schema at a URL that it does not hold. The note offers the line that fetches it with curl into `schemas/` of orior's folder, run in the terminal. Nothing comes without that press. The tree's check reads each JSON file and each build file of the tree.
9. **Python, fast and whole.** Python's server answers as quickly as any language's, as rust-analyzer does. Warm, pyright gives:
   - a hover in about 4 ms, and a definition in about 4 ms;
   - a completion in about 13 ms.

   Its first hover after the tree opens comes in about 2 s, where rust-analyzer's takes about 12. Recursive type hints resolve: one written with `Union` and quoted names, and one with `type`. Each shows by its name on hover.

   The app finds a file's imports with no setup, and passes them to pyright as its search paths:
   - a package under `src/`;
   - each folder that the tree's scripts put on `sys.path` as they run, read from their text;
   - those calls are `__file__`, `os.path` and `pathlib`. A name walks up a folder at a time until a folder is there.
   - each folder that a `for` takes from a tuple, a list or a folder's entries.

   A tree with no chosen environment takes its own virtual environment, the one nearest its top. A choice of the toolchains' own Python stays a choice.

   The app finds the tree's tests as pytest and unittest find them: by their names, or by the rules that a `pytest.ini`, `pyproject.toml`, `tox.ini` or `setup.cfg` gives pytest. Run, Find Tests lists them in the quick open, and Enter opens each. `orior run tests` lists them at a terminal.

10. **Rust with no wait.** In a tree whose code runs, rust-analyzer's check on save is `cargo build --workspace --all-targets`. It runs in the target folder of the reader's build. The build, a run and the tests after a save find their work done. A build asked for while the check runs waits only for work that the two share.

   On orior's own command-line crate, after an edit to one file:
   - a build alone took 6.2 s;
   - pressed half a second into a running `cargo check`, it took 9.1 s, as it waited on Cargo's lock;
   - pressed into the check that builds, it took 5.6 s, and 0.24 s after that check;
   - the tests' build took 0.2 s.

   The check's first warning comes at 2.6 s, 0.35 s after `cargo check`'s.

   The app finds Rust's tests in each package's library, binaries and tests, and Tests lists them beside Python's.
   - They run with cargo test, with the words that rust-analyzer gives an editor.
   - Each gets a mark beside its line, and a failure shows the line of its panic.
   - They debug under lldb-dap from the program that cargo test builds.

   The app does not ask for the harness's report in JSON. It needs RUSTC_BOOTSTRAP. For that, Cargo builds each crate again, and again for the next build without it.

## Explorer and files

1. **Type to search in the explorer.** Typed characters find the rows in sight whose names match. That holds while a row of the explorer, or of the jobs, has the keys. They match as Go to File matches a name.
   - The first match from that row on takes the keys, and each match's characters get a mark.
   - Up and Down step from match to match, and Backspace takes the last character back.
   - The typed text shows over the list's top right, in the fail color where nothing matches.

   The search ends on Escape, a click in the list, a key that opens or closes a row, or when the keys leave the list.
2. **Files between windows and the system.** Cut and Copy in the explorer's menu put the file or folder on the system clipboard. So do Ctrl+X and Ctrl+C on a row. They put it there as the system's file manager puts its own. Paste, or Ctrl+V, puts the files on the clipboard into the row's folder.
   - Another window of orior, and the file manager, paste what orior put there. The app pastes what they put there.
   - A paste moves cut files, the file manager's own cut among them, and then clears the clipboard.
   - A name that the folder already holds gets a number, and nothing goes over a file.
   - The tab of a moved file follows it.

   On Windows the file manager reads orior's cut as a cut. Elsewhere a cut is a move only in the window of the cut.
3. **Each file but some.** Preferences, under Files, holds a list of patterns for each of the explorer, the search and the file watch. Each is one to a line, and reads as a `.gitignore` line does:
   - `*` is any characters of a name, and `**` is any folders;
   - a trailing `/` means folders only;
   - a name alone matches wherever it is.

   A pattern that starts with `!` keeps the files that it names, and hides each other one. `!src/**` alone keeps the explorer, or the search, to the files under src.
   - The explorer and its filter leave out what their list hides.
   - Find in Files passes its list to git as pathspecs, and Go to File leaves out the same files.

   The window watches the tree. On Windows the system tells of each change at once. Elsewhere the app reads the tree's files each two seconds.
   - A file or folder made, moved or taken out outside the window shows in the explorer within a second.
   - A tab with no changes of its own takes its file's new text as one change that undo takes back.
   - A tab with changes keeps them, while the status bar says that the file changed.
   - The app reads git's marks again when its index, HEAD, or a file that it tracks changes.
   - The watch leaves out what its own list hides.
4. **Search in a set of files.** Preferences, under Files, keeps sets of files by name.
   - A name ends in `:` on a line of its own.
   - Under it are the patterns that name the set's files. One that starts with `!` takes files out.

   While any set has a name, the Search pane offers the whole tree, or each set, under its field. The app keeps the chosen one for the next start. A search in a set passes git the set's patterns as pathspecs, with the search's own patterns as well.
5. **Breadcrumbs that go somewhere.** A press on a folder's crumb, or the file's, opens a list over the status bar. It lists the files and folders in the folder that holds it, with it chosen.
   - A file in the list opens at a press.
   - A folder opens its own list beside it, as many levels down as the reader goes. The app reads each folder only as it opens.
   - A press on a symbol's crumb lists the symbols beside it. The editor goes to the chosen one.
6. **The app's own files in one place.** These are in orior's own folder, laid out as the README's "orior's own folder" says:
   - its settings, themes, plugins and stylesheet;
   - the added toolchains, and its kept state;
   - the text of each tab with unsaved changes;
   - Local History, and the repositories that it clones.

   The window writes each entry there a moment after it changes. It reads the folder back as it starts, and that takes in an edit from while it was not open. `settings.json` and `state.json` hold each entry under its own key, as JSON. Each theme is a file in `themes/`. Each tab's unsaved changes are a file in `backups/`.

## Editing

1. **Macros.** Edit, Macros, Record Macro records what the editor's keys do, and the typed text. Each cut, copy and paste counts. It records until the reader chooses it again. The status bar says how many steps it took.
   - Play Back Last Macro plays it as many times as its first word on the command line says.
   - Retain Last Macro keeps it under a name.
   - Each kept macro shows in a list under them. The reader can play it once or many times, forget it, or press keys to bind them to it.
   - Its keys play it in the editor.

   The palette lists the kept macros, and `settings.json` keeps them. A macro that plays starts no other.
2. **A history of undo that branches.** The text's undo history is a tree of each state since it opened. Undo goes to the state before, and redo to the state that undo last left, as before. An edit after an undo starts a branch. The undone states stay in the tree beside it.

   Undo History, beside Outline and under Edit, lists the states from the first. It shows each by its time and the line that it changed. A branch sits a level in, under its parent state. The current state has a mark. A press on a row takes the text to that state. The app undoes back to the state that it shares with the current one, and redoes on to it.
3. **Jump to any place on the screen.** Go, Jump to a Place, on Ctrl+;, takes a character or two. It looks for them in the lines in sight, with case aside. It marks each place with a character of its own, the nearest to the cursor first.
   - A mark's character, typed, puts the cursor there.
   - After one typed character, no mark takes a character that follows a found place. That leaves the character free for a search of two.
   - Escape, a press, a scroll, or any other key ends it.
4. **Vim's keys.** Preferences sets Vim's keys on or off, kept in `settings.json`. The status bar shows the mode first: NORMAL, INSERT, VISUAL or VISUAL LINE. The keys of the command so far follow. Normal mode takes a count and a register before a command. It takes:
   - the motions h j k l, w b e and W B E, 0 ^ $, gg and G;
   - f F t T and ; , to a character, then %, { }, n N, and Ctrl+D and Ctrl+U;
   - the operators d c y > < on a motion, or doubled on whole lines;
   - those operators on a text object: iw aw iW aW, and i or a before a quote or a bracket;
   - x X D C Y s S J ~ r, p P, u and Ctrl+R, i a I A o O, v V, and / ? * #;
   - `.`, which does the last change again, with the text typed after it in insert mode.

   Visual and visual line mode move an end by the motions, take a text object, swap the ends with o, and act on the selection. Outside insert mode, the caret is a block over its character. Each key with Ctrl that Vim gives nothing to stays the editor's.
5. **What the editor does not draw.** View, Show Whitespace puts a faint dot over each space, and an arrow over each tab. It puts a mark after each line's end. No mark moves a character. View, Hide Comments, on Ctrl+Alt+/, stops the draw of comments, by the language's own comment marks. It takes the lines with only a comment out of sight, as a fold does. The same keys show them again. `settings.json` keeps both.
6. **Folds that keep the close.** A folded block takes in the line after it where that line holds close brackets alone. Commas and semicolons after them count. The line must sit at the depth of the block's open line. The fold draws them after its mark on its first line: `function one() {⋯}`, `const list = [⋯];`.
   - A line that closes the block and opens another, as `} else {`, stays a line of its own.
   - So does the close of an outer block.
   - A cursor move to a fold's close line opens the fold.
7. **Print.** File, Print sends the open file, or the selected lines, to the system's print dialog.
   - Each line goes with its number, and a long line goes on under itself.
   - The tokens print in the light scheme's colors on white paper, whatever the window's scheme.
   - The file's path is the page's title.
8. **Colors from the text.** A file with color codes in it opens in the colors and weight that its codes set. A log or a run's output keeps such codes. The app takes the codes out of the text, and carries a color on from one line to the next. It reads them as the terminal reads them:
   - the sixteen colors, the 256, and any color as red, green and blue;
   - bold, dim, italic, underlined and struck through.

   The tab is read-only while it shows its colors. Its lock gives back the text with its codes as written, for an edit.
9. **Columns past the end of a line.** With View, Cursor Past Line Ends on, kept in `settings.json`:
   - Right goes on past a line's end, and a press past it puts the cursor at the press;
   - Up and Down keep a cursor's column over short lines;
   - Backspace there steps back a column;
   - the status bar counts the columns past the end.

   A press with Alt down that then moves selects a column, as Alt with Shift does. Whatever the setting, the cursors that it puts on short lines sit in the same column past their ends. Text typed or pasted at a cursor past its line's end first fills the line out to it with spaces.
10. **Indent by file.** A file opens with the indent read from its own lines. Then come the settings of the `.editorconfig` files over it.
   - The nearer is over the farther, up to one that says `root = true`.
   - The app reads each section's pattern as EditorConfig reads it.
   - Over both comes a mode line among its first or last five lines.
   - That is a line as Vim (`vim: set sw=2 et:`) or Emacs (`-*- indent-tabs-mode: nil; tab-width: 4 -*-`) writes it.

   The status bar shows the file's indent.

## Version control

1. **Branches.** A Git menu holds Commit, Push, Pull, Branches and New Branch. Branches, or a press on the branch in the top bar, lists each local branch, then each remote one. The newest commit comes first, and the open one has a check. Each opens a list of its own:
   - Switch: a remote branch becomes a local one that follows it;
   - Merge into the open branch;
   - Rebase the open branch onto it;
   - for a local branch, Rename and Delete. A branch with commits that no other holds goes only after a yes.

   New Branch makes a branch from the open one, and goes on it. What git says shows on the status bar, in its own words where it refuses. The app reads the tree's changes again after.
2. **Conflicts.** A file that a merge left in conflict opens from Git, Resolve Conflicts. It also opens from its row in the Commit window. It opens in a window of three panes over the editor:
   - the open branch's text on the left;
   - the result in the middle;
   - the text that the merge brought in on the right.

   Each stretch that the three share sits level across them, and each side has git's name for it. Each conflict takes its lines in the middle from Yours, from Theirs, or from Both, one after the other. Or the reader writes them by hand in Edit. Its open result has stripes until then.

   Once none stays open, Mark Resolved writes the result, and stages the file as resolved. An open tab of it gets the result. F7 and Shift+F7 step from conflict to conflict.
3. **Part of a file in a commit.** A changed or new file's arrow in the Commit window opens its changes under it.
   - Each change has a box of its own, and so does each line taken out or added.
   - The file's own box is half filled while the commit takes part of it.

   The commit takes only the lines of the file with checked boxes. It comes from an index of its own, and so nothing else staged goes with it. The lines left out stay as changes of the file, for a later commit. The app refuses a file that changed after the reader opened its changes, until the reader opens them again.
4. **Compare.** A revision in the Timeline opens beside the file as it is, or beside another revision from its own list. The older is on the left.
   - Select for Compare on one file in the explorer, and Compare with it on another, put the two side by side.
   - Compare with Clipboard in the Edit menu puts the clipboard beside the open file.
   - A box over the changes sets aside changes to white space, which then show as the same. The app keeps the choice.
5. **The commit graph.** The Git pane draws each branch's commits as a graph, the newest first.
   - Each sits in its column, with a line to its parents. A merge's dot is hollow.
   - Each shows the branches and tags at it, its subject and its date.

   A press on a commit, or Right, opens the files that it changed under it. A press on one of those sets the file as the commit left it, beside the file as the commit before it left it. The bar names the commit's author.

   The field over the graph searches the whole history by subject, id or branch. Git, Authors puts each commit's author beside it and in the search. It is off until the reader turns it on. The app's Rust side lays out the graph, two thousand commits at most.
6. **Line history.** Git, Line History puts a column in the gutter beside the line numbers. It shows the date of the commit that last changed each line, and its author where Git, Authors is on. The mark sits on the first line of each run of lines from one commit. The commit's id and subject show under the pointer.

   It reads the text as the editor holds it.
   - A typed line, not yet committed, has no mark. The lines after it keep theirs.
   - The app reads the column again as the text, or the file's last commit, changes.
   - A press on a line's mark sets the file as that commit left it, beside the file as the commit before it left it.
7. **Stash and cherry-pick.** Git, Stash Changes puts each change aside under a message, with new files. Git, Stashes lists each stash, the newest first, to apply and keep, pop, or drop.

   Git, Cherry-Pick lists the commits of other branches that the open branch does not hold, with merges aside. It applies the chosen one as a commit of its own. It leaves out a commit already applied under another id. It knows it by its author, its author's time, and its message. A commit's menu in the Git pane cherry-picks it too. Where a change does not fit, its files stay in conflict for Resolve Conflicts, and a commit after that finishes it.
8. **More than one repository in a tree.** The app finds a tree's repositories under it. They are the one that holds it, and each folder up to four deep that holds one of its own.
   - The Commit window lists each one's changed files under a row with its name, its branch, and the count of files that differ.
   - A commit goes to each repository that holds a file taken, and Commit and Push pushes each.
   - The branch on the status bar is the open repository's, the one that holds the file on screen, with its name.
   - The Git menu's branches, stashes, cherry-pick, pull and push act on that repository.
   - The Git pane chooses whose graph it shows.

   The app reads a file's last commit, Timeline, Line History and roll back from the repository that holds the file.
9. **Compare by structure.** The changes view's Compare by structure box compares two texts by their tokens, in the app's Rust side. The tokens are names, numbers, strings and signs. The app keeps the choice. A line whose tokens did not change has a new shape, and not a change:
   - a call spread over lines, or a line with a new indent, reads as layout;
   - a line taken out in one place and put in at another, with the same tokens, is a move;
   - the lines beside a moved line go with it;
   - a name changed to one other name at each change is a rename;
   - each other token taken out or put in gets a mark where it is.

   The bar's second line says what changed its name, in how many places, and how many lines moved and took a new shape.
10. **Review comments.** A press on a right line's number in a file's changes leaves a comment on that line, under its row. It leaves it as a pull request's review does. Ctrl+Enter or Comment keeps it, and Escape drops it.
   - The tree keeps each comment by the file's path, the line's number and the line's text.
   - As the file moves on, the comment sits at the line with that text that is nearest its number.
   - It shows dashed where no line holds it.
   - Its buttons resolve it, open it again, and delete it.

   The Review pane of the Commit group lists each comment under its file, open ones first, with each file's count of them. A press opens the file at the comment's line. Its menu shows the file's changes, or resolves, deletes or copies it.

## Testing

1. **A test runner.** The Tests window on the tool strip, and Run, Run All Tests, run the tree's Python tests with pytest. Where the tree's Python has no pytest, they use unittest. They list the tests in a tree of their own, by file and by test.
   - Each gets a mark, passed, failed, skipped or running, as its run says.
   - A failure's message shows under it, and each test's time beside it.
   - A failed test opens at the line of its failure, and any other at its own line.
   - Run Failed runs the failed tests again, in one press.

   Run, Find Tests and `orior run tests` list them as the app finds them.
2. **Tests from the gutter.** A mark beside each test in the editor, in the color of its last result, opens its menu. The reader can run it, run it with coverage, or debug it. A debug runs it in pytest under debugpy, with the breakpoints set.
3. **Coverage.** A run with coverage runs pytest under orior's shim. It starts from Run, Run All Tests with Coverage, or a test's own menu. The shim marks each line of the tree's files that runs, by `sys.monitoring`. Where Python has no `sys.monitoring`, it uses `sys.settrace`. The gutter marks each line that ran, and each that could run and did not. The Tests window lists each file's share of its lines that ran, under the run's whole share.
4. **Tests in parallel.** A run spreads its files over the machine's cores, with a process of pytest to each share.
   - The files with the most tests go first, each to the share that holds the fewest.
   - Each test's result comes in as its process prints it.
   - Each failure's details come as its process ends.

   Run, Run Tests in Parallel, or the window's Parallel, keeps a run to one process where it is off.

## Debugging

1. **Breakpoints with conditions.** A press with the other button on the gutter's breakpoint strip opens the breakpoint's menu. It holds Add or Edit Breakpoint, Add Message Breakpoint and Remove Breakpoint. Its sheet sets:
   - the expression that must hold for a stop;
   - the count of hits at which it stops;
   - the message that it writes to the console in place of a stop. `{name}` in the message writes the value of `name`.

   The gutter draws a breakpoint with a condition or a count with a bar across it. It draws one that writes a message as a diamond.
2. **Stop on exceptions.** The debug bar's Exceptions lists the exceptions that the session's debugger can stop on, by its own names. Python's raised and uncaught are among them. The reader sets each on or off as the session runs, and the app keeps it for its language. By default, a Python session stops where nothing catches an exception. A stop on an exception gives its type and its message, and writes its stack to the console. Continue carries on past it.
3. **Values under the pointer.** While a program stops, the pointer at rest on a name in the editor shows its value. It shows it in the chosen frame. It shows it as a tree that opens a level at a time, where the value holds more.
4. **Breakpoints and watches kept.** Run, Export Breakpoints writes the tree's breakpoints and the watches to a chosen file. The breakpoints keep their conditions, counts and messages. Run, Import Breakpoints takes them in beside the tree's own. A variable's menu keeps its value as it is, three levels deep. Compare with Retained sets a kept value beside the same value read now, field by field. Each field that differs gets a mark and a count.
5. **Attach.** Run, Attach to Process lists the machine's processes, read from the system's own list in milliseconds. It shows each by its name and its start line. It debugs the chosen one in its language.

   Run, Attach to Address reaches a Python program that debugpy runs, with a listener at a host and a port. One example is a program in a container, with its port published. The folder of its files there counts as the tree. An attached program runs on when its session ends, and the reader can attach to it again.
6. **Two programs at once.** More than one session runs at once, each with its own threads, frames and variables. The debug bar's chooser picks the session that the steps act on. A stop in any session chooses it. A process that a Python program starts gets its debug with it, with the breakpoints set. A stop of a session stops the sessions that it started.
7. **Steps through the tree's own code.** Run, Stepping sets for each tree:
   - whether a step keeps to the tree's own code;
   - the modules, paths and functions that a step passes over, by debugpy's rules for Python, and lldb's patterns for C and Rust;
   - the patterns of the frames that a stop hides.

   A note under the frames counts those hidden.
8. **Memory and machine code.** A variable's menu shows its memory, sixteen bytes a row as hex and as text, with pages on and back. Run, Show Memory reads it at any address. A frame's menu shows a Python frame's bytecode, by `dis`. For a native frame, it shows the instructions about its stop, with a mark on the line's own.

   Stop When It Changes, on a variable's menu, and Run, Stop When Memory Changes stop the program where the bytes change. On Windows, lldb-dap ends at a watchpoint's stop. There the watchpoint is lldb's own, and a script of orior's stops the program at its next instruction.
9. **Across languages.** Run, Debug File with Its C starts the Python file under debugpy, stopped before its first line. It attaches lldb to the same process, as a session of its own beside it. It then lets the program run. Breakpoints in the tree's C, C++ and Cython files stop it in the native session.

   Step Into on a Python line that calls the tree's own native code stops at its first line that runs. It sets a one-stop breakpoint on each line of the tree's files in the modules that the process loaded. A Cython file's lines are among them, by the `#line` that its C names them with. Step Out of the C that the Python called comes back to the Python at its next line.
10. **Back in time.** Run, Record and Debug File runs the Python file under orior's recorder. The recorder keeps each line of the tree's own code that runs. It keeps the values of its frame's names. It uses `sys.monitoring`, or `sys.settrace` where Python has none. Once the run ends, an adapter in orior itself steps through the record:
   - Continue, Step Over, Into and Out go forward.
   - Step Back and Run Backward go back, to the frame's line before, or the last breakpoint.
   - A variable's menu lists the values that the name took through the run, each with the line that gave it.
   - A press on one goes to that line as it ran.

## Layout

1. **Groups of tabs.** Each side of a split holds tabs of its own, with any file in either side or both. A file in both shows the same text, with its own selections, folds and place on each side.
   - A file opened from the tree, Go to File or anywhere else opens on the side of the last press.
   - Save, Format, Run File, Close and Debug act on that side's file.
   - View, Move to Next Split, Ctrl+Alt+Right, carries the file on screen to the other side. It makes a split where there is none.
   - Open in Next Split, from the menus, a tab's menu or the tree's, opens a file there.

   Unsplit takes the split's files back to the first side. A close of the split's last tab closes it. The split comes back with its tabs as the tree opens again.
2. **Tool windows anywhere.** Debug and Terminal dock at the left, the right or the foot of the work. The explorer, the definitions and the jobs dock at the left, the right or the foot of their view.
   - A drag of the window's icon on the strip onto the lit side docks it there.
   - The icon's menu, or View, Tool Windows, does the same.
   - A sash on each window's inner edge drags its width, or at the foot its height. The app keeps each side's size for each window.

   View, Open Tool Window in a Window opens the terminal, the explorer or the jobs alone, in a window of its own. The terminal gets a shell of its own. A file opened from the explorer there opens in its source window. An icon's menu takes it off the strip, with its window closed, until Tool Windows brings it back.
3. **More than one window.** Each window is a program of its own on one tree, with its own tabs, terminals, servers and debugger.
   - File, New Window opens another on the same tree. Open Folder in New Window opens one on another tree.
   - A tab dragged out of the window, or its menu's Open in New Window, opens its file in a new window. It takes its unsaved changes, and leaves this one.
   - View, Move Window to Next Display moves the window to the next of the machine's displays. It fills the screen there if it did here.
4. **Terminals side by side.** The terminal panel holds a shell in each tab of its strip, each named by its folder.
   - Terminal, New Terminal, Ctrl+Shift+`, opens another.
   - Split Terminal, Ctrl+Shift+5, shows two side by side. The keys go to the one of the last press, with a mark at its top.
   - A tab's × ends its shell, and closes it.

   Each shell's folder and last lines, the tab on screen and the one beside it come back with the window. Text typed into a shell as it starts, or a line run in it, waits until the shell's prompt is up.
5. **Tabs down the side.** View, Tabs Down the Side sets the first side's tabs in a column beside the editor. They replace the row above it. A split sits beside or under the editor, as before. While the editor splits, the column narrows to each tab's mark or first letter.
   - A tab's menu puts it in a group that the reader names.
   - Each group sits under a header with its count, which folds it.
   - The header's menu gives the group a new name, lets its tabs go, or closes them.
   - The groups come back with the tree.

   Go, Marked Files, Mark File, Ctrl+Shift+0, marks the file on screen, nine at most. Ctrl and its number open each. Its number shows on its tab, and the column lists the marked files first. Marked Files opens, moves or lets go of each.
6. **A status bar of the reader's.** The reader controls each item of the status bar, and each part of the editor's line on it.
   - The bar's menu, or View, Status Bar, shows or hides it.
   - The menu's Move Left and Move Right move it, and so does a drag along the bar.
   - The app keeps the choice, and Reset the Status Bar puts it back.

   View, Hide Tool Strip Until Its Edge hides the tool strip, and the work takes its room. When the pointer reaches the window's left edge, the strip slides out over the work. It slides back a moment after the pointer leaves it.
7. **Menus and a toolbar of the reader's.** File, Menus and Toolbar opens menus.json in orior's own folder. Where it does not exist, the app makes it, with a note on its parts. The window reads it again each time it comes back to the front.
   - Each item names a command, under the reader's label where it gives one. Or it is a line, or a list under a label of its own.
   - An item that names no command draws, and nobody can choose it.
   - A menu with the name of one of orior's sits in its place. The others come before Help.
   - `hide` takes orior's away by name. Each command keeps its keys.

   The toolbar's items lay out a row of buttons under the menus. Each has the icon that it names, or its label's first character. View, Toolbar shows or hides them. The status bar says so for a menus.json that is no JSON, and orior's menus stay.
8. **More than one tree in a window.** File, Add Folder to Window mounts a folder from another place beside the tree. Add File to Window mounts a single file. Each has its own name, and its own place in the explorer after the tree's own. The app mounts a file opened from outside the tree on its own.
   - Its files open, save, and reach the language servers, the debugger and runs as the tree's do.
   - The mounts come back with the tree.
   - A mount's menu takes it out of the window, with its tabs.

   File, Open, Workspace opens a .code-workspace file as such a window. The first of its folders is the tree, and the rest mount beside it.
9. **Focus that follows the pointer.** View, Focus Follows the Pointer, kept, gives the keys to the part under the pointer. It does so once the pointer rests on it a moment. The part can be the editor or the terminal's shell. It can also be a row of the explorer's, the jobs' or the debugger's lists. The keys stay where they are:
   - while a menu, a sheet or Go to File is open;
   - while the reader types in a field;
   - while a button of the pointer is down.
10. **The system's title bar.** View, System Title Bar draws the window with the system's own title bar and controls. The bar's own controls hide, and the system's bar moves the window. settings.json keeps the choice. The window reads it as it opens, before it shows.

## Running and measuring

1. **A profiler.** Run, Profile File runs the Python file on screen under a profiler, and opens the Profile panel.
   - A flame graph of the run's time by function grows as the run goes.
   - Memory shows the process's own memory as it grew, by the functions that ran then.
   - The program runs at its own speed under it.

   A bar's width is its share. The pointer at rest on it says its function, the function's place, its share, and its time or memory. A press opens the function there. Its menu zooms the graph to it, out again, or back to the whole run. Output holds the program's own lines.

   Profile File on Another Machine… runs it on a machine reached by ssh, named as user@host:folder, by the same path there. Stop Profiling ends a run.
2. **Runs on another machine.** File, Open, Folder on Another Machine… opens a window on a tree at an address:
   - user@host:folder over ssh, with its keys and agent as its way in;
   - docker:container:folder in a running container;
   - wsl:distribution:folder in WSL.

   File, Open in Dev Container brings up the tree's own container, as its .devcontainer/devcontainer.json describes it. It builds it from its image, its Dockerfile or its Compose service, with its environment, mounts, run arguments and commands. It finds it again the next time, and opens the tree in it.

   The app sends the machine its own server, built with Rust's target for a Linux machine. The editor, the explorer, the terminal's shells, the jobs and the debugger work there. A file saved in a container is the tree's own file, through the mount.

   The status bar names the machine, and the state of the link to it. A link that drops comes back, and each open tab goes to its server there again. A run that was in progress when it dropped goes on there. The app reads it again from its first line.
3. **Containers.** View, Containers opens a window of the machine's containers.
   - Docker lists each container under its Compose project and service, with its state.
   - Kubernetes lists each pod of the cluster that kubectl names, under its namespace. It shows how many of its containers are ready.
   - The app reads each list again each few seconds while the window shows. A list that it cannot read says why.

   A press on a row reads its last 500 lines of logs beside the list. A pod's menu reads each of its containers' logs. A container's menu can:
   - start, stop or restart it;
   - run a command in it, with the output beside the list;
   - open a terminal in it;
   - open a folder of it in a window of its own, where the editor, the jobs and the debugger work in it.

   A pod's menu opens a terminal in it.
4. **Executables.** Any folder opens as a tree. Each program that its build scripts make is a job of the executable group. The build's own tool builds it, and its lines are the job's output. The programs are:
   - Cargo's binaries, and the executables of a CMake or a Meson project;
   - Go's main packages, .NET's programs, and the executables of a build.zig;
   - the program that a PyInstaller spec freezes;
   - a package.json's bin, built by Node's own single executable, Bun or Deno.

   Where Node is older than 25.5, the app adds the blob to a copy of Node itself. A build's end names the file that it made. From there the reader can:
   - run it in the terminal;
   - build and run it again in the job, as orior runs it, or as the system runs a program opened on its own;
   - copy beside it the libraries that it loads through a PATH, or copy its path.

   The end says each of these, with what sets it right:
   - each library that the program loads from outside its own folder and the system's, and one found nowhere;
   - Visual Studio's debug runtime, and the Visual C++ Redistributable;
   - a Linux program's run paths of the build machine, and the newest glibc that it asks for;
   - a .NET program's runtime that a program opened on its own does not find;
   - each module that a frozen Python program lacks.

   A run says its time to its first line, and a Windows code that means a DLL did not load.
   - Go and Rust build for another system and processor, with zig cc for their C, and rust-lld for Rust's musl targets.
   - .NET publishes one self-contained file, and Meson sets up Visual Studio's environment itself.
   - The app signs a program with the certificate that settings.json names.
   - The tree's own tools come first on the PATH. A run takes the chosen folder and the tree's .env.
   - The app compares each build of a commit with its last build, byte for byte.
   - It sets the commit's time as SOURCE_DATE_EPOCH, and maps the tree's folder out of release builds.
5. **Deployments.** A build's files go to the places that a tree names in deploy.json, to several at once. Each deployment is a job of Build that previews, sends or rolls back. A place is a machine that orior reaches:
   - over ssh, with the keys that the system's agent holds;
   - in a container, or in WSL;
   - or a folder on this machine.

   The preview lists:
   - each file that goes, and where;
   - each file left out, with the pattern that leaves it out;
   - a file changed at a place after the last send, with its differences, to keep or to replace;
   - each file that a place holds and the tree no longer does, to keep or to delete.

   The files go as a tar stream. It keeps each file's bytes, line ends and all, and the mode that git's index gives it. A machine takes each deployment as a new release beside the one that it runs, with the files that it keeps carried into it.

   Each machine turns to the new release only once all of them hold it. A place that fails leaves each on its old release. Each machine keeps its last releases, and Roll Back turns each one to the release before. The app keeps no key and no password. A machine that asks for a password learns how a key reaches it.
6. **The build window.** When we build something, the window switches to our build window. By default it shows a verbose trace of each step. The developer stays connected to the toolchain flow, after the setup of its concept.

   A build started from anywhere shows in the run view. The view chooses its job, and its run is in the job's console. That is a build script of the tree's, or an executable's build.

   Each build's trace is verbose where its form allows, and quiet where the reader chooses.
   - A build script runs with SHELLOPTS=xtrace. Bash says each command as it runs it, and gives the option to each script that the build runs.
   - Each executable's build tool runs with its own verbose words:
     - cargo -vv, CMake --log-level=VERBOSE and --verbose, Meson --verbose;
     - go -v -x, dotnet -v detailed, zig --verbose;
     - PyInstaller --log-level DEBUG and deno --log-level=debug.
   - A build that shows a bar and a count, and hides the commands that it runs. Here, each command shows in the build window as the toolchain runs it, until the reader asks for quiet.

## Notebooks

1. **Notebooks.** A Jupyter notebook opens as cells, and so does a script of `# %%` cells. Each opens as its text again from its tab's menu.
   - A code cell runs on its own on the notebook's kernel, and Shift+Enter goes on to the next.
   - Its output shows under it: printed lines, values, images, Markdown, and HTML in a frame of its own with no reach into the window.
   - An output of more than 200 lines shows its first and last 40, with the whole a press away.
   - A Markdown cell shows as it reads.

   The kernels are those whose specs Jupyter keeps, and each Python that orior finds, the tree's environment first. The list shows a Python with no ipykernel with the line that installs it. A press runs that line in the terminal.

   Each cell shows when it ran, in the kernel's order. A cell whose output depends on a cell changed, run again or deleted since gets an out-of-date mark. The mark names those cells.
   - Run All, Restart and Run All, Interrupt, Restart and Stop are each one press.
   - Stop ends the kernel's process where the kernel does not answer.
   - Check from the Top runs each code cell from the first in a kernel of its own, and says the first that fails.

   A line `name = value  #@param` draws a field, a list or a slider, as Colab writes it. A map beside the cells shows each as a block, colored by its type and its state.

   Debug, from a Python cell's menu, stops the cell at the breakpoints in its gutter, or at its first line where it has none. Its variables show in the Debug window. The debugger lets go of the kernel once the cell runs.

   A notebook saves as Jupyter writes it.
   - Its diff shows its cells' sources and outputs, with its run counts, ids and metadata aside.
   - A commit can leave its outputs and run counts out, while its file keeps them.
   - A merge in conflict resolves cell by cell. A cell that one side changed comes from that side. A cell that both sides changed shows from both, for the reader to take one.
