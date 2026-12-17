#!/usr/bin/env python3
# Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""Tile-compressed FITS files written by astropy, which carries cfitsio's own tile algorithms, as third-party streams
for the engine's FITS reader and bridge.

    python3 -I utils/test/includes/formats/fits/fits_tiled_made.py <folder>

The files cover what the corpus lacks. They hold Rice at every BYTEPIX and a BLOCKSIZE of 16, tiles across rows and
over a cube, GZIP_2, and lossless gzip of floats. They hold PLIO masks, H-compress lossless and quantized with and
without smoothing, quantized and dithered floats with and without NaN, and NOCOMPRESS. Each file then goes through
arto -f and arto -d, and the file written back must equal the file written here byte for byte.
"""
import sys

import numpy as np
from astropy.io import fits

folder = sys.argv[1]
rng = np.random.default_rng(12345)

# a smooth field with noise and a few hot pixels, in several widths
y, x = np.mgrid[0:97, 0:131]
field = 1000.0 + 300.0 * np.sin(x / 17.0) * np.cos(y / 23.0) + rng.normal(0.0, 8.0, size=x.shape)
field[10, 20] = 60000.0
field[50, 70] = -2000.0


def write(name, data, **options):
    hdu = fits.CompImageHDU(data=data, **options)
    fits.HDUList([fits.PrimaryHDU(), hdu]).writeto(folder + "/" + name, overwrite=True)
    print(name, data.dtype, data.shape, options)


i16 = np.clip(field, -32768, 32767).astype(np.int16)
u16 = np.clip(field + 2000.0, 0, 65535).astype(np.uint16)
u8 = np.clip(field / 300.0, 0, 255).astype(np.uint8)
i32 = (field * 1000.0).astype(np.int32)
f32 = field.astype(np.float32)
f64 = field.astype(np.float64)
cube = np.stack([i16, i16 + 7, i16 // 2], axis=0)

write("rice_i16_rows.fits", i16, compression_type="RICE_1")
write("rice_i16_tiles.fits", i16, compression_type="RICE_1", tile_shape=(16, 32))
write("rice_u16.fits", u16, compression_type="RICE_1", tile_shape=(13, 131))
write("rice_u8_bytepix1.fits", u8, compression_type="RICE_1")
write("rice_i32.fits", i32, compression_type="RICE_1", tile_shape=(10, 131))
write("rice_block16.fits", i16, compression_type="RICE_1", tile_shape=(16, 131))
write("rice_cube.fits", cube, compression_type="RICE_1", tile_shape=(1, 20, 131))
write("gzip1_i16.fits", i16, compression_type="GZIP_1")
write("gzip2_i16.fits", i16, compression_type="GZIP_2", tile_shape=(20, 131))
write("gzip2_i32.fits", i32, compression_type="GZIP_2")
write("gzip1_f32_lossless.fits", f32, compression_type="GZIP_1", quantize_level=0.0)
write("gzip2_f64_lossless.fits", f64, compression_type="GZIP_2", quantize_level=0.0)
write("plio_u8.fits", u8, compression_type="PLIO_1")
write("plio_i16_mask.fits", (i16 > 1000).astype(np.int16) * 5, compression_type="PLIO_1", tile_shape=(20, 131))
write("hcomp_i16_lossless.fits", i16, compression_type="HCOMPRESS_1", hcomp_scale=0, tile_shape=(97, 131))
write("hcomp_i16_rows.fits", i16, compression_type="HCOMPRESS_1", hcomp_scale=0, tile_shape=(31, 131))
write("hcomp_i32.fits", i32, compression_type="HCOMPRESS_1", hcomp_scale=0, tile_shape=(31, 131))
write("hcomp_u8.fits", u8, compression_type="HCOMPRESS_1", hcomp_scale=0, tile_shape=(40, 131))
write("hcomp_scaled.fits", i16, compression_type="HCOMPRESS_1", hcomp_scale=3, hcomp_smooth=1,
      tile_shape=(31, 131))
write("hcomp_scaled_nosmooth.fits", i16, compression_type="HCOMPRESS_1", hcomp_scale=2, hcomp_smooth=0,
      tile_shape=(64, 131))
write("rice_f32_quant.fits", f32, compression_type="RICE_1", quantize_level=16.0)
write("rice_f32_dither.fits", f32, compression_type="RICE_1", quantize_level=16.0, quantize_method=1,
      dither_seed=42)
write("rice_f64_quant.fits", f64, compression_type="RICE_1", quantize_level=8.0, tile_shape=(20, 131))
write("hcomp_f32_quant.fits", f32, compression_type="HCOMPRESS_1", quantize_level=16.0, hcomp_scale=0,
      tile_shape=(97, 131))
nan = f32.copy()
nan[3:9, 4:40] = np.nan
write("rice_f32_nan.fits", nan, compression_type="RICE_1", quantize_level=16.0)
write("nocompress_i16.fits", i16, compression_type="NOCOMPRESS")
