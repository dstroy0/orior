# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# engine_zarr_stores.py: zarr v2 stores that zarr-python 2 itself writes, for engine_zarr_check to put through arto.
#
#     python3 -I engine_zarr_stores.py <folder>
#
# Each store is an OME-NGFF image in <folder>/<name>.zarr. The file stores.txt there names each with what arto must do
# with it. The word bridge means that every file must come back byte for byte, and none that the store has no
# bridge. The chunks come from the c-blosc that numcodecs carries, outside this tree.
import os
import sys

import numcodecs
import numpy as np
import zarr

if not zarr.__version__.startswith("2."):
    print("  FAIL: zarr-python is %s, and the stores need zarr-python 2" % zarr.__version__)
    sys.exit(3)

folder = sys.argv[1]
os.makedirs(folder, exist_ok=True)
rng = np.random.default_rng(1872)


def smooth(shape, dtype):
    # a smooth field with a little noise, as a microscope's planes hold, in the range of the type
    grids = np.meshgrid(*[np.arange(n) for n in shape], indexing="ij")
    field = 1000 + 300 * np.sin(grids[-1] / 9.0) * np.cos(grids[-2] / 7.0) + 40 * grids[0]
    field = field + rng.integers(0, 8, size=shape)
    top = np.iinfo(dtype).max
    return np.clip(field % (top + 1), 0, top).astype(dtype)


def image(name, data, chunks, compressor, version="0.4", levels=1, separator=".", empty_chunks=True):
    # one OME-NGFF image: its levels halve y and x, and each level is a child array of the root group
    root = zarr.open_group(os.path.join(folder, name + ".zarr"), mode="w")
    datasets = []
    level_data = data
    for level in range(levels):
        root.create_dataset(str(level), data=level_data, chunks=chunks, compressor=compressor, fill_value=0,
                            dimension_separator=separator, write_empty_chunks=empty_chunks)
        datasets.append({"path": str(level)})
        level_data = level_data[..., ::2, ::2]
    multiscale = {"version": version, "datasets": datasets}
    if version not in ("0.1", "0.2"):
        names = "tczyx"[5 - data.ndim:]
        multiscale["axes"] = [{"name": axis, "type": "channel" if axis == "c" else "time" if axis == "t" else "space"}
                              for axis in names]
    root.attrs["multiscales"] = [multiscale]


def blosc(cname, clevel, shuffle):
    return numcodecs.Blosc(cname=cname, clevel=clevel, shuffle=shuffle)


stores = []
# chunks that overhang the edge on y and x, two levels, lz4 at Blosc's default level and byte shuffle
image("lz4_overhang", smooth((2, 3, 5, 70, 90), np.uint16), (1, 1, 2, 32, 40), blosc("lz4", 5, 1), levels=2)
stores.append(("lz4_overhang", "bridge"))
# every level of lz4 and every shuffle, one store each
for clevel in (1, 9):
    for shuffle in (0, 1, 2):
        name = "lz4_l%d_s%d" % (clevel, shuffle)
        image(name, smooth((1, 2, 3, 64, 64), np.uint16), (1, 1, 1, 64, 64), blosc("lz4", clevel, shuffle))
        stores.append((name, "bridge"))
# lz4hc, whose streams keep their sequences in the parse
image("lz4hc", smooth((1, 2, 3, 64, 64), np.uint16), (1, 1, 1, 32, 64), blosc("lz4hc", 9, 1))
stores.append(("lz4hc", "bridge"))
# one byte and four bytes a sample
image("lz4_u1", smooth((1, 3, 1, 100, 100), np.uint8), (1, 1, 1, 50, 50), blosc("lz4", 5, 1))
stores.append(("lz4_u1", "bridge"))
image("lz4_u4", smooth((1, 1, 2, 60, 60), np.uint32), (1, 1, 1, 30, 60), blosc("lz4", 5, 1))
stores.append(("lz4_u4", "bridge"))
# chunks of fill that zarr does not write, and a reader takes as the fill value
sparse = smooth((1, 2, 1, 128, 128), np.uint16)
sparse[:, :, :, :64, :] = 0
image("lz4_missing", sparse, (1, 1, 1, 32, 32), blosc("lz4", 5, 1), empty_chunks=False)
stores.append(("lz4_missing", "bridge"))
# chunk keys in folders
image("lz4_slash", smooth((1, 2, 2, 64, 64), np.uint16), (1, 1, 1, 32, 32), blosc("lz4", 5, 1), separator="/")
stores.append(("lz4_slash", "bridge"))
# noise that Blosc keeps whole, a copied chunk
noise = rng.integers(0, 65536, size=(1, 1, 1, 64, 64)).astype(np.uint16)
image("lz4_copied", noise, (1, 1, 1, 64, 64), blosc("lz4", 5, 0))
stores.append(("lz4_copied", "bridge"))
# OME-NGFF 0.1 names no axes, and its arrays are (t, c, z, y, x)
image("ngff_01", smooth((1, 2, 3, 48, 48), np.uint16), (1, 1, 1, 48, 48), blosc("lz4", 5, 1), version="0.1")
stores.append(("ngff_01", "bridge"))
# blosc of zstd, which the bridge does not code
image("blosc_zstd", smooth((1, 2, 1, 64, 64), np.uint16), (1, 1, 1, 64, 64), blosc("zstd", 5, 1))
stores.append(("blosc_zstd", "none"))

with open(os.path.join(folder, "stores.txt"), "w") as listing:
    for name, answer in stores:
        listing.write("%s %s\n" % (name, answer))
print("  %d stores from zarr-python %s and c-blosc %s" % (len(stores), zarr.__version__,
                                                          numcodecs.blosc.VERSION_STRING))
