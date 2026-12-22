#!/usr/bin/env bash
# Pin libsolace. Set DEPS_SOURCE=.. to test local sibling working trees instead.
set -euo pipefail

export_dependency() {
    local dep=$1 expected=$2
    if [[ -n ${DEPS_SOURCE:-} ]]; then
        conan export "$DEPS_SOURCE/$dep"
        return
    fi
    local dir="${DEPS_WORK:-build/deps}/$dep"
    if [[ ! -d $dir/.git ]]; then
        # Keep history and tags for recipes deriving versions from git describe.
        git clone --quiet "https://github.com/abbyssoul/$dep.git" "$dir"
        git -C "$dir" checkout --quiet --detach "${DEPS_REF:-$expected}"
    fi
    if [[ -n ${DEPS_REF:-} ]]; then
        expected=$(git -C "$dir" rev-parse "$DEPS_REF^{commit}")
    fi
    if [[ $(git -C "$dir" rev-parse HEAD) != "$expected" || -n $(git -C "$dir" status --porcelain) ]]; then
        echo "Expected clean $dep at $expected. Set DEPS_SOURCE for edits or DEPS_WORK for a fresh clone." >&2
        exit 1
    fi
    if [[ -n ${DEPS_RECORD:-} ]]; then
        mkdir -p "$DEPS_RECORD"
        conan export "$dir" --format=json > "$DEPS_RECORD/$dep.json"
    else
        conan export "$dir"
    fi
}

export_dependency libsolace a5e9a338d2514abb9758bc522accf222bda3d277  # v0.5.1
