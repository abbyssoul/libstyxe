#!/usr/bin/env bash
# Export the recipes of unreleased sibling libraries into the local Conan cache.
#
# The refreshed libsolace (and the libraries built on it) are not on ConanCenter yet, so CI exports each one from
# its git repository. Conan then builds them with --build=missing for the settings in use.
#
# usage: ci/export-deps.sh
#   DEPS_SOURCE=<dir>  use existing checkouts <dir>/<name> instead of cloning, e.g. DEPS_SOURCE=.. for siblings
#   DEPS_REF=<ref>     branch or tag to clone (default: the repository's default branch)
set -euo pipefail

deps=(libsolace)
work=${DEPS_WORK:-build/deps}

for dep in "${deps[@]}"; do
    if [[ -n ${DEPS_SOURCE:-} ]]; then
        dir="$DEPS_SOURCE/$dep"
    else
        dir="$work/$dep"
        if [[ ! -d $dir/.git ]]; then
            # Full history: the recipe derives its version from `git describe`.
            git clone --quiet ${DEPS_REF:+--branch "$DEPS_REF"} "https://github.com/abbyssoul/$dep.git" "$dir"
        fi
    fi
    conan export "$dir"
done
