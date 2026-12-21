# Working on libstyxe

Read [the C++ coding conventions](docs/coding_convention.md) before writing or reviewing C++ in this repository.
Apply them to library code, examples and tests. Keep changes local and preserve C++17 compatibility.

- Prefer direct, readable code. Use east const and default to `auto const` for initialized locals.
  Use `auto const&` to borrow and `auto&` to mutate an existing object.
- Return simple values by value. Allow copy elision with `return T{...};` or `return local;`.
- Leave ordinary message structs as aggregates. Apply the Rule of Five when managing resources.
- Use references and Solace views for borrowed data. Confine raw data pointers to C interfaces and
  low-level memory primitives. Keep the caller's buffer lifetime explicit.
- Follow [CONTRIBUTING.md](CONTRIBUTING.md) for tests and checks. Avoid unrelated style changes.
