#!/usr/bin/env bash
# Build and install keyboard-layout-switcher.
#
# Usage: ./build.sh [options]
#
# Build:
#   -d, --debug          Debug build (default)        -> build/debug/
#   -r, --release        Release build                -> build/release/
#   -c, --clean          Remove the build directory before building
#   -j, --jobs N         Parallel jobs (default: number of CPUs)
#
# Install (per user, no sudo needed):
#   -i, --install        Build (release unless --debug is given), install the
#                        binary and start it automatically on login
#   -u, --uninstall      Stop the listener, remove the binary and autostart entry
#   -k, --hotkey COMBO   Hotkey for the autostart entry (default: Super+space)
#       --prefix DIR     Install the binary into DIR/bin (default: ~/.local)
#       --no-autostart   With --install: install the binary only
#
#   -h, --help           Show this help

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TARGET="keyboard-layout-switcher"

build_type=""
clean=0
jobs="$(nproc 2>/dev/null || echo 4)"
action="build"
hotkey="Super+space"
prefix="$HOME/.local"
autostart=1

usage() {
    sed -n '2,/^$/p' "$0" | sed 's/^# \{0,1\}//'
}

die() { echo "error: $*" >&2; exit 1; }

need_arg() { [[ $# -ge 2 && -n "$2" ]] || die "$1 needs a value"; }

while [[ $# -gt 0 ]]; do
    case "$1" in
        -d|--debug)     build_type="Debug" ;;
        -r|--release)   build_type="Release" ;;
        -c|--clean)     clean=1 ;;
        -j|--jobs)
            [[ $# -ge 2 && "$2" =~ ^[0-9]+$ ]] || die "$1 needs a number"
            jobs="$2"; shift ;;
        -j[0-9]*)       jobs="${1#-j}" ;;
        -i|--install)   action="install" ;;
        -u|--uninstall) action="uninstall" ;;
        -k|--hotkey)    need_arg "$@"; hotkey="$2"; shift ;;
        --prefix)       need_arg "$@"; prefix="$2"; shift ;;
        --no-autostart) autostart=0 ;;
        -h|--help)      usage; exit 0 ;;
        *) echo "error: unknown option '$1'" >&2; usage >&2; exit 1 ;;
    esac
    shift
done

# Installs default to an optimized build; plain builds default to debug.
if [[ -z "$build_type" ]]; then
    [[ "$action" == "install" ]] && build_type="Release" || build_type="Debug"
fi

build_dir="$SCRIPT_DIR/build/${build_type,,}"
prefix="${prefix%/}"
bin_path="$prefix/bin/$TARGET"
autostart_file="${XDG_CONFIG_HOME:-$HOME/.config}/autostart/$TARGET.desktop"

# Stop listeners started from the installed binary (leaves dev builds alone).
stop_installed() {
    if pkill -f "^$bin_path( |\$)" 2>/dev/null; then
        echo "==> Stopped running $TARGET"
    fi
}

do_build() {
    if [[ $clean -eq 1 && -d "$build_dir" ]]; then
        echo "==> Cleaning $build_dir"
        rm -rf "$build_dir"
    fi

    local generator=()
    if [[ ! -f "$build_dir/CMakeCache.txt" ]] && command -v ninja >/dev/null 2>&1; then
        generator=(-G Ninja)
    fi

    echo "==> Configuring ($build_type)"
    cmake -S "$SCRIPT_DIR" -B "$build_dir" "${generator[@]}" -DCMAKE_BUILD_TYPE="$build_type"

    echo "==> Building with $jobs jobs"
    cmake --build "$build_dir" --parallel "$jobs"

    echo "==> Built: $build_dir/$TARGET"
}

do_install() {
    # Keep the hotkey to characters that are safe inside a .desktop Exec line.
    [[ "$hotkey" =~ ^[A-Za-z0-9_+]+$ ]] || die "invalid hotkey '$hotkey'"

    do_build

    echo "==> Installing $bin_path"
    install -Dm755 "$build_dir/$TARGET" "$bin_path"

    if [[ $autostart -eq 0 ]]; then
        return
    fi

    echo "==> Writing autostart entry $autostart_file"
    mkdir -p "$(dirname "$autostart_file")"
    cat > "$autostart_file" <<EOF
[Desktop Entry]
Type=Application
Name=Keyboard Layout Switcher
Comment=Cycle keyboard layouts with $hotkey
Exec="$bin_path" --hotkey $hotkey --quiet
Terminal=false
NoDisplay=true
X-GNOME-Autostart-enabled=true
EOF

    echo
    echo "$TARGET will start automatically at your next login (hotkey: $hotkey)."
    if pgrep -f "^$bin_path( |\$)" >/dev/null 2>&1; then
        echo "An older instance is still running; restart it to use the new build:"
        echo "  pkill -f '^$bin_path' && setsid -f \"$bin_path\" --hotkey $hotkey --quiet"
    else
        echo "To start it now without logging out:"
        echo "  setsid -f \"$bin_path\" --hotkey $hotkey --quiet"
    fi
}

do_uninstall() {
    stop_installed
    local f
    for f in "$autostart_file" "$bin_path"; do
        if [[ -e "$f" ]]; then
            rm -f "$f"
            echo "==> Removed $f"
        fi
    done
}

case "$action" in
    build)     do_build ;;
    install)   do_install ;;
    uninstall) do_uninstall ;;
esac
