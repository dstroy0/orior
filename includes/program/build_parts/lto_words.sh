# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# lto_words.sh: sourced by build.sh and the scripts that link what it builds, with CC and TOP set. Every object is
# bitcode, and the link optimizes every program whole. Thus a call through a guard folds across files, and what a check
# runs is what ships. LTO_WORDS is what a compile takes, LINK_WORDS what a link takes. The optimized modules stay under
# build/lto_cache, and a link reads back what it shares with the link before it.
LTO_CACHE="$TOP/build/lto_cache"
# GCC's link-time optimization is one flag on both sides. Clang's is thin, and lld links it where the system's linker is
# not Apple's. Apple's linker optimizes at its link itself
case "$CC" in
    *gcc*) LTO_WORDS=(-flto); LINK_WORDS=(-flto) ;;
    *) LTO_WORDS=(-flto=thin); LINK_WORDS=(-flto=thin)
       case "$(uname -s)" in
           # lld by its name, which clang's MSVC driver runs as lld-link
           MINGW*|MSYS*|CYGWIN*)
               LINK_WORDS+=(-fuse-ld=lld "-Wl,/lldltocache:$(cygpath -m "$LTO_CACHE")"
                   "-Wl,/lldltocachepolicy:cache_size_bytes=8g") ;;
           Darwin) LINK_WORDS+=("-Wl,-cache_path_lto,$LTO_CACHE") ;;
           # lld where the machine has it, on PATH or beside the compiler, under its plain name or a versioned one, the
           # newest first. Else the system's linker, which links thin LTO through the compiler's plugin
           *) lld=""
              for name in ld.lld ld.lld-21 ld.lld-20 ld.lld-19 ld.lld-18 ld.lld-17; do
                  found="$(command -v "$name" 2>/dev/null || true)"
                  [ -n "$found" ] || { beside="$(dirname "$(command -v "$CC")")/$name"; [ -x "$beside" ] && found="$beside"; }
                  if [ -n "$found" ]; then lld="$found"; break; fi
              done
              if [ -n "$lld" ]; then
                  LINK_WORDS+=("-fuse-ld=$lld" "-Wl,--thinlto-cache-dir=$LTO_CACHE"
                      "-Wl,--thinlto-cache-policy=cache_size_bytes=8g")
              fi ;;
       esac ;;
esac
mkdir -p "$LTO_CACHE"
# A power loss can leave a cache entry with its name and no bytes. The linker reads an empty entry as a module with no
# symbols, and every link that takes it fails with undefined symbols. Thus the build deletes each empty entry, and the
# linker writes the entry again.
#
# A power loss ends the boot that it cuts short. Thus the build looks once a boot, at the first build after the machine
# starts. The file .scanned holds the time of the last look. The build looks where the machine's start is later than
# that, or where the build knows neither its start nor the file. The look reads every entry of the cache, which holds
# many
lto_booted=""
if [ -r /proc/uptime ]; then
    lto_booted=$(( $(date +%s) - $(cut -d. -f1 /proc/uptime) ))
elif lto_boot="$(sysctl -n kern.boottime 2>/dev/null)"; then
    lto_booted="$(printf '%s\n' "$lto_boot" | sed -n 's/.*sec = \([0-9]*\).*/\1/p')"
fi
lto_scanned="$LTO_CACHE/.scanned"
lto_looked="$(stat -c %Y "$lto_scanned" 2>/dev/null || stat -f %m "$lto_scanned" 2>/dev/null || true)"
if [ -z "$lto_booted" ] || [ -z "$lto_looked" ] || [ "$lto_looked" -lt "$lto_booted" ]; then
    find "$LTO_CACHE" -type f -size 0 -delete
    touch "$lto_scanned"
fi
