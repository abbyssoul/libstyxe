# C++ coding conventions

Keep libstyxe usable from C++17. Choose the simplest code that makes the wire format, ownership and
failure cases clear. Follow the surrounding API and limit formatting changes to the code you touch.
When older examples differ, use these conventions for new code.

## Make const and borrowing visible

Use **east const** throughout, including parameters, locals and declarations in headers. Write
`MessageHeader const&`, `Tag const` and `auto const&`. Attach `&` and `&&` to the type.

Use `auto` for almost every initialized local, including loop variables. Choose the qualifier deliberately.

| Intent | Example |
| --- | --- |
| Take a read-only value | `auto const finalPos = buffer.position();` |
| Borrow without copying | `for (auto const& qid : entries)` |
| Modify the original | `auto& buffer = encoder.buffer();` |
| Change or consume a local | `auto result = parseMessageHeader(reader);` |
| Specify a wire width | `auto const tag = Tag{42};` |

Plain `auto` drops references. Use an explicit type when there is no initializer to deduce from, when
selecting an overload depends on width, or when the type is part of the public contract. For example,
`auto count = 0;` deduces `int`. Use `size_type count{0};` for a 32-bit protocol count.

Mark observers `const`. A parser can be `const` while advancing a caller's `Solace::ByteReader&`.
Use `constexpr` for operations that work at compile time and `noexcept` when the implementation can
honor that guarantee. Use brace initialization for values and member initializers.

## Pass and return values directly

Pass small, cheap values such as `Tag`, `Fid` and `Solace::StringView` by value. Use `T const&` for a
larger read-only input and `T&` for a reader, writer or destination that the operation updates.

Return simple types, small structs and views by value, without top-level `const`. For example,
[`MessageWriterBase::header()`](../include/styxe/messageWriter.hpp) returns a snapshot. Its
`encoder()` returns a reference because the caller operates on the writer's own encoder.

Prefer direct construction of the return value (RVO). In C++17, `return T{...};` constructs a result
of type `T` directly, even if `T` cannot be copied or moved. The shorter aggregate form works for
[`makeHeaderWithPayload`](../include/styxe/9p.hpp) in namespace `styxe`.

```cpp
constexpr MessageHeader makeHeaderWithPayload(Solace::byte type, Tag tag, size_type payloadSize) noexcept {
	return {headerSize() + payloadSize, type, tag};
}
```

For a result built in stages, use `return table;` as in the [parser table factories](../src/messageParser.cpp).
This permits named return value optimization (NRVO). Writing `return std::move(table);` or
`return Solace::mv(table);` prevents NRVO. Keep a move-only local mutable so it can still move if elision
doesn't happen. Reserve explicit moves for transfers such as moving a member into a new owner.

## Keep ownership explicit

- Keep plain protocol structs such as `Qid` as aggregates. Let their members supply the default copy,
  move and destruction behavior (Rule of Zero).
- **Apply the Rule of Five** when a type needs custom lifetime or copy semantics. Consider the destructor,
  copy constructor, copy assignment, move constructor and move assignment together. Default, delete or
  implement each as appropriate. Delete both copy operations for unique ownership. Make safe moves
  `noexcept` and leave the source valid for destruction and reassignment.
- Use RAII for resources. Prefer a factory returning `Result<T>` when acquisition can fail. Keep allocation
  out of ordinary parsing and writing. The caller supplies the storage.
- Use references for required objects, `Solace::StringView` for text, `Solace::MemoryView` for bytes and
  `Solace::MutableMemoryView` for writable bytes. Copying a view or a parsed message does **not** copy the
  underlying data. Keep the buffer alive and its contents stable until the last reader is finished.
- Avoid raw data pointers, pointer arithmetic and manual `new`/`delete`. Confine unavoidable pointers to
  C interfaces and fundamental memory operations. Convert to a bounded view at the boundary and document
  who owns the storage. Function pointers in the parser dispatch tables carry no data ownership.

## Follow the protocol code

Use the existing `encode` and `decode` helpers and list fields in wire order. For example, the
[`Qid` declaration](../include/styxe/9p.hpp) starts with `path`, while its
[decoder](../include/styxe/9p2000.hpp) reads `type`, `version`, then `path`. Compute sizes from
encoded fields. Object layout may include padding.

Check bounds before subtracting lengths, narrowing counts or exposing views. Return expected failures
through `styxe::Result<T>` and reuse the [protocol errors](../include/styxe/errorDomain.hpp).
Prefer early returns when they keep the successful path easy to follow. This example reads a complete
header and returns its tag. The result must be mutable because `moveError()` consumes its error.

```cpp
Result<Tag>
readHeaderTag(Solace::ByteReader& reader) {
	auto result = parseMessageHeader(reader);
	if (!result) {
		return result.moveError();
	}

	auto const header = result.unwrap();

	return Solace::Ok(header.tag);
}
```

## Names and layout

- Use `PascalCase` for types, `lowerCamelCase` for functions and variables, `_lowerCamelCase` for private
  fields and `kPascalCase` for named constants. Keep established names such as `size_type` and `_9P2000L`.
- Follow the existing license header, `#pragma once` and `STYXE_…_HPP` guard pattern in new headers.
  Include the headers that declare the types you use so the file compiles on its own.
  Document public contracts with Doxygen, especially buffer lifetimes, size units and failure conditions.
- Indent with tabs displayed at four columns. Keep lines within [120 columns](../CPPLINT.cfg).
  Attach opening braces to the preceding line and leave namespace contents unindented.
- Put the return type on its own line for out-of-line definitions. Leave a blank line before the final
  return in a multi-statement function. Keep short accessors compact.
