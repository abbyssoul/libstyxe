# libsolace integration

The checkout requires **libsolace 0.5.1** or a compatible newer version. The normal CI jobs
[export the exact v0.5.1 revision](../ci/export-deps.sh). The weekly job tests the default branch.
The public ConanCenter submission requires the 0.5.1 recipe to be available there.

## Checked input

[Walk paths](../src/decoder.cpp) use `makeVariableSpan` to validate each length before iteration.
Styxe checks the 16-element limit and UTF-8 rules, then advances over exactly the path, leaving any
following binary data untouched. [Nested stat records](../src/stat_helper.hpp) use
`ByteReader::readExact` and require exact consumption. [Stream framing](../src/messageParser.cpp)
uses the same primitive. Both commit the input cursor only on success.

Use `Solace::makeStringView` for external strings whose lengths may exceed the 16-bit view limit.
Styxe rejects malformed UTF-8 and NUL in text fields. Binary file contents are opaque.

## Potential shared helpers

The [writer](../src/messageWriter.cpp) and [encoder](../include/styxe/encoder.hpp) reserve
lengths, remember the first error, patch the counts on success and roll back a failed frame.
A reusable checked write scope could provide the same guarantees in other protocols.
An allocation-free UTF-8 validator with configurable NUL handling could replace
[the local helper](../src/text.hpp).
