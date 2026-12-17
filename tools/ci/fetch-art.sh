#!/bin/sh
# Fetch the pinned art archives and verify them (docs/handoff-art-archives.md,
# gdext/README.md "Art archives"). The build never downloads anything (hard
# rule 5); this script, run by hand or by a CI workflow step, is the only
# thing that does. Modelled on tools/ci/fetch-godot.sh.
#
#   tools/ci/fetch-art.sh [--art-dir DIR] [--from DIR] [--set NAME]...
#   tools/ci/fetch-art.sh --print-dir [--art-dir DIR]
#   tools/ci/fetch-art.sh --pin-hash
#
# Reads tools/ci/art-archives.pin: per archive its set, version, size,
# SHA-512 and addresses. Installs each into <art dir>/<set>-v<version>/
# (folders <set>/..., plus the member list SHA512SUMS). The default art dir
# is $HOME/.cache/the-unmapped/assets (%LOCALAPPDATA%\the-unmapped\assets on
# Windows, from Git Bash); it is not moved by UNMAPPED_BUILD_ROOT. For another
# folder pass --art-dir and give CMake -DUNMAPPED_ART_ROOT=<dir>.
#
# --from DIR: use unmapped-art-<set>-v<version>.zip from that local folder
# before any address (how a person without links, or a test, supplies them).
# --set NAME: only that set (repeatable); default every line of the pin file.
# --pin-hash: print the SHA-256 of the pin file (a CI cache key) and exit.
#
# When every file of a set is installed and matches its SHA512SUMS, nothing is
# downloaded or written for that set. If an installed file does not match, or
# an unlisted file is there, the script stops without touching it. An archive
# is checked against the pinned size and SHA-512 before anything is unpacked,
# and every unpacked file against SHA512SUMS before it is moved into place.
# An address UNSET (the pin file's placeholder) is refused with a message.
#
# POSIX sh; runs under Git Bash on Windows. Needs curl (unless --from),
# sha512sum (or shasum), and unzip or Python 3.
# Exit status: 0 success, 1 download or verification failed, 2 usage error.

set -u

me=fetch-art
say() { echo "$me: $*" >&2; }
fail() { echo "$me: error: $*" >&2; exit 1; }
usage_error() { echo "$me: error: $*" >&2; sed -n '7,9p' "$0" | sed 's/^# *//' >&2; exit 2; }

script_dir=$(cd "$(dirname "$0")" && pwd -P) || exit 2
pin=$script_dir/art-archives.pin
[ -f "$pin" ] || fail "pin file $pin not found"

is_windows=no
case $(uname -s 2>/dev/null) in
    MINGW* | MSYS* | CYGWIN*) is_windows=yes ;;
esac
native_path() {
    if [ "$is_windows" = yes ] && command -v cygpath >/dev/null 2>&1; then cygpath -m "$1"; else printf '%s\n' "$1"; fi
}

art_dir=
from=
sets=
print_dir=no
while [ $# -gt 0 ]; do
    case $1 in
        --art-dir) [ $# -ge 2 ] || usage_error "--art-dir needs a value"; art_dir=$2; shift 2 ;;
        --from)    [ $# -ge 2 ] || usage_error "--from needs a value"; from=$2; shift 2 ;;
        --set)     [ $# -ge 2 ] || usage_error "--set needs a value"; sets="$sets $2"; shift 2 ;;
        --print-dir) print_dir=yes; shift ;;
        --pin-hash)
            if command -v sha256sum >/dev/null 2>&1; then tr -d '\r' <"$pin" | sha256sum | awk '{ print $1 }'
            else tr -d '\r' <"$pin" | shasum -a 256 | awk '{ print $1 }'; fi
            exit 0 ;;
        --help | -h) sed -n '2,32p' "$0" | sed 's/^# \{0,1\}//' >&2; exit 0 ;;
        *) usage_error "unknown argument $1" ;;
    esac
done

if [ -z "$art_dir" ]; then
    if [ "$is_windows" = yes ]; then
        [ -n "${LOCALAPPDATA:-}" ] || fail "LOCALAPPDATA is not set; pass --art-dir"
        art_dir=$(native_path "$LOCALAPPDATA")/the-unmapped/assets
    else
        [ -n "${HOME:-}" ] || fail "HOME is not set; pass --art-dir"
        art_dir=$HOME/.cache/the-unmapped/assets
    fi
fi
art_dir=$(native_path "$art_dir")
case $art_dir in
    /* | [A-Za-z]:/*) ;;
    *) usage_error "--art-dir must be an absolute path: $art_dir" ;;
esac
if [ "$print_dir" = yes ]; then echo "$art_dir"; exit 0; fi
# Nothing may be installed inside the source tree (Dropbox, hard rule on output).
source_dir=$(cd "$script_dir/../.." && pwd -P) || exit 2
p=$art_dir
rest=
while [ ! -d "$p" ]; do
    rest="/${p##*/}$rest"
    p=${p%/*}
    [ -n "$p" ] || p=/
done
case "$(cd "$p" && pwd -P)$rest/" in
    "$source_dir"/*) usage_error "refusing to install inside the source tree: $art_dir" ;;
esac
mkdir -p "$art_dir" || fail "cannot create $art_dir"

digest() {
    if command -v sha512sum >/dev/null 2>&1; then sha512sum "$1" | awk '{ print $1 }' | tr -d '\\'
    elif command -v shasum >/dev/null 2>&1; then shasum -a 512 "$1" | awk '{ print $1 }'
    else fail "neither sha512sum nor shasum is available"; fi
}
# Checks every line of SHA512SUMS in directory $1 (must be there) and that no
# other file is present. Prints the first problem and fails.
check_tree() {
    ( cd "$1" || exit 1
      if command -v sha512sum >/dev/null 2>&1; then
          sha512sum -c --quiet SHA512SUMS >/dev/null 2>&1 || exit 1
      else
          shasum -a 512 -c SHA512SUMS >/dev/null 2>&1 || exit 1
      fi
      listed=$(wc -l <SHA512SUMS | tr -d ' ')
      present=$(find . -type f ! -name SHA512SUMS | wc -l | tr -d ' ')
      [ "$listed" = "$present" ] || exit 1 )
}

extract() { # zip dest
    if command -v unzip >/dev/null 2>&1 && unzip -q -o "$1" -d "$2"; then return 0; fi
    for py in python3 python; do
        if command -v "$py" >/dev/null 2>&1 &&
            "$py" -I -c 'import sys; sys.exit(sys.version_info[0] != 3)' 2>/dev/null; then
            "$py" -I -m zipfile -e "$(native_path "$1")" "$(native_path "$2")" && return 0
            return 1
        fi
    done
    return 1
}

one() { # set version size sha512 addresses...
    set_=$1; ver=$2; size=$3; want=$4; shift 4
    name=unmapped-art-$set_-v$ver.zip
    install=$art_dir/$set_-v$ver
    if [ -e "$install" ]; then
        [ -f "$install/SHA512SUMS" ] && check_tree "$install" ||
            fail "$install exists but does not match its SHA512SUMS (or has other files). Remove it and run again; nothing was touched."
        say "$set_ v$ver already installed and verified in $install"
        return 0
    fi
    stage=$art_dir/.extract.$set_.$$
    zip=$art_dir/.dl.$name.$$
    rm -rf "$stage" "$zip"
    trap 'rm -rf "$stage" "$zip" "$zip.partial"' EXIT
    got=no
    if [ -n "$from" ] && [ -f "$from/$name" ]; then
        cp "$from/$name" "$zip" || fail "cannot copy $from/$name"
        say "using $from/$name"
        got=yes
    else
        for url in "$@"; do
            if [ "$url" = UNSET ]; then
                say "the pin file has no address for $name yet (placeholder UNSET); trying the next one"
                continue
            fi
            command -v curl >/dev/null 2>&1 || fail "curl is needed to download $name"
            say "downloading $url"
            if curl -fL --retry 3 --retry-delay 5 --connect-timeout 30 -sS -o "$zip.partial" "$url"; then
                mv -f "$zip.partial" "$zip"; got=yes; break
            fi
            rm -f "$zip.partial"
            say "download from $url failed"
        done
    fi
    if [ "$got" = no ]; then
        fail "no archive for $name: the pin file's addresses are unset or failed. Put $name in a folder and run: tools/ci/fetch-art.sh --from <folder>"
    fi
    sz=$(wc -c <"$zip" | tr -d ' ')
    [ "$sz" = "$size" ] || fail "$name has $sz bytes, the pin file says $size; nothing installed"
    have=$(digest "$zip")
    [ "$have" = "$want" ] || fail "$name does not match its pinned SHA-512 (got $have); nothing installed"
    mkdir -p "$stage" || fail "cannot create $stage"
    extract "$zip" "$stage" || fail "cannot extract $name (need unzip or Python 3)"
    [ -f "$stage/SHA512SUMS" ] || fail "$name holds no SHA512SUMS"
    check_tree "$stage" || fail "files extracted from $name do not match its SHA512SUMS; nothing installed"
    mv "$stage" "$install" || fail "cannot move $stage to $install"
    rm -f "$zip"
    trap - EXIT
    say "installed $set_ v$ver in $install"
}

status=0
while read -r set_ ver size sum addrs; do
    case $set_ in '' | '#'*) continue ;; esac
    if [ -n "$sets" ]; then
        case " $sets " in *" $set_ "*) ;; *) continue ;; esac
    fi
    # shellcheck disable=SC2086
    ( one "$set_" "$ver" "$size" "$sum" $addrs ) || status=1
done <<EOF2
$(tr -d '\r' <"$pin")
EOF2
[ "$status" = 0 ] || exit 1
echo "$art_dir"
