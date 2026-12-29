# The engine

**Purpose:** how to use the engine. That is its calls and errors, one body on one lattice, and n bodies across
frames. It is also the record machine with its programs and its config, and the daemon that shares a device among
processes. Each name, limit and file below comes from this tree. The file table and the text from "The exact integer" on are orior's: its
commands and its `src/`, `utils/maint/`, `docs/` and `build/` paths are in orior's tree.

**Scope:** `engine/`. What calls the engine lives outside it, and this file names such a caller only where the engine
itself depends on it.

## The six steps

| step | from → to | what happens |
|---|---|---|
| 1 ingest | a source → lanes | read any source format into 16-bit lanes in key order, with its side bytes |
| 2 seal | lanes → signa | the dimensional Merkle DAG over rows, planes, volumes and lanes, and the witness against the source |
| 3 lift | lanes ↔ crystal | the tower lifts the lattice into the stored stream, and lowers it back exactly |
| 4 measure | lattice → fields | the residual, the moments, the entropy windows |
| 5 partition | fields → bodies | the component tree and its cut into bodies |
| 6 relate | bodies × frames → links | overlap, matching, motion, division, the links between frames |

## Where things live

A module's place depends on whether its request carries a body count. The folders below `nbody/` never see a body.
The engine's folders are under `cu/engine/`, with the device code of each in the same folder:

- `analysis/` holds the measures of the lattice itself. They are the tower, the residual, the period, compression,
  the entropy history, shift agreement, the noise detector and the rest. It also holds the keymath, key_schedule and
  cycle machine of the record compiler.
- `runtime/` holds the scheduler and the radix keys. `deps/base/includes/codecs/obsignatio/` holds the seal, and
  `deps/tessera/includes/compute/tessera/` tessera, the one daemon per device that admits every process's device jobs
  ([deps/tessera/includes/compute/tessera/README.md](https://github.com/dstroy0/tessera/blob/main/includes/compute/tessera/README.md)).
- `nbody/` holds over n ≥ 1 bodies, and n = 1 is its base case. There is no single-body folder, because one body
  is the case n = 1 instead of a separate machine.
- `prg_sch/` holds the programs and schedules that compose the two: the cfgs and the n-body program.
  [prg_sch/README.md](cu/engine/prg_sch/README.md) is how to write a program for the machine. The tracker's run programs and
  its answer key are cell tracking's own, in `examples/cell_tracking/src/` (`run_cfg`, `run_log`, `answer_key`).
- `render/` draws any step's state as a sheet or a volume.

What the engine reads, writes and computes with is outside `cu/engine/`:

- `deps/base/includes/formats/` reads and writes the source and stored formats: zarr, tiff, hdf5, nifti, nrrd, dicom, npy,
  fits and the stack, and `deps/export/includes/formats/` cfg_json. `deps/base/includes/codecs/` and
  `deps/export/includes/codecs/` hold their compressors and the CRC. krep, which
  frames every file the engine writes, and the other file types are in `deps/base/includes/file_defs/`.
- `deps/export/includes/base/exact_types/integers/` and `deps/base/includes/base/exact_types/integers/` hold exact
  arithmetic, and `deps/base/includes/base/exact_types/integerfloats/` the exact decimal and double fields.
- `LStar/src/cu/transpiler/lstar/` asks and writes down the rules it learns: the rulesets, each language's map and the
  bridge between languages, in `deps/base/includes/file_defs/table/`.
  `verto/src/cu/transpiler/vendor_bin_layouts/` is the vendors' folder: each vendor's binary layouts.
- `cu/transpiler/rmc/` reads the rulesets, on the host and the device (`target_parse.cu`, `codegen_reader.cu`).
- `sims/` holds the simulations. Each builds a lattice with a known answer, and grades a measurement against it, on
  the device, in exact integers.

`cu/engine/engine_*.cu`, `cu/engine/engine.h` and `cu/engine/engine_config.h` sit at the top. `engine_*.cu` is the entry
layer, the only file that reaches every module. `engine.h` declares its calls, and `engine_config.h` the types every
module shares.

# General use

## Building

The engine is CUDA C++ with C modules, compiled by `nvcc`. No script under `engine/` builds `engine_*.cu` itself: the
program that links the engine compiles `engine_*.cu` and the modules it reaches. The scripts here build and run parts of
it:

| script | builds and runs |
|---|---|
| `../../deps/tessera/utils/test/includes/compute/tessera/run.sh` | the tessera suite (ledger, frame, measure, job), and the daemon into the run's build directory |
| `src/sims/run.sh <sim> [-- arguments]` | one sim, its modules, the tessera client, and a daemon beside the sim. The sims are `nbody_lattice`, `knf_identity`, `noise_floor`, `noise_terms`, `period_power`, `root_universal`, `povm_state`, `ka_psi`, `chaitin_omega`, `fixed_pattern` and `classify_reject_recover`. Each prints its readings and exits 0 only when every check holds |
| `../../deps/tessera/utils/test/includes/codecs/obsignatio/run.sh` | the seal against its test vectors (`test_vectors.json`); where `nvcc` is not on the path, the seal as C++ and the host's questions alone |
| `CMakeLists.txt` | the C side only: the exact integer, the sift, the renderer, their arms and the benches. None of the CUDA engine |

The sims pick the device architecture from `nvidia-smi` (`sm_<compute capability>`, else `sm_86`), or take it from
`SIM_ARCHES`. On Windows each binary embeds `long_paths.manifest`, which lets it open paths past 260 characters.
`ENGINE_PATH_CAPACITY` is `PLATFORM_ENVIRONMENT_PATH_BYTES`, 32,768 bytes on every system.

**The tracker's modules are not here.** `bodies`, `group_objects`, `link_objects`, `relate_frames`, `run_cfg`,
`run_log` and `answer_key` include `track.h`, the tracker's header, and live beside it in the tracker's tree
(`examples/cell_tracking/src/`). Nothing under
`engine/` includes them.

## Calls and results

Every call that can fail returns `ENGINE_ERROR` (−1) on failure. On success it returns 0 or a count: the bits of a
key, the lanes swept or the bodies found. Each module has its own error of the same value (`CYCLE_ERROR`,
`MAX_TREE_ERROR`, `TESSERA_ERROR`, …).

| purpose | calls |
|---|---|
| the lattice machine | `engine_key_encode`, `engine_key_release` |
| the record machine | `engine_record_encode`, `engine_record_sweep`, `engine_record_host` |
| the residual | `engine_residual`, `engine_residual_results` |
| one frame's bodies | `engine_frame_bodies`, `engine_bodies_results`, `engine_group_voxels` |
| sources | `engine_source_find`, `engine_source_lanes`, `engine_source_samples`, `engine_source_read` |
| the set | `engine_sample_path`, `engine_set_samples`, `engine_ingest_set`, `engine_ingest_print`, `engine_iapx_prove_set`, `engine_prove_print`, `engine_iapx_head`, `engine_iapx_load`, `engine_side_release` |
| entropy | `engine_entropy_set`, `engine_entropy_cloud`, `engine_entropy_history_read`, `engine_entropy_history_release` |
| the body table | `engine_bodies_write`, `engine_bodies_read`, `engine_bodies_release` |
| a truth graph | `engine_geff_read`, `engine_geff_release` |
| paths | `engine_directories_make`, `engine_program_directory` |
| errors and helpers | `engine_error_read`, `engine_error_clear`, `engine_percent_of`, `engine_order_keys`, `engine_sort_unique` |

`iapx` in a call's name is the crystal's old suffix. The file those calls read and write is `.kcr`
(`ENTRY_CRYSTAL_SUFFIX`, `engine_*.cu`).

## Errors

A call takes an `EngineError`, either as an argument or in its request, and the caller zeroes it first. It is
**first write wins**: `engine_error_raise` fills the error only while its type is `ENGINE_ERROR_NONE`. The error
names the first thing that failed, and nothing after it overwrites that.

| field | holds |
|---|---|
| `type` | `ENGINE_ERROR_REQUEST` (1, the caller asked for something the call errors), `ENGINE_ERROR_RESOURCE` (2, memory, a CUDA call or a file failed; `status` is the CUDA status or `errno`) or `ENGINE_ERROR_LOGIC` (3, a check the engine proves did not hold, such as a rebuilt voxel that differs) |
| `module` | the `EngineModule` that raised it: engine 0, max_tree 1, flatten 2, decimal_double 3, unit_sweep 4, cycle 5, keymath 6, key_schedule 7, residual 8, grow 9, krep 10, compression 11, tower 12, entropy_history 13, zip 14, npy 15, dicom 16, obsignatio 17, tessera 18, period 19, qasm 20, noise_detector 21, cell 23 |
| `site` | the source line of the check that failed |
| `execaddr` | the return address inside the check, the code that failed |
| `evacaddr` | the address of the object the check was about, as a number (`embed_word`). The number refers to no object after that object ends |
| `imagebase` | the loaded image's base, against which both addresses resolve as offsets into the binary |
| `frames`, `frame_count` | return addresses added by `engine_error_frame` as the failure passes back out, up to `ENGINE_ERROR_FRAMES` (16) |

The set, body, entropy and frame entries also retain the first error they raise in a copy for the whole process.
`engine_error_read` returns that copy, and `engine_error_clear` empties it.

# Single body: one lattice

## Sources

`engine_source_find(source, sample, …)` looks for `<source>/<sample>` with each suffix in turn: `.ome.zarr`, `.zarr`,
`.n5`, `.ome.tiff`, `.ome.tif`, `.tiff`, `.tif`, `.hdf5`, `.h5`, `.ims`, `.npz`, `.npy`, `.nhdr`, `.nrrd`, `.nii.gz`,
`.nii`, `.hdr`, `.stack`, `.fits`, `.fit`, `.fts`. When `source` is a file, it is an archive, and the sample names a
member of it. The readers are `deps/base/includes/formats/zarr`, `zip`, `tiff`, `hdf5`, `npy`, `nrrd`, `nifti`, `dicom`, `fits` and
`stack`, and the codecs they call are `deps/base/includes/codecs/blosc`, `zstd`, `lz4`, `snappy`, `inflate`, `rice`, `plio`,
`hcompress`.

A DICOM source is a file alone, or the folder of one series in a zip, which the member names. A file with "DICM"
after its 128 bytes of preamble is DICOM before any other format. Its preamble may hold a TIFF header, and a reader
shall not decide by the preamble (PS3.10 Sect. 7.1).

In a FITS file the member is the place of a header and data unit, 0 the primary. Without one, the reader takes the
first image unit, else the first unit of data, else the first header. It reads every BITPIX: 8, 16, 32 and 64-bit
integers and 32 and 64-bit floats. A BZERO of half the range flips the sign, and any other BZERO or BSCALE leaves the
stored integers as they are. It reads a tile-compressed image too (Sect. 10.1), a binary table of tiles in Rice,
PLIO, H-compress, gzip or raw words, through `deps/base/includes/codecs/rice`, `deps/base/includes/codecs/plio`, `deps/base/includes/codecs/hcompress` and `deps/export/includes/codecs/inflate`.

Every unit of a FITS file has a lattice. Random groups are a row per group, its parameters then its elements. A
table, or any other unit of data, is its rows of bytes, and its heap stays in the side bytes. A unit of no data is
its header, rows of 80 bytes.

Bytes after the last unit that form no unit are special records (Sect. 3.5), and the side bytes keep them. The
reader refuses a file whose first unit does not read.

An element wider than two bytes goes into the lattice as planes of 16-bit words along t, the most significant
word first. A 32-bit element gives two planes and a 64-bit one four. A signed element shifts its top plane alone by
half the range. The crystal keeps the element's true width and type, and the bridge puts the planes back together.
Each plane is a tower of its own, and the coder codes the planes in turn, each with a new model. A lift across a
high word and a low word would cost bytes, as the two are no neighbors.

`deps/base/includes/codecs/ljpeg` decodes lossless JPEG (ITU-T T.81, process 14). Its record keeps what the samples do not fix, and its
replay gives the stream back byte for byte. The DICOM reader reads a member of one lossless JPEG frame through it
(transfer syntaxes 1.2.840.10008.1.2.4.57 and .70). Its bridge writes the member back byte for byte.

The TIFF reader reads lossless JPEG strips and tiles (Compression 7) through it too, as DNG files keep their raw
images. A DNG file of a version under 1.1.0.0 codes difference category 16 with 16 extra bits, and the reader follows
its version. The reader takes a DNG raw image from the SubIFD of a preview, and steps over an IFD with no ImageWidth.
It also reads uncompressed samples of 9 to 15 bits, packed high bit first.

`engine_source_read` reads one source whole into 16-bit lanes in t z y x order:

- **Axes.** The metadata of the source names its axes, or the `axes` string of the request does (the `.cfg`'s
  `input.axes`), one character per axis. The characters are `t`, `z`, `y` and `x`, each used at max once. One `c`
  may also be there. The read then takes the lanes at the `channel` of the request on it (the `.cfg`'s
  `input.channel`, 0 when unnamed), which must lie inside it. An axis that is not there has extent 1.
- **Elements.** The read takes 8-bit and 16-bit integers. A float errors. The read offsets a signed element by 2^15 exactly, and
  `lane_offset` returns 0x8000.
- **Side bytes.** Everything the source holds besides the voxels comes back in `EngineSideBytes`: each member's name,
  bytes, CRC and length, and where its pixels lie. They go into the crystal's construction set (`.kcs`), not the
  crystal.

`engine_source_lanes` gives a sample's lane count from its shape alone and reads no voxel. `engine_source_samples`
lists a source directory's samples, sorted.

## The set and its crystal

A set is a directory with one folder per sample. The crystal of a sample is at `<set>/<sample>/<sample>.kcr`
(`engine_sample_path`), and `engine_set_samples` lists every sample that has one.

```c
EngineError error = {0};
EngineSampleRecord records[count];
EngineSetReport report = {records};
const EngineIngestRequest ingest = {source, set, samples, count, axes, channel, &error, &report};
if (engine_ingest_set(&ingest) == ENGINE_ERROR) { /* error names the first failure */ }
engine_ingest_print(&ingest, stdout);
```

For each sample, in the order named, `engine_ingest_set`:

1. reads the source (`engine_source_read`), its side bytes among it;
2. lifts the lanes through the tower, on the device (`tower_lift_job`) or, with none, on the host
   (`tower_host_lift`). It then codes the coefficients on the host (`compression_context_encode`) into the stored
   stream;
3. seals it (`deps/base/includes/codecs/obsignatio`, keyed BLAKE3 at each level). That is a node per row, plane, volume and lane,
   and a leaf per stored chunk. Then the stream, the construction set's side bytes, and its members. Last, the
   root of the sample over all of them;
4. writes the crystal (`krep_crystal_write`) and, where the parent has members, its construction set beside it
   (`krep_construction_write`). It reads both back, and checks each chunk and root against the seal. It then lowers
   the crystal (`tower_lower`), and compares each rebuilt lane with the lanes that it lifted;
5. reads the source again and compares every pixel with the rebuilt lanes;
6. writes the parent's members again where its format has a bridge (`entry_parent_members`). Each member comes from
   the rebuilt lanes and the side bytes, and its bytes and CRC-32 must be the source's.

A sample that fails any step has its file removed, and the ingest stops there. The set's root is the keyed signum over
every sample's root, in the order named, and it exists only when every sample passed. `EngineSampleRecord` says how far
each sample got (`placed`, `source_read`, `crystal_written`, `crystal_read`, `held`). It also gives its floors, its
bytes against the raw 16-bit bytes, and its root. If the check failed, it says what differed: voxels, pixels, rows
and the first row, chunks and the first chunk, roots, shape.

The tower can position reversible lookup edges between its floors (`TowerEdge`: a permutation of a coefficient's low bits,
up to 20 bits), which `tower_lower` undoes in reverse order. The ingest positions none.

**Parent and view.** The head of a crystal names the file that it came from, in the words of `kcr.h`. They give its
format, its element and its axes in their own order, the size of a c axis and the channel of the lanes. The
sample root seals these words with the rest of the head. `engine_view_open` gives a crystal back as the array of its
parent, as a reader of zarr sees an array. The view has the axes, their sizes, the element, and the elements in C
order with the little end first.

**Bridge.** `engine_parent_write` writes the parent's members again under a folder, byte for byte. It checks each
member against its CRC-32 before it writes it, and refuses a name that would leave the folder. DICOM, FITS and TIFF
have bridges. `deps/base/utils/test/includes/formats/dicom/dicom_write_check.sh`,
`deps/base/utils/test/includes/formats/fits/fits_read_check.sh` and `deps/base/utils/test/includes/formats/tiff/tiff_bridge_check.sh` hold
them to the bytes that went in. `deps/base/utils/test/includes/codecs/deflate/deflate_zlib_check.sh` holds the zlib writer to
the streams of zlib 1.3.1 itself.

The construction set of a FITS file keeps the file less its image as side bytes, its other units whole among them.
For a tile-compressed image it keeps one byte a tile, then the file less every tile the coder writes again from its
elements. A tile of raw words goes too, since the words are the elements. A tile the coder would not write so, a gzip
tile or a quantized H-compress tile among them, stays in the side bytes whole. The bridge reads the tiles' descriptors from the rebuilt table and codes each tile again into its place.

A FITS file of two or more images goes into a shard (`.ksh`, `ksh.h`), a lattice for each image. A lift across
images of other scenes costs bytes and gains none. arto writes the shard through `entry_shard_ingest`. The shard
holds a crystal for each image in the file's order, then one construction set. That set holds the file less every
image, with a leaf and a tile record for each image. Each crystal's seal holds the set's roots.

A start tag, the part's kind and its bytes, opens each part, and an end tag stops the shard. The ingest puts each
crystal on the disk once it checks. The bridge (`fits_shard_begun`, `fits_shard_leaf`, `fits_shard_ended`) writes
the file one span at a time and checks its CRC-32 over the spans. Both hold one image at a time.

A zarr store goes into a shard too, a lattice for each image. An image is one array of the store at one channel. The
arrays come in the order of their paths' bytes, which is one order on every system. The construction set's members
are the store's files. A chunk's member holds a record of its image, its place and its codec's settings, and each
other file stays whole.

The bridge (`zarr_shard_image`) cuts each chunk from its image and codes it again with
`zstd_libzstd_encode`, or with `blosc_replay` for a chunk of blosc and LZ4. It then checks the chunk's CRC-32 and
size. A store whose array has another codec, or inner shards, goes as one array with no bridge.

A blosc chunk's member also holds its parse (`blosc_parse`): the chunk's header and block starts, and each stream's
size. Blosc codes each LZ4 stream with LZ4's fast compressor, at an acceleration of 10 less the chunk's level.
`lz4_block_fast` writes each such stream again from its bytes, and the parse then holds the acceleration alone. A
stream that it does not write again keeps its sequences in the parse (`lz4_block_parse`), and `lz4_block_replay`
writes the stream from them.

A zarr v2 store names its arrays by `.zarray` and its groups by `.zgroup`. An OME-NGFF image of version 0.1 or 0.2
names no axes, and its arrays are then (t, c, z, y, x). On the organoid store of 112,529,199 bytes, the shard has 82,687,382 bytes,
and all 56 files come back byte for byte.

`entry_shard_filed` reads the shard back, checks each crystal against its seal, and streams the file to the disk. It
finds the parts from their tags alone (`krep_shard_indexed`) and reads each part from the disk as it reaches it. A
run keeps each of its files whole, and so holds no shard yet.

arto's `-M` sets its memory, as the bytes of its pool. The platform's entry hands the command line to
`program_pool_bytes`, and arto's definition of it gives the platform a pool of those bytes. The pool refuses a take
past them.

A crystal takes 16 bytes a lane (`ENTRY_TILE_LANE_BYTES`). An image whose crystal does not fit `-M` goes into the shard as a grid of square tiles. The side is the largest power of two whose tile fits the budget. The
construction set holds a grid record for the image: its side, a kind for each tile, and each tile's first element. A
tile of one value throughout is constant and has no crystal. The record gives its value back.

The ingest reads each tile from the file by its rows (`fits_grid_tile_read`), in bands of whole rows. The decode
writes each row of a tile at its place in the file (`fits_shard_tile`, `platform_file_written_at`). It keeps a
CRC-32 for each row piece and folds them in file order (`zip_crc32_combined`). The whole file must then match the
CRC-32 that the ingest recorded. Neither side holds more than one tile and its band of rows.

`arto -F <folder> <crystals...>` mounts the crystals' parents at a folder, read only (`platform_mount.h`, FUSE on
Linux). `entry_parent_listed` reads each crystal's files from its head and construction set, and decodes nothing. The
folder thus shows every file at once. A reader's first open of a file starts the bridge, which writes into a cache
folder. The bridge hands each piece to `EntryFileHeard` as the piece reaches the disk. A read answers once each block
of 64 KiB that it covers is whole.

A TIFF shard writes its full images' tiles in file order. The bridge rebuilds a COG's overviews from the image above
them (`tiff_derived.c`), and they reach the disk after the full image. In B05.tif, the full image starts at byte
12,500,559 of 47,586,267. Through the mount, the MiB from byte 13,631,488 came in 1,044 ms, and the MiB from byte
46,137,344 in 7,007 ms. The first MiB holds the overviews and came in 9,304 ms. `arto -d` writes the whole file in
9,085 ms.

A FITS grid writes each tile's rows at their places, and each tile spans every frame of the image. A read of the
file's start thus waits for the top row of tiles. On a JWST cube of 2 x 2 tiles, the first MiB came in 4,010 ms, and
`arto -d` writes the whole parent in 8,050 ms.

The construction set of a TIFF keeps the file less its strips and tiles, and a part for each chunk. The part holds
the chunk's samples outside the image and the bytes that its samples do not give. A writer most often fills the
samples outside the image with one value. The part then holds them as runs, where the runs take fewer bytes. For a
lossless JPEG chunk the other bytes are the recipe of its stream. For a Deflate chunk they are the four settings under
which zlib 1.3.1 writes its stream (`deflate_zlib_encode`).

The read finds a Deflate chunk's settings by a search that the stream's header narrows, and writes every chunk again
to check it. Uncompressed, lossless JPEG and Deflate chunks thus come back from their samples. A TIFF of LZW, PackBits
or zstd chunks keeps no side bytes. Nor does a Deflate file with a chunk that zlib 1.3.1 does not write, or a file
whose chunks share bytes. Such a file then goes whole, with no grid.

A cloud-optimized GeoTIFF keeps overviews after its image, each at half the size of the one above. GDAL gives the
first as the mean of 2 by 2 samples of the image, and each later one the mean of 3 by 3 of the one above.
Both leave out the no-data value and round half up. The read takes each overview from these rules and compares it with
the file (`tiff_derived_begun`, `tiff_derived_record`). An overview that matches keeps only the parts of its chunks,
and its samples come from the array. The first overview that does not match keeps its bytes with all that follow it.

A TIFF whose crystal does not fit `-M` goes into a shard too, as a grid of tiles. A tile holds whole chunks on every
page. Only chunks that come back from their samples take a grid, and every page must cut its chunks alike. The ingest
builds the construction set first, and the run holds its bytes to the end. The grid then takes the rest of the lanes
under `-M` (`tiff_shard_side`, `tiff_grid_cut`). A budget with no room for one row of chunks refuses the file.

The levels of derived overviews count against `-M` too (`tiff_grid_working`). Where they leave no room for a row of
chunks, the ingest builds the construction set again with no derived overviews. The bridge writes the chunks of the
derived overviews after the last tile.

The grid record keeps a kind and a first element for each chunk, in the file's order. A tile of one value throughout
has no crystal. The bridge (`tiff_shard_begun`, `tiff_shard_tile`, `tiff_shard_ended`) parses the tags from the kept
bytes. It codes each chunk of a tile again into its place and folds the chunks' CRC-32 values in file order. The
shard's head names the parent's format, since a grid of constant tiles holds no crystal to name it.

A crystal with no construction set has no bridge, and neither do the other formats. Their write errors. A crystal holds one
channel, and a parent with more channels has no bridge.

**Proof and load.** `engine_iapx_prove_set` checks a set's crystals without the source. For each sample it
re-hashes every chunk and root, lowers the lattice, and re-seals the rebuilt lanes against the stored seal. It carries
on past a sample that fails and reports every sample, and it errors if any failed. `engine_iapx_load` does
the same for one sample and returns its lanes, extent, root and side bytes. `engine_iapx_head` reads only the head: the
extent `[t, z, y, x]`.

## The residual

The residual is a lattice program run on the key machine (`analysis/residual`, `analysis/keymath`, `analysis/key_schedule`,
`analysis/cycle`). `residual_program` writes four steps:

1. `ENGINE_SMOOTH` by `smooth_orders`;
2. `ENGINE_RETAIN`;
3. `ENGINE_SMOOTH` by `background_orders`;
4. `ENGINE_SCALE_SUBTRACT` by the sum of the background orders.

A smoothing of order n on an axis is n unit steps (1, 1), a binomial row that is never divided. So the residual is the
smoothed lattice times 2^(sum of background orders), minus its background-smoothed copy, exactly. Each voxel's value is
`ENGINE_RESIDUAL_LIMBS` (9) 32-bit limbs.

An order n's window starts floor((n + 1) / 2) voxels before the voxel. A background order must be even, so that both
terms share one center. A smooth order may be odd. On an axis where it is odd, both terms, and the residual
with them, sit half a voxel before the voxel of the lane's index. `offset_halves` receives that place per axis in half
voxels: -1 where the smooth order is odd, 0 where it is even. A request with an odd smooth order and no
`offset_halves` errors.

```c
int offset_halves[3];
EngineResidualRequest residual = {volume, depth, height, width, {2, 2, 2}, {8, 8, 8}, ENGINE_RESIDUAL_BOTH_PROVED,
                                  offset_halves, &error};
const unsigned int *device_residual = NULL;
engine_residual(&residual, &device_residual);   // one frame: depth × height × width lanes from the host
```

`unit_sweep` picks the route:

- `ENGINE_RESIDUAL_BY_UNIT_SWEEP` (0): `analysis/unit_sweep` applies the unit steps directly.
- `ENGINE_RESIDUAL_BY_KEY` (1): the imprinted key runs on `analysis/cycle`.
- `ENGINE_RESIDUAL_BOTH_PROVED` (2): both run, and the engine compares each lane. A frame whose lanes differ errors
  as a logic error.

The engine imprints the key once, and keeps it while the orders stay the same. It keeps the device buffers while the
voxel count stays the same. The returned pointer belongs to the engine, valid until the next call. A frame may hold at
max 2^32 − 1 lanes divided by 9. `engine_residual_results` returns the frames run, proved and with a difference, and
the time spent in each route.

## One frame's bodies

`engine_frame_bodies` runs the residual, then cuts it into bodies:

1. `max_tree_objects` (device) ranks the residual value of each voxel, and contracts the lattice by those ranks.
   It then picks the cut level: the lowest level with the largest count of components. Each connected component
   above the cut is one body. It fills at max `room` `EngineBody` records, and errors on more. It also fills a label
   per voxel (`labels`), and one bit per admitted voxel (`positive_words`, (voxels + 63) / 64 words).
2. `grow_leaves` makes the bodies into `EngineLeaves`: each leaf's peak, size, sums, moments and touches.

It returns the body count. An `EngineBody` carries the moments (6), the coordinate sums (3), its residual level
(9 limbs), `peak`, `mass` and `touches`. It also carries the fields that the steps of relation fill: `code`, `sample`,
`frame`, `id`, `state`, `parent`, `forward`, `backward` and `velocity`. `engine_group_voxels` lists the voxels of each
leaf by the labels, in leaf order. `engine_bodies_results` returns the frames, bodies and levels seen.

## What a sample retains beside its crystal

| file | written by | holds |
|---|---|---|
| `<sample>.kcr` | `engine_ingest_set` | the crystal: the stored stream and the seal |
| `<sample>.kcs` | `engine_ingest_set` | the parent's construction set, where it has members: their tables and names, and the side bytes as the reader kept them. The crystal's seal roots both |
| `<sample>.oapx` | `engine_entropy_set` | the entropy history: windows of `ENGINE_HISTORY_WINDOW` (11) transitions per voxel, and the cloud, windows × windows |
| `<sample>.bapx` | `engine_bodies_write` | the body table: `ENGINE_BODY_WORDS` (11) words per body (peak, mass, 3 sums, 6 moments), where each frame starts, and a CRC-64 over the words |

`engine_entropy_set` loads each crystal through its proof and projects the history
(`../includes/compute/instrument/entropy_history`). Each voxel's flips must retain parity with its net change, or the sample errors ("entropy
not conserved"). It then writes the history, reads it back and compares. With `retain` set, the step skips a sample whose
history came from the current root of the crystal. `engine_entropy_cloud` reads only the cloud.

`engine_bodies_write` writes the table, reads it back and compares, and removes the file if anything differs.

`engine_geff_read` reads a truth graph stored as geff (zarr): `nodes/ids`, `nodes/props/{t,z,y,x}/values` and
`edges/ids`, all 8-byte integers.

# n bodies: across frames

A sample's frames are its t axis (`extent[0]`). Each frame is a single-body problem: its residual, and its bodies from
`engine_frame_bodies`. The n-body modules then relate two frames' bodies, or run programs over their records. The
tracker drives them frame to frame, and the tracker is not in this tree (`track.h` above).

## Relating two frames

| module | entry | takes → gives | runs on |
|---|---|---|---|
| `analysis/shift_agreement` | `shift_agreement_host`, `shift_agreement_run` | two frames' packed words and the axes' extents (up to 8 axes) → the agreement at every lag, by a transform modulo 998,244,353. The voxel count must be below that prime | host and device |
| `nbody/body_overlap` | `body_overlap_host`, `body_overlap_run`, `body_overlap_run_on_device` | two frames' labels and positive words under a lag → each overlapping pair of bodies (by peak) and its voxel count | host and device |
| `nbody/heaviest_matching` | `heaviest_matching_run` | the pairs and their counts → the pairs chosen, a matching of greatest weight | host |
| `nbody/climb_machine` | `climb_machine_open`, `_store`, `_pend`, `_run`, `_box`, `_core`, `_extents`, `_close` | each frame's labels, positive words, peaks and contacts, then frame pairs with a lag → each leaf's landing forward and backward, with the lags | device |
| `nbody/marginal` | `marginal_run`, `marginal_run_host` | questions over sources, each source with weighted options onto targets → exact sums per question and per option, over every arrangement (at max 2^16), in 16 limbs | host and device |
| `nbody/box_history` | `box_history_gather` | an entropy history and each body's box (6 fields) → the counts and disagreements inside each box | device |
| `nbody/max_tree` | `max_tree_slide`, `max_tree_overlap` | probe voxels, and two frames' levels under a lag → the components at each level, and how the earlier and later components pair up | device |

## Programs over body records

These modules write a program for the record machine, as an `EngineRecordStep` list with its outputs, which the caller
imprints and sweeps (next section):

| module | program | members |
|---|---|---|
| `nbody/velocity` | `velocity_program`: the change of each body's center, and whether the axes agree | earlier, later, lag |
| `nbody/division` | `division_program`: whether a parent's mass and axes hold across a child and its sibling | parent, child, sibling |
| `nbody/contact_side` | `contact_side_difference_program`, `contact_side_retained_program`: the difference of two centers, then which side a contact is retained on | one, other; before, after |
| `nbody/fingerprint` | `fingerprint_program`: a body's print from its mass, sums and moments | one |
| `nbody/print_pair` | `print_pair_program`: two prints compared over 7 bands | one |

`max_tree_layout` sets the fields of the record, each as wide as the extents of the lattice need. They are
`MAX_TREE_FIELD_*`: 6 moments, 3 sums, peak, touches, mass, level, frame and sample. `max_tree_pack` packs the bodies of a frame into those records on
the device. `flatten_set` stores a set's packed records, and `flatten_read` reads them back.

The tracker's own modules (`bodies`, `group_objects`, `link_objects`, `relate_frames`) live in its tree instead of this one.

# The machine (UTM): programs and the config

## Two machines on one runner

- **The lattice machine** (`engine_key_encode`) takes `EngineStep`s (`ENGINE_SMOOTH`, `ENGINE_RETAIN`,
  `ENGINE_SCALE_SUBTRACT`) and imprints them into one exact key over the lattice's three axes. The residual is its
  program.
- **The record machine** (`engine_record_encode`, `engine_record_sweep`, `engine_record_host`) runs a straight-line
  program of exact integer steps. It runs over the records of up to 3 members, one lane per output record, on the
  device or on the host. The host run uses the exact integer library. A program proves itself when the two agree
  word for word.

[prg_sch/README.md](cu/engine/prg_sch/README.md) is the guide to writing a program: the operations, the fields, the outputs,
the index, the tables, a worked example, and the machine's limits:

- `ENGINE_RECORD_MEMBERS_MAX`: 3 members;
- `ENGINE_RECORD_LIMBS_MAX`: 256 limbs live in the register file, each register's sign beside it.

The step count has no limit. Floors of steps stack in one program, and with register reuse a lane runs the whole
stack in one launch.

`analysis/keymath` imprints each step, `analysis/key_schedule` arranges it, and `analysis/cycle` runs it. The
device arranges each program and writes each lane, from one source with the host's (`keymath_core.h`,
`key_schedule_core.h`, `codegen_core.h`). The layout and lane of the host are the check. The load takes those of the
device where they are the host's word for word. A program whose layout or lane differs is an error.

## The config (`.cfg`)

One JSON object configures a run (the tracker's `run_cfg`, parsed by `deps/export/includes/formats/cfg_json`). Examples are in `examples/cell_tracking/cfg/`.
`apply_cfg` errors on anything it does not know and names the line and column.

| key | holds |
|---|---|
| `scheme` | `"cell_tracking.cfg"` |
| `version` | 1 |
| `floor` | `{"entropy": true or false}` |
| `track` | the tracker's rules, each true or false (`pick`, `share`, `agree`, `unbound`, `cast`, `parallax`, `arc`, `settle`, `focus`, `web`, `damp`, `dish`, `vote`, `mutual`, `tower`, `mass`, `forest`, `cohere`, `accrue`, `merge_split`, `merge_target`, `forward_only`, `retain_view`, `resolve`, `sticky`, `motion_check`). Also `climb` (`off`, `machine`, `host` or `check`), `null_draws` (below 4,096) and `arms` (below 64) |
| `input` | `source` (the dataset's directory), `set` (where the crystals live), `axes` (t z y x c, or null), `samples` (a list of names), `first` (how many samples to take when none are named), `species`, `voxel_pm` (z y x in picometers), `membrane_pm` |
| `output` | each a path or null. `edges`, `coherence`, `pool` and `nodes` are TSV files, opened with their header rows. `export` and `object` are directories. `vis` is a directory, and the run writes an `index.html` in it |
| `view` | the renderer's settings, retained as written |

`write_cfg` writes the effective config back in the same form, without `arms`. `input.set`'s error message still says `.iapx`; the set holds `.kcr`.

The tracker's `run_log` names the run log and records each run's rules. Its `answer_key` holds a truth graph's nodes
and edges sorted for lookup. `runtime/schedule`'s `schedule_program` measures the device's free memory and plans against two
thirds of it. It splits the frames of each sample into chunks that fit, and consecutive chunks share one frame. It then
writes each chunk as a stage, with the bytes it needs, as JSON to the path that the caller gives it
(`examples/cell_tracking/nbody_program/program.json` in [prg_sch/README.md](cu/engine/prg_sch/README.md)). Nothing reads that plan back yet.

# The daemon and device sharing

[deps/tessera/includes/compute/tessera/README.md](https://github.com/dstroy0/tessera/blob/main/includes/compute/tessera/README.md) is the full guide: the daemon's start, a job's submission, what each ticket means,
the job test, Linux, and the service files. In short:

- **One daemon for the system.** It gates the host's processors and every GPU, for every user. Every process that
  wants a device submits a job to it (`tessera_job_submit`). The job declares the bytes it needs on top of what it
  already holds there, and the daemon measures those bytes when the job asks. The daemon admits jobs while the bytes
  they must still find fit the device's measured headroom, and several can run at once. Its service starts it, no
  client does, and it exits when it stays idle for its own idle time.
- **Each user within that user's own rights.** The daemon reads each client's user from the kernel. A job draws on
  no room of another user's job, and only its own user's peaks judge it. The client checks that the daemon at the
  endpoint is the system's before it sends a frame.
- **The ticket.** An admitted job runs, and then its client releases it (`tessera_job_release`). A job **withheld**
  (`asked`) declared more than its signum's kept peak: override it (`tessera_job_override`) or wait
  (`tessera_job_wait`). A job **lost** kept its reservation past its grace time: write its precalc into `lost_path`,
  then call `tessera_job_precalc_saved`.
- **The signum** is the BLAKE3 root of the job's request: the same request gives the same signum. On release, the
  daemon keeps the job's measured peak and run time under its signum.
- **Sweeps.** The daemon measures each running job every `sweep_microseconds`. When a job holds more than its
  reservation, the daemon grows the reservation to match and tells the job. Growth never stops a running job, but the
  daemon admits no new job while the device stays overcommitted.
- **Sealed state.** The history is a 16-byte head, one 80-byte record per owner and signum, and a 32-byte seal
  (obsignatio's keyed BLAKE3). The daemon errors on a history whose seal fails, whose head or length is wrong, or that
  has no seal. Every ticket in lost and found ends with a seal line.
- **The frame** between client and daemon is 128 bytes (`TESSERA_FRAME_BYTES`).

**The reservation, as the code is.** The working tree reserves each job the larger of its declaration and its
signum's kept peak (`tessera_ledger_wants`, `deps/tessera/includes/compute/tessera/tessera_ledger.c`). Admission, the head's shadow, the backfill's
spare and the reservation all use that figure. Doug's stated rule is different: "We reserve what they ask for and then
if it cost less we remember that for next time". The max rule has no approval, and it waits on a decision.

## Where it runs

| | Windows | Linux | Linux under WSL 2 |
|---|---|---|---|
| endpoint | `\\.\pipe\tessera` | `/run/tessera/tessera.sock` | the same as Linux |
| one daemon | `FILE_FLAG_FIRST_PIPE_INSTANCE` | a lock file, and a live endpoint answering | the same as Linux |
| measures | each job's pid, through the PDH counter under WDDM | each job's pid, through NVML | each client reports its own bytes through dxcore (`tessera_self.c`), and the daemon runs in reported mode (`tessera_self_paravirtual` reads `/proc/sys/kernel/osrelease`) |
| service | none yet: no daemon answers | systemd system units `deps/tessera/includes/compute/tessera/service/tessera.socket` and `tessera.service`, the daemon as a user that systemd makes for it, with the socket passed over as fd 3 | the same as Linux |

In a container, mount the host's `/run/tessera` at the same path. The daemon reads a client's pid and user with
`SO_PEERCRED`, which gives them in the host's namespace. Native Linux (NVML by pid) has not run here, because this
machine has no native Linux NVIDIA driver.

## The sims as jobs

Every sim that uses the device submits one job (`src/sims/cu/sim_job.cu`) before its first device allocation, and
`sim_close` releases it. The signum is over the sim's name and arguments. The declaration is the buffers the sim names
for itself. The daemon is the system's. With `TESSERA_OVERRIDE` set to any value, the daemon admits a declaration over the kept peak. `povm_state` and `ka_psi`
never touch the device, and they submit nothing.

## Every file and its steps

| file | steps |
|---|---|
| `engine_*.cu`, `engine.h`, `engine_config.h` | 1–6: the entries and the shared types |
| `CMakeLists.txt` | builds the exact integer, the sift, the renderer, their arms and the repository's `utils/bench/`; the CUDA arms join wherever a CUDA compiler is found, and `bench_lattice` wherever the C compiler has C99 `_Complex`, which MSVC's does not |
| `deps/base/includes/formats/stack/stack.{cu,h}` | 1 |
| `deps/base/includes/formats/zarr/zarr.h`, `deps/base/includes/formats/zarr/zarr_*.c`, `deps/export/includes/codecs/zip/zip.h`, `deps/export/includes/codecs/zip/zip_*.c`, `deps/base/includes/formats/dicom/dicom.h`, `deps/base/includes/formats/dicom/dicom_*.c`, `deps/base/includes/formats/npy/npy.h`, `deps/base/includes/formats/npy/npy_*.c`, `deps/base/includes/formats/nrrd/nrrd.h`, `deps/base/includes/formats/nrrd/nrrd_*.c`, `deps/base/includes/formats/nifti/nifti.{c,h}`, `deps/base/includes/formats/fits/fits.{c,h}`, `deps/base/includes/formats/fits/fits_internal.h`, `deps/base/includes/formats/fits/fits_tiles.c`, `deps/base/includes/formats/tiff/tiff.h`, `deps/base/includes/formats/tiff/tiff_*.c`, `deps/base/includes/formats/hdf5/hdf5.h`, `deps/base/includes/formats/hdf5/hdf5_*.c` | 1: the source readers |
| `deps/base/includes/codecs/blosc/blosc.{c,h}`, `deps/export/includes/codecs/zstd/zstd.h`, `deps/export/includes/codecs/zstd/zstd_*.c`, `deps/base/includes/codecs/lz4/lz4.{c,h}`, `deps/base/includes/codecs/snappy/snappy.{c,h}`, `deps/export/includes/codecs/inflate/inflate.h`, `deps/export/includes/codecs/inflate/inflate_*.c`, `deps/base/includes/codecs/rice/rice.{c,h}`, `deps/base/includes/codecs/plio/plio.{c,h}`, `deps/base/includes/codecs/hcompress/hcompress.{c,h}` | 1: the codecs the readers call. Rice, PLIO and H-compress write the FITS tile streams as cfitsio writes them |
| `deps/base/includes/codecs/ljpeg/ljpeg.{c,h}` | 1: lossless JPEG decode, record and replay, for the DICOM and TIFF (DNG) readers |
| `deps/export/includes/codecs/deflate/deflate.h`, `deps/export/includes/codecs/deflate/deflate_zlib.c` | 1: zlib streams as zlib 1.3.1 writes them, for the TIFF reader's record and its bridge |
| `deps/export/includes/formats/cfg_json/cfg_json.{c,h}` | 1, and the runs: JSON metadata and cfgs |
| `deps/base/includes/base/exact_types/integerfloats/double_fields/double_fields.{c,h}`, `deps/base/includes/base/exact_types/integerfloats/decimal_double/decimal_double.{c,h}` | 1, 6: a source's floating and decimal fields made exact |
| `deps/base/includes/codecs/obsignatio/obsignatio.h`, `deps/base/includes/codecs/obsignatio/obsignatio_hash.cu`, `deps/tessera/includes/compute/tessera/obsignatio_{seal,job}.cu`, `../../deps/tessera/utils/test/includes/codecs/obsignatio/` | 2 |
| `deps/base/includes/codecs/crc/crc.h`, `deps/base/includes/codecs/crc/crc_key.h` | 2, 3: the CRC-64 checks the seal is replacing (stage B) |
| `deps/base/includes/file_defs/krep/krep.h` | 2, 3: frames the crystal, its seal and the other engine files |
| `deps/arto/includes/compute/entry/entry.h`, `deps/arto/includes/compute/entry/entry_crystal.h`, `deps/arto/includes/compute/entry/entry_*.c`, `deps/arto/includes/compute/entry/entry_device.cu` | 1, 2, 3: the bridges of the crystal. They read the source, code, seal and list the crystal, and write its parent again. The engine and arto link the same files |
| `deps/base/includes/codecs/kcr/compression.h`, `deps/base/includes/codecs/kcr/compression_context.c`, `deps/base/includes/codecs/kcr/kcr_*.c`, `deps/base/includes/codecs/kcr/compression_floors.cu`, `analysis/tower/tower.h`, `deps/base/includes/codecs/tower/tower_device.h`, `deps/base/includes/codecs/tower/tower_host.c`, `analysis/tower/tower_*.cu` | 3: the crystal's code is the context coder, plain C on the host, and the tower lifts on the device or in `tower_host.c`, one step shared by both (`tower_lifting.h`). A part with no device compresses and rebuilds a lattice with no CUDA. The tower can position reversible lookup edges between its floors (`TowerEdge`, a permutation of a coefficient's low bits), which `tower_lower` undoes in reverse order. `tower_record_lift` and `tower_record_lower` emit T and T⁻¹ as record floors into a caller's program, one block to a lane, each floor focused from a ruleset of lifting steps (`TowerLiftingStep`); with none named, the ruleset is the kernels' 5/3. The coefficients, the scratch, the flag and the mismatch count are cells of the pool of the device. `tower_reserve_bytes` gives the bytes of those cells for a lattice before any device work, which the driver declares. The context code takes no device memory |
| `analysis/residual/residual.{cu,h}`, `analysis/residual_survey/residual_survey.{cu,h}`, `analysis/unit_sweep/unit_sweep.{cu,h}` | 4 |
| `../includes/compute/instrument/entropy_history/entropy_history{.c,.h,_internal.h,_device.cu,_host.c}` | 4: an instrument that arto also reads. Every program links `entropy_history.c`, and then one body: `_device.cu` with a device or `_host.c` with none |
| `analysis/shift_agreement/shift_agreement.{c,h}`, `analysis/shift_agreement/shift_agreement_*.cu` | 4, 6: the lag at which two frames agree |
| `deps/arto/includes/compute/period/period{.c,.h,_internal.h,_device.cu,_host.c}` | 4: the period of each axis of one lattice, with the exact counts that decide it. An instrument that arto also reads. Every program links `period.c`, and then one body: `_device.cu` with a device or `_host.c` with none |
| `analysis/period/period_record.{h,cu}` | 4: the period on the record machine of the engine, from the same request to the same measurement |
| `analysis/golden_bands/golden_bands.{cu,h}` | 5: the bands a value falls into |
| `analysis/cycle/cycle.{c,h}`, `analysis/cycle/cycle_{sweep,launch}.cu` (the key sweep), `cycle_record_*.cu` (the record interpreter and calls), `cycle_prelude.cu` (the prelude a C lane opens with), `cycle_compile_*.cu` (a program compiled), `cycle_shared.h`; `src/cu/transpiler/rmc/codegen_core.h` (the register lane's decisions, host and device), `src/cu/transpiler/rmc/code_generator.{cu,h}` (the register lane), `ptx_target.{cu,h}`, `c_target.{cu,h}`, `vhdl_target.{cu,h}` and `sass_target.{cu,h}` (a language each), `asm_printer.h`, `asm_printer_*.cu` (the assembly printer, a record program that writes a lane's text), `asm_printer_core*.h` (the assembly printer's build, host and device), `codegen_device.h`, `codegen_device_*.cu` (the lane written on the device, and the program positioned there), `deps/base/includes/file_defs/krs/ruleset_reader.h`, `deps/base/includes/file_defs/krs/ruleset_core*.h` (the .krs reader, host and device), `deps/base/includes/file_defs/krs/ruleset_flat.h`, `deps/base/includes/file_defs/krs/ruleset_flat/`, `deps/base/includes/file_defs/table/{ptx,c,vhdl,yosys,sass}.krs`, `verto/src/cu/transpiler/vendor_bin_layouts/nvidia/sass_machine.h`, `verto/src/cu/transpiler/vendor_bin_layouts/nvidia/sass_machine/` (a part's instructions as the probes read them, and its machine file), `verto/src/cu/transpiler/vendor_bin_layouts/nvidia/sass_assemble.h`, `verto/src/cu/transpiler/vendor_bin_layouts/nvidia/sass_assemble/` (a line of SASS turned into the sixteen bytes the part runs), `verto/src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_write.{c,h}` (a cubin written from that code and one the toolchain made), `verto/src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe.h`, `verto/src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe/` (every cubin our assembler wrote read on the host before the driver is passed it, and withheld from the part unless each instruction it reaches stalls the longest, waits on every barrier, neither branches nor waits, and ends at an EXIT every thread takes), `deps/base/includes/file_defs/table/sm_86.khw`, `analysis/keymath/keymath.{cu,h}`, `keymath_core.h` (the record imprint, host and device), `analysis/key_schedule/key_schedule.{cu,h}`, `key_schedule_core.h` (the record position, host and device), `runtime/radix_keys/radix_keys.h` | 4, 5, 6: the imprinted key machine every exact pass runs on |
| `LStar/src/cu/transpiler/lstar/interface/` | none of the six: the cell, a probe runner, error module 23 (`ENGINE_MODULE_INTERFACE`). Each probe, a small program that asks the target one question, runs in a child process the cell can lose (a job object on Windows, a process group on POSIX), and the cell records how it ended: exited, signaled, faulted, out of time or not started, the code, the rule a signal or fault names (arithmetic, address, instruction, stack, trap, abort), its output and its time. `LStar/utils/test/src/cu/transpiler/lstar/interface/interface_test.sh` of LStar asks the host part (17 checks, 0 failed on Windows and on WSL); `LStar/src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/interface_ptx_test.sh` of LStar asks the device in `ptx.krs`'s own forms, written through `ruleset_opcode` (`src/cu/transpiler/rmc/target.h`): 55 arithmetic, test and conversion forms over 65,536 cases each against the host's integers, and the illegal operations, each from a fresh process (10 checks, 0 failed). Not in the engine library build |
| `deps/base/includes/base/exact_types/integers/` | 4, 5, 6: the exact integer and its arms |
| `runtime/schedule/schedule.{cu,h}` | 1–6: the program's stages against the device |
| `deps/tessera/includes/compute/tessera/tessera.h`, `deps/tessera/includes/compute/tessera/tessera_frame.c`, `deps/tessera/includes/compute/tessera/tessera_ledger.{c,h}`, `deps/tessera/includes/compute/tessera/tessera_measure.{c,h}`, `deps/tessera/includes/compute/tessera/tessera_self.c`, `deps/tessera/includes/compute/tessera/tessera_client_*.c`, `deps/tessera/includes/compute/tessera/tessera_daemon_main.c`, `deps/tessera/includes/compute/tessera/tessera_paths.c`, `../../utils/test/includes/compute/tessera/` | 1–6: the device scheduler every step's device work passes through. The daemon is built and run by `../../deps/tessera/utils/test/includes/compute/tessera/run.sh`, and `tessera_job_test` drives the client against it end to end (25 checks, 0 failed). The history and the lost tickets are sealed, and a damaged, cut or unsealed history errors. Every sim that uses the device submits a job (`src/sims/cu/sim_job.cu`). Under WSL 2 each client reports its own device bytes through dxcore (`tessera_self.c`), and the daemon runs in reported mode. [deps/tessera/includes/compute/tessera/README.md](https://github.com/dstroy0/tessera/blob/main/includes/compute/tessera/README.md) covers submitting jobs and starting the daemon |
| `render/orior_raster.h`, `render/orior_raster_*.c`, `render/raster_cuda_*.cu` | 4–6: renders a step's state as a sheet or a volume |
| `nbody/max_tree/max_tree.h`, `nbody/max_tree/max_tree_*.c`, `nbody/max_tree/max_tree_device_*.cu`, `nbody/grow/grow.{cu,h}` | 5 |
| `nbody/flatten/flatten.{cu,h}` | 5: the bodies' magnitudes flattened and stored |
| `nbody/fingerprint/fingerprint.{cu,h}`, `nbody/print_pair/print_pair.{cu,h}` | 6: a body's print, and a pair of prints |
| `nbody/body_overlap/body_overlap.{c,cu,h}`, `nbody/heaviest_matching/heaviest_matching.{c,h}` | 6 |
| `nbody/velocity/velocity.{cu,h}`, `nbody/division/division.{cu,h}`, `nbody/contact_side/contact_side.{cu,h}`, `nbody/box_history/box_history.{cu,h}`, `nbody/climb_machine/climb_machine.h`, `nbody/climb_machine/climb_machine_*.cu`, `nbody/climb_machine/spiral_table.h`, `nbody/marginal/marginal.{c,cu,h}` | 6 |
| `../includes/compute/instrument/orior/` | 6: the sift, its scan arms per instruction set; an instrument that arto also reads |
| `examples/cell_tracking/cfg/`, `examples/cell_tracking/nbody_program/` | the runs that compose steps 1–6 |
| `src/sims/run.sh`, `src/sims/cu/sim.h` | the sims' build, their checks and keyed draws, and exact rationals printed through the exact integer |
| `src/sims/cu/sim_camera.h` | 1: the camera law on the device. Electrons are the background, a ramp, a planted period and moving ellipsoid bodies. Shot noise is `sim_poisson_four_cumulants`: each expected electron adds 0, 1, 2 or 4 with chances 9, 8, 6 and 1 in 24, and that makes the count's first four cumulants exactly Poisson's. Binomial(4S, ½) − S, symmetric with Poisson's mean and variance, stays as `SIM_SHOT_SYMMETRIC`. When their fields are set, a camera also plants an offset per row, column and plane each frame, flicker octaves lasting 2^o frames, and spikes at a rational rate. Read noise is Binomial(4r², ½) − 2r². A per-voxel fixed pattern and an integer gain are added. Each body's truth is its mass and coordinate sums a frame, proved against a host walk of its box |
| `src/sims/cu/engine/nbody/nbody_lattice/` | 5, 6: moving and dividing bodies with their truth, the camera law's two moments against the planted law, and `--out <dir>` for `lattice.npy` and `truth.tsv` |
| `src/sims/cu/engine/analysis/knf_identity/` | 4: the entropy history's identity by spatial null permutation, on the nbody lattice's law in a 64³ cube over 177 frames (16 whole windows). E couples every voxel's centered window densities with its z, y and x neighbors on the torus. The 48 exact cube motions, each with a torus translation, carry the history as a whole and retain E and the cloud. The departure curve of E runs over tile sizes 1 to 64 under two inverse nulls: a shuffle inside each tile, and a rigid move of whole tiles. At every size the whole is its tiles plus its seams, exactly. Each body's box has its own curve. Alike voxels are identified at the 1/(draws + 1) rate. A single flipped bit leaves the history unchanged exactly when the window rule says |
| `src/sims/cu/engine/analysis/noise_floor/` | 4: the Kolmogorov mock (linear-generator noise recovered by Berlekamp–Massey), the linear complexity of every bit plane, the photon transfer curve with motion removed by the truth and by the data alone, and the neighbor coherence of frame differences |
| `src/sims/cu/engine/analysis/noise_terms/` | 4: each noise vector term planted in the camera law and read back by `../includes/compute/instrument/noise_detector`: the lines' row, column and plane readings, the structure function under flicker octaves, the neighbor correlation at every reach under a mix along z, the clips' boxes and spikes, and both shot laws' second, third and fourth cumulants against the plant |
| `src/sims/cu/engine/analysis/period_power/` | 4: `period_read` on planted periods from no plant to a strong one, at 8 and 19 draws: its power, which multiple it reads, and the false-period rate on the unplanted axes |
| `src/sims/cu/engine/analysis/root_universal/` | 3: the tower with reversible lookup edges between its floors, on camera-law volumes. Random edge programs rebuild every lane through lift, code, wipe, decode and lower. Two edges on one floor fold into the table that composes them, in order, and a floor between them blocks the fold. It also measures what an unfitted edge costs the coder, by table width and by floor |
| `src/sims/cu/transpiler/povm_state/` | a qubit carried exactly as the answer distribution of a complete ask, in exact rationals on the exact integer. There are two asks: a rational tetrahedral one, and the true SIC in Q(√3), where the square root is carried by its relation (√3)² = 3. State to answers to state is exact, and the phase falls out of the ask. The valid set holds the pure states on its boundary. The crossing rule has negative weights. It also counts how many distributions of a grid are states |
| `src/sims/cu/types/integers/ka_psi/` | Kolmogorov's inner function ψ, exactly (Braun and Griebel 2009, section 2). Grid values are exact integers. Values at depth are sparse sums c·γ^−β(L), where the exponent β(L) is an integer that is never expanded. It reproduces Sprecher's counterexample (2.5) exactly. It checks Köppen's ψ in both readings of the carried midpoint, (2.9) and (2.7) as printed: on every point of D_1 to D_5, the scale step matches the level recursion, ψ is strictly increasing, the least gap is γ^−β(L), and the widest gap equals the gap recursion's prediction. The chained step is then checked symbolically to level 60 (n = 2) and level 38 (n = 3). The widest gap stays under 2^−(L−1)/γ, and ψ is therefore continuous. The sim then tests separation: ξ = Σα_pψ(x_p) on every point of D_k^n (up to 10^6 points), with the α tails bounded. Lemma 3.4 fails at k = 1: ξ(0.1, 0) − ξ(0, 0.9) = 1/10 − (9/10)α₂ < γ^−2, and the supports of Lemma 3.8 overlap there. The corrected bound |µ_k| ≥ γ^−nβ(k) − Σε_{k,p} retains the supports apart at every k, symbolically to depth, when the ramp is γ^−(β(k+1)+2). It also checks that the m + 1 shifts never share a gap |
| `src/sims/cu/types/integers/chaitin_omega/` | Chaitin's Ω for Tromp's binary lambda calculus, where a closed term halts when it has a normal form. Every closed term up to L bits is unranked from exact counts, checked against a parse of every code up to 22 bits, and run by normal-order reduction on the device, one term to a thread (or on 16 host threads with `cpu`). The device takes every decision the host's run takes, in the same order, under budgets of at max 256 steps and 256 tokens. A halt, loop or growth proof found inside those budgets is found at the same step inside larger ones, since a run is deterministic and its budgets only stop it. So every term that reaches a device budget, or outgrows the device's room, is passed back and run by the host under the full budgets. The host's own run of every term through 30 bits must give the same fates and busy beavers, record holders included. With `--ledger <path>` the run is planned as jobs, each length cut every 2^28 terms in rank order. Each finished job's exact tally is written as one flushed line. A rerun under the same budgets retains every whole line and runs only the jobs missing from it. A stopped run resumes, and a longer L runs only the new lengths. A line cut short by a stop, or one whose fates don't sum to its job's count, is run again. Reaching a normal form proves a halt. Brent's watcher proves a loop when a term returns to a state it was in before. A term is proven to grow forever when a part of it, reduced by head steps alone, returns at its own head as that part applied to new arguments. Such a part has no head normal form, and the term then has no normal form. Every other run exits either out of steps or out of the space it was given. With a million steps, no term through 30 bits ran out of steps. Every unresolved term had outgrown its space. An unresolved term is also checked for a simple type, found by Hindley's unification with an occurs check. A typable term is strongly normalizing (Tait). A type therefore proves the halt without running any step or writing the normal form. None of the 374 terms unresolved through 30 bits has one: they are self-applications. The same check runs as a cross-check: no term proven to loop or to grow forever may have a type, and none does. The mass past L is counted with directed rounding instead of run. Normal forms past L add to the lower bound, and the closed mass past L, bounded by the parse's tail, adds to the upper. At L = 30 (2,048 steps and tokens), 647,463 terms give 0.122543 ≤ Ω ≤ 0.125993, which proves 2 bits. With 200,000 steps and 16,384 tokens, 213 of the 587 unresolved terms are proven to grow forever: 47 run out of steps and 327 outgrow the space. At L = 40 (2,048 steps and tokens, before the growth proof), 283,817,255 terms (488,151 proven loops, 474,630 open) give 0.124071 ≤ Ω ≤ 0.125990. That is still 2 bits, with 1/8 inside the bracket. On the device at L = 44 (256 steps and 256 tokens; at 36 bits they move the upper bound by +2.18e-8, about 2^-25.5, against a gap of 0.00240, about 2^-8.7), 3,392,860,908 terms in 28 s give 0.124438573589 ≤ Ω ≤ 0.125987962504, with the first typed halt. The upper bound barely moves with L, since it falls only by proven non-halting mass. Bit 3 can settle only from below, and only if Ω ≥ 1/8. The busy beaver table (the max steps to halt, and BB λ, the largest normal form, each with the term that holds it) equals BusyBeaverWiki's BB λ (OEIS A333479) at every length through 33 bits under the default budgets. Under any budgets it is checked to be at max the published value, and equal to it at every length where every term halted |
| `src/sims/cu/engine/analysis/art/periodic_energy.h`, `src/sims/cu/engine/analysis/art/fixed_pattern.cu`, `src/sims/cu/engine/analysis/art/classify_reject_recover.cu` | 4: orior's ART-4-005 and ART-4-007 on the device. The phase dispersion ratio is exact, against a drawn null band. The fixed pattern is removed to the bit by two routes (phase sums and a reduced-fraction Welford) beside a broken third. The repeat mode's consensus is by count and by median, with negative controls and the static-feature floor |

## The exact integer, and the arms that read it

`deps/export/includes/base/exact_types/integers/exact_integer.h`, `deps/export/includes/base/exact_types/integers/exact_integer_*.c` holds an exact integer as a fixed width array of 32 bit limbs. The directory name states what the arithmetic is for. It removes rounding, and a comparison is then exact.

It is the same value that orior's [`src/python/types/integers/exact.py`](https://github.com/dstroy0/orior/blob/c5f39d1f495146ba09c19b0707bbb272e6ab0513/src/python/types/integers/exact.py) ingests, in a different transform. Python carries the arbitrary precision form. This carries the fixed width form, and a GPU carries the same fixed width form one warp to a number. No arm gets its own arithmetic doctrine.

Fixed width is the only bound of the representation, and a build declares it instead of a discovery. The default is 128 limbs, 4096 bits. That holds the 1024 decimal digits at which the Python side ingests (`deps/export/includes/base/exact_types/integers/exact_integer.h`, `ORIOR_EXACT_LIMBS`). The build of this tree fits it to 256 limbs, from `ENGINE_RECORD_LIMBS_MAX`.

A build selects any power of two from 1 limb up, given in limbs or in bits (`ORIOR_EXACT_BITS`), with no ceiling. The header errors on any other width at compile time. `check_exact_widths.sh` grades each arm from 1 limb to 32768. `deps/base/utils/test/src/cu/types/integers/exact_transform_test.sh` grades the portable reference to 4,194,304 bits.

A power of two keeps the top magnitude bit at one fixed position as the width doubles. The sign lies apart from the limbs. A value that will not fit returns `ORIOR_EXACT_WILL_NOT_FIT` instead of a wrap.

In this tree's copy the width has no ceiling. A build names it in bits (`ORIOR_EXACT_BITS`) or in 32-bit limbs (`ORIOR_EXACT_LIMBS`): any power of two from 32 bits up.

The one not given follows from the other. Static asserts error on a width that is not a power of two or is below 32 bits. They also error where the two names disagree. `ORIOR_EXACT_DIGITS`, when not given, is the max decimal digits that the width holds, up to the 1024 at which the Python side ingests. The default 4096-bit build has no change.

The working copies of a call, each the size of the width, are one room, placed at compile time. It is on the stack up to `ORIOR_EXACT_STACK_LIMBS` (4096 limbs), and from the heap beyond it. A room that the heap cannot give returns `ORIOR_EXACT_WILL_NOT_FIT`. No stack bounds a width. The caller still holds its own values; at widths past the stack it holds them from the heap.

Multiplication is a ladder. Long multiplication runs below `ORIOR_EXACT_KARATSUBA_LIMBS`. Karatsuba runs from there: three half products, with unbalanced operands cut into slices of the shorter. Once both operands reach `ORIOR_EXACT_TRANSFORM_LIMBS`, the Schönhage–Strassen transform takes over. It works in the ring 2^n + 1, where 2 is a root of unity. Each twiddle of the transform is then a shift, and nothing rounds.

The weight of the pieces is ψ = 2^(n′/2^k), whose 2^k-th power is −1. That turns the cyclic transform into the negacyclic product that the ring needs. The pointwise products recurse. An integer cost model chooses the depth of each split, and falls back to Karatsuba when that is cheaper. `orior_exact_multiply_transform` runs the transform at any size, for tests and timings. `deps/base/utils/test/src/cu/types/integers/exact_transform_test.sh` measures the rungs, balanced operands on this host (x86-64, MSVC -O2), seconds per product:

| limbs | long | Karatsuba | transform |
|---|---|---|---|
| 512 | 3.6e-4 | 2.0e-4 | 3.0e-4 |
| 2048 | 4.3e-3 | 1.1e-3 | 1.5e-3 |
| 4096 | 1.8e-2 | 3.3e-3 | 4.0e-3 |
| 8192 | 7.4e-2 | 1.1e-2 | 1.1e-2 |
| 16384 | | 3.3e-2 | 2.3e-2 |
| 32768 | | 1.0e-1 | 6.7e-2 |
| 65536 | | 2.5e-1 | 1.4e-1 |

Karatsuba beats long multiplication from 64 limbs, and it is 6.6× faster at 8192. The transform meets Karatsuba near 8192 limbs, which is `ORIOR_EXACT_TRANSFORM_LIMBS`'s default, and it leads by 1.85× at 65,536. At a 4M-bit width a call on small operands costs about 1e-4 s, because each call touches the whole fixed width. Static asserts hold Karatsuba's rung at 4 limbs or more and the transform's at or above it.

Division is as exact as multiplication. `orior_exact_divide` is Knuth's algorithm D in base 2^32. It returns the quotient rounded toward zero, and a remainder with the sign of the numerator. numerator = quotient · divisor + remainder holds.

`orior_exact_divide_exact` handles a division known to leave no remainder. It shifts the twos of the divisor out, multiplies by the inverse of its odd part modulo 2^(32·limbs), and masks. The inverse comes from Newton's step x(2 − dx), which doubles the bits that are right. Each step works only to the doubled precision, on the ladder; 2 − t is the two's complement of t plus two. The step multiplies the quotient back, and a remainder errors as `ORIOR_EXACT_NOT_EXACT`.

`orior_exact_gcd` is Lehmer's (Knuth's algorithm L). The leading 32 bits run Euclid's steps in words while the quotient is certain. Their cofactors then advance both values in one pass, about thirty bits at a time. The last two words finish in a word.

It returns a status. A zero divisor returns `ORIOR_EXACT_BY_ZERO`. The rationals of the sims (`src/sims/cu/sim_rational.h`) use the gcd and the exact division to keep each value in lowest terms at any width.

Once the divisor and the quotient both reach `ORIOR_EXACT_NEWTON_LIMBS` (8192), division switches to Newton's reciprocal. The reciprocal grows at half precision, takes one Newton step, and gets an exact correction. The quotient is then one product on the ladder. On the Karatsuba ladder alone, long division leads up to 4096 limbs. Newton is 1.21× ahead at 8192, 1.06× at 16384, 1.81× at 32768 and 2.44× at 65536.

The same four divisions are key primitives of the record machine (`ENGINE_RECORD_QUOTIENT`, `_REMAINDER`, `_GCD`, `_EXACT_QUOTIENT`). The device runs them on the register arrays, with scratch that only a program that divides carries.

```
cmake -S src/cu -B build/engine_c -G Ninja -DORIOR_EXACT_LIMBS=32768
cmake -S src/cu -B build/engine_c -G Ninja -DORIOR_EXACT_LIMBS=4 -DORIOR_EXACT_DIGITS=38
bash utils/maint/engine/check_exact_widths.sh
bash utils/maint/engine/check_exact_widths.sh --gpu
```

A width below 4096 bits cannot hold the 1024 digit floor. A narrower build names the floor it does hold, 38 digits at 128 bits. The engine needs 8 limbs. Its dispatch rule reaches 143 bits on a 64 bit census, and `includes/compute/instrument/orior/orior_internal.h:28-44` errors on a narrower width by name. The exact integer and each arm build and grade down to 1 limb.

`check_exact_widths.sh` builds each width in its own tree under `build/exact_widths/`, and grades it three ways. They are the rows of `bench_exact` against Python integers, each host arm against portable, and `test_steer` from 8 limbs up. `--gpu` adds the CUDA arm through `build_gpu_arm.sh`, which prints whether the device itself answered as well as whether the arm agreed.

The run shrinks as the width grows, from 4096 positions at 128 limbs and below to 64 from 8192 limbs up. At the widest width one position is 128 KiB on the host and twice that on the device.

An **arm** is one implementation of the operations the measure asks for. Every arm answers the same counts, and the portable C11 one is the reference. Where two disagree, one of them has a defect and nothing about the difference is a tradeoff.

Every arm is one file in `deps/base/includes/base/exact_types/integers/`, named for its instruction set. The set of arms is a directory listing.

| file                              | arm                        | instruction                                         |
| --------------------------------- | -------------------------- | --------------------------------------------------- |
| `deps/base/includes/base/exact_types/integers/arm.c` | `portable`                 | none, C11 alone                                     |
| `deps/base/includes/base/exact_types/integers/arm_avx2.c`     | `avx2-win` or `avx2-linux` | `vpcmpeqd` on `ymm`, eight limbs at once            |
| `deps/base/includes/base/exact_types/integers/arm_avx512.c`   | `avx512-unrun`             | `vpcmpeqd` on `zmm` against a mask, sixteen at once |
| `deps/base/includes/base/exact_types/integers/arm_neon.c`     | `neon`                     | `cmeq` and `uminv`, four limbs at once              |
| `deps/base/includes/base/exact_types/integers/arm_sve.c`      | `sve-unrun`                | `whilelo`, `cmpne`, whatever length the part has    |
| `deps/base/includes/base/exact_types/integers/arm.cu`    | `cuda`                     | one position per thread, not one limb per lane      |

The AVX2 arm is one file for each x86 build. It carries both detection paths: MSVC's `cpuid`, and the builtin that GCC and Clang share. It reports the operating system in its own name. Thus a row still tells apart two builds that run the same instructions. Each arm asks the processor at run time before its first use, because the build machine and the run machine are not the same machine.

### Three grades, and they are never interchanged

- **agrees**: the arm ran on real hardware, and matched portable item by item.
- **builds**: the arm compiled for a target, and a check confirmed real machine code.
- **emits**: a disassembly of the object file confirmed the instructions that the arm exists to use.

```
bash utils/maint/engine/verify_arm_asm.sh     what each arm emits
bash deps/base/utils/maint/engine/verify_gpu_arch.sh    what the CUDA arm generates, per architecture
./build/engine_c/bench_exact_arms 8192  what each arm answers, against portable
```

A read of the emitted instructions rules out a header that silently fell back to scalar code. It also rules out an intrinsic that the compiler emulated instead of an issue, and a flag that the compiler accepted and ignored. It says nothing about behavior. AVX-512 and SVE have no hardware in this project, and thus carry `unrun` in their own names. A row of results then always shows the difference when it puts one beside an arm that ran.

The SVE row expects `whilelo`: `svwhilelt_b32` on unsigned operands emits `whilelo`, since `WHILELT` is the signed form.

### Every arm runs one algorithm

The measure asks the set for membership: is there a point exactly one lag away with the same value. That is a hash lookup, and `orior_exact_agreement_using` is the only implementation of it in the tree. An arm supplies its equality test and contributes nothing further.

With every arm on the hash, AVX2 reads **1.19x** over portable, the only figure where the sole difference is the instruction.

Time a vector arm against a reference that does work the problem never asked for, and it measures its own speedup at a benchmark.

### What was measured

Each ran against portable, and agreed on each lag at each size:

| arm          | machine                    | 1,024     | 8,192          | 65,536 |
| ------------ | -------------------------- | --------- | -------------- | ------ |
| `avx2-win`   | MinGW gcc 13.2, this host  | 1.38x     | 1.20x          | 1.19x  |
| `avx2-linux` | WSL gcc 14.2               | 1.24x     | 1.26x          | 1.41x  |
| `avx2-linux` | WSL clang 20.1             | 1.15x     | 1.11x          | 1.11x  |
| `neon`       | Pi 5, Cortex-A76, gcc 14.2 | 1.16x     | 1.12x          | 1.10x  |
| `cuda`       | RTX 3070, compute 8.6      | **0.34x** | 1.29x at 4,096 | 8.63x  |

Widening the comparison is worth ten to forty percent. It cannot reach three times, because the comparison is not the majority of the work: the hash probe and the memory it touches are.

**These are host clock times, and the host is not quiet.** `clock()` on this platform measures wall time. Anything else that runs on the machine moves the numbers. Other processor work ran in bursts through the afternoon. Each CUDA figure above is a median of five runs on an idle card.

The spread across those five is 0.29 to 0.45 at a thousand positions, and 7.82 to 9.13 at sixty five thousand. A lone run is worth about ten percent either way. The gcc-14 row is a median of five for the same reason, after one run read 0.89x, an outright loss.

Device side times through CUDA events would be immune to this, and the host arms would still not be. Both arms of a ratio run back to back in one process. Load moves them together and mostly cancels. The medians landed within ten percent of the single runs they replaced for that reason.

**Read the CUDA row from the left.** It **runs slower at a thousand positions**, breaks even near four thousand, and runs eight times faster at sixty five thousand. The bus sets the crossover. This arm copies the whole run to the device before it computes anything. The loss at small sizes is a property of the transfer and travels with the arm wherever it goes. A workload sized from the 8.63x alone would land where the arm is three times slower than no special step at all.

A ratio holds only against the portable arm in **that same build**. MSVC compiles the CUDA driver and MinGW the CMake one, and their portable arms are not the same object. A number in one row therefore does not compare to a number in another.

The CUDA arm generates real SASS for ten architectures, Turing through every Blackwell target and Hopper's HBM3 part. Only compute 8.6 has hardware here, and only it runs.

## What is here

| file                                                                | what it is                                                                        |
| ------------------------------------------------------------------- | --------------------------------------------------------------------------------- |
| `includes/compute/instrument/orior/orior.h`, `includes/compute/instrument/orior/orior_*.c`                           | the search, the steering and the portable scan, with no clock and no output       |
| `includes/compute/instrument/orior/scan_<set>.c`                                  | one wide scan arm per instruction set                                             |
| `deps/base/includes/base/exact_types/integers/`                                                 | the exact integer and every arm that reads it, one file per instruction set       |
| `render/orior_raster.h`, `render/orior_raster_*.c`, `render/raster_cuda_*.cu`               | the direct renderer, host and device                                              |
| `utils/bench/bench_corpora.{c,h}`                                         | the generated corpora and the two statistics a dispatch decision reads            |
| `utils/bench/bench_lattice.c`                                             | soundness, where the claim actually lives                                         |
| `utils/bench/bench_scaling.c`                                             | what the sift costs per alignment as the corpus grows                             |
| `utils/bench/bench_dispatch.c`                                            | which arm to run, and what the two thresholds should be                           |
| `utils/bench/bench_coherence.c`                                           | at what scale the corpus agrees with itself, read before the search               |
| `utils/bench/bench_raster.c`                                              | renders every sheet and volume configuration and grades host against device       |
| `utils/test/includes/compute/period/period_test_*.cu`, `utils/test/includes/compute/period/period_test.sh` | the period reading against a host reference, lag by lag and axis by axis          |
| `deps/arto/utils/test/includes/compute/period/period_host_test.{c,sh}` | the host body of the period on three volumes of the device test, line for line against the device's measurement |
| `deps/arto/includes/compute/instrument/noise_catalog/noise_periodic.{c,h}` | the reader of periodic interference: the period of the rows and of the columns, and the profile of one period as a term |
| `deps/arto/utils/test/includes/compute/instrument/noise_catalog/noise_periodic_test.{c,sh}` | the reader on a planted period of 12 columns: the period, the profile, the strip, the restore and three refusals |
| `deps/arto/utils/bench/noise_periodic/noise_periodic_bench.{c,sh}` | the offer of the reader on each source, priced by kcr against the crystal of the source |
| `utils/test/src/cu/engine/analysis/cycle/record_table_test_*.cu`, `utils/test/src/cu/engine/analysis/cycle/record_table_test.sh` | the record lookup table (`ENGINE_RECORD_TABLE`) against the ordinary ops as oracles: a table filled by an ops program reproduces it lane for lane on device and host, tables compose in order, and register reuse leaves the output unchanged |
| `deps/base/utils/test/src/cu/types/integers/exact_divide_test.cu`, `deps/base/utils/test/src/cu/types/integers/exact_divide_test.sh` | the exact integer's division. Long division rebuilds numerator = quotient · divisor + remainder over 200,000 edge-shaped trials to 8 limbs and 4,000 at every width, with the remainder below the divisor and the signs of truncation. It also holds in a case that runs the add-back step. Exact division returns the quotient of every product, for odd and even divisors, and errors on a value one past a product. The gcd divides both values, contains their shared factor and leaves coprime cofactors, and it equals Euclid's on the long division. A zero divisor errors |
| `utils/test/src/cu/engine/analysis/cycle/record_divide_test_*.cu`, `utils/test/src/cu/engine/analysis/cycle/record_divide_test.sh` | the division record operations (`ENGINE_RECORD_QUOTIENT`, `_REMAINDER`, `_GCD`, `_EXACT_QUOTIENT`) on the register bit arrays. The device's own long division, Euclid and multiply-and-mask quotient must equal the host's word for word, and the host runs the exact integer library. This holds over 4,096 signed 160-bit lanes in the 64-limb file and 512 lanes of 2,048-bit numerators in the 256-limb file, including the add-back case. Every decoded lane meets numerator = quotient · divisor + remainder and the gcd's divisibility, and every exact quotient returns its factor. A zero divisor and an inexact quotient error on both sides, and a step reading a later one errors at imprint |
| `utils/test/src/cu/engine/analysis/cycle/record_guide_test.cu`, `utils/test/src/cu/engine/analysis/cycle/record_guide_test.sh` | the worked example of [prg_sch/README.md](cu/engine/prg_sch/README.md), run as written: bodies moved by x + v · dt over one shared time-step record paired in by the index, with the side of the origin. It checks the imprint's derived widths (32, 33, 1) and the packed outputs (bits 0 to 33 and 34 to 35 of a 2-limb record). The device must equal the host word for word over 1,000 bodies, with every value decoded exact. A step reading itself errors at imprint, and an index past its member at the sweep. 11 checks, 0 failed |
| `utils/test/src/cu/engine/analysis/cycle/record_test.c`, `utils/test/src/cu/engine/analysis/cycle/record_test.sh` | the host's record machine on any part, with no device and no CUDA toolchain (item 11(f) 6): programs over all 18 record operations, imprinted, positioned and run by `cycle_record_run_host` over 4,096 lanes from one xorshift stream, each printing a digest of its inputs and of every output word. Two parts whose lines match run the record machine word for word alike, and the device's record tests hold the device to this oracle. It also holds a reused register layout to the unreused one, and a zero divisor and an inexact quotient to an errored run. The same six digests on Windows (MSVC, x86-64), WSL (gcc, x86_64) and a Raspberry Pi 5 (gcc, AArch64), 9 checks, 0 failed on each |
| `deps/base/utils/test/src/cu/types/integers/exact_transform_test.cu`, `deps/base/utils/test/src/cu/types/integers/exact_transform_test.sh` | the multiplication ladder, at three widths: 128 limbs, 4096 limbs (stack rooms), and 4,194,304 bits (heap rooms). The ladder, and the transform alone, both equal a long multiplication retained in the test, balanced and unbalanced, keyed and all-ones, across every rung boundary up to half the width (65,536-limb operands at 4M bits). Each product divides back to its factors, exactly and with a remainder, and the gcd holds a factor. Each rung is timed, and the crossovers are measured from those times. Extra arguments reach nvcc as defines |
| `utils/test/src/cu/engine/analysis/tower/tower_edge_test.cu`, `utils/test/src/cu/engine/analysis/tower/tower_edge_test.sh` | the tower's reversible lookup edges: one edge, edges stacked on one floor and edges on every floor all lift and lower back to the exact lanes. The edges change the crystal. A table that is not a permutation, a width out of range and a floor past the collapsed floor are all errored, and an error leaves no state behind. A Bennett edge, (x, y) → (x, y ⊕ f(x)), carries a lossy f (|x|, a comparison) as a permutation of the widened field: it round-trips, f(x) reads out of the carrier, and the same f positioned bare errors |
| `utils/bench/bench_sift.c`, `utils/bench/bench_sift.sh`                   | candidates, skip distance and anchor independence over byte strings, the anchor picked by orior's census magnitude (`orior_steer_magnitude`), by a shuffled order and by none. Every invariant row holds: no anchor refutes a true occurrence |
| `utils/bench/bench_ab.c`, `utils/bench/bench_ab.sh`                       | every search arm over five corpora, the rarest anchor read from orior's census, each arm's count checked against the naive one's. All 35 rows agree |
| `utils/bench/bench_entropy.c`, `utils/bench/bench_entropy.sh`             | each collision entropy estimator's bias and error over nine sources and four lengths, then the Renyi ladder to order five |
| `utils/bench/bench_cycles.c`, `utils/bench/bench_cycles.sh`               | orior's three engines timed over three corpora and seven needle lengths, every engine's count checked against the naive one's, and the engine `orior_choose` picks read against the fastest. In one run all 63 timed rows agree and the chosen engine is the fastest in all 21. It times no Horspool: Horspool needs an ordered index set and a shift table the size of the alphabet, the sift needs neither, and timing the two on a byte line runs the sift in the one domain where discarding order gains nothing |

Nothing under `src/` comes from anywhere else. Nothing built here needs a corpus from outside, since `bench_corpora` fills every corpus with splitmix64.

The scaling bench and the dispatch bench share `bench_corpora`, and thus cannot disagree about what skewed means. One measures a rate against a prediction, and the other scores a rule with a clock. A rule scored on corpora that the prediction never saw is a rule scored against nothing.

## Rendering

`render/` turns engine state into an image, as a sheet or a volume, with no export step between the state and the pixels. Each renderer has a host arm in C and a device arm in CUDA that produce the same bytes. A caller uses the dispatch and does not choose an arm. `orior_raster_render` for a sheet and `orior_volume_render` for a volume both prefer the device where one is present and fall back to the host where none is.

Where a device is present, `bench_raster` grades the two arms against each other byte for byte on each configuration. That is twenty sheet combinations and twenty volume combinations. A single pixel or voxel that differs is a defect. `theory/workbooks/orior/rendering.md` is the guide: the configuration structures, the layouts and channels, what each check holds it to, and what no check covers.

## bench_lattice, where the soundness claim is tested

Its core takes a base list, a displacement list, and a callback that answers whether two positions carry the same symbol. The core has no dimension parameter, because the geometry is entirely inside the base list. It has no symbol type, because it only ever asks whether two agree. A core that cannot see either one cannot depend on either one.

**3,421 rows, 465,546 true occurrences, none errored.** The rows cover:
- alphabets of 2 to 256 symbols, patterns of 1 to 32 points, and dimensions 1 through 8;
- 1 to 32 anchors, up to an anchor at each point;
- a complex alphabet with irrational parts, compared over its storage;
- a rotated point set, and a scatter that no rectangle covers;
- three anchor rules that share nothing, and an order check against a permuted base list.

The bench plants occurrences, and it has to. A pattern of `p` points over `L` symbols occurs by chance about `positions / L^p` times, which is already under one at eight points over sixteen symbols. A row that checked nothing is not evidence that anything passed.

## bench_scaling, and what it settles

Reads and cycles come from two builds of one source, because a count perturbs the time that it would sit beside. `ORIOR_COUNT_READS` is inert at its default. The timed build is the object it was without the counters.

### The asymptotic question, and what the sweep answers

**Does the cost per alignment depend on N?** No. Across 1024 times in corpus length, the three corpora give the same answer.

| corpus     | probes per alignment, 4 KB to 4 MB | verifications per alignment |
| ---------- | ---------------------------------- | --------------------------- |
| uniform    | 1.003611 → 1.003923                | 0.000000 throughout         |
| skewed     | 1.380587 → 1.376459                | 0.013459 → 0.013260         |
| periodic16 | 1.188197 → 1.187501                | 0.062732 → 0.062500         |

Nothing drifts. The sift is linear in N with a constant that belongs to the distribution. The total work is `O(N)` per needle, and `H2` fixes the coefficient before the search starts. The small rise in the uniform column is the entropy estimate as it fills out. It goes from `H2 = 7.9189` at 4 KB to `7.9999` at 4 MB, and the probe rate tracks it to the fourth place.

**Is the histogram bound right?** It is exact where the corpus has no arrangement. It is wrong by a bounded constant where the corpus has one. In both cases the error is flat in N.

- Uniform: predicted `1 + 2^-8 = 1.003906`, measured 1.003923. Nothing survives to verification.
- Skewed: measured 0.013260 against a predicted 0.011917, a ratio of 1.11 that holds at every length. The excess belongs to the 32 needles instead of the corpus. The survival of a needle is the product of its four anchor symbol probabilities. That product is heavy tailed on a skewed alphabet, and the bench uses the same 32 needles at each N. A fixed sample cannot drift.
- Periodic16: predicted `2^-16`, measured exactly `1/16`, a ratio that converges on 4096.

**So the failure is asymptotically well behaved too.** Where the bound breaks, it breaks to a constant and not to a function of N that grows. The sift stays `O(N)`; it filters less than the histogram promised and it filters by a fixed factor less.

### Why periodic16 misses by exactly 4096

The ratio converges from above as N grows: 4111, 4100, 4097, 4096, 4096, 4096.

The reason is not that the anchor offsets collide. At a needle length of 64 they are 0, 23, 46 and 53, which are 0, 7, 14 and 5 modulo sixteen, and no two of them agree. The reason is that a corpus of period sixteen is a single orbit under translation.

Position `p` carries `p mod 16`. A needle taken at offset `s` therefore has `needle[o] = (s + o) mod 16`, and an alignment at `at` matches that anchor when `(at + o) ≡ (s + o) mod 16`. The offset cancels. At any offset, an anchor tests `at ≡ s (mod 16)`. Thus four probes ask one question four times, and one alignment in sixteen survives all of them.

The probe count confirms the mechanism to four places. One probe always runs, it succeeds one time in sixteen, and the three behind it then succeed for certain, which is `1 + 3/16 = 1.1875`. Measured: 1.187501.

## bench_coherence, the reading taken before the search

The miss above is avoidable. A computation before the search finds it, from one pass over lags that is cheap next to the search itself.

Where `k` anchors collapse onto one independent probe, the histogram overstates the filter by exactly `2^((k-1) * H2)`. For four anchors on a corpus of period sixteen at `H2 = 4.0`, that is `2^12 = 4096`.

| corpus     | H2    | period found | agrees | at chance | margin |
| ---------- | ----- | ------------ | ------ | --------- | ------ |
| uniform    | 7.999 | none         |        | 0.0039    | 0.0001 |
| skewed     | 1.598 | none         |        | 0.3336    | 0.0007 |
| periodic16 | 4.000 | **16**       | 1.0000 | 0.0625    | 1.0000 |

| corpus     | independent anchors | histogram says | coherence says | measured    | off histogram    | off coherence    |
| ---------- | ------------------- | -------------- | -------------- | ----------- | ---------------- | ---------------- |
| uniform    | 4                   | 0.000000000    | 0.000000000    | 0.000000000 | nothing survived | nothing survived |
| skewed     | 4                   | 0.011789708    | 0.011789708    | 0.013251748 | 1.1              | 1.12             |
| periodic16 | 1                   | 0.000015259    | 0.062500000    | 0.062503577 | **4096.2**       | **1.00**         |

The bench recovers the period with nothing supplied. It scores each candidate against its own multiples, and not by the tallest lag. A period of sixteen agrees with itself at 32, 48 and 64 alike, and noise settles which of those is tallest. A score against multiples is the same reading that `measure.periodicity.sequence_period` performs in the Python engine. There, a period that chemistry fixes at three caught it. The two share no code.

**What this changes about the order of operations.** Read coherence first, and all that comes after follows from it. That is how many anchors carry information, what spacing keeps them off one residue class, and which of the two predictions to believe. Collision entropy is permutation invariant. No bound built from H2 alone can see arrangement, because a corpus and its own shuffle carry identical H2. Coherence is the reading that can, and it takes one pass.

### Setting the anchor count from the recovered size

`orior_run` takes the plan and places the anchors the coherence reading calls for. Where it finds a period, the anchors after the first refute nothing that the first did not already refute. The count drops to one.

| corpus     | anchors placed | probes per alignment at 4 | at the chosen count | saved     | survivors |
| ---------- | -------------- | ------------------------- | ------------------- | --------- | --------- |
| uniform    | 4              | 1.003932                  | 1.003932            | 0.0%      | unmoved   |
| skewed     | 4              | 4.000000                  | 4.000000            | 0.0%      | unmoved   |
| periodic16 | 1              | 1.187511                  | 1.000000            | **15.8%** | unmoved   |

Survivors have to stay put, and they do. The dropped anchors refuted nothing. The bench checks it on each row, and does not assume it.

**Be clear about the size of this.** Fifteen percent of the probes is a few percent of the search. The probes are one byte each, and the verification behind them reads the whole needle. The reason to read coherence first is not this gain. No count of anchors can filter a corpus with a period below `1/P`. Know that before the search, and you choose a different discriminator instead of four probes for one bit.

**What it does not settle.** The periodic corpus here is a clean single orbit, the extreme case. On a clean orbit no anchor spacing helps, since the offset cancels out of the test entirely. A real corpus carries partial coherence, and the collapse would be partial with it.

The bench computes and reports the spacing, but does not act on it. A reason for that needs a partially coherent corpus, and there is not one here. `orior_anchors_for` returns 1 on any corpus that clears the detection floor, where a partially coherent corpus would want a count somewhere between one and four.

That is permutation invariance in the open. The histogram sees sixteen symbols at H2 exactly 4.0 and cannot see that the positions are one orbit, and no statistic of that order can.

**The verification floor is an artifact of a small corpus.** At 2789 bytes, one guaranteed occurrence per needle is a large share of the alignments, and the arms converge. At 4 MB the 32 guaranteed occurrences sit in 134 million alignment tests, and the floor goes away.

## bench_dispatch, which chose the rule the kernel now ships

`bench_dispatch` does not take the documented rule, because the documented rule is wrong. It sweeps both thresholds over each combination, and does not just score the two written by hand. It reports what it finds per corpus, and overall.

| rule                                | picked fastest | cycles given up |
| ----------------------------------- | -------------- | --------------- |
| always inorder                      | 25 of 42       | 258,444,233     |
| always free                         | 17 of 42       | 54,159,531      |
| needle length alone, as shipped     | 21 of 42       | 178,923,873     |
| flatness then length, as documented | 33 of 42       | 153,483,501     |
| flatness alone                      | 41 of 42       | 1,975,242       |

**The flatness threshold survives the sweep and the needle length ceiling does not.** Every threshold from 0.34 to 0.96 scores identically, because the three corpora read 0.96, 0.33 and 1.00 and nothing lies between them. The 0.85 the kernel carried sits inside that interval and stays. No ceiling beats the ceiling of 16. The free order arm is faster on a skewed corpus at each needle length from 4 to 256. It is 2.95 times faster on average, and 3.42 times at its widest.

A count of rows is the weaker of the two scores, and the bench prints both. A rule that gets a row wrong where the arms differ by one percent costs one percent. Cycles given up is what a dispatcher exists to minimize. On that score the shipped rule gave up ninety times what the fixed one gives up.

Per corpus, for a caller who holds one:

| corpus     | flatness | run this         | free arm at  |
| ---------- | -------- | ---------------- | ------------ |
| uniform    | 0.9639   | `orior_inorder` | no length    |
| skewed     | 0.3320   | `orior_free`    | every length |
| periodic16 | 1.0000   | `orior_inorder` | no length    |

**Author:** dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
