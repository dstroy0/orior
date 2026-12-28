# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# build_sources.sh, sourced by a build script. It takes the lists of base and of tessera from deps. It adds the
# k-formats and the include folders of orior to them. exact_types.sh of base tells what each list is for.
#
#     source includes/build_sources.sh
if [ -z "${ORIOR_BUILD_TOP:-}" ]; then
    ORIOR_BUILD_TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
    # the objects go into the build folder of orior, and the cache of the objects follows its headers
    SHARED_OBJECTS_TOP="$ORIOR_BUILD_TOP"
    FILE_DEFS_OWN=("$ORIOR_BUILD_TOP/includes/file_defs/kfile_lines/kfile_lines.c"
        "$ORIOR_BUILD_TOP"/includes/file_defs/kqr/kqr_record/*.c
        "$ORIOR_BUILD_TOP"/includes/file_defs/{ksc/ksc,kdm/kdm,krf/krf}.c)
    FILE_DEFS_OWN_FOLDERS=(-I "$ORIOR_BUILD_TOP/includes" -I "$ORIOR_BUILD_TOP/deps/window/includes"
        -I "$ORIOR_BUILD_TOP/deps/arto/includes" -I "$ORIOR_BUILD_TOP/deps/tessera/includes")
    source "$ORIOR_BUILD_TOP/deps/base/includes/base/exact_types/exact_types.sh"
    source "$ORIOR_BUILD_TOP/deps/tessera/includes/compute/tessera/tessera_sources.sh"
    # the probe of the lstar interface: its fault rule, over the programs of the platform
    PLATFORM_PROBE=("$ORIOR_BUILD_TOP"/includes/platform/{windows/windows_probe,posix/posix_probe}.c "${PLATFORM_PROGRAMS[@]}")
fi
