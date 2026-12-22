# Working on libstyxe

Read [the C++ coding conventions](docs/coding_convention.md) before writing or reviewing C++ in this repository.
They are [libsolace](https://github.com/abbyssoul/libsolace)'s conventions with this project's specifics.
Apply them to library code, examples and tests. Keep changes local and keep the code buildable as C++17 through C++23.

- Never allocate implicitly. Resource-owning types are move-only and are created by `make*` factories that take a
  `MemoryManager&` and return `Result<T, Error>`. Containers have a fixed capacity and never grow.
- Return expected failures as `Result` (`Ok`, `makeError`), and absence as `Optional` (`none`). Exceptions are
  only for contract violations, raised through the `assert*` helpers.
- Return outputs by value. Use an output parameter only for caller-owned storage, as a writable view or `T& dest`,
  and never as a pointer. New constants are `PascalCase`.
- Use east const and default to `auto const` for initialised locals. Use `mv`/`fwd` rather than
  `std::move`/`std::forward`. Use libsolace views and containers rather than STL ones. Views are trivially
  copyable: pass them by value.
- Format with `.clang-format`: tabs, 120 columns, and the return type on its own line in top-level definitions.
- Dependencies that are not released yet (libsolace) must be exported to the Conan cache first:
  `bash ci/export-deps.sh` (or `DEPS_SOURCE=.. bash ci/export-deps.sh` to use sibling checkouts).
- `make test` runs `conan install` only when `build/<type>/CMakeCache.txt` is missing. After changing a sibling
  dependency, export it again (`conan export .` in its checkout) and delete that file, or the build keeps the old
  package: this hid a libkasofs fix from libapsio's tests more than once.
- Follow [CONTRIBUTING.md](CONTRIBUTING.md) for tests and checks: register new test files in `test/CMakeLists.txt`
  and run `make test` and `make codecheck`.
