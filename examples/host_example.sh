#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# host_example.sh, sourced by the build script of a folder of examples. It has host_example, which builds one
# C example of the folder with the instruments that it calls and runs it.
#
#     HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)"
#     source "$HERE/../host_example.sh"
#     host_example "$HERE" "$@"
#
# The test of a folder calls host_examples_built, which builds each example and runs none:
#
#     host_examples_built "$HERE"
#
# The compiler is CC where the environment names one, else cc. BUILD_ONLY=1 builds the example and runs nothing. A
# folder keeps the sources that its examples share beside its build script. HOST_EXAMPLE_ALSO names the shared sources
# of another folder that it needs, from the top of the tree. HOST_EXAMPLE_STAGES is the pattern of the folders that hold
# the programs. Without one, a folder of programs has a number first in its name.

# The path as the shell writes it. A program of Windows can hand over D:/ for /d/, and an object cannot have a colon in
# its name
TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd -P)"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"

# The instruments of the examples, each a folder of includes/compute/instrument with one source of its name
HOST_EXAMPLE_INSTRUMENTS=(bit_volume byte_pairs clustering corpus_gate crystal_deposit crystal_grid crystal_symmetry
    dimension_count dispersion element_ledger english_sift exact_decimal exact_period exact_rational fourier indic_text
    interlinear_gloss language_family match_rate pcg64 phase_background phase_energy protein_model protein_shape
    sequence_period shaped_field sound_code space_curve spectral_exponent symbol_entropy symbol_web symmetric_eigen
    text_archive text_corpus text_marks treebank unicode_class unicode_form value_levels word_length word_profile)
HOST_EXAMPLE_ALSO=()
HOST_EXAMPLE_STAGES="[0-9]*"

# The example $2 of the folder $1, built and run with the arguments after its name. The sources that the examples share
# compile one time for these words, and each example links their objects (shared_objects.sh)
host_example()
{
    local here="$1"
    local name="${2:-}"
    local folder
    local program
    local one
    folder="$(basename "$here")"
    program="$(ls "$here"/*/"$name.c" 2> /dev/null | head -1)"
    if [ -z "$name" ] || [ -z "$program" ]; then
        echo "usage: build_$folder.sh NAME [arguments], with NAME one of:"
        for one in "$here"/*/*.c; do
            echo "  $(basename "$one" .c)"
        done
        return 2
    fi
    shift 2
    # One folder for each platform. A Linux shell and a Windows shell can share this tree, and neither runs the binary
    # of the other
    local out
    out="$TOP/build/$folder/$(uname -s | tr "[:upper:]" "[:lower:]")"
    mkdir -p "$out"
    local sources=("$TOP/examples/0_experimental/exact_zeta/zeta_shuffle.c")
    for one in "$here"/*.c; do
        [ -f "$one" ] && sources+=("$one")
    done
    for one in "${HOST_EXAMPLE_ALSO[@]+"${HOST_EXAMPLE_ALSO[@]}"}"; do
        sources+=("$TOP/$one")
    done
    for one in "${HOST_EXAMPLE_INSTRUMENTS[@]}"; do
        sources+=("$TOP/includes/compute/instrument/$one/$one.c")
    done
    sources+=("$TOP/includes/compute/instrument/crystal_deposit/crystal_text.c")
    sources+=("$TOP"/deps/base/includes/codecs/zip/zip_{archive,index}.c
        "$TOP/deps/export/includes/codecs/zip/zip_crc.c" "$TOP"/deps/export/includes/codecs/inflate/inflate*.c
        "$TOP/deps/export/includes/base/arith/arith.c" "$TOP/deps/export/includes/text/utf8/utf8.c"
        "${EXACT_TYPES_INTEGERS[@]}" "${FILE_DEFS_LINEA[@]}" "${EXACT_TYPES_PLATFORM[@]}" "${EXACT_TYPES_CARCER[@]}")
    HOST_EXAMPLE_WORDS=("${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Wno-missing-field-initializers
        "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" "${EXACT_TYPES_FLAGS[@]}")
    shared_objects_built HOST_EXAMPLE_WORDS "${sources[@]}" || return 1
    "${HOST_EXAMPLE_WORDS[@]}" -o "$out/$name" "$program" "${SHARED_OBJECTS[@]}" "${EXACT_TYPES_LIBRARIES[@]}" ||
        return 1
    if [ "${BUILD_ONLY:-0}" = "1" ]; then
        echo "  built $out/$name"
        return 0
    fi
    # The programs read their corpora from the top of the tree
    cd "$TOP" || return 1
    "$out/$name" "$@"
}

# Every C example of the folder $1 built, and none of them run. Each build is one check
host_examples_built()
{
    local here="$1"
    local checks=0
    local failed=0
    local program
    local name
    for program in "$here"/$HOST_EXAMPLE_STAGES/*.c; do
        name="$(basename "$program" .c)"
        checks=$((checks + 1))
        if BUILD_ONLY=1 host_example "$here" "$name"; then
            echo "  ok   $name builds"
        else
            echo "  FAIL $name does not build"
            failed=$((failed + 1))
        fi
    done
    echo "  $(basename "$here") builds: $checks checks, $failed failed"
    [ "$failed" -eq 0 ]
}
