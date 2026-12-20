#!/usr/bin/env bash
set -euo pipefail

project=$(pwd)
build=$(mktemp -d)
trap 'rm -rf -- "$build"' EXIT
export TERM="${TERM:-xterm}"
if [[ $TERM == dumb ]]; then
    export TERM=xterm
fi

verify() {
    uname -srmo
    if [[ ${1:-} == --container ]]; then
        if [[ ! -f /usr/include/ncurses.h ]] || ! command -v python3 >/dev/null; then
            apt-get update
            apt-get install -y --no-install-recommends libncurses-dev python3
        fi
    fi
    gcc -dumpfullversion
    cp ./*.c ./*.h Makefile test_integration.py "$build/"
    cd "$build"
    make
    make test
    echo 'Build and live Linux tests passed.'
}

verify "$@" 2>&1 | tee "$project/linux-verification.log"
cd "$build"
if [[ -t 0 && ${1:-} != --test-only ]]; then
    echo 'Try 2 and sleep 60. Use 4 for the list, 5 for its PID and 6 for its parent PID.'
    echo 'Enter 0 to open the full-screen interface, then press 2 for Processes and T for the tree.'
    ./procman
    ./procman --ui
fi
