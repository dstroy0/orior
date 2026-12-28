# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# build_needs.sh: build.sh sources this file, with TOP, CC, AR, OBJCOPY and lld set. The function build_needs_met finds
# the programs, headers and submodules that the build needs. When the machine does not have one, it gives the developer
# a list and the command that installs each part. Then the build stops before it compiles a file.
#
# The script utils/test/window_host_probe.sh finds the package manager. The window of Linux needs no X11 header: it
# speaks the X protocol through deps/window/includes/platform/posix/linux/x11_wire.c. The table
# utils/test/window_packages.tsv gives the package for each program and header. The table utils/test/window_managers.tsv
# gives the install command of each manager. The script harness_build.py shows each line that starts with NEEDS_MARK.
# Thus the harness shows the full list.
NEEDS_MARK="  needs:"
NEEDS_PACKAGES="$TOP/utils/test/window_packages.tsv"
NEEDS_MANAGERS="$TOP/utils/test/window_managers.tsv"

# The cell of the table "$1" in the row that starts with "$2", in the column that the head line names "$3". A cell
# of "-" gives an empty line.
needs_cell() {
    local table="$1" key="$2" field="$3"
    awk -F'\t' -v key="$key" -v field="$field" '
        NR == 1 { for (i = 1; i <= NF; i++) if ($i == field) column = i; next }
        $1 == key && column && $column != "-" { print $column }' "$table"
}

# A zero exit when the program "$1" is on PATH or in the folder of the compiler. Clang finds lld-link in its own folder.
needs_found() {
    local program="$1" folder
    command -v "$program" > /dev/null 2>&1 && return 0
    folder="$(dirname "$(command -v "$CC" 2> /dev/null || echo .)")"
    [[ -x "$folder/$program" ]] || [[ -x "$folder/$program.exe" ]]
}

# The check of the submodules, which the build runs before it reads a file of one. A non-zero exit tells that the
# checkout does not have a submodule
needs_submodules_met() {
    local name absent=()
    for name in mmgr embedded_types base window arto tessera; do
        [[ -n "$(ls -A "$TOP/deps/$name" 2> /dev/null)" ]] || absent+=("deps/$name")
    done
    if [[ "${#absent[@]}" -eq 0 ]]; then
        return 0
    fi
    echo "$NEEDS_MARK The build cannot start. This checkout does not have these submodules: ${absent[*]}"
    echo "$NEEDS_MARK To get them, run this command:"
    echo "$NEEDS_MARK   git -C \"$TOP\" submodule update --init"
    echo "$NEEDS_MARK Then run the build again."
    return 1
}

# The check. "$1" is 1 for a build of the window, and "$2" is the target. A non-zero exit tells that the machine does
# not have a part.
build_needs_met() {
    local window="$1" target="$2"
    local names=() reasons=()
    if ! needs_found "$CC"; then
        names+=("$(basename "$CC")"); reasons+=("the compiler of each source")
    fi
    if ! needs_found cmake; then
        names+=(cmake); reasons+=("the build of MMgr for the target")
    fi
    if ! needs_found ninja; then
        names+=(ninja); reasons+=("the build tool that CMake runs")
    fi
    if ! needs_found "$AR"; then
        names+=(ar); reasons+=("the archive of the objects that the bundler links")
    fi
    case "$target" in
        *windows* | *darwin*) ;;
        *)
            if ! needs_found "$OBJCOPY"; then
                names+=(objcopy); reasons+=("the copy of the debug information of each program into a file next to it")
            fi ;;
    esac
    case "$target" in
        *windows*)
            if ! needs_found lld-link; then
                names+=(lld-link); reasons+=("the linker of a Windows target")
            fi
            if [[ "$window" = 1 ]] && ! needs_found llvm-rc; then
                names+=(llvm-rc); reasons+=("the compiler of the icon of the window")
            fi ;;
        *) ;;
    esac
    local probed manager
    probed="$(bash "$TOP/utils/test/window_host_probe.sh")"
    manager="$(printf '%s\n' "$probed" | awk -F'\t' '$1 == "manager" { print $2 }')"

    # Without lld, clang links thin LTO through the system linker and the LTO plugin of clang. Not every system has
    # the plugin. Thus the check gives a note, and the build continues.
    if [[ "$(uname -s)" = Linux ]] && [[ "$CC" != *gcc* ]] && [[ -z "${lld:-}" ]]; then
        echo "$NEEDS_MARK This machine does not have ld.lld. The link uses the system linker and the LTO plugin of clang."
        echo "$NEEDS_MARK If the link fails, install lld: $(needs_line "$manager" lld)"
    fi

    if [[ "${#names[@]}" -eq 0 ]]; then
        return 0
    fi
    echo "$NEEDS_MARK The build cannot start. This machine does not have these parts:"
    local i
    for i in "${!names[@]}"; do
        echo "$NEEDS_MARK   ${names[$i]}: ${reasons[$i]}"
    done
    echo "$NEEDS_MARK To get them, run these commands:"
    needs_line "$manager" "${names[@]}" | while IFS= read -r line; do
        echo "$NEEDS_MARK   $line"
    done
    local note
    note="$(needs_cell "$NEEDS_MANAGERS" "$manager" note)"
    [[ -z "$note" ]] || echo "$NEEDS_MARK $note"
    echo "$NEEDS_MARK Then run the build again."
    return 1
}

# The install command of the manager "$1" for the programs and headers after it, one command on each line. A name
# without a package from that manager goes on a line of its own, for the developer to install.
needs_line() {
    local manager="$1"
    shift
    local install each packages=() others=() name package
    install="$(needs_cell "$NEEDS_MANAGERS" "$manager" install)"
    each="$(needs_cell "$NEEDS_MANAGERS" "$manager" each)"
    for name in "$@"; do
        package="$(needs_cell "$NEEDS_PACKAGES" "$name" "$manager")"
        if [[ -z "$install" ]] || [[ -z "$package" ]]; then
            others+=("$name")
        elif [[ " ${packages[*]:-} " != *" $package "* ]]; then
            packages+=("$package")
        fi
    done
    if [[ "${#packages[@]}" -gt 0 ]]; then
        if [[ "$each" = yes ]]; then
            for package in "${packages[@]}"; do
                echo "${install//%s/$package}"
            done
        else
            echo "${install//%s/${packages[*]}}"
        fi
    fi
    if [[ "${#others[@]}" -gt 0 ]]; then
        echo "install these parts yourself: ${others[*]}"
    fi
}
