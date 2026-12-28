# Orior

Orior is a research project with three parts: an IDE, a source-to-source compiler (the transpiler),
and a data analysis engine. The IDE is in C. The transpiler and the engine are in C, CUDA and C++.

![The Edit view with a coherence file open, the bridge beside it and the terminal under it](ui/docs/img/window.png)

## The IDE

The IDE has two programs.

- **impero** ([`ui/cli/`](ui/cli)), the program `imp`, is a command-line IDE. It also runs behind the
  window. It holds all commands, all state and all memory. It runs on Windows, macOS, Linux and other
  POSIX systems, on x86-64 and on AArch64.
- **tabvla** ([`ui/gui/src/`](ui/gui/src)), the program `tab`, is the window. It is native C on each
  system: Win32 on Windows, X11 on Linux and AppKit on macOS. Each of its menu items runs an impero
  command.

The editor parses a file once, and parses it again only after the file changes.

## The transpiler

The transpiler translates source code from one language to another. It needs impero.

- **Languages as tables.** A grammar table in [`src/lng/`](src/lng) defines each language, as a TSV
  file. The Lean 4 files in [`theory/lng/`](theory/lng) check the tables and the translation, and
  [Atlas](theory/theory/atlas) explains the method.
- **g and gsm.** These are the two languages of the project: g, a high-level language, and gsm, an
  assembly language. Their tables are [`src/lng/gnascor_hol_lng.tsv`](src/lng/gnascor_hol_lng.tsv)
  and [`src/lng/gnascor_asm_lng.tsv`](src/lng/gnascor_asm_lng.tsv).
- **Targets.** The transpiler writes SASS, the machine code of NVIDIA GPUs, for each architecture.
  It also writes VHDL, which Yosys and GHDL check.
- **Unknown targets.** An implementation of Angluin's L\* algorithm learns how a target
  behaves when it has no documentation.
- **A container for vendor code** ([`src/cu/transpiler/vendor_bin_layouts/`](src/cu/transpiler/vendor_bin_layouts)).
  It holds machine code at run time.
- **Code signatures.** A BLAKE3 hash of each line of code goes into a Merkle DAG. A seal can tie the
  vendor container to the code under the DAG's root, as measured boot does. Any tool that reads a
  TSV of BLAKE3 hashes can check the signature file.

[gnascor](docs/gnascor.md) describes g, gsm and the query protocol.

## The engine

The engine finds structure in data with a permutation test. It counts what is in the data, shuffles
the order, and measures what the shuffle destroys. It uses exact integer arithmetic, and it does not
train a model.

- **Search**: the [sift](docs/sift.md), the [permutation test](docs/method.md), and shift agreement.
- **Compression.** The engine removes noise of known types that it can reproduce exactly, such as pink,
  Poisson, photon and Johnson–Nyquist noise. The catalog of noise categories in
  [`includes/compute/instrument/noise_catalog/`](https://github.com/dstroy0/arto/tree/main/includes/compute/instrument/noise_catalog) holds 38 of them, and a Lean project checks it.
  **Arto** ([`ui/arto/`](https://github.com/dstroy0/arto/tree/main/ui/arto)) compresses a file or a store into its crystal, on the host or on the
  GPU, inside the memory that `-M` gives it. On Linux, `arto -F` mounts crystals as a folder, read
  only, through FUSE. See [arto](docs/arto.md) and [Compression](theory/workbooks/compression).
- **Error detection and correction** ([`includes/codecs/obsignatio/`](https://github.com/dstroy0/base/tree/main/includes/codecs/obsignatio), and its device kernels in
  [`includes/codecs/obsignatio/`](https://github.com/dstroy0/base/tree/main/includes/codecs/obsignatio)).
  A BLAKE3 hash of each line of a file goes into a Merkle DAG. A flipped bit shows as one line with a
  bad hash, and the engine repairs that line.
- **Data larger than memory.** Data that does not fit in memory stays on disk, and the engine reads it
  through a window.
- **Jobs.** The scheduler, tessera, runs the GPU kernels that the engine generates. Each kernel
  answers one question, and runs in the vendor container.

## reddo2d and r2d

reddo2d ([`includes/reddo/reddo2d/`](includes/reddo/reddo2d)) is a sprite engine for 2D games. Two
text files hold a game: one for its art and one for its logic. The two touch only through the names
of the regions of an atlas.

- **The skeleton.** A `.skeleton` file holds the art of one character or one scene: its bones, its
  slots, its skins, its constraints and its animations. Its words are the words of the Spine JSON
  format. [The skeleton](includes/reddo/reddo2d/skeleton_format.md) gives each statement.
- **The game.** A `.game` file holds the logic of one game: its objects, their variables and their
  events. Its words are the words of GameMaker, and its maps are the maps of Tiled.
  [The game](includes/reddo/reddo2d/game_format.md) gives each statement.
- **Physics** ([`includes/reddo/physics/`](includes/reddo/physics)). One fixed step moves the pose of
  a skeleton and the world of a game. The world moves in 16.16 fixed point. Thus the same inputs give
  the same places on each run. A ragdoll is points that joints link, and a joint can have limits.
- **The game compositor** ([`ui/reddo2d/`](ui/reddo2d)),
  the program `reddo2d`, plays a `.game` in a window of its own. It records the inputs of a play,
  and it plays a record again.

r2d ([`ui/r2d/`](ui/r2d)) is the editor of skeletons and games, a separate program with a window of its own.
When tabvla starts r2d on the file of a tab, r2d runs alone. It reads and saves the file, and it
keeps its own undo. Its commands are in its own catalog,
[`ui/r2d/commands.json`](ui/r2d/commands.json). Each command runs from the menu, from its keyboard
shortcut, and from impero as `imp r2d <command>`, which reaches r2d over IPC.

r2d has the chrome of tabvla: the lattice, the glass, the bar, the controls and the claim. The strip
down the left holds its tools: Setup, Animate, Dopesheet, Graph and Play. The status bar shows the
state of the editor.

The toolbar under the menus has Play, Pause and Step, as in the Unity editor. Their keys are Ctrl+P,
Ctrl+Shift+P and Ctrl+Alt+P. On a `.game` file, Play runs the game in the editor. Play again
ends it, and the world begins again. On a skeleton, they move its animation.

The middle has the tabs Scene (Ctrl+1) and Game (Ctrl+2). The Scene has the handles. The Game shows the
frame as the player sees it. Play shows the Game and gives it the keys, and the end of the play shows the
Scene again. A press outside the frame takes the keys back to the editor.

On a `.game` file, r2d shows the room as the game draws it. A press selects an instance or a light, and
its handles move it. The Hierarchy at the left shows the room with its layers, its lights and its instances,
and a press on a row selects it. An arrow opens or closes a row, and with Alt each row under it too.

The Inspector at the right shows a section for each statement of the selection, with its keys. A press on
the head of a section closes or opens it. Enter writes a key into the text.

**File > New Project** (Ctrl+N) makes a skeleton with a root bone, and **Open Project** (Ctrl+O) opens a
skeleton or a game. **Recent** lists the last ten. **Save As** (Ctrl+Shift+S) goes on in another file. A window that closes with unsaved
changes asks first.

The Project stands at the foot, as in the Unity editor, with the folders and the files of the tree. A
double press on a `.game` or a `.skeleton` opens it in a window of r2d, and another file opens in tabvla.
**Window > Project** (Ctrl+5) shows it.

The Console stands beside it. Each file that r2d cannot read adds a row with the
file, the line and the reason. The same row again raises its count, and Clear takes all rows out. For a
skeleton in animate mode, the foot has the tab Animation too. **Window > Console** (Ctrl+Shift+C) shows it.

The menu Help opens the keyboard shortcuts, the page of a new issue and the release notes. Its About puts the
version of r2d into the Console.

The menus GameObject and Component are those of the Unity editor. GameObject puts a new instance at the
middle of the view: an empty one, or one with a freeform, a sprite or a spot light. Its Global Light 2D adds
a global light. Component adds a Light 2D, a Shadow Caster 2D or a Composite Shadow Caster 2D to the object
of the selected instance. One undo takes each back.

The command `imp r2d r2d-batching` shows the light batches of the frame in place of the keys. A batch is a
run of layers with the same lamps and the same casters. A press on a lamp shows its tiles and its edges.

The command `imp r2d r2d-profiler` shows the 2D profiler in place of the keys, and the game plays. Each row
gives the last value and the greatest value. The first rows are the times of the frame, its physics, its
gather, and the planes, field, color and volume of its light. The next rows count the lamps, the edges and
the commands. The last rows count the sprites, the atlases, the tilemaps, and the normal, light and shadow
textures. A press on a row puts it into the chart at the foot of the frame.

### Spine import

r2d imports Spine skeleton data from its JSON export (`.json`) or its binary export (`.skel`), versions
3.5 to 4.3. Run **Assets > Import Spine Skeleton** (Ctrl+Alt+I), or `imp r2d import-spine <json|skel>...`
with r2d open, and the path of each file from the project root. A file that does not import does not
stop the next one. For each file, the import:

1. Converts the bones, slots, skins, constraints, attachments and animations to a `.skeleton` file
   beside the export, with the same base name.
2. Unpacks the texture atlas into one PNG per region, in the images folder that the skeleton data
   names. The atlas is the `.atlas` file with the base name of the export, else the one `.atlas` file
   in its folder. Rotated regions turn back, stripped whitespace comes back as transparent pixels,
   and pages with premultiplied alpha convert to straight alpha. A region or a page that does not
   unpack does not stop the others, and each gives its own error.

   With more `.atlas` files, each gives the regions that the skeleton uses. A page with straight
   alpha goes before one with premultiplied alpha. Where the export names no images folder, the PNGs
   go into `images/` beside it, and the skeleton names that folder. The same goes for a folder on a
   drive, such as `C:/art/`.

   Each PNG stays in the images folder. A `..` in the name of a region, a drive or a `\` becomes its
   percent escape, such as `%2e%2e`.
3. Writes a digest of each file into `<name>.import` beside the export.

Then r2d opens the first new skeleton.

A second import writes over the files of the first one. A file that you changed stays, and the new
file goes beside it, such as `hero.new.skeleton` or `arm.new.png`. A skeleton that no import wrote
stays in the same way. A PNG that no import wrote stays, with no new file beside it. An images folder
outside the folder of the export has no digests, and each PNG that is already there stays.

Spine is y-up, and a positive rotation is counterclockwise. reddo2d is y-down, and a positive
rotation is clockwise. Thus the import negates each y, each rotation and each shear, and it flips the
bend direction of each IK constraint. It drops data that only the Spine editor uses, such as the
edges of a mesh. A value that the skeleton format cannot hold stops the import of that skeleton, with
the file and the reason. The error gives the line of a JSON export, or the byte of a binary export.
The atlas unpacks all the same.

```sh
ui/r2d/build.sh                                  # r2d, into build/cli/<target>/
ui/reddo2d/build.sh  # reddo2d, into build/cli/<target>/
imp tab tab-open-as examples/reddo2d/raze.skeleton skeleton  # the skeleton in r2d, with tab open
imp r2d import-spine art/hero.json                           # a Spine JSON export into r2d
build/cli/<target>/reddo2d examples/reddo2d/demo.game          # the demo game
```

## Build

The engine needs CMake, Ninja and a C11 compiler. impero, tabvla, r2d and reddo2d need Clang, and
`llvm-rc` on Windows. On Linux the window talks to the X server directly, with no X11 library.
[Setup](docs/setup.md) has the details for the engine, and [the app page](ui/README.md#running-it)
lists the parts of impero and tabvla.

```sh
git clone --recurse-submodules https://github.com/dstroy0/orior.git && cd orior
utils/maint/engine/build_engine.sh  # the C engine: configure, build, run the graders
ui/cli/build.sh                     # impero, into build/cli/<target>/
ui/cli/build.sh window              # tabvla, into build/cli/<target>/
```

The submodules are MMgr, embedded_types, base, window, arto and tessera. On Windows, build the engine with
`utils/maint/engine/build_engine.ps1` in PowerShell, and build impero and tabvla in Git Bash.

The tests:

1. Unity unit tests for each module of impero, in [`utils/test/ui/cli/src/`](utils/test/ui/cli/src).
2. Differential tests of the hot paths across compilers (Clang, GCC, cc). They compare the IR, the
   compiler output and a Ghidra reading of the binary.
3. Binary lifting: static analysis turns a binary into flat relations.
4. Hardware in the loop: tests run on real hardware, inside an empty vendor container.

## Documentation

| page | what it covers |
| --- | --- |
| [Setup](docs/setup.md) | the dependencies, the build of the C engine, and the build of the search kernel with no build system |
| [The app](docs/app.md) | the IDE window and its command line |
| [Using it](docs/usage.md) | how to measure your own data, the six parts, and a C call to the search kernel |
| [The algorithm](docs/method.md) | the construction, the six parts, and why nothing has a bound or a tuned value |
| [The engine](docs/engine.md) | the parts and their status, the files, the compression floor and the transforms |
| [The language: gnascor](docs/gnascor.md) | the internal language, the query protocol, and the transpiler |
| [The sift](docs/sift.md) | the search kernel, what each grader answers, and the renderer |
| [arto](docs/arto.md) | the compressor: its command line, its memory, its tiles, the mount and the noise catalog |
| [Why the count is exact](docs/ENGINE_PROOF.md) | the proofs that every probe set returns the exact count |
| [What those proofs allow](docs/ENGINE_DIRECTIONS.md) | a search of an encoded corpus, a search by equality pattern, and a plan from the census alone |
| [Areas of research](docs/research.md) | the results of each subject, and every row that failed |
| [Where to start reading](docs/research_papers.md) | the twenty-seven research papers, each with what it holds |
| [The conditions of use](docs/condition_of_use.md) | language, closed material, naming a writer, the scan of a patient, systems you do not own |
| [Contributing](CONTRIBUTING.md) and [security](SECURITY.md) | how to send a change, and how to report a weakness |

## Licensing

Orior is free to use under the AGPL, always. A game for consumers takes the AGPL with the game exception, and can keep its own code closed. The exception reaches no other use. The commercial contract and the educator's license each bind the signer to each condition of use. [Licensing](docs/licensing.md) says which one governs a use.

**Author:** dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
