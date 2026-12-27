# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# base_sources.sh: sourced by the build of a program. It holds the list of the sources of base, which use no other part.
# BASE_TOP is the folder that holds the includes of base, wherever the program keeps it.
BASE_TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"

# every source of base that a program links, into BASE_SOURCES
base_sources_found() {
    local includes="$BASE_TOP/includes" source
    BASE_SOURCES=()
    while IFS= read -r source; do
        BASE_SOURCES+=("$source")
    done < <(find "$includes/base/arith" "$includes/base/sort" "$includes/base/system_calls" "$includes/base/job_ring" \
                  "$includes/base/pool" "$includes/base/container" "$includes/graphics/font" "$includes/graphics/raster" \
                  "$includes/program/command_line" "$includes/program/machine" "$includes/text" "$includes/network/tls" \
                  "$includes/network/comms" "$includes/file_defs/qry/writer" "$includes/codecs/zstd" "$includes/codecs/inflate" \
                  "$includes/codecs/deflate" -name '*.c' -not -path '*/regexp/platform/*' | sort)
    # The calls into the system, from the folders of the platform. They are the files of each system, but not those of
    # the probe and the window, which other parts link
    while IFS= read -r source; do
        BASE_SOURCES+=("$source")
    done < <(find "$includes/platform/windows" "$includes/platform/posix" -name '*.c' -not -name '*_probe.c' \
                  -not -name '*_mmio_read.c' -not -name '*_driver_events.c' -not -name '*_window.c' -not -name 'x11_*.c' \
                  -not -name '*_pad.c' -not -name '*_gcov.c' | sort)
    BASE_SOURCES+=("$includes"/platform/{folder_watch,platform_shared,platform_pool,platform_file,platform_process}.c)
    BASE_SOURCES+=("$includes/file_defs/qry/qry_read.c" "$includes/file_defs/qry/qry_writer_files.c"
                   "$includes/file_defs/ksg/ksg_seal.c" "$includes/file_defs/ksg/ksg_writing.c")
    # BLAKE3 names each payload of the remote link. X25519 and Ed25519 are for the keys of its ssh, and ChaCha20 and
    # Poly1305 for its cipher
    BASE_SOURCES+=("$includes/codecs/blake3/blake3.c" "$includes/codecs/ed25519/ed25519.c"
                   "$includes/codecs/sha512/sha512.c" "$includes/codecs/chacha20/chacha20.c")
    # the CRC and the writer of a ZIP archive, and the base64 of the data in a text
    BASE_SOURCES+=("$includes/codecs/zip/zip_crc.c" "$includes/codecs/zip/zip_write.c" "$includes/codecs/base64/base64.c")
    # the formats of files: the settings, the images, the animations, the sounds and the pages
    BASE_SOURCES+=("$includes/formats/cfg_json/cfg_json.c" "$includes/formats/png"/{png,png_write,apng}.c
                   "$includes/formats/ico/ico_write.c" "$includes/formats/jpeg"/{jpeg,jpeg_write}.c
                   "$includes/formats/gif/gif.c" "$includes/formats/avi/avi.c" "$includes/formats/mov/mov.c"
                   "$includes/formats/psd"/{psd,psd_read}.c "$includes/formats/mp3/mp3.c"
                   "$includes/formats/ogg"/{ogg,vorbis_setup,vorbis_block}.c "$includes/formats/pdf"/pdf_*.c)
    BASE_SOURCES+=("$includes/base/exact_types/integers"/exact_integer_{add,limbs,multiply,divide,gcd,decimal,hash,line}.c)
}
