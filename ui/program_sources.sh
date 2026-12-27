# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# program_sources.sh: sourced by the build of a program after library.sh. It holds the list of every source that a
# program links. That is the sources of base and of window, and the folders of the programs and of reddo.
source "$TOP/includes/window/window_sources.sh"

# every source of includes that a program links, into LIBRARY_SOURCES
library_sources_found() {
    local source
    base_sources_found
    window_sources_found
    LIBRARY_SOURCES=("${BASE_SOURCES[@]}" "${WINDOW_SOURCES[@]}")
    while IFS= read -r source; do
        LIBRARY_SOURCES+=("$source")
    done < <(find "$TOP/includes/develop"/{code,compile_db,container,coverage,debug,deploy,editor,executables,install} \
                  "$TOP/includes/develop"/{jupyter,rings,runner,runs,sea,servers,terminal,toolchains,tools} \
                  "$TOP/includes/compute/learn" "$TOP/includes/compute/tessera_service" \
                  "$TOP/includes/reddo/physics" "$TOP/includes/reddo/audio" "$TOP/includes/reddo/reddo2d" \
                  -name '*.c' -not -name '*_audio.c' | sort)
    # the engine's context coder and its tower on the host: the suites of the engine's compression and tower link them
    # from here
    LIBRARY_SOURCES+=("$TOP/includes/codecs/kcr"/kcr_*.c "$TOP/includes/codecs/kcr/compression_context.c"
                      "$TOP/includes/codecs/tower/tower_host.c")
}

# the toolchains that the programs know, which library_bundled bundles
LIBRARY_TOOLCHAINS="$TOP/includes/develop/toolchains/toolchains.json"
