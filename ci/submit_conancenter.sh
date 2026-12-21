#!/usr/bin/env bash
set -euo pipefail

if [[ -z ${GH_TOKEN:-} ]]; then
    echo "::warning::Set CONANCENTER_TOKEN to enable PR submission. The recipe patch is available in the workflow artifacts."
    exit 0
fi

upstream=conan-io/conan-center-index
fork="$GITHUB_REPOSITORY_OWNER/conan-center-index"
version=${GITHUB_REF_NAME#v}
branch="libstyxe/$version"

existing=$(gh pr list --repo "$upstream" --state open --search "libstyxe in:title" --json url --jq '.[].url')
if [[ -n $existing ]]; then
    echo "::warning::Review the open libstyxe submission before submitting another version. $existing"
    exit 0
fi

cd index
identity=$(gh api user --jq '"\(.id)+\(.login)"')
git -c user.name="${identity#*+}" -c user.email="$identity@users.noreply.github.com" \
    commit -m "libstyxe/$version: add release"

# A rerun can reuse a branch from a previous failed PR creation, but cannot overwrite it.
remote="https://github.com/$fork.git"
if git ls-remote --exit-code "$remote" "refs/heads/$branch" >/dev/null; then
    git fetch --no-tags "$remote" "refs/heads/$branch"
    git diff --exit-code FETCH_HEAD HEAD -- recipes/libstyxe
else
    git -c credential.helper='!gh auth git-credential' push "$remote" "HEAD:refs/heads/$branch"
fi
gh pr create --repo "$upstream" --base master --head "$GITHUB_REPOSITORY_OWNER:$branch" \
    --title "libstyxe/$version: add release" --body-file - <<EOF
### Summary
Add libstyxe/$version, a C++17 Sans-I/O library for 9P2000 and its Unix, Linux and Erlang extensions.

#### Motivation
Make the [tagged release](https://github.com/$GITHUB_REPOSITORY/releases/tag/$GITHUB_REF_NAME) available through ConanCenter.

#### Details
The recipe uses the published libsolace/0.4.1 dependency. The release workflow built and ran
the static and shared package consumers with GCC 11 and C++17. [Build log](https://github.com/$GITHUB_REPOSITORY/actions/runs/$GITHUB_RUN_ID)
EOF
