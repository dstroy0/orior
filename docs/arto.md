# arto

Arto compresses a source into its crystal, `.kcr`, and writes the source back from it byte for byte. Its code is in [`ui/arto/`](https://github.com/dstroy0/orior/tree/main/ui/arto). It links the crystal's bridges in [`includes/compute/entry/`](https://github.com/dstroy0/orior/tree/main/includes/compute/entry), and it links no C library. It runs the same read, code, seal, read back and bridge as the engine.

There are two builds:

- `deps/arto/ui/arto/build_arto.sh` builds the host program, `build/arto/arto.exe`.
- `deps/arto/ui/arto/build_arto_device.sh` builds the program that codes on the GPU, `build/arto_device/arto.exe`.

The two builds write the same crystal from the same source.

## The command line

| call | what it does |
| --- | --- |
| `arto [-f] [-o <out.kcr>] [-m <member>] [-a <axes>] [-n <channel>] [-M <bytes>] [-P <goal,form,...>] <source>` | compresses a file, or a folder that is one store, such as a zarr |
| `arto -d [-o <folder>] <in.kcr>` | writes the source again |
| `arto -t <in.kcr>...` | checks each crystal |
| `arto -l <in.kcr>...` | reads the head of each crystal |
| `arto -F <folder> [-o <cache>] <in.kcr>...` | mounts the sources at the folder, read only, on Linux |
| `arto -N [-m <member>] [-a <axes>] [-n <channel>] [-P <goal>] <source>` | runs the sieve of the noise catalog over the source and reports the bytes, and writes no file |

The flag `-p` with any call gives the time of each phase after the run. The flag `-s` writes a seal, `.ksg`, beside each file of the crystal. Each call that takes a `.kcr` also takes a shard, `.ksh`.

Arto reads zarr, OME-zarr and N5, TIFF and OME-TIFF, HDF5 and IMS, npy and npz, NRRD, NIfTI, `.stack` and FITS.

## What the coder favors

A crystal's stream takes one of several forms. The words form codes each sample's 16-bit words, and every element has it. The ranks form codes each sample's rank among the element's distinct values, then the table of those values. It holds for an element of 4 or 8 bytes of at most 65,536 values.

The flag `-P` names what the coder favors: at most one goal and the forms it may take, in any order, split by commas.

| goal | what the coder does |
| --- | --- |
| `size`, the default | codes each form of the set, and keeps the fewest bytes |
| `encode` | codes one form: the one whose coder runs over the fewest lanes |
| `decode` | the same rule as `encode`, as the same lanes then decode |

A rule of counts picks the form of `encode` and `decode`, and no clock does. Each run thus writes the same crystal.

The forms are `words`, `ranks`, `flat`, `bytes` and `raw`, and the set holds all where `-P` names none. The words take the tower's code. The `flat`, `bytes` and `raw` forms hold the words in kcr's other codes: the flat code, the byte coder and the bytes as they lie. Under `encode` and `decode` the words keep the tower's code, and the other three code only where the set names no `words`. The words stay where no form of the set holds. For example, `-P decode` favors the decode over every form, and `-P size,words` codes the words alone.

A compress says which forms its crystals kept. The [compression workbook](https://github.com/dstroy0/orior/tree/main/theory/workbooks/compression) gives the bytes and the time of each form.

## Memory

The flag `-M` gives the memory that arto works in. The platform places a pool of that many bytes, and the pool refuses a take past it. Where `-M` names none, the pool is 8 GiB, and the program uses its pages only as it touches them.

An image whose crystal does not fit `-M` goes into a shard, `.ksh`, as a grid of tiles. The shard holds a crystal for each tile and the construction set that they share. A tile that is one value throughout has no crystal. A FITS image of two or more images also goes into a shard.

A FITS image cuts into square tiles. A zarr image cuts into slabs along its first axis: the largest run of planes that fits the budget. A slab reads its zstd chunk as a stream, and so it does not hold the whole chunk. The [compression workbook](https://github.com/dstroy0/orior/tree/main/theory/workbooks/compression) gives the three tile shapes that the zarr tiles tried, and their sizes and times.

Slabs that cut a chunk of any other codec hold it until its last slab. Where those chunks pass `-M`, a note gives the bytes that the run needs. The pool then refuses a run that does not fit, and a larger `-M` codes it.

## The device

The device build keeps the staging region of the device in the host pool. Its tiles thus fit `-M` less that region, and the pool of the device takes the same bytes. A decode or a check on the device takes the `-M` of the compress. The device codes the tiles of a batch in one launch, and it reads and writes through the platform's asynchronous calls.

## The mount

On Linux, `arto -F <folder> <in.kcr>...` serves the sources of the crystals as a folder, read only, through FUSE. The files show at once. Arto writes a source into the cache only when a reader opens one of its files, and a read waits for its own bytes alone. `fusermount3 -u <folder>` unmounts it. Windows and macOS refuse the mount.

## The noise catalog

The catalog of noise categories, the set N\*, holds 45 categories. Each one gives the law of a draw, its support, its memory, the sums that read it, its strip and the shape of its term. A term is a page, a depth along one axis, a list of points or a value for each frame. Of the 45, 18 have no term, and their draws are the floor. The Lean project in [`deps/arto/theory/noise_catalog/`](https://github.com/dstroy0/orior/tree/main/theory/noise_catalog) states the catalog, and the C table in [`includes/compute/instrument/noise_catalog/`](https://github.com/dstroy0/orior/tree/main/includes/compute/instrument/noise_catalog) follows it row for row.

`arto -N` reads the source with 13 readers, each for one kind of term:

1. the mean image, a page;
2. the row bands, a depth along the rows;
3. the column bands, a depth along the columns;
4. the level of each frame;
5. the common step, one value that divides every sample;
6. the ranks of the values, a table of the values that occur;
7. the clipped samples, a list of points at the ends of the range;
8. the impulses, a list of points far from their neighbors;
9. the ranks at each site of the mosaic, a table for each color of a camera's filter;
10. the step with its remainders, a step for each site of the mosaic;
11. the row bands of each output, a median for each row of each output of a detector;
12. the image of each integration, a mean image for each run of reads that share one reset;
13. the ranks in bands of rows, a table for each of 16 bands.

A detector reads its columns through one output or more, and its frames in one integration or more. The samples do not name either count. For the outputs, the sieve tries 1, 2, 4, 8 and 16. It prices each count on a crop from the middle rows of each frame, and takes the least. For the integrations, it takes the t axis of a source that has both t and z. Any other source goes through the same trial with 2, 3 and 4.

The sieve runs in two passes. The first pass tries each reader alone on the source and prices it. The second pass offers the readers again, the cheapest first, each to the field that the kept terms leave.

The coder prices each offer as the kept terms, the new term and the rest. The sieve keeps a term only where the bytes fall. It thus never ends above the crystal of the source. The run then restores the kept terms and compares each sample with the source.

The goal of `-P` picks the readers of the second pass. Under `size`, the default, the second pass offers every reader with a term. A reader that costs bytes alone can still pay after another term. Under `encode` and `decode`, the second pass offers only the readers that paid alone, and the sieve runs faster. `-N` refuses a form in `-P`, since the sieve prices every form.

While the sieve has kept no term, a reader that cost bytes alone goes by with no second price. The field is then still the source, and that price would come out the same.

## What a crystal must beat

No lossless coder may make a crystal smaller. A crystal that xz, zstd or bzip2 can make smaller fails. The workbook's [ledger](https://github.com/dstroy0/orior/blob/main/theory/workbooks/compression/ledger.md) gives each run on the host and on the device, with its bytes and its times.
