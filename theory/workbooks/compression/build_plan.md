# The build plan: compression

**Purpose:** The compression item of the build plan. The order of work on the lower bound is in [compression_table.md](compression_table.md) ("The plan" and "How to close the gap").
**Scope:** the one compression finding the build plan records under the engine's item 36 (the engine workbook's [build_plan.md](../engine/build_plan.md)). It also holds arto, the compressor that writes a set's crystal, construction set and noise floor.

Statuses: `proved`, `measured`, `built`, `theory`, `refuted`, `not so`. "Not built" means nothing of it exists yet.

## Found, 24 September

- Two builds of 44b6_0113de3b.iapx measure 341,008,288 and 396,922,152 bytes, a difference of 16.4%. The hash tree's cost is 5.4%, and the rest is not explained. Not investigated.

## arto: the set as its three files (14 December)

arto is a compressor in C, on the host, with no C library. One program, `arto`, and the same code as the command line's `imp arto`. It runs on a host with a device or without one. It never builds with nvcc, and it never goes through tessera or the harness. A set `name` becomes three files with one stem (the engine's [file types](../../../docs/engine.md)):

| file | side | what it holds | identity |
|---|---|---|---|
| `name.kcr` | the crystal: information at its complexity | the structure, with the noise taken out, coded frame by frame | C2, C11 |
| `name.knf` | the noise floor: the part that carries nothing | the irreducible noise taken out of the frames, at its own length, and the functionals of each noise category that state its law, as exact sums: fixed pattern, shot, read and thermal, quantization, spatially correlated | C1, C7, C14 to C20 |
| `name.kcs` | the construction set: what reconstructs | the model of the two-part code, paid once for the set: the fixed pattern, the tables, the lift and the coder's forms, each frame's offsets, the parent's recorded parse, and the seal roots of the other two | C2, C21 |

A count of uniform bit planes is not the noise floor (the table, "What F4 says"). The floor is the entropy of each voxel's noise at its own level, and the `.knf` holds what states it.

**The baseline holds.** kcr's bytes on each set are already measured (the table and the ledger). The split removes the noise from the crystal and does not make the coder worse. The three files of a set together take no more bytes than kcr's measured baseline on that set, byte counts against byte counts. Every frame decodes exactly. The ledger enters a split that costs bytes against the baseline as refuted, with its number.

**The split conserves information (C11).** The split of a frame into its structure and its noise is a bijection in exact integers, and throws nothing away. Each frame maps to exactly one pair, and the pair maps back to exactly that frame. The crystal and the floor thus hold exactly the frame's information together, and the recombined frame equals the source bit for bit. No build takes a split that is not a bijection. Each build proves the round trip on every frame it writes.

**The floor is the test of the cut.** Irreducible noise has no shorter description. Thus no coder takes bytes off the `.knf`'s noise. Each build runs coders at it as a check. A coder that shortens it found structure, and that structure moves into the crystal. The cut then moves, and the ledger enters what the coder took and where the cut went.

| item | what it is | status |
|---|---|---|
| R1 | the crystal's host pieces in C: krep, `crc.h`, the seal's host half inline beside its digest, and `engine_seal`, `engine_source`, `engine_listing`, `engine_files`, `engine_zarr` as `.c` with the C header `engine_crystal.h`. The engine compiles them with cc in its C sources, and arto links the same objects. `engine_device.cu` holds the device query for the engine, and `engine_no_device.c` holds it for a program with no part of the device | built: the five, `engine_crystal.c`, `engine_error.c` (the error latch), the host reads of `.stack` (`stack.c`) and the seal's signum and level key, header-inline beside its digest, compile as C11 with every warning and none reported. The engine links them, 208 objects, each moved symbol defined once |
| R2 | the crystal's per-file sequence out of the engine's report loop into shared C, one function each for the ingest, the load and the parent's write, each taking the crystal's path. | built in `engine_crystal.c`: `entry_crystal_ingest`, `entry_crystal_loaded`, `entry_view_opened` and `entry_parent_filed`, each by the crystal's path; the engine's set calls name the path and call them |
| R3 | arto's command line: compress by default, `-d`, `-t`, `-l`, `-o`, `-c`, `-k`, `-f`, `-T` threads, `-v` and `-q`, and effort levels. Every output sealed, and every write read back and checked before the program says it is done | built: compress, `-d`, `-t`, `-l`, `-o`, `-m`, `-a`, `-n` and `-f`, 381,072 bytes, no C library. One RSNA knee series of 24 slices, 1 x 24 x 512 x 512: 6,656,399 bytes of 12,582,912, sealed, read back and rebuilt, 4.2 s and 93,168 KB peak RSS on the Pi with no device; `-d` writes its 24 members, each equal byte for byte to the zip's. `-c`, `-k`, `-T` and effort levels not built |
| R4 | the `.kcr` coded frame by frame: each frame resets its model and reads no other frame. The frames thus code and decode on the job ring of the command line (`threads.c`), a frame to a worker by one atomic add, with no lock. The `.kcs` holds each frame's form and offset | measured in bench_kcr: HeLa sequence 01, 92 frames, 14,132 ms on 1 thread and 3,685 ms on 4, each frame equal to the single stream's bytes; peak RSS 8.7 MB a thread (ledger, 2026-12-14). Not built in arto |
| R5 | the `.kcs` as a krep file: the coder's forms, the frame offsets, the parse and the roots, written and read back by krep beside the construction set of the compiler's forms (`kcs.h`) | not built |
| R6 | the `.knf` as the floor: the irreducible noise taken out of each frame, at its own length and checked by coders that none shortens it, beside the exact sums of `noise_detector` per sample and the transfer line read from them (C7, C18), written by krep's noise floor type. The set's three files are measured against kcr's baseline bytes on the same set before the split ships. The entropy history now writes that type under `.oapx` (`engine_entropy_set`), which breaks the stem rule; the two get their own suffixes | not built; the suffix defect is open. Measured: the even mantissa bits are no cut. A counting coder shortens them on HeLa, bp2 and at (the ledger, 14 December) |
| R7 | the seal over the set: each file its own root, the `.kcs` holds the roots of the `.kcr` and the `.knf`, and a check of the set verifies all three | not built |
| R8 | bridges for every parent, byte-exact by the encoder's recorded parse, never a whole member or a pixel fallback: the DICOM zip (built in the engine), then zarr and the zip family (deflate, zlib, gzip, blosc, zstd, lz4 and its frame, snappy), then TIFF, HDF5 and Parquet. Each with a CRC check and a test that writes the parent back | DICOM and FITS built in the engine. FITS has a reader (`includes/formats/fits`) and a bridge that keeps the file less its image as side bytes. `fits_read_check` passes 74 checks, and every FITS file of the corpus comes back from arto byte for byte. The rest not built. Open defect: the TIFF reader takes every page as a plane and refuses pages of other sizes. A cloud-optimized GeoTIFF (Sentinel-2 L2A) holds its overviews as pages of reduced resolution (NewSubfileType, tag 254), and the reader refuses it |
| R9 | `imp arto` in the command line, from commands.json, on the same code as the program | not built |
| R10 | the coder on the floor's counts: the `.kcr`'s values coded against counts from the `.knf`'s functionals in place of kcr's own adaptive contexts (F5, C13). The coder then spends bits only on departure. Each dataset's size entered in the table against F4 | theory: waits on the functionals (step 3 of "Order of work") |
