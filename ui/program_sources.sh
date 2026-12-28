# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# program_sources.sh: sourced by the build of a program after library.sh. It holds the list of every source that a
# program links. That is the sources of base and of window, and the folders of the programs and of reddo.
source "$TOP/deps/window/includes/window/window_sources.sh"

# every source of includes that a program links, into LIBRARY_SOURCES
library_sources_found() {
    local source
    base_sources_found
    window_sources_found
    LIBRARY_SOURCES=()
    # The programs have rings of their own (develop/rings/rings_own.c). An archive with the default of base too would
    # give a link the first of the two
    for source in "${BASE_SOURCES[@]}" "${WINDOW_SOURCES[@]}"; do
        [[ "$source" = */base/rings/rings_defaults.c ]] || LIBRARY_SOURCES+=("$source")
    done
    while IFS= read -r source; do
        LIBRARY_SOURCES+=("$source")
    done < <(find "$TOP/includes/develop"/{code,compile_db,coverage,debug,deploy,editor,executables,install} \
                  "$TOP/includes/develop"/{jupyter,rings,runner,runs,sea,servers,terminal,toolchains,tools} \
                  "$TOP/includes/program/command_line" "$TOP/includes/compute/learn" "$TOP/deps/tessera/includes/compute/tessera_service" \
                  "$TOP/includes/reddo/physics" "$TOP/includes/reddo/audio" "$TOP/includes/reddo/reddo2d" \
                  -name '*.c' -not -name '*_audio.c' | sort)
}

# the toolchains that the programs know, which library_bundled bundles
LIBRARY_TOOLCHAINS="$TOP/includes/develop/toolchains/toolchains.json"

# a header of orior and of each dep by its path under its includes
for folder in "$TOP/includes" "$TOP/deps/window/includes" "$TOP/deps/arto/includes" "$TOP/deps/tessera/includes"; do
    MMGR_LIBRARY_WORDS+=(-I "$folder")
done
