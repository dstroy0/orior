# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# art_sources.sh, sourced after host_example.sh. It names the shared sources that the art examples need past the
# instruments. They are the drawn scene of sound, the reader of a corpus of bytes, and the formats of a picture.
HOST_EXAMPLE_ALSO=(examples/sound/drawn_scene.c examples/any_corpus/byte_corpus.c
    deps/export/includes/formats/png/png.c deps/export/includes/formats/jpeg/jpeg.c
    deps/export/includes/formats/jpeg/jpeg_write.c deps/export/includes/codecs/deflate/deflate_zlib.c
    deps/export/includes/codecs/deflate/deflate_libdeflate.c
    deps/base/includes/formats/tiff/tiff_bridge.c deps/base/includes/formats/tiff/tiff_derived.c
    deps/base/includes/formats/tiff/tiff_io.c deps/base/includes/formats/tiff/tiff_metadata.c
    deps/base/includes/formats/tiff/tiff_page.c deps/base/includes/formats/tiff/tiff_read.c
    deps/base/includes/formats/tiff/tiff_replay.c deps/base/includes/formats/tiff/tiff_shard.c
    deps/base/includes/codecs/ljpeg/ljpeg.c deps/base/includes/codecs/zstd/zstd_libzstd.c
    deps/base/includes/codecs/zstd/zstd_libzstd_entropy.c deps/export/includes/codecs/zstd/zstd_bits.c
    deps/export/includes/codecs/zstd/zstd_encode.c deps/export/includes/codecs/zstd/zstd_frame.c
    deps/export/includes/codecs/zstd/zstd_literals.c)
