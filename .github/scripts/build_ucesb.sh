#!/usr/bin/env bash
# Download UCESB into the given folder and build it.
# Needs UCESB_REPOSITORY and UCESB_COMMIT (set in build.yml).
set -euo pipefail

target="$1"

if ! command -v lex > /dev/null || ! command -v bison > /dev/null; then
    sudo apt-get update -q
    sudo apt-get install -y -q flex bison
fi

for attempt in 1 2 3; do
    rm -rf "$target"
    git clone -q "$UCESB_REPOSITORY" "$target" && break
    if [ "$attempt" = 3 ]; then
        echo "::error::Could not download UCESB from $UCESB_REPOSITORY. This is not a fault in c4Root. Re-run the check later."
        exit 1
    fi
    sleep 20
done
git -C "$target" checkout -q "$UCESB_COMMIT"

# UCESB defines its own strlcat, which clashes with the one in recent glibc
# when Ubuntu's default _FORTIFY_SOURCE is on.
CXXFLAGS=-U_FORTIFY_SOURCE make -C "$target" empty -j"$(nproc)"
