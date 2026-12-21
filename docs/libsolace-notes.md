# libsolace refresh notes from libstyxe

These are suggestions for the next libsolace release. The fixes in libstyxe work with the pinned 0.4.1 library.

## 1. Validate length-prefixed views before iteration

`VariableSpan` reads lengths during iteration. Its chunk reader discards the result of reading a length,
and a slice can be shorter than requested. A truncated name can therefore look like a valid shorter name.

Consider a checked factory taking a `ByteReader&` and an element count. Return a `Result` containing a
borrowed span over exactly the bytes consumed. Validate every prefix and element before committing the
reader position. A field may follow the last element, as in 9P2000.e `Tswrite`. Keep the 16-element walk
limit in libstyxe.

Test a missing second length byte, an element one byte too long, zero elements followed by another field,
and a valid final element followed by binary data. See [the current checks](../src/decoder.cpp).

## 2. Support bounded reads and checked writes

A checked `ByteReader` operation that takes exactly N bytes as a borrowed subreader would simplify
[nested stat records](../src/stat_helper.hpp). Reject N greater than the remaining length before slicing.
The codec still needs to check that it consumed the entire subreader.

For `ByteWriter`, consider a scope that remembers its starting position and first error. It could reserve
a fixed-width length, write the body, and fill in the length in the requested byte order on success.
On failure, restore the starting position so earlier messages remain usable. Mark fallible operations
`[[nodiscard]]` to catch accidentally ignored failures.

Test an exact fit, a one-byte shortage, a length that overflows its reserved field, and rollback after
a previous successful message. See [the writer](../src/messageWriter.cpp) and [encoder](../include/styxe/encoder.hpp).

## 3. Separate string capacity from wire length

`StringView::size_type` is 16 bits. Its memory-view constructor narrows the size before a protocol
encoder can validate it. Consider a native-width view or a checked factory for oversized input.
Keep each protocol's wire width explicit when encoding.

A reusable allocation-free UTF-8 validator over `MemoryView` would also replace [this helper](../src/text.hpp).
Allow callers to choose whether NUL is legal. Test overlong sequences, surrogates, U+10FFFF, U+110000,
truncated multibyte characters, and embedded NUL. Binary file data must stay opaque.

## 4. Refresh the public ConanCenter recipe

The public libsolace/0.4.1 source build failed under GCC 14 in C++17 mode because public headers
use `std::initializer_list` without including `<initializer_list>`. The [local recipe](../conan/libsolace/conanfile.py)
also supplies `<type_traits>` and replaces `std::result_of` for C++20 consumers. Move these fixes
upstream, test standalone public headers, and publish a new version through ConanCenter.

The libstyxe submission job currently tests with the GCC 11 binaries available on ConanCenter.
After the libsolace update, test against a current compiler in a clean cache, update both libstyxe
recipes and retire the temporary local patches.
