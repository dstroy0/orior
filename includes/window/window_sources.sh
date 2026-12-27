# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# window_sources.sh: sourced by the build of a program. It holds the list of the sources of window, which use base alone.
# WINDOW_TOP is the folder that holds the includes of window, wherever the program keeps it.
WINDOW_TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"

# every source of window that a program links, into WINDOW_SOURCES
window_sources_found() {
    local includes="$WINDOW_TOP/includes" source
    WINDOW_SOURCES=()
    while IFS= read -r source; do
        WINDOW_SOURCES+=("$source")
    done < <(find "$includes/window" "$includes/graphics/frame_buffer" "$includes/graphics/glass" \
                  "$includes/graphics/compositor" "$includes/graphics/vector" -name '*.c' | sort)
}

# The body of the system `target` for a window, into WINDOW_BODY: its window and its pads. The libraries that the body
# links go into WINDOW_LIBRARIES
window_body_of() {
    local target="$1" platform="$WINDOW_TOP/includes/platform"
    case "$target" in
        *windows*)
            WINDOW_BODY=("$platform/windows/windows_window.c" "$platform/windows/windows_pad.c")
            WINDOW_LIBRARIES=(-lgdi32 -ldwmapi -ld3d12 -ldxgi -ldxguid -lhid) ;;
        # the window of macOS reaches AppKit through the runtime of Objective-C, and links the frameworks it calls
        *darwin*)
            WINDOW_BODY=("$platform/posix/macos/macos_window.c" "$platform/posix/macos/macos_pad.c")
            WINDOW_LIBRARIES=(-lobjc -framework AppKit -framework QuartzCore -framework CoreGraphics
                              -framework CoreFoundation -framework IOKit) ;;
        # the window of Linux speaks the X protocol through its own client, and links no library of X
        *)
            WINDOW_BODY=("$platform/posix/linux"/{x11_window,x11_wire,x11_wire_requests,linux_pad}.c)
            WINDOW_LIBRARIES=() ;;
    esac
}
