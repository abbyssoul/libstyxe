# Releasing libstyxe

Pushing a tag such as `v0.8.0` starts the [release workflow](../.github/workflows/conan-publish.yml).
Use `vMAJOR.MINOR.PATCH` or a prerelease such as `v0.8.0-rc.1`. The workflow marks tags with a suffix
as GitHub prereleases. An unrelated tag is ignored and a malformed `v*` tag fails validation.
Use a new version for each release. Restrict creation of release tags to trusted maintainers.

## GitHub Releases

1. On Linux and macOS, [the builder](../ci/package.py) copies tracked files into a temporary directory
   and sets the numeric and full versions in `include/styxe/version.hpp`. The Conan package and pkg-config file
   carry the full version including any prerelease suffix.
2. Conan builds the package, runs the unit suite and tests a consumer. A second consumer builds against
   the unpacked files using pkg-config. The archives include both static libraries and their headers
   and licenses. Linux also produces the versioned source archive and tests the ConanCenter
   template with this archive and the pinned libsolace source before publishing.
3. Once both platforms succeed, a separate job with `contents: write` creates a GitHub Release from the
   existing tag and attaches all three archives and `SHA256SUMS`. The workflow uses the built-in
   GitHub token. Verify a download with `sha256sum --check --ignore-missing SHA256SUMS`.

For a local dry run from the repository root, install Conan 2, CMake, pkg-config and a C++17 compiler
and detect the default Conan profile. Run `python3 ci/package.py v0.0.0-ci` to create local archives
under `build/dist`. This command does not create a tag or publish anything.

The optional private Conan upload still uses the `CONAN_UPLOAD` repository variable and `conan_key`
secret. Leave both unset unless you maintain a separate Conan remote.

## ConanCenter

ConanCenter [builds and publishes recipes after review](https://github.com/conan-io/conan-center-index/blob/master/docs/adding_packages/README.md).
For the upstream repository, the release workflow prepares a pull request for each version using
the GitHub Release source archive and its SHA-256 digest. The first submission uses the
[recipe template](../ci/conancenter/conanfile.py) and [consumer](../test_package). Subsequent versions
extend the index's existing version and source mappings, preserving upstream edits.

The submission check uses a clean Conan cache and the public recipe for
`libsolace/0.5.1`. It exercises both static and shared libstyxe packages. See the
[libsolace notes](libsolace-notes.md) for the current dependency limitation.

To enable automatic submission, keep a public `abbyssoul/conan-center-index` fork and configure
the repository Actions secret `CONANCENTER_TOKEN` for its owner. The token must be able to push a
branch to that fork and open a pull request against `conan-io/conan-center-index`. The submission
step alone receives the token. The first contribution may require signing the upstream CLA.

The job uploads `conancenter.patch` before testing. If the token is absent or another libstyxe PR
is open, the workflow emits a warning and leaves the patch for manual submission. A failed recipe
test blocks the PR. It does not remove the GitHub Release. After fixing a submission problem,
rerun the failed job, keeping the original release assets intact.
